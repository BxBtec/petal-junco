// API de escritura de PETAL Acorde 3. Preparar una vez por obra la agenda
// con votar(x,n,hz,512). La decisión siguiente es local al Job del grupo.
#pragma once
#include "acorde.hpp"
#include "variantes.hpp"
#include "resultados/acorde3.hpp"

namespace petal::ruta::acorde {
inline const Perfil& configuracion3(){
    static const auto p=acorde3::perfil();
    return p;
}
// Entrada sin comprimir. También ejecuta el control cuando se necesita.
// Con cotejar=true se compara siempre con el control en los grupos activos.
inline Resultado anticipar(const Agenda& a,const onda::Wave& s,U pos,U n,onda::Job& job,
                            const onda::Options& backend,bool cotejar=false,doble::VistaPCM vista={}){
    return ejecutar(a,s,pos,n,job,backend,configuracion3(),acorde3::red,cotejar,vista);
}
// Entrada con la alternativa local ya comprimida. Conserva el cuerpo menor.
inline doble::Estado intentar(const Agenda& a,const onda::Wave& s,U pos,U n,onda::Job& job,
                             const onda::Options& backend){
    return doble::intentar(a,s,pos,n,job,backend,configuracion3().cfg);
}
}
