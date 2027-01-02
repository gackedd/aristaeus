#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <errno.h>
#include <stdint.h>
#include <setjmp.h>
typedef struct{long long len,cap;size_t size;char*data;}List;static int depth;
typedef struct Clo{void*code;}Clo;
typedef struct{char*p;size_t n,cap;}Str;
/* a loop that collects appends registers here, so an error can hand the partial string back */
typedef struct Bld{Str s;const char*volatile*target;struct Bld*prev;}Bld;static Bld*ari_bld;
typedef struct Try{jmp_buf j;struct Try*prev;int depth;Bld*bld;}Try;static Try*ari_top;static const char*ari_err;
static const char*ari_dup(const char*s,size_t n);
static int ari_errline;
static int ari_site[50002];   /* ari_site[d]: the line of the call made at depth d */
static void ari_trace(void){for(int d=depth-1;d>=0;d--){if(depth>12&&d==depth-9){fprintf(stderr,"  ... %d more calls\n",d-1);d=1;}int l=ari_site[d];if(l)fprintf(stderr,"  called from %s:%d\n",ari_files[l>>20],l&0xFFFFF);}}
static void ari_fail(const char*m,int l){if(ari_top){ari_errline=l;ari_err="out of memory";if(strcmp(m,ari_err))ari_err=ari_dup(m,strlen(m));while(ari_bld!=ari_top->bld){*ari_bld->target=ari_bld->s.p;ari_bld=ari_bld->prev;}longjmp(ari_top->j,1);}fflush(stdout);if(l)fprintf(stderr,"runtime error, %s:%d: %s\n",ari_files[l>>20],l&0xFFFFF,m);else fprintf(stderr,"runtime error: %s\n",m);ari_trace();exit(1);}
/* conservative mark-and-sweep collector: roots are the stack, registers and globals */
typedef struct{char*p;size_t n;int mark;}Obj;
static Obj*objs;static size_t nobj,capobj,*todo,ntodo,live,limit=1<<22;static char*ari_bottom;static int ari_stress;
static void ari_roots(void);
static void ari_mark_callbacks(void);
static int by_addr(const void*a,const void*b){const char*x=((const Obj*)a)->p,*y=((const Obj*)b)->p;return x<y?-1:x>y;}
static void ari_mark(uintptr_t w){size_t lo=0,hi=nobj;while(lo<hi){size_t m=(lo+hi)/2;if((uintptr_t)objs[m].p<=w)lo=m+1;else hi=m;}
 if(!lo)return;Obj*o=&objs[lo-1];if(w<(uintptr_t)o->p+o->n&&!o->mark){o->mark=1;todo[ntodo++]=lo-1;}}
__attribute__((noinline,no_sanitize_address))static void ari_stack(void){char here;char*a=&here,*b=ari_bottom;if(a>b){char*t=a;a=b;b=t;}
 a=(char*)(((uintptr_t)a+7)&~(uintptr_t)7);for(;a+8<=b;a+=8){uintptr_t w;memcpy(&w,a,8);ari_mark(w);}}
static struct{const char*s;size_t n;}ari_lens[64][2];
static size_t nsorted;
static void ari_order(void){size_t fresh=nobj-nsorted;if(!fresh)return;qsort(objs+nsorted,fresh,sizeof*objs,by_addr);if(!nsorted)return;
 Obj*t=malloc(fresh*sizeof*t);if(!t){qsort(objs,nobj,sizeof*objs,by_addr);return;}memcpy(t,objs+nsorted,fresh*sizeof*t);
 size_t i=nsorted,j=fresh,k=nobj;while(j){if(i&&objs[i-1].p>t[j-1].p)objs[--k]=objs[--i];else objs[--k]=t[--j];}free(t);}
