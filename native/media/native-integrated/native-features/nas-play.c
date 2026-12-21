/* SPDX-License-Identifier: GPL-3.0-only
 * One SMB/FTP worker. Archive operations always use the saved profile.
 * Only read-only folder selection accepts a validated draft. The recorder owns publication (.part -> .mkv).
 */
#define _GNU_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <signal.h>
#include <errno.h>
#include <time.h>
#include <sys/socket.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <sys/prctl.h>
#include <sys/syscall.h>
#include <smb2/smb2.h>
#include <smb2/libsmb2.h>
#include "profile.h"
#include "folder-path.h"
enum { PAGE=32, NAMELEN=41 };
struct clip { char name[NAMELEN+1]; uint64_t date, size; };
static int published(const char *n){
 if(!n||strlen(n)!=NAMELEN||memcmp(n,"QC5-",4)||n[20]!='-'||strcmp(n+37,".mkv"))return 0;
 for(unsigned i=4;i<37;++i)if(i!=20&&!strchr("0123456789abcdef",n[i]))return 0;
 return 1;
}
static int eligible(const struct smb2_stat_64 *st){
 return st->smb2_type==SMB2_TYPE_FILE && st->smb2_nlink<=1 &&
  st->smb2_size>0 && st->smb2_size<=128ull*1024*1024 && st->smb2_mtime<100000000000ull;
}
static int newer(const struct clip *a,const struct clip *b){
 return a->date==b->date ? strcmp(a->name,b->name)>0 : a->date>b->date;
}
static int cursor(const char *p,struct clip *b){
 if(!p)return 1;
 if(strncmp(p,"before=",7))return 0;
 p+=7;size_t n=strspn(p,"0123456789");
 if(n<1||n>14||p[n]!='-'||!published(p+n+1))return 0;
 b->date=strtoull(p,NULL,10);strcpy(b->name,p+n+1);return 1;
}
static void insert_clip(struct clip *list,unsigned *count,struct clip item){
 unsigned j=*count;
 if(j>PAGE)j=PAGE;
 while(j&&newer(&item,&list[j-1])){list[j]=list[j-1];--j;}
 list[j]=item;if(*count<=PAGE)++*count;
}
static int putall(int fd,const void *ptr,size_t len){
 const char *p=ptr;
 while(len){
  ssize_t n=send(fd,p,len,MSG_NOSIGNAL);
  if(n<0&&errno==EINTR)continue;
  if(n<=0)return 0;
  p+=n;len-=(size_t)n;
 }
 return 1;
}
static int reply(int fd,int code,const char *body,const char *name,uint64_t size){
 char buf[560],extra[112]={0};
 if(name)snprintf(extra,sizeof extra,"Content-Disposition: attachment; filename=\"%s\"\r\n",name);
 int n=snprintf(buf,sizeof buf,"HTTP/1.1 %d %s\r\nContent-Type: %s\r\nContent-Length: %llu\r\n%sCache-Control: private, no-store\r\nX-Content-Type-Options: nosniff\r\nCross-Origin-Resource-Policy: same-origin\r\nConnection: close\r\n\r\n",code,code==200?"OK":code==400?"Bad Request":"Service Unavailable",name?"video/x-matroska":"application/json",(unsigned long long)(name?size:strlen(body)),extra);
 return n>0&&(size_t)n<sizeof buf&&putall(fd,buf,n)&&(name||putall(fd,body,strlen(body)));
}
static int deleted(int fd){reply(fd,200,"{\"ok\":true,\"result\":\"deleted\"}",NULL,0);return 1;}
static int send_index(int fd,struct clip *list,unsigned count,const char *source){
 char json[8192],next[80]="";size_t used=0;
 if(count>PAGE)snprintf(next,sizeof next,"%llu-%s",(unsigned long long)list[PAGE-1].date,list[PAGE-1].name);
 #define ADD(...) do{int n=snprintf(json+used,sizeof json-used,__VA_ARGS__);if(n<0||(size_t)n>=sizeof json-used)return 0;used+=n;}while(0)
 ADD("{\"ok\":true,\"source\":\"%s\",\"truncated\":%s,\"next\":\"%s\",\"files\":[",source,count>PAGE?"true":"false",next);
 for(unsigned j=0;j<count&&j<PAGE;++j){
  struct clip *p=&list[j];
  ADD("%s{\"name\":\"%s\",\"size_bytes\":%llu,\"size_mb\":%llu,\"modified_ms\":%llu}",j?",":"",p->name,(unsigned long long)p->size,(unsigned long long)((p->size+1048575)/1048576),(unsigned long long)p->date);
 }
 ADD("]}");
 #undef ADD
 reply(fd,200,json,NULL,0);return 1;
}
static int index_dir(int fd,struct smb2_context *ctx,const char *dir,const struct clip *before){
 struct smb2dir *d=smb2_opendir(ctx,dir);if(!d)return 0;
 struct clip list[PAGE+1];unsigned count=0;
 struct smb2dirent *e;
 while((e=smb2_readdir(ctx,d))!=NULL){
  if(!published(e->name)||!eligible(&e->st))continue;
  struct clip item={.size=e->st.smb2_size,.date=e->st.smb2_mtime*1000+(e->st.smb2_mtime_nsec/1000000)%1000};
  strcpy(item.name,e->name);
  if(!before->name[0]||newer(before,&item))insert_clip(list,&count,item);
 }
 smb2_closedir(ctx,d);
 return send_index(fd,list,count,"smb");
}
#include "archive-ftp.h"
static int stream_clip(int fd,struct smb2_context *c,const char *dir,const char *name,unsigned bytes){
 char path[512];int n=snprintf(path,sizeof path,"%s/%s",dir,name);
 if(n<0||(size_t)n>=sizeof path)return 0;
 struct smb2fh *f=smb2_open(c,path,O_RDONLY);if(!f)return 0;
 struct smb2_stat_64 st;
 if(smb2_fstat(c,f,&st)||!eligible(&st)){smb2_close(c,f);return 0;}
 uint64_t left=st.smb2_size;
 if(bytes){
  if(smb2_close(c,f)||left!=bytes||smb2_unlink(c,path))return 0;
  return deleted(fd);
 }
 if(reply(fd,200,NULL,name,left)){
  unsigned char buffer[65536];
  while(left){
   unsigned want=left>sizeof buffer?sizeof buffer:(unsigned)left;
   int r=smb2_read(c,f,buffer,want);
   if(r<=0||(unsigned)r>want||!putall(fd,buffer,(size_t)r))break;
   left-=r;
  }
 }
 close(fd);smb2_close(c,f);return 1; /* never send JSON after MKV headers */
}
static struct smb2_context *open_share(struct ag_endpoint *e){
 char host[256];
 snprintf(host,sizeof host,"%s:%u",e->host,e->port);
 struct smb2_context *c=smb2_init_context();if(!c)return NULL;
 smb2_set_timeout(c,6);smb2_set_user(c,e->user);smb2_set_password(c,e->pass);explicit_bzero(e->pass,sizeof e->pass);
 if(e->domain[0])smb2_set_domain(c,e->domain);
 smb2_set_version(c,SMB2_VERSION_ANY3);
 smb2_set_security_mode(c,SMB2_NEGOTIATE_SIGNING_ENABLED|SMB2_NEGOTIATE_SIGNING_REQUIRED);
 if(smb2_connect_share(c,host,e->share,e->user)){smb2_destroy_context(c);return NULL;}
 return c;
}
/* Store just one alphabetical page and one extra entry for pagination. */
struct folder_page {
 char names[PAGE+1][256];
 unsigned count;
 size_t base;
 const char *after;
};
static void folder_add(struct folder_page *page,const char *name){
 if(!ag_folder_name(name)||page->base+strlen(name)>=sizeof page->names[0]||
    strcmp(name,page->after)<=0)return;
 unsigned i=0;
 while(i<page->count&&strcmp(page->names[i],name)<0)i++;
 if(i>PAGE||(i<page->count&&!strcmp(page->names[i],name)))return;
 if(page->count<=PAGE)page->count++;
 if(i+1<page->count)memmove(page->names[i+1],page->names[i],(page->count-i-1)*sizeof page->names[0]);
 strcpy(page->names[i],name);
}
static const char *smb_folders(struct ag_endpoint *e,struct folder_page *page){
 struct smb2_context *c=open_share(e);if(!c)return "connect";
 struct smb2dir *d=smb2_opendir(c,e->path);
 int opened=d!=NULL;
 if(opened){
  struct smb2dirent *entry;
  while((entry=smb2_readdir(c,d))!=NULL){
   if(entry->st.smb2_type==SMB2_TYPE_DIRECTORY)folder_add(page,entry->name);
  }
  smb2_closedir(c,d);
 }
 smb2_disconnect_share(c);smb2_destroy_context(c);
 return opened?NULL:"folder";
}
/* MLSD separates facts from the pathname with one space. Never infer a
 * directory from a file, symlink, parent, or ambiguous/duplicate Type. */
