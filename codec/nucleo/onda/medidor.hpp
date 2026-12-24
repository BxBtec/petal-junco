// Instrumentación activada sólo al construir el binario de diagnóstico.
#pragma once
#ifdef PETAL_MEDIR
#include <array>
#include <ctime>
#include <cstdio>
namespace onda::profile {
inline long long at(){
    timespec t{};
    clock_gettime(CLOCK_THREAD_CPUTIME_ID,&t);
    return t.tv_sec*1000000000LL+t.tv_nsec;
}
struct Meter {
    struct Entry{const char* name;long long ns=0;};
    std::array<Entry,32> entries{};
    int n=0;
    long long prev=0;
    void start(){prev=at();}
    void lap(const char* label){
        auto now=at();
        int i=0;
        while(i<n && entries[i].name!=label)++i;
        if(i==n){entries[i].name=label;n++;}
        entries[i].ns+=now-prev;
        prev=now;
    }
    ~Meter(){
        for(int i=0;i<n;i++)std::fprintf(stderr,"%s=%lld ",entries[i].name,entries[i].ns);
        if(n)std::fputs("\n",stderr);
    }
};
inline thread_local Meter meter;
}
#define ETAPA_INICIO() onda::profile::meter.start()
#define ETAPA(nombre) onda::profile::meter.lap(nombre)
#else
#define ETAPA_INICIO() ((void)0)
#define ETAPA(nombre) ((void)0)
#endif
