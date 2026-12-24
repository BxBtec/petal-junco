// ¿Izquierda/derecha o centro/diferencia? Bits por par que separan a las dos bases, estimados con la
// energía de las segundas diferencias en ventanas de 512. Positivo: conviene centro/diferencia.
#pragma once
#include "bloque.hpp"
namespace onda::lados {
inline float ventaja(const I* x,int n){
#if defined(__clang__)
#endif
    constexpr int V=512;double s=0;int c=0;
    for(int b=V;b+V<=n;b+=V){
        float l=1,r=1,m=1,d=1;
        const I* p=x+2*b;
        for(int i=0;i<V;i++){
            const float a=float(p[2*i]-2*p[2*i-2]+p[2*i-4]),z=float(p[2*i+1]-2*p[2*i-1]+p[2*i-3]);
            l+=a*a;r+=z*z;m+=.25f*(a+z)*(a+z);d+=(a-z)*(a-z);
        }
        s+=.5*fijo::log2(double(l)*r/(double(m)*d));c++;
    }
    return c?float(s/c):0;
}
}
