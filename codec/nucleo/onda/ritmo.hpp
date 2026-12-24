// PETAL. Se buscan divisores comunes de los retardos y se ajusta un período
// real por mínimos cuadrados. Hace falta coherencia a escala de una muestra.
// Es una fuente de candidatos, no una afirmación sobre el compás del tema.
#pragma once
#include "../memoria/motivos.hpp"
namespace onda::music {
struct Pulse {
    double samples=0;
    int hits=0;
    double quality=0;
    void fit(const std::vector<int>& d,int hz){
        const double lo=.195*hz,hi=2.75*hz;
        for(int t:d){
            if(t<lo || t>128*hi)continue;
            for(int div=1;div<=std::min(128,int(t/lo));div++){
                double p=double(t)/div;
                if(p>hi)continue;
                int support=0;
                double score=0;
                for(int pass=0;pass<3;pass++){
                    double xy=0,xx=0;
                    int prev=-1;
                    support=0;score=0;
                    for(int j:d){
                        int k=int(j/p+.5);
                        if(k<=0 || k==prev)continue;
                        double error=std::abs(j-k*p);
                        if(error>(pass==0?2.+.75*k/div:pass==1?2.5:1.25))continue;
                        prev=k;
                        xy+=double(k)*j;xx+=double(k)*k;
                        score+=1.-.02*fijo::log2(k)-.20*error;
                        support++;
                    }
                    if(support<5)break;
                    p=xy/xx;
                }
                if(support>=5 && score>quality && p>=lo && p<=hi){
                    samples=p;hits=support;quality=score;
                }
            }
        }
    }
    void add(std::vector<int>& d,int n)const{
        if(!hits)return;
        int end=std::min(n-1,memoria::MaxDelay);
        for(int j=1;j<=80;j++){
            int lag=int(std::lround(samples*j));
            if(lag>end)break;
            d.push_back(lag);
        }
        for(int j=1;j<=16;j++){
            int lag=int(std::lround(samples*j/4));
            if(lag<=end)d.push_back(lag);
        }
        memoria::unique(d);
    }
};
}
