// Selección del intervalo de escala. Sólo se ejecuta para escribir.
#pragma once
#include "tallo.hpp"
namespace petal::ruta::silbo::tallo {
struct Intervalo {
    D suma;
    float energia;
    float ganancia;
};
inline B escala(const Intervalo& a,int n){
    if(!a.suma)return 126;
    if(a.suma>=D(n)<<23)return 127;
    int s=std::clamp(int(8.5+4.*fijo::log2(double(a.suma)/n+.34)),0,100);
    bool cola=double(a.suma)*a.suma<.564*double(a.energia)*n;
    return B(s+128*cola);
}
template<int M>
inline Intervalo analizar(const I* x,U* z){
#if defined(__clang__)
#endif
    D suma=0;float energia=0;
    for(int i=0;i<M;i++){
        U v=zig(x[i]);z[i]=v;
        suma+=v;energia+=float(v)*float(v);
    }
    return {suma,energia,0};
}
inline float aproximar_log(float x){
    U bits=std::bit_cast<U>(x);
    float f=std::bit_cast<float>((bits&0x7fffffu)|0x3f800000u)-1.f;
    return float(int(bits>>23)-127)+f*(1.347f-.347f*f);
}
inline float estimar(const Intervalo& a,int n){
    if(!a.suma)return 0.f;
    float s=float(a.suma)/n;
    float v=a.energia/n;
    float b=s*s<.564f*v?1.443f+aproximar_log(s+.34f):
                            1.047f+.5f*aproximar_log(v+.68f*s+.21f);
    return std::clamp(b,0.f,32.f)*n;
}
template<int modo>
inline Intervalo combinar(const Intervalo& a,const Intervalo& b,int n){
    constexpr float penalidad=modo==4?4.f:modo==5?8.f:modo==7?4.5f:6.f;
    Intervalo c{a.suma+b.suma,a.energia+b.energia,0};
    float beneficio=0;
    if constexpr(modo>=6){
        beneficio=estimar(c,n)-estimar(a,n/2)-estimar(b,n/2);
    }else{
        // El incremento de coste de unir mitades de medias u y v es
        // -n/2 log2(1-d²), con d=(u-v)/(u+v). Cerca de cero la fracción
        // racional aproxima los dos primeros términos de la serie.
        float d=(float(a.suma)-float(b.suma))/(float(c.suma)+.34f*n);
        beneficio=(.7213475f*n)*d*d/(1.f-.5f*d*d);
    }
    c.ganancia=std::max(0.f,a.ganancia+b.ganancia+beneficio-penalidad);
    return c;
}
template<class C>
struct Flujo {
    U* p;
    D estado[4]={pp::L0,pp::L0,pp::L0,pp::L0};
    int siguiente=-1;
    const ans::SizedTab<7>& tamanos=C::longitudes();
    const ans::SizedTab<256>& cabecera=C::delta();
    void escribir(const I* x,const U* z,int n,const Intervalo& a){
        B code=escala(a,n);
        if(siguiente!=-1)ans::put(estado[0],p,cabecera.enc[B(siguiente-code)],0,0);
        siguiente=code;
        if(code==127){p-=n;std::memcpy(p,x,4*n);}
        else if(code!=126)guardar<C>(estado,p,z,n,code);
        ans::put(estado[0],p,tamanos.enc[std::countr_zero(U(n))-4],0,0);
    }
};
template<int modo,class Destino>
inline void particion(Destino& salida,const I* x,int n){
    constexpr int base=modo==0?128:modo==1||modo>=6?16:modo==3?64:32;
    alignas(64) U z[maximo];
    if(n<base){
        Intervalo a=n==16?analizar<16>(x,z):n==32?analizar<32>(x,z):analizar<64>(x,z);
        salida.escribir(x,z,n,a);
        return;
    }
    Intervalo valores[2*maximo/base];
    int hojas=n/base;
    for(int j=0;j<hojas;j++)valores[hojas+j]=analizar<base>(x+j*base,z+j*base);
    if constexpr(modo==0){
        for(int j=hojas-1;j>=0;j--)salida.escribir(x+j*base,z+j*base,base,valores[hojas+j]);
        return;
    }
    for(int h=hojas/2,m=2*base;h>=1;h/=2,m*=2){
        for(int j=h;j<2*h;j++)valores[j]=combinar<modo>(valores[2*j],valores[2*j+1],m);
    }
    // Recorrer el árbol de derecha a izquierda para que la lectura avance
    // en el sentido temporal. Los nodos sin ahorro se emiten completos.
    int j=1,m=n;
    for(int fin=n;fin>0;){
        while(valores[j].ganancia>0){j=2*j+1;m/=2;}
        fin-=m;
        salida.escribir(x+fin,z+fin,m,valores[j]);
        if(!fin)break;
        U subir=std::countr_zero(U(j));
        j=(j>>subir)-1;m<<=subir;
    }
}
template<int modo,class C=Original>
inline U* escribir(const I* x,int n,U* fin){
    // Se reserva al menos 2*n+32 palabras antes del final. Cada pareja
    // usa hasta dos. Las columnas ocupan a lo sumo 23 bits por muestra y
    // las dos cabeceras consumen hasta dos palabras por intervalo de 16.
    check(n>=0,"Largo de Tallo inválido");
    int cola=n&15;
    Flujo<C> f{fin-cola};
    if(cola){n-=cola;std::memcpy(f.p,x+n,4*cola);}
    while(n){
        int m=std::min(U(maximo),U(n)&(0u-U(n)));
        n-=m;particion<modo>(f,x+n,m);
    }
    f.p-=8;std::memcpy(f.p,f.estado,32);
    *--f.p=C::identificador|U(std::max(0,f.siguiente));
    return f.p;
}
}
