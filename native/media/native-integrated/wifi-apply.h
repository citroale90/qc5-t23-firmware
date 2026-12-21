/* SPDX-License-Identifier: GPL-3.0-only
 * Apply only the literal profile already on SD, through the existing native
 * controller mailbox. No radio/process control, SD write or credential reply.
 */
#ifndef QC5_NATIVE_WIFI_APPLY_H
#define QC5_NATIVE_WIFI_APPLY_H
static int qfa_command(int fd,const char *name)
{
 if(strcmp(name,"wifi_apply"))return 0;
 const char *message="Configurazione SD non disponibile";int ok=0,dir=-1,file=-1;
 struct qc5_wifi_profile profile={0};char text[8193]={0};
 if(provision_queued||qnf_busy(portal_directory)){message="Configurazione Wi-Fi già in corso";goto done;}
 if(!provision_ready()){message="Controllore Wi-Fi non disponibile";goto done;}
 if(!qc5_sd_mounted(sdroot,0))goto done;
 dir=open(sdroot,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);if(dir<0)goto done;
 file=openat(dir,"config.txt",O_RDONLY|O_NONBLOCK|O_NOFOLLOW|O_CLOEXEC);if(file<0)goto done;
 struct stat st;if(fstat(file,&st)||!S_ISREG(st.st_mode)||st.st_size<0||st.st_size>8192)goto done;
 long bytes=qc5_config_read_fd(file,text,sizeof text);if(bytes<0)goto done;
 int parsed=qc5_wifi_config_profile(text,(unsigned long)bytes,&profile);
 if(parsed<0){message="Configurazione Wi-Fi sulla SD non valida";goto done;}
 if(!parsed){ok=1;message="Nessun nuovo profilo Wi-Fi: rete attuale mantenuta";goto done;}
 long long now=now_ms();if(now<=0)goto done;
 /* Return the HTTP reply before the controller can switch the radio. */
 provision_pending=profile;provision_queued=1;provision_submit_at=now+1000;provision_state="richiesta_ricevuta";
 ok=1;message="Configurazione SD accettata: connessione in verifica";
done:
 if(file>=0)close(file);if(dir>=0)close(dir);memset(text,0,sizeof text);memset(&profile,0,sizeof profile);
 char quoted[256],reply[320];json_string(quoted,sizeof quoted,message);
 int n=snprintf(reply,sizeof reply,"{\"ok\":%s,\"result\":%s}",ok?"true":"false",quoted);
 if(n>0&&(size_t)n<sizeof reply)http_reply(fd,ok?200:503,"application/json",reply,(size_t)n);return 1;
}
#endif
