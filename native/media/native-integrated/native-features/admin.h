/* SPDX-License-Identifier: GPL-3.0-only */
#include "profile.h"
#include "qc5-profile.h"
struct ag_pair {char *key,*v;};
struct ag_form {struct ag_pair entries[20];unsigned n;};
static const char *ag_field(const struct ag_form *f,const char *k){
 for(unsigned i=0;i<f->n;i++)if(!strcmp(k,f->entries[i].key))return f->entries[i].v;
 return "";
}
static int ag_form_read(struct ag_form *f,char *body){
 char *p;
 while((p=strsep(&body,"&"))){
  char *eq=strchr(p,'=');if(!eq||eq==p||f->n>=20)return 0;
  *eq++=0;
  if(strspn(p,"abcdefghijklmnopqrstuvwxyz_")!=strlen(p))return 0;
  for(unsigned i=0;i<f->n;i++)if(!strcmp(p,f->entries[i].key))return 0;
  f->entries[f->n++]=(struct ag_pair){p,eq};
  char *out=eq;
  while(*eq){
   unsigned char c=*eq++;
   if(c=='+')c=' ';
   else if(c=='%'){
    if(!isxdigit((unsigned char)eq[0])||!isxdigit((unsigned char)eq[1]))return 0;
    char h[]={eq[0],eq[1],0};c=strtoul(h,NULL,16);eq+=2;
   }
   if(c<32||c==127)return 0;
   *out++=c;
  }
  *out=0;
 }
 return 1;
}
#include "folder-path.h"
void nas_folders(int,unsigned,struct ag_endpoint *,const char *);
static int ag_read_endpoint(struct ag_endpoint *old,const struct ag_form *f,unsigned j){
 struct ag_endpoint e={0};
 #define AG_COPY(k) do{const char *v=ag_field(f,#k);if(strlen(v)>=sizeof e.k)return 0;strcpy(e.k,v);}while(0)
 AG_COPY(host);AG_COPY(user);AG_COPY(path);
 if(!ag_uint(ag_field(f,"port"),1,65535,&e.port)||!*e.user||!*e.host||
    e.host[0]=='.'||strstr(e.host,"..")||strspn(e.host,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-.")!=strlen(e.host)||
    !ag_path(e.path))return 0;
 if(j==1){
  AG_COPY(domain);AG_COPY(share);
  if(!*e.share||!ag_path(e.share)||strchr(e.share,'/'))return 0;
 }
 AG_COPY(pass);
 #undef AG_COPY
 if(!e.pass[0]){
  if(!old->pass[0]||strcmp(e.host,old->host)||strcmp(e.share,old->share)||strcmp(e.user,old->user)||
     strcmp(e.domain,old->domain)||e.port!=old->port)return 0;
  strcpy(e.pass,old->pass);
 }
 *old=e;explicit_bzero(&e,sizeof e);return 1;
}
static int ag_update(struct ag_profile *a,const struct ag_form *f){
 const char *kind=ag_field(f,"target");
 unsigned j=0;while(j<3&&strcmp(ag_kind(j),kind))j++;
 if(j>=3||a->rev>=UINT_MAX-2||!ag_uint(ag_field(f,"mode"),0,2,&a->mode)||
   !ag_uint(ag_field(f,"sensitivity"),0,100,&a->sensitivity)||
   !ag_uint(ag_field(f,"post"),1,60,&a->post)||
   !ag_uint(ag_field(f,"seconds"),60,60,&a->seconds))return 0;
 a->target=j;a->rev++;
 if(!j)return 1;
 struct ag_endpoint *old=j==1?&a->smb:&a->ftp;
 return ag_read_endpoint(old,f,j);
}
static void ag_answer(int fd,int code,const char *msg){
 char out[160];snprintf(out,sizeof out,"{\"ok\":%s,\"result\":\"%s\"}",code==200?"true":"false",msg);
 http_reply(fd,code,"application/json",out,strlen(out));
}
static void ag_settings(int fd,const struct ag_profile *a){
 char camera[32];if(!qc5_archive_id(camera)){ag_answer(fd,503,"identity");return;}
 char b[5000];size_t pos=0;
 #define AG_ADD(...) do{int z=snprintf(b+pos,sizeof b-pos,__VA_ARGS__);if(z<0||(size_t)z>=sizeof b-pos){ag_answer(fd,503,"profile");return;}pos+=z;}while(0)
 AG_ADD("{\"ok\":true,\"rev\":%u,\"target\":\"%s\",\"mode\":%u,\"sensitivity\":%u,\"post\":%u,\"seconds\":%u",a->rev,ag_kind(a->target),a->mode,a->sensitivity,a->post,a->seconds);
 AG_ADD(",\"camera\":\"%s\"",camera);
 for(int j=1;j<=2;j++){
  const struct ag_endpoint *e=j==1?&a->smb:&a->ftp;
  AG_ADD(",\"%s\":{\"port\":%u,\"hasPassword\":%s",ag_kind(j),e->port,*e->pass?"true":"false");
  const char *keys[]={"host","user","share","domain","path"},*vals[]={e->host,e->user,e->share,e->domain,e->path};
  for(unsigned k=0;k<5;k++){
   AG_ADD(",\"%s\":\"",keys[k]);
   for(const unsigned char *p=(const unsigned char*)vals[k];*p;p++){
    if(*p<32||*p=='"'||*p=='\\'){AG_ADD("\\u%04x",*p);}
    else {AG_ADD("%c",*p);}
   }
   AG_ADD("\"");
  }
  AG_ADD("}");
 }
 AG_ADD("}");
 #undef AG_ADD
 http_reply(fd,200,"application/json",b,pos);
}
static void ag_recorder_request(int fd,const char *path,struct ag_form *form,struct ag_profile *a){
 struct ag_form f=*form;struct qfs_status s;struct stat st;unsigned rev,bytes;
 if(!ag_load(a)||!qfh_exchange(QFS_STATUS,0,&s)){
  ag_answer(fd,503,"busy");return;
 }
 if(!strcmp(path,"/api/rec/settings")){ag_settings(fd,a);return;}
 if(!ag_uint(ag_field(&f,"rev"),0,UINT_MAX-1,&rev)||rev!=a->rev){ag_answer(fd,409,"stale");return;}
 if(!strcmp(path,"/api/rec/folders")){
  const char *after=ag_field(&f,"after");
  const char *target=ag_field(&f,"target");
  unsigned kind=!strcmp(target,"ftp")?AG_FTP:!strcmp(target,"smb")?AG_SMB:AG_INVALID;
  struct ag_endpoint *draft=kind==AG_FTP?&a->ftp:&a->smb;
  if(kind==AG_INVALID||(*after&&!ag_folder_name(after))||
     (kind==AG_FTP&&(*ag_field(&f,"share")||*ag_field(&f,"domain")))||
     !ag_read_endpoint(draft,&f,kind)){
   ag_answer(fd,400,"fields");return;
  }
  /* The profile copy dies with this request. No settings or files are written. */
  nas_folders(fd,kind,draft,after);return;
 }
 if(!strcmp(path,"/api/rec/save")){
  if(!ag_update(a,&f)){ag_answer(fd,400,"fields");return;}
  if(!ag_sd_ready()){ag_answer(fd,409,"card");return;}
  if(!ag_store(a,rev)){ag_answer(fd,503,"reload");return;}
  ag_answer(fd,200,"saved");return;
 }
 if(!strcmp(path,"/api/rec/delete")&&!strcmp(ag_field(&f,"source"),ag_kind(a->target))&&
    ag_uint(ag_field(&f,"bytes"),1,134217728,&bytes)){
  const char *name=ag_field(&f,"file");
  if(a->target){
   char arg[64];if(strlen(name)!=41){ag_answer(fd,400,"invalid");return;}
   snprintf(arg,sizeof arg,"file=%s",name);
   nas_request(fd,2,arg,bytes,rev);return;
  }
  if(ag_sd_ready()){
   int d=qrf_directory(),file=-1;
   int ok=d>=0&&qrf_clip(d,name,&file,&st)&&st.st_nlink==1&&(uint64_t)st.st_size==bytes;
   if(file>=0)close(file);
   if(ok)ok=!unlinkat(d,name,0)&&!fsync(d);
   if(d>=0)close(d);
   if(ok){ag_answer(fd,200,"deleted");return;}
  }
 }
 ag_answer(fd,400,"invalid");
}

/* Only the four recorder operations are available. The HTTP parser has
 * already bounded the body. Parse it in place, then clear it in the caller. */
static void ag_action(int fd,const char *path,char *body){
 int settings=!strcmp(path,"/api/rec/settings"),del=!strcmp(path,"/api/rec/delete");
 int browse=!strcmp(path,"/api/rec/folders");
 struct ag_form fields={0};
 if((!settings&&!del&&!browse&&strcmp(path,"/api/rec/save"))||
    !ag_form_read(&fields,body)||!provision_token[0]||
    strcmp(ag_field(&fields,"token"),provision_token)){
  ag_answer(fd,403,"denied");return;
 }
 static const char *save[]={"token","rev","target","mode","post","seconds","sensitivity","host","port","share","domain","user","pass","path",NULL};
 static const char *remove[]={"token","rev","source","file","bytes",NULL};
 static const char *folders[]={"token","rev","target","host","port","share","domain","user","pass","path","after",NULL};
 const char **keys=del?remove:browse?folders:save;
 if((settings&&fields.n!=1)||(del&&fields.n!=5)){ag_answer(fd,400,"invalid");return;}
 for(unsigned i=0;i<fields.n;i++){
  unsigned k=0;
  while(keys[k]&&strcmp(keys[k],fields.entries[i].key))k++;
  if(!keys[k]){ag_answer(fd,400,"invalid");return;}
 }
 struct ag_profile profile={0};
 ag_recorder_request(fd,path,&fields,&profile);
 explicit_bzero(&profile,sizeof profile);
}
