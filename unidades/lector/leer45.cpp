// leer45 entrada.uni salida.wav — LEER45_RUTA=sse2|sse41|avx2 elige la ruta a mano en x86.
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include "comun.hpp"
#ifndef TBUF
 #define TBUF 32
 #define SBUF 24
#endif
#if NEON
extern const Ruta ruta_neon;static const Ruta&elegir(){return ruta_neon;}
#elif X86
extern const Ruta ruta_sse2,ruta_sse41,ruta_avx2;
static const Ruta&elegir(){const char*t=getenv("LEER45_RUTA");__builtin_cpu_init();const bool a=__builtin_cpu_supports("avx2"),s=__builtin_cpu_supports("sse4.2")&&__builtin_cpu_supports("pclmul");
 if(a&&s&&(!t||!strcmp(t,"avx2")))return ruta_avx2;if(s&&(!t||!strcmp(t,"sse41")))return ruta_sse41;return ruta_sse2;}
#else
extern const Ruta ruta_escalar;static const Ruta&elegir(){return ruta_escalar;}
#endif
[[noreturn]] static void morir(const char*s,int n=0){dprintf(2,"error: %s %d\n",s,n);exit(1);}
static size_t llenar(int f,B*p,size_t n){size_t t=0;while(t<n){const ssize_t k=read(f,p+t,n-t);if(k<0)morir("lectura");if(!k)break;t+=size_t(k);}return t;}
static void sacar(int f,const B*p,size_t n){while(n){const ssize_t k=write(f,p,n);if(k<=0)morir("escritura");p+=k;n-=size_t(k);}}
struct Cab{U marca,hz,pares;W N;B bits,v;U crc;};
int main(int c,char**v){if(c!=3)morir("uso: leer45 entrada salida");const Ruta&r=elegir();const int a=open(v[1],O_RDONLY),b=open(v[2],O_WRONLY|O_CREAT|O_TRUNC,0644);if(a<0||b<0)morir("no se pudo abrir");
 Cab h;if(llenar(a,(B*)&h,20)!=20||h.marca!=0x31494e55||crc((B*)&h,16)!=h.crc||(h.bits!=16&&h.bits!=24)||h.N<256||h.N>16384||h.N%256)morir("cabecera");
 const int N=h.N,paso=h.bits/4;const U d=h.pares*paso,t[11]={0x46464952,36+d,0x45564157,0x20746d66,16,0x20001,h.hz,h.hz*paso,U(paso|h.bits<<16),0x61746164,d};
 const size_t maxima=size_t(N)*paso+64,TB=mayor<size_t>(TBUF<<10,2*maxima),SB=mayor<size_t>(SBUF<<10,size_t(N)*paso);B*todo=(B*)calloc(1,TB+COLCHON+SB+256+r.mesa(N));if(!todo)morir("memoria"); // una sola pieza: menos páginas a medio usar
 todo=(B*)((size_t(todo)+63)&~size_t(63));B*const buf=todo,*const sal=buf+TB+COLCHON;void*const mesa=(void*)((size_t(sal+SB+64)+63)&~size_t(63));memcpy(sal,t,44);sacar(b,sal,44);size_t hay=0,en=0,ns=0;U u=0;bool fin=false;
 for(U i=0;i<h.pares;u++){if(hay-en<maxima&&!fin){memmove(buf,buf+en,hay-en);hay-=en;en=0;const size_t k=llenar(a,buf+hay,TB-hay);fin=k<TB-hay;hay+=k;}if(ns+N*paso>SB){sacar(b,sal,ns);ns=0;}
  const int n=r.leer(mesa,buf+en,hay-en,N,h.bits,u,sal+ns);if(n<0)morir("unidad dañada",n);if(U(n)!=menor<U>(N,h.pares-i))morir("pares");ns+=size_t(n)*paso;i+=n;en+=size_t(lee<U>(buf+en)>>16)*4;}
 sacar(b,sal,ns);return close(b)?1:0;}
