// El mismo AR(2) de referencia, con J recorridos independientes entrelazados.
// La última fracción de grupo siempre sigue la vía escalar.
#pragma once
#include "adaptar.hpp"
namespace petal::economico {
struct Hist {
    L xx=0,x1=0,x2=0;
    I q1=0,q2=0,u=0,v=0;
    template<int W,int F,int G>
    inline void medir(const I* x){
        L s=0,t=0,r=0;
        for(int j=0;j<W;j++){
            I a=escala(x[j]);
            s+=L(a)*a;t+=L(a)*escala(x[j-1]);r+=L(a)*escala(x[j-2]);
        }
        xx+=s-(xx>>F);x1+=t-(x1>>F);x2+=r-(x2>>F);
        u=x[W-1];v=x[W-2];
        ajustar<2,G>(xx,x1,x2,q1,q2);
    }
};
template<int J,int W=32,int F=2,int G=128>
void leer_ar(I* x){
    static_assert(4096%W==0);
    Hist h[J]{};
    // Al comienzo de cada bloque la historia previa consta de dos ceros.
    for(int j=0;j<J;j++){
        I inicio[W+2]{};
        std::copy_n(x+4096*j,W,inicio+2);
        h[j].template medir<W,F,G>(inicio+2);
    }
    for(int i=W;i<4096;i+=W){
        I u[J],v[J];
        #pragma GCC unroll 8
        for(int j=0;j<J;j++){u[j]=h[j].u;v[j]=h[j].v;}
        for(int k=0;k<W;k++){
            #pragma GCC unroll 8
            for(int j=0;j<J;j++){
                I& p=x[4096*j+i+k];
                I a=sumar<true>(p,L(h[j].q1)*u[j]+L(h[j].q2)*v[j]);
                p=a;v[j]=u[j];u[j]=a;
            }
        }
        for(int j=0;j<J;j++)h[j].template medir<W,F,G>(x+4096*j+i);
    }
}
template<bool Inv,int J,int W=32,int F=2,int G=128>
inline void paralelo(I* x,int n){
    static_assert(J%2==0);
    int i=0;
    if constexpr(Inv){
        for(;i+4096*J/2<=n;i+=4096*J/2)leer_ar<J,W,F,G>(x+2*i);
    }
    for(;i<n;i+=4096){
        int m=std::min(n-i,4096);
        ar<Inv,2,W,F,G>(x+2*i,m);
        ar<Inv,2,W,F,G>(x+2*i+m,m);
    }
}
}
