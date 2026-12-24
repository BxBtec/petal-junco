// El mismo pivote se cruza con cada candidato de la lista de demoras.
// Se convierte a float una sola vez y se especializa el tramo de 128
// muestras. Una demora ya eliminada de la lista nunca vuelve a entrar
// porque la menor puntuación del conjunto retenido es no decreciente.
#pragma once
#include "../../onda/afinidad.hpp"
#if defined(IGUAL_CON_NEON)
#include <arm_neon.h>
#endif

namespace petal::ruta::prisma {
using namespace onda;
constexpr int paso=music::affinity::stride;
static_assert(paso==128);
#if defined(IGUAL_CON_NEON)
inline float combinar(const float32x4_t* t){
    return vaddvq_f32(vaddq_f32(t[3],vaddq_f32(t[2],vaddq_f32(t[1],t[0]))));
}
template<bool norm>
inline std::pair<float,float> cuatro(const float* a,const I* b){
    float32x4_t v[4]{},u[4]{};
    for(int i=0;i<paso;i+=16)for(int k=0;k<4;k++){
        auto p=vld1q_f32(a+i+4*k);
        auto q=vcvtq_f32_s32(vld1q_s32(b+i+4*k));
        if constexpr(norm)v[k]=vfmaq_f32(v[k],q,q);
        u[k]=vfmaq_f32(u[k],p,q);
    }
    return {norm?combinar(v):0.f,combinar(u)};
}
#endif
template<int grupos>
inline double interno(const float* a,const I* b){
#if defined(__clang__)
#endif
#if defined(IGUAL_CON_NEON)
    if constexpr(grupos==16)return cuatro<false>(a,b).second;
#endif
    float z[paso];for(int j=0;j<paso;j++)z[j]=float(b[j]);
    return double(fijo::producto(a,z,paso));
}
template<int grupos>
inline std::pair<float,float> doble(const float* a,const I* b){
#if defined(__clang__)
#endif
#if defined(IGUAL_CON_NEON)
    if constexpr(grupos==16)return cuatro<true>(a,b);
#endif
    float z[paso];for(int j=0;j<paso;j++)z[j]=float(b[j]);
    return {fijo::producto(z,z,paso),fijo::producto(a,z,paso)};
}
template<int K,int J>
struct Producto {
    const music::affinity::Product<2>& prod;
    alignas(64) mutable float ventana[memoria::largest];
    mutable int previo=-1;
    explicit Producto(const music::affinity::Product<2>& p):prod(p){}
    void elegir(int d)const{
        if(previo==d)return;
        const I* z=prod.x-d;for(int i=0;i<prod.n;i++)ventana[i]=float(z[i]);
        previo=d;
    }
    double operator()(int d,int e)const{
        if constexpr(K==0)return prod(d,e);
        else{
            elegir(d);
            double total=0;
            auto b=prod.x-e;
            for(int j=0;j<prod.n;j+=paso)
                total+=prod.weights[j/paso]*interno<K>(ventana+j,b+j);
            return total;
        }
    }
    std::pair<double,double> scores(int d)const{
        if constexpr(J==0)return prod.scores(d);
        else{
#if defined(__clang__)
#endif
            elegir(0);
            double aa=0,ax=0;
            auto b=prod.x-d;
            for(int j=0;j<prod.n;j+=paso){
                auto [v,u]=doble<J>(ventana+j,b+j);
                aa+=v*prod.weights[j/paso];ax+=u*prod.weights[j/paso];
            }
            return {aa,ax};
        }
    }
};
template<int K,int J,int C=40,int R=4>
inline memoria::Link buscar(onda::Fuente x,int pos,int n,const std::vector<int>& lags,
                            int hz,const memoria::Config& cfg){
    static_assert(R>0 && R<16);
    if(n<64 || !pos)return {};
    if(n%paso || n>memoria::largest || !std::is_sorted(lags.begin(),lags.end()))
        return music::affinity::select<2,C>(x,pos,n,lags,hz,cfg,R);
    music::affinity::Product<2> base(x,n);
    Producto<K,J> prod{base};
    double energia=base(0,0);
    if(!energia)return {};
    memoria::Proposals<C> pool;
    auto probar=[&](int d){
        if(d<=0 || d>memoria::MaxDelay || d>pos || d<cfg.seconds*hz)return;
        auto [v,u]=prod.scores(d);
        if(u*u*n>3*energia*v)pool.add(d,v,u);
    };
    for(int d:lags){if(d>pos)break;probar(d);}
    if(!pool.n || pool.score[0]*n<energia*17)return {};
    int top[5]{};
    int limite=std::min(pool.n,5);
    std::copy_n(pool.d,limite,top);
    for(int i=0;i<limite;i++){
        int anterior=top[i]-R,siguiente=top[i]+R;
        auto p=std::lower_bound(lags.begin(),lags.end(),anterior);
        unsigned vistos=0;
        for(;p!=lags.end() && *p<=siguiente;p++)vistos|=1u<<(*p-anterior);
        for(int j=0;j<i;j++){
            int a=std::max(anterior,top[j]-R),b=std::min(siguiente,top[j]+R);
            if(a<=b)vistos|=((1u<<(b-a+1))-1)<<(a-anterior);
        }
        for(int r=1;r<=R;r++){
            if(!(vistos&(1u<<(R-r))))probar(top[i]-r);
            if(!(vistos&(1u<<(R+r))))probar(top[i]+r);
        }
    }
    return memoria::choose_by(x,n,pool,energia,1,cfg,prod);
}
}
