// PETAL Bandas. Lector de los grupos completos de cuatro residuos de Onda.
// Sólo para tablas de DATOS de 2^11 celdas y símbolos en [0,127] o escape 255.
// El llamador conserva la validación de escala, estados, relleno y fin de datos.
//
//   int j=petal_bandas::leer4(state,p,t.dec,k,mask,y,m);
//   for(;j<m;++j)y[j]=pull(state[j&3],p,t,k,mask);
//
#pragma once
#include <cstdint>
namespace petal_bandas {
namespace lectura {
using U=uint32_t;
using I=int32_t;
using D=uint64_t;
inline I dato(D& x,const U* p,U& pos,const U* dec,U k,U mask){
    U low=U(x)&mask;
    D v=x>>k;
    U ent=dec[v&2047u];
    D next=(v>>11)*((ent>>11)&2047u)+(ent&2047u);
    D more=(next<<32)|p[pos];
    bool take=!(next&(0ull-(1ull<<31)));
    x=take?more:next;
    pos+=take;
    U z=((ent>>24)<<k)|low;
    if(ent&0x80000000u)[[unlikely]]z=p[pos++];
    return I(z>>1)^-I(z&1);
}
}
// La posición de palabra avanza en bloques de cuatro bytes. En ARM64 un
// incremento condicional del índice evita el escalado de cada avance de puntero.
// Devuelve la cantidad de residuos leídos, un múltiplo de cuatro.
PORTATIL_DENTRO int leer4(uint64_t* state,const uint32_t*& p,
        const uint32_t* dec,uint32_t k,uint32_t mask,int32_t* y,int m){
    uint64_t a=state[0],b=state[1],c=state[2],d=state[3];
    uint32_t pos=0;
    int n=m&~3;
    for(int j=0;j<n;j+=4){
        y[j]=lectura::dato(a,p,pos,dec,k,mask);
        y[j+1]=lectura::dato(b,p,pos,dec,k,mask);
        y[j+2]=lectura::dato(c,p,pos,dec,k,mask);
        y[j+3]=lectura::dato(d,p,pos,dec,k,mask);
    }
    state[0]=a;state[1]=b;state[2]=c;state[3]=d;
    p+=pos;
    return n;
}
}
