// PETAL. Descriptor del bloque que reciben los predictores.
// El lector recibe el índice elegido, sin redes de selección ni FFT.
#pragma once
#include "../onda/grupos.hpp"
#include <cmath>
#include <array>
namespace onda::brujula {
using Row=std::array<float,64>;
inline Row describe(const I* x,int n,int stride,int rate,int kind,int a,int b,int overhead){
    // Se muestrean hasta 16 fragmentos espaciados. La distancia de los
    // dos últimos retardos equivale a 10 ms y a 1/200 s, respectivamente.
    Row f{};
    constexpr int windows=16,span=1536;
    const int width=std::min(span,n/windows);
    f[0]=stride==4;
    f[1]=rate/48000.f;f[2]=float(n)/G;
    f[3]=kind>0;f[4]=kind<0;
    f[5]=float(a-overhead)/n;
    f[6]=float(b-a)/n;
    f[7]=float(overhead)/n;
    if(width<64)return f;
    const int full=8*(stride/2-1),nearby=8;
    auto corr=[](double xy,double xx,double yy){
        return float(std::clamp(xy/std::sqrt((1.+xx)*(1.+yy)),-1.,1.));
    };
    // Modos de la pareja: nivel y primera, segunda y cuarta diferencias.
    for(int order=0;order<4;order++){
        double xx=0,yy=0,xy=0,peak=0,lo=1e15,hi=0,absolute=0,logarithm=0;
        double delays[2*nearby+1]{},energies[2*nearby+1]{},autocov[5]{},denom[5]{},num[5]{};
        int shifts[5]={16,64,192,std::max(1,rate/100),std::max(1,rate/200)};
        for(int j=0;j<windows;j++){
            int base=int((int64_t(n-width)*(2*j+1))/(2*windows));
            float v[2][span]{};
            for(int c=0;c<2;c++){
                for(int i=0;i<width;i++)v[c][i]=float(x[2*(base+i)+c]);
                for(int step=0;step<(order==3?4:order);step++)
                    for(int i=width-1;i>step;i--)v[c][i]-=v[c][i-1];
            }
            auto l=v[0],r=v[1];
            double power=0;
            for(int i=nearby+4;i<width-nearby;i++){
                const double u=l[i],w=r[i];
                xx+=u*u;yy+=w*w;xy+=u*w;
                absolute+=std::abs(u)+std::abs(w);
                peak=std::max(peak,std::max(std::abs(u),std::abs(w)));
                power+=u*u+w*w;
                for(int k=-nearby;k<=nearby;k++){
                    double y=r[i+k];delays[k+nearby]+=u*y;energies[k+nearby]+=y*y;
                }
            }
            for(int k=0;k<5;k++){
                double a=0,b=0,c=0;
                for(int i=4+shifts[k];i<width;i++){
                    double u=l[i]+r[i],w=l[i-shifts[k]]+r[i-shifts[k]];
                    a+=u*w;b+=u*u;c+=w*w;
                }
                autocov[k]+=a;num[k]+=b;denom[k]+=c;
            }
            double y=fijo::log2(1.+power/(width-4-2*nearby));
            hi=std::max(hi,y);lo=std::min(lo,y);logarithm+=y;
        }
        auto out=f.data()+8+14*order;
        double count=2.*windows*(width-4-2*nearby),total=1.+xx+yy;
        out[0]=float(.5*fijo::log2(total/count)-full);
        out[1]=float(.5*fijo::log2((1.+xx)/(1.+yy)));
        out[2]=corr(xy,xx,yy);
        out[3]=float(.5*fijo::log2(std::max(1.,total-2.*xy)/std::max(1.,total+2.*xy)));
        out[4]=float(absolute/std::sqrt(total*count));
        out[5]=float(fijo::log2(1.+peak*std::sqrt(count/total)));
        out[6]=float(hi-lo);
        out[7]=float(fijo::log2(1.+(xx+yy)*2./count)-logarithm/windows);
        for(int k=0;k<=nearby*2;k++)if(k!=nearby)
            out[8]=std::max(out[8],std::abs(corr(delays[k],xx,energies[k])));
        for(int k=0;k<5;k++)out[9+k]=std::abs(corr(autocov[k],num[k],denom[k]));
    }
    return f;
}
}
