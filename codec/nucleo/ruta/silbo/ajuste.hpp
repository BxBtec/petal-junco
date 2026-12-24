// Ajuste LPC del escritor. El archivo sólo contiene los coeficientes enteros.
#pragma once
#include "../../onda/lpc.hpp"
namespace petal::ruta::silbo::ajuste {
using namespace onda;
inline thread_local int opcion=0;

// La cuantización de Onda usa intervalos uniformes dentro de cada exponente.
// Para 1-|v| en [2^-14, 1] se pueden leer directamente de la mantisa.
inline int indice(double v){
    double t=1.-std::min(std::abs(v),1.-0x1p-14);
    D u=std::bit_cast<D>(t);
    int e=1022-int(u>>52);
    D m=(D(1)<<52)-(u&((D(1)<<52)-1));
    int corte=e<5?48:49;
    int q=(e<5?e*16:80+(e-5)*8)+int((m+(D(1)<<(corte-1)))>>corte);
    return v<0?-std::min(127,q):std::min(127,q);
}

template<int M>
inline Predictor estimar(const I* x,int n,int order,int estimation){
#if defined(__clang__)
#endif
    if constexpr(!M)return fit(x,n,order,nullptr,estimation);
    if(!estimation || estimation>6 || n!=N || order>48 || (order&3))
        return fit(x,n,order,nullptr,estimation);
    Predictor p;
    const int m=order;
    if(m<4)return p;
    alignas(64) double tmp[N+K],R[K+4],D0[K+4],E0[2*K+4],coef[2][K+4];
    double* z=tmp+K;
    sondeo::measure(x,n,m,z,R,estimation);
    if(R[0]<1.)return p;
    double* a=coef[0];a[0]=1.;
    double* e=E0+K;
    double u=R[0],w=R[0]+z[-1]*z[-1]-z[n-1]*z[n-1];
    std::copy_n(R,m+1,D0);
    e[0]=R[1];
    for(int j=1;j<=m;j++)e[j]=R[j-1]+z[-1]*z[-j]-z[n-1]*z[n-j];
    const double floor=std::max(.10*n,R[0]*1.e-13);
    constexpr bool ordinario=M==1;
    double best=ordinario?.5*n*fijo::log2(u+floor):u+floor;
    static const auto factor=[](){
        std::array<double,16*48+1> f{};
        for(int j=0;j<int(f.size());j++)f[j]=fijo::exp2(2.*j/N);
        return f;
    }();
    int meta=0;
    for(int k=1;k<=m;k++){
        double v=0;
        for(int j=0;j<k;j++)v+=a[j]*D0[k-j];
        if(!(u>0 && w>0 && std::abs(v)<=1.001*std::sqrt(u*w)))break;
        int q=indice(2.*v/(u+w));
        p.q[k-1]=int8_t(q);
        double c=double(reflection(q))*0x1p-21;
        double u1=u+c*(w*c-2*v),w1=w+c*(u*c-2*v);
        meta+=qcost(k-1,q);
        double error=std::max(0.,u1)+floor;
        double score=ordinario?.5*n*fijo::log2(error)+meta:error*factor[meta];
        if(score<best){p.n=k;best=score;}
        if(k==m || u1<floor*.001)break;
        if constexpr(M==3)if(k-p.n>=6 && k>=8)break;
        if constexpr(M==4)if(k-p.n>=4 && k>=8)break;
        // Se prepara la siguiente fila en el otro búfer. Las correcciones de
        // ambas puntas consumen los mismos pesos que se guardan para la fila.
        double* siguiente=coef[k&1];
        siguiente[0]=1.;siguiente[k]=-c;
        double left=z[-k-1],right=z[n-k-1],e0=R[k+1];
        for(int j=1;j<k;j++){
            double g=a[j]-c*a[k-j];
            siguiente[j]=g;
            left+=g*z[j-k-1];right+=g*z[n+j-k-1];e0+=g*R[k+1-j];
        }
        left-=c*z[-1];right-=c*z[n-1];e0-=c*R[1];a=siguiente;
        // Desplazar el inicio de e deja las dos salidas en el mismo índice
        // que sus dos entradas. El recorrido se vectoriza sin dependencia.
        D0[m]-=c*e[m];
        for(int j=0;j<m;j++){
            double f=D0[j],b=e[j];
            D0[j]=f-c*b;
            e[j]=b-c*f+left*z[-j-1]-right*z[n-j-1];
        }
        *--e=e0;
        u=u1;w=w1+left*left-right*right;
    }
    if(!expand(p))p={};
    return p;
}
inline Predictor probar(const I* x,int n,int order,int estimation){
    switch(opcion){
        case 1:return estimar<1>(x,n,order,estimation);
        case 2:return estimar<2>(x,n,order,estimation);
        case 3:return estimar<3>(x,n,order,estimation);
        case 4:return estimar<4>(x,n,order,estimation);
        default:return estimar<0>(x,n,order,estimation);
    }
}
}
