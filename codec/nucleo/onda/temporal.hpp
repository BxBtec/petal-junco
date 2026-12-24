// Un instrumento puede entrar a mitad de un bloque. El costo local decide
// si vale la pena enviar un modelo nuevo para cada mitad, hasta 512 pares.
#pragma once
#include "lpc.hpp"
namespace onda::tiempo {
constexpr int minlen=512;
static_assert(N==minlen*8);
inline double cost(const I* r,int n,const Predictor& p){
#if defined(__clang__)
#endif
    int bits=8;
    for(int j=0;j<p.n;j++)bits+=qcost(j,p.q[j]);
    double rate=bits;
    for(int a=0;a<n;a+=64){
        int m=std::min(64,n-a);
        double e=0;{double s[4]{};int i=a;for(;i+4<=a+m;i+=4)for(int h=0;h<4;h++)s[h]+=double(r[i+h])*double(r[i+h]);for(;i<a+m;i++)s[0]+=double(r[i])*r[i];e=(s[0]+s[2])+(s[1]+s[3]);}
        rate+=.5*m*fijo::log2(.125+e/m);
    }
    return rate;
}
}
#ifdef PETAL_UNISONO
#include "../ruta/unisono/bosque.hpp"
#endif
namespace onda::tiempo {
struct Search {
    Predictor pred[16];
    bool branch[16]{};
    alignas(64) I r[4][N],trial[N];
    int order,mode;
    Search(int k,int type):order(std::min(k,48)),mode(type){}
    double choose(I* x,int n,int i,int level,int offset){
#ifdef PETAL_UNISONO
        if(mode==64)return petal::ruta::ramas::atajo::seleccionar(
            *this,x,n,i,level,offset,petal::ruta::ramas::bosque::config(64));
#endif
        auto dst=r[level]+offset;
        auto& p=pred[i];
        double best=1.e100;
        if(n<=minlen || mode!=4){
            p=fit(x,n,order);
            predict<false>(x,dst,n,p);
            best=cost(dst,n,p);
            if((mode==2 || mode==3) && n>=minlen && p.n){
                auto q=fit(x,n,order,dst);
                predict<false>(x,trial,n,q);
                double score=cost(trial,n,q);
                if(score<best){
                    best=score;p=q;
                    std::memcpy(dst,trial,4*n);
                }
            }
        }
        if(n<=minlen)return best;
        if(mode!=2){
            int a=n/2;
            double score=choose(x,a,i*2,level+1,offset);
            score+=choose(x+a,n-a,i*2+1,level+1,offset+a);
            if(score<best){
                branch[i]=true;
                std::memcpy(dst,r[level+1]+offset,4*n);
                best=score;
            }
        }
        return best+1;
    }
    template<class Sink>
    void write(Sink& info,int n,int id)const{
        if(n>minlen)info.put(branch[id],1);
        if(!branch[id]){info.model(pred[id]);return;}
        write(info,n/2,id*2);write(info,n-n/2,id*2+1);
    }
};
template<class Sink>
inline void analyze(I* x,I* r,int n,int order,int mode,Sink& info){
    Search s(order,mode);
    s.choose(x,n,1,0,0);
    s.write(info,n,1);
    std::memcpy(r,s.r[0],4*n);
}
// El reproductor no ejecuta la búsqueda ni conoce la política del codificador.
template<class Source>
inline void restore(I* x,I* r,int n,Source& v){
    if(n>minlen && v.take(1)){
        int a=n/2;
        restore(x,r,a,v);restore(x+a,r+a,n-a,v);
    }else{
        auto p=v.model();
        predict<true>(x,r,n,p);
    }
}
}
