// Selección del costo de una sola propuesta de memoria. La red se ejecuta
// después de una sonda corta si los votos y la estimación fueron suficientes.
#pragma once
#include "ataques.hpp"
#include "doble.hpp"
#include "contraste.hpp"

namespace petal::ruta::acorde {
template<int N,int H>
struct Pesos {
    float media[N],inv[N];
    std::int8_t w1[N*H];float s1[H],b1[H];
    std::int8_t w2[2*H];float s2[2],b2[2];
};
struct Perfil {
    doble::Ajuste cfg{};
    std::array<std::uint8_t,48> indices{};
    bool acustica=true,comprobacion=false;
    int sonda=0;                 // 0 corta, 1 fina, 2 ancha
    int precio=1024;             // ahorro esperado mínimo para cotejar
    int riesgo=0;                // riesgo permitido al omitir el control
    int aceptar=65536,piso=24576,techo=16384;
};
struct Resultado {
    int accion=0;                // local, rechazo, cotejo, elección directa
    doble::Estado propuesta{};
    float muestra=0;
    std::array<float,2> salidas{};
};
inline std::array<float,8> auxiliares(const doble::Estado& r,int n,float muestra){
    float escala=float(std::max(65536,n));
    float b=float(r.gastos),u=float(r.resumen.enlaces),p=float(r.pareja);
    float e=r.resumen.estimado*16.f/escala;
    float z=(muestra-b)*16.f/escala;
    return {std::asinh(z),std::log1p(e),u/256.f,p/256.f,p/(u+1.f),r.cercanos/(p+1.f),
            b/(u+p+1.f),std::clamp(z/(1.f+e),-2.f,2.f)};
}
template<int N,int H>
inline std::array<float,2> evaluar(const Pesos<N,H>& w,const Perfil& perfil,
                                   const doble::Timbre& x,const std::array<float,8>& y){
    static_assert(N>=8 && N<=56);
    float entrada[N],oculta[H];
    for(int j=0;j<N;j++){
        float q=j<N-8?x[perfil.indices[j]]:y[j-(N-8)];
        entrada[j]=std::clamp((q-w.media[j])*w.inv[j],-5.f,5.f);
    }
    for(int i=0;i<H;i++){
        double v=0;
        for(int j=0;j<N;j++)v+=double(entrada[j])*w.w1[i*N+j];
        oculta[i]=std::max(0.f,float(v)*w.s1[i]+w.b1[i]);
    }
    std::array<float,2> s;
    for(int i=0;i<2;i++){
        double v=0;
        for(int j=0;j<H;j++)v+=double(oculta[j])*w.w2[i*H+j];
        s[i]=float(v)*w.s2[i]+w.b2[i];
    }
    return s;
}
inline int cotizar(const Perfil& p,float z,const std::array<float,2>& salida){
    if(z>=p.aceptar || (p.riesgo>0 && z>=p.piso && salida[1]<fijo::log(p.riesgo*(1.f/512))))return 3;
    if(z<=-98304.f || (p.precio>0 && z<=p.techo && salida[0]<fijo::log(p.precio*(1.f/512))))return 1;
    return 2;
}
template<int N,int H>
inline Resultado ejecutar(const Agenda& a,const onda::Wave& s,U pos,U n,onda::Job& job,
                          const onda::Options& backend,const Perfil& p,const Pesos<N,H>& red,
                          bool cotejar=false,doble::VistaPCM vista={}){
    Resultado r;
    job.refs.clear();
    auto base=vista.datos?vista.datos:s.x.get();
    auto src=base+2*(pos-vista.inicio);
    std::array<memoria::Link,2*(grupo/1024)> enlaces;
    r.propuesta=doble::consultar(a,base,int(pos),int(n),enlaces.data(),p.cfg,int(vista.inicio));
    if(!r.propuesta.resumen.elegido){
        job.compress(src,n,backend);return r;
    }
    auto prueba=std::make_unique<onda::Job>();
    doble::materializar(s,pos,n,enlaces.data(),*prueba,p.cfg,r.propuesta,vista);
    auto dst=prueba->audio.get();
    r.accion=2;
    if(!cotejar && n>=32768){
        if(p.sonda==1)r.muestra=interno::sondeo<16,512>(job,src,dst,int(n),backend);
        else if(p.sonda==2)r.muestra=interno::sondeo<16,1024>(job,src,dst,int(n),backend);
        else r.muestra=interno::sondeo<8,1024>(job,src,dst,int(n),backend);
        float neto=r.muestra-r.propuesta.gastos;
        if((p.riesgo>0 && neto>=p.piso && neto<p.aceptar) ||
           (p.precio>0 && neto<=p.techo && neto> -98304.f)){
            auto x=doble::describir(src,p.acustica?int(n):0,4*int(s.stride),a,int(pos/grupo));
            auto y=auxiliares(r.propuesta,int(n),r.muestra);
            r.salidas=evaluar(red,p,x,y);
        }
        r.accion=cotizar(p,neto,r.salidas);
        if(p.comprobacion && r.accion==3 && neto<98304.f &&
           8*r.propuesta.pareja>7*r.propuesta.resumen.enlaces)r.accion=2;
    }
    if(r.accion!=3)job.compress(src,n,backend);
    if(r.accion!=1){
        prueba->compress(dst,n,backend);r.propuesta.bytes=prueba->bytes();
        if(r.accion==3 || r.propuesta.bytes<job.bytes()){
            job.replace(*prueba);r.propuesta.gano=true;
        }
    }
    return r;
}
}
