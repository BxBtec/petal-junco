// El camino vectorial conserva las mismas constantes y redondeos que el
// prototipo escalar de PETAL Bandas. Cuatro pares por iteración en ARM64.
#include "../bandas/lifting.cpp"
#include <array>
#include "comunes.hpp"
#ifdef __aarch64__
#include <arm_neon.h>
namespace {
template<const auto& C,bool update,int sign>
void fast_step(int32_t* __restrict dst,int n,const int32_t* __restrict src,int m){
    constexpr int k=sizeof(C)/sizeof(C[0]);
    constexpr int shift=update?27:26;
    int start=std::min(n,k-1+int(update));
    int end=std::min(n,m-k+int(update));
    segment<C,update,sign,true>(dst,0,start,src,m);
    int i=start;
    for(;i+4<=end;i+=4){
        auto a=vdupq_n_s64(1LL<<(shift-1)),b=a,c=a,d=a;
        const int32_t* p=src+2*(i-int(update));
        #pragma clang loop unroll(full)
        for(int j=0;j<k;j++){
            int32x4_t u=vaddq_s32(vld1q_s32(p-2*j),vld1q_s32(p+2*j+2));
            int32x4_t v=vaddq_s32(vld1q_s32(p-2*j+4),vld1q_s32(p+2*j+6));
            a=vmlal_n_s32(a,vget_low_s32(u),sign*C[j]);
            b=vmlal_high_n_s32(b,u,sign*C[j]);
            c=vmlal_n_s32(c,vget_low_s32(v),sign*C[j]);
            d=vmlal_high_n_s32(d,v,sign*C[j]);
        }
        // Para la resta, -redondear(x) = (−x + 2^(s-1) − 1) >> s.
        // El sesgo extra de una unidad resuelve exactamente los empates.
        if constexpr(sign<0){
            auto uno=vdupq_n_s64(1);
            a=vsubq_s64(a,uno);b=vsubq_s64(b,uno);
            c=vsubq_s64(c,uno);d=vsubq_s64(d,uno);
        }
        auto lo=vcombine_s32(vshrn_n_s64(a,shift),vshrn_n_s64(b,shift));
        auto hi=vcombine_s32(vshrn_n_s64(c,shift),vshrn_n_s64(d,shift));
        lo=vaddq_s32(lo,vld1q_s32(dst+2*i));hi=vaddq_s32(hi,vld1q_s32(dst+2*i+4));
        vst1q_s32(dst+2*i,vshrq_n_s32(vshlq_n_s32(lo,8),8));
        vst1q_s32(dst+2*i+4,vshrq_n_s32(vshlq_n_s32(hi,8),8));
    }
    segment<C,update,sign,true>(dst,i,n,src,m);
}
template<const auto& C>
int fast_band(int32_t* a,int n,int32_t* b,int m,int inverse){
    if(inverse){
        fast_step<C,true,-1>(a,n,b,m);
        fast_step<C,false,1>(b,m,a,n);
    }else{
        fast_step<C,false,-1>(b,m,a,n);
        fast_step<C,true,1>(a,n,b,m);
    }
    return 0;
}
}
#endif
namespace {
// Para Q7 trabajamos módulo 2^24 y para Q13, sólo en CD, módulo 2^18.
// La actualización usa un bit fraccionario extra por su factor 1/2.
// Sólo importan los 32 bits inferiores del acumulador antes del redondeo.
// Las ramas de predicción y actualización tienen respectivamente ganancia
// unitaria y 1/2 en continua. Ambas se invierten con las mismas constantes.
constexpr int32_t q6[]{77,-16,3};
constexpr int32_t q12[]{80,-23,11,-5,2,-1};
constexpr int32_t q20[]{81,-26,15,-9,6,-4,3,-2,1,-1};
// Ajuste minimax con dos momentos exactos. Ver interpolar.py.
constexpr int32_t a6[]{76,-14,2};
constexpr int32_t a8[]{80,-23,9,-2};
constexpr int32_t a10[]{80,-24,12,-5,1};
constexpr int32_t b8[]{5018,-1283,465,-104};
constexpr int32_t b12[]{5150,-1550,756,-390,168,-38};
constexpr int32_t b16[]{5164,-1590,812,-451,245,-122,48,-10};
constexpr int32_t b20[]{5173,-1617,853,-499,294,-167,88,-41,15,-3};
template<const auto& C>
constexpr auto expand_q7(){
    std::array<int32_t,sizeof(C)/4> weights{};
    for(size_t j=0;j<weights.size();j++)weights[j]=C[j]*(1<<19);
    return weights;
}
constexpr auto p6=expand_q7<q6>();
constexpr auto p12=expand_q7<q12>();
constexpr auto p20=expand_q7<q20>();
template<const auto& C,bool update,int sign,int frac>
void step_mod(int32_t* __restrict dst,int n,const int32_t* __restrict src,int m){
    constexpr int k=sizeof(C)/sizeof(C[0]);
    constexpr int sh=frac+1,gain=sign*(update?1:2),bias=(1<<frac)-int(sign<0);
    auto boundary=[&](int i){
        int pos=i-int(update);
        for(int c=0;c<2;c++){
            uint32_t sum=(uint32_t(dst[2*i+c])<<sh)+bias;
            for(int j=0;j<k;j++){
                uint32_t a=src[2*std::max(0,pos-j)+c],b=src[2*std::min(m-1,pos+j+1)+c];
                sum+=uint32_t(C[j]*gain)*(a+b);
            }
            dst[2*i+c]=int32_t(sum)>>sh;
        }
    };
    int start=std::min(n,k-1+int(update)),end=std::min(n,m-k+int(update));
    int i=0;
    for(;i<start;i++)boundary(i);
#if defined(__aarch64__)
    for(;i+4<=end;i+=4){
        const int32_t* p=src+2*(i-int(update));
        int32_t* q=dst+2*i;
        auto a=vaddq_s32(vshlq_n_s32(vld1q_s32(q),sh),vdupq_n_s32(bias));
        auto b=vaddq_s32(vshlq_n_s32(vld1q_s32(q+4),sh),vdupq_n_s32(bias));
        #pragma clang loop unroll(full)
        for(int j=0;j<k;j++){
            auto x=vaddq_s32(vld1q_s32(p-2*j),vld1q_s32(p+2*j+2));
            auto y=vaddq_s32(vld1q_s32(p-2*j+4),vld1q_s32(p+2*j+6));
            a=vmlaq_n_s32(a,x,gain*C[j]);
            b=vmlaq_n_s32(b,y,gain*C[j]);
        }
        vst1q_s32(q,vshrq_n_s32(a,sh));vst1q_s32(q+4,vshrq_n_s32(b,sh));
    }
#elif defined(UNIVERSAL_COMUN)
    i=comunes::medio<C,update,gain,sh>(dst,i,end,src,bias);
#else
    (void)end;
#endif
    for(;i<n;i++)boundary(i);
}
template<const auto& C,int frac=7>
int band_mod(int32_t* a,int n,int32_t* b,int m,int inverse){
    if(inverse){
        step_mod<C,true,-1,frac>(a,n,b,m);
        step_mod<C,false,1,frac>(b,m,a,n);
    }else{
        step_mod<C,false,-1,frac>(b,m,a,n);
        step_mod<C,true,1,frac>(a,n,b,m);
    }
    return 0;
}
// Camino escalar independiente. Acumula en 64 bits, redondea y recién
// después recorta al ancho de destino. Se usa para probar los SIMD.
template<const auto& C,int frac>
int oracle(int32_t* a,int n,int32_t* b,int m,int inverse){
    auto run=[](int32_t* dst,int n,const int32_t* src,int m,int sign,bool update){
        constexpr int k=sizeof(C)/sizeof(C[0]),sh=frac+1;
        for(int i=0;i<n;++i)for(int c=0;c<2;++c){
            int pos=i-int(update);
            int64_t sum=0;
            for(int j=0;j<k;++j)sum+=int64_t(C[j])*
                (src[2*std::max(pos-j,0)+c]+src[2*std::min(pos+j+1,m-1)+c]);
            int64_t delta=(sum+(1LL<<(frac+int(update)-1)))>>(frac+int(update));
            dst[2*i+c]=int32_t(uint32_t(dst[2*i+c]+sign*delta)<<sh)>>sh;
        }
    };
    if(inverse){run(a,n,b,m,-1,true);run(b,m,a,n,1,false);}
    else{run(b,m,a,n,-1,false);run(a,n,b,m,1,true);}
    return 0;
}
}
extern "C" int filtro_referencia(int32_t* a,int n,int32_t* b,int m,int inv,int taps){
    if(taps==24)return lift<p6>(a,n,b,m,inv);
    if(taps==40)return lift<p12>(a,n,b,m,inv);
    if(taps==48)return lift<p20>(a,n,b,m,inv);
    if(taps==56)return oracle<a6,7>(a,n,b,m,inv);
    if(taps==72)return oracle<a8,7>(a,n,b,m,inv);
    if(taps==80)return oracle<a10,7>(a,n,b,m,inv);
    if(taps==88)return oracle<b8,13>(a,n,b,m,inv);
    if(taps==96)return oracle<b12,13>(a,n,b,m,inv);
    if(taps==104)return oracle<b16,13>(a,n,b,m,inv);
    if(taps==112)return oracle<b20,13>(a,n,b,m,inv);
    return lifting_width(a,n,b,m,inv,taps);
}
extern "C" int filtro_petal(int32_t* a,int n,int32_t* b,int m,int inv,int taps){
    if(!a || !b || m<1 || n<m || n-m>1 || n>400000000)return 1;
    if(taps==24)return band_mod<q6>(a,n,b,m,inv);
    if(taps==40)return band_mod<q12>(a,n,b,m,inv);
    if(taps==48)return band_mod<q20>(a,n,b,m,inv);
    if(taps==56)return band_mod<a6,7>(a,n,b,m,inv);
    if(taps==72)return band_mod<a8,7>(a,n,b,m,inv);
    if(taps==80)return band_mod<a10,7>(a,n,b,m,inv);
    if(taps==88)return band_mod<b8,13>(a,n,b,m,inv);
    if(taps==96)return band_mod<b12,13>(a,n,b,m,inv);
    if(taps==104)return band_mod<b16,13>(a,n,b,m,inv);
    if(taps==112)return band_mod<b20,13>(a,n,b,m,inv);
#ifdef __aarch64__
    if(taps==8)return fast_band<h8>(a,n,b,m,inv);
    if(taps==16)return fast_band<h16>(a,n,b,m,inv);
    if(taps==32)return fast_band<h32>(a,n,b,m,inv);
    if(taps==64)return fast_band<h64>(a,n,b,m,inv);
#elif defined(UNIVERSAL_COMUN)
    if(taps==16)return comunes::banda<h16>(a,n,b,m,inv);
    if(taps==32)return comunes::banda<h32>(a,n,b,m,inv);
#endif
    if(taps==56)return oracle<a6,7>(a,n,b,m,inv);
    if(taps==72)return oracle<a8,7>(a,n,b,m,inv);
    if(taps==80)return oracle<a10,7>(a,n,b,m,inv);
    if(taps==88)return oracle<b8,13>(a,n,b,m,inv);
    if(taps==96)return oracle<b12,13>(a,n,b,m,inv);
    if(taps==104)return oracle<b16,13>(a,n,b,m,inv);
    if(taps==112)return oracle<b20,13>(a,n,b,m,inv);
    return lifting_width(a,n,b,m,inv,taps);
}