static void ari_forget_hashes(void);
static void ari_collect(void){ari_forget_hashes();memset(ari_lens,0,sizeof ari_lens);__builtin_unwind_init();jmp_buf regs;setjmp(regs);ari_order();ntodo=0;
 ari_stack();ari_roots();ari_mark_callbacks();
 while(ntodo){Obj o=objs[todo[--ntodo]];for(size_t i=0;i+8<=o.n;i+=8){uintptr_t w;memcpy(&w,o.p+i,8);ari_mark(w);}}
 size_t k=0;live=0;for(size_t i=0;i<nobj;i++){if(objs[i].mark){objs[i].mark=0;live+=objs[i].n;objs[k++]=objs[i];}else free(objs[i].p);}
 nobj=nsorted=k;limit=live*2+(1<<22);}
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
/* lengths of long strings are remembered by address until the collector runs */
static size_t ari_slen(const char*s){size_t i=((uintptr_t)s>>4^(uintptr_t)s>>12)&63;
 if(ari_lens[i][0].s==s)return ari_lens[i][0].n;if(ari_lens[i][1].s==s)return ari_lens[i][1].n;
 size_t n=strlen(s);if(n>64){ari_lens[i][1]=ari_lens[i][0];ari_lens[i][0].s=s;ari_lens[i][0].n=n;}return n;}
static const char*ari_char(const char*s,long long i,int l){static char one[256][2];if(i<1||i>(long long)ari_slen(s))ari_fail("index out of range",l);
 unsigned char c=s[i-1];one[c][0]=c;return one[c];}
static const char*ari_join(const char*a,const char*b);
static const char*s_i(long long v){char t[32];snprintf(t,32,"%lld",v);return ari_dup(t,strlen(t));}
static const char*s_f(double v){char t[32];snprintf(t,32,"%.14g",v);if(!strpbrk(t,".en"))strcat(t,".0");return ari_dup(t,strlen(t));}
/* the shortest text that reads back as exactly the same float */
static const char*ari_float_text(double v,int l){(void)l;char t[40];for(int p=15;p<=17;p++){snprintf(t,32,"%.*g",p,v);if(strtod(t,0)==v)break;}if(!strpbrk(t,".en"))strcat(t,".0");return ari_dup(t,strlen(t));}
static const char*s_b(_Bool v){return v?"true":"false";}static const char*s_s(const char*v){return v;}
#define STR(x) _Generic((x),long long:s_i,double:s_f,_Bool:s_b,const char*:s_s)(x)
static void w_s(const char*s){fputs(s,stdout);}static void w_i(long long v){w_s(s_i(v));}static void w_f(double v){w_s(s_f(v));}static void w_b(_Bool v){w_s(s_b(v));}
static void w_l(List*x){(void)x;w_s("<list>");}
#define SHOW(x) _Generic((x),long long:w_i,double:w_f,_Bool:w_b,const char*:w_s,List*:w_l)(x)
static long long ari_parse_i(const char*s,int l){char*e;errno=0;long long v=strtoll(s,&e,10);if(e==s||*e||errno)ari_fail("not an int",l);return v;}
static double ari_parse_f(const char*s,int l){char*e;double v=strtod(s,&e);if(e==s||*e)ari_fail("not a float",l);return v;}
static long long ari_trunc(double v,int l){if(!(v>=-9.2e18&&v<=9.2e18))ari_fail("float too big for int",l);return (long long)v;}
static const char*ari_read(void){size_t n=0,c=64;char*s=malloc(c);int ch;if(!s)ari_fail("out of memory",0);
 while((ch=getchar())!=EOF&&ch!='\n'){if(!ch){free(s);ari_fail("input contains a zero byte",0);}if(n+2>c){s=realloc(s,c*=2);if(!s)ari_fail("out of memory",0);}s[n++]=ch;}
 const char*r=ari_dup(s,n);free(s);return r;}

/* ---------- maps: string or int keys, hash index over two lists ---------- */
/* slot: 0 empty, -1 removed, otherwise entry number + 1. gone[i] marks a removed entry. */
typedef struct{List*keys,*vals,*gone;long long*slot;size_t nslot;int ints;long long dead;}Map;
#define ARI_K(x) _Generic((x),long long:(uint64_t)(x),const char*:(uint64_t)(uintptr_t)(x))
static uint64_t ari_seed[2];
static void ari_entropy(void*p,size_t n){FILE*f=fopen("/dev/urandom","rb");size_t got=f?fread(p,1,n,f):0;if(f)fclose(f);if(got!=n)ari_fail("no source of random numbers",0);}
#define ROT(x,b) (((x)<<(b))|((x)>>(64-(b))))
#define SIP do{a+=b;b=ROT(b,13);b^=a;a=ROT(a,32);c+=d;d=ROT(d,16);d^=c;a+=d;d=ROT(d,21);d^=a;c+=b;b=ROT(b,17);b^=c;c=ROT(c,32);}while(0)
static uint64_t ari_siphash(const unsigned char*p,size_t n){if(!ari_seed[0]&&!ari_seed[1])ari_entropy(ari_seed,16);
 uint64_t a=ari_seed[0]^0x736f6d6570736575ULL,b=ari_seed[1]^0x646f72616e646f6dULL,c=ari_seed[0]^0x6c7967656e657261ULL,d=ari_seed[1]^0x7465646279746573ULL,m=0;
 size_t i=0;for(;i+8<=n;i+=8){memcpy(&m,p+i,8);d^=m;SIP;a^=m;}
 m=(uint64_t)n<<56;for(size_t j=0;i+j<n;j++)m|=(uint64_t)p[i+j]<<(8*j);d^=m;SIP;a^=m;c^=0xff;SIP;SIP;SIP;return a^b^c^d;}
