// Estadísticos del primer ajuste LPC. Se reutilizan las energías de los
// tramos con que se presupuesta el costo de transmitir las innovaciones.
#pragma once
#include "../../onda/temporal.hpp"

namespace petal::ruta::ramas {
using namespace onda;
struct Datos {
    static constexpr int cantidad=24;
    float f[cantidad]{};
};
template<bool detalle>
inline double observar(const I* x,const I* r,int n,const Predictor& p,Datos& out){
#if defined(__clang__)
#endif
    int meta=8;
    for(int j=0;j<p.n;j++)meta+=qcost(j,p.q[j]);
    double rate=meta,e_total=0,pico=0,minimo=1.e300,mitades[2]{},bloques[4]{};
    double suma=0,cuadrado=0;
    float energia=0;
    double corr[8]{},diferencia[8]{},potencia[8]{},cuartos[4][8]{};
    int puntos=0;
    for(int a=0;a<n;a+=64){
        int m=std::min(64,n-a);
        double e=0;
        for(int i=a;i<a+m;i++)e+=double(r[i])*r[i];
        double logpot=fijo::log2(.125+e/m);
        rate+=.5*m*logpot;
        e_total+=e;
        pico=std::max(pico,e/m);
        minimo=std::min(minimo,e/m);
        mitades[a>=n/2]+=e;
        bloques[4*a/n]+=e;
        suma+=m*logpot;cuadrado+=m*logpot*logpot;
        if constexpr(detalle){
            for(int j=a;j<a+m;j++)energia+=float(x[j])*x[j];
            if(m<32)continue;
            double esc=1./(e+.125*m);
            const int lag[8]={1,2,3,4,5,6,8,12};
            for(int t=0;t<8;t++){
                float v=0;
                for(int i=a+12;i<a+m;i++)v+=float(r[i])*r[i-lag[t]];
                double z=v*esc;
                corr[t]+=z;
                diferencia[t]+=a<n/2?-z:z;
                potencia[t]+=z*z;
                cuartos[4*a/n][t]+=z;
            }
            puntos++;
        }
    }
    double media=e_total/n+.125;
    auto f=out.f;
    f[0]=n/4096.f;
    f[1]=p.n/48.f;
    f[2]=meta/128.f;
    f[3]=float(fijo::log2(media));
    f[4]=float(f[3]-suma/n);
    f[5]=float((pico+.125)/media);
    f[6]=float((minimo+.125)/media);
    f[7]=float(std::abs(mitades[0]-mitades[1])/(media*n));
    f[8]=float((std::abs(bloques[0]-bloques[1])+std::abs(bloques[2]-bloques[3]))/(media*n));
    f[9]=float(cuadrado/n-(suma/n)*(suma/n));
    f[10]=p.n?std::abs(p.q[0])/128.f:0.f;
    f[11]=p.n>1?std::abs(p.q[1])/128.f:0.f;
    if constexpr(detalle){
        f[12]=float(fijo::log2(.125+energia/n)-f[3]);
        double escala=1./std::max(1,puntos);
        for(int k=0;k<8;k++){
            auto sq=[](double x){return x*x;};
            double z=sq(corr[k]*escala),d=sq(diferencia[k]*escala);
            double q=sq((cuartos[0][k]-cuartos[1][k])*escala)+sq((cuartos[2][k]-cuartos[3][k])*escala);
            double u=potencia[k]*escala-z;
            f[13]+=float(z);f[14]+=float(d);f[15]+=float(q);
            f[16]+=float(u);f[17]=std::max(f[17],float(z));
            f[18]=std::max(f[18],float(d));f[19]=std::max(f[19],float(u));
            if(k<2){f[20]+=float(z);f[21]+=float(d);f[22]+=float(q);f[23]+=float(u);}
        }
    }
    return rate;
}
}
