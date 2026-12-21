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