/* strings never change, so a hash can be remembered by address until the collector runs */
static struct{const char*s;uint64_t h;}ari_hashes[4096];
static uint64_t ari_strhash(const char*s){size_t i=((uintptr_t)s>>3^(uintptr_t)s>>15)&4095;
 if(ari_hashes[i].s!=s){ari_hashes[i].h=ari_siphash((const unsigned char*)s,strlen(s));ari_hashes[i].s=s;}return ari_hashes[i].h;}
static uint64_t ari_inthash(uint64_t k){if(!ari_seed[0]&&!ari_seed[1])ari_entropy(ari_seed,16);
 uint64_t x=(k^ari_seed[0])*(ari_seed[1]|1);x^=x>>32;x*=0xD6E8FEB86659FD93ULL;return x^x>>32;}
static size_t ari_slot(Map*m,uint64_t k){
 size_t h=m->ints?ari_inthash(k):ari_strhash((const char*)(uintptr_t)k);
 size_t i=h&(m->nslot-1);
 while(m->slot[i]){if(m->slot[i]<0){i=(i+1)&(m->nslot-1);continue;}uint64_t o=((uint64_t*)m->keys->data)[m->slot[i]-1];if(o==k||(!m->ints&&!strcmp((const char*)(uintptr_t)o,(const char*)(uintptr_t)k)))break;i=(i+1)&(m->nslot-1);}return i;}
static void ari_index(Map*m,size_t n){long long*s=ari_gc(n*sizeof*s);m->slot=s;m->nslot=n;
 for(long long i=0;i<m->keys->len;i++)m->slot[ari_slot(m,((uint64_t*)m->keys->data)[i])]=i+1;}
static Map*ari_map(size_t size,int ints){Map*m=ari_gc(sizeof*m);m->ints=ints;m->keys=ari_new(8);m->vals=ari_new(size);m->gone=ari_new(1);ari_index(m,8);return m;}
/* drop removed entries, keeping the order of the rest, then rebuild the index */
static void ari_compact(Map*m){if(!m->dead)return;size_t z=m->vals->size;long long k=0;
 for(long long i=0;i<m->keys->len;i++)if(!m->gone->data[i]){((uint64_t*)m->keys->data)[k]=((uint64_t*)m->keys->data)[i];memmove(m->vals->data+z*k,m->vals->data+z*i,z);m->gone->data[k]=0;k++;}
 m->keys->len=m->vals->len=m->gone->len=k;m->dead=0;size_t n=8;while((size_t)(k+1)*2>n)n*=2;ari_index(m,n);}
static long long ari_maplen(Map*m){return m->keys->len-m->dead;}
static long long ari_find(Map*m,uint64_t k){return m->slot[ari_slot(m,k)]-1;}
static void*ari_put(Map*m,uint64_t k){long long i=ari_find(m,k);
 if(i<0){if((size_t)(m->keys->len+1)*2>m->nslot){ari_compact(m);if((size_t)(m->keys->len+1)*2>m->nslot)ari_index(m,m->nslot*2);}
  i=m->keys->len;*(uint64_t*)ari_push(m->keys)=k;ari_push(m->vals);*(char*)ari_push(m->gone)=0;m->slot[ari_slot(m,k)]=i+1;}
 return m->vals->data+m->vals->size*i;}
