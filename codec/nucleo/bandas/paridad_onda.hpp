// PETAL Bandas. Base estéreo reversible S=L-R, T=L+R.
// Incluir desde grupos.hpp. La entrada a la base es L/R después del lifting.
// Se usa una misma base durante todo el grupo y se conserva el historial de Block.
#pragma once
#include "../onda/cruce.hpp"
#include "../onda/temporal.hpp"

namespace petal_bandas {
namespace mitad {
using namespace onda;
static_assert(K==96 && Q==21 && tiempo::minlen*8==N);

inline I reconstruir(D sum,I side,I residual){
    U piso=U(sum>>Q);
    // De los dos enteros vecinos, elegir el de igual paridad que S.
    U pred=piso+((piso^U(side))&1);
    return I(pred+U(residual)*2);
}
inline I innovacion(D sum,I side,I twice){
    D bias=D(1-(U(side)&1))<<Q;
    return I(U(twice>>1)-U((sum+bias)>>(Q+1)));
}

template<int R,bool INV>
inline void kernel(I* __restrict twice,const I* __restrict side,I* __restrict r,
                   int n,const I* __restrict q){
    int i=0;
#if defined(__aarch64__)
    if constexpr(R>=4){
        I h0=twice[-1],h1=twice[-2],h2=twice[-3],h3=twice[-4];
        for(;i+4<=n;i+=4){
            int64x2_t lo=vdupq_n_s64(0),hi=lo;
            if constexpr(!INV){
                auto even=vbicq_s32(vdupq_n_s32(1),vld1q_s32(side+i));
                lo=vshll_n_s32(vget_low_s32(even),Q);
                hi=vshll_high_n_s32(even,Q);
            }
            #pragma clang loop unroll(full)
            for(int j=R-1;j>=(INV?4:0);--j){
                auto v=vld1q_s32(twice+i-1-j);
                lo=vmlal_n_s32(lo,vget_low_s32(v),q[j]);
                hi=vmlal_high_n_s32(hi,v,q[j]);
            }
            if constexpr(INV){
                L base[4];vst1q_s64(base,lo);vst1q_s64(base+2,hi);
                #pragma clang loop unroll(full)
                for(int t=0;t<4;t++){
                    D sum=D(base[t])+L(q[3])*h3+L(q[2])*h2+L(q[1])*h1+L(q[0])*h0;
                    h3=h2;h2=h1;h1=h0;
                    twice[i+t]=h0=reconstruir(sum,side[i+t],r[i+t]);
                }
            }else{
                auto pred=vcombine_s32(vshrn_n_s64(lo,Q+1),vshrn_n_s64(hi,Q+1));
                auto mid=vshrq_n_s32(vld1q_s32(twice+i),1);
                vst1q_s32(r+i,vsubq_s32(mid,pred));
            }
        }
    }
#endif
    for(;i<n;i++){
        D sum=0;
        #pragma GCC unroll 96
        for(int j=0;j<R;j++)sum+=D(L(q[j])*twice[i-1-j]);
        if constexpr(INV)twice[i]=reconstruir(sum,side[i],r[i]);
        else r[i]=innovacion(sum,side[i],twice[i]);
    }
}

// Los coeficientes sobrantes están en cero por expand(), como en onda::predict.
template<bool INV>
inline void aplicar(I* twice,const I* side,I* r,int n,const Predictor& p){
    #define PETAL_PAR(k) case k: kernel<k,INV>(twice,side,r,n,p.a);break;
    switch((p.n+3)&~3){
        PETAL_PAR(0) PETAL_PAR(4) PETAL_PAR(8) PETAL_PAR(12) PETAL_PAR(16)
        PETAL_PAR(20) PETAL_PAR(24) PETAL_PAR(28) PETAL_PAR(32) case 36: PETAL_PAR(40)
        case 44: PETAL_PAR(48) case 52: PETAL_PAR(56) case 60: PETAL_PAR(64)
        case 68: case 72: case 76: PETAL_PAR(80)
        default:kernel<K,INV>(twice,side,r,n,p.a);
    }
    #undef PETAL_PAR
}

// La búsqueda temporal y la sintaxis de declaración de modelos son las de Onda.
// Se recalcula únicamente la innovación con los coeficientes ya elegidos.
template<class Sink>
inline void modelo(I* twice,const I* side,I* r,int n,int order,int temporal,Sink& info){
    tiempo::Search s(order,temporal);
    s.choose(twice,n,1,0,0);
    s.write(info,n,1);
    auto visit=[&](auto&& self,int j,int begin,int m)->void{
        if(s.branch[j]){
            self(self,2*j,begin,m/2);
            self(self,2*j+1,begin+m/2,m-m/2);
        }else aplicar<false>(twice+begin,side+begin,r+begin,m,s.pred[j]);
    };
    visit(visit,1,0,n);
}
}

template<class Block,class Sink>
inline void analizar_paridad(Block& block,const int32_t* x,int n,int order,Sink& info,
                             int cross,bool normal,int temporal,int estimation=0){
    using namespace onda;
    check(n>0 && n<=N,"Longitud de bloque de paridad inválida");
    I* side=block.channel(0);
    I* twice=block.channel(1);
    for(int i=0;i<n;i++){
        side[i]=I(U(x[2*i])-U(x[2*i+1]));
        twice[i]=I(U(x[2*i])+U(x[2*i+1]));
    }
    if(temporal){
        tiempo::analyze(side,block.error,n,order,temporal,info);
        mitad::modelo(twice,side,block.error+n,n,order,temporal,info);
    }else{
        auto a=fit(side,n,order,nullptr,estimation),b=fit(twice,n,order,nullptr,estimation);
        info.model(a);info.model(b);
        predict<false>(side,block.error,n,a);
        mitad::aplicar<false>(twice,side,block.error+n,n,b);
    }
    auto model=stereo::fit(block.error,n,cross,normal);
    model.write(info);model.template apply<false>(block.error,n);
    block.advance(n);
}

template<class Block,class Source>
inline void leer_paridad(Block& block,int32_t* x,int n,Source& v,int32_t* errors,bool temporal){
    using namespace onda;
    check(n>0 && n<=N,"Longitud de bloque de paridad inválida");
    I* side=block.channel(0);
    I* twice=block.channel(1);
    if(temporal)tiempo::restore(side,errors,n,v);
    else{
        auto a=v.model();
        predict<true>(side,errors,n,a);
    }
    std::array<Predictor,8> models;
    int lengths[8],count=0;
    auto tree=[&](auto&& self,int m)->void{
        if(temporal && m>tiempo::minlen && v.take(1)){
            self(self,m/2);self(self,m-m/2);
        }else{
            check(count<8,"Demasiados modelos de suma estéreo");
            models[count]=v.model();lengths[count++]=m;
        }
    };
    tree(tree,n);
    stereo::Model model;model.read(v);model.apply<true>(errors,n);
    int pos=0;
    for(int j=0;j<count;j++){
        mitad::aplicar<true>(twice+pos,side+pos,errors+n+pos,lengths[j],models[j]);
        pos+=lengths[j];
    }
    for(int i=0;i<n;i++){
        x[2*i]=I((L(twice[i])+side[i])>>1);
        x[2*i+1]=I((L(twice[i])-side[i])>>1);
    }
    block.advance(n);
}
}
