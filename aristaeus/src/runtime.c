#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <errno.h>
#include <stdint.h>
#include <setjmp.h>
typedef struct{long long len,cap;size_t size;char*data;}List;static int depth;
typedef struct Try{jmp_buf j;struct Try*prev;int depth;}Try;static Try*ari_top;static const char*ari_err;
static const char*ari_dup(const char*s,size_t n);
static void ari_fail(const char*m,int l){if(ari_top){ari_err="out of memory";if(strcmp(m,ari_err))ari_err=ari_dup(m,strlen(m));longjmp(ari_top->j,1);}fflush(stdout);if(l)fprintf(stderr,"runtime error, %s:%d: %s\n",ari_files[l>>20],l&0xFFFFF,m);else fprintf(stderr,"runtime error: %s\n",m);exit(1);}
/* conservative mark-and-sweep collector: roots are the stack, registers and globals */
typedef struct{char*p;size_t n;int mark;}Obj;
static Obj*objs;static size_t nobj,capobj,*todo,ntodo,live,limit=1<<22;static char*ari_bottom;static int ari_stress;
static void ari_roots(void);
static int by_addr(const void*a,const void*b){const char*x=((const Obj*)a)->p,*y=((const Obj*)b)->p;return x<y?-1:x>y;}
static void ari_mark(uintptr_t w){size_t lo=0,hi=nobj;while(lo<hi){size_t m=(lo+hi)/2;if((uintptr_t)objs[m].p<=w)lo=m+1;else hi=m;}
 if(!lo)return;Obj*o=&objs[lo-1];if(w<(uintptr_t)o->p+o->n&&!o->mark){o->mark=1;todo[ntodo++]=lo-1;}}
__attribute__((noinline))static void ari_stack(void){char here;char*a=&here,*b=ari_bottom;if(a>b){char*t=a;a=b;b=t;}
 a=(char*)(((uintptr_t)a+7)&~(uintptr_t)7);for(;a+8<=b;a+=8){uintptr_t w;memcpy(&w,a,8);ari_mark(w);}}
static void ari_collect(void){jmp_buf regs;setjmp(regs);qsort(objs,nobj,sizeof*objs,by_addr);ntodo=0;
 ari_stack();ari_roots();
 while(ntodo){Obj o=objs[todo[--ntodo]];for(size_t i=0;i+8<=o.n;i+=8){uintptr_t w;memcpy(&w,o.p+i,8);ari_mark(w);}}
 size_t k=0;live=0;for(size_t i=0;i<nobj;i++){if(objs[i].mark){objs[i].mark=0;live+=objs[i].n;objs[k++]=objs[i];}else free(objs[i].p);}
 nobj=k;limit=live*2+(1<<22);}
static void*ari_gc(size_t n){if(!n)n=1;if(nobj&&(ari_stress||live+n>limit))ari_collect();
 char*p=calloc(1,n);if(!p){ari_collect();p=calloc(1,n);}if(!p)ari_fail("out of memory",0);
 if(nobj==capobj){capobj=capobj*2+1024;objs=realloc(objs,capobj*sizeof*objs);todo=realloc(todo,capobj*sizeof*todo);if(!objs||!todo)ari_fail("out of memory",0);}
 objs[nobj].p=p;objs[nobj].n=n;objs[nobj++].mark=0;live+=n;return p;}
