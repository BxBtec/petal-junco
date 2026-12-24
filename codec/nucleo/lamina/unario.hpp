// PETAL. Cuatro cocientes acotados determinan un tramo del flujo
// de Rice. El formato de bit anterior y sus límites se conservan.
#pragma once
#include "../onda/columnas.hpp"
namespace onda::lamina::arroz {
using namespace columnas;
struct Codigo { U bits=0,n=0; };
template<int W>
inline constexpr auto libro=[]{
    std::array<Codigo,1u<<(4*W)> tabla{};
    for(unsigned j=0;j<tabla.size();j++){
        auto& d=tabla[j];
        for(int i=0;i<4;i++){
            d.n+=(j>>(W*i))&((1u<<W)-1);
            d.bits|=1u<<d.n++;
        }
    }
    return tabla;
}();

template<int W,bool par>
inline U altos(const U* z,B* dst,U k){
    U bytes=0,n=0;
    D resto=0;
#ifdef __aarch64__
    constexpr U campo=(1u<<W)-1;
    const uint32x4_t mascara={campo,campo<<W,campo<<(2*W),campo<<(3*W)};
    const int32x4_t inicial={0,W,2*W,3*W};
    auto pasos=vsubq_s32(inicial,vdupq_n_s32(int(k)));
#endif
    auto tomar=[&](const U* p){
#ifdef __aarch64__
        auto v=vandq_u32(vshlq_u32(vld1q_u32(p),pasos),mascara);
        return libro<W>[vaddvq_u32(v)];
#else
        return libro<W>[(p[0]>>k)|((p[1]>>k)<<W)|((p[2]>>k)<<(2*W))|((p[3]>>k)<<(3*W))];
#endif
    };
    if constexpr(par){
        // Ocho altos de hasta seis ceros terminan a más tardar en
        // el bit 56. La cola del tramo anterior aporta a lo sumo siete.
        for(int j=0;j<128;j+=8){
            auto a=tomar(z+j),b=tomar(z+j+4);
            D t=resto|((D(a.bits)|(D(b.bits)<<a.n))<<n);
            std::memcpy(dst+bytes,&t,8);
            U total=n+a.n+b.n;
            n=total&7;bytes+=total>>3;
            resto=t>>(total&~7u);
        }
        dst[bytes]=B(resto);
        return bytes+(n!=0);
    }else{
        for(int j=0;j<128;j+=4){
            auto a=tomar(z+j);
            resto|=D(a.bits)<<n;n+=a.n;
            U v=U(resto);std::memcpy(dst+bytes,&v,4);
            U bits=n&32;
            bytes+=bits/8;resto>>=bits;n-=bits;
        }
        U v=U(resto);std::memcpy(dst+bytes,&v,4);
        return bytes+((n+7)/8);
    }
}

template<int variante>
inline int bloque(const I* x,B* dst){
    alignas(64) U z[128];
    D suma=0;U mayor=0;
    for(int i=0;i<128;i++){
        U v=zig(x[i]);z[i]=v;mayor=std::max(mayor,v);suma+=v;
    }
    if(!mayor){dst[0]=255;return 1;}
    constexpr int W=variante==1?2:3;
    int ancho=std::bit_width(mayor);
    int k=std::max(0,int(std::bit_width(suma))-8);
    if constexpr(variante<4)k=std::max(k,ancho-W);
    if constexpr(variante==2)k+=(mayor>>k)>=7;
    if(k>limit){dst[0]=254;std::memcpy(dst+1,x,512);return 513;}
    if(ancho<=k+1 && ancho<=limit){
        dst[0]=B(ancho+32);columnas::pack[ancho](z,dst+1);return 1+16*ancho;
    }
    dst[0]=B(k);
    columnas::pack[k](z,dst+1);
    U n;
    auto p=dst+1+16*k;
    if constexpr(variante<4)n=altos<W,variante!=3>(z,p,k);
    else if constexpr(variante==4)n=(mayor>>k)<7?altos<W,true>(z,p,k):encode_high(z,p,k);
    else n=(mayor>>k)<=7?altos<W,false>(z,p,k):encode_high(z,p,k);
    check(n<=48,"Bloque de Rice inválido");
    return 1+16*k+int(n);
}
template<int variante>
inline size_t escribir(const I* x,int n,B* dst){
    size_t size=0;
    for(;n>=128;n-=128,x+=128)size+=bloque<variante>(x,dst+size);
    std::memcpy(dst+size,x,n*4);return size+n*4;
}
}
