/* SPDX-License-Identifier: GPL-3.0-only
 * Completed native clips only. Fixed directory and exact generated basenames;
 * partial files, symlinks, path traversal and other SD contents are excluded.
 */
#ifndef QC5_RECORD_FILES_H
#define QC5_RECORD_FILES_H
#include <dirent.h>
#include <sys/wait.h>
#include <sys/resource.h>
#include <sys/syscall.h>
static pid_t qrf_download;
static void qrf_reap(void)
{if(qrf_download>0&&waitpid(qrf_download,NULL,WNOHANG)==qrf_download)qrf_download=0;}
static int qrf_name(const char *name)
{
 if(!name||strlen(name)!=41||strncmp(name,"QC5-",4)||name[20]!='-'||strcmp(name+37,".mkv"))return 0;
 for(unsigned n=4;n<37;n++)if(n!=20&&!((name[n]>='0'&&name[n]<='9')||(name[n]>='a'&&name[n]<='f')))return 0;return 1;
}
static int qrf_directory(void)
{
 char path[sizeof sdroot+32];int n=snprintf(path,sizeof path,"%s/qc5-recordings",sdroot);if(n<=0||(size_t)n>=sizeof path)return -1;
 int fd=open(path,O_RDONLY|O_DIRECTORY|O_CLOEXEC|O_NOFOLLOW);struct stat st;
 if(fd<0)return -1;if(fstat(fd,&st)||!S_ISDIR(st.st_mode)||st.st_uid!=geteuid()){close(fd);return -1;}return fd;
}
static int qrf_clip(int directory,const char *name,int *file,struct stat *st)
{
 if(!qrf_name(name))return 0;
 int fd=openat(directory,name,O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);if(fd<0)return 0;
 if(fstat(fd,st)||!S_ISREG(st->st_mode)||st->st_uid!=geteuid()||st->st_size<=0||st->st_size>64u*1024u*1024u){close(fd);return 0;}*file=fd;return 1;
}
static int qrf_list(int fd)
{
 int directory=qrf_directory();if(directory<0)return 0;
 DIR *dir=fdopendir(directory);if(!dir){close(directory);return 0;}
 struct item {char name[42];uint64_t bytes;time_t time;} files[64];unsigned count=0,total=0;
 struct dirent *entry;unsigned scanned=0;long long deadline=now_ms()+500;int truncated=0;
 while((entry=readdir(dir))){
  if(++scanned>4096||now_ms()>=deadline){truncated=1;break;}
  struct stat st;if(!qrf_name(entry->d_name)||fstatat(directory,entry->d_name,&st,AT_SYMLINK_NOFOLLOW)||!S_ISREG(st.st_mode)||st.st_uid!=geteuid()||st.st_size<=0||st.st_size>64u*1024u*1024u)continue;
  total++;unsigned at=count;
  if(count==64){at=0;for(unsigned n=1;n<64;n++)if(files[n].time<files[at].time)at=n;if(st.st_mtime<files[at].time)continue;}else count++;
  strcpy(files[at].name,entry->d_name);files[at].bytes=st.st_size;files[at].time=st.st_mtime;
 }
 closedir(dir);char json[12000];size_t used=0;int n=snprintf(json,sizeof json,"{\"ok\":true,\"truncated\":%s,\"files\":[",total>64||truncated?"true":"false");if(n<0)return 0;used=(size_t)n;
 for(unsigned k=0;k<count;k++){
  unsigned at=k;for(unsigned j=k+1;j<count;j++)if(files[j].time>files[at].time)at=j;
  struct item item=files[k];files[k]=files[at];files[at]=item;
  n=snprintf(json+used,sizeof json-used,"%s{\"name\":\"%s\",\"size_bytes\":%llu,\"size_mb\":%llu.%llu}",k?",":"",files[k].name,(unsigned long long)files[k].bytes,(unsigned long long)(files[k].bytes/1048576),(unsigned long long)(files[k].bytes%1048576*10/1048576));
  if(n<=0||(size_t)n>=sizeof json-used)return 0;used+=(size_t)n;
 }
 if(sizeof json-used<3)return 0;memcpy(json+used,"]}",3);used+=2;http_reply(fd,200,"application/json",json,used);return 1;
}
static int qrf_delete(const char *name)
{
 int directory=qrf_directory(),file=-1;struct stat st;if(directory<0)return 0;
 int ok=qrf_clip(directory,name,&file,&st);if(file>=0)close(file);
 if(ok)ok=!unlinkat(directory,name,0)&&!fsync(directory);close(directory);return ok;
}
static int qrf_send(int client,const char *name)
{
 qrf_reap();if(qrf_download)return 0;
 int directory=qrf_directory(),file=-1;struct stat st;if(directory<0)return 0;
 int ok=qrf_clip(directory,name,&file,&st);close(directory);if(!ok)return 0;
 pid_t child=fork();
 if(child==0){
  /* In particular release the inherited actuator fd before streaming. A
   * browser download must never keep an IR coil/motor owner alive. */
  unsigned low=client<file?client:file,high=client>file?client:file;int closed=0;
#ifdef SYS_close_range
  closed=(! (low>3&&syscall(SYS_close_range,3u,low-1,0u)))&&
   (!(high>low+1&&syscall(SYS_close_range,low+1,high-1,0u)))&&!syscall(SYS_close_range,high+1,~0u,0u);
#endif
  if(!closed){struct rlimit limit;if(getrlimit(RLIMIT_NOFILE,&limit)||limit.rlim_cur>65536)_exit(126);
   for(int fd=3;fd<(int)limit.rlim_cur;fd++)if(fd!=client&&fd!=file)close(fd);}
  char header[320];int n=snprintf(header,sizeof header,"HTTP/1.1 200 OK\r\nContent-Type: video/x-matroska\r\nContent-Length: %llu\r\nContent-Disposition: attachment; filename=\"%s\"\r\nX-Content-Type-Options: nosniff\r\nConnection: close\r\n\r\n",(unsigned long long)st.st_size,name);
  if(n<=0||(size_t)n>=sizeof header||send_all(client,header,(size_t)n))_exit(1);
  char buffer[4096];off_t left=st.st_size;long long deadline=now_ms()+120000;
  while(left&&now_ms()<deadline){ssize_t got=read(file,buffer,left<(off_t)sizeof buffer?(size_t)left:sizeof buffer);if(got<0&&errno==EINTR)continue;if(got<=0||send_all(client,buffer,(size_t)got))_exit(1);left-=got;}
  close(file);close(client);_exit(left?1:0);
 }
 close(file);if(child<0)return 0;qrf_download=child;return 1;
}
#endif
