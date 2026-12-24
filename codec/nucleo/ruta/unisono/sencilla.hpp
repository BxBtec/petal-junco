// Adaptador del perfil fijo de Unísono para el pipeline de Onda.
// Iniciar una vez después del mapa de amplitud. El objeto ya inicializado
// es de lectura compartida. Cada trabajador recibe sus propios auxiliares.
#pragma once
#include "ejecutar.hpp"

namespace petal::ruta::unisono {
struct Escritor {
    Indice indice;
    Regla regla;
    mitades::Opciones ajuste;
    std::array<onda::Options,2> pred;
    void iniciar(const onda::Wave& s,Regla r=sencilla(),int temporal=7,mitades::Opciones a={},int minimo=0){
        auto admite=[](int k){return k==3 || k==4 || k==6;};
        onda::check(s.x && r.fijo==4 && admite(r.modos/10) && admite(r.modos%10),
                    "Configuración de Unísono simple inválida");
        regla=r;
        pred=predictores(s.stride);
        for(auto& p:pred)p.temporal=temporal;
        preparar(indice,s,regla,minimo);
        ajuste=a;
        ajuste.rescate=a.rescate && mitades::rescatar(indice);
    }
    Decision comprimir(const onda::Wave& s,U pos,U n,onda::Job& job,Auxiliares* a=nullptr)const{
        onda::check(s.x && U(indice.a.n)==s.n && pos<s.n && pos%grupo==0 && n==std::min(U(grupo),s.n-pos),
                    "Grupo de Unísono fuera de la obra");
        return ejecutar(indice,s,0,pos,n,job,regla,SoloUmbrales{},pred.data(),a,ajuste);
    }
};
}
