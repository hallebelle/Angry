#define _GNU_SOURCE
#include <ctype.h>
#include <dirent.h>
#include <elf.h>
#include <errno.h>
#include <fcntl.h>
#include <fnmatch.h>
#include <locale.h>
#include <math.h>
#include <pthread.h>
#include <sched.h>
#include <signal.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/time.h>
#include <time.h>
#include <ucontext.h>
#include <unistd.h>
#include <wchar.h>
#include <wctype.h>

#define SF __attribute__((pcs("aapcs")))   /* Android side is softfp */
extern int __xpg_strerror_r(int,char*,size_t);
#define LOG(...) do{fprintf(stderr,__VA_ARGS__);fputc('\n',stderr);}while(0)
static uint8_t *base; static size_t span; static uintptr_t exidx; static int exidx_n;

/* ---- logging stubs: one thunk per unimplemented function ---- */
static void first_use(const char *n){
  static const char *seen[1024]; static int c;
  for(int i=0;i<c;i++) if(seen[i]==n) return;
  if(c<1024) seen[c++]=n;
  LOG("[stub] %s",n);
}
static int stub(const char *n){ first_use(n); return 0; }
static void *thunk(const char *name, void *fn){
  static uint32_t *p,*end;
  if(!p||p+4>end){ p=mmap(0,65536,7,MAP_PRIVATE|MAP_ANONYMOUS,-1,0); end=p+16384; }
  uint32_t *t=p; p+=4;
  t[0]=0xe59f0000; t[1]=0xe59ff000; t[2]=(uint32_t)name; t[3]=(uint32_t)fn;
  __builtin___clear_cache((char*)t,(char*)(t+4));
  return t;
}

/* ---- bionic data symbols ---- */
static char sF[3][84];
static FILE *F(void *f){
  if(f==sF[0]) return stdin;
  if(f==sF[1]) return stdout;
  if(f==sF[2]) return stderr;
  return f;
}
static char ctab[257]; static short lotab[257],uptab[257];
static const char *ctype_p=ctab; static const short *lo_p=lotab,*up_p=uptab;
static uintptr_t guard=0x2b7e1516;
static void init_tables(void){
  lotab[0]=uptab[0]=-1;
  for(int c=0;c<256;c++){
    int v=0;
    if(c<128){
      if(isupper(c))v|=1; if(islower(c))v|=2; if(isdigit(c))v|=4; if(isspace(c))v|=8;
      if(ispunct(c))v|=16; if(iscntrl(c))v|=32; if(isxdigit(c)&&!isdigit(c))v|=64; if(c==' ')v|=128;
    }
    ctab[c+1]=v; lotab[c+1]=c<128?tolower(c):c; uptab[c+1]=c<128?toupper(c):c;
  }
}

