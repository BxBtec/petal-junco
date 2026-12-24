// Variante opcional para evitar comprimir por segunda vez un grupo cuando
// una muestra anticipa una diferencia grande. La lectura sigue siendo exacta.
#pragma once
#include "propuesta.hpp"
#include "contraste.hpp"
namespace petal::ruta {
struct Anticipo {
    int accion=0; // 0 local, 1 muestra negativa, 2 comparación, 3 directa
    float pronostico=0;
    Trabajo trabajo;
};
inline Anticipo anticipar(const Agenda& a,const onda::Wave& s,U pos,U n,
                          onda::Job& job,const onda::Options& perfil,
                          const Presupuesto& op={},int variante=0){
    Anticipo r;
    job.refs.clear();
    auto src=s.x.get()+2*pos;
    auto prueba=generar(a,s,pos,n,op,r.trabajo);
    if(!prueba){job.compress(src,n,perfil);return r;}
    auto dst=prueba->audio.get();
    r.accion=2;
    if(n>=65536){
        float corte=65536.f;
        if(variante==0){
            r.pronostico=interno::sondeo<8,1024>(job,src,dst,int(n),perfil);
        }else if(variante==1){
            r.pronostico=interno::sondeo<16,1024>(job,src,dst,int(n),perfil);corte=49152.f;
        }else if(variante==2){
            auto zonas=interno::comparar_zonas<4096,256>(src,dst,int(n));
            r.pronostico=zonas[2]+.35f*zonas[3];corte=98304.f;
        }else{
            auto corto=interno::sondeo<8,1024>(job,src,dst,int(n),perfil);
            r.pronostico=corto;corte=49152.f;
            if(corto>=16384.f && corto<65536.f){
                auto largo=interno::sondeo<16,1024>(job,src,dst,int(n),perfil);
                if(largo>=16384.f && largo+corto>=65536.f)r.pronostico=corte;
                else r.pronostico=0.f;
            }
        }
        if(r.pronostico>=corte)r.accion=3;
        else if(r.pronostico<=-98304.f)r.accion=1;
    }
    if(r.accion!=3)job.compress(src,n,perfil);
    if(r.accion!=1){
        prueba->compress(dst,n,perfil);
        r.trabajo.candidato=prueba->bytes();
        if(r.accion==3 || prueba->bytes()<job.bytes()){
            job.replace(*prueba);r.trabajo.gana=true;
        }
    }
    return r;
}
}