static void ftp_folder_line(struct folder_page *page,char *line){
 char *name=strchr(line,' '),*fact;
 if(!name||name==line||name[-1]!=';')return;
 *name++=0;
 int dir=0;
 while((fact=strsep(&line,";"))){
  if(strncasecmp(fact,"type=",5))continue;
  if(dir||strcasecmp(fact+5,"dir"))return;
  dir=1;
 }
 if(dir)folder_add(page,name);
}
/* Each request starts in the FTP login directory. The worker exits after
 * sending one reply and never enters the recording/download/delete path. */
static const char *ftp_folders(struct ag_endpoint *e,struct folder_page *page){
 struct ftp f;
 if(!ftp_login(&f,e))return "connect";
 char *path=e->path,*part;
 if(*path)while((part=strsep(&path,"/"))){
  if(!*part||ftp_command(&f,NULL,0,"CWD",part)!=250)return "folder";
 }
 if(!ftp_data(&f,"MLSD",NULL))return "listing";
 FILE *in=fdopen(f.data,"r");if(!in)return "listing";
 char line[2048];
 int ok=1;
 while(fgets(line,sizeof line,in)){
  size_t len=strlen(line);
  if(!len||line[len-1]!='\n'){ok=0;break;}
  line[--len]=0;
  if(len&&line[len-1]=='\r')line[--len]=0;
  if(!strchr(line,'\r'))ftp_folder_line(page,line);
 }
 if(ferror(in))ok=0;
 if(fclose(in)||!ok||ftp_reply(&f,NULL,0)!=226)return "listing";
 return NULL;
}
static int browse_dirs(int fd,unsigned kind,struct ag_endpoint *e,const char *after){
 struct folder_page page={.base=strlen(e->path)+!!e->path[0],.after=after};
 const char *error=kind==AG_FTP?ftp_folders(e,&page):smb_folders(e,&page);
 if(error){
  char msg[100];
  snprintf(msg,sizeof msg,"{\"ok\":false,\"error\":\"%s\"}",error);
  reply(fd,503,msg,NULL,0);return 1;
 }
 /* ag_folder_name rejects quotes, backslashes, controls and malformed UTF-8. */
 char json[128+PAGE*260];
 size_t used=snprintf(json,sizeof json,"{\"ok\":true,\"more\":%s,\"folders\":[",page.count>PAGE?"true":"false");
 for(unsigned i=0;i<page.count&&i<PAGE;i++){
  int k=snprintf(json+used,sizeof json-used,"%s\"%s\"",i?",":"",page.names[i]);
  if(k<0||(size_t)k>=sizeof json-used-2)return 0;
  used+=(size_t)k;
 }
 strcpy(json+used,"]}");
 reply(fd,200,json,NULL,0);return 1;
}
static int serve(int fd,const char *name,const struct clip *before,unsigned bytes,unsigned rev){
 struct ag_profile a;
 if(!ag_load(&a)||a.rev!=rev||(a.target!=AG_SMB&&a.target!=AG_FTP))return 0;
 struct ag_endpoint *e=a.target==AG_SMB?&a.smb:&a.ftp;
 char *path=e->path,dir[320],camera[32];
 if(!ag_path(path)||!qc5_archive_id(camera))return 0;
 int n=snprintf(dir,sizeof dir,"%s%s%s",path,*path?"/":"",camera);
 if(n<0||(size_t)n>=sizeof dir)return 0;
 if(a.target==AG_FTP)return ftp_archive(fd,e,dir,name,before,bytes);
 struct smb2_context *c=open_share(e);if(!c)return 0;
 int handled=name?stream_clip(fd,c,dir,name,bytes):index_dir(fd,c,dir,before);
 smb2_disconnect_share(c);smb2_destroy_context(c);return handled;
}
static pid_t worker;
static time_t expires;
static time_t mono_sec(void){struct timespec t={0};clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec;}
void nas_reap(void){
 if(worker<=0)return;
 pid_t p=waitpid(worker,NULL,WNOHANG);
 if(p==worker||(p<0&&errno==ECHILD))worker=0;
 else if(!p&&mono_sec()>=expires)kill(worker,SIGKILL);
}
static void fail(int fd,const char *reason){
 char buf[132];snprintf(buf,sizeof buf,"{\"ok\":false,\"error\":\"%s\"}",reason);
 reply(fd,!strcmp(reason,"invalid")?400:503,buf,NULL,0);
}
static void nas_dispatch(int fd,int download,const char *args,unsigned bytes,unsigned rev,unsigned kind,struct ag_endpoint *draft,const char *after){
 if((download==2)!=!!bytes){fail(fd,"invalid");return;}
 const char *name=NULL;struct clip before={0};
 if(download){
  if(!args||strncmp(args,"file=",5)||!published(args+5)){fail(fd,"invalid");return;}
  name=args+5;
 }else if(!cursor(args,&before)){fail(fd,"invalid");return;}
 nas_reap();if(worker){fail(fd,"busy");return;}
 pid_t parent=getpid(),p=fork();
 if(p<0){fail(fd,"busy");return;}
 if(p>0){worker=p;expires=mono_sec()+(download==1?121:14);return;}
 if(prctl(PR_SET_PDEATHSIG,SIGKILL)||getppid()!=parent)_exit(2);
 signal(SIGTERM,SIG_DFL);signal(SIGALRM,SIG_DFL);alarm(download==1?119:13);
 if(fd<3||(fd!=3&&dup2(fd,3)<0))_exit(3);
 #ifdef SYS_close_range
 if(syscall(SYS_close_range,4u,~0u,0u))
 #endif
 {
  struct rlimit lim;if(getrlimit(RLIMIT_NOFILE,&lim)||lim.rlim_cur>65536)_exit(4);
  for(unsigned i=4;i<lim.rlim_cur;i++)close(i);
 }
 struct rlimit v={6*1024*1024,6*1024*1024},core={0,0};
 struct timeval tm={6,0};setsockopt(3,SOL_SOCKET,SO_SNDTIMEO,&tm,sizeof tm);
 if(setrlimit(RLIMIT_AS,&v)||setrlimit(RLIMIT_CORE,&core)||!(draft?browse_dirs(3,kind,draft,after):serve(3,name,&before,bytes,rev)))fail(3,"unavailable");
 _exit(0);
}

void nas_request(int fd,int download,const char *args,unsigned bytes,unsigned rev){
 nas_dispatch(fd,download,args,bytes,rev,AG_INVALID,NULL,NULL);
}
void nas_folders(int fd,unsigned kind,struct ag_endpoint *e,const char *after){
 nas_dispatch(fd,0,NULL,0,0,kind,e,after);
}
