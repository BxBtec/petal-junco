// PETAL. Prueba de codificación entera en cuatro columnas.
// Cada columna aporta 32 símbolos. Las partes bajas ocupan k palabras
// exactas por columna. Los cocientes se leen en grupos de cuatro.
#pragma once
#include "ans.hpp"
#include <array>
#include <limits>
#ifdef __aarch64__
#include <arm_neon.h>
#endif
namespace onda::columnas {
using V=portatil::V;
inline V vec(const void* p){V v;std::memcpy(&v,p,16);return v;}
inline void store(void* p,V v){std::memcpy(p,&v,16);}
template<int K> void lows(const U* x,B* dst){
    if constexpr(K>0){
        constexpr U mask=(1u<<K)-1;
        V all{mask,mask,mask,mask},out{};
        #pragma clang loop unroll(full)
        for(int j=0;j<32;j++){
            int shift=(K*j)&31;
            V q=vec(x+4*j)&all;
            out|=q<<shift;
            if(shift+K>=32){
                store(dst+16*(K*j/32),out);
                out=shift+K>32?q>>(32-shift):V{};
            }
        }
    }
}
template<int K> void combine(const B* low,const U* high,I* dst){
    constexpr U mask=(1u<<K)-1;
    V all{mask,mask,mask,mask},one{1,1,1,1};
    #pragma clang loop unroll(full)
    for(int j=0;j<32;j++){
        V v=vec(high+4*j);
        if constexpr(K>0){
            int shift=(K*j)&31;
            auto p=low+16*(j*K/32);
            V bits=vec(p)>>shift;
            if(shift+K>32)bits|=vec(p+16)<<(32-shift);
            v=(v<<K)|(bits&all);
        }
        store(dst+4*j,(v>>1)^(-(v&one)));
    }
}
template<size_t... K>
inline constexpr auto packers(std::index_sequence<K...>){return std::array{lows<int(K)>...};}
template<size_t... K>
inline constexpr auto readers(std::index_sequence<K...>){return std::array{combine<int(K)>...};}
constexpr int limit=24;
inline constexpr auto pack=packers(std::make_index_sequence<limit+1>{});
inline constexpr auto unpack=readers(std::make_index_sequence<limit+1>{});

// Un uno termina cada cociente unario. Cada byte señala de cero a ocho
// terminadores. Esta tabla devuelve en paralelo las distancias entre ellos.
// Se suma al primero el resto sin terminador del byte anterior.
struct Byte {
    D values=0;
    U count=0,trailing=0;
};
inline constexpr auto unary=[]{
    std::array<Byte,256> cells{};
    for(U x=0;x<256;x++){
        auto& c=cells[x];
        int last=-1;
        for(int j=0;j<8;j++)if((x>>j)&1){
            c.values|=D(j-1-last)<<(8*c.count++);
            last=j;
        }
        c.trailing=7-last;
    }
    return cells;
}();
inline int encode_high(const U* z,B* ptr,U k){
    D state=0;U n=0,bytes=0;
    for(int j=0;j<128;j+=4){
        U a=z[j]>>k,b=z[j+1]>>k,c=z[j+2]>>k,d=z[j+3]>>k;
        U e=a+b+1,f=c+d+1,m=e+f+2;
        if(m>32)[[unlikely]]{
            for(int i=0;i<4;i++){
                n+=z[j+i]>>k;
                while(n>=32){
                    U v=U(state);std::memcpy(ptr+bytes,&v,4);bytes+=4;
                    n-=32;state>>=32;
                }
                state|=D(1)<<n++;
                if(n==32){
                    U v=U(state);std::memcpy(ptr+bytes,&v,4);bytes+=4;
                    n=0;state=0;
                }
            }
            continue;
        }
        U word=(1u<<a)|(1u<<e)|(((1u<<c)|(1u<<f))<<(e+1));
        state|=D(word)<<n;n+=m;
        U v=U(state);std::memcpy(ptr+bytes,&v,4);
        U bits=n&32;
        bytes+=bits/8;state>>=bits;n-=bits;
    }
    U v=U(state);std::memcpy(ptr+bytes,&v,4);
    return bytes+((n+7)/8);
}
inline int read_high(const B* ptr,U* high){
    alignas(64) B bytes[128+8];
    U used=0,offset=0,previous=0;
    auto read=[&]{
        auto cell=unary[ptr[offset++]];
        D sequence=cell.values+previous;
        std::memcpy(bytes+used,&sequence,8);
        used+=cell.count;
        previous=(cell.count?0:previous)+cell.trailing;
    };
    while(used<=96){
        check(offset<48,"Código unario excesivo");
        read();read();read();read();
    }
    while(used<128){
        check(offset<48,"Código unario truncado");
        read();
    }
    check(used==128 && previous<8,"Fin de código unario inválido");
    for(int j=0;j<128;j++)high[j]=bytes[j];
    return offset;
}
template<int variant>
inline int block(const I* x,B* dst){
    alignas(64) U z[128];
    D sum=0;U maxz=0;
    for(int j=0;j<128;++j){
        U v=zig(x[j]);
        z[j]=v;sum+=v;maxz=std::max(maxz,v);
    }
    if(!sum){dst[0]=255;return 1;}
    int k=std::max(0,int(std::bit_width(sum))-8);
    int width=std::bit_width(maxz);
    if constexpr(variant==1)k+=1;
    if constexpr(variant==2)k+=((sum<<1)>=(D(3)<<(k+7)));
    if constexpr(variant==3)k=width;
    if constexpr(variant==4)k+=2;
    if(k>limit){dst[0]=254;std::memcpy(dst+1,x,512);return 513;}
    if constexpr(variant==4){
        // Excepciones dispersas, con posición de siete bits.
        if(width>k && width-k<=8){
            auto p=dst+2+16*k;
            int count=0;
            for(int j=0;j<128;j++){
                U h=z[j]>>k;
                p[2*count]=B(j);p[2*count+1]=B(h);
                count+=int(h!=0);
            }
            if(2+2*count<1+16*(width-k)){
                dst[0]=B(k+64);dst[1]=B(count);
                pack[k](z,dst+2);
                return 2+16*k+2*count;
            }
        }
        k=width;
        if(k>limit){dst[0]=254;std::memcpy(dst+1,x,512);return 513;}
    }
    if(width<=k+1 && width<=limit){
        dst[0]=B(width+32);pack[width](z,dst+1);return 1+16*width;
    }
    dst[0]=B(k);
    pack[k](z,dst+1);
    int size=encode_high(z,dst+1+16*k,k);
    check(size<=48,"Código de Rice sin cota");
    return 1+16*k+size;
}
// El llamador provee 656 bytes de relleno en la última celda. La prueba de
// consumo de cada bloque impide interpretar ese espacio como parte del archivo.
inline int read_block(const B* src,I* x){
    U tag=src[0];
    if(tag==255){std::fill_n(x,128,0);return 1;}
    if(tag==254){std::memcpy(x,src+1,512);return 513;}
    U k=tag&31;
    check(tag<96 && k<=limit,"Ancho de columna inválido");
    alignas(64) U high[128];
    if(tag>=64){
        int count=src[1];
        check(count>0 && count<=128,"Cantidad de excepciones inválida");
        std::fill_n(high,128,0u);
        auto p=src+2+16*k;
        for(int j=0;j<count;++j){
            int i=p[2*j];check(i<128 && !high[i] && p[2*j+1],"Posición de excepción inválida");
            high[i]=p[2*j+1];
        }
        unpack[k](src+2,high,x);return 2+16*k+2*count;
    }
    int len=1+16*k;
    if(tag>=32)std::fill_n(high,128,0u);
    else len+=read_high(src+len,high);
    unpack[k](src+1,high,x);
    return len;
}
template<int variant>
inline size_t encode(const I* x,int n,B* dst){
    size_t size=0;
    for(;n>=128;n-=128,x+=128)size+=block<variant>(x,dst+size);
    std::memcpy(dst+size,x,n*4);
    return size+n*4;
}
inline size_t consume(const B* src,size_t bytes,I* x,int n){
    size_t size=0;
    for(;n>=128;n-=128,x+=128){
        check(size<bytes,"Bloque ausente");
        size+=read_block(src+size,x);
    }
    check(size+n*4<=bytes,"Longitud de columnas inválida");
    std::memcpy(x,src+size,n*4);
    return size+n*4;
}
inline void decode(const B* src,size_t bytes,I* x,int n){
    check(consume(src,bytes,x,n)==bytes,"Longitud de columnas inválida");
}
}
