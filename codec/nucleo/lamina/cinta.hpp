// Variante compatible con la columna de ancho fijo. Lee directamente
// enteros con signo y guarda los valores intercalados en las columnas.
#pragma once
#include "../onda/columnas.hpp"
namespace onda::lamina::cinta {
using namespace columnas;
template<int K>
void poner(const I* x,B* dst){
    if constexpr(K>0){
        constexpr U mask=(1u<<K)-1;
        V all{mask,mask,mask,mask},out{};
        #pragma clang loop unroll(full)
        for(int j=0;j<32;j++){
            int shift=(K*j)&31;
            V v=vec(x+4*j);
            V q=((v<<1)^(-(v>>31)))&all;
            out|=q<<shift;
            if(shift+K>=32){
                store(dst+16*(K*j/32),out);
                out=shift+K>32?q>>(32-shift):V{};
            }
        }
    }
}
template<size_t... K>
inline constexpr auto formar(std::index_sequence<K...>){return std::array{poner<int(K)>...};}
inline constexpr auto bajos=formar(std::make_index_sequence<limit+1>{});
template<int metodo>
inline int bloque(const I* x,B* dst){
    U total=0;
    if constexpr(metodo==0){
        I menor=0,mayor=0;
        for(int i=0;i<128;i++){menor=std::min(menor,x[i]);mayor=std::max(mayor,x[i]);}
        total=std::max(zig(menor),zig(mayor));
    }else if constexpr(metodo==1){
        for(int j=0;j<128;j++)total|=zig(x[j]);
    }else{
        V unidos{};
        alignas(64) U z[128];
        for(int j=0;j<128;j+=4){
            auto v=vec(x+j);auto t=(v<<1)^(-(v>>31));unidos|=t;
            store(z+j,t);
        }
        total=unidos[0]|unidos[1]|unidos[2]|unidos[3];
        if(!total){dst[0]=255;return 1;}
        int k=std::bit_width(total);
        if(k>limit){dst[0]=254;std::memcpy(dst+1,x,512);return 513;}
        dst[0]=B(32+k);columnas::pack[k](z,dst+1);return 1+16*k;
    }
    if(!total){dst[0]=255;return 1;}
    int k=std::bit_width(total);
    if(k>limit){dst[0]=254;std::memcpy(dst+1,x,512);return 513;}
    dst[0]=B(32+k);bajos[k](x,dst+1);return 1+16*k;
}
template<int metodo>
inline size_t escribir(const I* x,int n,B* dst){
    size_t size=0;
    for(;n>=128;n-=128,x+=128)size+=bloque<metodo>(x,dst+size);
    std::memcpy(dst+size,x,n*4);return size+n*4;
}
}
