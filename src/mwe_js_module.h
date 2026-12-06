/* SPDX-License-Identifier: GPL-3.0-only */
/* MiniWebEngine JavaScript module: ES module natives (new in v0.15). Included by mwe_js.h after the typed array module.
 * The loader itself (URL resolution, fetching, the module cache, linking, evaluation order, namespaces, dynamic import(), import maps) is
 * JavaScript in the prelude; this file gives it four primitives:
 *   __modCompile(url, source) -> record  parses source as a module (imports/exports collected into plain arrays)
 *   __modAlias(env, local, targetEnv, targetName)  makes `local` in env read targetName of targetEnv, live (import bindings)
 *   __modGet(env, name)                  reads a binding, following import aliases (namespace objects use it)
 *   __modRun(record) -> Promise          runs the module body as an async function in its own environment (top-level await)
 * The body is the program node of the parser with JF_ASYNC|JF_MODULE; its environment is created here, with *url* and *meta* in it. */
static void jmod_push(JOb*arr,JV v){jarrpush(arr,v);}
static JOb*jmod_obj2(const char*k1,JV v1,const char*k2,JV v2,const char*k3,JV v3){
 JOb*o=jnewob(OK_PLAIN,jObjProto);
 jaddpr(o,jcstr(k1),v1,0);
 if(k2)jaddpr(o,jcstr(k2),v2,0);
 if(k3)jaddpr(o,jcstr(k3),v3,0);
 return o;}
static void jmod_request(JOb*reqs,JStr*spec){
 int i;
 for(i=0;i<reqs->na;i++)if(jkeq(reqs->it[i].u.s,spec))return;
 jmod_push(reqs,jstrv(spec));}
JNAT(jw___modCompile){
 JStr*url=jtos(JARG(0)),*src=jtos(JARG(1));
 JNd*prog,*r,*c;JOb*R,*menv,*fo,*reqs,*imps,*exps,*reex,*stars,*nsx,*attrs,*meta;
 JUNUSED;
 if(jthrow)return jundef();
 jparsefl=JF_ASYNC|JF_MODULE;jmodparse=1;jpfail=0;
 prog=jparse(src->d,src->len);
 jmodparse=0;jparsefl=0;
 if(jpfail||!prog){
  char b[200];int k=0,i;
  for(i=0;jperrm[i]&&k<160;i++)b[k++]=jperrm[i];
  b[k++]=' ';b[k++]='(';k+=jd2s((double)jperrl,b+k);b[k++]=')';b[k]=0;
  return jthrowerr(jErrS,b);}
 R=jnewob(OK_PLAIN,jObjProto);
 reqs=jnewarr(4);imps=jnewarr(4);exps=jnewarr(4);reex=jnewarr(4);stars=jnewarr(2);nsx=jnewarr(2);attrs=jnewob(OK_PLAIN,jObjProto);
 jaddpr(R,jcstr("src"),jstrv(src),0);   /* keeps the text alive */
 for(r=prog->d;r;r=r->nx){
  if(r->s&&(r->t==ND_IMPORT||r->op>=2))jmod_request(reqs,r->s);   /* local exports keep their name in ->s */
  if(r->t==ND_IMPORT){
   if(r->x&1)jaddpr(attrs,r->s,jcv("json"),0);
   for(c=r->a;c;c=c->nx)jmod_push(imps,jobj(jmod_obj2("spec",jstrv(r->s),"imported",jstrv(c->s),"local",jstrv(c->b->s))));}
  else if(r->t==ND_EXPORT){
   if(r->op==1)jmod_push(exps,jobj(jmod_obj2("name",jstrv(r->s),"local",jstrv(r->b->s),0,jundef())));
   else if(r->op==2){
    if(r->x&1)jaddpr(attrs,r->s,jcv("json"),0);
    for(c=r->a;c;c=c->nx)jmod_push(reex,jobj(jmod_obj2("spec",jstrv(r->s),"name",jstrv(c->s),"imported",jstrv(c->b->s))));}
   else if(r->op==3)jmod_push(stars,jstrv(r->s));
   else if(r->op==4)jmod_push(nsx,jobj(jmod_obj2("spec",jstrv(r->s),"name",jstrv(r->b->s),0,jundef())));}}
 menv=jnewenv(jGlob);
 meta=jnewob(OK_PLAIN,jObjProto);jaddpr(meta,jcstr("url"),jstrv(url),0);
 jaddpr(menv,jintc("*url*"),jstrv(url),0);
 jaddpr(menv,jintc("*meta*"),jobj(meta),0);
 for(c=prog->c;c;c=c->nx)if(!jfind(menv,c->s))jaddpr(menv,c->s,jundef(),0);   /* var names exist (undefined) before the body runs */
 jhoist(prog->b->a,menv);   /* function declarations exist from link time on (cyclic imports see them before the body runs) */
 fo=jmkfn(prog,menv);
 jaddpr(R,jcstr("url"),jstrv(url),0);
 jaddpr(R,jcstr("requests"),jobj(reqs),0);jaddpr(R,jcstr("imports"),jobj(imps),0);jaddpr(R,jcstr("exports"),jobj(exps),0);
 jaddpr(R,jcstr("reexports"),jobj(reex),0);jaddpr(R,jcstr("stars"),jobj(stars),0);jaddpr(R,jcstr("nsexports"),jobj(nsx),0);
 jaddpr(R,jcstr("attrs"),jobj(attrs),0);
 jaddpr(R,jcstr("env"),jobj(menv),0);jaddpr(R,jcstr("fn"),jobj(fo),0);
 return jobj(R);}