/* ---- stdio ---- */
static int w_fprintf(void *f,const char *m,...){va_list a;va_start(a,m);int r=vfprintf(F(f),m,a);va_end(a);return r;}
static int w_vfprintf(void *f,const char *m,va_list a){return vfprintf(F(f),m,a);}
static int w_fputs(const char *s,void *f){return fputs(s,F(f));}
static int w_fputc(int c,void *f){return fputc(c,F(f));}
static size_t w_fwrite(const void *p,size_t a,size_t b,void *f){return fwrite(p,a,b,F(f));}
static size_t w_fread(void *p,size_t a,size_t b,void *f){return fread(p,a,b,F(f));}
static int w_fflush(void *f){return fflush(f?F(f):NULL);}
static int w_fclose(void *f){return fclose(F(f));}
static int w_fseek(void *f,long o,int w){return fseek(F(f),o,w);}
static long w_ftell(void *f){return ftell(F(f));}
static int w_fseeko(void *f,long o,int w){return fseeko(F(f),o,w);}
static long w_ftello(void *f){return ftello(F(f));}
static int w_ferror(void *f){return ferror(F(f));}
static int w_getc(void *f){return fgetc(F(f));}
static int w_ungetc(int c,void *f){return ungetc(c,F(f));}
static int w_setvbuf(void *f,char *b,int m,size_t n){return setvbuf(F(f),b,m,n);}
static char *w_fgets(char *s,int n,void *f){return fgets(s,n,F(f));}
static wint_t w_getwc(void *f){return getwc(F(f));}
static wint_t w_putwc(wchar_t c,void *f){return putwc(c,F(f));}
static wint_t w_ungetwc(wint_t c,void *f){return ungetwc(c,F(f));}
static FILE *w_fopen(const char *p,const char *m){
  FILE *f=fopen(p,m);
  if(!f&&*m=='r'){ char b[1024]; snprintf(b,sizeof b,"assets/%s",p); f=fopen(b,m); }
  LOG("[fopen] %s (%s) %s",p,m,f?"ok":"MISSING");
  return f;
}
static FILE *w_freopen(const char *p,const char *m,void *f){return freopen(p,m,F(f));}
static int w_open(const char *p,int fl,...){va_list a;va_start(a,fl);int m=va_arg(a,int);va_end(a);
  int r=open(p,fl,m); LOG("[open] %s -> %d",p,r); return r;}
static int w_stat(const char *p,void *s){return stat64(p,s);}
static int w_fstat(int fd,void *s){return fstat64(fd,s);}

/* ---- math (softfp) ---- */
#define F1(n) static SF float w_##n(float a){return n(a);}
#define F2(n) static SF float w_##n(float a,float b){return n(a,b);}
#define D1(n) static SF double w_##n(double a){return n(a);}
#define D2(n) static SF double w_##n(double a,double b){return n(a,b);}
F1(sqrtf) F1(cosf) F1(sinf) F1(floorf) F1(acosf) F1(ceilf) F1(tanf) F2(fmodf) F2(atan2f)
D1(floor) D1(sqrt) D1(cos) D1(sin) D1(log) D1(tan) D1(tanh) D1(sinh) D1(log10) D1(exp) D1(cosh)
D1(ceil) D1(atan) D1(asin) D1(acos) D2(fmod) D2(pow) D2(atan2)
static SF double w_ldexp(double a,int e){return ldexp(a,e);}
static SF double w_frexp(double a,int *e){return frexp(a,e);}
static SF double w_modf(double a,double *i){return modf(a,i);}
static SF double w_strtod(const char *s,char **e){return strtod(s,e);}
static SF double w_difftime(time_t a,time_t b){return difftime(a,b);}

