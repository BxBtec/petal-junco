// El LPC directo no necesita esperar las muestras reconstruidas. Se
// pueden calcular varias salidas independientes en una misma pasada.
#pragma once
#include "../../onda/lpc.hpp"
namespace petal::ruta::silbo::emision {
using namespace onda;
template<int R,int J,int S=1>
PORTATIL_FUERA void directa(I* __restrict x,I* __restrict r,int n,const I* __restrict q){
    if constexpr(J==0)return apply<R,false>(x,r,n,q);
    else{
        constexpr D sesgo=1u<<(Q-1);
        int i=0;
#ifdef __aarch64__
        for(;i+4*J<=n;i+=4*J){
            int64x2_t a[J][S]{},b[J][S]{};
            #pragma clang loop unroll(full)
            for(int u=0;u<J;u++)a[u][0]=b[u][0]=vdupq_n_s64(sesgo);
            #pragma clang loop unroll(full)
            for(int j=R-1;j>=0;j--){
                #pragma clang loop unroll(full)
                for(int u=0;u<J;u++){
                    auto v=vld1q_s32(x+i+4*u-1-j);
                    a[u][j%S]=vmlal_n_s32(a[u][j%S],vget_low_s32(v),q[j]);
                    b[u][j%S]=vmlal_high_n_s32(b[u][j%S],v,q[j]);
                }
            }
            #pragma clang loop unroll(full)
            for(int u=0;u<J;u++){
                auto p=a[u][0],s=b[u][0];
                for(int j=1;j<S;j++){p=vaddq_s64(p,a[u][j]);s=vaddq_s64(s,b[u][j]);}
                auto z=vcombine_s32(vshrn_n_s64(p,Q),vshrn_n_s64(s,Q));
                vst1q_s32(r+i+4*u,vsubq_s32(vld1q_s32(x+i+4*u),z));
            }
        }
#endif
        if(i<n)apply<R,false>(x+i,r+i,n-i,q);
    }
}
inline void predecir(I* x,I* r,int n,const Predictor& p){
    if(!p.fixed){
        switch((p.n+3)&~3){
            case 4:return directa<4,2,4>(x,r,n,p.a);
            case 8:return directa<8,4,2>(x,r,n,p.a);
            case 12:return directa<12,4,2>(x,r,n,p.a);
            case 16:return directa<16,4,2>(x,r,n,p.a);
            case 20:return directa<20,4,2>(x,r,n,p.a);
            case 24:return directa<24,4,2>(x,r,n,p.a);
            case 28:return directa<28,4,2>(x,r,n,p.a);
            case 32:return directa<32,4,2>(x,r,n,p.a);
            case 36:case 40:return directa<40,4,2>(x,r,n,p.a);
            case 44:case 48:return directa<48,4,2>(x,r,n,p.a);
        }
    }
    predict<false>(x,r,n,p);
}
}