static void*ari_get(Map*m,uint64_t k,int l){long long i=ari_find(m,k);if(i<0)ari_fail("key not in map",l);return m->vals->data+m->vals->size*i;}
static void ari_remove(Map*m,uint64_t k){size_t at=ari_slot(m,k);long long i=m->slot[at]-1;if(i<0)return;
 m->slot[at]=-1;m->gone->data[i]=1;m->dead++;memset(m->vals->data+m->vals->size*i,0,m->vals->size);if(m->dead*2>m->keys->len)ari_compact(m);}
static List*ari_keys(Map*m){ari_compact(m);List*x=ari_new(8);for(long long i=0;i<m->keys->len;i++){uint64_t k=((uint64_t*)m->keys->data)[i];*(uint64_t*)ari_push(x)=k;}return x;}

/* ---------- files ---------- */
/* reads a whole file; the handle is closed before any error is raised */
static char*ari_slurp(const char*path,size_t*len,int l){FILE*f=fopen(path,"rb");if(!f)ari_fail("can't open file",l);
 size_t n=0,c=4096,k;char*s=malloc(c);if(!s){fclose(f);ari_fail("out of memory",l);}
 while((k=fread(s+n,1,c-n,f))>0){n+=k;if(n==c){if(c>=(size_t)1<<31){free(s);fclose(f);ari_fail("file is too large",l);}char*t=realloc(s,c*=2);if(!t){free(s);fclose(f);ari_fail("out of memory",l);}s=t;}}
 int bad=ferror(f);fclose(f);if(bad){free(s);ari_fail("can't read file (is it a folder?)",l);}*len=n;return s;}
static const char*ari_read_file(const char*path,int l){size_t n;char*s=ari_slurp(path,&n,l);
 if(memchr(s,0,n)){free(s);ari_fail("file is not text (use read_bytes)",l);}const char*r=ari_dup(s,n);free(s);return r;}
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
static void ari_net_setup(int fd){fcntl(fd,F_SETFD,FD_CLOEXEC);fcntl(fd,F_SETFL,fcntl(fd,F_GETFL,0)|O_NONBLOCK);signal(SIGPIPE,SIG_IGN);}
static void ari_net_drop(void){if(net_peer>=0)close(net_peer);net_peer=-1;net_len=0;}
static void ari_net_accept(void){if(net_peer<0&&net_server>=0){net_peer=accept(net_server,0,0);if(net_peer>=0)ari_net_setup(net_peer);}}
static void ari_listen(long long port,unsigned long addr,int l){if(port<1||port>65535)ari_fail("bad port",l);if(net_server>=0)ari_fail("already hosting",l);
 net_server=socket(AF_INET,SOCK_STREAM,0);int yes=1;setsockopt(net_server,SOL_SOCKET,SO_REUSEADDR,&yes,sizeof yes);
 struct sockaddr_in a={0};a.sin_family=AF_INET;a.sin_port=htons(port);a.sin_addr.s_addr=htonl(addr);
 if(net_server<0||bind(net_server,(struct sockaddr*)&a,sizeof a)||listen(net_server,1)){if(net_server>=0)close(net_server);net_server=-1;ari_fail("could not host on that port",l);}ari_net_setup(net_server);}
