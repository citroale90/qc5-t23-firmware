/* Synthetic fixture. Private working directory, no camera or NAS paths. */
#define _GNU_SOURCE
#include <sys/stat.h>
#include <unistd.h>
#include <assert.h>
#include <string.h>
#define QC5_REC_FIXTURE
#include "nas-play.c"
#include <dirent.h>
#include "feature-abi.h"
static char sdroot[512]="card";
static int qnc_directory(void){return open(sdroot,O_RDONLY|O_DIRECTORY|O_NOFOLLOW);}
static void qnc_tick(void){}
static int qfh_exchange(unsigned op,unsigned value,struct qfs_status *s){
 struct ag_profile a;
 if(!ag_load(&a))return 0;
 s->motion=a.mode==1;s->continuous=a.mode==2;s->sensitivity=a.sensitivity;return 1;
}
#include "fixture-sd.h"
static char provision_token[]="fake";
static int response;
static char answer[12500];
static void http_reply(int fd,int status,const char *type,const char *body,size_t n){
 response=status;assert(n<sizeof answer);memcpy(answer,body,n);answer[n]=0;
}

#include "admin.h"
#include "sd-index.h"

static void act(const char *op,const char *args,int status){
 char body[3073];struct ag_profile a={0};
 snprintf(body,sizeof body,"token=fake%s%s",*args?"&":"",args);
 int pair[2];assert(!socketpair(AF_UNIX,SOCK_STREAM,0,pair));
 response=0;ag_action(pair[0],op,body);
 close(pair[0]);close(pair[1]);assert(response==status);
}
static void request(int kind,unsigned bytes,unsigned rev,const char *key,int yes){
 int p[2];assert(!socketpair(AF_UNIX,SOCK_STREAM,0,p));
 nas_request(p[1],kind,kind?"file=QC5-00000000000004d2-0000000000000001.mkv":NULL,bytes,rev);
 close(p[1]);char b[300001];int pos=0,n;
 while((n=read(p[0],b+pos,sizeof b-pos-1))>0)pos+=n;
 b[pos]=0;close(p[0]);assert(waitpid(worker,NULL,0)>0);worker=0;
 assert((strstr(b,"HTTP/1.1 200")!=NULL)==yes);
 if(key)assert(strstr(b,key));if(kind==1&&yes)assert(strlen(strstr(b,"\r\n\r\n")+4)==246126);
}

#define FOLDERS "/api/rec/folders"
#define FVIEW "rev=4&target=smb&host=127.0.0.1&port=445&share=fixture&user=fixture&path="
static void folder_test(const char *args,const char *expected,const char *absent){
 int pair[2];char body[3073];assert(!socketpair(AF_UNIX,SOCK_STREAM,0,pair));
 int len=snprintf(body,sizeof body,"token=fake&%s",args);assert(len>0&&len<sizeof body);
 response=0;ag_action(pair[1],FOLDERS,body);
 assert(!response&&worker>0);close(pair[1]);
 char b[13500];int pos=0,n;
 while((n=read(pair[0],b+pos,sizeof b-pos-1))>0)pos+=n;
 b[pos]=0;close(pair[0]);int status=0;
 assert(waitpid(worker,&status,0)>0&&WIFEXITED(status)&&WEXITSTATUS(status)==0);worker=0;
 const char *secret=getenv("TEST_SECRET");
 assert(strstr(b,expected)&&!strstr(b,secret?secret:"unused")&&!strstr(b,absent));
}
static void check_folders(const char *encoded){
 struct ag_profile before,after;
 assert(ag_load(&before));
 assert(!ag_folder_name("\xe0\x80\x80")&&!ag_folder_name("abc\n")&&!ag_folder_name("\xed\xa0\x80"));
 assert(!ag_folder_name("..")&&!ag_folder_name("bad\"")&&!ag_folder_name(".hidden")&&ag_folder_name("Città"));
 char bad[]="token=invalid";ag_action(-1,FOLDERS,bad);assert(response==403);
 act(FOLDERS,"rev=3&target=smb",409);act(FOLDERS,FVIEW "&mode=1",400);
 act(FOLDERS,FVIEW "%2e%2e%2fother",400);act(FOLDERS,FVIEW "clips&after=../",400);
 act(FOLDERS,FVIEW "clips&domain=other",400);
 act(FOLDERS,"rev=4&target=smb&host=127.0.0.1&port=446&share=fixture&user=fixture",400);
 act(FOLDERS,"rev=4&target=smb&host=127.0.0.1&port=445&share=other&user=fixture",400);
 act(FOLDERS,"rev=4&target=smb&host=127.0.0.1&port=445&share=fixture&user=other",400);
 act(FOLDERS,"rev=4&target=smb&host=127.0.0.2&port=445&share=fixture&user=fixture",400);
 act(FOLDERS,"rev=4&target=ftp&host=127.0.0.1&port=445&share=fixture&user=fixture",400);
 folder_test(FVIEW,"\"folders\":[\"clips\",\"rooms\"]",".hidden");
 folder_test(FVIEW "clips","\"folders\":[\"qc5-qc5_001122334455\"]","QC5-");
 folder_test(FVIEW "clips%2Fqc5-qc5_001122334455","\"folders\":[]",".mkv");
 folder_test(FVIEW "rooms","\"more\":true,\"folders\":[\"A00\",\"A01\"","A32");
 folder_test(FVIEW "rooms&after=A31","\"more\":false,\"folders\":[\"A32\",\"A33\",\"Città & Mare\"]","A31");
 folder_test(FVIEW "rooms%2FCitt%C3%A0+%26+Mare","\"folders\":[]","QC5-");
 folder_test(FVIEW "missing","\"error\":\"folder\"","QC5-");
 char draft[1024];snprintf(draft,sizeof draft,FVIEW "clips&pass=%s",encoded);
 folder_test(draft,"\"folders\":[\"qc5-qc5_001122334455\"]","QC5-");
 assert(ag_load(&after)&&!memcmp(&before,&after,sizeof before));
 puts("PASS SMB3 folders root nested empty UTF8 cursor private unchanged");
}

