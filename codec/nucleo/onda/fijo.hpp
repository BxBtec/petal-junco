// Cuentas que dan lo mismo en cualquier máquina: sólo sumas, productos, divisiones y raíces de IEEE 754, en un orden
// escrito a mano. La biblioteca matemática de cada sistema redondea distinto, así que logaritmos y potencias van acá.
// Se compila con -ffp-contract=off: sin eso, ARM junta producto y suma con un solo redondeo y x86 no.
#pragma once
#include <bit>
#include <cstdint>
#include <cstring>
#include <cmath>
#include <complex>
#include <type_traits>
namespace fijo {
inline double log2_(double x){
    if(!(x>0))return x==0?-HUGE_VAL:NAN;
    std::uint64_t u=std::bit_cast<std::uint64_t>(x);int e=0;
    if(!(u>>52)){x*=0x1p54;u=std::bit_cast<std::uint64_t>(x);e=-54;}
    if((u>>52)==2047)return x;
    e+=int(u>>52)-1023;double m=std::bit_cast<double>((u&((1ull<<52)-1))|(1023ull<<52));
    if(m>1.4142135623730951){m*=.5;e++;}
    // log(m)=2*atanh(s), con |s|<0,1716.
    const double s=(m-1)/(m+1),t=s*s;
    double p=1./19;
    p=p*t+1./17;p=p*t+1./15;p=p*t+1./13;p=p*t+1./11;p=p*t+1./9;p=p*t+1./7;p=p*t+1./5;p=p*t+1./3;p=p*t+1.;
    return double(e)+s*p*2.8853900817779268;
}
inline double exp2_(double x){
    if(x!=x)return x;
    if(x>1023)return HUGE_VAL;
    if(x<-1000)return 0;
    const double k=std::floor(x+.5),r=(x-k)*0.69314718055994531;double p=1,t=1;
    double c[15];c[0]=1;for(int i=1;i<15;i++)c[i]=c[i-1]/i;
    p=c[14];for(int i=13;i>=0;i--)p=p*r+c[i];(void)t;
    return p*std::bit_cast<double>(std::uint64_t(1023+std::int64_t(k))<<52);
}
template<class T> using Real=std::conditional_t<std::is_same_v<T,float>,float,double>;
template<class T> inline Real<T> log2(T x){return Real<T>(log2_(double(x)));}
template<class T> inline Real<T> exp2(T x){return Real<T>(exp2_(double(x)));}
template<class T> inline Real<T> log(T x){return Real<T>(log2_(double(x))*0.69314718055994531);}
template<class T> inline Real<T> log10(T x){return Real<T>(log2_(double(x))*0.30102999566398120);}
template<class T> inline Real<T> exp(T x){return Real<T>(exp2_(double(x)*1.4426950408889634));}
template<class T> inline Real<T> tanh(T x){const double e=exp2_(double(x)*2.8853900817779268);return Real<T>(e>1e300?1.:(e-1)/(e+1));}
inline double pow(double a,double b){return exp2_(b*log2_(a));}
// Seno y coseno por reducción a un octavo de vuelta y series; alcanza para ángulos de hasta unos miles de vueltas.
inline void circulo(double x,double& s,double& c){
    const double k=std::floor(x*0.63661977236758134+.5),r=(x-k*1.5707963267341256)-k*6.0771005065061922e-11,t=r*r;
    double a=-1./1307674368000,b=-1./87178291200;
    a=a*t+1./6227020800;a=a*t-1./39916800;a=a*t+1./362880;a=a*t-1./5040;a=a*t+1./120;a=a*t-1./6;a=r+r*t*a;
    b=b*t+1./479001600;b=b*t-1./3628800;b=b*t+1./40320;b=b*t-1./720;b=b*t+1./24;b=b*t-1./2;b=1+t*b;
    const int q=int(std::int64_t(k)&3);s=q&1?b:a;c=q&1?a:b;if(q==2||q==3)s=-s;if(q==1||q==2)c=-c;
}
template<class T> inline Real<T> sin(T x){double s,c;circulo(double(x),s,c);return Real<T>(s);}
template<class T> inline Real<T> cos(T x){double s,c;circulo(double(x),s,c);return Real<T>(c);}
template<class R,class T> inline std::complex<R> polar(R m,T x){double s,c;circulo(double(x),s,c);return {R(m*c),R(m*s)};}
inline float juntar(const float* s){return ((s[0]+s[4])+(s[2]+s[6]))+((s[1]+s[5])+(s[3]+s[7]));}
// Producto interno con ocho sumas parciales: entra justo en dos registros de cuatro.
inline float producto(const float* __restrict a,const float* __restrict b,int n){
    float s[8]{};int i=0;
    for(;i+8<=n;i+=8)for(int k=0;k<8;k++)s[k]+=a[i+k]*b[i+k];
    for(;i<n;i++)s[i&7]+=a[i]*b[i];
    return juntar(s);
}
}
