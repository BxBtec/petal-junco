// Una reflexión de magnitud r descuenta aproximadamente
// -log2(1-r²)/2 bits por muestra antes de transmitir el coeficiente.
#pragma once
#include "../../onda/lpc.hpp"
namespace petal::ruta::silbo::sensor {
using Indicio=std::array<float,7>;
inline Indicio indicio(const onda::Predictor* p,int orden,int n){
    static const auto tabla=[]{
        std::array<float,128> t{};
        for(int j=0;j<128;j++){
            float c=float(onda::reflection(j))*0x1p-21f;
            t[j]=-.5f*fijo::log2(std::max(0x1p-24f,1.f-c*c));
        }
        return t;
    }();
    Indicio v{};
    for(int j=0;j<5;j++)v[j]=orden>=8+4*j?0.f:-1.f;
    for(int c=0;c<2;c++){
        for(int j=4;j<std::min(p[c].n,24);j++){
            int q=p[c].q[j],k=j/4-1;
            v[k]+=std::max(0.f,tabla[std::abs(q)]*n-onda::qcost(j,q));
        }
    }
    v[5]=float(p[0].n+p[1].n)/(2*orden);
    v[6]=float(orden);
    return v;
}
}
