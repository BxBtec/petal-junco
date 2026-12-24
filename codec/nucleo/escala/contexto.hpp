// Sólo usa residuos anteriores de este canal y bandas ya reconstruidas.
// En la cascada, trasladar una octava hacia abajo divide también por dos
// el índice y la duración en muestras. Para la última banda se usa la rama
// complementaria, que comparte la tasa de muestreo.
#pragma once
#include "../onda/lpc.hpp"
namespace onda::escala {
using Tiny=int8_t;
constexpr int H=8,F=24;
using Row=std::array<Tiny,F>;
inline int log8(D v){
    if(!v)return -8;
    unsigned e=std::bit_width(v)-1;
    return int(8*e+((v<<3)>>e)-8);
}
inline D strength(const I* x,int n){
    D sum=n;
    for(int i=0;i<n;i++)sum+=2*D(zig(x[i]));
    return sum;
}
struct Evidence{
    const I* p=nullptr;
    int k=0;
    int ref=0;
    int length=0;
    void init(const I* v,int span,int period){
        p=v;length=span;k=period;
        ref=log8(strength(p,span))-log8(span);
    }
    int current(int i)const{
        if(!p)return 0;
        return log8(strength(p+i*k,k))-log8(k)-ref;
    }
};
struct Context {
    const I* y;
    int m,scale,family,band,channel;
    Evidence same,down,down2,opposite;
    Context(const I* data,int pos,int c,int count,int mode):
        y(data+2*(pos/N)*N+c*N+pos%N),m(count),scale(mode&127),family(mode>>7),
        band(std::bit_width(U(pos/N))),channel(c){
        auto at=[&](int j,int ch){return data+2*(j/N)*N+ch*N+j%N;};
        if(c)same.init(at(pos,0),count,H);
        if(pos>=N){
            int lo=pos<2*N?pos-N:pos/2;
            int div=pos<2*N?1:2;
            down.init(at(lo,c),count/div,H/div);
            opposite.init(at(lo,1-c),count/div,H/div);
            if(lo>=N){
                int lower=lo<2*N?lo-N:lo/2;
                int stride=lo<2*N?div:2*div;
                down2.init(at(lower,c),count/stride,H/stride);
            }
        }
    }
    // Para cada paso se conoce la escala transportada. El modelo sólo
    // ajusta alrededor de ese punto de partida, en pasos de 1/4 de bit.
    Row features(int i,D sum)const{
        const int prior=i*H;
        const int nominal=2*(scale-8)+8;
        int prev=0,before=0,all=0,latest=0;
        if(i){
            prev=log8(strength(y+prior-H,H))-log8(H)-nominal;
            latest=log8(strength(y+prior-2,2))-log8(2)-nominal;
            all=log8(sum)-log8(prior)-nominal;
        }
        if(i>=2)before=log8(strength(y+prior-2*H,H))-log8(H)-nominal;
        auto left=[&](const Evidence& v){return i?v.current(i-1):0;};
        auto right=[&](const Evidence& v){return (i+1)*H<m?v.current(i+1):0;};
        int x[F]={scale-40,8*family,8*channel,4*(band-4),4*(int(std::bit_width(U(m)))-8),
             int((i*H*16)/m)-8,8*(i==0),8*((i+1)*H==m),
             prev,before,latest,all,
             same.current(i),left(same),right(same),
             down.current(i),left(down),right(down),
             opposite.current(i),left(opposite),right(opposite),
             down2.current(i),left(down2),right(down2)};
        Row out;
        for(int k=0;k<F;k++)out[k]=Tiny(std::clamp(x[k],-48,48));
        return out;
    }
};
}
