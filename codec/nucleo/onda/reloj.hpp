#pragma once
#include <chrono>
#include <cstdio>
#include <cstdlib>
namespace onda {
// Tiempos de etapas internas opcionales, separados de la medición del CLI.
struct Reloj{
    using Clock=std::chrono::steady_clock;
    bool enabled=std::getenv("PETAL_RELOJ")!=nullptr;
    Clock::time_point now=Clock::now();
    void lap(const char* key){
        if(!enabled)return;
        auto next=Clock::now();
        double us=std::chrono::duration<double,std::micro>(next-now).count();
        std::fprintf(stderr,"%s=%.3f ",key,us);now=next;
    }
    ~Reloj(){if(enabled)std::fputs("\n",stderr);}
};
}
