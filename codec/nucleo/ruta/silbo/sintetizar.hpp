// Mismo contrato que onda::pair_restore. No cambia el archivo ni la
// precisión de los acumuladores. Se admiten canales en áreas disjuntas.
#pragma once
#include "cascada.hpp"
#include "junco_mas.hpp"
namespace petal::ruta::silbo::lectura {
inline void sintetizar(I* a,I* b,I* r,I* t,int n,const Predictor& p,const Predictor& q){
#if defined(__aarch64__)
    if(!p.fixed && !q.fixed){
        switch((std::max(p.n,q.n)+3)&~3){
            case 4:return cascada<4,2,1,false>(a,b,r,t,n,p.a,q.a);
            case 8:return cascada<8,2,2,false>(a,b,r,t,n,p.a,q.a);
            case 12:return cascada<12,2,2,false>(a,b,r,t,n,p.a,q.a);
            case 16:return cascada<16,2,1,true>(a,b,r,t,n,p.a,q.a);
            case 20:return cascada<20,2,1,true>(a,b,r,t,n,p.a,q.a);
            case 24:return cascada<24,2,2,true>(a,b,r,t,n,p.a,q.a);
            case 28:return cascada<28,2,2,true>(a,b,r,t,n,p.a,q.a);
            case 32:return cascada<32,2,2,true>(a,b,r,t,n,p.a,q.a);
            case 36:case 40:return cascada<40,2,2,true>(a,b,r,t,n,p.a,q.a);
            case 44:case 48:return cascada<48,2,1,true>(a,b,r,t,n,p.a,q.a);
        }
    }
#elif defined(UNIVERSAL_JUNCO)
    if(mas::leer(a,b,r,t,n,p,q))return;
#endif
    pair_restore(a,b,r,t,n,p,q);
}
inline void sintetizar(I* a,I* b,I* r,int n,const Predictor& p,const Predictor& q){
    sintetizar(a,b,r,r+n,n,p,q);
}
}
