// Las tres decisiones previas a escribir un cuerpo se entrenan en bytes.
// El costo de omitir una opción y el de codificarla se cotizan por separado.
#pragma once
#include "perfiles.hpp"
#include "estereo.hpp"

namespace petal::ruta::unisono {
template<int M,int H,int O>
struct Pesos {
    float media[M],inv[M];
    std::int8_t w1[M*H];float s1[H],b1[H];
    std::int8_t w2[O*H];float s2[O],b2[O];
};
// El último valor conserva la suma sin normalizar de los dos sondeos de
// paridad. No entra en las capas cuantizadas.
using EntradaRed=std::array<float,73>;
template<int M,int H,int O>
inline std::array<float,O> evaluar(const Pesos<M,H,O>& w,const EntradaRed& x,const float (&valor)[O]){
    static_assert(M<=72);
    float v[M],h[H];
    for(int j=0;j<M;j++)v[j]=std::clamp((x[j]-w.media[j])*w.inv[j],-5.f,5.f);
    for(int i=0;i<H;i++){
        double s=0;
        for(int j=0;j<M;j++)s+=double(w.w1[i*M+j])*v[j];
        h[i]=std::max(0.f,float(s)*w.s1[i]+w.b1[i]);
    }
    std::array<float,O> p;
    for(int i=0;i<O;i++){
        double s=0;
        for(int j=0;j<H;j++)s+=double(w.w2[i*H+j])*h[j];
        float x=std::clamp(float(s)*w.s2[i]+w.b2[i],-14.f,11.f);
        p[i]=fijo::exp(x)*valor[i];
    }
    return p;
}
struct Regla {
    int modos=346;
    int busqueda=128,base=256,cotejo=256;
    int directo=8192,sondeo=8192;
    int fijo=-1;
    bool conservador=false;
};
// El perfil mixto usa la red únicamente para elegir la intensidad de
// búsqueda. El precio de aceptación directa se mide en bytes de ahorro
// por byte de metadatos y la reserva contra pérdidas en bytes por grupo.
inline constexpr Regla equilibrio(){return {46,512,3072,48,8192,32768,3,false};}
inline constexpr Regla breve(){return {4,128,3072,24,8192,32768,3,false};}
// Con fijo=4, el dígito de la izquierda se usa en los grupos de menor
// ganancia estimada. El de la derecha se usa al alcanzar el umbral.
inline constexpr Regla sencilla(){return {46,49152,3072,32,8192,32768,4,false};}
inline constexpr Regla corta(){return {46,81920,3072,24,8192,32768,4,false};}
struct Base {
    int indice=0;
    bool ambas=false;
};
struct Decision {
    int modo=0;
    Base local{},memoria{};
    bool directo=false,rechazo=false,activo=false;
    bool elegido=false;
};
inline float escala(int n){return float(std::max(65536,n))/262144.f;}
inline EntradaRed sondas(const I* x,int n,onda::Job& job,const onda::Options* pred){
    EntradaRed z{};
    job.refs.clear();
    float a=paridad(x,n,job,pred);
    z[72]=a+explorar(x,n,job,pred)[6];
    return z;
}
inline EntradaRed previa(const I* x,int n,int bits,U color,const Semilla& semilla,
                        int pos,const Indice& indice,onda::Job& job,const onda::Options* pred){
    EntradaRed z{};
    auto f=doble::describir(x,n,bits,indice.a,pos/grupo);
    std::copy(f.begin(),f.end(),z.begin());
    job.refs.clear();
    auto sondeo=paridad(x,n,job,pred);
    auto y=explorar(x,n,job,pred);
    z[72]=sondeo+y[6];
    float ancho=float(std::max(65536,n));
    y[6]=std::asinh(y[6]*128.f/ancho);
    std::copy(y.begin(),y.end(),z.begin()+48);
    auto& r=semilla.estado;
    z[56]=std::asinh(sondeo*128.f/ancho);z[57]=bits==24;z[58]=color!=0;z[59]=float(n)/262144.f;
    z[60]=std::log1p(r.resumen.estimado*16.f/ancho);
    z[61]=float(r.resumen.enlaces)/256.f;
    z[62]=float(r.pareja)/(1.f+r.resumen.enlaces);
    z[63]=float(r.cercanos)/(1.f+r.pareja);
    return z;
}
inline void completar(EntradaRed& z,const Semilla& semilla,int n,int modo,float neto,int enlaces,int gastos){
    float ancho=float(std::max(65536,n));
    auto& r=semilla.estado.resumen;
    float ahorro=neto*16.f/ancho;
    z[64]=modo==3;z[65]=modo==6;
    z[66]=std::asinh(ahorro);
    z[67]=enlaces/256.f;
    z[68]=gastos/(enlaces+1.f);z[69]=gastos/2048.f;
    z[70]=std::clamp(ahorro/(1.f+r.estimado*16.f/ancho),-2.f,2.f);
    z[71]=enlaces/(1.f+r.enlaces);
}
inline Base resolver(const Regla& u,float a,float b,int n,const EntradaRed& x,bool memoria=false){
    if(u.fijo==0 || u.fijo==1)return {u.fijo,false};
    if(u.fijo==2)return {x[56]>=std::asinh(-1.f/escala(n)),false};
    if(u.fijo==3 || u.fijo==4)return {x[72]>=-float(u.base)*(memoria?4.f:1.f),false};
    return {a>=b,std::min(a,b)>u.base*escala(n) || u.base==0};
}
inline int proxima(const Regla& u,const std::array<float,5>& b,int n){
    constexpr int ids[3]={3,4,6};
    constexpr float costos[3]={.46f,.87f,2.2f};
    float ahorro[3]={b[0]+b[1]-b[2],b[0],b[0]+b[3]-b[4]};
    float mejor=-1.e30f;
    int modo=0;
    for(int j=0;j<3;j++){
        int m=ids[j];
        if(m!=u.modos%10 && m!=u.modos/10%10 && m!=u.modos/100)continue;
        float neto=ahorro[j]-float(u.busqueda)*escala(n)*costos[j];
        if(neto>mejor){mejor=neto;modo=m;}
    }
    return mejor>0 || u.busqueda==0?modo:0;
}
struct SoloUmbrales {};
inline Decision decidir(const EntradaRed& x,const Semilla& s,int n,const Regla& u,SoloUmbrales){
    Decision d;
    d.local=resolver(u,0,0,n,x);
    if(s.estado.resumen.elegido && (!u.conservador || s.fuerte()))
        d.modo=s.estado.resumen.estimado>=u.busqueda?u.modos%10:u.modos/10;
    return d;
}
inline void cotizar(Decision& d,const EntradaRed& x,int n,const Regla& u,SoloUmbrales,float neto){
    d.memoria=resolver(u,0,0,n,x,true);
    d.activo=true;
    if(n<32768 || !u.cotejo)return;
    float gastos=2048*x[69];
    d.directo=neto>=u.directo && neto>=(gastos+1)*u.cotejo;
    d.rechazo=!d.directo && neto<=-float(u.sondeo);
}
template<class Redes>
inline Decision decidir(const EntradaRed& x,const Semilla& s,int n,const Regla& u,const Redes& red){
    if(u.fijo==4)return decidir(x,s,n,u,SoloUmbrales{});
    Decision d;
    constexpr float pesos[]={128,128};
    auto b=u.fijo<0?evaluar(red.base,x,pesos):std::array<float,2>{};
    d.local=resolver(u,b[0],b[1],n,x);
    if(!s.estado.resumen.elegido || (u.conservador && !s.fuerte()))return d;
    constexpr float costos[]={2048,512,512,512,512};
    d.modo=proxima(u,evaluar(red.busqueda,x,costos),n);
    return d;
}
template<class Redes>
inline void cotizar(Decision& d,const EntradaRed& x,int n,const Regla& u,const Redes& red,float neto){
    if(u.fijo==3 || u.fijo==4)return cotizar(d,x,n,u,SoloUmbrales{},neto);
    constexpr float tarifas[]={1024,1024,128,128};
    auto r=evaluar(red.cotejo,x,tarifas);
    d.memoria=resolver(u,r[2],r[3],n,x,true);
    d.activo=true;
    if(n<32768 || !u.cotejo)return;
    float precio=u.cotejo*escala(n);
    d.directo=r[1]<precio && neto>=u.directo;
    d.rechazo=!d.directo && r[0]<precio && neto<=u.sondeo;
}
}
