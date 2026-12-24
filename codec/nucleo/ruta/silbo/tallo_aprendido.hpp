// Una misma tabla cubre una familia de distribución y una de cuatro
// fracciones logarítmicas. El ancho de la parte uniforme se decide por fila.
#pragma once
#include "tallo.hpp"
namespace petal::ruta::silbo::tallo {
namespace aprendido {
#include "tallo_frecuencias.hpp"
struct Banco {
    pp::Table filas[32];
    ans::SizedTab<7> largo;
    ans::SizedTab<256> cabecera;
    Banco(){
        for(int j=0;j<32;j++)filas[j].init(masas[j]);
        largo.init(frecuencias_largo,7,true);
        cabecera.init(frecuencias_delta,256,true);
    }
};
inline const Banco& banco(){
    static const auto datos=std::make_unique<const Banco>();
    return *datos;
}
inline U fila(B code){
    U s=code&127;
    return (code>>7)*16u+(s<12?s:12+(s&3));
}
}
struct Aprendido {
    static constexpr U identificador=0x54413200u; // TA2 y una escala de 8 bits
    static const auto& tabla(B code){return aprendido::banco().filas[aprendido::fila(code)];}
    static U bits(B code){return pp::bits(code)-aprendido::estrechar[aprendido::fila(code)];}
    static const auto& longitudes(){return aprendido::banco().largo;}
    static const auto& delta(){return aprendido::banco().cabecera;}
};
inline bool reconocido(U cabecera){return (cabecera&0xffffff00u)==Aprendido::identificador;}
}