JNAT(jw___modAlias){
 JV e=JARG(0),te=JARG(2);JStr*local=jtos(JARG(1)),*tn=jtos(JARG(3));JOb*rec;
 JUNUSED;
 if(jthrow||e.t!=JT_O||te.t!=JT_O)return jthrowerr(jErrT,"__modAlias: bad arguments");
 rec=jnewob(OK_PLAIN,te.u.o);rec->ex=jstrv(tn);
 jdeclare(e.u.o,local,jobj(rec),2|JPR_ALIAS);
 return jundef();}
JNAT(jw___modGet){
 JV e=JARG(0);JStr*n=jtos(JARG(1));JPr*p;
 JUNUSED;
 if(jthrow||e.t!=JT_O)return jundef();
 p=jfind(e.u.o,n);
 if(!p)return jthrowerr2(jErrF,"Cannot access '",n,"' before initialization");
 return(p->fl&JPR_ALIAS)?jaliasget(p,n):p->v;}
JNAT(jw___modRun){
 JV r=JARG(0),fn;
 JUNUSED;
 if(r.t!=JT_O)return jthrowerr(jErrT,"__modRun: bad module record");
 fn=jget(r,jcstr("fn"));
 if(jthrow||fn.t!=JT_O)return jundef();
 return jcallfn(fn.u.o,jundef(),0,0,0);}
JNAT(jw___modEnv){JUNUSED;return jobj(jnewenv(jGlob));}   /* an environment for bindings made by the loader (JSON modules, export * as ns) */
JNAT(jw___modDecl){   /* const binding name = value in env */
 JV e=JARG(0);JStr*n=jtos(JARG(1));
 JUNUSED;
 if(jthrow||e.t!=JT_O)return jundef();
 jdeclare(e.u.o,n,JARG(2),2);return jundef();}
static void jmod_init(void){
 jgset("__modEnv",jobj(jmknat("__modEnv",jw___modEnv)));
 jgset("__modDecl",jobj(jmknat("__modDecl",jw___modDecl)));
 jgset("__modCompile",jobj(jmknat("__modCompile",jw___modCompile)));
 jgset("__modAlias",jobj(jmknat("__modAlias",jw___modAlias)));
 jgset("__modGet",jobj(jmknat("__modGet",jw___modGet)));
 jgset("__modRun",jobj(jmknat("__modRun",jw___modRun)));}
