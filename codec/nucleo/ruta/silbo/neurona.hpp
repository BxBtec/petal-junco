// Red de 32 entradas, 24 unidades ocultas y 20 salidas. Se predice la
// mejora de tamaño y la diferencia de CPU de cada modo frente al modo 4.
#pragma once
#include "causal.hpp"
namespace petal::ruta::silbo::causal {
namespace red {
#include "modelo6/neurona3.hpp"
}
inline int decidir(const Datos& z,int precio){
    float h[red::ancho],v[20];
    std::copy_n(red::oculta,red::ancho,h);
    for(int j=0;j<32;j++){
        float p=std::clamp((z[j]-red::centro[j])*red::escala[j],-6.f,6.f);
        for(int k=0;k<red::ancho;k++)h[k]+=p*red::primera[j][k];
    }
    std::copy_n(red::salida,20,v);
    for(int k=0;k<red::ancho;k++){
        float p=fijo::tanh(h[k]);
        for(int j=0;j<20;j++)v[j]+=p*red::segunda[k][j];
    }
    constexpr int modos[]{0,2,3,4,5,6,7,8,9,10};
    int modo=4;float mejor=0;
    for(int j=0;j<10;j++)if(j!=3){
        float q=v[j]*10.f-v[10+j]*(.1f*precio);
        if(q>mejor){mejor=q;modo=modos[j];}
    }
    return modo;
}
inline int elegir(const I* x,int n,int bits,int precio){
    if(n<8192 || precio<=0)return 4;
    return decidir(observar<true>(x,n,bits),precio);
}
}
