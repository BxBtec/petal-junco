// Segundas diferencias de pasajes anteriores, a pedido, para la búsqueda fina de «fuerte».
// `Fuente` reemplaza al puntero a las diferencias de toda la obra: `x-d` devuelve dónde está ese pasaje.
#pragma once
#include "../portatil.hpp"
#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <vector>
#ifndef INNOV_LUGARES
#define INNOV_LUGARES 192 // 18 MiB como mucho. Una obra corta usa menos
#endif
#ifdef CITA_CONTAR
#include <cstdio>
#endif
#ifndef CORTO
#define CORTO 1
#endif
namespace onda {
struct Innov {
    using I=std::int32_t;using U=std::uint32_t;
#ifdef CITA_CONTAR
    long lecturas=0,cortas=0;~Innov(){std::fprintf(stderr,"INNOV pares %ld cortas %ld\n",lecturas,cortas);}
#endif
    // Toda ventana de hasta 4096 pares que empieza en un bloque cabe entera en él.
    static constexpr int bloque=8192,cola=4096,tramo=bloque+cola,lugares=INNOV_LUGARES;
    static_assert(lugares>=16);
    std::function<void(I*,U,U)> leer; // pares originales: destino, primero, cantidad
    int n=0,inicio=0,largo=0;
    std::unique_ptr<I[]> grupo;       // diferencias del grupo actual, un canal después del otro
    std::unique_ptr<I[]> pares;
    std::vector<std::int16_t> donde;
    std::array<std::unique_ptr<I[]>,lugares> datos;
    std::array<int,lugares> cual{};
    std::array<std::uint64_t,lugares> uso{};
    std::uint64_t turno=0;int ocupados=0;
    void iniciar(int total){n=total;donde.assign(std::size_t(n/bloque)+1,-1);pares.reset(new I[2*(tramo+2)]);}
    // Antes del comienzo hay ceros: así los dos primeros valores son los de restar en el lugar.
    static void restar(const I* x,int m,const I* antes,I* a,I* b){
        constexpr int lote=1024;U u[lote+2],v[lote+2];
        for(int j=0;j<2;j++){u[j]=U((antes[2*j]+antes[2*j+1])>>1);v[j]=U(antes[2*j]-antes[2*j+1]);}
        for(int i=0;i<m;i+=lote){
            const int k=m-i<lote?m-i:lote;const I* z=x+2*i;I *c=a+i,*d=b+i;
            for(int j=0;j<k;j++){u[j+2]=U((z[2*j]+z[2*j+1])>>1);v[j+2]=U(z[2*j]-z[2*j+1]);}
            for(int j=0;j<k;j++)c[j]=I(u[j+2]-2*u[j+1]+u[j]);
            for(int j=0;j<k;j++)d[j]=I(v[j+2]-2*v[j+1]+v[j]);
            u[0]=u[k];u[1]=u[k+1];v[0]=v[k];v[1]=v[k+1];
        }
    }
    void situar(const I* x,int pos,int m){ // x: pares del grupo
        if(!grupo)grupo.reset(new I[2*262144]);
        I antes[4]{};if(pos)leer(antes,U(pos-2),2);
        restar(x,m,antes,grupo.get(),grupo.get()+262144);inicio=pos;largo=m;
    }
    // m valores desde i. De cada bloque se leen sólo los pedazos de 1024 que alguien pidió.
    static constexpr int pedazo=1024;
    std::array<U,lugares> hecho{};
    U pide(int i,int m)const{
        const int a=i%bloque,fin=a+(n-i<m?n-i:m)-1;
        return (2u<<(fin/pedazo))-(1u<<(a/pedazo));
    }
    const I* ver(int i,int c,int m){
        if(i>=inicio)return grupo.get()+c*262144+(i-inicio);
        const int b=i/bloque;int k=donde[b];
        if(k<0)k=ubicar(b);
        const U falta=pide(i,m)&~hecho[k];if(falta)llenar(k,b,falta);
        uso[k]=++turno;return datos[k].get()+c*tramo+(i-b*bloque);
    }
    // Un tramo de hasta 32 valores. Si su bloque no está, se lee sólo eso: la criba mira pocos valores de
    // muchos pasajes y traerlos enteros desalojaría los que sí se usan. Valen los últimos 16 pedidos.
    static constexpr int breves=16;
    I corto[breves][2][32];int siguiente=0;
    const I* ver_corto(int i,int c){
        if(i>=inicio)return ver(i,c,32);
        if(CORTO==2 || donde[i/bloque]>=0)return ver(i,c,32);
        return traer_corto(i)+32*c;
    }
    PORTATIL_FUERA const I* traer_corto(int i){
#ifdef CITA_CONTAR
        cortas++;
#endif
        const int previo=i<2?i:2,m=n-i<32?n-i:32;I z[68]{};
        leer(z+2*(2-previo),U(i-previo),U(m+previo));
        siguiente=(siguiente+1)%breves;auto& y=corto[siguiente];restar(z+4,m,z,y[0],y[1]);return y[0];
    }
    PORTATIL_FUERA int ubicar(int b){
        int k=0;
        if(ocupados<lugares){k=ocupados++;datos[k].reset(new I[2*tramo]);}
        else{for(int j=1;j<lugares;j++)if(uso[j]<uso[k])k=j;donde[cual[k]]=-1;}
        cual[k]=b;donde[b]=std::int16_t(k);hecho[k]=0;return k;
    }
    PORTATIL_FUERA void llenar(int k,int b,U falta){
        hecho[k]|=falta;
        for(int e=0;falta>>e;){
            if(!(falta>>e&1)){e++;continue;}
            const int a=e;while(falta>>e&1)e++;
            const int p=b*bloque+a*pedazo,largo=(e-a)*pedazo,m=n-p<largo?n-p:largo,previo=p?2:0;I antes[4]{};
#ifdef CITA_CONTAR
            lecturas+=m;
#endif
            leer(pares.get(),U(p-previo),U(m+previo));
            if(previo)for(int j=0;j<4;j++)antes[j]=pares[j];
            restar(pares.get()+2*previo,m,antes,datos[k].get()+a*pedazo,datos[k].get()+tramo+a*pedazo);
        }
    }
};
inline thread_local Innov* innov=nullptr; // la del grupo que este hilo está escribiendo
struct Fuente {
    const std::int32_t* p;Innov* v=nullptr;int c=0,pos=0,m=0;
    Fuente(const std::int32_t* x):p(x){}
    Fuente(Innov* q,int canal,int i,int largo):p(q->ver(i,canal,largo)),v(q),c(canal),pos(i),m(largo){} // largo de la ventana
    operator const std::int32_t*()const{return p;}
    const std::int32_t* operator-(int d)const{return v && pos-d<v->inicio?v->ver(pos-d,c,m):p-d;}
    const std::int32_t* corto(int d)const{return v && pos-d<v->inicio?v->ver_corto(pos-d,c):p-d;} // hasta 32 valores
    Fuente operator+(int k)const{Fuente f=*this;f.p+=k;f.pos+=k;f.m-=k;return f;}
};
}
