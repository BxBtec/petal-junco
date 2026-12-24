// Una repetición puede quedar tapada por la batería en el ataque y
// reaparecer durante la caída. Puntuar subintervalos de potencia comparable
// amortigua el efecto del ataque sobre la selección de referencias.
#pragma once
#include "../memoria/motivos.hpp"
namespace onda::music {
namespace affinity {
constexpr int stride=128;
template<int type>
struct Product {
    Fuente x;
    int n;
    float weights[memoria::largest/stride];
    Product(Fuente src,int count):x(src),n(count){
        if constexpr(type){
            double mean=memoria::scalar(x,x,n)/n;
            double base=1.+.0001*mean;
            for(int j=0;j<n;j+=stride){
                int m=std::min(stride,n-j);
                double w=(mean+base)/(base+memoria::scalar(x+j,x+j,m)/m);
                weights[j/stride]=float(type==1?w:std::sqrt(w));
            }
        }
    }
    double operator()(int d,int e)const{
        auto a=x-d,b=x-e;
        if constexpr(!type)return memoria::scalar(a,b,n);
        double total=0;
        for(int j=0;j<n;j+=stride)
            total+=weights[j/stride]*memoria::scalar(a+j,b+j,std::min(stride,n-j));
        return total;
    }
    std::pair<double,double> scores(int d)const{
#if defined(__clang__)
#endif
        auto a=x-d;
        double aa=0,xa=0;
        for(int j=0;j<n;j+=(type?stride:n)){
            int t=type?std::min(n,j+stride):n;
            float u=0,v=0;
            for(int k=j;k<t;k++){
                float r=float(a[k]);
                u+=r*r;v+=r*float(x[k]);
            }
            float w=type?weights[j/stride]:1.f;
            aa+=w*u;xa+=w*v;
        }
        return {aa,xa};
    }
};
template<int type,int count>
inline memoria::Link select(onda::Fuente x,int pos,int n,const std::vector<int>& lags,
                            int hz,const memoria::Config& cfg,int radius){
    if(n<64 || !pos)return {};
    check(n<=memoria::largest,"La plantilla excede la duración permitida");
    Product<type> prod(x,n);
    double base=prod(0,0);
    if(!base)return {};
    memoria::Proposals<count> picks;
    auto test=[&](int d){
        if(d<=0 || d>memoria::MaxDelay || d>pos || d<cfg.seconds*hz)return;
        auto [xx,xy]=prod.scores(d);
        if(xy*xy*n>3*base*xx)picks.add(d,xx,xy);
    };
    for(int d:lags)test(d);
    if(!picks.n || picks.score[0]*n<base*17)return {};
    int top[5]{};
    int k=std::min(picks.n,5);
    std::copy_n(picks.d,k,top);
    for(int i=0;i<k;i++){
        for(int t=1;t<=radius;t++)for(int d:{top[i]-t,top[i]+t})
            if(std::find(picks.d,picks.d+picks.n,d)==picks.d+picks.n)test(d);
    }
    return memoria::choose_by(x,n,picks,base,1,cfg,prod);
}
}
inline memoria::Link match(const I* x,int pos,int n,const std::vector<int>& lags,
                           int hz,const memoria::Config& cfg){
    using namespace affinity;
    switch(cfg.match){
        case 1:return select<1,14>(x,pos,n,lags,hz,cfg,1);
        case 2:return select<2,14>(x,pos,n,lags,hz,cfg,1);
        case 3:return select<0,40>(x,pos,n,lags,hz,cfg,1);
        case 4:return select<1,40>(x,pos,n,lags,hz,cfg,4);
        case 5:return select<2,40>(x,pos,n,lags,hz,cfg,4);
        default:return memoria::search(x,pos,n,lags,hz,cfg);
    }
}
}
