// Estadísticos de amplitud y ataque para decidir el costo de la consulta.
// Resumen en muestras espaciadas del PCM original, antes de restar enlaces.
#pragma once
#include "votos.hpp"
#include <array>
#include <algorithm>
#include <cmath>

namespace petal::ruta::doble {
using Timbre=std::array<float,48>;
namespace nota {
inline float escala(double x){return float(fijo::log2(1.+std::max(0.,x)));}
template<int signo>
inline int canal(const I* x,int i){return x[2*i]+signo*x[2*i+1];}
template<int c>
inline void medir(const I* x,int n,int bits,const Agenda& a,int k,float* z){
    constexpr int signo=c?-1:1;
    constexpr int muestras=128;
    double abs[4]{},sq[4]{},picos[4]{},enlace[2]{};
    double densidad=0;
    if(n>=muestras+8){
        int fragmentos=std::min(32,n/(muestras+8));
        for(int j=0;j<fragmentos;j++){
            int p=4+(n-muestras-4)*(2*j+1)/(2*fragmentos);
            double pow[4]{};
            for(int t=0;t<muestras;t++){
                int i=p+t;
                int a0=canal<signo>(x,i),b=canal<signo>(x,i-1),cc=canal<signo>(x,i-2);
                int d=canal<signo>(x,i-3),e=canal<signo>(x,i-4);
                double val[4]={double(a0),double(a0-b),double(a0-2*b+cc),double(a0+e-4*(b+d)+6*cc)};
                for(int u=0;u<4;u++){
                    abs[u]+=std::abs(val[u]);pow[u]+=val[u]*val[u];
                }
                enlace[0]+=val[1]*(b-cc);enlace[1]+=val[2]*(b-2*cc+d);
                densidad+=a0!=b;
            }
            for(int u=0;u<4;u++){
                sq[u]+=pow[u];picos[u]=std::max(picos[u],pow[u]);
            }
        }
        double total=muestras*fragmentos;
        for(int u=0;u<4;u++){
            // Energía relativa, cresta y concentración temporal del ataque.
            z[u]=u?float(.5*(escala(sq[u])-escala(sq[u-1]))):
                    float(.5*escala(sq[0]/total)-bits);
            z[4+u]=float(abs[u]/std::sqrt(1.+total*sq[u]));
            z[8+u]=float(picos[u]/(1.+sq[u]));
        }
        z[12]=float(enlace[0]/(1.+sq[1]));z[13]=float(enlace[1]/(1.+sq[2]));
        z[14]=float(densidad/total);
    }
    auto& local=a.grupos[k][c];auto& global=a.obra[c];
    int votos=0,activos=0,frecuentes=0,cuadros=0,primeros=0;
    std::array<int,grupo/celda> cobertura{};
    for(auto& e:local){
        votos+=e.votos;activos+=e.votos>=3;frecuentes+=e.votos>=8;
        if(std::find(global.begin(),global.end(),e.retardo)!=global.end())primeros+=e.votos;
        for(std::size_t j=0;j<e.zona.size();j++)cobertura[j]+=e.zona[j];
    }
    for(int hits:cobertura)cuadros+=hits>0;
    z[15]=escala(local.size());z[16]=escala(votos);z[17]=escala(activos);
    z[18]=escala(frecuentes);z[19]=escala(cuadros);z[20]=escala(primeros);
    z[21]=escala(local.empty()?0:local.front().votos);
    z[22]=escala(global.size());z[23]=escala(local.size()<2?0:local[1].votos);
}
}
inline Timbre describir(const I* x,int n,int bits,const Agenda& a,int k){
    Timbre t{};
    nota::medir<0>(x,n,bits,a,k,t.data());
    nota::medir<1>(x,n,bits,a,k,t.data()+24);
    return t;
}
}
