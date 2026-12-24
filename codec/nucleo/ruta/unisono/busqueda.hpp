// PETAL Unísono. Reutiliza las huellas de Acorde 3 para acotar el ajuste
// de una propuesta más fina sin calcular autocorrelación por FFT.
#pragma once
#include "../acorde3.hpp"
#include "../composicion.hpp"
#include "../../onda/repeticion.hpp"
#if 1
#include "prisma.hpp"
#endif
#ifdef PETAL_UNISONO_RESTA
#include "../resta_exacta.hpp"
#endif

namespace petal::ruta::unisono {
using memoria::Link;
using Referencias=std::array<Link,2*grupo/2048>;
struct Modo {
    int paso=2048;
    int seleccion=0; // 0 enlaces previos, 1 pocos candidatos, 2 lista completa
    int cantidad=12;
    int radio=1;
    int contraste=0;
    int orden=2;
    bool refinar=false;
    bool pulso=true;
    bool exacto=true;
    bool mezclar=false;
    bool condicionado=false;
};
inline int votos(const Agenda& a,int pos){
    int pico=0;
    for(auto& v:a.grupos[pos/grupo])if(!v.empty())pico=std::max(pico,v.front().votos);
    return pico;
}
struct Capa {
    std::unique_ptr<I[]> y[2];
    void generar(const onda::Wave& s,int orden){
        if(y[0])return;
        for(auto& z:y)z.reset(new I[s.n]);
        auto x=s.x.get();
        auto a=y[0].get(),b=y[1].get();
        for(int i=0;i<int(s.n);i++){
            auto l=x[2*i],r=x[2*i+1];a[i]=(l+r)>>1;b[i]=l-r;
        }
        for(int c=0;c<2;c++){
            auto z=y[c].get();
            for(int k=0;k<orden;k++)for(int j=int(s.n)-1;j>0;j--)z[j]-=z[j-1];
        }
    }
};
struct Indice {
    Agenda a;
    Capa capas[2];
    std::vector<int> pulso;
    void iniciar(const onda::Wave& s,int paso=512,int minimo=0){
        for(auto& v:capas)for(auto& z:v.y)z.reset();
        pulso.clear();
        a=votar(s.x.get(),int(s.n),int(s.hz),paso,32,32,minimo);cerrar();
    }
    // Diferencias del pasaje i: de la obra entera, o a pedido si este hilo escribe sin tenerla.
    bool hay(int orden)const{return (onda::innov && orden==2) || (capas[orden-1].y[0] && capas[orden-1].y[1]);}
    onda::Fuente dif(int orden,int c,int i,int m)const{return onda::innov && orden==2?onda::Fuente(onda::innov,c,i,m):onda::Fuente(capas[orden-1].y[c].get()+i);}
    void cerrar(){
        auto union_lags=a.obra[0];
        union_lags.insert(union_lags.end(),a.obra[1].begin(),a.obra[1].end());
        memoria::unique(union_lags);
        onda::music::Pulse reloj;
        reloj.fit(union_lags,a.hz);
        reloj.add(pulso,a.n);
    }
    void preparar(const onda::Wave& s,int orden){capas[orden-1].generar(s,orden);}
};
struct Semilla {
    Referencias enlaces;
    doble::Estado estado;
    int pico=0;
    void detectar(const Indice& t,const onda::Wave& s,int pos,int n,int umbral=4,int orden=2,doble::VistaPCM vista={}){
        pico=votos(t.a,pos);
        auto cfg=acorde::configuracion3().cfg;
        cfg.muestra.votos=umbral;
        cfg.muestra.previo=orden;
        cfg.muestra.grupo_min=2048;
        auto x=vista.datos?vista.datos:s.x.get();
        estado=doble::consultar(t.a,x,pos,n,enlaces.data(),cfg,int(vista.inicio),vista.cita);
    }
    bool fuerte()const{return pico>=6 && estado.resumen.estimado>=8192;}
};
struct Lista {
    std::vector<int> lags[2];
    interno::Preseleccion top[2];
    void iniciar(const Indice& t,int inicio,bool pulso){
        auto& a=t.a;
        int k=inicio/grupo;
        auto op=acorde::configuracion3().cfg.muestra;
        op.locales=32;op.globales=32;
        for(int c=0;c<2;c++){
            top[c].preparar(a,k,c,op);
            auto& z=lags[c];
            for(int d=0;d<2;d++){
                auto& local=a.grupos[k][c^d];
                for(auto& e:local)if(d==0 || e.votos>=3)z.push_back(e.retardo);
                auto& g=a.obra[c^d];
                z.insert(z.end(),g.begin(),g.begin()+std::min(g.size(),std::size_t(d?16:32)));
            }
            if(pulso)z.insert(z.end(),t.pulso.begin(),t.pulso.end());
            memoria::unique(z);
        }
    }
};
inline Link buscar(onda::Fuente x,int pos,int n,int hz,const std::vector<int>& lags,
                   const std::vector<int>& cortos,const Modo& modo,const Link& original){
    memoria::Config cfg;cfg.spacing=1;cfg.refine=true;cfg.blend=modo.mezclar;cfg.match=5;
    auto v=original;
    if(modo.seleccion){
        auto& lista=modo.seleccion==2?lags:cortos;
#if 1
        if(modo.seleccion==2)v=prisma::buscar<16,16>(x,pos,n,lista,hz,cfg);
        else if(modo.radio==1)v=prisma::buscar<16,16,14,1>(x,pos,n,lista,hz,cfg);
#else
        if(modo.seleccion==2)v=onda::music::match(x,pos,n,lista,hz,cfg);
#endif
        else v=onda::music::affinity::select<2,14>(x,pos,n,lista,hz,cfg,modo.radio);
    }
    if(modo.refinar && v.k)v=onda::music::polish(x,n,v);
    if(modo.contraste && v.k)v=contrapunto::ampliar(x,pos,n,lags,hz,cfg,v,modo.contraste);
    return v;
}
inline int proponer(const Indice& t,const Semilla& semilla,int pos,int n,
                    const Modo& modo,Referencias& v){
    if(!modo.seleccion && !modo.refinar && !modo.contraste){
        v=semilla.enlaces;return semilla.estado.resumen.enlaces;
    }
    onda::check(t.hay(modo.orden),"Falta inicializar la capa de diferencias");
    Lista lista;lista.iniciar(t,pos,modo.pulso);
    std::vector<int> candidatos;
    candidatos.reserve(48);
    int total=0;
    for(int p=0,k=0;p<n;p+=modo.paso,k++){
        int m=std::min(modo.paso,n-p);
        for(int c=0;c<2;c++){
            auto src=&semilla.enlaces[2*(p/2048)];
            auto& enlace=v[2*k+c];
            bool presente=src[c].k || (m>2048 && src[c+2].k);
            if(modo.condicionado && !presente){enlace={};continue;}
            if(modo.seleccion==1){
                int z[32];
                int q=lista.top[c].ordenar(pos,p,m,modo.cantidad,z);
                candidatos.assign(z,z+q);
                for(int j=0;j<m;j+=2048){
                    auto& a=src[2*(j/2048)+c];
                    auto& b=src[2*(j/2048)+1-c];
                    for(int i=0;i<a.k;i++)candidatos.push_back(a.delay[i]);
                    if(b.k)candidatos.push_back(b.delay[0]);
                }
                memoria::unique(candidatos);
            }
            enlace=buscar(t.dif(modo.orden,c,pos+p,m),pos+p,m,t.a.hz,lista.lags[c],candidatos,modo,src[c]);
            total+=enlace.k>0;
        }
    }
    return total;
}
template<bool parcial=false,class Salida,class ListaEnlaces>
inline void generar(const onda::Wave& s,int pos,int n,const Modo& modo,
                     const ListaEnlaces& v,Salida& t,int fundido=2,doble::VistaPCM vista={}){
    onda::Bytes raw;raw.reserve(2048);
    auto x=parcial?vista.datos:s.x.get();
    auto leer=[&](int i,int c){
        if constexpr(parcial)if(vista.cita){auto z=vista.cita->ver(i,1);return c?z[0]-z[1]:(z[0]+z[1])>>1;}
        if constexpr(parcial){
            i-=int(vista.inicio);
            if(i<0)i+=familia::modulo;
        }
        auto l=x[2*i],r=x[2*i+1];return c?l-r:(l+r)>>1;
    };
    int cruce=onda::music::fade_count(fundido);
    Link previo[2];
    for(int p=0,j=0;p<n;p+=modo.paso,j++){
        int m=std::min(modo.paso,n-p);
        auto actual=v.data()+2*j;
        for(int c=0;c<2;c++)onda::music::append(actual[c],raw);
        int local=pos+p-(parcial?int(vista.inicio):0);
        auto original=x+2*local;
        auto dst=t.audio.get()+2*p;
        if(!actual[0].k && !actual[1].k && !previo[0].k && !previo[1].k)
            std::memcpy(dst,original,8*m);
#ifdef PETAL_UNISONO_RESTA
        // Si una demora cruza el borde del anillo, restar
        // la rechaza por superar local y se consulta a través de leer.
        else if(modo.exacto && resta::restar(original,dst,vista.cita?pos+p:local,m,s.stride,actual,previo,cruce,vista.cita)){}
#endif
        else for(int k=0;k<m;k++){
            auto [l,r]=modo.exacto?onda::molde::blend(actual,previo,pos+p+k,k,cruce,leer):
                                     onda::music::blend(actual,previo,pos+p+k,k,cruce,leer);
            dst[2*k]=onda::music::wrap(U(original[2*k])-l,s.stride);
            dst[2*k+1]=onda::music::wrap(U(original[2*k+1])-r,s.stride);
        }
        std::copy_n(actual,2,previo);
    }
    t.refs=onda::music::pack_links(raw,modo.paso,fundido);
    if(modo.exacto)t.refs[0]|=64;
}
}