#define OP(n,b) static long long ari_##n(long long x,long long y,int l){long long r;if(b(x,y,&r))ari_fail("integer overflow",l);return r;}
OP(add,__builtin_add_overflow) OP(sub,__builtin_sub_overflow) OP(mul,__builtin_mul_overflow)
static long long ari_div(long long a,long long b,int l){if(!b)ari_fail("divide by zero",l);if(b==-1)return ari_sub(0,a,l);return a/b-((a%b!=0)&&((a<0)!=(b<0)));}
static long long ari_mod(long long a,long long b,int l){if(!b)ari_fail("divide by zero",l);if(b==-1)return 0;long long r=a%b;return r&&((r<0)!=(b<0))?r+b:r;}
static List*ari_new(size_t s){List*x=ari_gc(sizeof*x);x->len=x->cap=0;x->size=s;x->data=0;return x;}
static void*ari_push(List*x){if(x->len==x->cap){x->cap=x->cap*2+4;char*d=ari_gc(x->cap*x->size);if(x->len)memcpy(d,x->data,x->len*x->size);x->data=d;}return x->data+x->size*x->len++;}
static void*ari_at(List*x,long long i,int l){if(i<1||i>x->len)ari_fail("index out of range",l);return x->data+x->size*(i-1);}
static void*ari_pop(List*x,int l){if(!x->len)ari_fail("pop from an empty list",l);return x->data+x->size*--x->len;}
static const char*ari_dup(const char*s,size_t n){char*r=ari_gc(n+1);memcpy(r,s,n);r[n]=0;return r;}
static const char*ari_char(const char*s,long long i,int l){if(i<1||i>(long long)strlen(s))ari_fail("index out of range",l);return ari_dup(s+i-1,1);}
static const char*ari_join(const char*a,const char*b);
static const char*s_i(long long v){char t[32];snprintf(t,32,"%lld",v);return ari_dup(t,strlen(t));}
static const char*s_f(double v){char t[32];snprintf(t,32,"%.14g",v);if(!strpbrk(t,".en"))strcat(t,".0");return ari_dup(t,strlen(t));}
static const char*s_b(_Bool v){return v?"true":"false";}static const char*s_s(const char*v){return v;}
#define STR(x) _Generic((x),long long:s_i,double:s_f,_Bool:s_b,const char*:s_s)(x)
static void w_s(const char*s){fputs(s,stdout);}static void w_i(long long v){w_s(s_i(v));}static void w_f(double v){w_s(s_f(v));}static void w_b(_Bool v){w_s(s_b(v));}
static void w_l(List*x){(void)x;w_s("<list>");}
#define SHOW(x) _Generic((x),long long:w_i,double:w_f,_Bool:w_b,const char*:w_s,List*:w_l)(x)
static long long ari_parse_i(const char*s,int l){char*e;errno=0;long long v=strtoll(s,&e,10);if(e==s||*e||errno)ari_fail("not an int",l);return v;}
static double ari_parse_f(const char*s,int l){char*e;double v=strtod(s,&e);if(e==s||*e)ari_fail("not a float",l);return v;}
static long long ari_trunc(double v,int l){if(!(v>=-9.2e18&&v<=9.2e18))ari_fail("float too big for int",l);return (long long)v;}
static const char*ari_read(void){size_t n=0,c=64;char*s=malloc(c);int ch;if(!s)ari_fail("out of memory",0);
 while((ch=getchar())!=EOF&&ch!='\n'){if(n+2>c){s=realloc(s,c*=2);if(!s)ari_fail("out of memory",0);}s[n++]=ch;}
 const char*r=ari_dup(s,n);free(s);return r;}

/* ---------- maps: string keys, open-addressed hash index over two lists ---------- */
typedef struct{List*keys,*vals;long long*slot;size_t nslot;}Map;
static size_t ari_hash(const char*s){size_t h=1469598103u;while(*s)h=(h^(unsigned char)*s++)*16777619u;return h;}
static size_t ari_slot(Map*m,const char*k){size_t i=ari_hash(k)&(m->nslot-1);
 while(m->slot[i]&&strcmp(((const char**)m->keys->data)[m->slot[i]-1],k))i=(i+1)&(m->nslot-1);return i;}
static void ari_index(Map*m,size_t n){long long*s=ari_gc(n*sizeof*s);m->slot=s;m->nslot=n;
 for(long long i=0;i<m->keys->len;i++)m->slot[ari_slot(m,((const char**)m->keys->data)[i])]=i+1;}
