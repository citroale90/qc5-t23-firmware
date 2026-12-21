struct ftp {int control,data;unsigned timeout;};
static int socket_connect(const struct sockaddr*address,socklen_t length,unsigned timeout){
 int fd=socket(address->sa_family,SOCK_STREAM,0);if(fd<0)return -1;
 int flags=fcntl(fd,F_GETFL,0);if(flags<0||fcntl(fd,F_SETFL,flags|O_NONBLOCK)){close(fd);return -1;}
 int r=connect(fd,address,length);
 if(r<0&&errno!=EINPROGRESS){close(fd);return -1;}
 if(r<0){struct pollfd p={fd,POLLOUT,0};if(poll(&p,1,(int)timeout*1000)<=0){close(fd);return -1;}
  int error=0;socklen_t size=sizeof(error);if(getsockopt(fd,SOL_SOCKET,SO_ERROR,&error,&size)||error){close(fd);return -1;}}
 if(fcntl(fd,F_SETFL,flags)){close(fd);return -1;}
 struct timeval duration={(time_t)timeout,0};
 setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&duration,sizeof(duration));
 setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,&duration,sizeof(duration));return fd;
}
static int connect_host(const char*host,unsigned port,unsigned timeout){
 char service[12];snprintf(service,sizeof(service),"%u",port);
 struct addrinfo hints,*addresses=NULL;memset(&hints,0,sizeof(hints));
 hints.ai_socktype=SOCK_STREAM;hints.ai_family=AF_UNSPEC;
 if(getaddrinfo(host,service,&hints,&addresses))return -1;
 int fd=-1;for(struct addrinfo*p=addresses;p;p=p->ai_next)if((fd=socket_connect(p->ai_addr,p->ai_addrlen,timeout))>=0)break;
 freeaddrinfo(addresses);return fd;
}
static long long monotonic_ms(void){
 struct timespec now;if(clock_gettime(CLOCK_MONOTONIC,&now))return -1;
 return (long long)now.tv_sec*1000+now.tv_nsec/1000000;
}
static int ftp_reply(struct ftp*f,char*out,size_t cap){
 long long now=monotonic_ms();if(now<0)return -1;
 long long deadline=now+(long long)f->timeout*1000;
 char line[1024];int multiline=0,first=0;size_t total=0;
 for(int lines=0;lines<64;lines++){
  size_t n=0;
  while(n+1<sizeof(line)){
   now=monotonic_ms();if(now<0||now>=deadline)return -1;
   struct pollfd ready={f->control,POLLIN,0};int available=poll(&ready,1,(int)(deadline-now));
   if(available<0&&errno==EINTR)continue;
   if(available<=0)return -1;
   char c;ssize_t r=read(f->control,&c,1);
   if(r<0&&(errno==EINTR||errno==EAGAIN))continue;
   if(r!=1)return -1;
   line[n++]=c;if(c=='\n')break;
  }
  line[n]=0;total+=n;if(!n||line[n-1]!='\n'||total>16384)return -1;
  if(lines==0){
   if(n<4||!isdigit((unsigned char)line[0])||!isdigit((unsigned char)line[1])||!isdigit((unsigned char)line[2]))return -1;
   first=(line[0]-'0')*100+(line[1]-'0')*10+line[2]-'0';multiline=line[3]=='-';
  }
  int code=n>=4?(line[0]-'0')*100+(line[1]-'0')*10+line[2]-'0':0;
  if(!multiline||(code==first&&line[3]==' ')){if(out&&cap){if(n>=cap)return -1;memcpy(out,line,n+1);}return first;}
 }return -1;
}
static int ftp_command(struct ftp*f,char*reply,size_t cap,const char*verb,const char*arg){
 char command[1200];if(arg&&!line_safe(arg))return -1;
 int n=snprintf(command,sizeof(command),"%s%s%s\r\n",verb,arg?" ":"",arg?arg:"");
 if(n<0||(size_t)n>=sizeof(command)||write_fd(f->control,command,(size_t)n))return -1;
 return ftp_reply(f,reply,cap);
}
static int ftp_passive(struct ftp*f){
 char text[1024]={0};int code=ftp_command(f,text,sizeof(text),"EPSV",NULL),port=0;
 if(code==229){
  char*p=strchr(text,'(');if(!p||!p[1]||p[2]!=p[1]||p[3]!=p[1])return -1;
  char*end;long value=strtol(p+4,&end,10);if(end==p+4||*end!=p[1]||value<1||value>65535)return -1;port=(int)value;
 }else{
  code=ftp_command(f,text,sizeof(text),"PASV",NULL);if(code!=227)return -1;
  unsigned a,b,c,d,high,low;char*p=strchr(text,'(');
  if(!p||sscanf(p,"(%u,%u,%u,%u,%u,%u)",&a,&b,&c,&d,&high,&low)!=6||high>255||low>255)return -1;
  port=(int)(high*256+low);if(!port)return -1;
 }
 struct sockaddr_storage peer;memset(&peer,0,sizeof(peer));socklen_t length=sizeof(peer);
 if(getpeername(f->control,(struct sockaddr*)&peer,&length))return -1;
 /* Ignore the PASV-advertised address: data always goes to the configured server. */
 if(peer.ss_family==AF_INET)((struct sockaddr_in*)&peer)->sin_port=htons((uint16_t)port);
 else if(peer.ss_family==AF_INET6)((struct sockaddr_in6*)&peer)->sin6_port=htons((uint16_t)port);
 else return -1;
 return socket_connect((struct sockaddr*)&peer,length,f->timeout);
}
