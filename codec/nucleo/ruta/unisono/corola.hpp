// Repetición por ventanas más cortas que las de la búsqueda. El escritor
// conserva la referencia original o la reduce a una aparición anterior
// cuando la textura del fondo cambia antes que la melodía.
#pragma once
#include "filtro_lpc.hpp"
#include "mitades.hpp"
namespace petal::ruta::unisono::corola {
inline Link refinar(const I* x,int n,const Link& v,int orden,bool pesos){
    if(!v.k || n<32)return v;
    alignas(64) I residual[memoria::largest];
    auto precio=[&](const Link& t){
        if(!t.k)return filtro_lpc::precio(x,n,orden);
        t.encode(x,residual,n);
        return filtro_lpc::precio(residual,n,orden)+9+8*t.k+14*(t.equal?1:t.k);
    };
    Link mejor=v;
    double costo=precio(v);
    auto ofrecer=[&](const Link& t){
        auto q=precio(t);
        if(q<costo){mejor=t;costo=q;}
    };
    ofrecer(Link{});
    for(int j=0;j<v.k;j++){
        Link simple;
        simple.k=1;simple.delay[0]=v.delay[j];
        simple.gain[0]=memoria::Unit;
        if(v.k!=1 || v.gain[0]!=memoria::Unit)ofrecer(simple);
        if(!pesos)continue;
        auto y=x-v.delay[j];
        double ey=memoria::scalar(y,y,n);
        if(ey<=0.)continue;
        int g=memoria::quant(memoria::scalar(x,y,n)/ey);
        if(!g || g==memoria::Unit || (v.k==1 && v.gain[0]==g))continue;
        simple.gain[0]=g;ofrecer(simple);
    }
    // Tres o más copias superpuestas pueden haber recibido el mismo corte
    // de volumen. Se vuelve a estimar una ganancia común antes de redondear.
    if(pesos && v.k>1){
        v.encode(x,residual,n);
        auto t=v;
        if(mitades::reescalar(x,residual,n,t))ofrecer(t);
    }
    return mejor;
}
inline std::vector<Link> acortar(const Indice& indice,int pos,int n,const Modo& modo,
                                const Referencias& v,int paso,int orden,bool pesos){
    onda::check(paso>=256 && paso<=modo.paso && !(modo.paso%paso),"Paso de Corola inválido");
    std::vector<Link> links(2*((n+paso-1)/paso));
    int cantidad=0;
    for(int p=0,i=0;p<n;p+=paso,i+=2){
        int m=std::min(paso,n-p);
        for(int c=0;c<2;c++){
            const auto& r=v[2*(p/modo.paso)+c];
            if(!r.k)continue;
            auto x=indice.capas[modo.orden-1].y[c].get()+pos+p;
            auto& z=links[i+c];
            z=refinar(x,m,r,orden,pesos);
            cantidad+=bool(z.k);
        }
    }
    if(!cantidad)links.clear();
    return links;
}
}
