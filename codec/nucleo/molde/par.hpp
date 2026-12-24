// PETAL. En el modo de centro exacto, la paridad del lateral completa
// el medio bit del centro. El cruce conserva los decimales hasta la salida.
#pragma once
#include "../memoria/motivos.hpp"
namespace onda::molde {
struct Exact {
    L mid,side;
    template<class F>
    static Exact from(const memoria::Link* v,int pos,const F& read){
        L x[2]{};
        for(int c=0;c<2;c++){
            int sum=0;
            for(int j=0;j<v[c].k;j++){
                int i=pos-v[c].delay[j];
                I d=read(i,1);
                I part=c?d:2*read(i,0)+(d&1);
                int gain=v[c].delta(j);
                x[c]+=L(gain)*part;
                sum+=gain;
            }
            // Si varias copias intentan sumar uno, corregir el redondeo
            // de los coeficientes. También admite inversión de polaridad.
            int den=std::abs(sum);
            if(den!=memoria::Unit && std::abs(den-memoria::Unit)<=4)
                x[c]=x[c]*memoria::Unit/den;
        }
        return {x[0],x[1]};
    }
    std::pair<U,U> render(int bits)const{
        int shift=memoria::Frac+1+bits;
        L h=L(1)<<(shift-1);
        return {U((mid+side+h)>>shift),U((mid-side+h)>>shift)};
    }
};
template<class F>
inline std::pair<U,U> blend(const memoria::Link* ref,const memoria::Link* previous,
                           int pos,int t,int length,const F& read){
    auto e=Exact::from(ref,pos,read);
    if(t>=length)return e.render(0);
    auto a=Exact::from(previous,pos,read);
    e.mid=e.mid*(t+1)+a.mid*(length-1-t);
    e.side=e.side*(t+1)+a.side*(length-1-t);
    return e.render(std::countr_zero(U(length)));
}
}
