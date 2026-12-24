// Predicción entre canales sobre las innovaciones blanqueadas.
// El centro ya se conoce cuando se reconstruye la diferencia.
#pragma once
#include "lpc.hpp"
namespace onda::stereo {
constexpr int W=12,A=2*W+1;
struct Model{
    int mode=0,shift=0;
    I q[A]{};
    static constexpr int size[5]={0,1,5,13,25};
    int taps()const{return size[mode];}
    template<class Sink>
    void write(Sink& bits)const{
        bits.put(mode,3);
        if(!mode)return;
        bits.put(shift,5);
        for(int i=0;i<taps();i++)bits.put(B(q[i]),8);
    }
    template<class Source>
    void read(Source& bits){
        mode=int(bits.take(3));check(mode<=4,"Orden de cruce inválido");
        if(!mode)return;
        shift=bits.take(5);
        for(int i=0;i<taps();++i)q[i]=int8_t(bits.take(8));
    }
    template<int M,bool Inv>
    void filter(I* r,int n)const{
        constexpr int k=M/2;
        if(n<M)return;
        int64_t bias=(1LL<<shift)>>1;
        I* y=r+n;
        for(int i=k;i<n-k;i++){
            int64_t s=bias;
            #pragma GCC unroll 25
            for(int j=0;j<M;j++)s+=int64_t(q[j])*r[i+j-k];
            U pred=U(s>>shift);
            y[i]=I(Inv?U(y[i])+pred:U(y[i])-pred);
        }
    }
    template<bool Inv>
    void apply(I* r,int n)const{
        switch(mode){
            case 1:filter<1,Inv>(r,n);break;
            case 2:filter<5,Inv>(r,n);break;
            case 3:filter<13,Inv>(r,n);break;
            case 4:filter<25,Inv>(r,n);break;
        }
    }
};
inline double prod(const float* x,const float* y,int n){
#if defined(__clang__)
#endif
    return double(fijo::producto(x,y,n));
}
inline Model fit(const I* x,int n,int maxmode,bool balanced){
#if defined(__clang__)
#endif
    Model model;
    if(n<128 || !maxmode)return model;
    int taps=Model::size[maxmode],span=taps/2;
    alignas(64) float tmp[N+2*W],b[N];
    float* a=tmp+W;
    std::fill_n(tmp,W,0.f);std::fill_n(a+n,W,0.f);
    for(int i=0;i<n;i++){a[i]=float(x[i]);b[i]=float(x[i+n]);}
    if(balanced){
        for(int i=0;i<n;i+=256){
            int m=std::min(256,n-i);
            double norm=std::sqrt(m/(prod(a+i,a+i,m)+prod(b+i,b+i,m)+m));
            for(int j=i;j<i+m;++j){a[j]*=float(norm);b[j]*=float(norm);}
        }
    }
    double R[A],T[A];
    const double var=prod(b,b,n);
    R[0]=prod(a,a,n);
    if(R[0]<=1.e-9||var<=1.e-9)return model;
    for(int j=-span;j<=span;j++)T[j+W]=prod(a+j,b,n);
    double est=0;
    for(int j=-span;j<=span;j++)est+=T[j+W]*T[j+W];
    if(est*n<20*R[0]*var)return model;
    for(int j=1;j<taps;j++)R[j]=prod(a+j,a,n-j);
    double Lc[A][A],u[A],beta[A];
    double best=0.,gain=0.;
    int lags[A],winner=0;
    for(int i=0;i<taps;i++){
        int lag=i&1?-(i+1)/2:i/2;
        lags[i]=lag;
        double e=T[W+lag],v=R[0]*1.0005;
        for(int j=0;j<i;j++){
            double z=R[std::abs(lag-lags[j])];
            for(int k=0;k<j;k++)z-=Lc[i][k]*Lc[j][k];
            z*=Lc[j][j];Lc[i][j]=z;
            e-=z*u[j];v-=z*z;
        }
        Lc[i][i]=1/std::sqrt(std::max(v,.00001*R[0]));
        u[i]=e*Lc[i][i];gain+=u[i]*u[i];
        int d=i==0?1:i==4?2:i==12?3:i==24?4:0;
        if(d){
            double bits=-.5*n*fijo::log2(std::max(1.-gain/var,1.e-8))-8*(i+1)-6;
            if(bits>best){best=bits;winner=i+1;model.mode=d;}
        }
    }
    if(winner){
        double peak=0;
        for(int i=winner-1;i>=0;--i){
            double v=u[i];
            for(int j=i+1;j<winner;j++)v-=Lc[j][i]*beta[j];
            beta[i]=std::clamp(v*Lc[i][i],-127.,127.);
            peak=std::max(peak,std::abs(beta[i]));
        }
        model.shift=std::clamp(std::ilogb(127./std::max(1.e-8,peak)),0,24);
        for(int i=0;i<winner;i++)model.q[winner/2+lags[i]]=I(std::round(beta[i]*(1<<model.shift)));
    }
    return model;
}
}
