// Estimación del costo por octavas de una predicción con retardos enteros.
// El lector sólo ve pesos temporales Q11 en el formato de motivos de Onda.
#pragma once
#include "../onda/repeticion.hpp"
#include "huellas.hpp"
#include <array>
#include <cmath>

namespace petal::ruta::octavas {
using memoria::Link;
constexpr int P=memoria::P,D=P+1,J=5,L=128;
using Vector=std::array<double,D>;
using Matriz=std::array<Vector,D>;
struct Config {
    int tipo=0; // 1 ganancias, 2 añade un par simétrico, 3 dos pares si caben
    int porciones=4;
    int iterar=2;
    double margen=3.;
    double regular=.0008;
    bool descartar=false;
};
struct Respuesta {
    Link enlace;
    float beneficio=0;
    int tipo=0;
};
inline double producto(const float* x,const float* y,int n){
#if defined(__clang__)
#endif
    float r=0;
    for(int i=0;i<n;i++)r+=x[i]*y[i];
    return r;
}
// Predicción lineal sobre los impares y levantamiento de los pares.
// El borde de cada recorte se prolonga por reflexión. La última octava
// usa una diferencia adicional para que el nivel constante no la domine.
inline void transformar(float* x,float* y){
    alignas(64) float aux[L];
    float* p=x;
    float* q=aux;
    int inicio=0;
    for(int n=L/2;n>=L/16;n/=2){
        auto h=y+inicio;
        for(int i=0;i<n-1;i++)h[i]=p[2*i+1]-.5f*(p[2*i]+p[2*i+2]);
        h[n-1]=p[2*n-1]-p[2*n-2];
        q[0]=p[0]+.5f*h[0];
        for(int i=1;i<n;i++)q[i]=p[2*i]+.25f*(h[i-1]+h[i]);
        inicio+=n;
        std::swap(p,q);
    }
    y[inicio]=0;
    for(int i=1;i<L/16;i++)y[inicio+i]=p[i]-p[i-1];
}
template<int canal>
inline int valor(const I* x,int i){
    if constexpr(canal)return x[2*i]-x[2*i+1];
    return x[2*i]+x[2*i+1];
}
template<int canal>
inline void tomar(const I* x,int n,int partes,int delta,float* y){
    alignas(64) float tmp[L];
    for(int k=0;k<partes;k++){
        int begin=2+(n-L-4)*(2*k+1)/(2*partes);
        const I* p=x+2*begin;
        if(delta){
            for(int i=0;i<L;i++)tmp[i]=float(valor<canal>(p,i-delta)+valor<canal>(p,i+delta)-2*valor<canal>(p,i));
        }else{
            for(int i=0;i<L;i++)tmp[i]=float(valor<canal>(p,i));
        }
        float cortes[L];transformar(tmp,cortes);
        int off=0;
        for(int j=0;j<J;j++){
            int m=L>>std::min(j+1,J-1);
            std::copy_n(cortes+off,m,y+partes*off+k*m);
            off+=m;
        }
    }
}
struct Ajuste {
    Matriz c[J]{};
    int n=0;
    int partes=0;
    template<int canal>
    void medir(const I* x,const Link& v,int m,int k,int muestras){
        partes=std::min(muestras,m/L);
        n=k;
        alignas(64) float datos[D][L*16];
        tomar<canal>(x,m,partes,0,datos[0]);
        for(int i=0;i<v.k;i++)tomar<canal>(x-2*v.delay[i],m,partes,0,datos[i+1]);
        for(int i=v.k;i<k;i++)tomar<canal>(x-2*v.delay[0],m,partes,i-v.k+1,datos[i+1]);
        int p=0;
        for(int j=0;j<J;j++){
            int r=partes*(L>>std::min(j+1,J-1));
            for(int a=0;a<=n;a++)for(int b=0;b<=a;b++){
                auto z=producto(datos[a]+p,datos[b]+p,r);
                c[j][a][b]=c[j][b][a]=z;
            }
            p+=r;
        }
    }
    static double masa(int j){return 1./(1<<std::min(j+1,J-1));}
    double energia(int j,const Vector& w,int k)const{
        const auto& a=c[j];
        double r=a[0][0];
        for(int i=1;i<=k;i++){
            double t=-2.*a[i][0]+w[i]*a[i][i];
            for(int h=1;h<i;h++)t+=2.*w[h]*a[i][h];
            r+=w[i]*t;
        }
        double piso=.5*L*partes*masa(j);
        return std::max(0.,r)+piso+1e-6*a[0][0];
    }
    double costo(const Vector& w,int k)const{
        double r=0;
        for(int j=0;j<J;j++)r+=masa(j)*fijo::log2(energia(j,w,k));
        return r;
    }
    bool resolver(Vector& w,const Vector& centro,int k,double regular)const{
        Matriz s{};
        for(int j=0;j<J;j++){
            double f=masa(j)/energia(j,w,k);
            for(int i=1;i<=k;i++)for(int p=0;p<=i;p++)s[i][p]+=c[j][i][p]*f;
        }
        for(int i=1;i<=k;i++){
            double r=regular*(1.+s[i][i]);
            s[i][i]+=r;s[i][0]+=r*centro[i];
            // Factoriza, reduce la columna objetivo y resuelve Lz = b.
            for(int t=1;t<=i;t++){
                for(int p=1;p<t;p++)s[i][t]-=s[i][p]*s[t][p];
                if(t<i){
                    s[i][t]/=s[t][t];s[i][0]-=s[i][t]*s[t][0];
                }else{
                    if(!(s[i][i]>1e-12))return false;
                    s[i][i]=std::sqrt(s[i][i]);s[i][0]/=s[i][i];
                }
            }
        }
        for(int i=k;i>=1;i--){
            double t=s[i][0];
            for(int p=i+1;p<=k;p++)t-=s[p][i]*w[p];
            w[i]=t/s[i][i];
            if(!std::isfinite(w[i]) || std::abs(w[i])>4.)return false;
        }
        return true;
    }
};
inline bool convertir(const Link& v,Vector& w,int k,Link& r){
    // El par simétrico aplica h*(y[t-1]+y[t+1]-2*y[t]).
    // La respuesta resultante es g - 2h(1-cos ω). El mismo formato admite
    // un segundo ajuste con cos(2ω) cuando la referencia es única.
    auto sumar=[&](int d,int q){
        if(!q)return true;
        for(int i=0;i<r.k;i++)if(r.delay[i]==d){
            r.gain[i]+=q;return true;
        }
        if(r.k>=P)return false;
        r.delay[r.k]=d;r.gain[r.k++]=q;return true;
    };
    for(int i=1;i<=k;i++){
        int q=memoria::quant(w[i]);w[i]=double(q)/memoria::Unit;
        if(i<=v.k){
            if(!sumar(v.delay[i-1],q))return false;
        }else{
            int d=v.delay[0],h=i-v.k;
            if(!sumar(d,-2*q) || !sumar(d-h,q) || !sumar(d+h,q))return false;
        }
    }
    int total=0;
    for(int i=0;i<r.k;i++){
        if(std::abs(r.gain[i])>8191)return false;
        if(!r.gain[i])continue;
        r.gain[total]=r.gain[i];r.delay[total++]=r.delay[i];
    }
    r.k=total;
    r.equal=total>1 && std::all_of(r.gain+1,r.gain+total,[&](int q){return q==r.gain[0];});
    return r.k;
}
template<int canal>
inline Respuesta revisar(const I* x,int inicio,int m,const Link& v,const Config& cfg){
    Respuesta r{v,0,0};
    if(!v.k || !cfg.tipo || m<L+4)return r;
    int extra=std::min({cfg.tipo-1,(P-v.k)/2,v.delay[0]-1,
                        inicio-v.delay[0],demora_max-v.delay[0]});
    if(extra<0)return r;
    Ajuste a;
    a.medir<canal>(x,v,m,v.k+extra,cfg.porciones);
    Vector base{};
    for(int j=1;j<=v.k;j++)base[j]=double(v.delta(j-1))/memoria::Unit;
    double ref=a.costo(base,v.k);
    if(cfg.descartar){
        double b=(ref-a.costo({},0))*(m/16.)+5*v.k;
        if(b>cfg.margen)r={{},float(b),-1};
    }
    for(int k=v.k;k<=v.k+extra;k++){
        Vector w=base;
        bool ok=true;
        for(int j=0;j<cfg.iterar;j++){
            if(!a.resolver(w,base,k,cfg.regular)){ok=false;break;}
        }
        if(!ok)continue;
        Link nuevo;
        if(!convertir(v,w,k,nuevo))continue;
        double beneficio=(ref-a.costo(w,k))*(m/16.)-5*(nuevo.k-v.k);
        if(beneficio>std::max<double>(cfg.margen,r.beneficio))r={nuevo,float(beneficio),k-v.k+1};
    }
    return r;
}
}
