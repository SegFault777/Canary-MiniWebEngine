/* SPDX-License-Identifier: GPL-3.0-only */
/* localStorage / sessionStorage host side. The engine keeps the data as JSON text per origin; this file stores it.
 * localStorage: one file per origin through mb_plat_store_read/write. The name is the FNV-1a hash of the origin in hex and the
 * file starts with the origin and a newline (so a hash collision is detected and the file is ignored).
 * IndexedDB (kind 2) uses the same files with the extension .idb.
 * sessionStorage: kept in memory (up to SSN origins) and gone when the browser closes. Opaque origins never reach this code. */
#define STMAX (1<<22)   /* largest stored JSON text (the quota is 2 MiB of characters) */
#define SSN 8
static char*st_buf;                      /* lent on first use: read buffer for localStorage files */
static char ss_org[SSN][256];
static char*ss_dat[SSN];
static int ss_len[SSN];

static int st_eq(const char*a,const char*b){while(*a&&*a==*b){a++;b++;}return *a==*b;}
static int st_len(const char*s){int n=0;while(s[n])n++;return n;}
static void st_name(const char*origin,int kind,char*out){   /* 16 hex digits + ".json" (localStorage) or ".idb" (IndexedDB) */
 unsigned long long h=1469598103934665603ULL;int i;
 for(;*origin;origin++){h^=(unsigned char)*origin;h*=1099511628211ULL;}
 for(i=0;i<16;i++)out[i]="0123456789abcdef"[(h>>(60-4*i))&15];
 out[16]='.';
 if(kind==2){out[17]='i';out[18]='d';out[19]='b';out[20]=0;}
 else{out[17]='j';out[18]='s';out[19]='o';out[20]='n';out[21]=0;}}

static const char*js_store_load(int kind,const char*origin,int*len){
 int i;
 *len=0;
 if(kind==1){
  for(i=0;i<SSN;i++)if(ss_dat[i]&&st_eq(ss_org[i],origin)){*len=ss_len[i];return ss_dat[i];}
  return 0;}
 {char nm[22];int n,ol=st_len(origin);
  if(!st_buf&&!(st_buf=(char*)mb_plat_alloc(STMAX+1)))return 0;
  st_name(origin,kind,nm);
  n=mb_plat_store_read(nm,st_buf,STMAX);
  if(n<=ol||n>=STMAX)return 0;                      /* missing, empty or too large to trust */
  for(i=0;i<ol;i++)if(st_buf[i]!=origin[i])return 0;
  if(st_buf[ol]!='\n')return 0;
  *len=n-ol-1;return st_buf+ol+1;}}

static void js_store_save(int kind,const char*origin,const char*data,int len){
 int i,slot=-1;
 if(len<0||len>STMAX-300)return;                    /* more than we can read back: keep the old copy */
 if(kind==1){
  for(i=0;i<SSN;i++){if(ss_dat[i]&&st_eq(ss_org[i],origin)){slot=i;break;}if(!ss_dat[i]&&slot<0)slot=i;}
  if(slot<0)return;                                 /* all slots taken by other origins */
  if(!ss_dat[slot]&&!(ss_dat[slot]=(char*)mb_plat_alloc(STMAX+1)))return;
  for(i=0;origin[i]&&i<255;i++)ss_org[slot][i]=origin[i];
  ss_org[slot][i]=0;
  for(i=0;i<len;i++)ss_dat[slot][i]=data[i];
  ss_len[slot]=len;return;}
 {char nm[22];int ol=st_len(origin);
  if(!st_buf&&!(st_buf=(char*)mb_plat_alloc(STMAX+1)))return;
  st_name(origin,kind,nm);
  for(i=0;i<ol;i++)st_buf[i]=origin[i];
  st_buf[ol]='\n';
  for(i=0;i<len;i++)st_buf[ol+1+i]=data[i];
  mb_plat_store_write(nm,st_buf,ol+1+len);}}
