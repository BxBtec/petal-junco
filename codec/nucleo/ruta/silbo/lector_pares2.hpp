// Variantes del recorrido básico. Se mantienen independientes las cuatro
// ramas de escape y se especializa el ancho de las partes uniformes.
#pragma once
#include "../../pares/pares.hpp"
namespace petal::ruta::silbo::anchos {
using namespace onda;
template<int R,int tipo>
PORTATIL_DENTRO void una(D& x,const U* p,U& offset,const pares::Table& t,U ancho,U* z){
    U r=R<0?ancho:U(R);
    U mask=(1u<<r)-1;
    if constexpr(tipo<=2 || tipo==5){
        pares::pull(x,p,offset,t,r,mask,z);
        return;
    }
    U low=U(x);
    D v=x>>(2*r);
    U e=t.dec[v&4095];
    D next=(v>>12)*((e>>12)&4095)+(e&4095);
    D more=(next<<32)|p[offset];
    x=next<pares::L0?more:next;
    offset+=next<pares::L0;
    U key=e>>24;
    if constexpr(tipo==3){
        D a=D(key&15)|(D(key&240)<<28);
        if(key==255)[[unlikely]]{
            U h=p[offset++];
            a=D(h&65535)|(D(h>>16)<<32);
        }
        D b=D(low&mask)|(D((low>>r)&mask)<<32);
        D valor=(a<<r)|b;
        std::memcpy(z,&valor,8);
    }else{
        U a=key&15,b=key>>4;
        if(key==255)[[unlikely]]{
            U h=p[offset++];a=h&65535;b=h>>16;
        }
        z[0]=(a<<r)|(low&mask);
        z[1]=(b<<r)|((low>>r)&mask);
    }
}
template<int R,int tipo>
inline U bloque(D* __restrict x,const U* __restrict in,const pares::Table& t,U r,U* __restrict z){
    U off=0;
    D a=x[0],b=x[1],c=x[2],d=x[3];
    constexpr int vueltas=tipo==5?2:1;
    for(int i=0;i<128;i+=8*vueltas){
        #pragma clang loop unroll(full)
        for(int j=0;j<vueltas;j++){
            U* out=z+i+8*j;
            una<R,tipo>(a,in,off,t,r,out);
            una<R,tipo>(b,in,off,t,r,out+2);
            una<R,tipo>(c,in,off,t,r,out+4);
            una<R,tipo>(d,in,off,t,r,out+6);
        }
    }
    x[0]=a;x[1]=b;x[2]=c;x[3]=d;
    return off;
}
template<int tipo>
inline U extraer(D* x,const U* p,const pares::Table& t,U r,U* z){
    static_assert(pares::P==12 && pares::H==128);
    if constexpr(tipo==1 || tipo==4 || tipo==5)
        return r?bloque<-1,tipo>(x,p,t,r,z):bloque<0,tipo>(x,p,t,0,z);
    switch(r){
#define PETAL_SILBO_ANCHO(k) case k:return bloque<k,tipo>(x,p,t,r,z);
        PETAL_SILBO_ANCHO(0) PETAL_SILBO_ANCHO(1) PETAL_SILBO_ANCHO(2)
        PETAL_SILBO_ANCHO(3) PETAL_SILBO_ANCHO(4) PETAL_SILBO_ANCHO(5)
        PETAL_SILBO_ANCHO(6) PETAL_SILBO_ANCHO(7) PETAL_SILBO_ANCHO(8)
        PETAL_SILBO_ANCHO(9)
#undef PETAL_SILBO_ANCHO
        default:return bloque<-1,tipo>(x,p,t,r,z);
    }
}
}
