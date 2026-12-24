// Como máximo un retardo y una ganancia por componente y tramo.
// Las muestras de referencia se toman del WAV mapeado, incluso si el
// trabajador sobreescribe su grupo con la diferencia antes de comprimir.
#pragma once
#include "espiga.hpp"
#include "../onda/repeticion.hpp"
#include <cmath>
#include <string>

namespace petal::ruta::espiga {
struct Opcion {
    Muestra indice{};
    int pico=8;
    int candidatos=4;
    int paso=4096;
    int pruebas=2;
    int confirmar=0;           // 0 = ventana completa
    float inicial=.16f,minimo=.20f;
    float corte=24576.f;       // umbral estimado de grupo en bytes
    float directo=1.e12f;      // omite la base a partir de este umbral
    bool comun=false;
    bool directo16=false;     // lee muestras de 16 bits sin expandir a PCM32
    int ventanas=0;           // recortes distribuidos antes de recorrer el grupo
    float adelanto=.25f;
};
struct Informe {
    int pruebas=0,enlaces=0;
    float bytes=0;
    bool elegido=false;
    std::array<memoria::Link,2*grupo/2048> refs;
};
inline Lista lista(const Indice& a,int k,int maximos){
    Lista r;
    auto& q=a.local[k];
    for(int i=0;i<q.n;i++){
        auto e=q.v[i];
        e.votos=12*int(std::bit_width(unsigned(e.votos)));
        r.agregar(e,16);
    }
    for(int i=0;i<a.global.n;i++){
        auto e=a.global.v[i];
        int v=3*int(std::bit_width(unsigned(e.votos)))+std::max(0,15-i);
        bool visto=false;
        for(int j=0;j<r.n;j++)if(r.v[j].d==e.d){
            r.v[j].votos+=v;
            std::swap(r.v[j],r.v[r.n-1]);
            auto u=r.v[--r.n];
            r.agregar(u,16);
            std::sort(r.v.begin(),r.v.begin()+r.n,[](auto l,auto b){return l.votos>b.votos;});
            visto=true;break;
        }
        if(!visto){e.votos=v;r.agregar(e,16);}
    }
    r.n=std::min(maximos,r.n);
    return r;
}
struct Covarianza {
    float xx=0,yy=0,xy=0;
    float potencia()const{
        return yy>0 && xx>0?std::min(1.f,float(double(xy)*xy/(double(xx)*yy))):0;
    }
    int peso()const{return yy>0 && std::abs(xy)<=4.f*yy?memoria::quant(double(xy)/yy):0;}
};
using Par=std::array<Covarianza,2>;
#if defined(IGUAL_CON_NEON) && !defined(PETAL_RUTA_ESCALAR)
// En la vista del WAV, cuatro pares ocupan un único registro NEON. Un ajuste
// sobre recortes de 32 no requiere materializar una copia de la referencia.
namespace vectorial {
using Cuatro=int32x4_t;
using F=float32x4_t;
struct Banda { F centro,lateral; };
inline Banda segundo(Cuatro anterior,Cuatro a,Cuatro b){
    Cuatro u=vsubq_s32(vaddq_s32(anterior,a),vshlq_n_s32(vextq_s32(anterior,a,2),1));
    Cuatro v=vsubq_s32(vaddq_s32(a,b),vshlq_n_s32(vextq_s32(a,b,2),1));
    return {vcvtq_f32_s32(vpaddq_s32(u,v)),
            vcvtq_f32_s32(vsubq_s32(vuzp1q_s32(u,v),vuzp2q_s32(u,v)))};
}
inline Par medir16(const Fuente& f,const I* x,int pos,int m,int d,int veces){
    F xx{},yy{},xy{},ss{},tt{},st{};
    for(int j=0;j<veces;j++){
        int p=(m-34)*(2*j+1)/(2*veces);
        const I* a=x+2*p;
        const auto* b=f.wav+4*std::size_t(pos+p-d);
        auto u=vld1q_s32(a);
        int16x4_t corto;
        std::memcpy(&corto,b,8);
        auto v=vmovl_s16(corto);
        for(int k=4;k<=64;k+=8){
            auto a1=vld1q_s32(a+k),a2=vld1q_s32(a+k+4);
            int16x8_t bloque;
            std::memcpy(&bloque,b+2*k,16);
            auto b1=vmovl_s16(vget_low_s16(bloque)),b2=vmovl_high_s16(bloque);
            auto l=segundo(u,a1,a2),r=segundo(v,b1,b2);
            xx=vfmaq_f32(xx,l.centro,l.centro);yy=vfmaq_f32(yy,r.centro,r.centro);
            xy=vfmaq_f32(xy,l.centro,r.centro);
            ss=vfmaq_f32(ss,l.lateral,l.lateral);tt=vfmaq_f32(tt,r.lateral,r.lateral);
            st=vfmaq_f32(st,l.lateral,r.lateral);
            u=a2;v=b2;
        }
    }
    return {Covarianza{vaddvq_f32(xx),vaddvq_f32(yy),vaddvq_f32(xy)},
            Covarianza{vaddvq_f32(ss),vaddvq_f32(tt),vaddvq_f32(st)}};
}
}
#endif
inline Par medir(const Fuente& f,const I* x,int pos,int m,int d,int veces){
#if defined(__clang__)
#endif
    float xx=0,yy=0,xy=0,ss=0,tt=0,st=0;
    alignas(64) I copia[2*8192];
    auto parte=[&](int p,int largo){
        auto y=f.tramo(pos+p-d-2,largo+2,copia)+4;
        auto w=x+2*p;
        for(int i=0;i<largo;i++){
            int k=i*2;
            int l=w[k]-2*w[k-2]+w[k-4],r=w[k+1]-2*w[k-1]+w[k-3];
            int a=y[k]-2*y[k-2]+y[k-4],b=y[k+1]-2*y[k-1]+y[k-3];
            float u=l+r,v=a+b,s=l-r,t=a-b;
            xx+=u*u;yy+=v*v;xy+=u*v;
            ss+=s*s;tt+=t*t;st+=s*t;
        }
    };
    if(!veces || 32*veces>=m-2)parte(2,m-2);
    else for(int h=0;h<veces;h++)parte(2+(m-34)*(2*h+1)/(2*veces),32);
    return {Covarianza{xx,yy,xy},Covarianza{ss,tt,st}};
}
inline void tramo(const Fuente& f,const I* x,int pos,int m,const Lista& l,const Opcion& cfg,
                  memoria::Link* v,Informe& out){
    if(m<128)return;
    auto sondear=[&](int d,int veces){
#if defined(IGUAL_CON_NEON) && !defined(PETAL_RUTA_ESCALAR)
        if(cfg.directo16 && f.directa16() && veces>0 && 32*veces<m-2)
            return vectorial::medir16(f,x,pos,m,d,veces);
#endif
        return medir(f,x,pos,m,d,veces);
    };
    int d[2]{};
    float mejor[2]{cfg.inicial,cfg.inicial};
    for(int j=0;j<l.n;j++){
        int lag=l.v[j].d;
        if(lag>pos)continue;
        auto q=sondear(lag,cfg.pruebas);
        out.pruebas++;
        if(cfg.comun){
            float r=.6f*q[0].potencia()+.4f*q[1].potencia();
            if(r>mejor[0]){d[0]=d[1]=lag;mejor[0]=mejor[1]=r;}
        }else for(int c=0;c<2;c++){
            auto r=q[c].potencia();
            if(r>mejor[c]){mejor[c]=r;d[c]=lag;}
        }
        if(std::min(mejor[0],mejor[1])>=.999999f)break;
    }
    Par control;
    for(int c=0;c<2;c++){
        if(!d[c])continue;
        if(!c || d[0]!=d[1])control=sondear(d[c],cfg.confirmar);
        auto& q=control[c];
        float r=q.potencia();
        int g=q.peso();
        if(r<cfg.minimo || !g)continue;
        v[c].k=1;v[c].delay[0]=d[c];v[c].gain[0]=g;
        out.enlaces++;
        out.bytes+=-float(m)*(1.f/16)*fijo::log2(std::max(1.f/65536,1.f-r))-6;
    }
}
inline void consultar(const Fuente& f,const Indice& a,const I* x,int pos,int n,
                      const Opcion& cfg,Informe& out){
    if(a.pico()<cfg.pico || a.local.empty())return;
    if((cfg.paso!=2048 && cfg.paso!=4096 && cfg.paso!=8192) ||
       cfg.candidatos<1 || cfg.candidatos>16 || cfg.pruebas<0 || cfg.pruebas>64 ||
       cfg.confirmar<0 || cfg.confirmar>64 || cfg.ventanas<0 || cfg.ventanas>32 ||
       pos<0 || pos%grupo || n<=0 || n>grupo || pos>f.n-n ||
       std::size_t(pos/grupo)>=a.local.size())
        throw std::invalid_argument("Consulta inválida de Espiga");
    auto l=lista(a,pos/grupo,cfg.candidatos);
    auto evaluar=[&](int p){
        tramo(f,x+2*p,pos+p,std::min(cfg.paso,n-p),l,cfg,&out.refs[2*(p/cfg.paso)],out);
    };
    int todos=(n+cfg.paso-1)/cfg.paso;
    if(cfg.ventanas && todos>=cfg.ventanas*2){
        std::array<bool,grupo/2048> hecho{};
        for(int h=0;h<cfg.ventanas;h++){
            int j=(2*h+1)*todos/(2*cfg.ventanas);
            evaluar(j*cfg.paso);hecho[j]=true;
        }
        if(!out.enlaces || out.bytes*todos<cfg.corte*cfg.ventanas*cfg.adelanto)return;
        for(int j=0;j<todos;j++)if(!hecho[j])evaluar(j*cfg.paso);
    }else for(int p=0;p<n;p+=cfg.paso)evaluar(p);
    out.elegido=out.enlaces && out.bytes>=cfg.corte;
}
// Con entradas de 16 bits, |g| <= 8191 y |L-R| <= 65535. El producto y
// el redondeo son exactos en 32 bits. Los mapas usan la vía PCM32 habitual.
inline void restar16(const onda::B* a,const I* x,I* y,int m,int g,int h){
    if(g==2048 && h==2048){
        for(int k=0;k<2*m;k++)y[k]=int16_t(x[k]-onda::get<int16_t>(a+2*k));
        return;
    }
    for(int k=0;k<2*m;k+=2){
        I izq=onda::get<int16_t>(a+2*k),der=onda::get<int16_t>(a+2*k+2);
        I medio=(1024+g*((izq+der)>>1))>>11;
        I lado=(1024+h*(izq-der))>>11;
        I r=medio-(lado>>1);
        y[k]=int16_t(x[k]-r-lado);y[k+1]=int16_t(x[k+1]-r);
    }
}
inline void restar(const Fuente& f,const I* x,I* y,int pos,int m,const memoria::Link* v){
    if(!v[0].k && !v[1].k){
        if(x!=y)std::memcpy(y,x,8*m);
        return;
    }
    alignas(64) I a[2*8192],b[2*8192];
    int d=v[0].delay[0],e=v[1].delay[0],g=v[0].gain[0],h=v[1].gain[0];
    if(f.directa16() && (!d || !e || d==e)){
        restar16(f.wav+4*std::size_t(pos-std::max(d,e)),x,y,m,g,h);
        return;
    }
    auto u=d?f.tramo(pos-d,m,a):x;
    auto w=e==d?u:e?f.tramo(pos-e,m,b):x;
    if(d==e && g==2048 && h==2048){
        for(int k=0;k<2*m;k++)y[k]=onda::music::wrap(U(x[k])-U(u[k]),f.paso);
        return;
    }
    for(int k=0;k<2*m;k+=2){
        I centro=(u[k]+u[k+1])>>1,diferencia=w[k]-w[k+1];
        U z=U((1024+std::int64_t(g)*centro)>>11);
        U s=U((1024+std::int64_t(h)*diferencia)>>11);
        U der=z-U(I(s)>>1);
        y[k]=onda::music::wrap(U(x[k])-der-s,f.paso);
        y[k+1]=onda::music::wrap(U(x[k+1])-der,f.paso);
    }
}
inline void preparar(const Fuente& f,const I* x,int pos,int n,onda::Job& job,const Opcion& cfg,const Informe& r){
    auto y=job.audio.get();
    onda::Bytes raw;
    raw.reserve(12*((n+cfg.paso-1)/cfg.paso));
    for(int p=0;p<n;p+=cfg.paso){
        auto l=&r.refs[2*(p/cfg.paso)];
        for(int c=0;c<2;c++)onda::music::append(l[c],raw);
        restar(f,x+2*p,y+2*p,pos+p,std::min(cfg.paso,n-p),l);
    }
    job.refs=onda::music::pack_links(raw,cfg.paso);
}
// Presupuesta la decisión con el mismo escritor del perfil. Ocho sectores
// de 1024 hacen un cuerpo de 8192, suficiente para activar la cascada de
// bandas. Si x ocupa el búfer del trabajador se recarga sólo ese prefijo.
inline float pronosticar(const Fuente& f,const I* x,int pos,int n,onda::Job& job,
                         const onda::Options& perfil,const Opcion& cfg,const Informe& r){
    constexpr int partes=8,longitud=1024,pares=partes*longitud;
    if(n<65536)return 0;
    int tramos=n/cfg.paso;
    int inicio[partes];
    for(int j=0;j<partes;j++)inicio[j]=((2*j+1)*tramos)/(2*partes)*cfg.paso+
                                            (cfg.paso-longitud)/2;
    auto v=job.audio.get();
    auto bytes=[&](bool diferencia){
        for(int p=0;p<partes;p++){
            int a=inicio[p];
            auto z=v+2*p*longitud;
            auto u=f.tramo(pos+a,longitud,z);
            if(diferencia){
                auto enlace=&r.refs[2*(a/cfg.paso)];
                restar(f,u,z,pos+a,longitud,enlace);
            }else if(u!=z)std::memcpy(z,u,8*longitud);
        }
        job.compress(v,pares,perfil);
        return int(job.size);
    };
    int l=bytes(false),b=bytes(true);
    if(x==v){
        auto u=f.tramo(pos,pares,v);
        if(u!=v)std::memcpy(v,u,8*pares);
    }
    return float(l-b)*n/pares;
}
}
