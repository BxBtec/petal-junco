// PETAL Bandas. Planificador del codificador, autocontenido y sin asignaciones
// dinámicas. Recibe residuos con signo, un puntero por canal. No codifica rANS.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>

namespace petal_bandas {
namespace detalle {
constexpr int paso=16, tope=1024, cuadro=4096, q=4096;
static_assert(sizeof(double)==8 && std::numeric_limits<double>::is_iec559);

struct Tablas {
    uint16_t mantisa[1024], cambio[256];
    Tablas(){
        for(int j=0;j<1024;j++)
            mantisa[j]=uint16_t(std::lround(q*fijo::log2(1.+(j+.5)/1024)));
        // Estimación de los bits de un delta de escala, con penalización de
        // cambio de familia. La distribución del códec puede ser distinta.
        double masa[256], suma=0.;
        for(int j=0;j<256;j++){
            int d=std::min(j%128,128-j%128);
            suma+= (j>=128?.18:1.)/(1.+fijo::pow(double(d),2.6));
            masa[j]=suma;
        }
        int previo=0;
        for(int j=0;j<256;j++){
            int fin=j+1+int(std::lround(1792.*masa[j]/suma));
            cambio[j]=uint16_t(std::lround(q*(11.-fijo::log2(double(fin-previo)))));
            previo=fin;
        }
    }
    // v >= 1. Aproximación con error inferior a 0,001 bit.
    int logq(double v) const{
        uint64_t u;
        std::memcpy(&u,&v,8);
        return (int(u>>52)-1023)*q+mantisa[(u>>42)&1023u];
    }
};
inline const Tablas& preparadas(){static const Tablas t{};return t;}
struct Momentos { uint64_t suma; double potencia; };
struct Mejor { int coste; uint8_t modo[2]; uint16_t largo; };

inline Momentos acumular(const int32_t* x,int n,Momentos prev){
#if defined(__clang__)
#endif
    uint64_t suma=0;
    double potencia=0;
    for(int i=0;i<n;i++){
        uint32_t u=uint32_t(x[i]);
        uint32_t z=(u<<1)^(0u-(u>>31));
        suma+=z;
        potencia+=double(z)*z;
    }
    return {prev.suma+suma, prev.potencia+potencia};
}

inline int estimar(Momentos fin,Momentos inicio,int n,int logn,uint8_t& modo){
    const auto& tablas=preparadas();
    const uint64_t suma=fin.suma-inicio.suma;
    if(!suma){modo=126;return 0;}
    if(suma>(uint64_t(n)<<22)){modo=127;return 32*q*n;}
    const double potencia=std::max(1.,fin.potencia-inicio.potencia);
    int media=tablas.logq(double(suma))-logn;
    bool laplace=double(suma)*suma < .567*potencia*n;
    int escala=std::clamp((8*q+q/2+4*media)/q,0,99);
    modo=uint8_t(escala+(laplace?128:0));
    int bits=laplace ? 5909+media : 4289+(tablas.logq(potencia)-logn)/2;
    return n*std::clamp(bits,0,32*q);
}

template<int CANALES,bool LIBRE>
inline int bloque(const int32_t* a,const int32_t* b,int n,uint16_t* largos){
    const auto& tablas=preparadas();
    constexpr int unidades=cuadro/paso;
    Momentos prefijo[unidades+1][CANALES];
    Mejor dp[unidades+1];
    prefijo[0][0]={};
    if constexpr(CANALES==2)prefijo[0][1]={};
    dp[0]={0,{0,0},0};
    const int total=(n+paso-1)/paso;
    for(int i=1;i<=total;i++){
        const int inicio=(i-1)*paso, fin=std::min(n,i*paso);
        prefijo[i][0]=acumular(a+inicio,fin-inicio,prefijo[i-1][0]);
        if constexpr(CANALES==2)prefijo[i][1]=acumular(b+inicio,fin-inicio,prefijo[i-1][1]);
        Mejor opt{std::numeric_limits<int>::max(),{0,0},0};
        const int maximo=std::min(tope/paso,LIBRE?i:(i&-i));
        for(int u=1,logn=4*q;u<=maximo;u*=2,logn+=q){
            int j=i-u,largo=fin-j*paso;
            int loglargo=largo==paso*u?logn:tablas.logq(largo);
            // Un índice de tres bits compartido entre ambos canales.
            int coste=dp[j].coste+3*q;
            uint8_t modos[2]{};
            for(int c=0;c<CANALES;c++){
                coste+=estimar(prefijo[i][c],prefijo[j][c],largo,loglargo,modos[c]);
                if(j)coste+=tablas.cambio[uint8_t(modos[c]-dp[j].modo[c])];
            }
            if(coste<opt.coste)
                opt={coste,{modos[0],modos[1]},uint16_t(largo)};
        }
        dp[i]=opt;
    }
    int count=0;
    for(int i=total;i>0;){
        int len=dp[i].largo;
        largos[count++]=uint16_t(len);
        i-=(len+paso-1)/paso;
    }
    std::reverse(largos,largos+count);
    return count;
}

template<bool LIBRE>
inline int resolver(const int32_t* a,const int32_t* b,int n,uint16_t* largos,int capacidad){
    if(!a || !largos || n<=0 || n>65536 || capacidad<(n+paso-1)/paso)return 0;
    int pos=0;
    for(int j=0;j<n;j+=cuadro){
        int k=std::min(cuadro,n-j);
        pos+=b ? bloque<2,LIBRE>(a+j,b+j,k,largos+pos)
               : bloque<1,LIBRE>(a+j,nullptr,k,largos+pos);
    }
    return pos;
}
}

// n entre 1 y 65536. capacidad debe ser al menos ceil(n/16). Retorna el número
// de grupos, o 0 si la entrada es inválida. El segundo canal puede ser nullptr.
// Las longitudes están en orden temporal y suman n. La última se recorta.
// Para serializar, elegir el menor k con (16 << k) >= largos[j]. El lector
// valida k <= 6 y consume min(16 << k, pendientes) en ambos canales.
inline int segmentos(const int32_t* a,const int32_t* b,int n,uint16_t* largos,int capacidad){
    return detalle::resolver<false>(a,b,n,largos,capacidad);
}

// Mayor búsqueda. Además de las particiones diádicas, permite empezar cada
// segmento en cualquier frontera de 16 muestras sin cruzar cuadros de 4096.
inline int segmentos_libres(const int32_t* a,const int32_t* b,int n,uint16_t* largos,int capacidad){
    return detalle::resolver<true>(a,b,n,largos,capacidad);
}
}
