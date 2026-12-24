// Cascada de octavas con dos áreas intercambiables. Los agudos quedan
// siempre en destino. Para no pisar datos, el análisis avanza hacia atrás
// y la síntesis hacia delante. No hay una copia adicional por nivel.
#pragma once
namespace onda::octave {
inline void split(const I* src,I* low,I* high,int a,int b){
    if(a!=b)std::memcpy(low+2*b,src+4*b,8);
    int k=b;
#ifdef __aarch64__
    while(k>=4){
        k-=4;
        uint64x2x2_t one=vld2q_u64(reinterpret_cast<const uint64_t*>(src+4*k));
        uint64x2x2_t two=vld2q_u64(reinterpret_cast<const uint64_t*>(src+4*k+8));
        vst1q_s32(low+2*k,vreinterpretq_s32_u64(one.val[0]));
        vst1q_s32(low+2*k+4,vreinterpretq_s32_u64(two.val[0]));
        vst1q_s32(high+2*k,vreinterpretq_s32_u64(one.val[1]));
        vst1q_s32(high+2*k+4,vreinterpretq_s32_u64(two.val[1]));
    }
#endif
    while(k){
        --k;
        D l=get<D>(src+4*k),r=get<D>(src+4*k+2);
        std::memcpy(low+2*k,&l,8);std::memcpy(high+2*k,&r,8);
    }
}
inline void join(I* dst,const I* low,const I* high,int a,int b){
    int k=0;
#ifdef __aarch64__
    for(;k+4<=b;k+=4){
        auto l0=vreinterpretq_u64_s32(vld1q_s32(low+2*k));
        auto l1=vreinterpretq_u64_s32(vld1q_s32(low+2*k+4));
        auto r0=vreinterpretq_u64_s32(vld1q_s32(high+2*k));
        auto r1=vreinterpretq_u64_s32(vld1q_s32(high+2*k+4));
        uint64x2x2_t first{{l0,r0}},second{{l1,r1}};
        vst2q_u64(reinterpret_cast<uint64_t*>(dst+4*k),first);
        vst2q_u64(reinterpret_cast<uint64_t*>(dst+4*k+8),second);
    }
#endif
    for(;k<b;k++){
        D l=get<D>(low+2*k),r=get<D>(high+2*k);
        std::memcpy(dst+4*k,&l,8);std::memcpy(dst+4*k+2,&r,8);
    }
    if(a!=b)std::memcpy(dst+4*b,low+2*b,8);
}
inline void analysis(I* src,I* tmp,I* dest,int n,int depth,int taps){
    if(!depth || n<2){
        if(src!=dest)std::memcpy(dest,src,8*n);
        return;
    }
    int b=n/2,a=n-b;
    I* hi=dest+2*a;
    split(src,tmp,hi,a,b);
    check(!filtro_petal(tmp,a,hi,b,0,taps),"Error en análisis de octavas");
    analysis(tmp,src,dest,a,depth-1,taps);
}
inline I* synthesis(I* src,I* tmp,int n,int depth,int taps){
    if(!depth || n<2)return src;
    int b=n/2,a=n-b;
    I* lo=synthesis(src,tmp,a,depth-1,taps);
    I* hi=src+2*a;
    check(!filtro_petal(lo,a,hi,b,1,taps),"Error en síntesis de octavas");
    I* dst=lo==src?tmp:src;
    join(dst,lo,hi,a,b);
    return dst;
}
}
