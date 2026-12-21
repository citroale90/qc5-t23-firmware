/* Completed SD files only. Match the remote catalog cursor contract.
 * Keep one bounded page in memory. An incomplete scan is never a full list. */
#include <time.h>
struct ag_sd_item { char name[42]; uint64_t date,bytes; };
static int ag_newer(const struct ag_sd_item *a,const struct ag_sd_item *b){
 return a->date==b->date ? strcmp(a->name,b->name)>0 : a->date>b->date;
}
static int ag_sd_index(int fd,const char *args){
 enum { CAP=64 };
 struct ag_sd_item page[CAP+1],before={0};unsigned count=0;
 if(args){
  if(strncmp(args,"before=",7))return 0;
  args+=7;size_t n=strspn(args,"0123456789");
  if(n<1||n>14||args[n]!='-'||!qrf_name(args+n+1))return 0;
  before.date=strtoull(args,NULL,10);strcpy(before.name,args+n+1);
 }
 int d=qrf_directory();
 if(d<0&&errno!=ENOENT)return 0;
 if(d>=0){
  DIR *dir=fdopendir(d);if(!dir){close(d);return 0;}
  struct timespec start,now;int complete=0;
  if(clock_gettime(CLOCK_MONOTONIC,&start)){closedir(dir);return 0;}
  for(;;){
   errno=0;struct dirent *entry=readdir(dir);
   if(!entry){complete=!errno;break;}
   if(clock_gettime(CLOCK_MONOTONIC,&now)||(now.tv_sec-start.tv_sec)*1000+(now.tv_nsec-start.tv_nsec)/1000000>=1200)break;
   if(!qrf_name(entry->d_name))continue;
   struct stat st;
   if(fstatat(d,entry->d_name,&st,AT_SYMLINK_NOFOLLOW))break;
   if(!S_ISREG(st.st_mode)||st.st_uid!=geteuid()||st.st_nlink!=1||
      st.st_size<=0||(uint64_t)st.st_size>64u*1024u*1024u)continue;
   struct ag_sd_item item={.bytes=st.st_size,.date=st.st_mtime>0?(uint64_t)st.st_mtime*1000:0};
   strcpy(item.name,entry->d_name);
   if(args&&!ag_newer(&before,&item))continue;
   unsigned pos=count<CAP?count:CAP;
   while(pos&&ag_newer(&item,&page[pos-1])){page[pos]=page[pos-1];--pos;}
   page[pos]=item;if(count<=CAP)++count;
  }
  if(closedir(dir)||!complete)return 0;
 }
 char buf[12000],cursor[80]="";size_t used=0;
 if(count>CAP)snprintf(cursor,sizeof cursor,"%llu-%s",(unsigned long long)page[CAP-1].date,page[CAP-1].name);
 #define SD_ADD(...) do{int n=snprintf(buf+used,sizeof buf-used,__VA_ARGS__);if(n<0||(size_t)n>=sizeof buf-used)return 0;used+=n;}while(0)
 SD_ADD("{\"ok\":true,\"source\":\"sd\",\"truncated\":%s,\"next\":\"%s\",\"files\":[",count>CAP?"true":"false",cursor);
 for(unsigned i=0;i<count&&i<CAP;++i){
  SD_ADD("%s{\"name\":\"%s\",\"size_bytes\":%llu,\"size_mb\":%llu.%llu,\"modified_ms\":%llu}",i?",":"",page[i].name,
   (unsigned long long)page[i].bytes,(unsigned long long)(page[i].bytes/1048576),
   (unsigned long long)(page[i].bytes%1048576*10/1048576),(unsigned long long)page[i].date);
 }
 SD_ADD("]}");
 #undef SD_ADD
 http_reply(fd,200,"application/json",buf,used);return 1;
}
