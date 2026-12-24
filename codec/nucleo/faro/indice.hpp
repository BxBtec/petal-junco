// Centro y diferencia se analizan por ventanas independientes. La
// acumulación de votos queda en orden cronológico para conservar empates.
#pragma once
#include "../ruta/votos.hpp"
#include <atomic>
#include <future>
#include <memory>
namespace petal::ruta::faro_indice {
inline constexpr int paso=512;
struct Pico {int posicion; U clave;};
using Par=std::array<Pico,2>;
inline int cantidad(int largo){
    return std::max(0,(largo-2*interno::margen+paso-1)/paso);
}
inline void firmas(const I* x,int inicio,int fin,Par* dst){
    using namespace interno;
    for(int a=inicio+margen;a<fin-margen;a+=paso,dst++){
        auto py=maximos<true>(x+2*a,std::min(fin-margen-a,paso));
        for(int c=0;c<2;c++){
            int p=py[1-c];
            if(p<0){(*dst)[c]={0,0};continue;}
            auto y=x+2*(a+p);
            (*dst)[c]={a+p,c?signo<4>(y):signo<2>(y)};
        }
    }
}
inline Agenda agendar(const I* x,int n,int hz,int hilos){
    if(hilos<2 || n<4*grupo)return votar(x,n,hz,paso,32,32);
    if(!x || n>715827876 || hz<8000 || hz>384000 || hilos>32)
        throw std::invalid_argument("Parámetros inválidos para el índice");
    int total=(n+grupo-1)/grupo;
    constexpr int por_grupo=grupo/paso;
    auto datos=std::unique_ptr<Par[]>(new Par[total*por_grupo]);
    std::atomic<int> indice{0};
    auto buscar=[&]{
        while(true){
            int g=indice.fetch_add(1,std::memory_order_relaxed);
            if(g>=total)return;
            firmas(x,g*grupo,std::min(n,(g+1)*grupo),datos.get()+g*por_grupo);
        }
    };
    std::vector<std::future<void>> corredores;
    for(int i=1;i<std::min(total,hilos);i++)corredores.push_back(std::async(std::launch::async,buscar));
    interno::Votador v;
    buscar();
    for(auto& futuro:corredores)futuro.get();
    Agenda a;a.n=n;a.hz=hz;
    a.grupos.reserve(total);
    for(int g=0;g<total;g++){
        int inicio=grupo*g;
        int m=cantidad(std::min(grupo,n-inicio));
        auto eventos=datos.get()+g*por_grupo;
        v.comenzar();
        for(int i=0;i<m;i++)for(int c=0;c<2;c++){
            auto& f=eventos[i][c];
            if(f.clave)v.anotar(f.clave,f.posicion,inicio,c,hz/4);
        }
        a.grupos.push_back(v.cerrar(32));
    }
    v.finalizar(a,32);
    return a;
}
}
