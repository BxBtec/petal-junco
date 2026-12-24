// Correlaciones de las dos componentes. Una diferencia intermedia
// atenúa las oscilaciones graves sin dejar todo el peso en los agudos.
#pragma once
#include "huellas.hpp"
#include <algorithm>
#include <array>

namespace petal::ruta::derivada {
// 1 y 2 son las diferencias ordinarias de M. 3 y 4 son las de S.
// 5 y 6 agregan una segunda diferencia a la primera con peso 1 o 3.
// 7 y 8 aplican las mismas dos combinaciones al canal lateral.
template<int orden> inline constexpr bool lado=orden<=4?orden>=3:orden>=7;
template<int orden>
inline int dato(const I* x,int i){
    if constexpr(orden<=4)return interno::innovacion<orden>(x,i);
    constexpr int c=lado<orden>?3:1;
    return interno::innovacion<c>(x,i)+(orden%2?1:3)*interno::innovacion<c+1>(x,i);
}
#if defined(IGUAL_CON_NEON) && !defined(PETAL_RUTA_ESCALAR)
template<int orden> struct Serie4 {
    int32x4_t previo;
    const I* p;
    static inline int32x4_t leer(const I* x){
        auto v=vld2q_s32(x);
        if constexpr(lado<orden>)return vsubq_s32(v.val[0],v.val[1]);
        return vaddq_s32(v.val[0],v.val[1]);
    }
    explicit Serie4(const I* q):previo(leer(q-8)),p(q){}
    inline float32x4_t siguiente(){
        auto a=leer(p);
        auto b=vextq_s32(previo,a,3);
        auto c=vextq_s32(previo,a,2);
        previo=a;p+=8;
        auto v=vsubq_s32(a,b);
        if constexpr(orden==1 || orden==3)return vcvtq_f32_s32(v);
        auto v2=vsubq_s32(v,vsubq_s32(b,c));
        if constexpr(orden==2 || orden==4)return vcvtq_f32_s32(v2);
        auto w=vaddq_s32(v,v2);
        if constexpr(orden%2==0)w=vaddq_s32(w,vshlq_n_s32(v2,1));
        return vcvtq_f32_s32(w);
    }
};
#endif
using Vector=std::array<float,6>;
// modo 1 estima una ganancia, 2 estima ambas, 3 calcula sólo yz.
template<int orden,int modo>
inline Vector acumular(const I* x,const I* y,const I* z,int m,int partes){
    constexpr bool dos=modo==2;
    constexpr bool cruz=modo==3;
    Vector ac{};
#if defined(IGUAL_CON_NEON) && !defined(PETAL_RUTA_ESCALAR)
    auto cero=vdupq_n_f32(0.f);
    auto xx=cero,yy=cero,zz=cero,xy=cero,xz=cero,yz=cero;
#endif
    auto tramo=[&](int p,int n){
        int j=p;
#if defined(IGUAL_CON_NEON) && !defined(PETAL_RUTA_ESCALAR)
        Serie4<orden> objetivo(x+2*p),primera(y+2*p),segunda(z+2*p);
        for(;j+4<=p+n;j+=4){
            auto b=primera.siguiente();
            if constexpr(cruz){
                auto c=segunda.siguiente();
                yz=vfmaq_f32(yz,b,c);
            }else{
                auto a=objetivo.siguiente();
                xx=vfmaq_f32(xx,a,a);yy=vfmaq_f32(yy,b,b);
                xy=vfmaq_f32(xy,a,b);
                if constexpr(dos){
                    auto c=segunda.siguiente();
                    zz=vfmaq_f32(zz,c,c);xz=vfmaq_f32(xz,a,c);
                    yz=vfmaq_f32(yz,b,c);
                }
            }
        }
#endif
        for(;j<p+n;j++){
            float b=dato<orden>(y,j);
            if constexpr(cruz)ac[5]+=b*dato<orden>(z,j);
            else{
                float a=dato<orden>(x,j);
                ac[0]+=a*a;ac[1]+=b*b;ac[3]+=a*b;
                if constexpr(dos){
                    float c=dato<orden>(z,j);
                    ac[2]+=c*c;ac[4]+=a*c;ac[5]+=b*c;
                }
            }
        }
    };
    if(partes && partes*32<m-4){
        for(int h=0;h<partes;h++)tramo(4+(m-36)*(2*h+1)/(2*partes),32);
    }else if(m>4)tramo(4,m-4);
#if defined(IGUAL_CON_NEON) && !defined(PETAL_RUTA_ESCALAR)
    ac[0]+=vaddvq_f32(xx);ac[1]+=vaddvq_f32(yy);ac[2]+=vaddvq_f32(zz);
    ac[3]+=vaddvq_f32(xy);ac[4]+=vaddvq_f32(xz);ac[5]+=vaddvq_f32(yz);
#endif
    return ac;
}
}
