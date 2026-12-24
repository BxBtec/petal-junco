// Estimación de cambio de tamaño sobre una muestra pequeña de la salida.
// Compara magnitudes de primer, segundo y cuarto orden en ambos canales.
#pragma once
#include "huellas.hpp"
#include <array>
#include <cmath>

namespace petal::ruta::interno {
using Indicios=std::array<float,12>;
template<int c>
inline void magnitudes(const I* x,int m,std::int64_t* r){
    constexpr int sign=c?-1:1;
    std::int64_t s0=0,s1=0,s2=0,s4=0;
    for(int i=0;i<m;i++){
        int p=2*i;
        int a=x[p]+sign*x[p+1],b=x[p-2]+sign*x[p-1],cc=x[p-4]+sign*x[p-3];
        int d=x[p-6]+sign*x[p-5],e=x[p-8]+sign*x[p-7];
        s0+=std::abs(a);s1+=std::abs(a-b);s2+=std::abs(a-2*b+cc);
        s4+=std::abs(a+e-4*(b+d)+6*cc);
    }
    r[0]+=s0;r[1]+=s1;r[2]+=s2;r[3]+=s4;
}
template<int porciones=2,int ancho=32>
inline Indicios indicios(const I* x,const I* y,int n){
    Indicios out{};
    for(int base=0;base<n;base+=1024){
        int m=std::min(1024,n-base);
        if(m<4+ancho)continue;
        std::int64_t a[8]{},b[8]{};
        for(int j=0;j<porciones;j++){
            int i=base+4+(m-4-ancho)*(2*j+1)/(2*porciones);
            magnitudes<0>(x+2*i,ancho,a);magnitudes<1>(x+2*i,ancho,a+4);
            magnitudes<0>(y+2*i,ancho,b);magnitudes<1>(y+2*i,ancho,b+4);
        }
        for(int c:{0,4}){
            float pred[4];
            for(int k=0;k<4;k++){
                float u=float(a[c+k]),v=float(b[c+k]);
                float gain=u==v?0.f:fijo::log2((u+ancho)/(v+ancho))*m*(1.f/8.f);
                out[k]+=gain;pred[k]=gain;
                out[4+k]+=std::min(0.f,gain);
            }
            out[8]+=std::min(pred[2],pred[3]);
            out[9]+=std::max(pred[2],pred[3]);
            out[10]+=fijo::log2((float(a[c+3])+ancho)/(float(a[c+1])+ancho))*m;
            out[11]+=fijo::log2((float(a[c+3])+ancho)/(float(a[c])+ancho))*m;
        }
    }
    return out;
}
}
