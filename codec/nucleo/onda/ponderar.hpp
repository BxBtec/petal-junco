// PETAL. Los acordes y la instrumentación encima de un patrón pueden
// cambiar dentro de una ventana. El peso local se actualiza con el error
// de la combinación anterior. El lector sólo recibe los pesos enteros.
#pragma once
#include "../memoria/motivos.hpp"
#include "afinidad.hpp"
namespace onda::music {
using memoria::Link;
inline double cost_link(onda::Fuente x,int n,const Link& l,I* error){
    if(!l.k)return memoria::price(x,n);
    l.encode(x,error,n);
    return memoria::price(error,n)+8+8*l.k+14*(l.equal?1:l.k);
}
template<int K>
inline bool refit(onda::Fuente x,int n,const I* error,Link& link){
#if defined(__clang__)
#endif
    constexpr int unit=128;
    double cov[K][K+1]{};
    const I* y[K];
    for(int i=0;i<K;++i)y[i]=x-link.delay[i];
    // Un transitorio muy fuerte puede forzar el ajuste en detrimento de
    // varios milisegundos relativamente quietos. Darles el mismo peso en
    // log(varianza) aproxima el costo de las particiones de entropía.
    const double floor=.5+memoria::scalar(error,error,n)*.00001/n;
    for(int i=0;i<n;i+=unit){
        int t=std::min(unit,n-i);
        double s=1./(memoria::scalar(error+i,error+i,t)/t+floor);
        alignas(16) float b[K+1][unit];
        for(int k=0;k<=K;k++){auto a=(k<K?y[k]:x.p)+i;for(int j=0;j<t;j++)b[k][j]=float(a[j]);}
        for(int k=0;k<K;k++){for(int j=0;j<=k;j++)cov[k][j]+=s*double(fijo::producto(b[k],b[j],t));cov[k][K]+=s*double(fijo::producto(b[k],b[K],t));}
    }
    for(int k=0;k<K;k++){
        double ridge=.0000005*cov[k][k]+1.e-12;
        for(int j=0;j<k;j++){
            double val=cov[k][j];
            for(int g=0;g<j;g++)val-=cov[k][g]*cov[j][g];
            val*=cov[j][j];cov[k][j]=val;
            cov[k][k]-=val*val;cov[k][K]-=val*cov[j][K];
        }
        if(!(cov[k][k]>0))return false;
        cov[k][k]=1/std::sqrt(cov[k][k]+ridge);
        cov[k][K]*=cov[k][k];
    }
    double delta[K];
    link.equal=false;
    bool changed=false;
    for(int k=K-1;k>=0;k--){
        double u=cov[k][K];
        for(int j=k+1;j<K;j++)u-=cov[j][k]*delta[j];
        delta[k]=u*cov[k][k];
        int q=memoria::quant(delta[k]);
        changed|=link.gain[k]!=q;
        link.gain[k]=q;
    }
    return changed;
}
inline Link polish(onda::Fuente x,int n,Link v){
    if(!v.k)return v;
    Link champion=v;
    I r[memoria::largest];
    double best=cost_link(x,n,v,r);
    if(v.equal)for(int j=1;j<v.k;j++)v.gain[j]=v.gain[0];
    for(int pass=0;pass<4;++pass){
        bool changed=false;
        switch(v.k){
#define PETAL_COEFF(K) case K: changed=refit<K>(x,n,r,v);break
            PETAL_COEFF(1);PETAL_COEFF(2);PETAL_COEFF(3);PETAL_COEFF(4);PETAL_COEFF(5);
#undef PETAL_COEFF
        }
        if(!changed)break;
        double score=cost_link(x,n,v,r);
        if(score<best){champion=v;best=score;}
        else break;
    }
    return champion;
}
// Particiones de duración variable. La tabla de referencias se emite a
// la menor resolución y el compresor de descriptores reúne las idénticas.
struct Partition {
    const I* x;
    const std::vector<int>& candidates;
    int hz,unit;
    bool robust;
    memoria::Config cfg;
    double pick(Link* dst,int pos,int n)const{
        auto p=x+pos;
        Link parent=match(p,pos,n,candidates,hz,cfg);
        if(robust)parent=polish(p,n,parent);
        if(n<=unit){*dst=parent;I r[memoria::largest];return cost_link(p,n,parent,r);}
        I r[memoria::largest];
        double base=cost_link(p,n,parent,r);
        int multiple=std::bit_ceil(unsigned(n)/unit+unsigned(n%unit!=0));
        int half=unit*multiple/2;
        double parts=pick(dst,pos,half)+pick(dst+half/unit,pos+half,n-half)+7;
        if(parts<base)return parts;
        std::fill_n(dst,(n+unit-1)/unit,parent);
        return base;
    }
};
}
