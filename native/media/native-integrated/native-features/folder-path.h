/* Folder names are untrusted metadata. Use the same path rules as the recorder. */
#ifndef AG_FOLDER_PATH_H
#define AG_FOLDER_PATH_H
static int ag_path(const char *p){
 size_t n=strlen(p);
 if(!n)return 1;
 if(*p=='/'||p[n-1]=='/'||strpbrk(p,"\\:*?<>|\"")||strstr(p,"//")||strstr(p,".."))return 0;
 while(p){size_t m=strcspn(p,"/");if(!m||*p==' '||p[m-1]=='.'||p[m-1]==' ')return 0;p=p[m]?p+m+1:NULL;}
 return 1;
}

static int ag_folder_name(const char *s){
 if(!s||!*s||s[0]=='.'||strchr(s,'/')||!ag_path(s)||strlen(s)>255)return 0;
 const unsigned char *p=(const unsigned char *)s;
 while(*p){
  unsigned v=*p++,n;
  if(v<128){if(v<32||v==127)return 0;continue;}
  if(v<194||v>244)return 0;
  n=v<224?1:v<240?2:3;
  if((v==224&&*p<160)||(v==237&&*p>=160)||(v==240&&*p<144)||(v==244&&*p>=144))return 0;
  while(n--)if((*p++&192)!=128)return 0;
 }
 return 1;
}
#endif
