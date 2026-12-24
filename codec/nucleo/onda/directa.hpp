// Las columnas sin cruce se pueden procesar con un cuadro de trabajo
// por vez. Un cuadro completo siempre termina en un límite de 128.
#pragma once
#include "bloque.hpp"
#include "columnas.hpp"
#include "../rapido/pares_fijos.hpp"
#include "../lamina/cinta.hpp"
#include "../lamina/unario.hpp"
#include "../lamina/lectura.hpp"
namespace onda::directa {
static_assert(N%128==0);
inline constexpr auto writers=std::array{lamina::arroz::escribir<4>,columnas::encode<1>,
    columnas::encode<2>,lamina::cinta::escribir<2>,columnas::encode<4>};
inline U header(U n){return 2+(n+N-1)/N;}
inline U encode(const I* x,U n,Block& block,U* raw,int columns,U taps){
    U nw=header(n);
    B* data=reinterpret_cast<B*>(raw);
    U len=4*nw;
    auto write=writers[columns-1];
    block.reset();
    for(U j=0;j<n;j+=N){
        int m=std::min(U(N),n-j);
        block.split(x+2*j,m);
        U model=0;
        for(int c=0;c<2;c++){
            auto y=block.channel(c);
            int order=choose_poly(y,m).n;
            differences<false>(y,block.error+c*m,m,order);
            model|=U(128+order)<<(8*c);
        }
        raw[2+j/N]=model;
        block.advance(m);
        len+=U(write(block.error,2*m,data+len));
    }
    U pad=(4-len)&3;
    raw[0]=nw<<16;
    raw[1]=taps|(1u<<16)|(pad<<17);
    std::memset(data+len,0,pad);
    return len+pad;
}
inline bool fixed(const U* words,U n){
    for(U j=0;j<n;j+=N){
        U model=words[2+j/N];
        if((model&0xfffff8f8u)!=0x8080u)return false;
    }
    return true;
}
inline void decode(const U* words,U bytes,U n,I* dst,Block& block){
    const auto packet=reinterpret_cast<const B*>(words);
    U pos=4*header(n);
    block.reset();
#ifdef __aarch64__
    fijos::Pair pair;
#endif
    for(U j=0;j<n;j+=N){
        int m=std::min(U(N),n-j);
        U model=words[2+j/N];
        check(pos<=bytes,"Faltan columnas");
        pos+=U(lamina::franja::consumir<0>(packet+pos,bytes-pos,block.error,m*2));
#ifdef __aarch64__
        pair.evaluate<true>(dst+2*j,block.error,m,model&7,(model>>8)&7);
#else
        differences<true>(block.channel(0),block.error,m,model&7);
        differences<true>(block.channel(1),block.error+m,m,(model>>8)&7);
        block.join(dst+2*j,m);block.advance(m);
#endif
    }
    check(pos==bytes,"Sobran columnas");
}
}
