// G19 Onda. Un paso de rANS para el símbolo y sus bits bajos juntos.
// Cuatro estados de 63 bits. Una única renormalización posible por símbolo.
#pragma once
#include <cstdint>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <stdexcept>
#include <bit>
#include <vector>
#include <memory>
#include "../portatil.hpp"
#include "../bandas/leer4.hpp"

namespace onda {
using U=uint32_t;
using I=int32_t;
using D=uint64_t;
using L=int64_t;
using B=uint8_t;
using W=uint16_t;
using Bytes=std::vector<B>;
static_assert(std::endian::native==std::endian::little);
inline void check(bool b,const char* why){if(!b)throw std::runtime_error(why);}
template<typename T> inline T get(const void* p){T v;std::memcpy(&v,p,sizeof(v));return v;}
inline U zig(I x){return U(x)*2u ^ (0u-(U(x)>>31));}
inline I undo(U z){return I(z>>1)^-I(z&1);}

namespace ans {
#include "tablas.hpp"
constexpr int P=11, M=1<<P, H=128;
constexpr D L0=D(1)<<31;
constexpr int top=63-P;
constexpr unsigned ESC=255;
struct Enc {D inv,threshold; U extra; W factor,shift;};
template<int Capacity>
struct SizedTab {
    Enc enc[Capacity]{};
    U dec[M]{},lim=0;
    void init(const W* w,int n,bool header){
        check(n>0 && n<=Capacity,"Cantidad de símbolos fuera de la tabla");
        unsigned start=0;
        for(int i=0;i<n;i++){
            U f=w[i];
            check(f>0 && f<M && start+f<=M,"Frecuencia ANS inválida");
            U s=f==1?0:std::bit_width(f-1)-1;
            D inv=f==1?~D{}:portatil::inverso(s,f);
            enc[i]={inv,D(f)<<top,start+(f==1?M-1:0),W(M-f),W(s)};
            U val=(!header && i==n-1)?ESC:U(i);
            for(U j=0;j<f;j++)dec[start+j]=(val<<24)|(f<<P)|j;
            start+=f;
        }
        check(start==M,"Suma de tabla ANS inválida");
        lim=n-1;
    }
};
inline constexpr int data_capacity=[](){
    int n=0;
    for(auto& row:tabla){
        int count=0;
        for(W f:row)count+=int(f!=0);
        n=std::max(n,count);
    }
    return n;
}();
using Tab=SizedTab<data_capacity>;
struct Bank {
    Tab t[40];
    SizedTab<256> header;
    Bank(){
        for(int j=0;j<40;j++){
            int n=0;while(n<88 && tabla[j][n])++n;
            t[j].init(tabla[j],n,false);
        }
        header.init(delta,256,true);
    }
};
// Los objetos inline grandes de Apple Clang pueden ocupar páginas
// inicializadas a cero en el archivo. Se materializan al primer uso.
inline const Bank& tables(){
    static const auto data=std::make_unique<const Bank>();
    return *data;
}
inline U shift(U scale){return scale<16?0:(scale-16)>>2;}
inline U index(U mode){U s=mode&127;return (mode>>7)*20+(s<16?s:16+(s&3));}
inline void put(D& state,U*& ptr,const Enc& e,U k,U low){
    D x=state;
    const U emit=U(x>=(e.threshold>>k));
    ptr[-1]=U(x);ptr-=emit;
    x>>=emit*32;
    D q=portatil::alto(x,e.inv)>>e.shift;
    state=((x+q*e.factor+e.extra)<<k)|low;
}
template<int Capacity>
inline U pop(D& x,const U*& ptr,const SizedTab<Capacity>& t,U k){
    const D v=x>>k;
    const U ent=t.dec[v&(M-1)];
    const D next=(v>>P)*((ent>>P)&(M-1))+(ent&(M-1));
    const D more=(next<<32)|*ptr;
    const bool take=next<L0;
    x=take?more:next;
    ptr+=take;
    return ent>>24;
}
inline void push(D& x,U*& p,const Tab& t,U k,U mask,U z){
    U h=z>>k;
    if(h>=t.lim){*--p=z;h=t.lim;}
    put(x,p,t.enc[h],k,z&mask);
}
inline I pull(D& x,const U*& p,const Tab& t,U k,U mask){
    U low=U(x)&mask;
    U high=pop(x,p,t,k);
    U a=(high<<k)|low;
    if(high==ESC)a=*p++;
    return undo(a);
}
inline B mode(const I* x,int n,U* out){
#if defined(__clang__)
#endif
    D sum=0;float sq=0;
    for(int i=0;i<n;i++){
        U z=zig(x[i]);out[i]=z;
        sum+=z;sq+=float(z)*float(z);
    }
    if(!sum)return 126;
    double mean=double(sum)/n;
    if(mean>0x1p22)return 127;
    int scale=std::clamp(int(8.5+4*fijo::log2(mean)),0,99);
    return B(scale+(double(sum)*sum<.567*sq*n?128:0));
}

// El llamador reserva 2*n + ceil(n/H) + 12 palabras. Cada muestra tiene
// como máximo una palabra de renormalización más otra para un escape.
inline U* encode(const I* x,int n,U* end){
    const Bank& bank=tables();
    U* p=end;
    D state[4]{L0,L0,L0,L0};
    int next=-1;
    for(int j=(n-1)/H;j>=0;j--){
        int m=std::min(H,n-j*H);
        U z[H];
        B code=mode(x+j*H,m,z);
        if(next!=-1)put(state[0],p,bank.header.enc[B(next-code)],0,0);
        next=code;
        if(code==126)continue;
        if(code==127){
            p-=m;std::memcpy(p,x+j*H,m*4);continue;
        }
        const auto& t=bank.t[index(code)];
        U k=shift(code&127), mask=(1u<<k)-1;
        int i=m;
        while(i&3){--i;push(state[i&3],p,t,k,mask,z[i]);}
        while(i){
            i-=4;
            push(state[3],p,t,k,mask,z[i+3]);
            push(state[2],p,t,k,mask,z[i+2]);
            push(state[1],p,t,k,mask,z[i+1]);
            push(state[0],p,t,k,mask,z[i]);
        }
    }
    p-=8;std::memcpy(p,state,32);
    *--p=U(next);
    return p;
}

// Se permiten lecturas especulativas dentro de las 2*H+4 palabras de
// relleno inicializadas que reserva el llamador. Nunca se aceptan como datos.
inline void decode(const U* p,const U* end,I* dst,int n){
    const Bank& bank=tables();
    check(end-p>=9,"Faltan estados rANS");
    U code=*p++;
    D state[4];
    std::memcpy(state,p,32);p+=8;
    for(auto s:state)check(s>=L0 && s<(D(1)<<63),"Estado rANS inválido");
    for(int j=0;j<n;j+=H){
        int m=std::min(H,n-j);
        I* y=dst+j;
        if(code==126)std::fill_n(y,m,0);
        else if(code==127){std::memcpy(y,p,m*4);p+=m;}
        else{
            check(code<=255 && (code&127)<=99,"Escala rANS inválida");
            const auto& t=bank.t[index(code)];
            U k=shift(code&127), mask=(1u<<k)-1;
            int i=petal_bandas::leer4(state,p,t.dec,k,mask,y,m);
            for(;i<m;i++)y[i]=pull(state[i&3],p,t,k,mask);
        }
        if(j+m<n)code=B(code+pop(state[0],p,bank.header,0));
        check(p<=end,"Datos rANS incompletos");
    }
    for(auto s:state)check(s==L0,"Cola rANS inválida");
    check(p==end,"Datos rANS sobrantes");
}
}
}
