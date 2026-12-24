// Evalúa por adelantado los términos de cada fila que sólo dependen
// de las cuatro muestras anteriores. El triángulo restante es causal.
#pragma once
#include "../../onda/lpc.hpp"
namespace petal::ruta::silbo::lectura {
using namespace onda;
template<int R,int M>
PORTATIL_FUERA void triangular(I* __restrict a,I* __restrict b,const I* __restrict r,
                                const I* __restrict t,int n,const I* __restrict u,const I* __restrict v){
    if constexpr(!M)return pair_kernel<R>(a,b,r,t,n,u,v);
    constexpr D sesgo=1u<<(Q-1);
    int i=0;
#if defined(__aarch64__)
    constexpr bool matriz=M>=3;
    constexpr int residuos=M%3;
    I a0=a[-1],a1=a[-2],a2=a[-3],a3=a[-4];
    I b0=b[-1],b1=b[-2],b2=b[-3],b3=b[-4];
    for(;i+4<=n;i+=4){
        auto x0=vdupq_n_s64(sesgo),x1=x0,y0=x0,y1=x0;
        if constexpr(residuos==2){
            x0=vorrq_s64(x0,vshll_n_s32(vld1_s32(r+i),Q));
            x1=vorrq_s64(x1,vshll_n_s32(vld1_s32(r+i+2),Q));
            y0=vorrq_s64(y0,vshll_n_s32(vld1_s32(t+i),Q));
            y1=vorrq_s64(y1,vshll_n_s32(vld1_s32(t+i+2),Q));
        }
        #pragma clang loop unroll(full)
        for(int j=R-1;j>=(matriz?3:4);--j){
            auto x=vld1q_s32(a+i-j-1),y=vld1q_s32(b+i-j-1);
            x0=vmlal_n_s32(x0,vget_low_s32(x),u[j]);
            x1=vmlal_high_n_s32(x1,x,u[j]);
            y0=vmlal_n_s32(y0,vget_low_s32(y),v[j]);
            y1=vmlal_high_n_s32(y1,y,v[j]);
        }
        if constexpr(matriz){
            auto ax=vld1q_s32(a+i-4),by=vld1q_s32(b+i-4);
            auto ap=vextq_s32(ax,vdupq_n_s32(0),1),bp=vextq_s32(by,vdupq_n_s32(0),1);
            x0=vmlal_n_s32(x0,vget_low_s32(ap),u[2]);
            x1=vmlal_high_n_s32(x1,ap,u[2]);
            y0=vmlal_n_s32(y0,vget_low_s32(bp),v[2]);
            y1=vmlal_high_n_s32(y1,bp,v[2]);
            x0=vmlal_high_n_s32(x0,ax,u[1]);
            y0=vmlal_high_n_s32(y0,by,v[1]);
        }
        L x[4],y[4];
        vst1q_s64(x,x0);vst1q_s64(x+2,x1);
        vst1q_s64(y,y0);vst1q_s64(y+2,y1);
        #pragma clang loop unroll(full)
        for(int j=0;j<4;j++){
            D p=x[j],q=y[j];
            if constexpr(residuos==1){p+=D(U(r[i+j]))<<Q;q+=D(U(t[i+j]))<<Q;}
            if(!matriz){p+=L(u[3])*a3;q+=L(v[3])*b3;}
            if(!matriz || j>=3){p+=L(u[2])*a2;q+=L(v[2])*b2;}
            if(!matriz || j>=2){p+=L(u[1])*a1;q+=L(v[1])*b1;}
            p+=L(u[0])*a0;q+=L(v[0])*b0;
            a3=a2;a2=a1;a1=a0;b3=b2;b2=b1;b1=b0;
            if constexpr(residuos==0){
                a[i+j]=a0=I(U(r[i+j])+U(p>>Q));b[i+j]=b0=I(U(t[i+j])+U(q>>Q));
            }else{
                a[i+j]=a0=I(p>>Q);b[i+j]=b0=I(q>>Q);
            }
        }
    }
#endif
    for(;i<n;i++){
        D p=sesgo,q=sesgo;
        for(int j=R-1;j>=0;j--){p+=L(u[j])*a[i-j-1];q+=L(v[j])*b[i-j-1];}
        a[i]=I(U(r[i])+U(p>>Q));b[i]=I(U(t[i])+U(q>>Q));
    }
}
inline void restaurar(I* a,I* b,I* r,int n,const Predictor& u,const Predictor& v){
    if(!u.fixed && !v.fixed){
        switch((std::max(u.n,v.n)+3)&~3){
            case 4:return triangular<4,2>(a,b,r,r+n,n,u.a,v.a);
            case 8:return triangular<8,2>(a,b,r,r+n,n,u.a,v.a);
            case 12:return triangular<12,2>(a,b,r,r+n,n,u.a,v.a);
            case 16:return triangular<16,5>(a,b,r,r+n,n,u.a,v.a);
            case 20:return triangular<20,5>(a,b,r,r+n,n,u.a,v.a);
        }
    }
    pair_restore(a,b,r,n,u,v);
}
}
