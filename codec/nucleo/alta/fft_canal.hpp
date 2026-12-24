// Autocorrelación de entradas reales del escritor. Los valores provienen
// de ventanas normalizadas o de residuos de hasta 32 bits en 2^19 puntos.
// La amplitud máxima de la transformada, el módulo al cuadrado y la
// inversa permanecen dentro del intervalo finito de binary32.
#pragma once
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <complex>
#include <cstdint>
#include <numbers>
#include <vector>
#if defined(IGUAL_CON_NEON)
#include <arm_neon.h>
#endif

namespace petal::fft_canal {
using Complejo=std::complex<float>;

constexpr unsigned invertir(unsigned i,int ex){
    i=((i&0x55555555u)<<1)|((i>>1)&0x55555555u);
    i=((i&0x33333333u)<<2)|((i>>2)&0x33333333u);
    i=((i&0x0f0f0f0fu)<<4)|((i>>4)&0x0f0f0f0fu);
    i=((i&0x00ff00ffu)<<8)|((i>>8)&0x00ff00ffu);
    return ((i<<16)|(i>>16))>>(32-ex);
}

// Dividir el índice en b bits altos, un tramo central y b bits bajos.
// La permutación intercambia extremos y revierte los tres tramos. En
// la inversa se leen ambos cuadros antes de escribir cualquiera de ellos.
template<int b>
inline void preparar(Complejo* z,int n,const float* x,int m,bool inversa){
    constexpr int B=1<<b;
    const int ancho=n/B;
    const int medio=std::countr_zero(unsigned(n))-2*b;
    std::array<int,B> orden{};
    for(int h=0;h<B;h++)orden[h]=int(invertir(h,b));
    alignas(64) std::array<float,B*B> p,q;
    auto tomar=[&](int base,float* a){
        for(int h=0;h<B;h++)for(int l=0;l<B;l++)a[h*B+l]=std::norm(z[h*ancho+base+l]);
    };
    auto volcar=[&](int base,const float* a){
#if defined(IGUAL_CON_NEON) && defined(PETAL_FFT_FMA)
        const auto cero=vdupq_n_f32(0.f);
        for(int i=0;i<B;i+=4){
            auto* x0=reinterpret_cast<float*>(z+orden[i]*ancho+base);
            auto* x1=reinterpret_cast<float*>(z+orden[i+1]*ancho+base);
            auto* x2=reinterpret_cast<float*>(z+orden[i+2]*ancho+base);
            auto* x3=reinterpret_cast<float*>(z+orden[i+3]*ancho+base);
            for(int j=0;j<B;j+=4){
                auto p0=vld1q_f32(a+orden[j]*B+i),p1=vld1q_f32(a+orden[j+1]*B+i);
                auto p2=vld1q_f32(a+orden[j+2]*B+i),p3=vld1q_f32(a+orden[j+3]*B+i);
                auto u=vtrnq_f32(p0,p1),v=vtrnq_f32(p2,p3);
                float32x4x2_t r0{{vcombine_f32(vget_low_f32(u.val[0]),vget_low_f32(v.val[0])),cero}};
                float32x4x2_t r1{{vcombine_f32(vget_low_f32(u.val[1]),vget_low_f32(v.val[1])),cero}};
                float32x4x2_t r2{{vcombine_f32(vget_high_f32(u.val[0]),vget_high_f32(v.val[0])),cero}};
                float32x4x2_t r3{{vcombine_f32(vget_high_f32(u.val[1]),vget_high_f32(v.val[1])),cero}};
                vst2q_f32(x0+2*j,r0);
                vst2q_f32(x1+2*j,r1);
                vst2q_f32(x2+2*j,r2);
                vst2q_f32(x3+2*j,r3);
            }
        }
#else
        for(int h=0;h<B;h++)for(int l=0;l<B;l++)z[h*ancho+base+l]=a[orden[l]*B+orden[h]];
#endif
    };
    for(int i=0;i<ancho;i+=B){
        int j=int(invertir(unsigned(i)>>b,medio))<<b;
        if(!inversa){
            for(int h=0;h<B;h++){
                int offset=h*ancho+i;
                if(offset+B<=m)std::copy_n(x+offset,B,p.data()+h*B);
                else for(int l=0;l<B;l++)p[h*B+l]=offset+l<m?x[offset+l]:0.f;
            }
            volcar(j,p.data());
        }else if(i<=j){
            tomar(i,p.data());
            tomar(j,q.data());
            volcar(i,q.data());
            volcar(j,p.data());
        }
    }
}

// Las tres vistas son disjuntas. La multiplicación explícita permite
// vectorizar el par de salidas con las mismas dos componentes.
template<bool conjugar=false>
inline void combinar(Complejo* __restrict a,Complejo* __restrict b,const Complejo* __restrict g,int m){
    int j=0;
#if defined(IGUAL_CON_NEON) && defined(PETAL_FFT_FMA)
    for(;j+4<=m;j+=4){
        auto left=vld2q_f32(reinterpret_cast<const float*>(a+j));
        auto right=vld2q_f32(reinterpret_cast<const float*>(b+j));
        auto root=vld2q_f32(reinterpret_cast<const float*>(g+j));
        auto wr=root.val[0],wi=conjugar?vnegq_f32(root.val[1]):root.val[1];
        auto r=vfmaq_f32(vnegq_f32(vmulq_f32(wi,right.val[1])),wr,right.val[0]);
        auto i=vfmaq_f32(vmulq_f32(wr,right.val[1]),wi,right.val[0]);
        float32x4x2_t suma{{vaddq_f32(left.val[0],r),vaddq_f32(left.val[1],i)}};
        float32x4x2_t resta{{vsubq_f32(left.val[0],r),vsubq_f32(left.val[1],i)}};
        vst2q_f32(reinterpret_cast<float*>(a+j),suma);
        vst2q_f32(reinterpret_cast<float*>(b+j),resta);
    }
#endif
    for(;j<m;j++){
        float ar=a[j].real(),ai=a[j].imag();
        float br=b[j].real(),bi=b[j].imag();
        float wr=g[j].real(),wi=conjugar?-g[j].imag():g[j].imag();
#if defined(PETAL_FFT_FMA)
        float r=std::fma(wr,br,-wi*bi),i=std::fma(wi,br,wr*bi);
#else
        float r=wr*br-wi*bi,i=wi*br+wr*bi;
#endif
        a[j]={ar+r,ai+i};
        b[j]={ar-r,ai-i};
    }
}

#if defined(IGUAL_CON_NEON) && defined(PETAL_FFT_FMA)
// Dos etapas comparten las cuatro regiones de datos. Los resultados de
// la primera quedan en registros hasta completar la segunda etapa.
template<bool inversa,bool ultima=false>
inline void doble(Complejo* z,int k,const Complejo* u,const Complejo* v,const Complejo* w,int m){
    using Par=float32x4x2_t;
    auto combinar=[](Par& a,Par& b,Par g){
        auto wr=g.val[0],wi=inversa?vnegq_f32(g.val[1]):g.val[1];
        auto r=vfmaq_f32(vnegq_f32(vmulq_f32(wi,b.val[1])),wr,b.val[0]);
        auto i=vfmaq_f32(vmulq_f32(wr,b.val[1]),wi,b.val[0]);
        b=Par{{vsubq_f32(a.val[0],r),vsubq_f32(a.val[1],i)}};
        a=Par{{vaddq_f32(a.val[0],r),vaddq_f32(a.val[1],i)}};
    };
    for(int j=0;j<m;j+=4){
        auto* x=reinterpret_cast<float*>(z+j);
        Par a=vld2q_f32(x),b=vld2q_f32(x+2*k);
        Par c=vld2q_f32(x+4*k),d=vld2q_f32(x+6*k);
        Par g;
        if constexpr(ultima){
            auto giros=vld4q_f32(reinterpret_cast<const float*>(u+2*j));
            g=Par{{giros.val[0],giros.val[1]}};
        }else g=vld2q_f32(reinterpret_cast<const float*>(u+j));
        combinar(a,b,g);
        combinar(c,d,g);
        combinar(a,c,vld2q_f32(reinterpret_cast<const float*>(v+j)));
        combinar(b,d,vld2q_f32(reinterpret_cast<const float*>(w+j)));
        vst2q_f32(x,a);vst2q_f32(x+2*k,b);
        vst2q_f32(x+4*k,c);vst2q_f32(x+6*k,d);
    }
}
#endif

// La misma tabla sirve para ambos canales, la inversa y las cuatro
// etapas más largas. Los ángulos auxiliares son múltiplos exactos por
// potencias de dos del ángulo de la última etapa.
#if defined(IGUAL_CON_NEON) && defined(PETAL_FFT_FMA)
// Los 512 coeficientes de entrada son reales. Dos etapas consecutivas
// toman grupos de cuatro y usan la misma raíz polar que el bucle general.
inline void primeras(Complejo* z,Complejo raiz){
    const auto cero=vdupq_n_f32(0.f);
    const auto wr=vdupq_n_f32(raiz.real()),wi=vdupq_n_f32(raiz.imag());
    for(int j=0;j<512;j+=16){
        auto p=vld4q_f32(reinterpret_cast<const float*>(z+j));
        auto q=vld4q_f32(reinterpret_cast<const float*>(z+j+8));
        auto a=vuzp1q_f32(p.val[0],q.val[0]),b=vuzp1q_f32(p.val[2],q.val[2]);
        auto c=vuzp2q_f32(p.val[0],q.val[0]),d=vuzp2q_f32(p.val[2],q.val[2]);
        auto s=vaddq_f32(a,b),t=vsubq_f32(a,b);
        auto u=vaddq_f32(c,d),v=vsubq_f32(c,d);
        auto r=vfmaq_f32(cero,wr,v),i=vfmaq_f32(cero,wi,v);
        auto r0=vaddq_f32(s,u),r1=vaddq_f32(t,r);
        auto r2=vsubq_f32(s,u),r3=vsubq_f32(t,r);
        auto i1=vaddq_f32(cero,i),i3=vsubq_f32(cero,i);
        float32x4x4_t x{{vzip1q_f32(r0,r2),cero,vzip1q_f32(r1,r3),vzip1q_f32(i1,i3)}};
        float32x4x4_t y{{vzip2q_f32(r0,r2),cero,vzip2q_f32(r1,r3),vzip2q_f32(i1,i3)}};
        vst4q_f32(reinterpret_cast<float*>(z+j),x);
        vst4q_f32(reinterpret_cast<float*>(z+j+8),y);
    }
}
#endif

class Plan {
    static constexpr int inicio=512,tramo=2048;
    static constexpr float angulo=-std::numbers::pi_v<float>;
    int n;
    std::vector<Complejo> tabla;