static Map*ari_map(size_t size){Map*m=ari_gc(sizeof*m);m->keys=ari_new(sizeof(char*));m->vals=ari_new(size);ari_index(m,8);return m;}
static long long ari_find(Map*m,const char*k){return m->slot[ari_slot(m,k)]-1;}
static void*ari_put(Map*m,const char*k){long long i=ari_find(m,k);
 if(i<0){if((size_t)(m->keys->len+1)*2>m->nslot)ari_index(m,m->nslot*2);
  i=m->keys->len;*(const char**)ari_push(m->keys)=k;ari_push(m->vals);m->slot[ari_slot(m,k)]=i+1;}
 return m->vals->data+m->vals->size*i;}
static void*ari_get(Map*m,const char*k,int l){long long i=ari_find(m,k);if(i<0)ari_fail("key not in map",l);return m->vals->data+m->vals->size*i;}
static void ari_remove(Map*m,const char*k){long long i=ari_find(m,k);if(i<0)return;long long last=--m->keys->len;m->vals->len--;
 ((const char**)m->keys->data)[i]=((const char**)m->keys->data)[last];
 memmove(m->vals->data+m->vals->size*i,m->vals->data+m->vals->size*last,m->vals->size);ari_index(m,m->nslot);}
static List*ari_keys(Map*m){List*x=ari_new(sizeof(char*));for(long long i=0;i<m->keys->len;i++){const char*k=((const char**)m->keys->data)[i];*(const char**)ari_push(x)=k;}return x;}

/* ---------- files ---------- */
static const char*ari_read_file(const char*path,int l){FILE*f=fopen(path,"rb");if(!f)ari_fail("can't open file",l);
 size_t n=0,c=4096;char*s=malloc(c);int ch;if(!s)ari_fail("out of memory",l);
 while((ch=fgetc(f))!=EOF){if(!ch)ari_fail("file is not text",l);if(n+2>c){s=realloc(s,c*=2);if(!s)ari_fail("out of memory",l);}s[n++]=ch;}
 if(ferror(f))ari_fail("can't read file",l);fclose(f);const char*r=ari_dup(s,n);free(s);return r;}
static void ari_write(const char*path,const char*text,const char*mode,int l){FILE*f=fopen(path,mode);if(!f)ari_fail("can't open file for writing",l);
 int bad=fputs(text,f)<0;if(fclose(f)||bad)ari_fail("can't write file",l);}
static _Bool ari_exists(const char*path){FILE*f=fopen(path,"rb");if(f)fclose(f);return f!=0;}

/* ---------- random numbers and time ---------- */
#include <time.h>
static double ari_clock_seconds(int l){(void)l;struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec/1e9;}
static long long ari_random(long long lo,long long hi,int l){static unsigned long long s;if(hi<lo)ari_fail("random: high is below low",l);
 if(!s)s=((unsigned long long)time(0)<<20)^(unsigned long long)clock()^0x9E3779B97F4A7C15ULL;s^=s<<13;s^=s>>7;s^=s<<17;
 unsigned long long span=(unsigned long long)hi-(unsigned long long)lo+1;return (long long)((unsigned long long)lo+(span?s%span:s));}

/* ---------- two-player networking: one TCP connection, one message per line ---------- */
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <netdb.h>
#include <sys/socket.h>
#include <netinet/in.h>
static int net_server=-1,net_peer=-1;static char net_buf[65536];static size_t net_len;
static void ari_net_setup(int fd){fcntl(fd,F_SETFL,fcntl(fd,F_GETFL,0)|O_NONBLOCK);signal(SIGPIPE,SIG_IGN);}
static void ari_net_drop(void){if(net_peer>=0)close(net_peer);net_peer=-1;net_len=0;}
static void ari_net_accept(void){if(net_peer<0&&net_server>=0){net_peer=accept(net_server,0,0);if(net_peer>=0)ari_net_setup(net_peer);}}
static void ari_net_host(long long port,int l){if(port<1||port>65535)ari_fail("bad port",l);if(net_server>=0)ari_fail("already hosting",l);
 net_server=socket(AF_INET,SOCK_STREAM,0);int yes=1;setsockopt(net_server,SOL_SOCKET,SO_REUSEADDR,&yes,sizeof yes);
 struct sockaddr_in a={0};a.sin_family=AF_INET;a.sin_port=htons(port);a.sin_addr.s_addr=htonl(INADDR_ANY);
 if(net_server<0||bind(net_server,(struct sockaddr*)&a,sizeof a)||listen(net_server,1))ari_fail("could not host on that port",l);ari_net_setup(net_server);}