static void ari_net_host(long long port,int l){ari_listen(port,INADDR_LOOPBACK,l);}
static void ari_net_host_public(long long port,int l){ari_listen(port,INADDR_ANY,l);}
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
 char*e=memchr(net_buf,'\n',net_len);if(!e){if(net_len==sizeof net_buf)ari_net_drop();(void)l;return "";}   /* an oversized message drops that peer, not the program */
 size_t n=e-net_buf;if(memchr(net_buf,0,n)){ari_net_drop();return "";}const char*m=ari_dup(net_buf,n);net_len-=n+1;memmove(net_buf,e+1,net_len);return m;}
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
static const char*ari_substring(const char*s,long long i,long long j,int l){long long n=ari_slen(s);if(i<1||j>n||i>j+1)ari_fail("substring out of range",l);return ari_dup(s+i-1,j-i+1);}
static _Bool ari_starts_with(const char*s,const char*t,int l){(void)l;return !strncmp(s,t,strlen(t));}
static _Bool ari_ends_with(const char*s,const char*t,int l){(void)l;size_t a=strlen(s),b=strlen(t);return a>=b&&!strcmp(s+a-b,t);}
static double ari_sin(double v,int l){(void)l;return sin(v);}static double ari_cos(double v,int l){(void)l;return cos(v);}
static double ari_atan2(double y,double x,int l){(void)l;return atan2(y,x);}static double ari_pow(double a,double b,int l){(void)l;return pow(a,b);}
static long long ari_floor(double v,int l){return ari_trunc(floor(v),l);}static long long ari_ceil(double v,int l){return ari_trunc(ceil(v),l);}static long long ari_round(double v,int l){return ari_trunc(round(v),l);}
static int ari_by_i(const void*a,const void*b){long long x=*(const long long*)a,y=*(const long long*)b;return (x>y)-(x<y);}
static int ari_by_f(const void*a,const void*b){double x=*(const double*)a,y=*(const double*)b;return (x>y)-(x<y);}
static int ari_by_s(const void*a,const void*b){return strcmp(*(const char*const*)a,*(const char*const*)b);}
static void ari_sort(List*x,int k){if(x->len>1)qsort(x->data,x->len,x->size,k==0?ari_by_i:k==1?ari_by_f:ari_by_s);}
/* a stable merge sort over a copy, so the comparison can fail or allocate safely */
typedef _Bool(*Less)(Clo*,const char*,const char*);
static void ari_merge(char*a,char*t,long long n,size_t s,Clo*f,Less lt){if(n<2)return;long long h=n/2;ari_merge(a,t,h,s,f,lt);ari_merge(a+h*s,t,n-h,s,f,lt);
 memcpy(t,a,h*s);long long i=0,j=h,k=0;while(i<h&&j<n){if(lt(f,a+j*s,t+i*s))memcpy(a+s*k++,a+s*j++,s);else memcpy(a+s*k++,t+s*i++,s);}memcpy(a+s*k,t+s*i,(h-i)*s);}
static void ari_sort_by(List*x,Clo*f,Less lt,int l){long long n=x->len;size_t s=x->size;if(n<2)return;char*a=ari_gc(n*s),*t=ari_gc(n/2*s);memcpy(a,x->data,n*s);
 ari_merge(a,t,n,s,f,lt);if(x->len!=n)ari_fail("the list changed size while it was being sorted",l);memcpy(x->data,a,n*s);}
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

/* ---------- building text for print and str ---------- */
static void sb(Str*s,const char*t){size_t k=strlen(t);if(s->n+k+1>s->cap){size_t c=(s->n+k+1)*2;char*p=ari_gc(c);if(s->n)memcpy(p,s->p,s->n);s->p=p;s->cap=c;}
 memcpy(s->p+s->n,t,k+1);s->n+=k;if(s->n>(1<<24))ari_fail("value is too large to print",0);}
static void sb_add(Str*s,const char*t){size_t k=strlen(t);if(s->n+k+1>s->cap){size_t c=(s->n+k+1)*2;char*p=ari_gc(c);if(s->n)memcpy(p,s->p,s->n);s->p=p;s->cap=c;}
 memcpy(s->p+s->n,t,k+1);s->n+=k;}
/* ---------- list helpers ---------- */
static void*ari_insert(List*x,long long i,int l){if(i<1||i>x->len+1)ari_fail("index out of range",l);ari_push(x);char*p=x->data+x->size*(i-1);
 memmove(p+x->size,p,x->size*(x->len-i));return p;}
static void ari_delete(List*x,long long i){char*p=x->data+x->size*(i-1);memmove(p,p+x->size,x->size*(x->len-i));x->len--;}
static List*ari_slice(List*x,long long a,long long b,int l){if(a<1||b>x->len||a>b+1)ari_fail("slice out of range",l);
 List*y=ari_new(x->size);for(long long i=a;i<=b;i++){void*p=ari_push(y);memcpy(p,x->data+x->size*(i-1),x->size);}return y;}
static long long ari_ipow(long long b,long long e,int l){if(e<0)ari_fail("negative power of an int (use a float)",l);long long r=1;
 while(e){if(e&1)r=ari_mul(r,b,l);e>>=1;if(e)b=ari_mul(b,b,l);}return r;}
