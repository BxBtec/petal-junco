// El redondeo de una señal binary32 a PCM24 puede favorecer los
// enteros pares. La frecuencia depende del exponente de la señal,
// que el lector obtiene de los bits altos ya recuperados.
#pragma once
#include "../onda/pcm.hpp"
namespace onda::piso {
constexpr U tag=254;
constexpr int precision=15;
constexpr int bands=12;
constexpr U half=1u<<(precision-1);
constexpr D lo=ans::L0;
inline int band(I high){
    if(high==0)return 0;
    if(high==-1)return 1;
    // Magnitud de la pareja de valores de un mismo prefijo.
    U v=zig(high);
    if(v>=8388606)return 10+int(v&1);
    return std::max(2,int(std::bit_width(v))-13);
}
inline void write(D& x,U*& p,U one,U bit){
    const U f=bit?one:2*half-one,base=bit?2*half-one:0;
    if(x>=D(f)<<(63-precision)){*--p=U(x);x>>=32;}
    x=(x/f<<precision)+(x%f)+base;
}
inline U read(D& x,const U*& p,const U* end,U one){
    const U v=U(x)&(2*half-1),zero=2*half-one;
    const U bit=U(v>=zero);
    x=(x>>precision)*(bit?one:zero)+(v-(bit?zero:0u));
    if(x<lo){
        check(p<end,"El plano inferior está incompleto");
        x=(x<<32)|*p++;
    }
    return bit;
}
inline void separate(const I* x,I* high,int n){
    for(int j=0;j<2*n;j++)high[j]=x[j]>>1;
}
inline void frequencies(const I* x,int n,W* rates){
    U ones[bands]{},total[bands]{};
    for(int j=0;j<2*n;j++){
        int g=band(x[j]>>1);
        ++total[g];ones[g]+=U(x[j])&1;
    }
    for(int j=0;j<bands;j++){
        U count=total[j]+1;
        rates[j]=W(std::clamp(((2*D(ones[j])+1)*half+count/2)/count,D(1),D(2*half-1)));
    }
}
// Una palabra por par más el encabezado. Máximo de 15 bits por decisión.
inline U* encode(const I* x,int n,U* end){
    W prob[bands];frequencies(x,n,prob);
    D state[4]={lo,lo,lo,lo};
    auto p=end;
    for(int i=2*n-1;i>=0;i--)write(state[i&3],p,prob[band(x[i]>>1)],U(x[i])&1);
    p-=8;std::memcpy(p,state,sizeof(state));
    p-=bands/2;std::memcpy(p,prob,sizeof(prob));
    return p;
}
inline bool useful(const I* x,int n){
    if(n<2048)return false;
    // Estimar el sesgo entre pares e impares en picos de señal.
    // Un dato cerca del límite también puede desbordar en el lifting.
    int odd=0,loud=0;
    for(int j=0;j<n;j+=32){
        U v=U(x[2*j+((j>>5)&1)]);
        if(v+7340032u>=14680064u)return true;
        if(v+1048576u>=2097152u){odd+=v&1;loud++;}
    }
    int delta=loud-2*odd;
    return delta>0 && D(delta)*delta>8u*loud;
}
inline void decode(I* high,int n,const U* p,const U* end){
    W prob[bands];D state[4];
    check(end-p>=8+bands/2,"Plano inferior truncado");
    std::memcpy(prob,p,sizeof(prob));p+=bands/2;
    std::memcpy(state,p,sizeof(state));p+=8;
    for(W f:prob)check(f>0 && f<2*half,"Frecuencia de paridad inválida");
    for(auto v:state)check(v>=lo && v<(D(1)<<63),"Estado de paridad inválido");
    for(int i=0;i<2*n;i++){
        check(U(high[i])+4194304<8388608,"Prefijo de amplitud inválido");
        U b=read(state[i&3],p,end,prob[band(high[i])]);
        high[i]=I(U(high[i])*2+b);
    }
    for(auto v:state)check(v==lo,"Estado final de paridad inválido");
    check(p==end,"Plano inferior con palabras sobrantes");
}
}
