#include <bit>
// Numeración reversible de niveles dispersos. Dos mapas en orden L, R.
// Los enteros leídos por el códec interior quedan cerca de x/4.
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <vector>

namespace niveles {
using I=int32_t;
using U=uint64_t;
using B=uint8_t;
using S=int16_t;
constexpr int prof=1<<24, centro=prof/2, tile=4096, paso=tile/4;
constexpr size_t palabras=prof/64;

inline bool admisible(const U* p) {
    for(size_t j=0;j<2*palabras;j+=tile/64){
        int n=0;
        for(int k=0;k<tile/64;k++)n+=std::popcount(p[j+k]);
        if(n>paso)return false;
    }
    return true;
}
template<bool inversa> bool tabla(const U* p,S* lut) {
    for(int j=0;j<prof;j+=tile){
        int faltan=0;
        for(int k=0;k<tile/64;k++)faltan+=std::popcount(p[j/64+k]);
        if(faltan>paso)return false;
        if(!faltan)continue;
        int anterior=-1;
        for(int k=0;k<tile/64;k++){
            U w=p[j/64+k];
            while(w){
                int original=64*k+std::countr_zero(w);
                int movido=std::clamp((original+2)/4,anterior+1,paso-faltan);
                if constexpr(inversa)lut[j/4+movido]=S(original-4*movido);
                else lut[j+original]=S(movido-original/4);
                anterior=movido;
                --faltan;
                w&=w-1;
            }
        }
    }
    return true;
}
inline U bit(I x){return U(1)<<(unsigned(x)&63);}
inline int pos(I x,int c){return int(c*palabras)+(x+centro)/64;}
}
extern "C" inline int empacar18(const int32_t* x,int n,uint8_t* mascara,uint64_t* p,int32_t* y){
    using namespace niveles;
    if(n<1||n>1073741823)return -1;
    std::vector<U> dos(2*palabras);
    std::fill_n(p,2*palabras,0);
    for(int i=0;i<2*n;i++){
        I v=x[i];
        if(v < -centro || v>=centro)return -1;
        int j=pos(v,i&1);
        dos[j]|=p[j]&bit(v);p[j]|=bit(v);
    }
    int grupos=(n+tile-1)/tile;
    std::fill_n(mascara,grupos,1);
    int activos=n;
    if(!admisible(p)){
        std::fill_n(p,2*palabras,0);
        activos=0;
        for(int j=0;j<grupos;j++){
            int a=j*tile,b=std::min(n,a+tile),cuenta[2]={};
            for(int i=2*a;i<2*b;i++)cuenta[i&1]+=bool(dos[pos(x[i],i&1)]&bit(x[i]));
            if(10*std::min(cuenta[0],cuenta[1])<9*(b-a)){
                mascara[j]=0; continue;
            }
            activos+=b-a;
            for(int i=2*a;i<2*b;i++)p[pos(x[i],i&1)]|=bit(x[i]);
        }
        if(activos<n/3 || !admisible(p))return 0;
    }
    // Reciclar la tabla de avance entre canales. Celdas sin nivel no se consultan.
    std::vector<S> lut(prof);
    for(int c=0;c<2;c++){
        if(!tabla<false>(p+c*palabras,lut.data()))return -1;
        for(int j=0;j<grupos;j++){
            int a=j*tile,b=std::min(n,a+tile);
            if(mascara[j]){
                for(int i=2*a+c;i<2*b;i+=2)y[i]=(x[i]>>2)+lut[x[i]+centro];
            }else{
                for(int i=2*a+c;i<2*b;i+=2)y[i]=x[i];
            }
        }
    }
    return activos;
}

extern "C" inline int restaurar18(int32_t* y,int n,const uint8_t* mascara,const uint64_t* p){
    using namespace niveles;
    if(n<1||n>1073741823)return -1;
    std::vector<S> lut(prof/2);
    if(!tabla<true>(p,lut.data())||!tabla<true>(p+palabras,lut.data()+prof/4))return -1;
    for(int a=0;a<n;a+=tile){
        if(!mascara[a/tile])continue;
        int b=std::min(n,a+tile);
        for(int i=2*a;i<2*b;i+=2){
            I l=y[i],r=y[i+1];
            if(l< -centro/4 || l>=centro/4 || r< -centro/4 || r>=centro/4)return -1;
            y[i]=4*l+lut[l+centro/4];
            y[i+1]=4*r+lut[prof/4+r+centro/4];
        }
    }
    return 0;
}
