// PETAL Espiga. Entrada pública para col0fija y col0a10. El escritor lee
// recortes de la vista inmutable del PCM. El lector no usa estas decisiones.
#pragma once
#include "espiga_memoria.hpp"
#include <chrono>

namespace petal::ruta::espiga {
struct Regla {
    Opcion cfg;
    float minimo=8192;       // bytes estimados para considerar un grupo
    float seguro=1.e12f;     // desde aquí se evita el sondeo
    float descartar=-1.e12f;
    float aceptar=1.e12f;
    bool muestra=false;
};

inline Regla rapida(int nivel,bool bandas){
    if(nivel<1 || nivel>4)throw std::invalid_argument("Nivel de Espiga inválido");
    Regla r;
    auto& q=r.cfg;
    q.indice={48,512,256,0,16,true};
    q.pico=nivel==1?16:nivel==2 || (nivel==4 && bandas)?8:6;
    q.candidatos=8;
    q.paso=nivel==4?2048:8192;
    q.pruebas=2;q.confirmar=nivel==4?4:8;
    q.inicial=.18f;q.minimo=.20f;q.corte=8192;
    q.comun=true;q.directo16=true;q.ventanas=8;q.adelanto=.25f;
    r.seguro=131072;
    r.muestra=nivel>1;
    if(nivel==1)r.minimo=131072;
    if(nivel==2){
        r.minimo=bandas?98304:49152;
        r.descartar=r.aceptar=24576;
    }
    if(nivel==3){
        r.minimo=bandas?49152:32768;
        r.descartar=bandas?0:8192;
        r.aceptar=bandas?65536:24576;
    }
    if(nivel==4){
        r.minimo=bandas?32768:16384;
        r.descartar=bandas?16384:0;
        r.aceptar=bandas?49152:32768;
    }
    return r;
}
struct Tiempo {
    long long buscar=0,resta=0,base=0,extra=0;
    int prueban=0,ganan=0,citas=0;
    std::size_t local=0,candidato=0,final=0;
    float previsto=0,sondeo=0;
};
template<bool reloj,class F>
inline void registrar(long long& v,F f){
    if constexpr(reloj){
        auto t=std::chrono::steady_clock::now();f();
        v+=std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now()-t).count();
    }else f();
}
// Mantener la misma Regla y el mismo Indice mientras trabajan los grupos.
// x puede ser el PCM del mapa o el búfer de entrada del propio trabajador.
template<bool reloj=false>
inline Tiempo ejecutar(const Fuente& f,const Indice& indice,const I* x,U pos,U n,
                       onda::Job& job,const onda::Options& perfil,const Regla& regla){
    auto& cfg=regla.cfg;
    Tiempo t;
    job.refs.clear();
    auto local=[&]{
        registrar<reloj>(t.base,[&]{job.compress(x,n,perfil);});
        t.local=job.bytes();
    };
    if(!cfg.pico || indice.pico()<cfg.pico){local();return t;}
    Informe q;
    registrar<reloj>(t.buscar,[&]{consultar(f,indice,x,int(pos),int(n),cfg,q);});
    t.previsto=q.bytes;
    if(!q.elegido || q.bytes<regla.minimo){local();return t;}
    bool directo=q.bytes>=regla.seguro;
    if(!directo && regla.muestra && n>=65536){
        registrar<reloj>(t.buscar,[&]{
            t.sondeo=pronosticar(f,x,int(pos),int(n),job,perfil,cfg,q);
        });
        if(t.sondeo<regla.descartar){local();return t;}
        directo=t.sondeo>=regla.aceptar;
    }
    t.prueban=1;t.citas=q.enlaces;
    auto restar_grupo=[&](onda::Job& j){
        registrar<reloj>(t.resta,[&]{preparar(f,x,int(pos),int(n),j,cfg,q);});
    };
    auto comprimir=[&](onda::Job& j){
        registrar<reloj>(t.extra,[&]{j.compress(j.audio.get(),n,perfil);});
        t.candidato=j.bytes();
    };
    if(directo){
        restar_grupo(job);
        comprimir(job);
        t.ganan=1;
    }else{
        auto candidato=std::make_unique<onda::Job>();
        restar_grupo(*candidato);
        local();
        comprimir(*candidato);
        if(t.candidato<t.local){job.replace(*candidato);t.ganan=1;}
    }
    return t;
}
}
