// PETAL. Deshacer diferencias y reconstruir el par estéreo en una pasada.
// Los estados de ambos canales se inicializan con las cuatro muestras
// anteriores, aun si cambia el orden del predictor entre cuadros.
#pragma once
#include "../onda/bloque.hpp"
namespace onda::fijos {
struct State {
    U values[4]{};
    void load(U a,U b,U c,U d){
        values[0]=a;
        values[1]=a-b;
        values[2]=a-2*b+c;
        values[3]=a-3*b+3*c-d;
    }
    template<int degree> inline U next(U x){
        for(int j=degree-1;j>=0;j--)x=values[j]+=x;
        return x;
    }
};
template<bool vector,int mid,int side>
inline void reconstruct(I* __restrict dst,const I* __restrict err,int n,State* state){
    State a=state[0],b=state[1];
    int j=0;
#ifdef __aarch64__
    if constexpr(vector){
        uint32x4_t v[4],w[4],zero=vdupq_n_u32(0);
        for(int h=0;h<mid;h++)v[h]=vdupq_n_u32(a.values[h]);
        for(int h=0;h<side;h++)w[h]=vdupq_n_u32(b.values[h]);
        auto step=[&](uint32x4_t q,uint32x4_t& old){
            q=vaddq_u32(q,vextq_u32(zero,q,3));
            q=vaddq_u32(q,vextq_u32(zero,q,2));
            q=vaddq_u32(q,old);
            old=vdupq_laneq_u32(q,3);
            return q;
        };
        for(;j+4<=n;j+=4){
            auto x=vreinterpretq_u32_s32(vld1q_s32(err+j));
            auto y=vreinterpretq_u32_s32(vld1q_s32(err+n+j));
            for(int h=mid-1;h>=0;h--)x=step(x,v[h]);
            for(int h=side-1;h>=0;h--)y=step(y,w[h]);
            auto d=vreinterpretq_s32_u32(y);
            auto r=vsubq_s32(vreinterpretq_s32_u32(x),vshrq_n_s32(d,1));
            const int32x4x2_t pair={vaddq_s32(d,r),r};
            vst2q_s32(dst+2*j,pair);
        }
        for(int h=0;h<mid;h++)a.values[h]=vgetq_lane_u32(v[h],0);
        for(int h=0;h<side;h++)b.values[h]=vgetq_lane_u32(w[h],0);
    }
#endif
    for(;j<n;j++){
        U x=a.next<mid>(U(err[j])),d=b.next<side>(U(err[n+j]));
        U r=x-U(I(d)>>1);
        dst[2*j]=I(r+d);dst[2*j+1]=I(r);
    }
}
struct Pair {
    State state[2]{};
    void update(const I* p){
        U m[4],s[4];
        for(int i=0;i<4;i++){
            U l=U(p[-2-2*i]),r=U(p[-1-2*i]);
            s[i]=l-r;
            m[i]=r+U(I(s[i])>>1);
        }
        state[0].load(m[0],m[1],m[2],m[3]);
        state[1].load(s[0],s[1],s[2],s[3]);
    }
    template<bool vector=false>
    void evaluate(I* dst,const I* err,int n,int mid,int side){
        check(U(mid)<=4 && U(side)<=4,"Grado de diferencias inválido");
#define PETAL_POLY(A) reconstruct<vector,A,0>,reconstruct<vector,A,1>,reconstruct<vector,A,2>,reconstruct<vector,A,3>,reconstruct<vector,A,4>
        static constexpr auto lut=std::array{PETAL_POLY(0),PETAL_POLY(1),PETAL_POLY(2),PETAL_POLY(3),PETAL_POLY(4)};
#undef PETAL_POLY
        lut[mid*5+side](dst,err,n,state);
        if(n>=4)update(dst+2*n);
    }
};
}
