/* SPDX-License-Identifier: GPL-3.0-only
 * Native setup adapter. Reuses the production form validator, private
 * credential mailbox, localized page and captive DNS. No vendor IPC.
 */
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/utsname.h>
#include <time.h>
#include <unistd.h>
#include "../network-native/network-files.h"
#include "../network-native/http-core.generated.h"
static const char *frontend_run="/run/qc5-native-network";
#define QCI_DIRECTORY frontend_run
#define QCI_FRONTEND_ONLY
#include "media-handoff.h"
#include "media-status.h"
#include "frontend-feature-info.h"
#include "white-led-control.h"
#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif
static char sdroot[512]="/mnt/sda0";
static int portal_directory=-1;
static volatile sig_atomic_t portal_quit;
static int qc5_native_station_matches(const struct qc5_wifi_profile *p){(void)p;return 0;}
static int qc5_native_portal_ap(void)
{char phase[32];return qnf_read(portal_directory,"wifi-phase",phase,sizeof phase)==8&&!strcmp(phase,"hotspot\n");}
static int qc5_native_portal_busy(void){return qnf_busy(portal_directory);}
static int qc5_native_qr_ready(void)
{char state[64],extra;unsigned long long stamp=0;long long now=now_ms();
 return qc5_native_portal_ap()&&qnf_read(portal_directory,"qr-state",state,sizeof state)>0&&
  sscanf(state,"QQ73_READY %llu %c",&stamp,&extra)==1&&stamp&&now>0&&stamp/1000u<=(unsigned long long)now&&(unsigned long long)now-stamp/1000u<3000;}
#define QC5_NATIVE_PORTAL 1
#include "qc5_provision.h"
#include "qc5_captive.h"
static int qdf_command(int fd,const char *name);
static unsigned qdf_busy(void);
static void qdf_cancel(void);
#include "native-features/feature-http.h"
#include "native-continuous/daynight-frontend.h"
#include "native-continuous/heartbeat.h"
#include "native-services/settings-http.h"
#include "wifi-apply.h"
#include "native-services/hostname-http.h"
static int qfh_feature_ready(void){struct qfs_status s;return qfh_exchange(QFS_STATUS,0,&s);}
static int qfh_ptz_ready(void){return qfh_motor_open();}
static int qfh_ptz_calibrated(void){return qfh_motor_fd>=0&&qph_motor.homed;}
static int qfh_ptz_busy(void){return qdf_busy()||(qfh_motor_fd>=0&&(qph_busy()||qph_motor.hw.busy));}
static unsigned qfh_ptz_error(void){return qfh_motor_fd>=0?qph_motor.error:0;}