#define FTARGET "target=ftp&host=127.0.0.1&port=21561&user=fixture&path="
#define FROOT "rev=4&" FTARGET
static void check_ftp_folders(void){
 struct ag_profile before,after;
 assert(ag_load(&before));
 act(FOLDERS,"rev=3&" FTARGET,409);
 act(FOLDERS,FROOT "&domain=other",400);
 act(FOLDERS,FROOT "&share=other",400);
 act(FOLDERS,FROOT "x&pass=abcd%0d%0a",403);
 act(FOLDERS,FROOT "a%2f%2e%2e%2fb",400);
 act(FOLDERS,FROOT "clips&after=../",400);
 act(FOLDERS,"rev=4&target=ftp&host=127.0.0.2&port=21561&user=fixture",400);
 act(FOLDERS,"rev=4&target=ftp&host=127.0.0.1&port=21562&user=fixture",400);
 act(FOLDERS,"rev=4&target=ftp&host=127.0.0.1&port=21561&user=other",400);
 folder_test(FROOT,"\"folders\":[\"clips\",\"rooms\"]","hidden");
 folder_test(FROOT "clips","\"folders\":[\"qc5-qc5_001122334455\"]","QC5-");
 folder_test(FROOT "clips%2Fqc5-qc5_001122334455","\"folders\":[]",".mkv");
 folder_test(FROOT "rooms","\"more\":true,\"folders\":[\"A00\",\"A01\"","A32");
 folder_test(FROOT "rooms&after=A31","\"more\":false,\"folders\":[\"A32\",\"A33\",\"Città & Mare\"]","A31");
 folder_test(FROOT "rooms%2FCitt%C3%A0+%26+Mare","\"folders\":[]","QC5-");
 folder_test(FROOT "missing","\"error\":\"folder\"","QC5-");
 folder_test(FROOT "unsupported","\"error\":\"listing\"","QC5-");
 folder_test(FROOT "interrupted","\"error\":\"listing\"","partial");
 folder_test(FROOT "pasv","\"folders\":[\"fallback\"]","QC5-");
 assert(ag_load(&after)&&!memcmp(&before,&after,sizeof before));
 puts("PASS FTP folders EPSV PASV root nested UTF8 empty cursor rejected unchanged");
}
#define BASE "sensitivity=56&post=7&seconds=60&"
#define SAVE "/api/rec/save"
int main(int argc,char **argv){
 assert(argc==2);umask(077);int ftp=!strcmp(argv[1],"ftp");
 assert(!mkdir("card",0700));FILE *f=fopen("card" "/config.txt","w");assert(f);fputs("RECORD_TARGET=sd\nIR_MODE=night\nCUSTOM=untouched\nNTP_ENABLE=0\n",f);fclose(f);
 ag_action(-1,SAVE,(char[1]){0});assert(response==403);
 char bad[]="token=invalid";ag_action(-1,"/api/rec/settings",bad);assert(response==403);
 act("/api/rec/settings","",200);act("/api/rec/settings","token=fake",403);
 act("/api/rec/change-code","",403);
 act(SAVE,"rev=0&code=double",400);act(SAVE,"rev=0&target=sd%00",403);
 act(SAVE,"rev=0&target=sd&mode=1&" BASE "path=",200);
 act(SAVE,"rev=0&target=sd&mode=2&" BASE "path=",409);
 act(SAVE,"rev=1&target=ftp&mode=1&" BASE "host=127.0.0.1&port=21&user=fixture&path=../x&pass=x",400);
 assert(!mkdir("card/qc5-recordings",0700));
 const char *path="card/qc5-recordings/QC5-0000000000000000-0000000000000001.mkv";
 f=fopen(path,"w");assert(f);fputs("12345",f);fclose(f);
 act("/api/rec/delete","rev=1&source=sd&bytes=7&file=QC5-0000000000000000-0000000000000001.mkv",400);
 act("/api/rec/delete","rev=1&source=sd&bytes=5&file=../file",400);assert(!access(path,F_OK));
 act("/api/rec/delete","rev=1&source=sd&bytes=5&file=QC5-0000000000000000-0000000000000001.mkv",200);
 assert(access(path,F_OK));
 /* Three pages, with matching timestamps. Ignore symlinks, partial files and unrelated files. */
 for(unsigned i=0;i<137;i++){
  char p[128];snprintf(p,sizeof p,"card/qc5-recordings/QC5-%016x-%016x.mkv",123,i);
  int fd=open(p,O_CREAT|O_EXCL|O_WRONLY,0600);assert(fd>=0&&write(fd,"x",1)==1);
  struct timespec t[2]={{1700000000,0},{1700000000,0}};assert(!futimens(fd,t));close(fd);
 }
 assert(!symlink("ignored","card/qc5-recordings/QC5-000000000000007b-0000000000000089.mkv"));
 f=fopen("card/qc5-recordings/x.part","w");assert(f);fputs("x",f);fclose(f);
 unsigned total=0;char cursor[100]={0};
 for(int page=0;page<3;page++){
  assert(ag_sd_index(0,page?cursor:NULL)&&response==200);
  const char *q=answer;unsigned seen=0;
  while((q=strstr(q,"\"name\":\""))){
   q+=8;char expected[56];snprintf(expected,sizeof expected,"QC5-%016x-%016x.mkv",123,136-total);
   assert(!strncmp(q,expected,41));++seen;++total;
  }
  assert(seen==(page==2?9:64));
  if(page<2)assert(sscanf(strstr(answer,"\"next\":\"")+8,"%79[^\"]",cursor+7)==1);
  else assert(strstr(answer,"\"truncated\":false,\"next\":\"\""));
  memcpy(cursor,"before=",7);
 }
 assert(total==137&&!ag_sd_index(0,"before=123-../anything"));
 assert(!access("card/qc5-recordings/x.part",F_OK));
 puts("PASS SD 137 clips / 3 pages with identical time");
 char args[1024];const char *secret=ftp?"unused":getenv("TEST_SECRET");assert(secret);
 char enc[256]={0};for(int i=0;secret[i]&&i<80;i++)sprintf(enc+3*i,"%%%02x",(unsigned char)secret[i]);
 snprintf(args,sizeof args,"rev=1&target=%s&mode=2&" BASE "host=127.0.0.1&port=%u&share=fixture&user=fixture&path=clips&pass=%s",argv[1],ftp?21561:445,enc);
 if(ftp)folder_test("rev=1&" FTARGET "clips&pass=unused","\"folders\":[\"qc5-qc5_001122334455\"]","QC5-");
 act(SAVE,args,200);act("/api/rec/settings","",200);assert(!strstr(answer,secret));
 act(SAVE,"rev=2&target=sd&mode=0&" BASE "path=",200);
 args[4]='3';strstr(args,"pass=")[5]=0;act(SAVE,args,200);
 args[4]='4';strstr(args,"127.0.0.1")[8]='2';act(SAVE,args,400);
 struct ag_profile a;
 assert(ag_load(&a)&&a.rev==4&&a.mode==2&&a.seconds==60&&a.post==7&&a.sensitivity==56&&a.target==(ftp?AG_FTP:AG_SMB));
 char raw[8193];struct qcs_settings parsed;int dir=qnc_directory();assert(dir>=0);
 assert(qcs_read(dir,raw,&parsed)==1&&parsed.continuous&&!parsed.motion&&parsed.ir==1&&!parsed.ntp);
 assert(strstr(raw,"CUSTOM=untouched\n")&&strstr(raw,"RECORD_EXPORT_EXISTING=0\n")&&strstr(raw,"RECORD_PATH=\"clips\"\n"));
 assert(!strstr(answer,secret));close(dir);
 if(!ftp)check_folders(enc);else check_ftp_folders();
 request(0,0,4,"QC5-00000000000004d2-0000000000000001.mkv",1);
 request(2,246126,3,NULL,0);request(2,246125,4,NULL,0);
 request(1,0,4,"video/x-matroska",1);request(2,246126,4,"deleted",1);
 request(0,0,4,"QC5-00000000000004d2-0000000000000002.mkv",1);
 assert(access("card" "/admin165",F_OK)!=0);
 puts("PASS QC5-R50 no code, session token, rejected obsolete fields, no key file");
 puts("PASS isolated settings, SD delete, list, size, stale, playback, delete");
}