/* ---- threads: bionic objects are 4 bytes, so they hold pointers ---- */
static pthread_mutex_t big=PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t *mk_mutex(int type){
  pthread_mutex_t *m=malloc(sizeof *m); pthread_mutexattr_t a;
  pthread_mutexattr_init(&a); pthread_mutexattr_settype(&a,type); pthread_mutex_init(m,&a); return m;
}
static pthread_mutex_t *M(uintptr_t *s){
  pthread_mutex_lock(&big);
  if(*s<0x10000) *s=(uintptr_t)mk_mutex(*s==0x4000?PTHREAD_MUTEX_RECURSIVE:PTHREAD_MUTEX_NORMAL);
  pthread_mutex_unlock(&big); return (void*)*s;
}
static int w_minit(uintptr_t *s,const int *attr){*s=(uintptr_t)mk_mutex(attr?*attr:0);return 0;}
static int w_mdestroy(uintptr_t *s){if(*s>=0x10000){pthread_mutex_destroy((void*)*s);free((void*)*s);}*s=0;return 0;}
static int w_mlock(uintptr_t *s){return pthread_mutex_lock(M(s));}
static int w_mtry(uintptr_t *s){return pthread_mutex_trylock(M(s));}
static int w_munlock(uintptr_t *s){return pthread_mutex_unlock(M(s));}
static int w_ainit(int *a){*a=0;return 0;}
static int w_asettype(int *a,int t){*a=t;return 0;}
static int w_zero(void){return 0;}
static pthread_cond_t *mk_cond(void){
  pthread_cond_t *c=malloc(sizeof *c); pthread_condattr_t a;
  pthread_condattr_init(&a); pthread_condattr_setclock(&a,CLOCK_MONOTONIC); pthread_cond_init(c,&a); return c;
}
static pthread_cond_t *C(uintptr_t *s){
  pthread_mutex_lock(&big); if(*s<0x10000) *s=(uintptr_t)mk_cond(); pthread_mutex_unlock(&big); return (void*)*s;
}
static int w_cinit(uintptr_t *s){*s=(uintptr_t)mk_cond();return 0;}
static int w_cdestroy(uintptr_t *s){if(*s>=0x10000){pthread_cond_destroy((void*)*s);free((void*)*s);}*s=0;return 0;}
static int w_cbroadcast(uintptr_t *s){return pthread_cond_broadcast(C(s));}
static int w_cwait(uintptr_t *s,uintptr_t *m){return pthread_cond_wait(C(s),M(m));}
static int w_ctimed(uintptr_t *s,uintptr_t *m,const struct timespec *t){return pthread_cond_timedwait(C(s),M(m),t);}
static int w_tcreate(pthread_t *t,const void *attr,void *(*fn)(void*),void *arg){
  LOG("[thread] new thread at lib+0x%x",(unsigned)((uint8_t*)fn-base)); return pthread_create(t,NULL,fn,arg);
}

/* ---- misc Android ---- */
static int a_log(int pr,const char *tag,const char *fmt,...){
  va_list a;va_start(a,fmt);fprintf(stderr,"[android:%s] ",tag);vfprintf(stderr,fmt,a);fputc('\n',stderr);va_end(a);return 0;
}
static uintptr_t w_exidx(uintptr_t pc,int *n){
  if(pc>=(uintptr_t)base && pc<(uintptr_t)base+span){*n=exidx_n;return exidx;}
  *n=0;return 0;
}

/* ---- GL: record only, draw nothing ---- */
static unsigned ids=1;
static const char *g_str(unsigned n){first_use("glGetString");return n==0x1F03?"GL_OES_compressed_ETC1_RGB8_texture":"OpenGL ES 2.0 stub";}
static unsigned g_new(void){first_use("glCreate*");return ids++;}
static void g_gen(int n,unsigned *o){first_use("glGen*");while(n-->0)*o++=ids++;}
static void g_getiv(unsigned o,unsigned p,int *v){first_use("glGet*iv");*v=(p==0x8B84||p==0x8B86||p==0x8B89)?0:1;}
static void g_int(unsigned p,int *v){first_use("glGetIntegerv");*v=p==0x0D33?2048:8;}
static void g_tex(unsigned t,int l,int i,int w,int h){LOG("[tex] %dx%d fmt=0x%x level=%d",w,h,i,l);}
static void g_ctex(unsigned t,int l,unsigned i,int w,int h){LOG("[ctex] %dx%d fmt=0x%x level=%d",w,h,i,l);}

