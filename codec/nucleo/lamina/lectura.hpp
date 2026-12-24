// Rice, en paquetes cortos. Si un cociente atraviesa un byte entero
// se usa el lector general. El prefijo se interpreta de la misma manera.
#pragma once
#include "../onda/columnas.hpp"
namespace onda::lamina::franja {
using namespace columnas;
template<int K>
inline void copia(const B* low,I* dst){
    constexpr U mask=(1u<<K)-1;
    V all{mask,mask,mask,mask},one{1,1,1,1};
    #pragma clang loop unroll(full)
    for(int j=0;j<32;j++){
        V v{};
        if constexpr(K){
            int shift=(K*j)&31;
            auto p=low+16*(j*K/32);
            v=vec(p)>>shift;
            if(shift+K>32)v|=vec(p+16)<<(32-shift);
            v&=all;
        }
        store(dst+4*j,(v>>1)^(-(v&one)));
    }
}
template<size_t... K>
inline constexpr auto formar(std::index_sequence<K...>){return std::array{copia<int(K)>...};}
inline constexpr auto campo=formar(std::make_index_sequence<limit+1>{});

template<int ancho>
inline int rapido(const B* ptr,U* high){
    alignas(64) B bytes[136];
    U used=0,offset=0,previous=0,bad=0;
    do{
        if(offset+ancho>48)break;
        #pragma clang loop unroll(full)
        for(int j=0;j<ancho;j++){
            U x=ptr[offset+j];
            auto c=unary[x];
            D z=c.values+previous;
            std::memcpy(bytes+used,&z,8);used+=c.count;
            previous=c.trailing;
            bad|=U(x==0);
        }
        offset+=ancho;
    }while(used<=128-8*ancho);
    while(used<128){
        check(offset<48,"Unario de Rice truncado");
        auto x=ptr[offset++];
        auto c=unary[x];
        D z=c.values+previous;
        std::memcpy(bytes+used,&z,8);used+=c.count;
        previous=c.trailing;bad|=U(!x);
    }
    if(bad)return read_high(ptr,high);
    check(used==128 && previous<8,"Cierre de Rice incorrecto");
    for(int j=0;j<128;j++)high[j]=bytes[j];
    return offset;
}
template<int ancho>
inline int pares(const B* ptr,U* high){
    alignas(64) B bytes[136];
    U used=0,offset=0,previous=0;
    do{
        if(offset+ancho>48)break;
        #pragma clang loop unroll(full)
        for(int j=0;j<ancho;j++){
            auto c=unary[ptr[offset+j]];
            D z=c.values+previous;
            std::memcpy(bytes+used,&z,8);used+=c.count;
            previous=(c.count?0:previous)+c.trailing;
        }
        offset+=ancho;
    }while(used<=128-8*ancho);
    while(used<128){
        check(offset<48,"Unario de Rice truncado");
        auto c=unary[ptr[offset++]];
        D z=c.values+previous;
        std::memcpy(bytes+used,&z,8);used+=c.count;
        previous=(c.count?0:previous)+c.trailing;
    }
    check(used==128 && previous<8,"Cierre de Rice incorrecto");
    for(int j=0;j<128;j++)high[j]=bytes[j];
    return offset;
}

template<int ancho>
inline size_t consumir(const B* src,size_t largo,I* y,int n){
    auto p=src;
    for(;n>=128;n-=128,y+=128){
        check(size_t(p-src)<largo,"Faltan columnas");
        U t=*p;
        if(t>=64){p+=read_block(p,y);continue;}
        U k=t&31;
        check(k<=limit,"Ancho de columna inválido");
        auto ini=++p;p+=16*k;
        if(t>=32)campo[k](ini,y);
        else{
            alignas(64) U high[128];
            if constexpr(ancho<0)p+=pares<-ancho>(p,high);
            else if constexpr(ancho==0)p+=read_high(p,high);
            else p+=rapido<ancho>(p,high);
            columnas::unpack[k](ini,high,y);
        }
    }
    check(size_t(p-src)+4*n<=largo,"Columnas incompletas");
    std::memcpy(y,p,4*n);
    return size_t(p-src)+4*n;
}
template<int ancho>
inline void leer(const B* src,size_t largo,I* y,int n){
    check(consumir<ancho>(src,largo,y,n)==largo,"Sobran columnas");
}
}
