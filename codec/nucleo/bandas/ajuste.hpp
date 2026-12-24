// PETAL Bandas. Selector del codificador para las tablas rANS de Onda.
// Uso en onda::ans, con esta cabecera incluida fuera del namespace:
//   inline const petal_bandas::Ajuste ajuste{tabla,delta};
//   B code=mode(y,m,z);
//   if(full)code=ajuste(z,m,code,next[c]);
// No cambia los símbolos, el lector, la granularidad temporal ni el formato.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <stdexcept>

namespace petal_bandas {
class Ajuste {
    using B=uint8_t;
    using W=uint16_t;
    using U=uint32_t;
    static constexpr int radio=4, celdas=88*4;
    W coste[40][88]{},cambio[256]{};
    B limite[40]{};
    static W bits(int f){
        if(f<1 || f>=2048)throw std::invalid_argument("Frecuencia rANS fuera de rango");
        return W(std::lround(256*(11.-fijo::log2(f))));
    }
    static U bajos(U escala){return escala<16?0:(escala-16)>>2;}
public:
    // El tercer argumento, sólo para la ablación PCM16, reemplaza las filas
    // de escala 0 a 15. El uso normal no reemplaza ninguna tabla del lector.
    Ajuste(const W (&tabla)[40][88],const W (&delta)[256],const W (*chica)[88]=nullptr){
        for(int k=0;k<40;k++){
            const W* w=(chica && k%20<16)?chica[k-4*(k/20)]:tabla[k];
            int n=0,sum=0;
            while(n<88 && w[n]){coste[k][n]=bits(w[n]);sum+=w[n++];}
            if(n<2 || sum!=2048)throw std::invalid_argument("Tabla rANS inválida");
            limite[k]=B(n-1);
            coste[k][n-1]+=32*256; // Un escape agrega una palabra literal.
        }
        for(int j=0;j<256;j++)cambio[j]=bits(delta[j]);
    }

    // z contiene n residuos ya mapeados a zigzag. siguiente vale -1 en el
    // último intervalo del canal o el modo elegido para el intervalo siguiente.
    // Para entradas fuera del dominio se conserva el modo original.
    B operator()(const U* z,int n,B inicial,int siguiente)const{
        if(!z || n<1 || n>4096 || (inicial&127)>99 || siguiente< -1 || siguiente>255)
            return inicial;
        int centro=inicial&127,lo=std::max(0,centro-radio),hi=std::min(99,centro+radio);
        U base=bajos(lo);
        // La cantidad de bits bajos varía a lo sumo en dos. Las magnitudes
        // de 351 en adelante siempre caen en el escape para los 18 candidatos.
        W hist[celdas]{},usadas[celdas];
        int cantidad=0;
        for(int i=0;i<n;i++){
            U a=std::min<U>(celdas-1,z[i]>>base);
            if(!hist[a]++)usadas[cantidad++]=W(a);
        }
        int mejor=INT32_MAX;
        B elegido=inicial;
        for(int j=lo;j<=hi;j++){
            U k=bajos(j),id=j<16?j:16+(j&3);
            int normal=256*n*int(k)+(siguiente<0?0:cambio[B(siguiente-j)]);
            int laplace=256*n*int(k)+(siguiente<0?0:cambio[B(siguiente-j-128)]);
            U a=limite[id],b=limite[id+20];
            for(int l=0;l<cantidad;l++){
                U u=usadas[l],h=u>>(k-base);
                int cuenta=hist[u];
                normal+=cuenta*coste[id][std::min(h,a)];
                laplace+=cuenta*coste[id+20][std::min(h,b)];
            }
            if(normal<mejor){elegido=B(j);mejor=normal;}
            if(laplace<mejor){elegido=B(j+128);mejor=laplace;}
        }
        return elegido;
    }
};
}