int my_setjmp(void*); void my_longjmp(void*,int);
#define W(n,f) {n,(void*)f}
#define P(n) {#n,(void*)n}
#define M_(n) {#n,(void*)w_##n}
static const struct {const char *n;void *f;} tab[]={
  {"__sF",sF},{"_ctype_",&ctype_p},{"_tolower_tab_",&lo_p},{"_toupper_tab_",&up_p},{"__stack_chk_guard",&guard},
  W("__errno",__errno_location),W("__android_log_print",a_log),W("dl_unwind_find_exidx",w_exidx),
  W("setjmp",my_setjmp),W("longjmp",my_longjmp),W("__srget",w_getc),W("strerror_r",__xpg_strerror_r),
  M_(fprintf),M_(vfprintf),M_(fputs),M_(fputc),W("putc",w_fputc),M_(fwrite),M_(fread),M_(fflush),M_(fclose),M_(fseek),
  M_(ftell),M_(fseeko),M_(ftello),M_(ferror),M_(getc),M_(ungetc),M_(setvbuf),M_(fgets),M_(getwc),M_(putwc),
  M_(ungetwc),M_(fopen),M_(freopen),M_(open),M_(stat),M_(fstat),W("readdir",readdir64),W("readdir_r",readdir64_r),
  M_(sqrtf),M_(cosf),M_(sinf),M_(floorf),M_(acosf),M_(ceilf),M_(tanf),M_(fmodf),M_(atan2f),M_(floor),M_(sqrt),
  M_(cos),M_(sin),M_(log),M_(tan),M_(tanh),M_(sinh),M_(log10),M_(exp),M_(cosh),M_(ceil),M_(atan),M_(asin),M_(acos),
  M_(fmod),M_(pow),M_(atan2),M_(ldexp),M_(frexp),M_(modf),M_(strtod),M_(difftime),
  W("pthread_mutex_init",w_minit),W("pthread_mutex_destroy",w_mdestroy),W("pthread_mutex_lock",w_mlock),
  W("pthread_mutex_trylock",w_mtry),W("pthread_mutex_unlock",w_munlock),W("pthread_mutexattr_init",w_ainit),
  W("pthread_mutexattr_settype",w_asettype),W("pthread_mutexattr_destroy",w_zero),W("pthread_condattr_init",w_zero),
  W("pthread_condattr_destroy",w_zero),W("pthread_cond_init",w_cinit),W("pthread_cond_destroy",w_cdestroy),
  W("pthread_cond_broadcast",w_cbroadcast),W("pthread_cond_wait",w_cwait),
  W("pthread_cond_timedwait_monotonic",w_ctimed),W("pthread_create",w_tcreate),
  W("glGetString",g_str),W("glCreateShader",g_new),W("glCreateProgram",g_new),W("glGenTextures",g_gen),
  W("glGenBuffers",g_gen),W("glGenFramebuffers",g_gen),W("glGenRenderbuffers",g_gen),W("glGetShaderiv",g_getiv),
  W("glGetProgramiv",g_getiv),W("glGetIntegerv",g_int),W("glTexImage2D",g_tex),W("glCompressedTexImage2D",g_ctex),
  P(strlen),P(memcmp),P(memset),P(memmove),P(memcpy),P(time),P(localtime),P(mktime),P(lrand48),P(srand48),P(sprintf),
  P(snprintf),P(vsnprintf),P(vsprintf),P(sscanf),P(atoi),P(atol),P(strtol),P(strtoul),P(strtoll),P(strcat),P(strchr),
  P(strstr),P(strcmp),P(strncpy),P(strcpy),P(strrchr),P(strcspn),P(strncat),P(strpbrk),P(strncmp),P(strcasecmp),
  P(strncasecmp),P(strcoll),P(strdup),P(strtok_r),P(memchr),P(memmem),P(memrchr),P(malloc),P(free),P(calloc),
  P(realloc),P(qsort),P(abort),P(exit),P(getenv),P(printf),P(strftime),P(gmtime),P(gmtime_r),P(localtime_r),
  P(remove),P(rename),P(mkdir),P(chmod),P(rmdir),P(unlink),P(access),P(read),P(write),P(close),P(lseek),P(fsync),
  P(opendir),P(closedir),P(getcwd),P(mmap),P(munmap),P(fnmatch),P(clock),P(clock_gettime),P(gettimeofday),
  P(nanosleep),P(sched_yield),P(strerror),P(getpid),P(getuid),P(geteuid),P(getgid),P(getegid),P(setlocale),
  P(wctype),P(towupper),P(towlower),P(iswctype),P(wctob),P(btowc),P(wmemcpy),P(wmemset),P(wmemchr),P(wmemmove),
  P(wmemcmp),P(wcslen),P(wcrtomb),P(mbrtowc),P(strxfrm),P(wcscoll),P(wcsxfrm),P(wcsftime),P(syscall),P(tmpfile),
  P(pthread_join),P(pthread_detach),P(pthread_once),P(pthread_key_create),P(pthread_key_delete),
  P(pthread_setspecific),P(pthread_getspecific),
};
static void *resolve(const char *n){
  for(unsigned i=0;i<sizeof tab/sizeof *tab;i++) if(!strcmp(n,tab[i].n)) return tab[i].f;
  return thunk(strdup(n),stub);
}

