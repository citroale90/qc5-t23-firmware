/* SPDX-License-Identifier: GPL-3.0-only
 * Existing WebUI schema with measured native service readiness. No fixed IP,
 * unit serial, vendor process or claim that an absent service is available.
 */
#ifndef QC5_NATIVE_FRONTEND_INFO_H
#define QC5_NATIVE_FRONTEND_INFO_H
#include <sys/sysinfo.h>
#include "wifi-status.h"
static int qfh_feature_ready(void);
static int qfh_ptz_ready(void);
static int qfh_ptz_calibrated(void);
static int qfh_ptz_busy(void);
static unsigned qfh_ptz_error(void);
static unsigned qdf_ready(void);
static unsigned qdf_mode(void);
static unsigned qdf_night(void);
static unsigned qdf_error(void);
static void qfi_identity(char out[32])
{
 strcpy(out,"qc5_native");int fd=open("/sys/class/net/wlan0/address",O_RDONLY|O_NOFOLLOW|O_CLOEXEC);if(fd<0)return;
 char text[32];ssize_t n=read(fd,text,sizeof text);close(fd);if(n!=18||text[17]!='\n')return;
 unsigned at=4;memcpy(out,"qc5_",4);
 for(unsigned i=0;i<17;i++){if(i%3==2){if(text[i]!=':')goto bad;}else{if(!isxdigit((unsigned char)text[i]))goto bad;out[at++]=(char)tolower((unsigned char)text[i]);}}
 out[at]=0;return;
bad:strcpy(out,"qc5_native");
}
static unsigned long long qfi_available(unsigned long long total,unsigned long long fallback)
{
 FILE *f=fopen("/proc/meminfo","r");if(!f)return fallback;char line[128];unsigned long long value=fallback;
 while(fgets(line,sizeof line,f))if(sscanf(line,"MemAvailable: %llu kB",&value)==1)break;
 fclose(f);return value<=total?value:fallback;
}
static void qfi_sysinfo(int fd,int directory)
{
 struct qmi_state media;int ready=qmi_read(directory,&media);struct sysinfo system={0};int measured=!sysinfo(&system);
 struct sockaddr_in address;socklen_t len=sizeof address;char ip[INET_ADDRSTRLEN]="?",id[32],state[96]="",phase[32]="";
 if(!getsockname(fd,(void*)&address,&len)&&address.sin_family==AF_INET)(void)inet_ntop(AF_INET,&address.sin_addr,ip,sizeof ip);
 qfi_identity(id);qnf_read(directory,"wifi-native-state",state,sizeof state);
 qnf_read(directory,"wifi-phase",phase,sizeof phase);
 struct qws_status network=qws_status(phase,state);
 int ptz=qfh_ptz_ready();int calibrated=ptz&&qfh_ptz_calibrated();int busy=ptz&&qfh_ptz_busy();
 char rtsp_state[32],rtsp_url[96]="";int rtsp_ready=ready&&qnf_read(directory,"rtsp-state",rtsp_state,sizeof rtsp_state)>0&&!strcmp(rtsp_state,"QRT73_READY\n");
 if(rtsp_ready)snprintf(rtsp_url,sizeof rtsp_url,"rtsp://%s:8554/live",ip);
 char json[1536];int n=snprintf(json,sizeof json,
  "{\"ok\":true,\"ip\":\"%s\",\"hack\":\"QC5 native 7.3.1\",\"CAM_ID\":\"%s\",\"CAM_NAME\":\"VeePai QC5\","
  "\"uptime\":\"%llu s\",\"mem_total_kb\":%llu,\"mem_free_kb\":%llu,\"mem_available_kb\":%llu,"
  "\"adapter\":{\"bridge\":%s,\"video\":%s,\"ptz_ready\":%s,\"presets_ready\":%s,\"calibration_supported\":true,\"calibration_required\":%s,\"ptz_busy\":%s,\"ptz_error\":%u,\"ir_auto_ready\":%s,\"daynight_mode\":%u,\"night\":%u,\"daynight_error\":%u,\"wifi\":\"%s\",\"local_setup\":\"%s\"},"
  "\"rtsp\":{\"available\":%s,\"url\":\"%s\"},\"rtsp_url\":\"%s\",\"RTSP_URL\":\"%s\",\"intercom\":{\"available\":%s},\"recording\":{\"available\":%s},\"native_encoded_frames\":%llu}",
  ip,id,(unsigned long long)(measured?system.uptime:0),
  measured?(unsigned long long)system.totalram*system.mem_unit/1024:0,
  measured?(unsigned long long)system.freeram*system.mem_unit/1024:0,
  qfi_available(measured?(unsigned long long)system.totalram*system.mem_unit/1024:0,measured?(unsigned long long)system.freeram*system.mem_unit/1024:0),
  ready?"true":"false",ready?"true":"false",ptz?"true":"false",calibrated?"true":"false",ptz&&!calibrated?"true":"false",busy?"true":"false",qfh_ptz_error(),qdf_ready()?"true":"false",qdf_mode(),qdf_night(),qdf_error(),network.wifi,network.setup,
  rtsp_ready?"true":"false",rtsp_url,rtsp_url,rtsp_url,ready&&(media.flags&QMI_TALK)?"true":"false",qfh_feature_ready()?"true":"false",(unsigned long long)(ready?media.frames:0));
 if(n<=0||(size_t)n>=sizeof json){http_reply(fd,503,"application/json","{\"ok\":false}",12);return;}
 http_reply(fd,200,"application/json",json,(size_t)n);
}
#endif
