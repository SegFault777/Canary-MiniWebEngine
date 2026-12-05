/* SPDX-License-Identifier: GPL-3.0-only */
/* MiniWebEngine JavaScript module: ArrayBuffer, typed arrays, DataView (new in v0.15).
 * Real byte storage: an ArrayBuffer (OK_ABUF) owns a heap block of bytes (type BT_STR: the collector marks it but never scans it);
 * a typed array (OK_TA) is a view: ex = the buffer, ca = byte offset, na = length, pad = element kind. Views on the same buffer share the
 * bytes. Int8/Uint8/Uint8Clamped/Int16/Uint16/Int32/Uint32/Float32/Float64 (little endian, whatever the CPU), DataView with both byte orders.
 * Not done: BigInt64Array / BigUint64Array (the engine has no BigInt64), resizable buffers, transfer/detach, SharedArrayBuffer, Atomics.
 * A buffer is limited to a quarter of the JavaScript heap (4 MB with the default 16 MB). The methods that only need indexing (map, filter,
 * join, sort, ...) live in the prelude (mwe_js_prelude.js). Included by mwe_js.h. */
enum{TA_I8,TA_U8,TA_U8C,TA_I16,TA_U16,TA_I32,TA_U32,TA_F32,TA_F64,TA_N};
static const unsigned char jta_sz[TA_N]={1,1,1,2,2,4,4,4,8};
static const char*const jta_nm[TA_N]={"Int8Array","Uint8Array","Uint8ClampedArray","Int16Array","Uint16Array","Int32Array","Uint32Array","Float32Array","Float64Array"};
#define JDV_TAG 0x100                         /* pad value of a DataView object */

static void jta_cp(unsigned char*d,const unsigned char*s,long n){   /* memmove without libc */
 long i;
 if(d<s)for(i=0;i<n;i++)d[i]=s[i];else for(i=n-1;i>=0;i--)d[i]=s[i];}
static JOb*jabuf_fill(JOb*o,long n){   /* o becomes an ArrayBuffer of n zero bytes; 0 (RangeError thrown) if it does not fit */
 if(n<0||n>JHEAP/4){jthrowerr(jErrR,"Array buffer allocation failed");return 0;}
 o->k=OK_ABUF;o->it=0;o->na=0;
 if(n>0){o->it=(JV*)jalloc((int)n,BT_STR);if(!o->it){jthrowerr(jErrR,"Array buffer allocation failed");return 0;}}
 o->na=(int)n;return o;}
static JOb*jabuf(long n){return jabuf_fill(jnewob(OK_PLAIN,jABufProto),n);}   /* a new zeroed ArrayBuffer */
static unsigned char*jta_bytes(JOb*buf){return(unsigned char*)buf->it;}
static JOb*jta_view(int kind,JOb*buf,int off,int len){   /* a typed array over buf */
 JOb*t=jnewob(OK_TA,jTAp[kind]);
 t->ex=jobj(buf);t->ca=off;t->na=len;t->pad=(short)kind;return t;}

static ju64 jta_rd(const unsigned char*p,int n){ju64 u=0;int i;for(i=n-1;i>=0;i--)u=u<<8|p[i];return u;}
static void jta_wr(unsigned char*p,int n,ju64 u){int i;for(i=0;i<n;i++){p[i]=(unsigned char)u;u>>=8;}}
static double jta_decode(int kind,const unsigned char*p){
 switch(kind){
  case TA_I8:return(double)(signed char)p[0];
  case TA_U8:case TA_U8C:return p[0];
  case TA_I16:return(double)(short)jta_rd(p,2);
  case TA_U16:return(double)jta_rd(p,2);
  case TA_I32:return(double)(int)(ju32)jta_rd(p,4);
  case TA_U32:return(double)(ju32)jta_rd(p,4);
  case TA_F32:{ju32 u=(ju32)jta_rd(p,4);float f;jta_cp((unsigned char*)&f,(const unsigned char*)&u,4);return(double)f;}
  default:{ju64 u=jta_rd(p,8);double d;jta_cp((unsigned char*)&d,(const unsigned char*)&u,8);return d;}}}