    template<bool inversa>
    void etapas(Complejo* z)const{
        constexpr float signo=inversa?-angulo:angulo;
        alignas(64) std::array<Complejo,inicio> base;
        if(n<inicio){
            for(int k=1;k<n;k*=2){
                float ang=signo/k;
                for(int j=0;j<k;j++)base[j]=fijo::polar(1.f,j*ang);
                for(int pos=0;pos<n;pos+=2*k)combinar(z+pos,z+pos+k,base.data(),k);
            }
            return;
        }
        constexpr int inicial=inicio;
        for(int k=1;k<inicial;k*=2){
            float ang=signo/k;
            for(int j=0;j<k;j++)base[k+j]=fijo::polar(1.f,j*ang);
        }
        for(int bloque=0;bloque<n;bloque+=inicial){
#if defined(IGUAL_CON_NEON) && defined(PETAL_FFT_FMA)
            static_assert(inicial==512);
            primeras(z+bloque,base[3]);
            constexpr int paso=4;
#else
            constexpr int paso=1;
#endif
            for(int k=paso;k<inicial;k*=2)
                for(int pos=bloque;pos<bloque+inicial;pos+=2*k)
                    combinar(z+pos,z+pos+k,base.data()+k,k);
        }
#if defined(IGUAL_CON_NEON) && defined(PETAL_FFT_FMA)
        int comienzo=inicial;
        if(std::countr_zero(unsigned(n/inicial))&1){
            for(int j=0;j<inicial;j++)base[j]=fijo::polar(1.f,j*(signo/inicial));
            for(int i=0;i<n;i+=2*inicial)combinar(z+i,z+i+inicial,base.data(),inicial);
            comienzo*=2;
        }
        constexpr int lote=tramo/2;
        alignas(64) std::array<Complejo,lote> u,v,w;
        for(int k=comienzo;k<n;k*=4){
            int salto=n/(4*k);
            if(salto==1){
                doble<inversa,true>(z,k,tabla.data(),tabla.data(),tabla.data()+k,k);
                continue;
            }
            const float a=angulo/k,b=angulo/(2*k);
            for(int i=0;i<k;i+=lote){
                int m=std::min(lote,k-i);
                if(salto<=4){
                    for(int j=0;j<m;j++){
                        u[j]=tabla[(i+j)*(salto*2)];
                        v[j]=tabla[(i+j)*salto];
                        w[j]=tabla[(i+j+k)*salto];
                    }
                }else for(int j=0;j<m;j++){
                    u[j]=fijo::polar(1.f,(i+j)*a);
                    v[j]=fijo::polar(1.f,(i+j)*b);
                    w[j]=fijo::polar(1.f,(i+j+k)*b);
                }
                for(int pos=i;pos<n;pos+=4*k)doble<inversa>(z+pos,k,u.data(),v.data(),w.data(),m);
            }
        }
#else
        alignas(64) std::array<Complejo,tramo> raices;
        for(int k=inicial;k<n;k*=2){
            int salto=(n/2)/k;
            if(salto==1){
                combinar<inversa>(z,z+k,tabla.data(),k);
                continue;
            }
            float ang=signo/k;
            for(int i=0;i<k;i+=tramo){
                int m=std::min(tramo,k-i);
                if(salto<=8){
                    for(int j=0;j<m;j++){
                        auto g=tabla[(i+j)*salto];
                        raices[j]=inversa?std::conj(g):g;
                    }
                }else for(int j=0;j<m;j++)raices[j]=fijo::polar(1.f,(i+j)*ang);
                for(int pos=i;pos<n;pos+=2*k)combinar(z+pos,z+pos+k,raices.data(),m);
            }
        }
#endif
    }

    void ordenar(Complejo* z,const float* x,int m,bool inversa)const{
        if(n>=1<<20)preparar<6>(z,n,x,m,inversa);
        else if(n>=512)preparar<4>(z,n,x,m,inversa);
        else{
            if(inversa)for(int i=0;i<n;i++)z[i]=std::norm(z[i]);
            else for(int i=0;i<n;i++)z[i]=i<m?x[i]:0.f;
            for(int i=1,j=0;i<n;i++){
                int bit=n>>1;
                for(;j&bit;bit>>=1)j^=bit;
                j^=bit;
                if(i<j)std::swap(z[i],z[j]);
            }
        }
    }
public:
    explicit Plan(int longitud):n(longitud){}
    void calcular(Complejo* z,const float* x,int m){
        if(tabla.empty() && n>inicio){
            tabla.resize(n/2);
            float ang=angulo/(n/2);
            for(int j=0;j<n/2;j++)tabla[j]=fijo::polar(1.f,j*ang);
        }
        ordenar(z,x,m,false);
        etapas<false>(z);
        ordenar(z,x,m,true);
        etapas<true>(z);
    }
};
}
