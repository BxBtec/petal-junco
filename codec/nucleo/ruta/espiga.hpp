// PETAL Espiga. Vota retardos desde fragmentos dispersos de una vista
// de sólo lectura del WAV o de las muestras que ya requirió el mapa.
#pragma once
#include "../onda/pcm.hpp"
#include "../onda/ganancia.hpp"
#include "../onda/alfabeto16.hpp"
#include "../onda/alfabeto.hpp"
#include "huellas.hpp"
#include <algorithm>
#include <array>
#include <vector>
#include <stdexcept>
#include <cerrno>

namespace petal::ruta::espiga {
struct Fuente {
    const I* pcm;
    const onda::B* wav;
    int n,hz,paso;
#if defined(__APPLE__) || defined(__linux__)
    int archivo=-1;
    off_t base=0;
#endif
    const onda::grid::Stream* scales=nullptr;
    const onda::density::Stream* compact=nullptr;
    bool directa16()const{return paso==4 && wav && !compact && !scales;}
    const onda::alphabet::Stream* levels=nullptr;
    Fuente(const onda::Wave& s,const onda::B* vista):
        pcm(s.x.get()),wav(vista),n(int(s.n)),hz(int(s.hz)),paso(int(s.stride)){}
    const I* recorte(int pos,int m,I* tmp)const{
#if defined(__APPLE__) || defined(__linux__)
        if(archivo>=0){
            onda::B y[6*(2048+2*interno::margen)];
            onda::check(pos>=0 && m>=0 && pos<=n-m && m<=2048+2*interno::margen,
                        "Recorte del índice fuera de rango");
            size_t bytes=size_t(m)*paso;
            off_t inicio=base+off_t(pos)*paso;
            for(size_t i=0;i<bytes;){
                auto r=::pread(archivo,y+i,bytes-i,inicio+off_t(i));
                if(r<0 && errno==EINTR)continue;
                onda::check(r>0,"Recorte del índice incompleto");
                i+=size_t(r);
            }
            onda::unpack(y,tmp,m,paso);
            if(scales)scales->apply(tmp,pos,m);
            if(compact)compact->apply(tmp,m);
            if(levels)levels->apply(tmp,m);
            return tmp;
        }
#endif
        return tramo(pos,m,tmp);
    }
    const I* tramo(int pos,int m,I* tmp)const{
        if(pcm)return pcm+2*pos;
        onda::unpack(wav+std::size_t(pos)*paso,tmp,m,paso);
        if(scales)scales->apply(tmp,pos,m);
        if(compact)compact->apply(tmp,m);
        if(levels)levels->apply(tmp,m);
        return tmp;
    }
};
struct Muestra {
    int raiz=32,ancho=512,salto=128,muestreo=0,maximos=16;
    bool lateral=true;
};
struct Eco {
    int d=0,votos=0,zonas=0;
};
struct Lista {
    std::array<Eco,32> v{};
    int n=0;
    void agregar(Eco e,int maximo){
        int k=std::min(n,maximo);
        if(k==maximo && e.votos<=v[k-1].votos)return;
        k=std::min(k,maximo-1);
        for(;k>0 && e.votos>v[k-1].votos;k--)v[k]=v[k-1];
        v[k]=e;
        n=std::min(n+1,maximo);
    }
};
struct Indice {
    Lista global;
    std::vector<Lista> local;
    int evidencia=0;
    int total=0;
    int pico()const{return global.n?global.v[0].votos:0;}
};
namespace muestra {
struct Coincidencia {int d,i;};
struct Registro {
    constexpr static int bits=13;
    std::vector<std::array<int,2>> ultimas=std::vector<std::array<int,2>>(4<<bits);
    std::vector<Coincidencia> ecos;
    int minimo=0;
    template<int canal>
    void evento(const I* x,int pos){
        U signos=interno::signo<canal?4:2>(x);
        for(int h=0;h<2;h++){
            U clave=(signos>>(h*interno::ancho))&((1u<<bits)-1);
            if(!clave)continue;
            auto& q=ultimas[((2*canal+h)<<bits)+clave];
            for(int antes:q){
                int d=pos-antes;
                if(antes && d>=minimo && d<=demora_max)ecos.push_back({d,pos});
            }
            q[1]=q[0];q[0]=pos;
        }
    }
    template<bool ambos>
    void leer(const Fuente& f,const Muestra& cfg,int inicio,int n){
        constexpr int guard=interno::margen;
        alignas(64) I buffer[2*(2048+2*guard)];
        auto x=f.recorte(inicio-guard,n+2*guard,buffer)+2*guard;
        for(int p=0;p<n;p+=cfg.salto){
            int m=std::min(cfg.salto,n-p);
            auto indices=interno::maximos<ambos>(x+2*p,m);
            int centro=p+indices[1];
            if(indices[1]>=0)evento<0>(x+2*centro,inicio+centro);
            if constexpr(ambos){
                int lado=p+indices[0];
                if(indices[0]>=0)evento<1>(x+2*lado,inicio+lado);
            }
        }
    }
    void ordenar(Indice& out,int limite){
        std::sort(ecos.begin(),ecos.end(),[](const auto& a,const auto& b){
            return a.d!=b.d?a.d<b.d:a.i<b.i;
        });
        for(std::size_t i=0;i<ecos.size();){
            auto d=ecos[i].d;
            int total=0,zonas=0,anterior=-128,origen=-1,conteo=0;
            auto anotar=[&](){
                if(conteo>=2)out.local[origen].agregar({d,conteo,1},limite);
                conteo=0;
            };
            do{
                int pos=ecos[i].i;
                if(pos-anterior>=128){
                    auto g=pos/grupo;
                    if(g!=origen){
                        anotar();zonas++;origen=g;
                    }
                    total++;conteo++;anterior=pos;
                }
                i++;
            }while(i<ecos.size() && ecos[i].d==d);
            anotar();
            if(total<2)continue;
            out.global.agregar({d,total,zonas},limite);
            out.evidencia+=total-1;
            out.total++;
        }
    }
};
}
// Los residuos 0..r-1 y los múltiplos de r cubren cada diferencia módulo r².
// Permiten observar fragmentos que coinciden a una demora desconocida. El
// solapamiento no garantiza que contengan un pico ni que la música se repita.
inline Indice escuchar(const Fuente& f,const Muestra& cfg={}){
    if(cfg.raiz<4 || cfg.raiz>128 || cfg.salto<64 || cfg.ancho<cfg.salto || cfg.ancho>2048 ||
       cfg.maximos<1 || cfg.maximos>32 || cfg.muestreo<0 || cfg.muestreo>2)
        throw std::invalid_argument("Muestreo inválido de PETAL Espiga");
    Indice out;
    if((!f.pcm && !f.wav) || f.n<f.hz/2)return out;
    out.local.resize((f.n+grupo-1)/grupo);
    muestra::Registro r;
    r.minimo=f.hz/4;
    r.ecos.reserve(std::min(32768,f.n/4096));
    int z=cfg.raiz,b=cfg.ancho;
    int fin=f.n-interno::margen;
    int cuenta=(fin-interno::margen+b-1)/b;
    auto visitar=[&](int i){
        int p=interno::margen+i*b;
        if(p>=fin)return;
        int m=std::min(b,fin-p);
        if(cfg.lateral)r.leer<true>(f,cfg,p,m);
        else r.leer<false>(f,cfg,p,m);
    };
    if(cfg.muestreo==0){
        for(int ciclo=0;ciclo<cuenta;ciclo+=z*z){
            for(int h=0;h<z && ciclo+h<cuenta;h++)visitar(ciclo+h);
            for(int h=z;h<z*z && ciclo+h<cuenta;h+=z)visitar(ciclo+h);
        }
    }else{
        for(int a=0;a<cuenta;a+=z/2){
            auto h=cfg.muestreo==1?int((U(a+1)*2654435761u)>>16)%(z/2):0;
            if(a+h<cuenta)visitar(a+h);
        }
    }
    r.ordenar(out,cfg.maximos);
    return out;
}
}