static void jta_encode(int kind,unsigned char*p,double d){
 switch(kind){
  case TA_I8:case TA_U8:p[0]=(unsigned char)jtoi32(d);break;
  case TA_U8C:{int c;if(!(d>0))c=0;else if(d>=255)c=255;else{double f;c=(int)d;f=d-c;if(f>0.5||(f==0.5&&(c&1)))c++;}p[0]=(unsigned char)c;break;}
  case TA_I16:case TA_U16:jta_wr(p,2,(ju64)(ju32)jtoi32(d));break;
  case TA_I32:case TA_U32:jta_wr(p,4,(ju64)(ju32)jtoi32(d));break;
  case TA_F32:{ju32 u;float f;
   if(d!=d)u=0x7fc00000u;
   else if(d>3.4028235677973366e38)u=0x7f800000u;
   else if(d<-3.4028235677973366e38)u=0xff800000u;
   else{f=(float)d;jta_cp((unsigned char*)&u,(const unsigned char*)&f,4);}
   jta_wr(p,4,u);break;}
  default:{ju64 u;jta_cp((unsigned char*)&u,(const unsigned char*)&d,8);jta_wr(p,8,u);}}}
static JV jta_get(JOb*t,int i){return jnum(jta_decode(t->pad,jta_bytes(t->ex.u.o)+t->ca+(long)i*jta_sz[t->pad]));}
static void jta_set(JOb*t,int i,JV v){
 double d=jtonum(v);
 if(jthrow)return;
 if(i>=0&&i<t->na)jta_encode(t->pad,jta_bytes(t->ex.u.o)+t->ca+(long)i*jta_sz[t->pad],d);}
/* own properties of buffers and views that are not stored in the property table */
static int jta_getown(JOb*o,JStr*key,JV*out){
 if(o->k==OK_ABUF){if(jkeqc(key,"byteLength")){*out=jnum(o->na);return 1;}return 0;}
 if(jkeq(key,K_length)){*out=jnum(o->na);return 1;}
 if(jkeqc(key,"byteLength")){*out=jnum((double)o->na*jta_sz[o->pad]);return 1;}
 if(jkeqc(key,"byteOffset")){*out=jnum(o->ca);return 1;}
 if(jkeqc(key,"buffer")){*out=o->ex;return 1;}
 return 0;}
static JOb*jta_array(JOb*t){   /* a plain array with the elements (for iteration and spread) */
 JOb*r=jnewarr(t->na>8?t->na:8);int i;
 for(i=0;i<t->na;i++)jarrpush(r,jta_get(t,i));
 return r;}
static JStr*jta_inspect(JOb*t,int depth){
 JStr*acc;int i;char hd[40];int n=0;const char*nm=jta_nm[t->pad];
 while(nm[n]&&n<24){hd[n]=nm[n];n++;}
 hd[n++]='(';{int v=t->na,d=1;while(v>=10){v/=10;d*=10;}v=t->na;while(d){hd[n++]=(char)('0'+v/d%10);d/=10;}}
 hd[n++]=')';hd[n++]=' ';hd[n++]='[';hd[n]=0;
 acc=jcstr(hd);
 for(i=0;i<t->na&&i<100;i++){acc=jcat(acc,jcstr(i?", ":" "));acc=jcat(acc,jinspect(jta_get(t,i),depth+1));}
 return jcat(acc,jcstr(t->na?" ]":"]"));}

static int jta_rel(JV a,int len,int def){   /* slice/subarray/fill index: undefined = def, negative counts from the end */
 double d;
 if(a.t==JT_U)return def;
 d=jtonum(a);
 if(d!=d)d=0;
 if(d<0){d+=len;if(d<0)d=0;}
 if(d>len)d=len;
 return(int)d;}

/* ---- constructors ---- */
JNAT(jf_ABuf){
 double d;
 if(th.t!=JT_O||!jnewcall)return jthrowerr(jErrT,"Constructor ArrayBuffer requires 'new'");
 d=argc>0&&args[0].t!=JT_U?jtonum(args[0]):0;
 if(d!=d)d=0;
 if(d<0||d>JHEAP/4)return jthrowerr(jErrR,"Array buffer allocation failed");
 if(!jabuf_fill(th.u.o,(long)d))return jundef();
 return th;}
