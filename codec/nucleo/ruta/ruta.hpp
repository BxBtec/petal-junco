// PETAL Ruta, selector de memoria para el escritor. El lector no lo necesita.
// x: PCM estéreo intercalado int32 después del mapa, 16 o 24 bits válidos.
// n: cantidad de pares de la obra. Retardos y posiciones en pares.
#pragma once
#include "calendario.hpp"
#include <stdexcept>
#include <string>
namespace petal::ruta {
struct Plan {
    // Bit 0 = primera diferencia. Bit 1 = segunda diferencia.
    std::vector<unsigned char> accion;
    unsigned activas=0;
    bool habilita(int orden) const{return (activas&unsigned(orden))!=0;}
    bool probar(int inicio,int orden) const{
        return inicio>=0 && std::size_t(inicio/grupo)<accion.size() && (accion[inicio/grupo]&orden);
    }
};
namespace interno {
struct Modelo {
    float media[64],inv[64];
    std::int8_t w1[64*8];float s1[8],b1[8];
    std::int8_t w2[8*3];float s2[3],b2[3];
};
static_assert(sizeof(Modelo)==1136);
}
}
#include "resultados/pesos.hpp"
#ifdef PETAL_RUTA
#include "resultados/pliegues.hpp"
#endif

namespace petal::ruta {
namespace interno {
// Al comparar centro y lateral se conserva la evidencia más alta de cada
// medida, sin privilegiar el canal de mayor amplitud.
inline void resumir(Senales& p){
    for(int j=0;j<20;j++)p[j]=std::max(p[j],p[20+j]);
    for(int j=0;j<12;j++)p[20+j]=std::max(p[40+j],p[52+j]);
}
inline unsigned inferir(Senales& x,const Modelo& p,float corte,bool doble){
    for(int i=0;i<64;i++)x[i]=std::clamp((x[i]-p.media[i])*p.inv[i],-5.f,5.f);
    float hid[8];
    for(int k=0;k<8;k++){
        double v=0;
        for(int i=0;i<64;i++)v+=double(x[i])*p.w1[k*64+i];
        hid[k]=std::max(0.f,float(v)*p.s1[k]+p.b1[k]);
    }
    bool hacer[3];
    for(int k=0;k<3;k++){
        double v=0;
        for(int i=0;i<8;i++)v+=double(hid[i])*p.w2[k*8+i];
        hacer[k]=float(v)*p.s2[k]+p.b2[k]>=corte;
    }
    // El primer logit estima la segunda diferencia. El segundo evalúa el
    // aporte marginal de agregar la primera. El último la evalúa por sí sola.
    bool segunda=hacer[0];
    bool primera=doble && (hacer[1] || (!segunda && hacer[2]));
    return unsigned(primera)+2*unsigned(segunda);
}
inline Plan seleccionar(std::vector<Senales> rasgos,const Modelo& p,int precio,bool doble){
    Plan r;
    if(rasgos.empty())return r;
    double suma[32]{};
    for(auto& v:rasgos){
        resumir(v);
        for(int j=0;j<32;j++)suma[j]+=v[j];
    }
    r.accion.reserve(rasgos.size());
    float corte=fijo::log(float(std::max(1,precio))*(1.f/512));
    for(auto& v:rasgos){
        for(int j=0;j<32;j++)v[32+j]=float(suma[j]/rasgos.size());
        unsigned mask=inferir(v,p,corte,doble);
        r.activas|=mask;r.accion.push_back(static_cast<unsigned char>(mask));
    }
    return r;
}
}
inline Plan elegir(const I* x,int n,int hz,int precio=96,bool doble=true){
    if(!x || n<=0 || n>715827876 || hz<8000 || hz>384000)
        throw std::invalid_argument("Entrada inválida en PETAL Ruta");
    if(n<std::min(hz,32768))return {{0},0};
    return interno::seleccionar(detectar(x,n,hz),interno::red,precio,doble);
}
#ifdef PETAL_RUTA
// Sólo se incluye en el ejecutable de medición. El codificador final no
// tiene función para elegir pesos destinados a un conjunto de evaluación.
inline std::vector<unsigned char> validacion(const I* x,int n,int hz,int fold,int precio,
                                              const std::string& politica){
    if(fold< -1 || fold>=5)throw std::invalid_argument("Pliegue fuera de rango");
    if(politica=="regla"){
        auto rasgos=observar<true>(x,n,hz);
        std::vector<unsigned char> salida;
        for(auto& v:rasgos)salida.push_back(std::max(v[6],v[26])>=fijo::log2(5.f)?3:0);
        return salida;
    }
    auto& p=fold<0?interno::red:interno::pliegues[fold];
    return interno::seleccionar(detectar(x,n,hz),p,precio,politica=="ruta").accion;
}
#endif
}