/* ---------- characters, folders, bytes, other programs ---------- */
#include <dirent.h>
#include <poll.h>
#include <sys/wait.h>
static long long ari_ord(const char*s,int l){if(!*s)ari_fail("ord of an empty string",l);return (unsigned char)*s;}
static const char*ari_chr(long long c,int l){if(c<1||c>255)ari_fail("chr needs 1 to 255",l);char t=c;return ari_dup(&t,1);}
static List*ari_list_dir(const char*path,int l){DIR*d=opendir(path);if(!d)ari_fail("can't open folder",l);List*x=ari_new(sizeof(char*));struct dirent*e;
 while((e=readdir(d)))if(strcmp(e->d_name,".")&&strcmp(e->d_name,".."))ari_keep(x,ari_dup(e->d_name,strlen(e->d_name)));closedir(d);ari_sort(x,2);return x;}
static List*ari_read_bytes(const char*path,int l){size_t n;unsigned char*s=(unsigned char*)ari_slurp(path,&n,l);
 List*x=ari_new(8);for(size_t i=0;i<n;i++)*(long long*)ari_push(x)=s[i];free(s);return x;}
static void ari_write_bytes(const char*path,List*x,int l){for(long long i=0;i<x->len;i++){long long v=((long long*)x->data)[i];if(v<0||v>255)ari_fail("bytes go from 0 to 255",l);}
 FILE*f=fopen(path,"wb");if(!f)ari_fail("can't open file for writing",l);int bad=0;for(long long i=0;i<x->len;i++)bad|=fputc((int)((long long*)x->data)[i],f)==EOF;
 if(fclose(f)||bad)ari_fail("can't write file",l);}
static _Bool ari_input_ready(int l){(void)l;static int set;if(!set){setvbuf(stdin,0,_IONBF,0);set=1;}struct pollfd p={0,POLLIN,0};return poll(&p,1,0)>0;}
/* runs a program directly (no shell) and collects what it prints */
static char*ari_capture(const char*prog,List*args,size_t*len,long long*code,int l){int fd[2];if(args->len>62)ari_fail("too many arguments",l);
 char*av[64];av[0]=(char*)prog;for(long long i=0;i<args->len;i++)av[i+1]=((char**)args->data)[i];av[args->len+1]=0;
 fflush(stdout);if(pipe(fd))ari_fail("can't run program",l);pid_t p=fork();if(p<0){close(fd[0]);close(fd[1]);ari_fail("can't run program",l);}
 if(!p){dup2(fd[1],1);close(fd[0]);close(fd[1]);execvp(prog,av);_exit(127);}close(fd[1]);
 size_t n=0,c=4096;char*s=malloc(c);ssize_t k=0;int over=!s;
 while(!over&&(k=read(fd[0],s+n,c-n))>0){n+=k;if(n==c){char*t=c<((size_t)1<<30)?realloc(s,c*2):0;if(!t)over=1;else{s=t;c*=2;}}}
 close(fd[0]);int st;waitpid(p,&st,0);*code=WIFEXITED(st)?WEXITSTATUS(st):-1;
 if(over||k<0){free(s);ari_fail("could not collect the program's output",l);}*len=n;return s;}
static const char*ari_run(const char*prog,List*args,long long*code,int l){size_t n;char*s=ari_capture(prog,args,&n,code,l);
 if(memchr(s,0,n)){free(s);ari_fail("program output is not text (use run_bytes)",l);}const char*r=ari_dup(s,n);free(s);return r;}
static List*ari_run_bytes(const char*prog,List*args,long long*code,int l){size_t n;unsigned char*s=(unsigned char*)ari_capture(prog,args,&n,code,l);
 List*x=ari_new(8);for(size_t i=0;i<n;i++)*(long long*)ari_push(x)=s[i];free(s);return x;}
static long long ari_secure_random(long long lo,long long hi,int l){if(hi<lo)ari_fail("secure_random: high is below low",l);
 unsigned long long span=(unsigned long long)hi-(unsigned long long)lo+1,v;do ari_entropy(&v,8);while(span&&v<(0-span)%span);
 return (long long)((unsigned long long)lo+(span?v%span:v));}