/* ---- ELF loader ---- */
static Elf32_Sym *syms; static const char *strs; static uint32_t nsyms;
static void *sym(const char *n){
  for(uint32_t i=1;i<nsyms;i++) if(syms[i].st_shndx&&!strcmp(strs+syms[i].st_name,n)) return base+syms[i].st_value;
  return 0;
}
static void reloc(Elf32_Rel *r,size_t bytes){
  for(size_t i=0;i<bytes/sizeof *r;i++){
    uint32_t *w=(void*)(base+r[i].r_offset), type=ELF32_R_TYPE(r[i].r_info), k=ELF32_R_SYM(r[i].r_info);
    Elf32_Sym *s=&syms[k]; uintptr_t v=0;
    if(k) v=s->st_shndx?(uintptr_t)base+s->st_value:(uintptr_t)resolve(strs+s->st_name);
    if(type==R_ARM_RELATIVE) *w+=(uintptr_t)base;
    else if(type==R_ARM_ABS32) *w+=v;
    else if(type==R_ARM_GLOB_DAT||type==R_ARM_JUMP_SLOT) *w=v;
    else if(type){LOG("unknown reloc %u",type);exit(1);}
  }
}
static void load(const char *path){
  FILE *f=fopen(path,"rb"); if(!f){perror(path);exit(1);}
  fseek(f,0,SEEK_END); long n=ftell(f); rewind(f);
  uint8_t *img=malloc(n); if(fread(img,1,n,f)!=(size_t)n){LOG("short read");exit(1);} fclose(f);
  Elf32_Ehdr *e=(void*)img; Elf32_Phdr *p=(void*)(img+e->e_phoff), *dy=0;
  for(int i=0;i<e->e_phnum;i++) if(p[i].p_type==PT_LOAD && p[i].p_vaddr+p[i].p_memsz>span) span=p[i].p_vaddr+p[i].p_memsz;
  base=mmap(0,span,7,MAP_PRIVATE|MAP_ANONYMOUS,-1,0); if(base==MAP_FAILED){perror("mmap");exit(1);}
  for(int i=0;i<e->e_phnum;i++){
    if(p[i].p_type==PT_LOAD) memcpy(base+p[i].p_vaddr,img+p[i].p_offset,p[i].p_filesz);
    if(p[i].p_type==PT_DYNAMIC) dy=&p[i];
    if(p[i].p_type==PT_ARM_EXIDX){exidx=(uintptr_t)base+p[i].p_vaddr;exidx_n=p[i].p_memsz/8;}
  }
  Elf32_Rel *rel=0,*plt=0; size_t relsz=0,pltsz=0,inisz=0; void (**ini)(void)=0; void (*init1)(void)=0;
  for(Elf32_Dyn *d=(void*)(base+dy->p_vaddr);d->d_tag;d++){
    void *a=base+d->d_un.d_ptr;
    switch(d->d_tag){
      case DT_SYMTAB: syms=a; break; case DT_STRTAB: strs=a; break;
      case DT_HASH: nsyms=((uint32_t*)a)[1]; break;
      case DT_REL: rel=a; break; case DT_RELSZ: relsz=d->d_un.d_val; break;
      case DT_JMPREL: plt=a; break; case DT_PLTRELSZ: pltsz=d->d_un.d_val; break;
      case DT_INIT: init1=a; break; case DT_INIT_ARRAY: ini=a; break; case DT_INIT_ARRAYSZ: inisz=d->d_un.d_val; break;
    }
  }
  reloc(rel,relsz); reloc(plt,pltsz);
  __builtin___clear_cache((char*)base,(char*)base+span);
  LOG("[load] base=%p size=%zu; running constructors",base,span);
  if(init1) init1();
  for(size_t i=0;i<inisz/4;i++) if((uintptr_t)ini[i]+1>1) ini[i]();
  free(img);
}