JNAT(jf_TA){
 int kind=jcurnat->pad,sz=jta_sz[kind],len=0,off=0,i;JOb*self,*buf=0;JV a0=JARG(0);
 if(th.t!=JT_O||!jnewcall){char m[80];int n=0;const char*p="Constructor ";const char*q=jta_nm[kind];const char*r=" requires 'new'";while(*p)m[n++]=*p++;while(*q)m[n++]=*q++;while(*r)m[n++]=*r++;m[n]=0;return jthrowerr(jErrT,m);}
 self=th.u.o;
 if(a0.t==JT_O&&a0.u.o->k==OK_ABUF){            /* a view on an existing buffer */
  JOb*ab=a0.u.o;double o=argc>1&&args[1].t!=JT_U?jtonum(args[1]):0,l;
  if(o!=o)o=0;
  if(o<0||o>ab->na||((long)o%sz))return jthrowerr(jErrR,((long)o%sz)?"start offset of the typed array should be a multiple of the element size":"Start offset is outside the bounds of the buffer");
  off=(int)o;
  if(argc>2&&args[2].t!=JT_U){l=jtonum(args[2]);if(l!=l||l<0||off+l*sz>ab->na)return jthrowerr(jErrR,"Invalid typed array length");len=(int)l;}
  else{if((ab->na-off)%sz)return jthrowerr(jErrR,"byte length of the typed array should be a multiple of the element size");len=(ab->na-off)/sz;}
  buf=ab;}
 else if(a0.t==JT_U||a0.t==JT_NUL||a0.t==JT_B||a0.t==JT_N){
  double d=a0.t==JT_N?a0.u.d:0;
  if(d!=d)d=0;
  if(d<0||d*sz>JHEAP/4)return jthrowerr(jErrR,"Invalid typed array length");
  len=(int)d;buf=jabuf((long)len*sz);if(!buf)return jundef();}
 else{                                           /* typed array, array, iterable or array-like */
  JOb*src=0;JV lenv;
  if(a0.t==JT_O&&a0.u.o->k==OK_TA){
   JOb*s=a0.u.o;len=s->na;buf=jabuf((long)len*sz);if(!buf)return jundef();
   self->k=OK_TA;self->ex=jobj(buf);self->ca=0;self->na=len;self->pad=(short)kind;
   for(i=0;i<len;i++)jta_encode(kind,jta_bytes(buf)+(long)i*sz,jta_decode(s->pad,jta_bytes(s->ex.u.o)+s->ca+(long)i*jta_sz[s->pad]));
   return th;}
  if(a0.t==JT_O&&a0.u.o->k==OK_ARR)src=a0.u.o;
  else if(a0.t==JT_O){
   lenv=jget(a0,K_length);
   if(jthrow)return jundef();
   if(lenv.t==JT_N){JOb*r=jnewarr(8);int n=(int)lenv.u.d;for(i=0;i<n&&i<JHEAP/32;i++){JV e=jgetv(a0,jnum(i));if(jthrow)return jundef();jarrpush(r,e);}src=r;}
   else{src=jiterable(a0);if(jthrow)return jundef();}}
  else if(a0.t==JT_S){src=jiterable(a0);}
  if(!src)return jthrowerr(jErrT,"invalid typed array constructor argument");
  len=src->na;buf=jabuf((long)len*sz);if(!buf)return jundef();
  self->k=OK_TA;self->ex=jobj(buf);self->ca=0;self->na=len;self->pad=(short)kind;
  for(i=0;i<len;i++){double d=jtonum(src->it[i]);if(jthrow)return jundef();jta_encode(kind,jta_bytes(buf)+(long)i*sz,d);}
  return th;}
 self->k=OK_TA;self->ex=jobj(buf);self->ca=off;self->na=len;self->pad=(short)kind;
 return th;}
JNAT(jf_TAabs){JUNUSED;return jthrowerr(jErrT,"Abstract class TypedArray not directly constructable");}

/* ---- methods that need the bytes ---- */
#define JTHISTA JOb*t;if(th.t!=JT_O||th.u.o->k!=OK_TA)return jthrowerr(jErrT,"this is not a typed array");t=th.u.o
JNAT(jta_set_m){   /* set(array | typedArray, offset) */
 JOb*t;JV s=JARG(0);double od=argc>1&&args[1].t!=JT_U?jtonum(args[1]):0;int off,i,n;
 if(th.t!=JT_O||th.u.o->k!=OK_TA)return jthrowerr(jErrT,"this is not a typed array");
 t=th.u.o;
 if(od!=od)od=0;
 if(od<0||od>t->na)return jthrowerr(jErrR,"offset is out of bounds");
 off=(int)od;
 if(s.t!=JT_O)return jthrowerr(jErrT,"invalid source for TypedArray.set");
 if(s.u.o->k==OK_TA){
  JOb*q=s.u.o;
  if(q->na+off>t->na)return jthrowerr(jErrR,"offset is out of bounds");
  if(q->pad==t->pad){jta_cp(jta_bytes(t->ex.u.o)+t->ca+(long)off*jta_sz[t->pad],jta_bytes(q->ex.u.o)+q->ca,(long)q->na*jta_sz[q->pad]);}
  else{
   JOb*tmp=jta_array(q);   /* copy first: the two views may overlap */
   for(i=0;i<q->na;i++)jta_set(t,off+i,tmp->it[i]);}
  return jundef();}
 if(s.u.o->k==OK_ARR){
  JOb*a=s.u.o;
  if(a->na+off>t->na)return jthrowerr(jErrR,"offset is out of bounds");
  for(i=0;i<a->na;i++){jta_set(t,off+i,a->it[i]);if(jthrow)return jundef();}
  return jundef();}
 {JV lv=jget(s,K_length);if(jthrow)return jundef();n=lv.t==JT_N?(int)lv.u.d:0;
  if(n+off>t->na)return jthrowerr(jErrR,"offset is out of bounds");
  for(i=0;i<n;i++){JV e=jgetv(s,jnum(i));if(jthrow)return jundef();jta_set(t,off+i,e);if(jthrow)return jundef();}}
 return jundef();}
