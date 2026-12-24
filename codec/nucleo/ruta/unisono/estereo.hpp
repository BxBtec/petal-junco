// Se alternan regiones de bajo y alto contenido agudo. La energía del
// lateral pesa más cuando se mantiene también en la segunda diferencia.
#pragma once
#include "../../onda/grupos.hpp"
namespace petal::ruta::unisono {
using onda::I;
using onda::U;
using Estereo=std::array<float,8>;
inline Estereo explorar(const I* x,int n,onda::Job& job,const onda::Options* perfil){
    Estereo z{};
    if(n<8192)return z;
    constexpr int partes=8,ancho=1024;
    int elegidas[partes]{};
    double mono=0,impar=0,agudas=0,exceso=0;
    U centro=0,lateral=0;
    for(int j=0;j<partes;j++){
        double mejor=-1.e30;
        for(int k=0;k<4;k++){
            int q=4*j+k;
            int p=(n-ancho)*(2*q+1)/64;
            double a=1,b=1,c=1,d=1;
            for(int h=ancho/2-64;h<ancho/2+64;h++){
                const I* y=x+2*(p+h);
                int m=y[0]+y[1],s=y[0]-y[1];
                int u=y[0]-2*y[-2]+y[-4],v=y[1]-2*y[-1]+y[-3];
                centro|=U(m>>1);lateral|=U(s);
                a+=double(m)*m;b+=double(s)*s;
                c+=double(u+v)*(u+v);d+=double(u-v)*(u-v);
                mono+=s==0;impar+=s&1;
                exceso+=s>=8388608 || s< -8388608;
            }
            auto high=fijo::log2((c+d)/(a+b));
            auto side=fijo::log2((d+1.e-4*c)/(c+d));
            agudas+=high;
            double valor=(j&1?1:-1)*high+.2*side;
            if(valor>mejor){mejor=valor;elegidas[j]=p;}
        }
    }
    z[0]=float(mono/4096);z[1]=float(impar/4096);
    z[2]=float(exceso/4096);z[3]=float(agudas/32);
    z[4]=centro?float(std::countr_zero(centro)):0;
    z[5]=lateral?float(std::countr_zero(lateral)):0;
    auto medir=[&](onda::Options op){
        op.order=12;op.cross=2;op.temporal=0;op.causal=0;op.duration=0;
        auto p=job.audio.get();
        for(int j=0;j<partes;j++)std::memcpy(p+2*j*ancho,x+2*elegidas[j],8*ancho);
        job.compress(p,partes*ancho,op);
        return int(job.size);
    };
    int a=medir(perfil[0]),b=medir(perfil[1]);
    z[6]=float(a-b)*n/(partes*ancho);
    z[7]=float(std::min(a,b))/(partes*ancho);
    return z;
}
}
