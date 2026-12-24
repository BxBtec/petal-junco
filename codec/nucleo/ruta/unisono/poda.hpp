// Poda del árbol temporal de Onda. El lector interpreta el mismo árbol
// binario y los mismos coeficientes cuantizados que en tiempo::Search.
#pragma once
#include "ramas.hpp"

namespace petal::ruta::ramas {
template<int M,int H>
struct Pesos {
    float media[M],inv[M];
    std::int8_t w1[M*H];float s1[H],b1[H];
    std::int8_t w2[2*H];float s2[2],b2[2];
};
template<int M,int H>
inline std::array<float,2> calcular(const Pesos<M,H>& a,const Datos& d){
#if defined(__clang__)
#endif
    float v[M];
    for(int i=0;i<M;i++)v[i]=std::clamp((d.f[i]-a.media[i])*a.inv[i],-5.f,5.f);
    float uno=0,dos=0;
    for(int i=0;i<H;i++){
        float z=0;
        for(int j=0;j<M;j++)z+=a.w1[i*M+j]*v[j];
        z=std::max(0.f,z*a.s1[i]+a.b1[i]);
        uno+=z*a.w2[i];dos+=z*a.w2[i+H];
    }
    return {uno*a.s2[0]+a.b2[0],dos*a.s2[1]+a.b2[1]};
}
}
#include "../resultados/ramas_bajo.hpp"
#include "../resultados/ramas_alto.hpp"
namespace petal::ruta::ramas {
#ifdef PETAL_UNISONO_CV
inline thread_local int pliegue=-1;
#endif
inline std::array<float,2> predecir(bool detalle,const Datos& d){
#ifdef PETAL_UNISONO_CV
    if(pliegue>=0)return detalle?calcular(alto::pliegues[pliegue],d):calcular(bajo::pliegues[pliegue],d);
#endif
    return detalle?calcular(alto::red,d):calcular(bajo::red,d);
}
struct Plan {
    float repetir,dividir;
    int limite[4];
    bool detalle;
    Plan(float re,float div,int k0=48,int k1=48,int k2=48,int k3=48,bool alto=true):
        repetir(fijo::log(re/16)),dividir(fijo::log(div/16)),limite{k0,k1,k2,k3},detalle(alto){}
};
inline const Plan& politica(int id){
    static const Plan planes[]={
        {8,24,48,48,48,48,false}, // 5
        {16,24},                  // 6
        {8,6},                    // 7
        {2,3},                    // 8
        {32,48},                  // 9
        {12,12,48,40,32,24},      // 10
        {16,24,48,32,24,16},      // 11
        {16,24,40,32,24,16},      // 12
        {8,6,48,32,24,16},        // 13
        {16,24,32,32,32,32},      // 14
        {8,6,40,28,20,16},        // 15
        {8,6,32,24,16,12},        // 16
        {32,48,32,24,16,12},      // 17
        {2,3,48,32,24,16},        // 18
    };
    check(id>=5 && id<5+int(std::size(planes)),"Política de poda inexistente");
    return planes[id-5];
}
template<class Search>
inline double seleccionar(Search& s,I* x,int n,int i,int nivel,int inicio,const Plan& plan){
    auto dst=s.r[nivel]+inicio;
    auto& p=s.pred[i];
    auto orden=std::min(s.order,plan.limite[nivel]);
    p=fit(x,n,orden);
    predict<false>(x,dst,n,p);
    if(n<tiempo::minlen)return tiempo::cost(dst,n,p);
    Datos d;
    double mejor=plan.detalle?observar<true>(x,dst,n,p,d):observar<false>(x,dst,n,p,d);
    auto score=predecir(plan.detalle,d);
    if(p.n && score[0]>=plan.repetir){
        auto q=fit(x,n,orden,dst);
        predict<false>(x,s.trial,n,q);
        double otro=tiempo::cost(s.trial,n,q);
        if(otro<mejor){
            mejor=otro;p=q;
            std::memcpy(dst,s.trial,4*n);
        }
    }
    if(n<=tiempo::minlen)return mejor;
    if(score[1]>=plan.dividir){
        int a=n/2;
        double otro=seleccionar(s,x,a,i*2,nivel+1,inicio,plan);
        otro+=seleccionar(s,x+a,n-a,i*2+1,nivel+1,inicio+a,plan);
        if(otro<mejor){
            s.branch[i]=true;
            std::memcpy(dst,s.r[nivel+1]+inicio,4*n);
            mejor=otro;
        }
    }
    return mejor+1;
}
}
