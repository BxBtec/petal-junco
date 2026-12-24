// PETAL Ruta. Eventos dispersos, coincidencias de signo y votos de demora.
// Este análisis sólo se ejecuta al comprimir y jamás modifica el PCM.
#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <cmath>
#include <vector>
#if defined(__aarch64__) && !defined(PETAL_RUTA_ESCALAR)
#include <arm_neon.h>
#endif

namespace petal::ruta {
using I=std::int32_t;
using U=std::uint32_t;
constexpr int grupo=262144, demora_max=(1<<24)-1;
using Rasgos=std::array<float,40>;

namespace interno {
constexpr int tramo=256, memoria=4, ancho=14;
constexpr int margen=72;
constexpr int tabla_bits=14;
constexpr int periodos=1<<tabla_bits;
constexpr int ordenes=2;
struct Serie {
    int anterior[memoria]{};
};
struct Votos {
    int d=-1,ultimo=-128,n=0;
};
struct Perfil {
    int candidatos=0,simple=0,doble=0,triple=0,cuatro=0,alta=0,pico=0,apoyo=0;
    double potencia=0,media=0,saturado=0;
    void registrar(int n){
        simple+=n==1;doble+=n==2;triple+=n==3;cuatro+=n==4;
        alta+=n>=8;apoyo+=n>=2;pico=std::max(pico,n);
    }
};
struct Comprobar {
    int pruebas=0;
    float fuerte=0,exacto=0,suma=0,suma2=0,pico=0;
    void agregar(float r){
        pruebas++;
        pico=std::max(pico,r);suma+=r;suma2+=r*r;
        fuerte+=r>.25f;exacto+=r>.80f;
    }
};

// En cada sector se toman los picos de primera y segunda diferencia. El
// desplazamiento del pico puede caer en cualquier punto, incluso entre dos
// límites de sector. Los sectores definen densidad, el pico fija el tiempo.
template<bool lateral>
inline std::array<int,2> maximos(const I* x,int n){
    int pos1=0,pos2=0,m1=0,m2=0;
    int i=0;
#if defined(__aarch64__) && !defined(PETAL_RUTA_ESCALAR)
    if constexpr(lateral){
        // Empates en el máximo conservan el índice más temprano, también
        // cuando dos máximos caen en calles distintas del vector.
        auto inicial=vld2q_s32(x-8);
        int32x4_t previo[2]={vsubq_s32(inicial.val[0],inicial.val[1]),vaddq_s32(inicial.val[0],inicial.val[1])};
        int32x4_t pendiente[2];
        for(int c=0;c<2;c++)pendiente[c]=vsubq_s32(previo[c],vextq_s32(previo[c],previo[c],3));
        auto max_mid=vdupq_n_s32(0),max_side=max_mid;
        auto pos_mid=max_mid,pos_side=max_mid;
        constexpr int posiciones[4]={0,1,2,3};
        auto idx=vld1q_s32(posiciones);
        for(;i+4<=n;i+=4){
            auto par=vld2q_s32(x+2*i);
            int32x4_t actual[2]={vsubq_s32(par.val[0],par.val[1]),vaddq_s32(par.val[0],par.val[1])};
            int32x4_t dif[2];
            // La diferencia entre pendientes vecinas es la segunda
            // diferencia. El primer cálculo sólo usa la última calle previa.
            for(int c=0;c<2;c++){
                auto d=vsubq_s32(actual[c],vextq_s32(previo[c],actual[c],3));
                dif[c]=vabdq_s32(d,vextq_s32(pendiente[c],d,3));
                pendiente[c]=d;
                previo[c]=actual[c];
            }
            auto mid=dif[1],side=dif[0];
            pos_mid=vbslq_s32(vcgtq_s32(mid,max_mid),idx,pos_mid);
            pos_side=vbslq_s32(vcgtq_s32(side,max_side),idx,pos_side);
            max_mid=vmaxq_s32(mid,max_mid);max_side=vmaxq_s32(side,max_side);
            idx=vaddq_s32(idx,vdupq_n_s32(4));
        }
        m1=vmaxvq_s32(max_side);m2=vmaxvq_s32(max_mid);
        pos1=vminvq_s32(vbslq_s32(vceqq_s32(max_side,vdupq_n_s32(m1)),pos_side,vdupq_n_s32(n)));
        pos2=vminvq_s32(vbslq_s32(vceqq_s32(max_mid,vdupq_n_s32(m2)),pos_mid,vdupq_n_s32(n)));
    }
#endif
    for(;i<n;i++){
        int a=x[2*i]+x[2*i+1],b=x[2*i-2]+x[2*i-1],c=x[2*i-4]+x[2*i-3];
        int d1=std::abs(a-b),d2=std::abs(a-2*b+c);
        if constexpr(lateral){
            int u=x[2*i]-x[2*i+1],v=x[2*i-2]-x[2*i-1],w=x[2*i-4]-x[2*i-3];
            d1=std::abs(u-2*v+w);
        }
        if(d1>m1){m1=d1;pos1=i;}
        if(d2>m2){m2=d2;pos2=i;}
    }
    return {m1?pos1:-1,m2?pos2:-1};
}
template<int orden>
inline int innovacion(const I* x,int i){
    constexpr int signo=orden>=3?-1:1;
    int a=x[2*i]+signo*x[2*i+1],b=x[2*i-2]+signo*x[2*i-1];
    if constexpr(orden%2)return a-b;
    return a-2*b+x[2*i-4]+signo*x[2*i-3];
}

// Dos subfirmas disjuntas por evento. El signo se mide respecto al pico,
// para que una inversión de polaridad conserve la clave. Cero distingue el
// caso degenerado que no aporta una firma fiable.
template<int orden>
inline U signo(const I* x){
    constexpr int pasos[ancho*2]={-61,-53,-44,-36,-29,-19,-13,-9,-7,-5,-3,-2,-1,
        1,2,3,5,7,9,13,18,22,28,32,39,45,52,60};
    U clave=0;
    for(int h=0;h<ancho;h++){
        clave|=U(innovacion<orden>(x,pasos[2*h])<0)<<h;
        clave|=U(innovacion<orden>(x,pasos[2*h+1])<0)<<(h+ancho);
    }
    U total=(1u<<(2*ancho))-1;
    return innovacion<orden>(x,0)<0?clave^total:clave;
}
// Comprueba si el signo sugirió un parecido en muestras reales fuera del
// entorno del pico. Se estudian las dos diferencias para la misma demora.
template<int orden>
inline float validar(const I* x,int d,int n){
#ifdef __clang__
#endif
    float sum=0,xx=0,yy=0;
    for(int i=0;i<n;i++){
        float a=innovacion<orden>(x,i);
        float b=innovacion<orden>(x,i-d);
        xx+=a*a;yy+=b*b;sum+=a*b;
    }
    if(xx==0||yy==0)return 0;
    return std::clamp(float(double(sum)*sum/(double(xx)*yy)),0.f,1.f);
}

template<bool lateral,bool pistas=false,int paso=tramo>
struct Indice {
    std::vector<int> votos_cancion[2];
    std::vector<Serie> t=std::vector<Serie>((2*ordenes)<<ancho);
    std::vector<Votos> votos=std::vector<Votos>(ordenes*periodos);
    Rasgos registrar(const I* x,int n,int hz,int inicio){
        const int fin=std::min(n,inicio+grupo), minimo=hz/4;
        Perfil perfil[ordenes];
        Comprobar v[ordenes][2];
        std::fill(votos.begin(),votos.end(),Votos{});
        for(int base=inicio+margen;base<fin-margen;base+=paso){
            int len=std::min(fin-margen-base,paso);
            auto indices=maximos<lateral>(x+2*base,len);
            for(int orden=0;orden<ordenes;orden++){
                if(indices[orden]<0)continue;
                int i=base+indices[orden];
                const I* p=x+2*i;
                U clave=orden==0?signo<lateral?4:1>(p):signo<2>(p);
                Perfil& f=perfil[orden];
                int mag=std::abs(orden==0?innovacion<lateral?4:1>(p,0):innovacion<2>(p,0));
                f.potencia+=double(mag)*mag;f.media+=mag;f.saturado+=mag!=0;
                for(int c=0;c<2;c++){
                    U hash=(clave>>(ancho*c))&((1u<<ancho)-1);
                    if(!hash)continue;
                    Serie& cache=t[((orden*2+c)<<ancho)+hash];
                    for(int j=0;j<memoria;j++){
                        int previo=cache.anterior[j];
                        if(!previo)break;
                        int d=i-previo;
                        if(d<minimo||d>demora_max)continue;
                        f.candidatos++;
                        Votos& contador=votos[orden*periodos+((U(d)*2654435761u)>>(32-tabla_bits))];
                        if(contador.d!=d){
                            contador={d,i,1};f.registrar(1);continue;
                        }
                        if(i-contador.ultimo<128)continue;
                        contador.ultimo=i;
                        int count=++contador.n;
                        f.registrar(count);
                        if constexpr(pistas)if(count==2 || count==3 || count==4 || (count&7)==0)
                            votos_cancion[orden].push_back(d);
                        if(count!=2 && count!=4 && count!=8 && (count&31))continue;
                        // Medir después del pico evita repetir el contraste que
                        // ya eligió la clave. Se saltean los últimos 128 pares.
                        if(i+192>fin)continue;
                        if(lateral && orden==0){
                            v[orden][0].agregar(validar<3>(p+128,d,128));
                            v[orden][1].agregar(validar<4>(p+128,d,128));
                            continue;
                        }
                        v[orden][0].agregar(validar<1>(p+128,d,128));
                        v[orden][1].agregar(validar<2>(p+128,d,128));
                    }
                    for(int j=memoria-1;j>0;j--)cache.anterior[j]=cache.anterior[j-1];
                    cache.anterior[0]=i;
                }
            }
        }
        Rasgos out{};
        auto log=[](double v){return float(fijo::log2(1.+v));};
        for(int ord=0;ord<ordenes;ord++){
            auto& f=perfil[ord];
            int k=20*ord;
            out[k++]=log(f.candidatos);out[k++]=log(f.simple);out[k++]=log(f.doble);
            out[k++]=log(f.triple);out[k++]=log(f.cuatro);out[k++]=log(f.alta);
            out[k++]=log(f.pico);out[k++]=log(f.apoyo);
            out[k++]=log(f.saturado);
            out[k++]=float(f.media/std::sqrt(1.+f.potencia*f.saturado));
            for(auto& b:v[ord]){
                out[k++]=log(b.suma);out[k++]=log(b.suma2);out[k++]=log(b.fuerte);
                out[k++]=log(b.exacto);out[k++]=b.pico;
            }
        }
        return out;
    }
};
}
template<bool lateral=true>
inline std::vector<Rasgos> observar(const I* x,int n,int hz){
    interno::Indice<lateral> indice;
    std::vector<Rasgos> salida;
    salida.reserve((n+grupo-1)/grupo);
    for(int i=0;i<n;i+=grupo)salida.push_back(indice.registrar(x,n,hz,i));
    return salida;
}
}
