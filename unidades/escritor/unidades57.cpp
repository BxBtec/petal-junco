// Uso: escribir57 perfil entrada.wav salida.uni      («-» lee de la tubería; el largo puede ser desconocido)
#include "escritor.hpp"
#include <cstdio>
#include <cstdlib>
#include <fcntl.h>
#include <unistd.h>
using namespace es;
struct Cab{U marca=0x31494e55,hz=0,pares=0;W N=0;B bits=0,v=1;U crc=0;};static_assert(sizeof(Cab)==20);
[[noreturn]] static void mal(const char* s){write(2,"error: ",7);write(2,s,strlen(s));write(2,"\n",1);_exit(1);}
constexpr size_t EB=3<<13,SB=1<<14;
static struct Entrada{int f=0;B b[EB+64];size_t hay=0,lee=0;bool fin=false;
    bool juntar(size_t n){if(hay-lee>=n)return true;std::memmove(b,b+lee,hay-lee);hay-=lee;lee=0;while(hay<n&&!fin){ssize_t r=::read(f,b+hay,EB-hay);if(r<0)mal("lectura");if(!r)fin=true;hay+=r;}return hay>=n;}
    void saltear(D n){while(n){const size_t q=std::min<D>(n,hay-lee);lee+=q;n-=q;if(n&&!juntar(1))mal("WAV cortado");}}
} en;
static struct Salida{int f=1;B b[SB];size_t n=0;void vaciar(){size_t o=0;while(o<n){ssize_t r=::write(f,b+o,n-o);if(r<=0)mal("escritura");o+=r;}n=0;}
    void poner(const B* p,size_t k){while(k){const size_t q=std::min(k,SB-n);std::memcpy(b+n,p,q);n+=q;p+=q;k-=q;if(n==SB)vaciar();}}} sa;
static Escritor E;
static Perfil perfil(const char* s){Perfil p;
    if(!strcmp(s,"minimo")){p.orden=4;p.mira=4;p.vecino=false;p.pares=4;p.lado=120;}
    else if(!strcmp(s,"rapido")){p.orden=8;p.mira=4;p.vecino=false;}
    else if(!strcmp(s,"medio")){p.orden=20;p.mira=2;}
    else if(!strcmp(s,"normal")){p.orden=24;p.niveles=2;p.cede=0;p.ancho=true;p.cruce=9;}
    else if(!strcmp(s,"fuerte")){p.orden=24;p.previo=8;p.niveles=2;p.cede=0;p.holgura=0;p.ancho=true;p.fino=true;p.cruce=17;}
    else mal("perfil desconocido");
#ifdef LAB
    auto e=[](const char* n,auto& v){if(const char* t=getenv(n))v=std::remove_reference_t<decltype(v)>(atof(t));};
    e("ORDEN",p.orden);e("PREVIO",p.previo);e("NIVELES",p.niveles);e("CRUCE",p.cruce);e("PARES",p.pares);e("LAMBDA",p.lambda);e("PISO",p.piso);e("TOPE",p.tope);e("LADO",p.lado);e("C0",p.c0);e("MIRA",p.mira);e("RESTA",p.resta);e("CEDE",p.cede);e("VECINO",p.vecino);e("CORRE",p.corre);e("SUBE",p.sube);e("ANCHO",p.ancho);e("FINO",p.fino);e("HOLGURA",p.holgura);
#endif
    return p;}
int main(int c,char** v){
    if(c!=4)mal("uso: escribir57 perfil entrada.wav salida.uni");
    E.pf=perfil(v[1]);if(strcmp(v[2],"-")){en.f=open(v[2],O_RDONLY);if(en.f<0)mal("no se pudo abrir la entrada");}
    if(!en.juntar(12)||std::memcmp(en.b,"RIFF",4)||std::memcmp(en.b+8,"WAVE",4))mal("no es WAV");en.lee=12;Cab h;D datos=0;
    for(bool fmt=false;;){if(!en.juntar(8))mal("WAV sin datos");U n;const B* p=en.b+en.lee;std::memcpy(&n,p+4,4);const bool d=!std::memcmp(p,"data",4),f=!std::memcmp(p,"fmt ",4);en.lee+=8;
        if(d){if(!fmt)mal("WAV sin formato");datos=n==0xFFFFFFFFu||(!n&&!strcmp(v[2],"-"))?~D(0):n;break;}
        if(f){if(n<16||n>4096||!en.juntar(n))mal("formato");p=en.b+en.lee;W t,ca,bi;std::memcpy(&t,p,2);std::memcpy(&ca,p+2,2);std::memcpy(&h.hz,p+4,4);std::memcpy(&bi,p+14,2);if((t!=1&&t!=0xfffe)||ca!=2||(bi!=16&&bi!=24))mal("sólo PCM estéreo de 16 o 24 bits");h.bits=B(bi);fmt=true;}
        en.saltear(D(n)+(n&1));}
    const int N=2048,paso=h.bits/4;h.N=N;E.N=N;E.bits=h.bits;E.abrir();
    sa.f=strcmp(v[3],"-")?open(v[3],O_WRONLY|O_CREAT|O_TRUNC,0644):1;if(sa.f<0)mal("no se pudo abrir la salida");
    const bool sabe=datos!=~D(0);if(sabe)h.pares=U(datos/paso);h.crc=crc((B*)&h,16);sa.poner((B*)&h,20);
    D hechos=0;for(U u=0;;u++){const D faltan=sabe?D(datos/paso)-hechos:~D(0);const size_t pide=size_t(std::min<D>(N,faltan))*paso;if(!pide)break;
        en.juntar(pide);const int n=int(std::min(pide,en.hay-en.lee)/paso);if(!n)break;
        size_t l;const B* b=E.unidad(en.b+en.lee,n,u,l);en.lee+=size_t(n)*paso;sa.poner(b,l);hechos+=n;if(n<N)break;}
    sa.vaciar();
    if(!sabe||hechos!=h.pares){h.pares=U(hechos);h.crc=crc((B*)&h,16);if(pwrite(sa.f,&h,20,0)!=20)mal("la salida no se puede completar: hace falta un archivo");}
#ifdef LAB
    if(getenv("VER"))fprintf(stderr,"por canal: pesar %.3f quiebres %.3f entra %.3f falla %.3f | peor tope %.2f\n",E.n_uno/(hechos/1024.),E.n_quie/(hechos/1024.),E.n_entra/(hechos/1024.),E.n_falla/(hechos/1024.),E.peor_tope);
#endif
#ifdef METRO
    MT.pares=hechos;
#endif
    close(sa.f);return 0;}
