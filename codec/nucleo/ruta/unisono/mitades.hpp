// Ajustes por mitades para enlaces de 4.096. El escritor puede usar las
// dos apariciones de 2.048 sin volver a buscar demoras en la obra.
#pragma once
#include "busqueda.hpp"
#include "../fase.hpp"

namespace petal::ruta::unisono::mitades {
struct Opciones {
    int fraccion=0;
    int nivel=0;
    bool rescate=false;
    int piso=512;
    int orden_lpc=0;
    double umbral_lpc=.05;
    int control=0;
};
// Experimento con las mismas ventanas elegidas por el escritor completo.
// 2 admite una sola aparición a volumen unitario y 3 reajusta su ganancia.
// La elección se hace sobre las diferencias del mismo orden de la búsqueda.
inline int reducir(const Indice& indice,int pos,int n,const Modo& modo,
                   Referencias& v,int control){
    int cantidad=0;
    for(int i=0,k=0;i<n;i+=modo.paso,k++){
        int m=std::min(n-i,modo.paso);
        for(int c=0;c<2;c++){
            auto& ref=v[2*k+c];
            if(!ref.k)continue;
            if(control==3 && ref.k==1){cantidad++;continue;}
            auto capa=indice.capas[modo.orden-1].y[c].get();
            onda::check(capa,"Falta la capa de diferencias para la comparación");
            auto x=capa+pos+i;
            Link mejor;
            double ahorro=0;
            for(int j=0;j<ref.k;j++){
                int d=ref.delay[j];
                onda::check(d>0 && d<=pos+i,"Demora inválida en la comparación");
                double a=memoria::scalar(x-d,x-d,m);
                if(!a)continue;
                double b=memoria::scalar(x,x-d,m);
                int q=control==2?memoria::Unit:memoria::quant(b/a);
                double g=double(q)/memoria::Unit;
                double s=g*(2*b-a*g);
                if(s>ahorro){
                    mejor.k=1;mejor.delay[0]=d;mejor.gain[0]=q;ahorro=s;
                }
            }
            ref=mejor;
            cantidad+=mejor.k;
        }
    }
    return cantidad;
}
inline double coste(onda::Fuente x,int n,const Link& v){
    alignas(64) I r[2048];
    return onda::music::cost_link(x,n,v,r);
}
// Si p es la predicción inicial, r=x-p, sustituir p por (1+g)p deja
// un error r-gp. Se ponderan regiones de 128 puntos por el inverso de
// la energía del error y se conserva sólo un factor en cada mitad.
inline bool reescalar(const I* x,const I* r,int n,Link& v){
#if defined(__clang__)
#endif
    double pp=0,pr=0,rr=0;
    double piso=.5+memoria::scalar(r,r,n)*1.e-5/n;
    for(int j=0;j<n;j+=128){
        int m=std::min(128,n-j);
        double a=0,b=0,c=0;
        for(int i=j;i<j+m;i++){
            double z=r[i],p=double(x[i])-z;
            a+=p*p;b+=p*z;c+=z*z;
        }
        double w=1./(piso+c/m);
        pp+=w*a;pr+=w*b;rr+=w*c;
    }
    if(!(pp>0 && pr*pr*n>20*pp*rr))return false;
    double g=(1.+pr/pp)/memoria::Unit;
    bool cambio=false;
    for(int j=0;j<(v.equal?1:v.k);j++){
        int q=memoria::quant(v.gain[j]*g);
        cambio|=q!=v.gain[j];v.gain[j]=q;
    }
    return cambio;
}
inline int partir(onda::Fuente x,int n,const Link* semilla,const Link& padre,
                         int nivel,int minimo,Link* dst,double& ahorro){
    Link candidato[2]={padre,padre};
    double total=0;
    for(int j=0;j<2;j++){
        onda::Fuente y=x+j*2048;
        int m=j?n-2048:2048;
        if(m<128)continue;
        alignas(64) I r[2048];
        double base=onda::music::cost_link(y,m,padre,r),mejor=base;
        auto intentar=[&](const Link& v){
            double valor=coste(y,m,v);
            if(valor<mejor){mejor=valor;candidato[j]=v;}
        };
        auto v=padre;
        bool cambio=v.k && reescalar(y,r,m,v);
        if(cambio)intentar(v);
        auto u=semilla[2*j];
        intentar(u);
        if(nivel>=2 && padre.k && (cambio || mejor<base || nivel==3))
            intentar(onda::music::polish(y,m,padre));
        if(nivel==3 && u.k)intentar(onda::music::polish(y,m,u));
        total+=base-mejor;
    }
    if(total<=minimo)return 0;
    dst[0]=candidato[0];dst[2]=candidato[1];ahorro+=total;
    return 1;
}
// nivel=0 conserva la ventana, 1 admite ganancia y semilla, 2 reajusta
// el padre si hay indicios de cambio y 3 reajusta ambos siempre.
// Si el grupo cambia de paso se repiten los enlaces en las partes que
// no usan una ganancia nueva. El empaquetado ordinario comprime esas copias.
inline int ajustar(const Indice& t,const Semilla& semilla,int pos,int n,Modo& perfil,
                   Referencias& enlaces,int cantidad,int nivel=1,int fraccion=60,int piso=512,
                   double* ganancia=nullptr){
    if(ganancia)*ganancia=0;
    if(perfil.paso!=4096 || (!fraccion && !nivel))return cantidad;
    onda::check(n>0 && n<=grupo && pos>=0 && pos<=t.a.n-n && perfil.orden==2 &&
                nivel>=0 && nivel<=3,"Parámetros de las mitades no válidos");
    onda::check(t.hay(2),"Faltan las segundas diferencias para las mitades");
    Referencias breves{};
    double ahorro=0;
    int cambios=0;
    for(int p=0,j=0;p<n;p+=4096,j++){
        int m=std::min(4096,n-p);
        for(int c=0;c<2;c++){
            auto& v=enlaces[2*j+c];
            auto u=semilla.enlaces.data()+4*j+c;
            if(perfil.condicionado && !u[0].k && (m<=2048 || !u[2].k))continue;
            auto z=t.dif(2,c,pos+p,m);
            if(fraccion && v.k)v=fase::refinar(z,pos+p,m,v,fraccion);
            if(!nivel)continue;
            auto dst=breves.data()+4*j+c;
            dst[0]=v;
            if(m<=2048)continue;
            dst[2]=v;
            cambios+=partir(z,m,u,v,nivel,64,dst,ahorro);
        }
    }
    if(ganancia)*ganancia=ahorro;
    if(!cambios || ahorro<piso)return cantidad;
    perfil.paso=2048;
    int total=0;
    for(int i=0;i<2*((n+2047)/2048);i++)total+=breves[i].k!=0;
    enlaces=breves;
    return total;
}
// Se habilita el rescate sólo si al menos un grupo de cada ocho alcanza
// los cuatro votos. La decisión depende de toda la obra en el escritor.
inline bool rescatar(const Indice& t){
    int suficientes=0;
    for(auto& g:t.a.grupos){
        bool ok=false;
        for(auto& y:g)if(!y.empty() && y.front().votos>=4)ok=true;
        suficientes+=ok;
    }
    return suficientes && 8*suficientes>=int(t.a.grupos.size());
}
inline bool consultar(Semilla& semilla,const Indice& t,const onda::Wave& s,int pos,int n,bool rescate,doble::VistaPCM vista={}){
    bool extra=rescate && votos(t.a,pos)<4;
    semilla.detectar(t,s,pos,n,extra?0:4,2,vista);
    auto& h=semilla.estado.resumen;
    if(extra && semilla.pico==2 && h.estimado<16384)h.elegido=false;
    return extra;
}
}
