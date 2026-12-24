// Pasajes anteriores de la obra, a pedido. El escritor no guarda la obra en memoria: cuando compara
// con un pasaje viejo lo vuelve a leer del WAV, en bloques, y conserva los últimos que usó.
#pragma once
#include "../portatil.hpp"
#include "innov.hpp"
#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <vector>
#ifndef CITA_LUGARES
#define CITA_LUGARES 32 // 3 MiB. Con menos se relee más; nunca menos de 16
#endif
#ifndef CITA_AMPLIO
#define CITA_AMPLIO 192 // 18 MiB como mucho, sólo en la consulta de «fuerte»
#endif
#ifdef CITA_CONTAR
#include <cstdio>
#include <cstdlib>
#endif
namespace onda {
#ifdef CITA_CONTAR
struct Cuenta{long pedidos=0,lecturas=0;~Cuenta(){std::fprintf(stderr,"CITA %ld %ld\n",pedidos,lecturas);}};
inline Cuenta cuenta;
#endif
struct Cita {
    static constexpr int bloque=8192,cola=4096,lugares=CITA_LUGARES,amplio=CITA_AMPLIO;
    int limite=lugares; // la consulta previa de «fuerte», cuando casi no hay otra memoria en uso, usa `amplio`
    static_assert(lugares>=16);
    std::function<void(std::int32_t*,std::uint32_t,std::uint32_t)> leer; // destino, primer par, cantidad
    int n=0,inicio=0;
    std::vector<std::int16_t> donde;
    std::array<std::unique_ptr<std::int32_t[]>,amplio> datos;
    std::array<int,amplio> cual{};
    std::array<std::uint64_t,amplio> uso{};
    std::uint64_t turno=0;
    int ocupados=0;
    std::unique_ptr<std::int32_t[]> grupo; // el grupo actual, que el compresor no puede pisar
    void limitar(int k){for(auto& x:datos)x.reset();for(auto& x:donde)x=-1;ocupados=0;limite=k;}
    std::unique_ptr<Innov> fina;   // sólo si el grupo se busca con «fuerte»
    void iniciar(int total){n=total;donde.assign(std::size_t(n/bloque)+1,-1);}
    // m pares desde i, hasta 4096. De cada bloque se leen sólo los pedazos de 1024 que alguien pidió. El
    // puntero vale mientras no se pidan otros (lugares-1) bloques.
    static constexpr int pedazo=1024;
    std::array<std::uint32_t,amplio> hecho{};
    const std::int32_t* ver(int i,int m){
        if(i>=inicio)return grupo.get()+2*(i-inicio);
        const int b=i/bloque,a=i%bloque,fin=a+(n-i<m?n-i:m)-1;int k=donde[b];
#ifdef CITA_CONTAR
        cuenta.pedidos++;
#endif
        if(k<0)k=ubicar(b);
        const std::uint32_t falta=((2u<<(fin/pedazo))-(1u<<(a/pedazo)))&~hecho[k];
        if(falta)llenar(k,b,falta);
        uso[k]=++turno;
        return datos[k].get()+2*a;
    }
    PORTATIL_FUERA int ubicar(int b){
        int k=0;
        if(ocupados<limite){k=ocupados++;datos[k].reset(new std::int32_t[2*(bloque+cola)]);}
        else{for(int j=1;j<limite;j++)if(uso[j]<uso[k])k=j;donde[cual[k]]=-1;}
        cual[k]=b;donde[b]=std::int16_t(k);hecho[k]=0;
        return k;
    }
    PORTATIL_FUERA void llenar(int k,int b,std::uint32_t falta){
        hecho[k]|=falta;
        for(int e=0;falta>>e;){
            if(!(falta>>e&1)){e++;continue;}
            const int a=e;while(falta>>e&1)e++;
            const int p=b*bloque+a*pedazo,largo=(e-a)*pedazo,m=n-p<largo?n-p:largo;
#ifdef CITA_CONTAR
            cuenta.lecturas+=m;
#endif
            leer(datos[k].get()+2*a*pedazo,std::uint32_t(p),std::uint32_t(m));
        }
    }
};
}