static void portal_signal(int sig){(void)sig;portal_quit=1;}
static void portal_asset(int fd,int assets,const char *name,const char *type)
{
 int file=openat(assets,name,O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);struct stat st;
 if(file<0||fstat(file,&st)||!S_ISREG(st.st_mode)||st.st_size<=0||st.st_size>131072){if(file>=0)close(file);http_reply(fd,404,"text/plain","Not found",9);return;}
 char header[256];int n=snprintf(header,sizeof header,"HTTP/1.1 200 OK\r\nContent-Type: %s\r\nContent-Length: %lld\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\nConnection: close\r\n\r\n",type,(long long)st.st_size);
 if(n<=0||(size_t)n>=sizeof header||send_all(fd,header,(size_t)n)){close(file);return;}
 char block[2048];off_t left=st.st_size;long long deadline=now_ms()+3000;
 while(left&&now_ms()<deadline){ssize_t bytes=read(file,block,left<(off_t)sizeof block?(size_t)left:sizeof block);if(bytes<0&&errno==EINTR)continue;if(bytes<=0||send_all(fd,block,(size_t)bytes))break;left-=bytes;}
 close(file);
}
static void portal_client(int fd,int assets)
{
 char request[4096];size_t used=0;char *end=NULL;long long deadline=now_ms()+1500;
 while(used<sizeof request-1&&now_ms()<deadline){
  struct pollfd p={fd,POLLIN,0};if(poll(&p,1,100)<=0)continue;
  ssize_t n=recv(fd,request+used,sizeof request-1-used,MSG_DONTWAIT);
  if(n<0&&(errno==EINTR||errno==EAGAIN))continue;if(n<=0)break;
  if(memchr(request+used,0,(size_t)n))goto invalid;used+=(size_t)n;request[used]=0;
  end=strstr(request,"\r\n\r\n");if(end)break;
 }
 if(!end||used>sizeof request-1)goto invalid;
 char *first=strstr(request,"\r\n");if(!first||first>end)goto invalid;
 char method[8],path[160],version[16],extra;*first=0;
 if(sscanf(request,"%7s %159s %15s %c",method,path,version,&extra)!=3||(strcmp(version,"HTTP/1.1")&&strcmp(version,"HTTP/1.0"))||path[0]!='/')goto invalid;
 if(strchr(path,'#'))goto invalid;
 if(!strcmp(method,"GET")&&(!strcmp(path,"/media")||!strcmp(path,"/live.h264"))){
  *first='\r';
  if(used!=(size_t)(end+4-request))goto invalid;
  if(!qci_delegate(fd,request,(unsigned)used))http_reply(fd,503,"text/plain","Media unavailable",17);
  return;
 }
 if(!strncmp(path,"/api/rec/",9)||!strncmp(path,"/api/motion/",12)){qnc_handle(fd,method,path,first+2,end+4,used-(size_t)(end+4-request),deadline);return;}
 if(!strcmp(path,"/api/system/hostname")){qhh_handle(fd,method,first+2,end+4,used-(size_t)(end+4-request),deadline);return;}
 if(!strcmp(method,"POST")){
  if(strcmp(path,"/setup/wifi")){http_reply(fd,404,"text/plain","Not found",9);return;}
  char form[513];size_t available=used-(size_t)(end+4-request);if(available>512)goto invalid;memcpy(form,end+4,available);provision_post(fd,first+2,form,available,deadline);return;
 }
 if(strcmp(method,"GET")){http_reply(fd,405,"text/plain","GET or POST required",20);return;}
 if(used!=(size_t)(end+4-request))goto invalid;
 char *arguments=strchr(path,'?');if(arguments)*arguments++=0;
 if(!strcmp(path,"/cgi-bin/webui")){
  char command[64];if(arguments&&query(arguments,"command",command,sizeof command)==1&&!strcmp(command,"sysinfo"))qfi_sysinfo(fd,portal_directory);
  else if(arguments&&query(arguments,"command",command,sizeof command)==1&&qfa_command(fd,command)){}
  else if(arguments&&query(arguments,"command",command,sizeof command)==1&&qnc_command(fd,command)){}
  else if(arguments&&query(arguments,"command",command,sizeof command)==1&&qdf_command(fd,command)){}
  else if(arguments&&query(arguments,"command",command,sizeof command)==1&&qfh_command(fd,command,arguments)){}
  else {static const char unavailable[]="{\"ok\":false,\"result\":\"Native control not ready\"}";http_reply(fd,503,"application/json",unavailable,sizeof unavailable-1);}
  return;
 }
 if(!strcmp(path,"/setup/status")){
  if(qc5_native_portal_ap())provision_portal_touch();provision_status(fd);return;
 }
 if(!strcmp(path,"/setup/networks")){if(qc5_native_portal_ap())provision_portal_touch();provision_networks(fd);return;}
 if(!strcmp(path,"/setup")||!strcmp(path,"/")){
  if(qc5_native_portal_ap())provision_portal_touch();portal_asset(fd,assets,!strcmp(path,"/")&&!qc5_native_portal_ap()?"index.html":"setup.html","text/html; charset=utf-8");return;
 }
 if(!strcmp(path,"/setup.js")){portal_asset(fd,assets,"setup.js","text/javascript; charset=utf-8");return;}
 static const char *const scripts[]={"media.js","listen.js","talk.js","talk-worklet.js","record.js","motion.js","record-playback.js"};
 if(!strcmp(path,"/live.html")){portal_asset(fd,assets,"live.html","text/html; charset=utf-8");return;}
 for(unsigned i=0;i<sizeof scripts/sizeof *scripts;i++)if(!strcmp(path+1,scripts[i])){portal_asset(fd,assets,scripts[i],"text/javascript; charset=utf-8");return;}
 if(captive_main_client(fd))captive_redirect(fd);else http_reply(fd,404,"text/plain","Not found",9);return;
invalid:http_reply(fd,400,"text/plain","Invalid request",15);
}
int main(int argc,char **argv)
{
 /* Test-only variant has explicit loopback high ports and never applies
  * addresses, invokes a shell or changes a radio. Production is kernel gated. */
 const char *run="/run/qc5-native-network",*assets_path="/usr/share/qc5/www";unsigned port=80;
#ifdef QC5_PORTAL_HOST_TEST
 if(argc!=6)return 64;run=argv[1];assets_path=argv[2];port=(unsigned)strtoul(argv[3],NULL,10);
 unsigned dns=(unsigned)strtoul(argv[4],NULL,10);if(port<1024||port>65535||dns<1024||dns>65535||strlen(argv[5])>=sizeof sdroot)return 64;
 strcpy(sdroot,argv[5]);captive_address="127.0.0.1";captive_http_port=port;captive_dns_port=dns;
#else
 (void)argv;struct utsname kernel;if(argc!=1||geteuid()||uname(&kernel)||strcmp(kernel.release,"7.3.1-qc5-sd-tiny"))return 65;
#endif
 if(strlen(run)>=sizeof provision_run)return 66;
 frontend_run=run;portal_directory=qnf_directory(run);if(portal_directory<0)return 66;strcpy(provision_run,run);
 int assets=open(assets_path,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);if(assets<0)return 67;
 char nonce[17];if(qc5_random_hex(nonce))return 68;memcpy(provision_token,nonce,16);
 if(qc5_random_hex(nonce))return 68;memcpy(provision_token+16,nonce,17);memset(nonce,0,sizeof nonce);provisioning=1;
 int listener=socket(AF_INET,SOCK_STREAM,0);if(listener<0)return 69;int one=1;
 setsockopt(listener,SOL_SOCKET,SO_REUSEADDR,&one,sizeof one);
 struct sockaddr_in address={.sin_family=AF_INET,.sin_port=htons((uint16_t)port)};
#ifdef QC5_PORTAL_HOST_TEST
 address.sin_addr.s_addr=htonl(INADDR_LOOPBACK);captive_main_listener("127.0.0.1",port);
#else
 address.sin_addr.s_addr=htonl(INADDR_ANY);captive_main_listener("0.0.0.0",port);
#endif
 if(fcntl(listener,F_SETFL,O_NONBLOCK)||fcntl(listener,F_SETFD,FD_CLOEXEC)||bind(listener,(struct sockaddr*)&address,sizeof address)||listen(listener,4))return 69;
 signal(SIGTERM,portal_signal);signal(SIGINT,portal_signal);signal(SIGPIPE,SIG_IGN);
 puts("QC5_NATIVE_PORTAL_READY");fflush(stdout);
 uint64_t health_due=0,health_sequence=0;
 while(!portal_quit){
  nas_reap();qfh_tick();qdf_tick();qnc_tick();uint64_t health_now=(uint64_t)now_ms()*1000;
  if(health_now>=health_due){if(!qhb_publish(portal_directory,"frontend-health",health_now,&health_sequence))break;health_due=health_now+1000000;}provision_tick();captive_update(qc5_native_portal_ap());
  struct pollfd fds[2]={{listener,POLLIN,0},{captive_dns,POLLIN,0}};
  int ready=poll(fds,2,100);if(ready<0&&errno!=EINTR)break;
  if(fds[1].revents&POLLIN)captive_dns_client();
  if(fds[0].revents&POLLIN){int client=accept(listener,NULL,NULL);if(client>=0){fcntl(client,F_SETFD,FD_CLOEXEC);portal_client(client,assets);close(client);}}
 }
 captive_close();close(listener);close(assets);close(portal_directory);memset(provision_token,0,sizeof provision_token);return 0;
}
