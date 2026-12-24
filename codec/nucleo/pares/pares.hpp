// PETAL. Comprimir dos cocientes con una sola transición de rANS.
// La parte uniforme de la pareja viaja dentro del estado hasta nueve
// bits por símbolo. Por encima se separa en columnas de longitud fija.
#pragma once
#include "../onda/columnas.hpp"
namespace onda::pares {
#include "tablas.hpp"
constexpr U P=12,M=1u<<P,H=128;
constexpr D L0=ans::L0;
struct Table {
    ans::Enc enc[256]{};
    U dec[M]{};
    void init(const W* f){
        U pos=0;
        for(U i=0;i<256;i++){
            U p=f[i];
            if(!p)continue;
            check(pos+p<=M && p<M,"Tabla de parejas fuera de rango");
            U s=p==1?0:std::bit_width(p-1)-1;
            D inv=p==1?~D{}:portatil::inverso(s,p);
            enc[i]={inv,D(p)<<(63-P),pos+(p==1?M-1:0),W(M-p),W(s)};
            for(U j=0;j<p;j++)dec[pos+j]=(i<<24)|(p<<P)|j;
            pos+=p;
        }
        check(pos==M && f[255],"Tabla de parejas incompleta");
    }
};
struct Dict {
    Table t[24];
    Dict(){for(int j=0;j<24;j++)t[j].init(mass[j]);}
};
inline const Dict& dictionary(){
    static const auto data=std::make_unique<const Dict>();
    return *data;
}
inline int bits(U code){U s=code&127;return s<8?0:int((s-8)>>2);}
inline int index(U code){U s=code&127;return (code>>7)*12+(s<8?s:8+(s&3));}
inline B mode(const I* x,U* z){
#if defined(__clang__)
#endif
    D sum=0;float sq=0;
    for(U j=0;j<H;j++){
        U v=zig(x[j]);z[j]=v;sum+=v;sq+=float(v)*float(v);
    }
    if(!sum)return 126;
    if(sum>=D(H)<<23)return 127;
    int s=std::clamp(int(8.5+4*fijo::log2(double(sum)/H+.34)),0,100);
    bool tail=double(sum)*sum<.564*sq*H;
    return B(s+128*tail);
}
inline void push(D& x,U*& p,const Table& t,U a,U b,U k,U r,U mask){
    U q=a>>k,s=b>>k;
    U key=(q&15)+((s&15)<<4);
    const auto& e=t.enc[key];
    if(((q|s)>=16) || key==255 || !e.threshold)[[unlikely]]{
        check((q|s)<65536,"Cociente de pareja fuera de rango");
        *--p=q+(s<<16);
        ans::put(x,p,t.enc[255],2*r,(a&mask)|((b&mask)<<r));
    }else ans::put(x,p,e,2*r,(a&mask)|((b&mask)<<r));
}
inline void insert(D& x,U*& p,const Table& t,U h,U r,U low){
    U key=h&255;
    const auto& e=t.enc[key];
    if(key!=255 && e.threshold)[[likely]]ans::put(x,p,e,r,low);
    else{
        *--p=(h&15)+((h>>4)<<16);
        ans::put(x,p,t.enc[255],r,low);
    }
}
inline void pull(D& x,const U* p,U& offset,const Table& t,U r,U mask,U* out){
    U low=U(x);
    D v=x>>(2*r);
    U e=t.dec[v&(M-1)];
    D next=(v>>P)*((e>>P)&(M-1))+(e&(M-1));
    D more=(next<<32)|p[offset];
    x=next<L0?more:next;
    offset+=next<L0;
    U key=e>>24;
    U a=key&15,b=key>>4;
    if(key==255)[[unlikely]]{
        U h=p[offset++];a=h&65535;b=h>>16;
    }
    out[0]=(a<<r)|(low&mask);out[1]=(b<<r)|((low>>r)&mask);
}
inline U* encode(const I* x,int n,U* end){
    const auto& bank=ans::tables();
    auto& dict=dictionary();
    int m=n%H;
    U* p=end-m;
    if(m)std::memcpy(p,x+n-m,m*4);
    D state[4]={L0,L0,L0,L0};
    int next=-1;
    for(int j=n-m-int(H);j>=0;j-=int(H)){
        alignas(64) U z[H];
        B code=mode(x+j,z);
        if(next!=-1)ans::put(state[0],p,bank.header.enc[B(next-code)],0,0);
        next=code;
        if(code==126)continue;
        if(code==127){p-=H;std::memcpy(p,x+j,H*4);continue;}
        auto& t=dict.t[index(code)];
        U k=bits(code),r=k<10?k:0,mask=(1u<<r)-1;
        alignas(64) U highs[H/2],lows[H/2];
        U over=0;
        for(U i=0;i<H/2;i++){
            U a=z[2*i],b=z[2*i+1];
            over|=a|b;
            highs[i]=(a>>k)|((b>>k)<<4);
            lows[i]=(a&mask)|((b&mask)<<r);
        }
        if((over>>(k+4))==0){
            for(int i=H/2-4;i>=0;i-=4){
                insert(state[3],p,t,highs[i+3],2*r,lows[i+3]);
                insert(state[2],p,t,highs[i+2],2*r,lows[i+2]);
                insert(state[1],p,t,highs[i+1],2*r,lows[i+1]);
                insert(state[0],p,t,highs[i],2*r,lows[i]);
            }
        }else for(int i=H-8;i>=0;i-=8){
            push(state[3],p,t,z[i+6],z[i+7],k,r,mask);
            push(state[2],p,t,z[i+4],z[i+5],k,r,mask);
            push(state[1],p,t,z[i+2],z[i+3],k,r,mask);
            push(state[0],p,t,z[i],z[i+1],k,r,mask);
        }
        if(k>=10){
            p-=4*k;
            columnas::pack[k](z,reinterpret_cast<B*>(p));
        }
    }
    p-=8;std::memcpy(p,state,32);
    *--p=U(std::max(0,next));
    return p;
}
inline void decode(const U* p,const U* end,I* dst,int n){
    const auto& bank=ans::tables();
    auto& dict=dictionary();
    int m=n%H;
    check(end-p>=9+m,"Flujo de parejas incompleto");
    if(m){end-=m;std::memcpy(dst+n-m,end,m*4);}
    U code=*p++;
    D state[4];
    std::memcpy(state,p,32);p+=8;
    for(auto s:state)check(s>=L0 && s<(D(1)<<63),"Estado de pareja inválido");
    for(int j=0;j<n-m;j+=int(H)){
        I* y=dst+j;
        if(code==126)std::fill_n(y,H,0);
        else if(code==127){check(end-p>=H,"Tramo literal truncado");std::memcpy(y,p,H*4);p+=H;}
        else{
            check(code<256 && (code&127)<=100,"Escala de pareja inválida");
            auto& t=dict.t[index(code)];
            U k=bits(code),r=k<10?k:0,mask=(1u<<r)-1;
            const auto low=reinterpret_cast<const B*>(p);
            if(k>=10){
                check(end-p>=4*k,"Columnas de pareja incompletas");p+=4*k;
            }
            alignas(64) U z[H];
            U offset=0;
            for(int i=0;i<int(H);i+=8){
                pull(state[0],p,offset,t,r,mask,z+i);
                pull(state[1],p,offset,t,r,mask,z+i+2);
                pull(state[2],p,offset,t,r,mask,z+i+4);
                pull(state[3],p,offset,t,r,mask,z+i+6);
            }
            p+=offset;
            if(k>=10)columnas::unpack[k](low,z,y);
            else for(int i=0;i<int(H);i++)y[i]=undo(z[i]);
        }
        if(j+int(H)<n-m)code=B(code+ans::pop(state[0],p,bank.header,0));
        check(p<=end,"Parejas truncadas");
    }
    for(auto s:state)check(s==L0,"Estado final de pareja incorrecto");
    check(p==end,"Datos sobrantes de parejas");
}
}
