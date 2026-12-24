// Buscar una extensión del pico que sea más predecible. Todos los enteros
// sobre el límite positivo tienen la misma imagen al volver a PCM16.
#pragma once
#include "../onda/pcm.hpp"
#include <cmath>
namespace onda::picos {
inline I recortar(I v){return std::clamp(v,I(-32768),I(32767));}
inline bool borde(I v){return v==32767 || v==-32768;}
inline int contar(const I* x,int n){
    int cuenta=0;
    for(int i=0;i<2*n;i++)cuenta+=borde(x[i]);
    return cuenta;
}
inline bool candidato(const I* x,U n,U stride){
    if(stride!=4 || n<128)return false;
    auto topes=contar(x,int(n));
    return topes>=8 && U(topes)*200>=n;
}
inline bool monofonico(const I* x,U n,U stride){
    if(stride!=4 || n<128)return false;
    for(U j=0;j<n;j+=13)if(std::abs(x[2*j]-x[2*j+1])>4)return false;
    return true;
}
inline void suavizar(I* y,const I* x,int n,int orden){
    // Descenso por coordenadas de la potencia de la diferencia de orden
    // uno a cuatro. Las únicas coordenadas libres son muestras al tope.
    static const double c[][4]={{0,0,0,0},{.5,0,0,0},{4./6,-1./6,0,0},
        {15./20,-6./20,1./20,0},{56./70,-28./70,8./70,-1./70}};
    std::vector<int> indices;
    for(int j=2*orden;j<2*n-2*orden;j++)if(borde(x[j]))indices.push_back(j);
    for(int it=0;it<12;it++)for(int i=0;i<int(indices.size());i++){
        auto j=indices[it%2?indices.size()-1-i:i];
        double a=0;
        for(int h=1;h<=orden;h++)a+=c[orden][h-1]*(y[j-2*h]+y[j+2*h]);
        auto v=I(std::lround(std::clamp(a,-131072.,131071.)));
        y[j]=x[j]>0?std::max(v,x[j]):std::min(v,x[j]);
    }
}
inline void extender(I* y,const I* x,int n,int modelo){
    std::copy_n(x,2*n,y);
    if(!modelo)return;
    for(int ch=0;ch<2;ch++)for(int i=0;i<n;){
        int t=i++;
        I limite=x[2*t+ch];
        if(!borde(limite))continue;
        while(i<n && x[2*i+ch]==limite)++i;
        if(t<2 || i+1>=n || i-t>192)continue;
        double signo=limite>0?1.:-1.;
        auto r=[&](int j){return signo*(x[2*j+ch]-limite);};
        double u=r(t-1),v=r(i);
        double a=std::max(0.,u-r(t-2)),b=std::max(0.,v-r(i+1));
        int len=i-t+1;
        if(modelo==2){a=.5*(a-u);b=.5*(b-v);}
        if(modelo==3){a*=.65;b*=.65;}
        if(modelo==4){a=std::max(-u,a);b=std::max(-v,b);}
        for(int j=t;j<i;j++){
            double z=double(j-t+1)/len,h=1.-z;
            double extra=(1+2*z)*h*h*u+(1+2*h)*z*z*v+z*h*len*(a*h+b*z);
            if(modelo==5)extra=std::min(u+len*z*a,v+len*h*b);
            if(modelo==6)extra=z*h*len*(a+b)*.5+(h*u+z*v);
            if(modelo>=10)extra=0;
            y[2*j+ch]=limite+I(signo*std::lround(std::clamp(extra,0.,98303.)));
        }
    }
    if(modelo>=7)suavizar(y,x,n,2+(modelo-7)%3);
}
// El indicador se guarda una sola vez. La historia de los enlaces conserva
// la extensión hasta que se prepara el WAV de salida.
inline constexpr U marca=64;
inline bool probar(I* x,int n,int modo){
    constexpr int parte=262144;
    auto total=contar(x,n);
    if(total<32 || 250LL*total<2LL*n)return false;
    std::unique_ptr<I[]> y(new I[2*parte]);
    for(int i=0;i<n;i+=parte){
        int m=std::min(n-i,parte);
        extender(y.get(),x+2*i,m,modo);
        std::copy_n(y.get(),2*m,x+2*i);
    }
    return true;
}
}
