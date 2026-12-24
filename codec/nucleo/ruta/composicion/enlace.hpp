// PETAL. Cuando X = A + B y las dos capas tienen períodos p y q,
// X(t-p)+X(t-q)-X(t-p-q) reconstruye X(t). Para capas aproximadas,
// el último retardo puede quedar oculto al medir sólo X con X(t-p-q).
#pragma once
#include "../../onda/ponderar.hpp"
#include <algorithm>
#include <array>
#include <cmath>

namespace petal::ruta::composicion {
using onda::I;
using memoria::Link;
using Producto=onda::music::affinity::Product<2>;

struct Modo {
    bool suma=false,diferencia=false,oculto=false;
    int anclas=1,vecinos=0,cantidad=3,recortes=4;
    bool fijo=false,libre=true;
    float minimo=.035f;
    float exactitud=0;
    bool igual=true;
    int filtro=0;
    int previos=12;
    float ruido=0.f;
    bool errante=false;
};
struct Cuenta {
    int intentos=0,anclas=0,sondeos=0,grupos=0,cambios=0,fijos=0;
    int sumas=0,restas=0,ocultos=0,referencias=0;
    double bits=0;
};

inline bool contiene(const Link& v,int d){
    for(int j=0;j<v.k;j++)if(v.delay[j]==d)return true;
    return false;
}
inline bool iguales(const Link& a,const Link& b){
    if(a.k!=b.k || a.equal!=b.equal)return false;
    for(int k=0;k<a.k;k++)if(a.delay[k]!=b.delay[k] || a.delta(k)!=b.delta(k))return false;
    return true;
}
struct Trio {
    int p=0,q=0,d=0;
    int a=1,b=1,tipo=0;
    float nota=0;
};
struct Hallazgos {
    std::array<Trio,12> v{};
    int n=0;
    void agregar(Trio t,int limite){
        if(n==limite && t.nota<=v[n-1].nota)return;
        for(int i=0;i<n;i++){
            if(v[i].d!=t.d || !((v[i].p==t.p && v[i].q==t.q)||(v[i].p==t.q && v[i].q==t.p)))continue;
            if(t.nota<=v[i].nota)return;
            for(int j=i;j<n-1;j++)v[j]=v[j+1];
            n--;break;
        }
        int j=std::min(n,limite-1);
        while(j>0 && t.nota>v[j-1].nota){v[j]=v[j-1];j--;}
        v[j]=t;n=std::min(n+1,limite);
    }
};

// Una muestra espaciada por la ventana se reutiliza para todos los q de p.
struct Sonda {
    alignas(64) float error[8*32]{};
    float energia=0,original=0;
    int pos[8]{};
    int partes=0;
    void preparar(const I* x,int n,int p,int signo,int veces){
#if defined(__clang__)
#endif
        partes=std::min(veces,n/32);
        energia=original=0;
        for(int j=0;j<partes;j++){
            int a=(n-32)*(2*j+1)/(2*partes);
            pos[j]=a;
            for(int h=0;h<32;h++){
                float u=float(x[a+h]),e=u-signo*float(x[a+h-p]);
                original+=u*u;energia+=e*e;
                error[32*j+h]=e;
            }
        }
    }
    float medir(const I* x,int q,int d,int signo,int& b)const{
#if defined(__clang__)
#endif
        float yy=0,yx=0;
        for(int j=0;j<partes;j++){
            int a=pos[j];
            for(int h=0;h<32;h++){
                float t=float(x[a+h-q])-signo*float(x[a+h-d]);
                yy+=t*t;yx+=t*error[32*j+h];
            }
        }
        b=yx<0?-1:1;
        if(!(energia>0 && yy>0))return 0;
        return float(double(yx)*yx/(double(energia)*yy));
    }
};

inline Hallazgos detectar(const I* x,int pos,int n,const std::vector<int>& lags,int hz,
                          const memoria::Config& cfg,const Link& base,const Modo& modo,Cuenta& c){
    Hallazgos hallados;
    int tope=std::min(pos,memoria::MaxDelay),minimo=std::max(8,cfg.seconds*hz);
    int usados=0;
    for(int j=0;j<base.k;j++){
        int p=base.delay[j];
        if(p<minimo || std::abs(base.delta(j))<64)continue;
        bool cercano=false;
        for(int k=0;k<j;k++)cercano|=std::abs(p-base.delay[k])<16;
        if(cercano)continue;
        int a=base.delta(j)>0?1:-1;
        Sonda s;s.preparar(x,n,p,a,modo.recortes);
        if(!s.original || s.energia<s.original*1.e-7f)continue;
        if(usados++>=modo.anclas)break;
        c.anclas++;
        auto intentar=[&](int q,int d,int tipo){
            if(q<minimo || d<minimo || q>tope || d>tope || std::abs(q-p)<8 ||
                std::abs(d-p)<8 || std::abs(d-q)<8)return;
            if(contiene(base,q) && contiene(base,d) && !modo.fijo)return;
            c.sondeos++;
            int b;
            float r=s.medir(x,q,d,a,b);
            if(r>=modo.minimo)hallados.agregar({p,q,d,a,b,tipo,r},modo.cantidad);
        };
        for(int t=0;t<base.k;t++)if(t!=j){
            int q=base.delay[t];
            for(int k=-modo.vecinos;k<=modo.vecinos;k++){
                if(modo.suma)intentar(q,p+q+k,1);
                if(modo.diferencia && q>p)intentar(q-p+k,q,2);
            }
        }
        if(modo.oculto)for(int q:lags){
            if(q>tope)break;
            intentar(q,p+q,3);
            if(q>p)intentar(q-p,q,3);
        }
    }
    return hallados;
}

inline Link escoger(onda::Fuente x,int n,const memoria::Config& cfg,const Link& base,
                   const Modo& modo,Cuenta& c,const Hallazgos& propuestas){
    if(!propuestas.n)return base;
    c.grupos++;
    alignas(64) I error[memoria::largest];
    Link ganador=base;
    double anterior=onda::music::cost_link(x,n,base,error),mejor=anterior;
    bool fijo=false;
    auto probar=[&](const Link& l,bool exacta){
        if(!l.k || iguales(ganador,l))return;
        double precio=onda::music::cost_link(x,n,l,error);
        if(precio<mejor){mejor=precio;ganador=l;fijo=exacta;}
    };
    if(modo.fijo)for(int t=0;t<propuestas.n;t++){
        auto q=propuestas.v[t];
        if(q.nota<modo.exactitud)continue;
        Link v;v.k=3;
        v.delay[0]=q.p;v.delay[1]=q.q;v.delay[2]=q.d;
        v.gain[0]=memoria::Unit*q.a;v.gain[1]=memoria::Unit*q.b;
        v.gain[2]=-memoria::Unit*q.a*q.b;
        probar(v,true);
    }
    if(modo.libre){
        Producto prod(x,n);
        double original=prod(0,0);
        memoria::Proposals<32> candidatos;
        auto incluir=[&](int d){
            if(std::find(candidatos.d,candidatos.d+candidatos.n,d)!=candidatos.d+candidatos.n)return;
            auto [aa,xa]=prod.scores(d);
            candidatos.add(d,aa,xa);
        };
        for(int i=0;i<base.k;i++)incluir(base.delay[i]);
        for(int k=0;k<propuestas.n;k++){
            auto& q=propuestas.v[k];incluir(q.q);incluir(q.d);
        }
        if(candidatos.n>base.k){
            auto optimizar=cfg;
            if(!modo.igual)optimizar.blend=false;
            auto l=memoria::choose_by(x,n,candidatos,original,1,optimizar,prod);
            probar(onda::music::polish(x,n,l),false);
        }
    }
    if(iguales(ganador,base))return base;
    c.cambios++;c.bits+=anterior-mejor;c.fijos+=int(fijo);
    int extra=0;
    for(int k=0;k<ganador.k;k++)extra+=!contiene(base,ganador.delay[k]);
    c.referencias+=extra;
    for(int k=0;k<propuestas.n;k++){
        auto& q=propuestas.v[k];
        if((contiene(ganador,q.q) && !contiene(base,q.q)) ||
           (contiene(ganador,q.d) && !contiene(base,q.d))){
            c.sumas+=q.tipo==1;c.restas+=q.tipo==2;c.ocultos+=q.tipo==3;break;
        }
    }
    return ganador;
}
inline Link agregar(onda::Fuente x,int pos,int n,const std::vector<int>& lags,int hz,
                   const memoria::Config& cfg,const Link& base,const Modo& modo,Cuenta& c){
    if(n<256 || !base.k || pos<16)return base;
    c.intentos++;
    auto propuestas=detectar(x,pos,n,lags,hz,cfg,base,modo,c);
    return escoger(x,n,cfg,base,modo,c,propuestas);
}
}
