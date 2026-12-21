/* SPDX-License-Identifier: GPL-3.0-only
 * Existing WebUI record/motion forms -> typed native IPC. Both recording
 * modes default OFF. No shell, vendor command or local network RPC.
 */
#ifndef QC5_FEATURE_HTTP_H
#define QC5_FEATURE_HTTP_H
#include <sys/un.h>
#include "fat-space.h"
#include <sys/ioctl.h>
#include "feature-abi.h"
#include "record-files.h"
#include "native-actuators/ptz-http.h"
static int qfh_exchange(unsigned operation,unsigned value,struct qfs_status *status)
{
 char path[108];int n=snprintf(path,sizeof path,"%s/features.sock",frontend_run);if(n<=0||(size_t)n>=sizeof path)return 0;
 int fd=socket(AF_UNIX,SOCK_SEQPACKET|SOCK_NONBLOCK|SOCK_CLOEXEC,0);if(fd<0)return 0;
 struct sockaddr_un address={.sun_family=AF_UNIX};strcpy(address.sun_path,path);
 if(connect(fd,(struct sockaddr*)&address,sizeof address)){close(fd);return 0;}
 struct qfs_request p={QFS_MAGIC,1,operation,value};
 int ok=send(fd,&p,sizeof p,MSG_DONTWAIT|MSG_NOSIGNAL)==sizeof p;
 struct pollfd f={fd,POLLIN,0};if(!ok||poll(&f,1,200)<=0||!(f.revents&POLLIN)){close(fd);return 0;}
 char packet[sizeof *status+1];ssize_t got=recv(fd,packet,sizeof packet,MSG_DONTWAIT);close(fd);
 if(got!=sizeof *status)return 0;memcpy(status,packet,sizeof *status);
 return status->magic==QFS_MAGIC&&status->serial==p.serial&&status->ok==1&&status->phase<=3;
}
static int qfh_form(int fd,const char *headers,char *body,size_t available,long long deadline)
{
 size_t length=0;unsigned have_length=0,have_type=0;
 for(const char *p=headers;*p&&strncmp(p,"\r\n",2);){
  const char *end=strstr(p,"\r\n");if(!end)return 0;
  if(!strncasecmp(p,"Transfer-Encoding:",18))return 0;
  if(!strncasecmp(p,"Content-Length:",15)){
   const char *v=p+15;while(v<end&&(*v==' '||*v=='\t'))v++;
   if(have_length++||v==end)return 0;for(;v<end;v++){if(*v<'0'||*v>'9'||length>256)return 0;length=length*10+(unsigned)(*v-'0');}
  }
  if(!strncasecmp(p,"Content-Type:",13)){
   const char *v=p+13;while(v<end&&(*v==' '||*v=='\t'))v++;
   if(have_type++||(size_t)(end-v)!=33||strncasecmp(v,"application/x-www-form-urlencoded",33))return 0;
  }p=end+2;
 }
 if(!have_length||!have_type||!length||length>256||available>length)return 0;
 while(available<length&&now_ms()<deadline){
  struct pollfd p={fd,POLLIN,0};if(poll(&p,1,20)<=0)continue;
  ssize_t n=recv(fd,body+available,length-available,MSG_DONTWAIT);
  if(n<0&&(errno==EINTR||errno==EAGAIN))continue;if(n<=0)break;available+=(size_t)n;
 }
 if(available!=length||memchr(body,0,length))return 0;body[length]=0;
 char token[33];if(query(body,"token",token,sizeof token)!=1||strcmp(token,provision_token))return 0;
 return 1;
}
void nas_request(int,int,const char *,unsigned,unsigned);
void nas_reap(void);
#include "admin.h"
#include "sd-index.h"
static int qfh_rec_form(int fd,const char *headers,char *body,size_t available,long long deadline)
{
 size_t length=0;unsigned have_length=0,have_type=0;
 for(const char *p=headers;*p&&strncmp(p,"\r\n",2);){
  const char *end=strstr(p,"\r\n");if(!end)return 0;
  if(!strncasecmp(p,"Transfer-Encoding:",18))return 0;
  if(!strncasecmp(p,"Content-Length:",15)){
   const char *v=p+15;while(v<end&&(*v==' '||*v=='\t'))v++;
   if(have_length++||v==end)return 0;for(;v<end;v++){if(*v<'0'||*v>'9'||length>3072)return 0;length=length*10+(unsigned)(*v-'0');}
  }
  if(!strncasecmp(p,"Content-Type:",13)){
   const char *v=p+13;while(v<end&&(*v==' '||*v=='\t'))v++;
   if(have_type++||(size_t)(end-v)!=33||strncasecmp(v,"application/x-www-form-urlencoded",33))return 0;
  }p=end+2;
 }
 if(!have_length||!have_type||!length||length>3072||available>length)return 0;
 while(available<length&&now_ms()<deadline){
  struct pollfd p={fd,POLLIN,0};if(poll(&p,1,20)<=0)continue;
  ssize_t n=recv(fd,body+available,length-available,MSG_DONTWAIT);
  if(n<0&&(errno==EINTR||errno==EAGAIN))continue;if(n<=0)break;available+=(size_t)n;
 }
 if(available!=length||memchr(body,0,length))return 0;body[length]=0;
 char token[33];if(query(body,"token",token,sizeof token)!=1||strcmp(token,provision_token))return 0;
 return 1;
}
static void qfh_record_status(int fd,const struct qfs_status *s,unsigned motion)
{
 char json[1536];int n;
 struct ag_profile a;int loaded=ag_load(&a);unsigned rev=loaded?a.rev:0,post=loaded?a.post:5,seconds=60;
 const char *target=ag_kind(loaded?a.target:AG_INVALID);explicit_bzero(&a,sizeof a);
 int ready=loaded&&ag_sd_ready();
 #define BOOL161(k) ((k)?"true":"false")
 if(motion)n=snprintf(json,sizeof json,"{\"ok\":true,\"token\":\"%s\",\"motion\":{\"enabled\":%s,\"event_recording\":%s,\"local_only\":true,\"custom_schedule\":false,\"auto_stop\":true,\"post_seconds\":%u,\"suppressed\":%s,\"continuous\":%s,\"moving\":%s,\"sensitivity\":%u,\"ready\":%s}}",provision_token,BOOL161(s->motion),BOOL161(s->motion),post,BOOL161(s->inhibit),BOOL161(s->continuous),BOOL161(s->moving),s->sensitivity,BOOL161(ready));
 else{
  struct qsf_space v={0};int sd=ready;
  if(sd)(void)qsf_probe(sdroot,&v);char free_text[32]="null";
  if(v.known)snprintf(free_text,sizeof free_text,"%llu",(unsigned long long)(v.free/1048576));
  n=snprintf(json,sizeof json,"{\"ok\":true,\"token\":\"%s\",\"status\":{\"recording\":%s,\"enabled\":%s,\"mode\":\"%s\",\"motion_suppressed\":%s,\"custom_schedule\":false,\"sd_ready\":%s,\"ready\":%s,\"free_mb\":%s,\"total_mb\":%llu,\"space_estimated\":true,\"segment_minutes\":1,\"segment_seconds\":%u,\"rev\":%u,\"policy\":\"%s\",\"target\":\"%s\",\"failed\":%s,\"clips\":%llu,\"errors\":%llu,\"phase\":%u,\"frames\":%llu,\"samples\":%llu,\"format\":\"matroska-h264-pcma\"}}",provision_token,BOOL161(s->phase==2&&s->frames&&ready&&!s->failed),BOOL161(s->continuous),s->continuous?"continuous":s->motion&&s->phase==2?"motion":"off",BOOL161(s->inhibit),BOOL161(sd),BOOL161(ready),free_text,(unsigned long long)(v.total/1048576),seconds,rev,ag_mode(s->continuous?2:s->motion?1:0),target,BOOL161(s->failed),(unsigned long long)s->clips,(unsigned long long)s->errors,s->phase,(unsigned long long)s->frames,(unsigned long long)s->samples);
 }
 #undef BOOL161
 if(n<=0||(size_t)n>=sizeof json){http_reply(fd,503,"application/json","{\"ok\":false}",12);return;}http_reply(fd,200,"application/json",json,(size_t)n);
}
static void qfh_handle(int fd,const char *method,const char *path,const char *headers,char *body,size_t available,long long deadline)
{
 char form[3073],clean[160];if(strlen(path)>=sizeof clean)goto error;strcpy(clean,path);char *arguments=strchr(clean,'?');if(arguments)*arguments++=0;path=clean;
 struct qfs_status s;unsigned motion=!strncmp(path,"/api/motion/",12);
 if(!strcmp(method,"GET")){
  if(!strcmp(path,"/api/rec/status")||!strcmp(path,"/api/motion/status")){
   if(qfh_exchange(QFS_STATUS,0,&s)){qfh_record_status(fd,&s,motion);return;}
  }else if(!strcmp(path,"/api/rec/ready")){
   const char *ready="{\"ok\":true,\"ready\":true}";http_reply(fd,200,"application/json",ready,strlen(ready));return;
  }else if(!strcmp(path,"/api/rec/list")||!strcmp(path,"/api/rec/download")){
   struct ag_profile a;if(!ag_load(&a))goto error;
   unsigned target=a.target,rev=a.rev;explicit_bzero(&a,sizeof a);
   if(target==AG_SMB||target==AG_FTP){nas_request(fd,!strcmp(path,"/api/rec/download"),arguments,0,rev);return;}
   if(target!=AG_SD||!ag_sd_ready())goto error;
   if(!strcmp(path,"/api/rec/list")){if(ag_sd_index(fd,arguments))return;goto error;}
   char name[64];if(arguments&&query(arguments,"file",name,sizeof name)==1&&qrf_send(fd,name))return;
  }
 }else if(!strcmp(method,"POST")&&available<=3072){

  memcpy(form,body,available);
  if(qfh_rec_form(fd,headers,form,available,deadline))ag_action(fd,path,form);
  else ag_answer(fd,403,"denied");
  explicit_bzero(form,sizeof form);explicit_bzero(body,available);return;
 }
error:;
 const char *error="{\"ok\":false,\"result\":\"Richiesta non valida o servizio nativo non disponibile\"}";http_reply(fd,503,"application/json",error,strlen(error));
}
#endif