JNAT(jta_subarray){
 int b,e;
 JTHISTA;
 b=jta_rel(JARG(0),t->na,0);e=jta_rel(JARG(1),t->na,t->na);
 if(e<b)e=b;
 return jobj(jta_view(t->pad,t->ex.u.o,t->ca+b*jta_sz[t->pad],e-b));}
JNAT(jta_slice){
 int b,e;JOb*nb;
 JTHISTA;
 b=jta_rel(JARG(0),t->na,0);e=jta_rel(JARG(1),t->na,t->na);
 if(e<b)e=b;
 nb=jabuf((long)(e-b)*jta_sz[t->pad]);
 if(!nb)return jundef();
 jta_cp(jta_bytes(nb),jta_bytes(t->ex.u.o)+t->ca+(long)b*jta_sz[t->pad],(long)(e-b)*jta_sz[t->pad]);
 return jobj(jta_view(t->pad,nb,0,e-b));}
JNAT(jta_fill){
 int b,e,i;double d;
 JTHISTA;
 d=jtonum(JARG(0));if(jthrow)return jundef();
 b=jta_rel(JARG(1),t->na,0);e=jta_rel(JARG(2),t->na,t->na);
 for(i=b;i<e;i++)jta_encode(t->pad,jta_bytes(t->ex.u.o)+t->ca+(long)i*jta_sz[t->pad],d);
 return th;}
JNAT(jab_slice){
 JOb*a,*nb;int b,e;
 if(th.t!=JT_O||th.u.o->k!=OK_ABUF)return jthrowerr(jErrT,"this is not an ArrayBuffer");
 a=th.u.o;b=jta_rel(JARG(0),a->na,0);e=jta_rel(JARG(1),a->na,a->na);
 if(e<b)e=b;
 nb=jabuf(e-b);
 if(!nb)return jundef();
 jta_cp(jta_bytes(nb),jta_bytes(a)+b,e-b);
 return jobj(nb);}
JNAT(jab_isView){JV a=JARG(0);JUNUSED;return jbool(a.t==JT_O&&(a.u.o->k==OK_TA||a.u.o->pad==JDV_TAG));}

/* ---- DataView ---- */
JNAT(jf_DV){
 JOb*self,*ab;double o,l;
 if(th.t!=JT_O||!jnewcall)return jthrowerr(jErrT,"Constructor DataView requires 'new'");
 if(argc<1||args[0].t!=JT_O||args[0].u.o->k!=OK_ABUF)return jthrowerr(jErrT,"First argument to DataView constructor must be an ArrayBuffer");
 ab=args[0].u.o;self=th.u.o;
 o=argc>1&&args[1].t!=JT_U?jtonum(args[1]):0;
 if(o!=o)o=0;
 if(o<0||o>ab->na)return jthrowerr(jErrR,"Start offset is outside the bounds of the buffer");
 l=argc>2&&args[2].t!=JT_U?jtonum(args[2]):ab->na-o;
 if(l!=l||l<0||o+l>ab->na)return jthrowerr(jErrR,"Invalid DataView length");
 self->pad=JDV_TAG;self->ex=jobj(ab);self->ca=(int)o;self->na=(int)l;
 jaddpr(self,jcstr("buffer"),jobj(ab),1);jaddpr(self,jcstr("byteOffset"),jnum(o),1);jaddpr(self,jcstr("byteLength"),jnum(l),1);
 return th;}
