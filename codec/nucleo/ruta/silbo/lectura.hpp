// Lector del flujo de parejas de Onda con el ancho de las partes uniformes
// fijado para cada recorrido de 128 innovaciones. No requiere relleno al final.
#pragma once
#include "lector_pares2.hpp"

namespace petal::ruta::silbo::anchos {
template<int modo=2>
inline void decodificar(const U* p,const U* fin,I* dst,int n){
    using namespace onda::pares;
    const auto& bank=ans::tables();
    const auto& dict=dictionary();
    int cola=n%H;
    check(n>=0 && fin-p>=9+cola,"Flujo de parejas incompleto");
    if(cola){fin-=cola;std::memcpy(dst+n-cola,fin,cola*4);}
    U code=*p++;
    D estados[4];
    std::memcpy(estados,p,32);p+=8;
    for(auto x:estados)check(x>=L0 && x<(D(1)<<63),"Estado de pareja inválido");
    for(int j=0;j<n-cola;j+=int(H)){
        I* y=dst+j;
        if(code==126)std::fill_n(y,H,0);
        else if(code==127){
            check(fin-p>=H,"Tramo literal truncado");
            std::memcpy(y,p,H*4);p+=H;
        }else{
            check(code<256 && (code&127)<=100,"Escala de pareja inválida");
            const auto& tabla=dict.t[pares::index(code)];
            U k=bits(code),r=k<10?k:0;
            auto bajos=reinterpret_cast<const B*>(p);
            if(k>=10){
                check(fin-p>=4*k,"Columnas de pareja incompletas");
                p+=4*k;
            }
            alignas(64) U z[H];
            U usados=0;
            if(fin-p>=H)usados=extraer<modo>(estados,p,tabla,r,z);
            else{
                // Cada pareja consume como máximo una palabra de
                // normalización y una para los cocientes que escapan.
                U cola_segura[H]{};
                std::memcpy(cola_segura,p,4*(fin-p));
                usados=extraer<modo>(estados,cola_segura,tabla,r,z);
                check(usados<=fin-p,"Parejas truncadas");
            }
            p+=usados;
            if(k>=10)columnas::unpack[k](bajos,z,y);
            else for(int i=0;i<int(H);i++)y[i]=undo(z[i]);
        }
        if(j+int(H)<n-cola){
            if(p<fin)code=B(code+ans::pop(estados[0],p,bank.header,0));
            else{
                const U cero=0;
                const U* h=&cero;
                code=B(code+ans::pop(estados[0],h,bank.header,0));
                check(h==&cero,"Cabecera de parejas truncada");
            }
        }
    }
    for(auto x:estados)check(x==L0,"Estado final de pareja incorrecto");
    check(p==fin,"Datos sobrantes de parejas");
}
}
