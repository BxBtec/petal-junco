// PETAL Onda. Predictor por reflexión con corrección de extremos.
// Se calculan las covarianzas una sola vez. Los órdenes siguientes trabajan
// con productos internos de los errores en vez de recorrer todo el audio.
#pragma once
#include "ans.hpp"
#include <array>
#ifdef __aarch64__
#include <arm_neon.h>
#endif
namespace onda {
constexpr int N=4096,K=96,Q=21;
struct Predictor{
    int n=0;
    int8_t q[K]{};
    I a[K]{};
    bool fixed=false;
};
}
#include "diferencias.hpp"
#include "sondeo.hpp"
namespace onda {
inline I reflection(int q){
    int h=std::abs(q);
    int b=h<80?(32-h%16)<<(Q-5-h/16):(16-h%8)<<(Q-4-5-(h-80)/8);
    I v=(1<<Q)-b;
    return q<0?-v:v;
}
inline int reflect_code(double v){
    double a=std::min(std::abs(v),1.-0x1p-14);
    int e=-1-std::ilogb(1.-a);
    int bins=e<5?16:8;
    int idx=(e<5?16*e:80+8*(e-5))+int(.5+bins*(2.-std::ldexp(1.-a,e+1)));
    return v<0?-std::min(idx,127):std::min(idx,127);
}
// Realimentación en precisión fija. Los productos caben en 53 bits.
inline bool expand(Predictor& p){
    std::fill_n(p.a,K,0);
    for(int k=0;k<p.n;k++){
        int c=reflection(p.q[k]);
        if(!c)continue;
        for(int i=0;i<(k+1)/2;i++){
            I u=p.a[i],v=p.a[k-1-i];
            L x=L(u)-((L(c)*v+(1<<(Q-1)))>>Q);
            L y=L(v)-((L(c)*u+(1<<(Q-1)))>>Q);
            if(x<INT32_MIN || x>INT32_MAX || y<INT32_MIN || y>INT32_MAX)return false;
            p.a[i]=I(x);p.a[k-1-i]=I(y);
        }
        p.a[k]=c;
    }
    return true;
}
inline double dot(const double* a,const double* b,int n){
#if defined(__clang__)
#endif
    double v=0;
    for(int i=0;i<n;i++)v+=a[i]*b[i];
    return v;
}
inline void corr(const double* x,int n,int order,double* R){
#if defined(__clang__)
#endif
    // Cuatro correlaciones comparten el operando de mayor índice.
    for(int j=0;j<order;j+=4){
        double r=0,s=0,t=0,u=0;
        for(int i=0;i<n;i++){
            const double y=x[i];
            r+=y*x[i-j];s+=y*x[i-j-1];t+=y*x[i-j-2];u+=y*x[i-j-3];
        }
        R[j]=r;R[j+1]=s;R[j+2]=t;R[j+3]=u;
    }
    R[order]=dot(x,x-order,n);
}
inline int qcost(int k,int q){
    return k<3?8:1+2*(std::bit_width(1+zig(q))-1);
}
// Para el reintento opcional, se normaliza la envolvente del error. Interpolar
// en ventanas solapadas evita dibujar un salto en cada límite de baldosa.
inline void normalize(double* z,const I* error,int n,int m){
    constexpr int window=128;
    double w[N/window+2];
    int total=0;
    for(int i=0;i<n;i+=window){
        int len=std::min(window,n-i);
        double e=len*.25;
        for(int j=0;j<len;j++)e+=double(error[i+j])*error[i+j];
        w[++total]=128*std::sqrt(len/e);
    }
    w[0]=w[1];w[total+1]=w[total];
    for(int i=-m;i<0;i++)z[i]*=w[1];
    for(int i=0;i<n;i++){
        int j=(i+window/2)/window;
        double t=double((i+window/2)%window)/window;
        z[i]*=w[j]+(w[j+1]-w[j])*(t*t*(3-2*t));
    }
}
inline Predictor fit(const I* x,int n,int order,const I* innovation=nullptr,int estimation=0){
#if defined(__clang__)
#endif
    Predictor p;
    int m=std::min(order,(n/8)&~3);
    if(m<4)return p;
    alignas(64) double tmp[N+K],R[K+4],D0[K+4],E0[K+4],a[K+4]={1},next[K+4];
    double* z=tmp+K;
    if(estimation && !innovation && estimation<=6)sondeo::measure(x,n,m,z,R,estimation);
    else{
        for(int i=-m;i<n;i++)z[i]=x[i];
        if(innovation)normalize(z,innovation,n,m);
        corr(z,n,m,R);
    }
    if(R[0]<1.)return p;
    // Filtro directo f y filtro inverso b desplazado una muestra.
    // D[j]=<f,x(t-j)> y E[j]=<b,x(t-j)> sobre el mismo intervalo.
    double u=R[0],w=R[0]+z[-1]*z[-1]-z[n-1]*z[n-1];
    std::copy_n(R,m+1,D0);
    E0[0]=R[1];
    for(int j=1;j<=m;j++)E0[j]=R[j-1]+z[-1]*z[-j]-z[n-1]*z[n-j];
    const double floor=std::max(.10*n,R[0]*1.e-13);
    double best=.5*n*fijo::log2(u+floor);
    int meta=0;
    for(int k=1;k<=m;k++){
        double v=0;
        for(int j=0;j<k;j++)v+=a[j]*D0[k-j];
        if(!(u>0 && w>0 && std::abs(v)<=1.001*std::sqrt(u*w)))break;
        int q=reflect_code(2.*v/(u+w));
        p.q[k-1]=int8_t(q);
        double c=double(reflection(q))*0x1p-21;
        double u1=u+c*(w*c-2*v),w1=w+c*(u*c-2*v);
        meta+=qcost(k-1,q);
        double score=.5*n*fijo::log2(std::max(0.,u1)+floor)+meta;
        if(score<best){p.n=k;best=score;}
        if(k==m || u1<floor*.001)break;
        // Al desplazar b, se agrega una muestra al comienzo y se quita la
        // última. Las dos correcciones también actualizan los productos E.
        for(int j=1;j<k;j++)next[j]=a[j]-c*a[k-j];
        next[0]=1.;next[k]=-c;
        std::copy_n(next+1,k,a+1);
        double left=0,right=0,e0=0;
        for(int j=0;j<=k;j++){
            left+=a[j]*z[j-k-1];
            right+=a[j]*z[n+j-k-1];
            e0+=a[j]*R[k+1-j];
        }
        for(int j=m;j>=1;--j){
            D0[j]-=c*E0[j];
            E0[j]=E0[j-1]-c*D0[j-1]+left*z[-j]-right*z[n-j];
        }
        D0[0]-=c*E0[0];
        E0[0]=e0;
        u=u1;w=w1+left*left-right*right;
    }
    if(!expand(p))p={};
    return p;
}

template<int R,bool INV>
inline void apply(I* __restrict x,I* __restrict r,int n,const I* __restrict q){
    constexpr D bias=1<<(Q-1);
    int i=0;
#if defined(__aarch64__)
    if constexpr(R>=4){
        I h0=x[-1],h1=x[-2],h2=x[-3],h3=x[-4];
        for(;i+4<=n;i+=4){
            int64x2_t lo=vdupq_n_s64(bias),hi=lo;
            #pragma clang loop unroll(full)
            for(int j=R-1;j>=(INV?4:0);--j){
                int32x4_t v=vld1q_s32(x+i-1-j);
                lo=vmlal_n_s32(lo,vget_low_s32(v),q[j]);
                hi=vmlal_high_n_s32(hi,v,q[j]);
            }
            if constexpr(INV){
                L base[4];vst1q_s64(base,lo);vst1q_s64(base+2,hi);
                #pragma clang loop unroll(full)
                for(int t=0;t<4;t++){
                    D s=D(base[t])+L(q[3])*h3+L(q[2])*h2+L(q[1])*h1+L(q[0])*h0;
                    h3=h2;h2=h1;h1=h0;
                    x[i+t]=h0=I(U(r[i+t])+U(s>>Q));
                }
            }else{
                auto pred=vcombine_s32(vshrn_n_s64(lo,Q),vshrn_n_s64(hi,Q));
                vst1q_s32(r+i,vsubq_s32(vld1q_s32(x+i),pred));
            }
        }
    }
#endif
    for(;i<n;i++){
        D s=bias;
        #pragma GCC unroll 96
        for(int j=0;j<R;j++)s+=L(q[j])*x[i-j-1];
        if constexpr(INV)x[i]=I(U(r[i])+U(s>>Q));
        else r[i]=I(U(x[i])-U(s>>Q));
    }
}
template<bool INV>
inline void predict(I* x,I* r,int n,const Predictor& p){
    if(p.fixed)return differences<INV>(x,r,n,p.n);
    #define PETAL_R(k) case k: apply<k,INV>(x,r,n,p.a);break;
    switch((p.n+3)&~3){
        PETAL_R(0) PETAL_R(4) PETAL_R(8) PETAL_R(12) PETAL_R(16) PETAL_R(20)
        PETAL_R(24) PETAL_R(28) PETAL_R(32) case 36: PETAL_R(40) case 44: PETAL_R(48)
        case 52: PETAL_R(56) case 60: PETAL_R(64)
        case 68: case 72: case 76: PETAL_R(80)
        default: apply<K,INV>(x,r,n,p.a);
    }
    #undef PETAL_R
}
// Entrelazar ambas recurrencias evita procesar los dos canales en serie.
// Las sumas son modulares e independientes de la agrupación del compilador.
template<int R>
inline void pair_kernel(I* __restrict a,I* __restrict b,const I* __restrict r,const I* __restrict t2,
                        int n,const I* __restrict u,const I* __restrict v){
    constexpr D bias=1u<<(Q-1);
    I a0=a[-1],a1=a[-2],a2=a[-3],a3=a[-4];
    I b0=b[-1],b1=b[-2],b2=b[-3],b3=b[-4];
    int i=0;
#if defined(__aarch64__)
    for(;i+4<=n;i+=4){
        auto x0=vdupq_n_s64(bias),x1=x0,y0=x0,y1=x0;
        #pragma clang loop unroll(full)
        for(int j=R-1;j>=4;--j){
            auto x=vld1q_s32(a+i-1-j),y=vld1q_s32(b+i-1-j);
            x0=vmlal_n_s32(x0,vget_low_s32(x),u[j]);
            x1=vmlal_high_n_s32(x1,x,u[j]);
            y0=vmlal_n_s32(y0,vget_low_s32(y),v[j]);
            y1=vmlal_high_n_s32(y1,y,v[j]);
        }
        L x[4],y[4];
        vst1q_s64(x,x0);vst1q_s64(x+2,x1);
        vst1q_s64(y,y0);vst1q_s64(y+2,y1);
        #pragma clang loop unroll(full)
        for(int j=0;j<4;j++){
            D s=D(x[j])+L(u[3])*a3+L(u[2])*a2+L(u[1])*a1+L(u[0])*a0;
            D t=D(y[j])+L(v[3])*b3+L(v[2])*b2+L(v[1])*b1+L(v[0])*b0;
            a3=a2;a2=a1;a1=a0;b3=b2;b2=b1;b1=b0;
            a[i+j]=a0=I(U(r[i+j])+U(s>>Q));
            b[i+j]=b0=I(U(t2[i+j])+U(t>>Q));
        }
    }
#else
    (void)a0;(void)a1;(void)a2;(void)a3;
    (void)b0;(void)b1;(void)b2;(void)b3;
#endif
    for(;i<n;i++){
        D s=bias,t=bias;
        #pragma GCC unroll 32
        for(int j=R-1;j>=0;--j){
            s+=L(u[j])*a[i-j-1];t+=L(v[j])*b[i-j-1];
        }
        a[i]=I(U(r[i])+U(s>>Q));
        b[i]=I(U(t2[i])+U(t>>Q));
    }
}
inline void pair_restore(I* x,I* y,I* r,I* t2,int n,const Predictor& a,const Predictor& b){
    if(a.fixed && b.fixed){
        differences<true>(x,r,n,a.n);differences<true>(y,t2,n,b.n);return;
    }
    #define PETAL_PAIR(k) case k:pair_kernel<k>(x,y,r,t2,n,a.a,b.a);return;
    switch((std::max(a.n,b.n)+3)&~3){
        PETAL_PAIR(4) PETAL_PAIR(8) PETAL_PAIR(12) PETAL_PAIR(16)
        PETAL_PAIR(20) PETAL_PAIR(24) PETAL_PAIR(28) PETAL_PAIR(32)
        case 36: PETAL_PAIR(40) case 44: PETAL_PAIR(48)
        default:predict<true>(x,r,n,a);predict<true>(y,t2,n,b);return;
    }
    #undef PETAL_PAIR
}
inline void pair_restore(I* x,I* y,I* r,int n,const Predictor& a,const Predictor& b){
    pair_restore(x,y,r,r+n,n,a,b);
}
}