static JV jdv_access(JV th,JV*args,int argc,int set){
 int kind=jcurnat->pad&0xff,le=0,sz=jta_sz[kind];JOb*d;double idx;unsigned char tmp[8];int i;
 if(th.t!=JT_O||th.u.o->pad!=JDV_TAG)return jthrowerr(jErrT,"this is not a DataView");
 d=th.u.o;
 idx=jtonum(JARG(0));
 if(jthrow)return jundef();
 if(idx!=idx)idx=0;
 if(idx<0||idx+sz>d->na)return jthrowerr(jErrR,"Offset is outside the bounds of the DataView");
 le=set?jtruthy(JARG(2)):jtruthy(JARG(1));
 {unsigned char*p=jta_bytes(d->ex.u.o)+d->ca+(long)idx;
  if(set){
   double v=jtonum(JARG(1));if(jthrow)return jundef();
   jta_encode(kind,tmp,v);
   for(i=0;i<sz;i++)p[i]=le?tmp[i]:tmp[sz-1-i];
   return jundef();}
  for(i=0;i<sz;i++)tmp[i]=le?p[i]:p[sz-1-i];
  return jnum(jta_decode(kind,tmp));}}
JNAT(jdv_get){return jdv_access(th,args,argc,0);}
JNAT(jdv_set){return jdv_access(th,args,argc,1);}

/* byte <-> string conversion for the fetch/Blob/Response glue: strings keep raw bytes */
JNAT(jw___bytes){JStr*s=jtos(JARG(0));JOb*b;JUNUSED;b=jabuf(s->len);if(!b)return jundef();jta_cp(jta_bytes(b),(const unsigned char*)s->d,s->len);return jobj(b);}
JNAT(jw___bstr){
 JV v=JARG(0);const unsigned char*p;long n;JUNUSED;
 if(v.t!=JT_O)return jstrv(&jemptys);
 if(v.u.o->k==OK_ABUF){p=jta_bytes(v.u.o);n=v.u.o->na;}
 else if(v.u.o->k==OK_TA){p=jta_bytes(v.u.o->ex.u.o)+v.u.o->ca;n=(long)v.u.o->na*jta_sz[v.u.o->pad];}
 else if(v.u.o->pad==JDV_TAG){p=jta_bytes(v.u.o->ex.u.o)+v.u.o->ca;n=v.u.o->na;}
 else return jstrv(&jemptys);
 return jstrv(n>0?jnewstr((const char*)p,(int)n):&jemptys);}
JNAT(jw___blen){JStr*s=jtos(JARG(0));JUNUSED;return jnum(s->len);}
static void jty_init(void){
 JOb*f,*abs;int i;
 static const char*const dvn[TA_N]={"Int8","Uint8","Uint8","Int16","Uint16","Int32","Uint32","Float32","Float64"};
 jTAProto=jplain();
 abs=jmknat("TypedArray",jf_TAabs);
 jaddpr(abs,K_prototype,jobj(jTAProto),1);jaddpr(jTAProto,K_constructor,jobj(abs),1);
 jdef(jTAProto,"set",jta_set_m);jdef(jTAProto,"subarray",jta_subarray);jdef(jTAProto,"slice",jta_slice);jdef(jTAProto,"fill",jta_fill);
 for(i=0;i<TA_N;i++){
  if(i==TA_U8C)continue;
  jTAp[i]=jnewob(OK_PLAIN,jTAProto);
  f=jctor(jta_nm[i],jf_TA,jTAp[i]);f->pad=(short)i;f->proto=abs;
  jconst(f,"BYTES_PER_ELEMENT",jta_sz[i]);jconst(jTAp[i],"BYTES_PER_ELEMENT",jta_sz[i]);}
 jTAp[TA_U8C]=jnewob(OK_PLAIN,jTAProto);
 f=jctor(jta_nm[TA_U8C],jf_TA,jTAp[TA_U8C]);f->pad=TA_U8C;f->proto=abs;
 jconst(f,"BYTES_PER_ELEMENT",1);jconst(jTAp[TA_U8C],"BYTES_PER_ELEMENT",1);
 jABufProto=jplain();
 f=jctor("ArrayBuffer",jf_ABuf,jABufProto);jdef(f,"isView",jab_isView);jdef(jABufProto,"slice",jab_slice);
 jDVProto=jplain();
 jctor("DataView",jf_DV,jDVProto);
 jgset("__bytes",jobj(jmknat("__bytes",jw___bytes)));jgset("__bstr",jobj(jmknat("__bstr",jw___bstr)));jgset("__blen",jobj(jmknat("__blen",jw___blen)));
 for(i=0;i<TA_N;i++){
  char nm[24];int n=0;const char*p="get";JOb*g,*s;
  if(i==TA_U8C)continue;
  while(*p)nm[n++]=*p++;
  p=dvn[i];
  while(*p)nm[n++]=*p++;
  nm[n]=0;
  g=jmknat(nm,jdv_get);g->pad=(short)i;jaddpr(jDVProto,jcstr(nm),jobj(g),1);
  nm[0]='s';
  s=jmknat(nm,jdv_set);s->pad=(short)i;jaddpr(jDVProto,jcstr(nm),jobj(s),1);}}
