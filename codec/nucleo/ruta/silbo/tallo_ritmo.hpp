// Experimentos de escritura que mantienen el código de Tallo 2.
#pragma once
#include "tallo_analisis.hpp"
#include "tallo_aprendido.hpp"
namespace petal::ruta::silbo::tallo::ritmo {
#include "modelo6/correccion.hpp"
template<int M>
struct Datos {
    D suma;
    float energia;
    float ganancia;
    U pico;
};
template<int M,int K>
inline Datos<M> reducir(const I* x,U* z){
#if defined(__clang__)
#endif
    D suma=0;
    float e=0;
    U u=0;
    for(int j=0;j<K;j++){
        U v=zig(x[j]);z[j]=v;suma+=v;
        e+=float(v)*float(v);
        if constexpr(M==3 || M==7)u=std::max(u,v);
    }
    return {suma,e,0,u};
}
template<int M>
inline Datos<M> reunir(const Datos<M>& a,const Datos<M>& b,int n){
    D suma=a.suma+b.suma;
    float v=float(a.suma)-float(b.suma);
    float t=float(suma)+.34f*n;
    float extra=.7213475f*n*v*v/(t*t-.5f*v*v);
    float coste=M==5||M==7?5.f:M==6?7.f:6.f;
    return {suma,a.energia+b.energia,std::max(0.f,a.ganancia+b.ganancia+extra-coste),std::max(a.pico,b.pico)};
}
inline float logaritmo(float x){
    // Cúbica de log2(1+v) en el intervalo [1, 2].
    U i=std::bit_cast<U>(x);
    float v=std::bit_cast<float>((i&0x7fffffu)|0x3f800000u)-1.f;
    return float(int(i>>23)-127)+v*(1.4247f+v*(-.5897f+.165f*v));
}
template<int M>
inline B escala(const Datos<M>& a,int n){
    if(!a.suma)return 126;
    if(a.suma>=(D(n)<<23))return 127;
    float inv=1.f/n;
    float s=float(a.suma)*inv;
    float t=std::clamp(8.5f+4.f*logaritmo(s+.34f),0.f,100.f);
    int v=int(t);
    float var=a.energia*inv;
    B code=B(v+128*(s*s<.564f*var));
    if constexpr(M==2 || M==3 || M==4 || M==7){
        int ef=std::min(3,int((t-v)*4.f));
        int forma=std::clamp(int((s*s/var-.40775f)*32.f),0,11);
        int fila=v>=12?12+(v&3):v;
        int j=ef*12+forma;
        B cambio;
        if constexpr(M==2)cambio=regla012[48*fila+j];
        if constexpr(M==3 || M==7){
            int pico=std::clamp(int(a.pico/s)-3,0,4);
            cambio=regla0124[(48*fila+j)*5+pico];
        }
        if constexpr(M==4)cambio=regla12[j];
        if(cambio!=10)code=B(std::clamp(v+cambio%5-2,0,100)+128*(cambio/5));
    }
    return code;
}
template<int M>
inline void emitir(Flujo<Aprendido>& f,const I* x,const U* z,int n,const Datos<M>& a){
    B code=escala(a,n);
    if(f.siguiente!=-1)ans::put(f.estado[0],f.p,f.cabecera.enc[B(f.siguiente-code)],0,0);
    f.siguiente=code;
    if(code==127){f.p-=n;std::memcpy(f.p,x,4*n);}
    else if(code!=126)guardar<Aprendido>(f.estado,f.p,z,n,code);
    ans::put(f.estado[0],f.p,f.tamanos.enc[std::countr_zero(U(n))-4],0,0);
}
template<int M>
inline void particion(Flujo<Aprendido>& f,const I* x,int n){
    alignas(64) U z[maximo];
    if(n==16){
        auto a=reducir<M,16>(x,z);
        emitir(f,x,z,n,a);return;
    }
    Datos<M> v[64];
    int hojas=n/32;
    for(int i=0;i<hojas;i++)v[hojas+i]=reducir<M,32>(x+32*i,z+32*i);
    for(int h=hojas/2,m=64;h>=1;h/=2,m*=2){
        for(int i=h;i<2*h;i++)v[i]=reunir(v[2*i],v[2*i+1],m);
    }
    int j=1,m=n;
    for(int fin=n;fin>0;){
        while(v[j].ganancia>0){j=2*j+1;m/=2;}
        fin-=m;
        emitir(f,x+fin,z+fin,m,v[j]);
        if(!fin)break;
        U subir=std::countr_zero(U(j));
        j=(j>>subir)-1;m<<=subir;
    }
}
template<int M>
inline U* escribir(const I* x,int n,U* fin){
    check(n>=0,"Largo de Tallo inválido");
    int cola=n&15;
    Flujo<Aprendido> f{fin-cola};
    if(cola){n-=cola;std::memcpy(f.p,x+n,4*cola);}
    while(n){
        int m=std::min(U(maximo),U(n)&(0u-U(n)));
        n-=m;ritmo::particion<M>(f,x+n,m);
    }
    f.p-=8;std::memcpy(f.p,f.estado,32);
    *--f.p=Aprendido::identificador|U(std::max(0,f.siguiente));
    return f.p;
}
}