static _Bool ari_net_join(const char*host,long long port,int l){if(port<1||port>65535)ari_fail("bad port",l);ari_net_drop();
 struct addrinfo h={0},*r;h.ai_family=AF_INET;h.ai_socktype=SOCK_STREAM;char p[8];snprintf(p,8,"%lld",port);
 if(getaddrinfo(host,p,&h,&r))return 0;int fd=socket(r->ai_family,r->ai_socktype,r->ai_protocol);
 if(fd>=0&&connect(fd,r->ai_addr,r->ai_addrlen)){close(fd);fd=-1;}freeaddrinfo(r);if(fd<0)return 0;ari_net_setup(fd);net_peer=fd;return 1;}
static _Bool ari_net_connected(int l){(void)l;ari_net_accept();return net_peer>=0;}
static void ari_net_send(const char*s,int l){if(strchr(s,'\n'))ari_fail("a message can't contain a newline",l);ari_net_accept();if(net_peer<0)return;
 size_t n=strlen(s);for(size_t i=0,tries=0;i<=n;){const char*p=i<n?s+i:"\n";ssize_t k=send(net_peer,p,i<n?n-i:1,0);
  if(k>0){i+=k;continue;}if((errno==EAGAIN||errno==EWOULDBLOCK)&&++tries<1000){usleep(1000);continue;}ari_net_drop();return;}}
static const char*ari_net_receive(int l){ari_net_accept();
 if(net_peer>=0&&net_len<sizeof net_buf){ssize_t k=recv(net_peer,net_buf+net_len,sizeof net_buf-net_len,0);
  if(k>0)net_len+=k;else if(k==0||(errno!=EAGAIN&&errno!=EWOULDBLOCK)){if(!memchr(net_buf,'\n',net_len))ari_net_drop();}}
 char*e=memchr(net_buf,'\n',net_len);if(!e){if(net_len==sizeof net_buf)ari_fail("message too long",l);return "";}
 size_t n=e-net_buf;const char*m=ari_dup(net_buf,n);net_len-=n+1;memmove(net_buf,e+1,net_len);return m;}
static void ari_wait(double s,int l){(void)l;if(s>0){struct timespec t={(time_t)s,(long)((s-(time_t)s)*1e9)};nanosleep(&t,0);}}

/* ---------- strings, lists and the outside world ---------- */
static int ari_argc;static char**ari_argv;
static void ari_keep(List*x,const char*s){*(const char**)ari_push(x)=s;}
static List*ari_split(const char*s,const char*sep,int l){size_t n=strlen(sep);if(!n)ari_fail("split needs a separator",l);
 List*x=ari_new(sizeof(char*));const char*e;while((e=strstr(s,sep))){ari_keep(x,ari_dup(s,e-s));s=e+n;}ari_keep(x,ari_dup(s,strlen(s)));return x;}
static const char*ari_glue(const char*const*p,long long n,const char*sep){size_t s=strlen(sep),total=1;for(long long i=0;i<n;i++)total+=strlen(p[i])+(i?s:0);
 char*r=ari_gc(total),*w=r;for(long long i=0;i<n;i++){if(i){memcpy(w,sep,s);w+=s;}size_t k=strlen(p[i]);memcpy(w,p[i],k);w+=k;}return r;}
