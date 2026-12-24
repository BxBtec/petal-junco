// Modelo fijo del formato. La inferencia sólo usa valores enteros.
#pragma once
#include "contexto.hpp"
#include "modelo.hpp"
namespace onda::escala {
constexpr U marca=0x0101;
static_assert(trained::hidden%4==0 && trained::shift>=1 && trained::shift<31);
static_assert(F==24);
inline int scalar(const Row& x){
    using namespace trained;
    L result=bias;
    for(int i=0;i<hidden;i++){
        int z=b[i];
        for(int j=0;j<F;j++)z+=int(w[i][j])*x[j];
        result+=L(std::max(0,z))*v[i];
    }
    return std::clamp(int((result+(L(1)<<(shift-1)))>>shift),-6,6);
}
#if defined(__aarch64__) && defined(__ARM_FEATURE_DOTPROD)
// Cada producto escalar acumula un bloque de cuatro entradas en cada
// neurona. La transposición se resuelve al compilar.
alignas(16) inline constexpr auto weight=[](){
    std::array<int8_t,F*trained::hidden> y{};
    for(int i=0;i<trained::hidden;i++)for(int j=0;j<F;j++)
        y[(i/4)*(4*F)+(j/4)*16+(i%4)*4+j%4]=trained::w[i][j];
    return y;
}();
inline int infer(const Row& x){
    using namespace trained;
    const int8x16_t first=vld1q_s8(x.data());
    const int8x8_t last=vld1_s8(x.data()+16);
    int32x4_t total=vdupq_n_s32(0);
    for(int i=0;i<hidden;i+=4){
        auto p=weight.data()+i*F;
        int32x4_t z=vld1q_s32(b+i);
        z=vdotq_laneq_s32(z,vld1q_s8(p),first,0);
        z=vdotq_laneq_s32(z,vld1q_s8(p+16),first,1);
        z=vdotq_laneq_s32(z,vld1q_s8(p+32),first,2);
        z=vdotq_laneq_s32(z,vld1q_s8(p+48),first,3);
        z=vdotq_lane_s32(z,vld1q_s8(p+64),last,0);
        z=vdotq_lane_s32(z,vld1q_s8(p+80),last,1);
        int32x4_t output{v[i],v[i+1],v[i+2],v[i+3]};
        total=vmlaq_s32(total,vmaxq_s32(z,vdupq_n_s32(0)),output);
    }
    return std::clamp((vaddvq_s32(total)+bias+(1<<(shift-1)))>>shift,-6,6);
}
#else
inline int infer(const Row& x){return scalar(x);}
#endif
constexpr bool bounded(){
    auto mag=[](L x){return x<0?-x:x;};
    L sum=mag(trained::bias)+(L(1)<<(trained::shift-1));
    for(int i=0;i<trained::hidden;i++){
        L accum=mag(trained::b[i]);
        for(auto a:trained::w[i])accum+=48*mag(a);
        if(accum>INT32_MAX)return false;
        sum+=accum*mag(trained::v[i]);
    }
    return sum<=INT32_MAX;
}
static_assert(bounded());
inline B adjust(const Context& ctx,int j,D sum){
    int k=infer(ctx.features(j/H,sum));
    return B((ctx.family<<7)+std::clamp(ctx.scale+k,0,99));
}
}
