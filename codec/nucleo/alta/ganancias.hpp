// PETAL. Rejillas periódicas en el histograma de amplitudes de PCM24.
// Este archivo es autocontenido. El lector sólo necesita zlib y C++17.
// El índice de cada muestra y las excepciones se calculan en el compresor.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include "fft_portatil.hpp"
#include <cstdint>
#include <cstring>
#include <limits>
#include <vector>
#include <zlib.h>
#if defined(__APPLE__) && !defined(PETAL_FFT_PORTATIL)
#include <Accelerate/Accelerate.h>
#include "despacho.hpp"
#endif
#if defined(__aarch64__)
#include <arm_neon.h>
#endif

namespace petal {
namespace niveles {
using B=uint8_t;
using I=int32_t;
using U=uint32_t;
using Bytes=std::vector<B>;
constexpr int bloque=4096;
static_assert(sizeof(float)==4 && std::numeric_limits<float>::is_iec559,
              "Se requiere binary32");
inline U bits(float v){U u;std::memcpy(&u,&v,4);return u;}
inline float real(U u){float v;std::memcpy(&v,&u,4);return v;}
inline void poner(Bytes& b,U u){for(int i=0;i<4;i++)b.push_back(B(u>>(i*8)));}
inline U tomar(const B* p){return U(p[0])|(U(p[1])<<8)|(U(p[2])<<16)|(U(p[3])<<24);}
inline void variable(Bytes& b,U u){
    while(u>=128){b.push_back(B(u)|128);u>>=7;}
    b.push_back(B(u));
}

struct Escala {
    U a=bits(1.f),b=bits(1.f);
    bool piso=false;
    float primera()const{return real(a);}
    float segunda()const{return real(b);}
    double producto()const{return double(primera())*segunda();}
    bool valida()const{
        return a>=bits(1.f)&&b>=bits(1.f)&&a<=bits(32.f)&&b<=bits(32.f)&&producto()<=32.;
    }
    I indice(I x)const{
        double v=x;
        if(b!=bits(1.f))v=std::nearbyint((v+(piso?.5:0.))/segunda());
        return I(std::nearbyint((v+(piso?.5:0.))/primera()));
    }
    I sintetizar(I x)const{
        float y=float(x)*primera();
        y=piso?std::floor(y):std::nearbyint(y);
        if(b!=bits(1.f)){
            y*=segunda();y=piso?std::floor(y):std::nearbyint(y);
        }
        return I(y);
    }
    // Redondeo al par. La multiplicación de dos valores binary32 se reproduce
    // con un producto entero, sin depender del entorno de coma flotante.
    static uint64_t par(uint64_t n,int k){
        if(!k)return n;
        return (n+((uint64_t(1)<<(k-1))-1)+((n>>k)&1))>>k;
    }
    static I paso(I x,U g,bool piso){
        uint64_t n=x<0?uint64_t(-int64_t(x)):uint64_t(x);
        uint64_t p=n*((g&0x7fffff)|0x800000);
        if(!p)return 0;
        int perdida=std::max(0,40-std::countl_zero(p));
        int s=150-int(g>>23);
        p=par(p,perdida)<<perdida;
        int64_t v=piso?int64_t((p+(x<0?(uint64_t(1)<<s)-1:0))>>s):int64_t(par(p,s));
        return I(x<0?-v:v);
    }
    I entero(I x)const{
        x=paso(x,a,piso);
        return b==bits(1.f)?x:paso(x,b,piso);
    }
};

inline void transformar(I* x,int n,const Escala* e){
    int i=0;
#if defined(__aarch64__)
    // En ARM, convertir al entero tras cada multiplicación binary32. La
    // ruta escalar entera también sirve si se cambió el redondeo del FPCR.
    uint64_t fpcr;
    __asm__ volatile("mrs %0, fpcr" : "=r"(fpcr));
    if(!(fpcr&(3ull<<22))){
        for(;i+4<=n;i+=4){
            int32x4x2_t t=vld2q_s32(x+2*i);
            for(int c=0;c<2;c++){
                auto paso=[&](int32x4_t v,float g){
                    float32x4_t y=vmulq_n_f32(vcvtq_f32_s32(v),g);
                    return e[c].piso?vcvtmq_s32_f32(y):vcvtnq_s32_f32(y);
                };
                t.val[c]=paso(t.val[c],e[c].primera());
                if(e[c].b!=bits(1.f))t.val[c]=paso(t.val[c],e[c].segunda());
            }
            vst2q_s32(x+2*i,t);
        }
    }
#endif
    for(;i<n;i++)for(int c=0;c<2;c++)x[2*i+c]=e[c].entero(x[2*i+c]);
}

// Las frecuencias se miden en ciclos por nivel, no en Hz de audio.
inline std::vector<double> picos_desde(std::vector<float>& hist,int total,float umbral);
inline std::vector<double> picos(const I* x,int n,float umbral=.055f){
    constexpr int ex=17,H=1<<ex;
    std::vector<float> hist(H);
    int salto=std::max(1,n/(1<<21)),total=0;
    for(int i=0;i<n;i+=salto){
        int v=x[2*i];
        if(v && unsigned(v+H/2)<H && hist[v+H/2]<64){
            hist[v+H/2]++;total++;
        }
    }
    return picos_desde(hist,total,umbral);
}
inline std::vector<double> picos_desde(std::vector<float>& hist,int total,float umbral){
    constexpr int ex=17,H=1<<ex;
    if(total<8192)return {};
    std::vector<float> potencia(H/2);
#if defined(__APPLE__) && !defined(PETAL_FFT_PORTATIL)
    FFTSetup s=::petal::dsp_diferido::symbols().setup(ex,kFFTRadix2);
    if(!s)return {};
    std::vector<float> re(H/2),im(H/2);
    for(int i=0;i<H/2;i++){re[i]=hist[2*i];im[i]=hist[2*i+1];}
    DSPSplitComplex z{re.data(),im.data()};
    ::petal::dsp_diferido::symbols().fft(s,&z,1,ex,kFFTDirection_Forward);
    ::petal::dsp_diferido::symbols().close(s);
    for(int i=0;i<H/2;i++)potencia[i]=(re[i]*re[i]+im[i]*im[i])*.25f;
#else
    using Complejo=std::complex<float>;
    std::vector<Complejo> z(H);
    for(int i=0,j=0;i<H;i++){
        z[j]=hist[i];int b=H/2;
        for(;b && j&b;b>>=1)j^=b;
        j^=b;
    }
    for(int k=1;k<H;k*=2){
        ::petal::fft_portatil::etapa(z.data(),H,k,
            [&](int j){return fijo::polar(1.f,-3.14159265359f*j/k);});
    }
    for(int i=0;i<H/2;i++)potencia[i]=std::norm(z[i]);
#endif
    std::vector<double> p;
    for(int r=0;r<4;r++){
        auto t=std::max_element(potencia.begin()+1024,potencia.end()-4);
        if(*t<(umbral*total)*(umbral*total))break;
        p.push_back(double(t-potencia.begin())/H);
        std::fill(t-4,t+5,0.f);
    }
    return p;
}

inline double precisar(const std::vector<I>& muestra,double f){
    // Centrar el pico y abrir progresivamente el intervalo de amplitudes.
    // El módulo del primer momento circular no depende de la fase inicial.
    constexpr double pi2=6.2831853071795864769;
    for(int radio=65536;radio<=8388608;radio*=4){
        for(int j=0;j<3;j++){
            std::complex<double> s{},u{},v{};
            int m=0;
            const int limite=radio>=4194304?8388608:radio;
            for(double x:muestra)if(std::abs(x)<=limite){
                const double a=pi2*f*x;
                std::complex<double> y{fijo::cos(a),fijo::sin(a)};
                s+=y;u+=x*y;v+=x*x*y;++m;
            }
            if(m<128 || std::abs(s)<.025*m)break;
            auto a=u/s;
            double var=(v/s-a*a).real();
            if(!(var>0))break;
            double delta=std::clamp(a.imag()/(pi2*var),-.25/radio,.25/radio);
            f-=delta;
            if(std::abs(delta)<1.e-11)break;
        }
    }
    return f;
}

inline double puntuacion(const Escala& e,const std::vector<I>& muestras){
    if(!e.valida() || e.producto()<1.04)return -1;
    int errores=0,m=0;
    for(int i=0;i<int(muestras.size());i+=16){
        I x=muestras[i],y=e.indice(x);
        errores+=e.sintetizar(y)!=x;
        m++;
        if(m>=128 && errores>.28*m)return -1;
    }
    if(!m)return -1;
    double p=double(errores)/m;
    return fijo::log2(e.producto())-(p? p*(3.-fijo::log2(p)):0.);
}

inline Escala ajustar(const I* x,int n){
    auto f=picos(x,n);
    if(f.empty())return {};
    std::vector<I> muestra;
    muestra.reserve(32768);
    for(int j=0;j<32768;j++){
        int i=int((int64_t(j)*n+n/2)/32768);
        if(x[2*i])muestra.push_back(x[2*i]);
    }
    if(muestra.size()<1024)return {};
    for(auto& v:f)v=precisar(muestra,v);
    Escala mejor;
    double opt=.07;
    auto probar=[&](Escala e){
        double t=puntuacion(e,muestra);
        if(t>opt){opt=t;mejor=e;}
    };
    std::vector<double> q;
    for(double v:f){
        q.push_back(v);q.push_back(1-v);
        if(v<.03 || v>=.5)continue;
        for(double p:{v,1-v})for(int j=-3;j<=3;j++)for(bool piso:{false,true})
            probar({bits(float(1/p))+j,bits(1.f),piso});
    }
    // Dos ganancias sucesivas dejan tanto picos propios como combinaciones.
    auto ultimas=q;
    for(size_t i=0;i<f.size();i++)for(size_t j=i+1;j<f.size();j++){
        q.push_back(1.-f[i]-f[j]);
        q.push_back(f[i]+f[j]);
        q.push_back(std::abs(f[i]-f[j]));
    }
    for(double p:q)for(double u:ultimas){
        if(!(p>.03125 && u>p*1.02 && u<.98 && -fijo::log2(p)>opt))continue;
        for(int j=-2;j<=2;j++)for(int k=-2;k<=2;k++){
            probar({bits(float(u/p))+j,bits(float(1/u))+k,false});
        }
    }
    return mejor;
}

inline bool construir(I* x,int n,Bytes& meta){
    if(n<131072 || n>500000000 || !x)return false;
    Escala e[2]{ajustar(x,n),ajustar(x+1,n)};
    double bits_par=fijo::log2(e[0].producto()*e[1].producto());
    if(!(bits_par>.10))return false;
    Bytes cab;
    poner(cab,0x31304750); // PG01
    poner(cab,n);
    for(const auto& t:e){poner(cab,t.a);poner(cab,t.b);cab.push_back(B(t.piso));}
    poner(cab,U(crc32(0,cab.data(),uInt(cab.size()))));
    Bytes r,errores;
    std::vector<I> y(2*n);
    int activos=0;
    for(int j=0;j<n;j+=bloque){
        int m=std::min(bloque,n-j);
        int nerr=0,ant=-1;
        errores.clear();
        for(int i=0;i<2*m;i++){
            const auto& t=e[i&1];
            I v=x[2*j+i],u=t.indice(v);
            I delta=v-t.sintetizar(u);
            if(delta){
                I vecino=u+(delta>0?1:-1);
                I alt=v-t.sintetizar(vecino);
                if(std::abs(alt)<std::abs(delta)){u=vecino;delta=alt;}
            }
            y[2*j+i]=u;
            if(delta){
                U a=U(std::abs(delta));
                if(a>256)return false;
                variable(errores,U(i-ant-1)*4+U(delta<0)+2*U(a>1));
                if(a>1)errores.push_back(B(a-2));
                nerr++;ant=i;
            }
        }
        if((errores.size()+2)*8>m*bits_par*.9){
            variable(r,0);
            std::copy_n(x+2*j,2*m,y.data()+2*j);
        }else{
            activos+=m;
            variable(r,1+nerr);
            r.insert(r.end(),errores.begin(),errores.end());
        }
    }
    if(activos<n/4 || r.size()>size_t(n))return false;
    uLongf k=compressBound(r.size());
    size_t inicio=cab.size();
    cab.resize(inicio+k);
    if(compress2(cab.data()+inicio,&k,r.data(),r.size(),1)!=Z_OK)return false;
    cab.resize(inicio+k);
    if(cab.size()*8>activos*bits_par*.85)return false;
    std::copy_n(y.data(),2*n,x);
    meta.swap(cab);
    return true;
}
} // namespace niveles

// Una instancia por lectura. Mantener vivo el mapa hasta completar la última llamada.
class LectorGanancias {
    using B=uint8_t;
    using I=int32_t;
    using U=uint32_t;
    niveles::Escala e[2]{};
    z_stream z{};
    std::array<B,16384> buf{};
    int total=0,pos=0;
    size_t i=0,len=0;
    bool abierto=false,fin=false;
    bool recargar(){
        if(fin)return false;
        z.next_out=buf.data();z.avail_out=uInt(buf.size());
        int codigo=inflate(&z,Z_NO_FLUSH);
        if(codigo!=Z_OK&&codigo!=Z_STREAM_END)return false;
        i=0;len=buf.size()-z.avail_out;
        if(codigo==Z_STREAM_END)fin=true;
        return true;
    }
    bool byte(B& v){
        if(i==len && (!recargar()||!len))return false;
        v=buf[i++];return true;
    }
    bool variable(U& v){
        v=0;
        for(int s=0;s<=14;s+=7){
            B b;
            if(!byte(b))return false;
            v|=U(b&127)<<s;
            if(b<128)return true;
        }
        return false;
    }
public:
    // Un grupo contiene como máximo 64 bloques de 4096 pares. El lector
    // de metadatos completa la ventana antes de entregársela al trabajador.
    class Ventana {
        friend class LectorGanancias;
        uint64_t activos=0;
        int longitud=0;
        std::vector<U> cambios;
    };
private:
    bool transformar(I* x,int m)const{
        U rango=0;
        for(int j=0;j<2*m;j++)rango|=U(x[j])+8388608u;
        if(rango>=16777216u)return false;
        niveles::transformar(x,m,e);
        return true;
    }
    bool tramo(I* x,int m,Ventana* plan,int inicio){
        U k;
        if(!variable(k)||k>2*U(m)+1)return false;
        if(!k)return true;
        if(plan)plan->activos|=uint64_t(1)<<(inicio/niveles::bloque);
        else if(!transformar(x,m))return false;
        int ant=-1;
        for(U t=1;t<k;t++){
            U w;
            if(!variable(w))return false;
            ant+=1+int(w>>2);
            if(ant>=2*m)return false;
            I a=1;
            if(w&2){B v;if(!byte(v))return false;a=I(v)+2;}
            I delta=(w&1)?-a:a;
            // Hasta 524288 enteros por grupo, con cambios entre −257 y 257.
            if(plan)plan->cambios.push_back((U(2*inicio+ant)<<10)|U(delta+257));
            else x[ant]+=delta;
        }
        return true;
    }
public:
    LectorGanancias()=default;
    LectorGanancias(const LectorGanancias&)=delete;
    LectorGanancias& operator=(const LectorGanancias&)=delete;
    ~LectorGanancias(){if(abierto)inflateEnd(&z);}
    bool iniciar(const B* p,size_t k,int n){
        using namespace niveles;
        if(abierto||!p||k<=30||k>UINT32_MAX||n<=0||n>500000000 ||
           tomar(p)!=0x31304750||tomar(p+4)!=U(n)||tomar(p+26)!=crc32(0,p,26))return false;
        for(int c=0;c<2;c++){
            const B* t=p+8+9*c;
            e[c]={tomar(t),tomar(t+4),bool(t[8])};
            if(!e[c].valida()||t[8]>1)return false;
        }
        total=n;
        z.next_in=const_cast<B*>(p+30);z.avail_in=uInt(k-30);
        abierto=inflateInit(&z)==Z_OK;
        return abierto;
    }
private:
    bool consumir(I* x,int offset,int n,Ventana* plan){
        using namespace niveles;
        if(!abierto||(!x && !plan)||offset!=pos||n<=0||n>total-pos||(n%bloque && n!=total-pos))return false;
        for(int j=0;j<n;j+=bloque)if(!tramo(plan?nullptr:x+2*j,std::min(bloque,n-j),plan,j))return false;
        pos+=n;
        if(pos<total)return true;
        if(i!=len || (!fin && !recargar()))return false;
        return i==len && fin && !z.avail_in;
    }
public:
    bool restaurar(I* x,int offset,int n){
        return consumir(x,offset,n,nullptr);
    }
    bool separar(Ventana& v,int offset,int n){
        if(n<=0 || n>64*niveles::bloque || v.longitud)return false;
        v.activos=0;v.cambios.clear();
        if(!consumir(nullptr,offset,n,&v))return false;
        v.longitud=n;
        return true;
    }
    // Sólo consulta los dos coeficientes de escala, constantes tras iniciar.
    bool aplicar(I* x,Ventana& prevista)const{
        if(!x || !prevista.longitud)return false;
        Ventana v;
        v.cambios.swap(prevista.cambios);
        for(int j=0;j<prevista.longitud;j+=niveles::bloque){
            if(!(prevista.activos&(uint64_t(1)<<(j/niveles::bloque))))continue;
            if(!transformar(x+2*j,std::min(niveles::bloque,prevista.longitud-j)))return false;
        }
        for(U w:v.cambios)x[w>>10]+=I(w&1023u)-257;
        prevista.longitud=0;prevista.activos=0;
        return true;
    }
};
inline bool compactar(int32_t* x,int n,std::vector<uint8_t>& meta){
    meta.clear();
    return niveles::construir(x,n,meta);
}
inline bool restaurar(int32_t* x,int n,const uint8_t* meta,size_t bytes){
    LectorGanancias lector;
    return lector.iniciar(meta,bytes,n) && lector.restaurar(x,0,n);
}
}