static const char*ari_join(const char*a,const char*b){const char*p[2]={a,b};return ari_glue(p,2,"");}
static const char*ari_join_list(List*x,const char*sep,int l){(void)l;return ari_glue((const char**)x->data,x->len,sep);}
static const char*ari_trim(const char*s,int l){(void)l;while(*s&&strchr(" \t\r\n",*s))s++;size_t n=strlen(s);while(n&&strchr(" \t\r\n",s[n-1]))n--;return ari_dup(s,n);}
static const char*ari_case(const char*s,int up){char*r=(char*)ari_dup(s,strlen(s));for(char*p=r;*p;p++)if(up?(*p>='a'&&*p<='z'):(*p>='A'&&*p<='Z'))*p^=32;return r;}
static const char*ari_upper(const char*s,int l){(void)l;return ari_case(s,1);}static const char*ari_lower(const char*s,int l){(void)l;return ari_case(s,0);}
static long long ari_find_text(const char*s,const char*t,int l){(void)l;const char*p=strstr(s,t);return p?p-s+1:0;}
static const char*ari_replace(const char*s,const char*a,const char*b,int l){if(!*a)ari_fail("replace needs something to look for",l);return ari_join_list(ari_split(s,a,l),b,l);}
static const char*ari_substring(const char*s,long long i,long long j,int l){long long n=strlen(s);if(i<1||j>n||i>j+1)ari_fail("substring out of range",l);return ari_dup(s+i-1,j-i+1);}
static _Bool ari_starts_with(const char*s,const char*t,int l){(void)l;return !strncmp(s,t,strlen(t));}
static _Bool ari_ends_with(const char*s,const char*t,int l){(void)l;size_t a=strlen(s),b=strlen(t);return a>=b&&!strcmp(s+a-b,t);}
static double ari_sin(double v,int l){(void)l;return sin(v);}static double ari_cos(double v,int l){(void)l;return cos(v);}
static double ari_atan2(double y,double x,int l){(void)l;return atan2(y,x);}static double ari_pow(double a,double b,int l){(void)l;return pow(a,b);}
static long long ari_floor(double v,int l){return ari_trunc(floor(v),l);}static long long ari_ceil(double v,int l){return ari_trunc(ceil(v),l);}static long long ari_round(double v,int l){return ari_trunc(round(v),l);}
static int ari_by_i(const void*a,const void*b){long long x=*(const long long*)a,y=*(const long long*)b;return (x>y)-(x<y);}
static int ari_by_f(const void*a,const void*b){double x=*(const double*)a,y=*(const double*)b;return (x>y)-(x<y);}
static int ari_by_s(const void*a,const void*b){return strcmp(*(const char*const*)a,*(const char*const*)b);}
static void ari_sort(List*x,int k){if(x->len>1)qsort(x->data,x->len,x->size,k==0?ari_by_i:k==1?ari_by_f:ari_by_s);}
static void ari_reverse(List*x){for(long long i=0,j=x->len-1;i<j;i++,j--)for(size_t b=0;b<x->size;b++){char*p=x->data+i*x->size+b,*q=x->data+j*x->size+b,t=*p;*p=*q;*q=t;}}
static List*ari_args(int l){(void)l;List*x=ari_new(sizeof(char*));for(int i=1;i<ari_argc;i++)ari_keep(x,ari_argv[i]);return x;}
static const char*ari_env(const char*n,int l){(void)l;const char*v=getenv(n);return v?ari_dup(v,strlen(v)):"";}
static void ari_exit(long long c,int l){(void)l;fflush(stdout);exit((int)c);}
static void ari_error(const char*m,int l){ari_fail(m,l);}
static double ari_lerp(double a,double b,double t,int l){(void)l;return a+(b-a)*t;}
static long long ari_parse_int(const char*s,long long other,int l){(void)l;char*e;errno=0;long long v=strtoll(s,&e,10);return e==s||*e||errno?other:v;}
static double ari_parse_float(const char*s,double other,int l){(void)l;char*e;double v=strtod(s,&e);return e==s||*e?other:v;}
static const char*ari_rgb(long long r,long long g,long long b,int l){if(r<0||r>255||g<0||g>255||b<0||b>255)ari_fail("rgb values go from 0 to 255",l);
 char t[8];snprintf(t,8,"#%02x%02x%02x",(int)r,(int)g,(int)b);return ari_dup(t,7);}
