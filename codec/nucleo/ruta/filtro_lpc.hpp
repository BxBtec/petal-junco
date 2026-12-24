// PETAL. Un fragmento sostenido puede ser previsible a partir de sus
// muestras vecinas. Se cobra esa predicción local antes de decidir si
// conviene restar una referencia musical.
#pragma once
#include "../memoria/motivos.hpp"

namespace petal::ruta::unisono::filtro_lpc {
using onda::I;
using memoria::Link;
// El orden local aprovecha la autocorrelación remanente. Se aproxima
// su ganancia en bits por el error de predicción de Levinson-Durbin.
inline double precio(const I* x,int n,int orden){
    onda::check(orden>=0 && orden<=12 && n>0,"Orden de predicción local inválido");
    double previo=memoria::price(x,n);
    if(!orden || n<=4*orden)return previo;
    double r[13],a[13]{},b[13]{};
    alignas(16) float z[memoria::largest];onda::check(n<=memoria::largest,"Ventana LPC inválida");
    for(int i=0;i<n;i++)z[i]=float(x[i]);
    for(int i=0;i<=orden;i++)r[i]=double(fijo::producto(z,z+i,n-i));
    if(r[0]<=0)return previo;
    double error=r[0]*1.00001+.5*n;
    const double base=error;
    for(int i=1;i<=orden;i++){
        double z=r[i];
        for(int j=1;j<i;j++)z-=a[j]*r[i-j];
        double k=std::clamp(z/error,-.999,.999);
        for(int j=1;j<i;j++)b[j]=a[j]-k*a[i-j];
        for(int j=1;j<i;j++)a[j]=b[j];
        a[i]=k;
        error*=1.-k*k;
    }
    return std::max(0.,previo+.5*n*fijo::log2(error/base));
}
// x apunta al primer valor de la ventana de diferencias del canal.
// La referencia ya debe ser válida en la historia que precede a x.
inline bool mantener(onda::Fuente x,int n,const Link& v,int orden=4,double umbral=.05){
    if(!v.k)return false;
    onda::check(n>0 && n<=memoria::largest && std::isfinite(umbral),"Ventana LPC inválida");
    alignas(64) I r[memoria::largest];
    v.encode(x,r,n);
    double ahorro=precio(x,n,orden)-precio(r,n,orden);
    double cargo=8+8*v.k+14*(v.equal?1:v.k);
    return ahorro>=umbral*n+cargo;
}
}
