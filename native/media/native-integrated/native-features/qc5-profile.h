/* SPDX-License-Identifier: GPL-3.0-only
 * The camera ID must match auxiliary.c and record-worker.c. There is no
 * user-supplied directory suffix. Profiles are shared with the native writer.
 */
#ifndef QC5_ARCHIVE_CONFIG_H
#define QC5_ARCHIVE_CONFIG_H
#include "../native-services/settings.h"
static int qnc_directory(void);
static void qnc_tick(void);
static uint64_t qnc_due;
int qc5_archive_id(char id[32]){
#ifdef QC5_REC_FIXTURE
 strcpy(id,"qc5-qc5_001122334455");return 1;
#else
 char mac[20];
 int f=open("/sys/class/net/wlan0/address",O_RDONLY|O_NOFOLLOW|O_CLOEXEC);
 if(f<0)return 0;
 ssize_t n=read(f,mac,sizeof mac);close(f);
 if(n!=18||mac[17]!='\n')return 0;
 strcpy(id,"qc5-qc5_");unsigned at=8;
 for(unsigned i=0;i<17;i++){
  if(i%3==2){if(mac[i]!=':')return 0;continue;}
  unsigned char c=mac[i];if(!isxdigit(c))return 0;
  id[at++]=(char)tolower(c);
 }
 id[at]=0;return at==20;
#endif
}
static int ag_sd_ready(void){
#ifdef QC5_REC_FIXTURE
 return 1;
#else
 if(!qc5_sd_mounted(sdroot,1))return 0;
 int f=open("/sys/bus/platform/devices/13450000.mmc/record_volume_ready",O_RDONLY|O_NOFOLLOW|O_CLOEXEC);
 if(f<0)return 0;
 char b[3];ssize_t n=read(f,b,sizeof b);close(f);
 return n==2&&!memcmp(b,"1\n",2);
#endif
}
static int profile_number(const char *b,const char *k,unsigned def,unsigned hi,unsigned *out){
 char v[16];int r=qcs_literal_get(b,strlen(b),k,v,sizeof v);
 if(!r){*out=def;return 1;}return r>0&&ag_uint(v,0,hi,out);
}
static int qc5_parse_profile(const char *raw,const struct qcs_settings *s,struct ag_profile *a){
 memset(a,0,sizeof *a);
 char host[256],target[16],path[256];size_t n=strlen(raw);
 #define READ(k,d) if(qcs_literal_get(raw,n,k,d,sizeof d)<0)return 0
 READ("RECORD_TARGET",target);
 a->target=(!*target||!strcmp(target,"sd"))?AG_SD:!strcmp(target,"smb")?AG_SMB:!strcmp(target,"ftp")?AG_FTP:AG_INVALID;
 if(a->target==AG_INVALID)return 0;
 READ("SMB_HOST",host);READ("SMB_USER",a->smb.user);READ("SMB_PASSWORD",a->smb.pass);
 READ("SMB_DOMAIN",a->smb.domain);READ("SMB_SHARE",a->smb.share);
 READ("FTP_HOST",a->ftp.host);READ("FTP_USER",a->ftp.user);READ("FTP_PASSWORD",a->ftp.pass);
 READ("SMB_PATH",a->smb.path);READ("FTP_PATH",a->ftp.path);
 #undef READ
 int r=qcs_literal_get(raw,n,"RECORD_PATH",path,sizeof path);
 if(r<0)return 0;if(!r)strcpy(path,"recordings");
 char *colon=strrchr(host,':');a->smb.port=445;
 if(colon){*colon++=0;if(!ag_uint(colon,1,65535,&a->smb.port))return 0;}
 if(strlen(host)>=sizeof a->smb.host)return 0;
 strcpy(a->smb.host,host);
 if(a->target==AG_SMB)strcpy(a->smb.path,path);
 if(a->target==AG_FTP)strcpy(a->ftp.path,path);
 a->mode=s->continuous?2:s->motion?1:0;a->post=s->post;a->sensitivity=s->sensitivity;a->seconds=60;
 return profile_number(raw,"RECORD_FTP_PORT",21,65535,&a->ftp.port)&&a->ftp.port&&
  profile_number(raw,"RECORD_IO_TIMEOUT",8,60,&a->timeout)&&a->timeout&&
  profile_number(raw,"RECORD_REV",0,UINT_MAX-1,&a->rev);
}
int ag_load(struct ag_profile *a){
 int dir=qnc_directory();if(dir<0)return 0;
 char raw[8193];struct qcs_settings s;
 int ok=qcs_read(dir,raw,&s)>=0&&qc5_parse_profile(raw,&s,a);
 close(dir);explicit_bzero(raw,sizeof raw);return ok;
}
static int qc5_save_legacy(int dir,const char *raw,struct qcs_settings *s){
 unsigned rev;char suffix[48];
 if(!profile_number(raw,"RECORD_REV",0,UINT_MAX-2,&rev))return 0;
 snprintf(suffix,sizeof suffix,"RECORD_REV=%u\n",rev+1);
 return qcs_store_with_profile(dir,raw,s,suffix,0);
}
static int ag_store(struct ag_profile *a,unsigned rev){
 int dir=qnc_directory();if(dir<0)return 0;
 int lock=qcs_lock(dir),ok=0;unsigned current;
 char raw[8193],buf[4096],host[256]="";struct qcs_settings s;struct qfs_status state;
 if(lock<0||qcs_read(dir,raw,&s)<0||!profile_number(raw,"RECORD_REV",0,UINT_MAX-2,&current)||current!=rev)goto done;
 const struct ag_endpoint *m=&a->smb,*t=&a->ftp;
 if(*m->host)snprintf(host,sizeof host,"%s:%u",m->host,m->port);
 int n=snprintf(buf,sizeof buf,
  "RECORD_TARGET=%s\nRECORD_REV=%u\nRECORD_EXPORT_EXISTING=0\n"
  "RECORD_PATH=\"%s\"\nSMB_HOST=\"%s\"\nSMB_USER=\"%s\"\nSMB_SHARE=\"%s\"\nSMB_DOMAIN=\"%s\"\nSMB_PASSWORD=\"%s\"\nSMB_PATH=\"%s\"\n"
  "FTP_HOST=\"%s\"\nFTP_USER=\"%s\"\nFTP_PASSWORD=\"%s\"\nFTP_PATH=\"%s\"\nRECORD_FTP_PORT=%u\n",
  ag_kind(a->target),a->rev,a->target==AG_SMB?m->path:a->target==AG_FTP?t->path:"",
  host,m->user,m->share,m->domain,m->pass,m->path,t->host,t->user,t->pass,t->path,t->port);
 s.motion=a->mode==1;s.continuous=a->mode==2;s.post=a->post;s.sensitivity=a->sensitivity;
 if(n<=0||(size_t)n>=sizeof buf)goto done;
 ok=qcs_store_with_profile(dir,raw,&s,buf,1);
done:
 explicit_bzero(raw,sizeof raw);explicit_bzero(buf,sizeof buf);
 if(lock>=0)close(lock);close(dir);
 if(!ok)return 0;
 qnc_due=0;qnc_tick();
 return qfh_exchange(QFS_STATUS,0,&state)&&state.motion==s.motion&&state.continuous==s.continuous&&state.sensitivity==s.sensitivity;
}
#endif