static void ari_forget_hashes(void){memset(ari_hashes,0,sizeof ari_hashes);}
/* ---------- callbacks from C ---------- */
/* C keeps function values where the collector cannot see them, so each one passed out is kept for good */
static Clo**ari_kept;static size_t nkept,capkept;
static size_t ari_kept_slot(Clo*f){size_t i=((uintptr_t)f>>4)&(capkept-1);while(ari_kept[i]&&ari_kept[i]!=f)i=(i+1)&(capkept-1);return i;}
static void*ari_keep_callback(Clo*f){
 if((nkept+1)*2>capkept){Clo**old=ari_kept;size_t n=capkept;capkept=n?n*2:64;ari_kept=calloc(capkept,sizeof*ari_kept);if(!ari_kept)ari_fail("out of memory",0);
  for(size_t i=0;i<n;i++)if(old[i])ari_kept[ari_kept_slot(old[i])]=old[i];free(old);}
 size_t i=ari_kept_slot(f);if(!ari_kept[i]){ari_kept[i]=f;nkept++;}return f;}
static const char*ari_pending;static int ari_pending_line,ari_pending_depth;   /* an error waiting for C to return */
static void ari_mark_callbacks(void){for(size_t i=0;i<capkept;i++)if(ari_kept[i])ari_mark((uintptr_t)ari_kept[i]);if(ari_pending)ari_mark((uintptr_t)ari_pending);}
static __thread int ari_on_main;
static void ari_check_thread(void){if(!ari_on_main){fputs("runtime error: C called back on a thread other than the main one\n",stderr);_exit(1);}}
static void ari_raise_pending(void){if(ari_pending){const char*m=ari_pending;ari_pending=0;depth=ari_pending_depth;ari_fail(m,ari_pending_line);}}
/* keeps a value where the collector can find it until this point, because C is still using it */
#define ARI_HOLD(p) __asm__ volatile(""::"r"(p):"memory")
/* ---------- tasks: each runs in its own process, so nothing is shared and nothing can race ---------- */
#define MAXTASKS 256
static struct{pid_t pid;int fd;}ari_tasks[MAXTASKS];
static _Bool ari_is_null(void*p,int l){(void)l;return !p;}
static void*ari_null_ptr(int l){(void)l;return 0;}
static void ari_send_all(int fd,const char*p,size_t n){while(n){ssize_t k=write(fd,p,n);if(k<=0)_exit(1);p+=k;n-=k;}}
static long long ari_spawn(Clo*f,int l){int h=0;while(h<MAXTASKS&&ari_tasks[h].pid)h++;if(h==MAXTASKS)ari_fail("too many tasks are waiting to be awaited",l);
 int fd[2];if(pipe(fd))ari_fail("can't start a task",l);fflush(stdout);pid_t p=fork();if(p<0){close(fd[0]);close(fd[1]);ari_fail("can't start a task",l);}
 if(!p){close(fd[0]);for(int i=0;i<MAXTASKS;i++)if(ari_tasks[i].pid){close(ari_tasks[i].fd);ari_tasks[i].pid=0;}
  Try t;t.prev=0;t.depth=depth;t.bld=ari_bld;ari_top=&t;const char*r;char ok='+';
  if(!setjmp(t.j))r=((const char*(*)(Clo*))f->code)(f);else{ok='-';r=ari_err;}
  fflush(stdout);ari_send_all(fd[1],&ok,1);ari_send_all(fd[1],r,strlen(r));_exit(0);}
 close(fd[1]);fcntl(fd[0],F_SETFD,FD_CLOEXEC);ari_tasks[h].pid=p;ari_tasks[h].fd=fd[0];return h+1;}
static const char*ari_await(long long h,int l){if(h<1||h>MAXTASKS||!ari_tasks[h-1].pid)ari_fail("no such task (each can be awaited once)",l);
 int fd=ari_tasks[h-1].fd;pid_t p=ari_tasks[h-1].pid;size_t n=0,c=4096;char*s=malloc(c);ssize_t k=0;int over=!s;
 while(!over&&(k=read(fd,s+n,c-n))>0){n+=k;if(n==c){char*t=c<((size_t)1<<30)?realloc(s,c*2):0;if(!t)over=1;else{s=t;c*=2;}}}
 close(fd);int st;waitpid(p,&st,0);ari_tasks[h-1].pid=0;
 if(over||k<0||!n||!WIFEXITED(st)||WEXITSTATUS(st)){free(s);ari_fail("a task stopped without a result",l);}
 const char*r=ari_dup(s+1,n-1);int failed=s[0]=='-';free(s);if(failed)ari_fail(r,l);return r;}
