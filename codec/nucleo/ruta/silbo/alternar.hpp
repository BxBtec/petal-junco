// Reutiliza las innovaciones del candidato ganador. El encabezado extendido
// ya cuenta con un código para TA2 y la selección no requiere bytes extra.
#pragma once
#include "../../onda/grupos.hpp"
#include "tallo_analisis.hpp"
#include "tallo_aprendido.hpp"
namespace petal::ruta::silbo {
struct Alternar {
    using U=onda::U;
    std::unique_ptr<U[]> otra;
    struct Cuenta {
        U cabecera=0, ordinario=0, tallo=0;
        bool cambio()const{return tallo && tallo<ordinario;}
    };
    // umbral indica cuántos bits por par puede consumir el cuerpo rANS
    // inicial. 13 conserva la mayor parte del ahorro en desarrollo.
    Cuenta probar(onda::Job& t,U n,U umbral=13){
        Cuenta r{t.head,t.size-t.head,0};
        // Sólo actúa sobre la cabecera extendida LPC sin prefijo ni
        // columnas. Los literales, los perfiles FIR y los demás formatos
        // mantienen su flujo intacto.
        if(!r.ordinario || t.head<12 || t.head!=4*(t.words[0]>>16) ||
           (t.words[0]&0xfc80u)!=128u || (t.words[1]>>16) ||
           ((t.words[1]>>8)&255)<2 || ((t.words[1]>>8)&255)>10 ||
           8ull*r.ordinario>std::uint64_t(umbral)*n)return r;
        onda::check(n && n<=onda::G,"Número de pares inválido al elegir TA2");
        if(!otra)otra.reset(new U[onda::Job::cap]);
        U* fin=otra.get()+onda::Job::cap;
        U* p=tallo::escribir<2,tallo::Aprendido>(t.scratch.get(),int(2*n),fin);
        r.tallo=4*U(fin-p);
        if(r.cambio()){
            U* dst=t.words.get()+onda::Job::cap-(fin-p);
            std::memcpy(dst,p,r.tallo);
            t.tail=dst;t.size=t.head+r.tallo;
            t.words[0]&=~128u;
            t.words[1]|=8u<<16;
            t.checksum=onda::crc(t.tail,r.tallo,onda::crc(t.body(),t.head));
        }
        return r;
    }
};
}