/* ---- fake JNI ---- */
static void *envtab[256],*vmtab[8]; static void **env=envtab,**vm=vmtab;
static void *j_class(void *e,const char *n){LOG("[jni] FindClass %s",n);return strdup(n);}
static void *j_method(void *e,void *c,const char *n,const char *s){
  char *id; if(asprintf(&id,"%s.%s %s",c?(char*)c:"?",n,s)<0) return 0; LOG("[jni] lookup %s",id); return id;
}
static void *j_call(void *e,void *o,const char *id){
  LOG("[jni] call %s",id?id:"?");
  if(!id) return 0;
  if(strstr(id,")Ljava/lang/String;")) return strstr(id,"Path")||strstr(id,"Directory")?".":"en";
  const char *r=strchr(id,')'); return r&&(r[1]=='L'||r[1]=='[')?"object":0;
}
static void *j_ref(void *e,void *o){return o;}
static void *j_objclass(void *e,void *o){return "object";}
static void *j_newstr(void *e,const char *s){return strdup(s?s:"");}
static const char *j_chars(void *e,const char *s,uint8_t *copy){if(copy)*copy=0;return s?s:"";}
static int j_len(void *e,const char *s){return s?strlen(s):0;}
static int j_getvm(void *e,void ***out){*out=(void**)&vm;return 0;}
static int vm_env(void *v,void ***out){*out=(void**)&env;return 0;}
typedef struct{int len;uint8_t d[];} Arr;
static Arr *new_arr(int n){Arr *a=calloc(1,sizeof *a+n+1);a->len=n;return a;}
static Arr *read_asset(const char *p){
  const char *pre[]={"","assets/","assets/data/"}; char b[1024]; FILE *f=0;
  for(int i=0;i<3&&!f;i++){snprintf(b,sizeof b,"%s%s",pre[i],p);f=fopen(b,"rb");}
  LOG("[asset] %s %s",p,f?b:"MISSING"); if(!f) return 0;
  fseek(f,0,SEEK_END);long n=ftell(f);rewind(f); Arr *a=new_arr(n<0?0:n);
  if(fread(a->d,1,a->len,f)!=(size_t)a->len) a->len=0;
  fclose(f); return a;
}
static void *obj_v(void *e,void *o,const char *id,va_list ap){
  if(id&&strstr(id,"FileReader.readFile ")) return read_asset(va_arg(ap,const char*));
  return j_call(e,o,id);
}
static void *obj_dots(void *e,void *o,const char *id,...){va_list a;va_start(a,id);void *r=obj_v(e,o,id,a);va_end(a);return r;}
static int j_alen(void *e,Arr *a){return a?a->len:0;}
static Arr *j_bnew(void *e,int n){return new_arr(n);}
static uint8_t *j_belems(void *e,Arr *a,uint8_t *copy){if(copy)*copy=0;return a?a->d:0;}
static void j_bget(void *e,Arr *a,int s,int n,void *o){if(a&&s>=0&&n>=0&&s+n<=a->len)memcpy(o,a->d+s,n);}
static void j_bset(void *e,Arr *a,int s,int n,const void *in){if(a&&s>=0&&n>=0&&s+n<=a->len)memcpy(a->d+s,in,n);}
static void *j_newobj(void *e,void *c){LOG("[jni] new object %s",(char*)c);return c;}
static void j_region(void *e,const char *s,int start,int len,char *out){
  if(!s)s=""; int n=strlen(s); if(start<0||start>n)start=n; if(len>n-start)len=n-start; memcpy(out,s+start,len); out[len]=0; }
