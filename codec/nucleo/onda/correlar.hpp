// Autocorrelaciones del escritor sin NEON: los mismos redondeos que el bucle simple de 32_fractal, varios retardos a la vez.
//
// El bucle original suma un retardo por vez. En escalar cada suma espera a la anterior; en SSE2, el compilador
// armó dos acumuladores de cuatro carriles. Acá cada retardo conserva exactamente su orden de sumas y lo que se
// intercala son retardos distintos, que no dependen entre sí. Por eso el resultado es el mismo bit a bit.
#pragma once
#include "nivel.hpp"
#include <cmath>
namespace onda::rapido {
// a*b+s con el redondeo que ya usaba cada máquina: uno solo donde el procesador tiene FMA, dos donde no.
UNIVERSAL_DENTRO float acumular(float a,float b,float s){
#if defined(__aarch64__) || defined(__arm64__) || defined(__FMA__) || defined(__riscv_flen)
    return __builtin_fmaf(a,b,s);
#else
    return s+a*b;
#endif
}
#if defined(UNIVERSAL_X86) && !defined(PETAL_SIN_SIMD)
template<int L>
UNIVERSAL_DENTRO void grupo(const float* z,const float* p,int n,double* r){
    __m128 v[L],w[L];
    UNIVERSAL_DESPLEGAR
    for(int k=0;k<L;k++)v[k]=w[k]=_mm_setzero_ps();
    for(int i=0;i<n;i+=8){
        const __m128 a=_mm_loadu_ps(z+i),b=_mm_loadu_ps(z+i+4);
        UNIVERSAL_DESPLEGAR
        for(int k=0;k<L;k++){
            v[k]=_mm_add_ps(v[k],_mm_mul_ps(a,_mm_loadu_ps(p+i-k)));
            w[k]=_mm_add_ps(w[k],_mm_mul_ps(b,_mm_loadu_ps(p+i-k+4)));
        }
    }
    UNIVERSAL_DESPLEGAR
    for(int k=0;k<L;k++){
        const __m128 s=_mm_add_ps(w[k],v[k]),t=_mm_add_ps(_mm_unpackhi_ps(s,s),_mm_unpacklo_ps(s,s)); // 2+0 2+0 3+1 3+1
        r[k]=double(_mm_cvtss_f32(_mm_add_ss(_mm_movehl_ps(t,t),t)));
    }
}
inline void correlar(const float* z,int n,int m,double* r){
    int j=0;
    for(;j+5<=m+1;j+=5)grupo<5>(z,z-j,n,r+j);
    switch(m+1-j){case 4:grupo<4>(z,z-j,n,r+j);break;case 3:grupo<3>(z,z-j,n,r+j);break;case 2:grupo<2>(z,z-j,n,r+j);break;case 1:grupo<1>(z,z-j,n,r+j);}
}
#else
// L retardos; la ventana de muestras pasa de una vuelta a la otra sin volver a la memoria. n es múltiplo de cuatro.
template<int L>
UNIVERSAL_FUERA void grupo(const float* z,const float* p,int n,double* r){
    float s[L],h[L+3];
    UNIVERSAL_DESPLEGAR
    for(int k=0;k<L;k++)s[k]=0;
    UNIVERSAL_DESPLEGAR
    for(int k=0;k<L-1;k++)h[k]=p[k-L+1];
    for(int i=0;i<n;i+=4){
        UNIVERSAL_DESPLEGAR
        for(int u=0;u<4;u++){
            const float a=z[i+u];h[L-1+u]=p[i+u];
            UNIVERSAL_DESPLEGAR
            for(int k=0;k<L;k++)s[k]=acumular(a,h[L-1+u-k],s[k]);
        }
        UNIVERSAL_DESPLEGAR
        for(int k=0;k<L-1;k++)h[k]=h[k+4];
    }
    UNIVERSAL_DESPLEGAR
    for(int k=0;k<L;k++)r[k]=double(s[k]);
}
#ifndef RAPIDO_L
#define RAPIDO_L 12
#endif
inline void correlar(const float* z,int n,int m,double* r){
    int j=0;const int t=m+1;
    for(;t-j>=RAPIDO_L && t-j!=RAPIDO_L+1;j+=RAPIDO_L)grupo<RAPIDO_L>(z,z-j,n,r+j);
    if(t-j==RAPIDO_L+1){grupo<RAPIDO_L+1>(z,z-j,n,r+j);return;}
    for(;t-j>=4;j+=4)grupo<4>(z,z-j,n,r+j);
    for(;j<t;j++)grupo<1>(z,z-j,n,r+j);
}
#endif
}
