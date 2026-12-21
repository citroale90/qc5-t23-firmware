/* Passive FTP. Reuse recorder transport, never accept a data host from PASV. */
#include <netdb.h>
#include <arpa/inet.h>
#include <poll.h>
static int write_fd(int fd,const void *p,size_t n){return putall(fd,p,n)?0:-1;}
static int line_safe(const char *v){return !strpbrk(v,"\r\n");}
#include "ftp-wire.h"
static int ftp_data(struct ftp *f,const char *op,const char *name){
 f->data=ftp_passive(f);if(f->data<0)return 0;
 int r=ftp_command(f,NULL,0,op,name);
 if(r==125||r==150)return 1;
 close(f->data);f->data=-1;return 0;
}
static void ftp_add(char *l,const struct clip *before,struct clip *list,unsigned *count){
 char *name=strchr(l,' ');if(!name)return;*name++=0;
 if(!published(name))return;
 int regular=0;unsigned size=0;uint64_t date=0;char *v;
 while((v=strsep(&l,";"))){
  if(!strcasecmp(v,"type=file"))regular=1;
  else if(!strncasecmp(v,"size=",5)){if(!ag_uint(v+5,1,134217728,&size))return;}
  else if(!strncasecmp(v,"modify=",7)&&strspn(v+7,"0123456789")==14){
   struct tm t={0};if(strptime(v+7,"%Y%m%d%H%M%S",&t)){time_t s=timegm(&t);if(s>0)date=(uint64_t)s*1000;}
  }
 }
 if(!regular||!size)return;
 struct clip item={.size=size,.date=date};strcpy(item.name,name);
 if(!before->name[0]||newer(before,&item))insert_clip(list,count,item);
}
static int ftp_login(struct ftp *f,struct ag_endpoint *e){
 *f=(struct ftp){.control=connect_host(e->host,e->port,5),.data=-1,.timeout=5};
 if(f->control<0||ftp_reply(f,NULL,0)!=220)return 0;
 int r=ftp_command(f,NULL,0,"USER",e->user);
 if(r==331)r=ftp_command(f,NULL,0,"PASS",e->pass);
 explicit_bzero(e->pass,sizeof e->pass);
 return r==230&&ftp_command(f,NULL,0,"TYPE","I")==200;
}
static int ftp_archive(int fd,struct ag_endpoint *e,char *dir,const char *name,const struct clip *before,unsigned bytes){
 struct ftp f;if(!ftp_login(&f,e))return 0;
 char *piece;
 while((piece=strsep(&dir,"/")))if(!*piece||ftp_command(&f,NULL,0,"CWD",piece)!=250)return 0;
 if(!name){
  if(!ftp_data(&f,"MLSD",NULL))return 0;
  struct clip list[PAGE+1];unsigned count=0;
  FILE *in=fdopen(f.data,"r");if(!in)return 0;
  char line[1024];
  while(fgets(line,sizeof line,in)){
   if(!strchr(line,'\n'))return 0;
   line[strcspn(line,"\r\n")]=0;ftp_add(line,before,list,&count);
  }
  if(ferror(in)||fclose(in)||ftp_reply(&f,NULL,0)!=226)return 0;
  return send_index(fd,list,count,"ftp");
 }
 char replybuf[256];unsigned left;
 if(ftp_command(&f,replybuf,sizeof replybuf,"SIZE",name)!=213)return 0;
 replybuf[strcspn(replybuf,"\r\n")]=0;
 if(!ag_uint(replybuf+4,1,134217728,&left))return 0;
 if(bytes){
  if(bytes!=left||ftp_command(&f,NULL,0,"DELE",name)!=250)return 0;
  return deleted(fd);
 }
 if(!ftp_data(&f,"RETR",name))return 0;
 if(reply(fd,200,NULL,name,left)){
  char buf[16384];
  while(left){
   ssize_t got=read(f.data,buf,left<sizeof buf?left:sizeof buf);
   if(got<=0||!putall(fd,buf,got))break;
   left-=got;
  }
 }
 return 1;
}