static void init_jni(void){
  for(int i=0;i<256;i++){char *n;if(asprintf(&n,"JNIEnv slot %d",i)>0)envtab[i]=thunk(n,stub);}
  envtab[6]=j_class; envtab[21]=envtab[25]=j_ref; envtab[22]=envtab[23]=envtab[17]=envtab[170]=w_zero;
  envtab[15]=envtab[228]=w_zero; envtab[31]=j_objclass; envtab[33]=envtab[113]=envtab[94]=envtab[144]=j_method;
  int calls[]={34,37,49,55,61,114,117,129,135,141};
  for(int i=0;i<10;i++) envtab[calls[i]]=envtab[calls[i]+1]=envtab[calls[i]+2]=j_call;
  envtab[167]=j_newstr; envtab[168]=j_len; envtab[169]=j_chars; envtab[219]=j_getvm;
  envtab[28]=envtab[29]=envtab[30]=j_newobj; envtab[164]=j_len; envtab[221]=j_region;
  envtab[34]=envtab[114]=obj_dots; envtab[35]=envtab[115]=obj_v;
  envtab[171]=j_alen; envtab[176]=j_bnew; envtab[184]=j_belems; envtab[192]=w_zero; envtab[200]=j_bget; envtab[208]=j_bset;
  for(int i=0;i<8;i++) vmtab[i]=w_zero;
  vmtab[4]=vmtab[6]=vmtab[7]=vm_env;
}

static void crash(int s,siginfo_t *si,void *u){
  mcontext_t *m=&((ucontext_t*)u)->uc_mcontext;
  char b[200];
  int n=snprintf(b,sizeof b,"\n[CRASH] signal %d addr=%p pc=lib+0x%lx lr=lib+0x%lx\n",s,si->si_addr,
    m->arm_pc-(unsigned long)base,m->arm_lr-(unsigned long)base);
  if(write(2,b,n)<0){} _exit(2);
}

int main(int argc,char **argv){
  setvbuf(stderr,0,_IONBF,0);
  struct sigaction sa={0}; sa.sa_sigaction=crash; sa.sa_flags=SA_SIGINFO;
  sigaction(SIGSEGV,&sa,0); sigaction(SIGILL,&sa,0); sigaction(SIGBUS,&sa,0); sigaction(SIGABRT,&sa,0);
  init_tables(); init_jni();
  load(argc>1?argv[1]:"libAngryBirdsClassic.so");
  int (*onload)(void*,void*)=sym("JNI_OnLoad");
  int (*init)(void*,void*,int,int,void*)=sym("Java_com_rovio_fusion_MyRenderer_nativeInit");
  int (*resize)(void*,void*,int,int)=sym("Java_com_rovio_fusion_MyRenderer_nativeResize");
  int (*update)(void*,void*)=sym("Java_com_rovio_fusion_MyRenderer_nativeUpdate");
  if(!init||!update){LOG("entry points not found");return 1;}
  if(onload) LOG("[run] JNI_OnLoad = 0x%x",onload(&vm,0));
  LOG("[run] nativeInit");
  LOG("[run] nativeInit = %d",init(&env,"renderer",640,480,"."));
  if(resize) LOG("[run] nativeResize = %d",resize(&env,"renderer",640,480));
  for(int i=0;i<120;i++){
    int r=update(&env,"renderer");
    if(i<3||!r) LOG("[run] frame %d -> %d",i,r);
    if(!r) break;
    usleep(16000);
  }
  LOG("[run] done"); _exit(0);
}
