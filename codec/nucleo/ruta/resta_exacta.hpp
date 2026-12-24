// Residuo del escritor con centro exacto. El PCM original intercalado ya
// contiene ambos canales, por lo que se puede leer toda la demora de una
// vez incluso cuando es menor que el tramo que se está codificando.
#pragma once
#include "../molde/par.hpp"
#include "../onda/cita.hpp"
#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstring>
#include <type_traits>
#if defined(__aarch64__) && !defined(PETAL_RESTA_PORTABLE)
#include <arm_neon.h>
#endif

namespace petal::ruta::resta {
using onda::I;
using onda::U;
using onda::L;
using memoria::Link;
namespace interno {
static_assert(memoria::P==5 && memoria::Unit==2048);
inline constexpr int tramo=1024;
template<class T> inline I reducir(U x){
    if constexpr(std::is_same_v<T,U>)return I(std::int16_t(x));
    return I(x<<8)>>8;
}
template<bool lateral,int K,class T>
inline void producto(const I* const* x,int desde,T* __restrict y,int n,const Link& v){
    if constexpr(K==0){std::fill_n(y,n,T(0));return;}
    const I* p[K?K:1];
    int g[K?K:1];
    int total=0;
    for(int j=0;j<K;j++){
        p[j]=x[j]+2*desde;
        g[j]=v.delta(j);
        total+=g[j];
    }
    const int den=std::abs(total);
    bool normalizar=den!=2048 && std::abs(den-2048)<=4;
    if constexpr(K==1){
        if(normalizar)g[0]=total<0?-2048:2048;
        normalizar=false;
    }
    if constexpr(std::is_same_v<T,U>){
        if(normalizar){
            alignas(64) L temp[tramo];
            producto<lateral,K,L>(x,desde,temp,n,v);
            for(int i=0;i<n;i++)y[i]=U(temp[i]);
            return;
        }
    }
    int i=0;
#if defined(__aarch64__) && !defined(PETAL_RESTA_PORTABLE)
    for(;i+4<=n;i+=4){
        int32x4_t suma=vdupq_n_s32(0);
        int64x2_t a=vdupq_n_s64(0),b=a;
        #pragma clang loop unroll(full)
        for(int j=0;j<K;j++){
            auto z=vld2q_s32(p[j]+2*i);
            auto u=lateral?vsubq_s32(z.val[0],z.val[1]):vaddq_s32(z.val[0],z.val[1]);
            if constexpr(std::is_same_v<T,U>)suma=vmlaq_n_s32(suma,u,g[j]);
            else{
                a=vmlal_n_s32(a,vget_low_s32(u),g[j]);
                b=vmlal_high_n_s32(b,u,g[j]);
            }
        }
        if constexpr(std::is_same_v<T,U>)vst1q_u32(y+i,vreinterpretq_u32_s32(suma));
        else {vst1q_s64(y+i,a);vst1q_s64(y+i+2,b);}
    }
#endif
    for(;i<n;i++){
        T s=0;
        for(int j=0;j<K;j++){
            auto u=p[j]+2*i;
            I q=lateral?u[0]-u[1]:u[0]+u[1];
            s+=T(q)*T(g[j]);
        }
        y[i]=s;
    }
    if constexpr(std::is_same_v<T,L>){
        if(normalizar)for(int j=0;j<n;j++)y[j]=y[j]*2048/den;
    }
}
template<bool lado,class T> inline void canal(const I* const* x,int desde,T* y,int n,const Link& v){
    switch(v.k){
        case 0:return producto<lado,0>(x,desde,y,n,v);
        case 1:return producto<lado,1>(x,desde,y,n,v);
        case 2:return producto<lado,2>(x,desde,y,n,v);
        case 3:return producto<lado,3>(x,desde,y,n,v);
        case 4:return producto<lado,4>(x,desde,y,n,v);
        case 5:return producto<lado,5>(x,desde,y,n,v);
    }
}
template<class T>
inline void aplicar(const I* x,I* __restrict y,int pos,int n,const Link* refs,const Link* previo,int cruce,onda::Cita* cita){
    auto dato=[&](int j,int c){
        auto z=cita?cita->ver(j,1):x+2*(j-pos);
        I a=z[0],b=z[1];
        return c?a-b:(a+b)>>1;
    };
    const int inicio=std::min(n,cruce);
    for(int i=0;i<inicio;i++){
        auto [a,b]=onda::molde::blend(refs,previo,pos+i,i,cruce,dato);
        y[2*i]=reducir<T>(U(x[2*i])-a);
        y[2*i+1]=reducir<T>(U(x[2*i+1])-b);
    }
    if(!refs[0].k && !refs[1].k){
        std::memcpy(y+2*inicio,x+2*inicio,8*(n-inicio));return;
    }
    alignas(64) T a[tramo],b[tramo];
    const I* origen[2][memoria::P]{};
    for(int c=0;c<2;c++)for(int k=0;k<refs[c].k;k++)origen[c][k]=cita?cita->ver(pos-refs[c].delay[k],n):x-2*refs[c].delay[k];
    for(int j=inicio;j<n;j+=tramo){
        int m=std::min(tramo,n-j);
        canal<false>(origen[0],j,a,m,refs[0]);
        canal<true>(origen[1],j,b,m,refs[1]);
        for(int i=0;i<m;i++){
            T z=a[i]+2048;
            int k=2*(i+j);
            y[k]=reducir<T>(U(x[k])-U((z+b[i])>>12));
            y[k+1]=reducir<T>(U(x[k+1])-U((z-b[i])>>12));
        }
    }
}
}
// x apunta al inicio del tramo y tiene pos pares PCM anteriores válidos.
// destino requiere 2*n enteros y no debe superponerse con la entrada.
// El ancho del residuo puede ser 6 aunque la fuente sea PCM16.
inline bool restar(const I* x,I* destino,int pos,int n,U ancho,const Link* refs,
                   const Link* anterior=nullptr,int cruce=0,onda::Cita* cita=nullptr){
    if(!x || !destino || !refs || pos<0 || n<1 || n>memoria::largest || pos>INT32_MAX-n ||
       (ancho!=4 && ancho!=6) || cruce<0 || cruce>256 ||
       (cruce && (!anterior || !std::has_single_bit(U(cruce)))))return false;
    int lejos=0;
    for(int k=0;k<=(cruce>0);k++){
        auto v=k?anterior:refs;
        for(int c=0;c<2;c++){
            if(v[c].k<0 || v[c].k>memoria::P || (v[c].equal && v[c].k<2))return false;
            for(int j=0;j<v[c].k;j++){
                int d=v[c].delay[j],g=v[c].delta(j);
                if(d<1 || d>pos || d>memoria::MaxDelay || g< -8191 || g>8191)return false;
                lejos=std::max(lejos,d);
            }
        }
    }
    if(!cita && reinterpret_cast<std::uintptr_t>(destino)<reinterpret_cast<std::uintptr_t>(x+2*n) &&
       reinterpret_cast<std::uintptr_t>(x-2*lejos)<reinterpret_cast<std::uintptr_t>(destino+2*n))return false;
    if(ancho==4)interno::aplicar<U>(x,destino,pos,n,refs,anterior,cruce,cita);
    else interno::aplicar<L>(x,destino,pos,n,refs,anterior,cruce,cita);
    return true;
}
}
