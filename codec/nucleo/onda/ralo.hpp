// Tablas de niveles que ocupan según los niveles presentes, no según los 2^24 posibles.
#pragma once
#include <bit>
#include <cstdint>
#include <functional>
#include <vector>
#if defined(__APPLE__)
#include <malloc/malloc.h>
#elif defined(__GLIBC__)
#include <malloc.h>
#endif
namespace onda {
// Entre etapas, los búferes liberados vuelven al sistema en vez de quedar guardados en el proceso.
inline void devolver(){
#if defined(__APPLE__)
    malloc_zone_pressure_relief(nullptr,0);
#elif defined(__GLIBC__)
    malloc_trim(0);
#endif
}
struct Ralo {
    const std::uint64_t* marca=nullptr; // de quien arma la tabla, que la conserva
    std::vector<std::uint32_t> antes;
    std::vector<std::uint8_t> chico;   // diferencia + 128 cuando todas entran en un byte
    std::vector<std::int16_t> grande;
    std::uint32_t total=0;
    void iniciar(const std::uint64_t* p,std::size_t n){
        marca=p;antes.resize(n);total=0;
        for(std::size_t i=0;i<n;i++){antes[i]=total;total+=std::uint32_t(std::popcount(marca[i]));}
    }
    bool hay(std::uint32_t i)const{return marca[i>>6]>>(i&63)&1;}
    std::uint32_t orden(std::uint32_t i)const{return antes[i>>6]+std::uint32_t(std::popcount(marca[i>>6]&((std::uint64_t(1)<<(i&63))-1)));}
    int valor(std::uint32_t i)const{const auto k=orden(i);return grande.empty()?int(chico[k])-128:int(grande[k]);}
};
}
