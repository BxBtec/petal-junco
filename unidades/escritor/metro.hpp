// Instrucciones por etapa con proc_pid_rusage; resta lo que cuesta mirar.
#pragma once
#include <libproc.h>
#include <unistd.h>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
inline uint64_t mirar(){rusage_info_v4 r;proc_pid_rusage(getpid(),RUSAGE_INFO_V4,(rusage_info_t*)&r);return r.ri_instructions;}
struct Metros{uint64_t t[24]{},n[24]{};const char* nom[24]{};int pila[24],h=0;uint64_t ult=0,cos=0;uint64_t pares=0;
    Metros(){uint64_t m=~0ull;for(int i=0;i<200;i++){uint64_t a=mirar(),b=mirar();if(b-a<m)m=b-a;}cos=m;}
    void pasar(){uint64_t a=mirar();if(h)t[pila[h-1]]+=a-ult-cos;ult=a;}
    ~Metros(){if(!pares||getenv("CALLA"))return;uint64_t s=0;for(int i=0;i<24;i++)s+=t[i];for(int i=0;i<24;i++)if(n[i])fprintf(stderr,"%-28s %8.1f ins/par %5.1f %%  llamadas/unidad %.2f\n",nom[i],double(t[i])/pares,100.*t[i]/s,double(n[i])*2048/pares);fprintf(stderr,"total %.1f\n",double(s)/pares);}
};
inline Metros MT;
struct Et{Et(int i,const char* n){MT.pasar();MT.nom[i]=n;MT.n[i]++;MT.pila[MT.h++]=i;}~Et(){MT.pasar();MT.h--;}};
