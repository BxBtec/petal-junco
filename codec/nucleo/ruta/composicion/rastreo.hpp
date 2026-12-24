// Dos resoluciones para descubrir el segundo período una vez aislado el
// primero. La criba inicial lee dos sectores breves por retardo. Luego se
// comprueban distintas zonas y los desplazamientos de una muestra.
#pragma once
#include "enlace.hpp"

namespace petal::ruta::composicion {
struct Ensayo {
    alignas(64) float error[8*32]{};
    int comienzo[8]{};
    float potencia=0,anterior=0;
    template<int largo>
    void preparar(onda::Fuente x,int n,int p,int a,int partes,const Link& base,bool contraste){
#if defined(__clang__)
#endif
        potencia=anterior=0;
        for(int j=0;j<partes;j++){
            int i=(n-largo)*(2*j+1)/(2*partes);
            comienzo[j]=i;
            const I* lejos=(x+i).corto(p);
            for(int t=0;t<largo;t++){
                float u=float(x[i+t])-a*float(lejos[t]);
                potencia+=u*u;
                error[largo*j+t]=u;
            }
            if(contraste){
                float e[largo];
                for(int t=0;t<largo;t++)e[t]=float(x[i+t]);
                for(int k=0;k<base.k;k++){
                    float g=float(base.delta(k))/2048;
                    auto y=(x+i).corto(base.delay[k]);
                    for(int t=0;t<largo;t++)e[t]-=g*float(y[t]);
                }
                for(int t=0;t<largo;t++)anterior+=e[t]*e[t];
            }
        }
    }
    template<int largo>
    float medir(onda::Fuente x,int q,int d,int a,int partes,int& b)const{
#if defined(__clang__)
#endif
        float yy=0,yx=0;
        for(int j=0;j<partes;j++){
            auto v=error+j*largo;
            auto w=(x+comienzo[j]).corto(q);
            auto z=(x+comienzo[j]).corto(d);
            for(int k=0;k<largo;k++){
                float u=float(w[k])-a*float(z[k]);
                yy+=u*u;yx+=u*v[k];
            }
        }
        b=yx<0?-1:1;
        return yy>0?float(double(yx)*yx/(double(potencia)*yy)):0;
    }
};
inline Hallazgos rastrear(onda::Fuente x,int pos,int n,const std::vector<int>& lags,int hz,
                          const memoria::Config& cfg,const Link& base,const Modo& modo,Cuenta& c){
    Hallazgos elegidos;
    int usados=0,maximo=std::min(pos,memoria::MaxDelay);
    int minimo=std::max(8,cfg.seconds*hz);
    for(int j=0;j<base.k && usados<modo.anclas;j++){
        int p=base.delay[j];
        if(p<minimo || std::abs(base.delta(j))<64)continue;
        bool cerca=false;
        for(int k=0;k<j;k++)cerca|=std::abs(p-base.delay[k])<16;
        if(cerca)continue;
        int a=base.delta(j)>0?1:-1;
        Ensayo corta,larga;
        corta.preparar<16>(x,n,p,a,modo.filtro,base,false);
        if(!corta.potencia)continue;
        larga.preparar<32>(x,n,p,a,modo.recortes,base,modo.ruido>0);
        if(!larga.potencia)continue;
        if(modo.ruido && larga.anterior<1.f)continue;
        c.anclas++;usados++;
        Hallazgos lista;
        auto preseleccionar=[&](int q,int d,int tipo){
            if(q<minimo || d>maximo || std::abs(q-p)<8)return;
            c.sondeos++;
            int b;
            float r=corta.medir<16>(x,q,d,a,modo.filtro,b);
            if(r>.025f)lista.agregar({p,q,d,a,b,tipo,r},modo.previos);
        };
        if(modo.oculto)for(int q:lags){
            if(q>maximo)break;
            preseleccionar(q,p+q,3);
            if(q>p)preseleccionar(q-p,q,3);
        }
        auto confirmar=[&](int q,int d,int tipo){
            if(q<minimo || d<minimo || q>maximo || d>maximo || std::abs(p-q)<8)return;
            int b;
            float r=larga.medir<32>(x,q,d,a,modo.recortes,b);
            if(r<modo.minimo)return;
            if(modo.ruido && (1-r)*larga.potencia>modo.ruido*larga.anterior)return;
            elegidos.agregar({p,q,d,a,b,tipo,r},modo.cantidad);
        };
        auto probar=[&](int q,int d,int tipo){
            confirmar(q,d,tipo);
            for(int i=1;i<=modo.vecinos;i++)for(int k:{-i,i}){
                confirmar(q,d+k,tipo);
                confirmar(q+k,d,tipo);
                if(modo.errante)confirmar(q+k,d+k,tipo);
            }
        };
        for(int k=0;k<base.k;k++){
            int q=base.delay[k];
            if(std::abs(q-p)<8)continue;
            if(modo.suma)probar(q,p+q,1);
            if(modo.diferencia && q>p)probar(q-p,q,2);
        }
        for(int k=0;k<lista.n;k++){
            auto& y=lista.v[k];
            probar(y.q,y.d,y.tipo);
        }
    }
    return elegidos;
}
inline Link ampliar(onda::Fuente x,int pos,int n,const std::vector<int>& lags,int hz,
                    const memoria::Config& cfg,const Link& base,const Modo& modo,Cuenta& c){
    if(!modo.filtro)return agregar(x,pos,n,lags,hz,cfg,base,modo,c);
    if(n<256 || !base.k || pos<16)return base;
    c.intentos++;
    auto q=rastrear(x,pos,n,lags,hz,cfg,base,modo,c);
    return escoger(x,n,cfg,base,modo,c,q);
}
}
