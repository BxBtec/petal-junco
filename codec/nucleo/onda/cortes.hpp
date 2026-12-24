// Copia de 31_cortes/cortes.hpp (23/12/2026), sin cambios. Escrita para D-chica; acá se usa con el cuerpo de Junco 1.
// Cortes y escalas de Tallo 2 por programación dinámica. Sólo cambia el escritor:
// el flujo lo lee tallo::leer<Aprendido> sin cambios.
//
//   onda::U* petal::ruta::silbo::tallo::cortes::escribir(const onda::I* x,int n,onda::U* fin);
//
// Reemplaza a modelo::escribir: mismos argumentos, mismo resultado y la misma
// reserva antes de `fin`. No modifica x y se puede llamar desde varios hilos.
// Todo es aritmética entera, tablas incluidas: el mismo residuo da el mismo
// flujo con NEON, sin SIMD y en x86-64.
#pragma once
#include "../ruta/silbo/tallo_aprendido.hpp"
#include "../ruta/silbo/tallo_ritmo.hpp"
#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstring>
#include <memory>
#ifdef __aarch64__
#include <arm_neon.h>
#endif
#include "nivel.hpp"
namespace petal::ruta::silbo::tallo::cortes {
// Los costos van en dieciseisavos de bit. Un "grupo" reúne cuatro escalas
// sucesivas de las dos familias: ocho códigos, uno por carril.
inline constexpr int unidad=32,bloque_max=4096,unidades=bloque_max/unidad,grupos=25;
inline constexpr int bit=16,tope=1500,juntura=72,ventana=2,abajo=500,arriba=unidad*bit-32;

#ifdef __aarch64__
struct V{uint16x8_t v;};
inline V todos(int a){return {vdupq_n_u16(std::uint16_t(a))};}
inline V cargar(const std::uint16_t* p){return {vld1q_u16(p)};}
inline void poner(std::uint16_t* p,V a){vst1q_u16(p,a.v);}
inline V operator+(V a,V b){return {vaddq_u16(a.v,b.v)};}
inline V operator-(V a,V b){return {vsubq_u16(a.v,b.v)};}
inline V satura(V a,V b){return {vqaddq_u16(a.v,b.v)};}
inline V menor(V a,V b){return {vminq_u16(a.v,b.v)};}
inline V antes(V a,V b){return {vcltq_u16(a.v,b.v)};}
inline V elegir(V m,V a,V b){return {vbslq_u16(m.v,a.v,b.v)};}
inline int minimo(V a){return vminvq_u16(a.v);}
inline V chico(V a,V b){return menor(a,b);}
#else
#include "ocho.hpp"
#endif

// round(16*log2(x)) para 0 < x < 2^16, por cuadrados sucesivos.
inline int logaritmo(U x){
    int e=int(std::bit_width(x))-1,f=0;
    D m=D(x)<<(31-e);
    for(int i=0;i<12;i++){m=(m*m)>>31;f*=2;if(m>>32){m>>=1;++f;}}
    return bit*e+((f+128)>>8);
}
// Escala g,l: 4*(g+l/4 de la mitad alta)+fracción, más la familia.
inline B codigo(int g,int l){return B(4*(g+(l>>3))+(l&3)+128*((l>>2)&1));}
struct Tablas{
    alignas(16) std::uint16_t baja[3][256][8];   // grupos 0 a 2, sin residuo crudo
    alignas(16) std::uint16_t nivel[256][8];     // de ahí en más, según el cociente
    alignas(16) std::uint16_t angosto[8];
    alignas(16) std::uint16_t salto[2*grupos-1][16][16];
    std::uint16_t largo[7],delta[256];
    Tablas(){
        const auto& b=aprendido::banco();
        std::uint16_t t[32][256];
        for(int r=0;r<32;r++){
            auto precio=[&](int k){return 12*bit-logaritmo(4096-b.filas[r].enc[k].factor);};
            const int escape=precio(255)+32*bit;
            for(int k=0;k<256;k++)t[r][k]=std::uint16_t(k==255 || !b.filas[r].enc[k].threshold?escape:precio(k));
        }
        for(int l=0;l<8;l++){
            const int f=(l&3)+16*(l>>2);
            angosto[l]=aprendido::estrechar[12+f]?65535:0;
            for(int k=0;k<256;k++){
                nivel[k][l]=t[12+f][k];
                for(int g=0;g<3;g++)baja[g][k][l]=t[4*g+f][k];
            }
        }
        for(int h=0;h<7;h++)largo[h]=std::uint16_t(11*bit-logaritmo(2048-b.largo.enc[h].factor));
        for(int d=0;d<256;d++)delta[d]=std::uint16_t(11*bit-logaritmo(2048-b.cabecera.enc[d].factor));
        for(int d=0;d<2*grupos-1;d++)for(int a=0;a<16;a++)for(int c=0;c<16;c++)
            salto[d][c][a]=delta[B(codigo(0,c)-codigo(0,a)+4*(d-grupos+1))];
    }
};
inline const Tablas& tablas(){static const auto t=std::make_unique<const Tablas>();return *t;}

// Escala aproximada, 8+4*log2(1,07*media+0,36) por tramos rectos; n=2^lg.
inline int escala(D suma,int lg){
    const D w=suma*274+(D(92)<<lg);
    const int e=int(std::bit_width(w))-1;
    return 4*(e-8-lg)+int((w>>(e-2))&3)+8;
}
inline D zigzag(const I* x,U* z){
#ifdef __aarch64__
    auto s=vdupq_n_u64(0),t=s;
    for(int i=0;i<unidad;i+=8){
        auto a=vld1q_s32(x+i),b=vld1q_s32(x+i+4);
        auto c=vreinterpretq_u32_s32(veorq_s32(vshlq_n_s32(a,1),vshrq_n_s32(a,31)));
        auto d=vreinterpretq_u32_s32(veorq_s32(vshlq_n_s32(b,1),vshrq_n_s32(b,31)));
        vst1q_u32(z+i,c);vst1q_u32(z+i+4,d);s=vpadalq_u32(s,c);t=vpadalq_u32(t,d);
    }
    return vaddvq_u64(vaddq_u64(s,t));
#else
    D s=0;
    for(int i=0;i<unidad;i++){z[i]=zig(x[i]);s+=z[i];}
    return s;
#endif
}
// Costo de las 16 parejas de una unidad con cocientes z>>k, en los ocho carriles.
inline V sumar(const U* z,int k,const std::uint16_t (*t)[8]){
#ifdef __aarch64__
    auto s=vdupq_n_u16(0);const auto d=vdupq_n_s32(-k);
    for(int i=0;i<unidad;i+=16){
        auto b=vqmovn_high_u32(vqmovn_u32(vshlq_u32(vld1q_u32(z+i),d)),vshlq_u32(vld1q_u32(z+i+4),d));
        auto c=vqmovn_high_u32(vqmovn_u32(vshlq_u32(vld1q_u32(z+i+8),d)),vshlq_u32(vld1q_u32(z+i+12),d));
        auto p=vuzp1q_u16(b,c),q=vuzp2q_u16(b,c);
        auto fuera=vcgtq_u16(vorrq_u16(p,q),vdupq_n_u16(15));
        D w=vget_lane_u64(vreinterpret_u64_u8(vmovn_u16(vorrq_u16(vorrq_u16(p,vshlq_n_u16(q,4)),fuera))),0);
        auto r=[&](int j){return vld1q_u16(t[(w>>j)&255]);};
        s=vaddq_u16(s,vaddq_u16(vaddq_u16(vaddq_u16(r(0),r(8)),vaddq_u16(r(16),r(24))),
                                 vaddq_u16(vaddq_u16(r(32),r(40)),vaddq_u16(r(48),r(56)))));
    }
    return {s};
#else
#include "sumar.hpp"
#endif
}
// Emite un tramo. Sube la escala si algún cociente no entra en 16 bits.
inline void emitir(Flujo<Aprendido>& f,const I* x,const U* z,int n,B code){
    if(code<126 || code>127){
        U todo=0;
        for(int i=0;i<n;i++)todo|=z[i];
        while((todo>>Aprendido::bits(code))>65535)code=B(code+4);
    }
    if(f.siguiente!=-1)ans::put(f.estado[0],f.p,f.cabecera.enc[B(f.siguiente-code)],0,0);
    f.siguiente=code;
    if(code==127){f.p-=n;std::memcpy(f.p,x,4*size_t(n));}
    else if(code!=126)guardar<Aprendido>(f.estado,f.p,z,n,code);
    ans::put(f.estado[0],f.p,f.tamanos.enc[std::countr_zero(U(n))-4],0,0);
}
// n: múltiplo de 32, hasta 4096 muestras.
inline void bloque(Flujo<Aprendido>& f,const I* x,int n){
    const auto& t=tablas();
    const int nu=n/unidad;
    alignas(64) U z[bloque_max];
    alignas(64) std::uint16_t A[unidades+1][grupos][8]; // costo acumulado, módulo 2^16
    D P[unidades+1];P[0]=0;
    int base[unidades],g0=grupos,g1=0;
    for(int u=0;u<nu;u++){
        const D s=zigzag(x+unidad*u,z+unidad*u);P[u+1]=P[u]+s;
        const int g=base[u]=std::clamp((escala(s,5)-2)>>2,0,grupos-ventana);
        g0=std::min(g0,g);g1=std::max(g1,g);
    }
    g1=std::max(std::min(grupos,g1+ventana),g0+2);
    // 1. Costo de cada unidad en dos grupos de escalas; el resto se extrapola.
    const V maximo_u=todos(tope),ang=cargar(t.angosto),un_bit=todos(unidad*bit);
    for(int g=g0;g<g1;g++)poner(A[0][g],todos(0));
    for(int u=0;u<nu;u++){
        const U* q=z+unidad*u;const int g=base[u];
        V e[ventana];
        if(g>=3){
            V a=sumar(q,g-3,t.nivel),c=todos(0);
            for(int i=0;i<ventana;i++){
                V b=sumar(q,g-2+i,t.nivel),c1=c+un_bit;
                e[i]=elegir(ang,a+c,b+c1);a=b;c=c1;
            }
        }else for(int i=0;i<ventana;i++){
            const int j=g+i;
            if(j<3)e[i]=sumar(q,0,t.baja[j]);
            else e[i]=elegir(ang,sumar(q,j-3,t.nivel)+todos(unidad*bit*(j-3)),sumar(q,j-2,t.nivel)+todos(unidad*bit*(j-2)));
        }
        V m=e[0];
        for(int i=1;i<ventana;i++)m=chico(m,e[i]);
        const V resta=todos(P[u+1]!=P[u]?minimo(m):0);
        for(int i=0;i<ventana;i++)e[i]=chico(e[i]-resta,maximo_u);
        const auto* a=A[u];auto* b=A[u+1];
        V r=e[0];
        for(int j=g-1;j>=g0;j--){r=chico(r+todos(abajo),maximo_u);poner(b[j],cargar(a[j])+r);}
        for(int i=0;i<ventana;i++)poner(b[g+i],cargar(a[g+i])+e[i]);
        r=e[ventana-1];
        for(int j=g+ventana;j<g1;j++){r=chico(r+todos(arriba),maximo_u);poner(b[j],cargar(a[j])+r);}
    }
    // 2. Duraciones de 32 a 1024 muestras, con un costo fijo por juntura.
    const int ultimo=std::max(g0,g1-2);
    std::int32_t mejor[unidades+1];std::int8_t dur[unidades+1];mejor[0]=0;
    auto grupo=[&](D d,int lg){return std::clamp((escala(d,lg)-2)>>2,g0,ultimo);};
    for(int u=1;u<=nu;u++){
        int m=INT32_MAX,mh=1;const auto* b=A[u];
        for(int h=1,l=1;h<7 && l<=u;h++,l*=2){
            const D d=P[u]-P[u-l];const int g=grupo(d,4+h);const auto* a=A[u-l];
            const int c=minimo(menor(cargar(b[g])-cargar(a[g]),cargar(b[g+1])-cargar(a[g+1])));
            const int v=mejor[u-l]+(d?c:0)+t.largo[h]+juntura;
            mh=v<m?h:mh;m=v<m?v:m;
        }
        mejor[u]=m;dur[u]=std::int8_t(mh);
    }
    // 3. Escalas, del último tramo al primero: el código siguiente ya se conoce.
    struct Tramo{std::int16_t u;std::int8_t h,g;B code;};
    Tramo S[unidades];int ns=0;
    for(int u=nu;u;){const int h=dur[u];u-=1<<(h-1);S[ns++]={std::int16_t(u),std::int8_t(h),0,0};}
    std::uint8_t de[unidades][16];
    alignas(16) std::uint16_t C[16];
    V w0=todos(0),w1=w0;
    int previo=0,inicio=0,sig=f.siguiente;bool hay=false;
    auto cerrar=[&](int fin){
        poner(C,w0);poner(C+8,w1);
        int l=0;
        for(int i=1;i<16;i++)if(C[i]<C[l])l=i;
        for(int i=fin-1;i>=inicio;i--){S[i].code=codigo(S[i].g,l);l=de[i][l];}
        hay=false;
    };
    for(int i=0;i<ns;i++){
        const int u=S[i].u,l=1<<(S[i].h-1);const D d=P[u+l]-P[u];
        const bool literal=d>=(D(unidad*l)<<23);
        if(!d || literal){
            if(hay)cerrar(i);
            sig=S[i].code=literal?127:126;inicio=i+1;continue;
        }
        const int g=grupo(d,4+S[i].h);S[i].g=std::int8_t(g);
        const V c0=cargar(A[u+l][g])-cargar(A[u][g]),c1=cargar(A[u+l][g+1])-cargar(A[u][g+1]);
        if(hay){
            const auto* s=t.salto[previo-g+grupos-1];
            poner(C,w0);poner(C+8,w1);
            V r0=todos(65535),r1=r0,i0=todos(0),i1=i0;
            for(int q=0;q<16;q++){
                if(C[q]>5*bit)continue; // más lejos no alcanza a compensar el salto
                const V w=todos(C[q]),k=todos(q);
                const V a0=satura(w,cargar(s[q])),a1=satura(w,cargar(s[q]+8));
                i0=elegir(antes(a0,r0),k,i0);i1=elegir(antes(a1,r1),k,i1);
                r0=menor(r0,a0);r1=menor(r1,a1);
            }
            poner(C,i0);poner(C+8,i1);
            for(int q=0;q<16;q++)de[i][q]=std::uint8_t(C[q]);
            w0=satura(r0,c0);w1=satura(r1,c1);
        }else{
            for(int q=0;q<16;q++){C[q]=sig<0?0:t.delta[B(sig-codigo(g,q))];de[i][q]=0;}
            w0=satura(cargar(C),c0);w1=satura(cargar(C+8),c1);
        }
        const V m=todos(minimo(menor(w0,w1)));
        w0=w0-m;w1=w1-m;previo=g;hay=true;
    }
    if(hay)cerrar(ns);
    for(int i=0;i<ns;i++){
        const int j=unidad*S[i].u;
        emitir(f,x+j,z+j,unidad<<(S[i].h-1),S[i].code);
    }
}
inline U* escribir(const I* x,int n,U* fin){
    check(n>=0,"Largo de Tallo inválido");
    const int cola=n&15;
    Flujo<Aprendido> f{fin-cola};
    if(cola){n-=cola;std::memcpy(f.p,x+n,4*size_t(cola));}
    if(n&16){
        U z[16];D s=0;n-=16;
        for(int i=0;i<16;i++){z[i]=zig(x[n+i]);s+=z[i];}
        emitir(f,x+n,z,16,!s?126:s>=(D(16)<<23)?127:B(std::clamp(escala(s,4),0,100)));
    }
    while(n){const int m=n%bloque_max?n%bloque_max:bloque_max;n-=m;bloque(f,x+n,m);}
    f.p-=8;std::memcpy(f.p,f.estado,32);
    *--f.p=Aprendido::identificador|U(std::max(0,f.siguiente));
    return f.p;
}
}
