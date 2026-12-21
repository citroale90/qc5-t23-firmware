/* SPDX-License-Identifier: GPL-3.0-only
 * The recorder, exporter and portal use exactly one native QC5 profile. */
#ifndef QC5_ARCHIVE_PROFILE_H
#define QC5_ARCHIVE_PROFILE_H
#include <stdlib.h>
#include <ctype.h>
#include <limits.h>
enum {AG_SD,AG_SMB,AG_FTP,AG_INVALID};
struct ag_endpoint {
 char host[200],share[128],user[128],pass[256],domain[128],path[256];
 unsigned port;
};
struct ag_profile {
 struct ag_endpoint smb,ftp;
 unsigned target,mode,sensitivity,post,seconds,rev,timeout;
};
static const char *ag_kind(unsigned n){return n==1?"smb":n==2?"ftp":n==0?"sd":"invalid";}
static const char *ag_mode(unsigned n){return n==1?"motion":n==2?"continuous":"off";}
static int ag_uint(const char *v,unsigned lo,unsigned hi,unsigned *out){
 if(!v||!*v||strspn(v,"0123456789")!=strlen(v))return 0;
 errno=0;unsigned long n=strtoul(v,NULL,10);
 if(errno||n<lo||n>hi)return 0;
 *out=n;return 1;
}
int ag_load(struct ag_profile *);
int qc5_archive_id(char id[32]);
#endif
