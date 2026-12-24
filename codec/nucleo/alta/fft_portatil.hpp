// Una etapa de la FFT en C++ para los equipos sin vDSP. Dentro de una
// etapa cada mariposa usa posiciones disjuntas. Las operaciones de cada
// par y el orden de las etapas conservan la versión de referencia.
#pragma once
#include <algorithm>
#include <array>
#include <complex>

namespace petal::fft_portatil {
template<int tam=2048,class Giro>
inline void etapa(std::complex<float>* z,int n,int k,Giro giro){
    static_assert(tam>0);
    if(n<=4096 || k<16){
        for(int j=0;j<k;j++){
            auto w=giro(j);
            for(int i=j;i<n;i+=2*k){
                auto a=z[i],b=z[i+k]*w;
                z[i]=a+b;z[i+k]=a-b;
            }
        }
        return;
    }
    alignas(64) std::array<std::complex<float>,tam> giros;
    for(int primero=0;primero<k;primero+=tam){
        int m=std::min(tam,k-primero);
        for(int j=0;j<m;j++)giros[j]=giro(primero+j);
        for(int base=primero;base<n;base+=2*k){
            for(int j=0;j<m;j++){
                int i=base+j;
                auto a=z[i],b=giros[j]*z[i+k];
                z[i]=a+b;z[i+k]=a-b;
            }
        }
    }
}
}
