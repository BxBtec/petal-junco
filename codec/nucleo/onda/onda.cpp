// PETAL Onda. Contenedor nativo experimental para PCM de 16 o 24 bits, 2 canales.
// Campos y palabras en little endian. Los modelos del lector están incluidos.
#define PETAL_UNISONO
#define PETAL_UNISONO_RESTA
#define PETAL_UNISONO_PRISMA
#include "modos.hpp"
#include "../faro/seleccion.hpp"
#include "reloj.hpp"
#include "carga.hpp"
#include "ganancia.hpp"
#include "ganancia16.hpp"
#include "alfabeto.hpp"
#include "alfabeto16.hpp"
#include "afines.hpp"
#include "repeticion.hpp"
#include "archivo.hpp"
#include "../red/eleccion.hpp"
#include "../ruta/ruta.hpp"
#include "../ruta/preventiva.hpp"
#include "../ruta/acorde3.hpp"
#include "../ruta/espiga_rapida.hpp"
#include "../ruta/archivo_compacto.hpp"
#include "../ruta/unisono/sencilla.hpp"
#include "../ruta/silbo.hpp"
#include "../ruta/silbo/alternar.hpp"
#include "../brujula/foco.hpp"
#include "../picos/curvas.hpp"
#ifdef PETAL_PULSO
#include "../planos/cambiar.hpp"
#endif
#include <string>
#include "corta.hpp"
#include "plan.hpp"
#include "../../cola.hpp"
namespace onda {
constexpr U magic=0x41544550u,signature=0x0000044cu;
constexpr U meta_max=16u<<20;
inline int io_method(){
    auto setting=std::getenv("PETAL_LECTURA");
    return setting?std::clamp(std::atoi(setting),0,2):0;
}
// Renovar la vista entre grupos de un único trabajador. Si el sistema
// rechaza un mapeo adicional sigue disponible la vista inicial del WAV.
struct VistaEspiga {
    bool activa=false;
#if defined(__APPLE__) || defined(__linux__)
    void* region=MAP_FAILED;
    size_t longitud=0;
    int restante=0;
    VistaEspiga()=default;
    VistaEspiga(const VistaEspiga&)=delete;
    ~VistaEspiga(){if(region!=MAP_FAILED)munmap(region,longitud);}
#endif
    const B* muestra(Reader& archivo,const B* pcm){
#if defined(__APPLE__) || defined(__linux__)
        if(!activa)return pcm;
        if(!restante){
            if(region!=MAP_FAILED && munmap(region,longitud))return pcm;
            longitud=archivo.length;
            region=mmap(nullptr,longitud,PROT_READ,MAP_PRIVATE,fileno(archivo.file.get()),0);
            if(region==MAP_FAILED)return pcm;
            restante=8;
        }
        --restante;
        return static_cast<const B*>(region)+(pcm-archivo.base);
#else
        (void)archivo;return pcm;
#endif
    }
};
// El índice consulta un grupo por vez. La búsqueda posterior necesita
// como máximo los últimos 2^24 pares y el margen del filtro de diferencias.
struct PistaRodante {
    static constexpr U memoria=U(petal::ruta::demora_max)+1;
    static constexpr U conservar=memoria+N;
    static_assert(G==petal::ruta::grupo && memoria%G==0 && N>=petal::ruta::interno::margen);
    std::vector<B> requerida;
    std::unique_ptr<I[]> seccion;
    U fin=0,sum=0;
    bool activa()const{return !requerida.empty();}
    petal::ruta::Agenda preparar(Reader& r,const Wave& s,const grid::Stream* escala,
                                const density::Stream* densidad,int minimo=0,
                                faro::Muestra* detector=nullptr){
        using namespace petal::ruta;
        auto origen=std::ftell(r.file.get());
        check(!r.base && origen>=0,"No se puede recorrer la fuente de Acorde");
        Agenda agenda;
        agenda.n=int(s.n);agenda.hz=int(s.hz);
        auto grupos=(s.n+G-1)/G;
        agenda.grupos.reserve(grupos);
        requerida.resize(grupos);
        std::unique_ptr<I[]> almacen(new I[2*G+4]);
        auto tmp=almacen.get()+4;
        std::unique_ptr<B[]> raw(new B[s.stride*G]);
        petal::ruta::interno::Votador v;
        auto votos=minimo?minimo:acorde::configuracion3().cfg.muestra.votos;
        for(U i=0;i<s.n;i+=G){
            U m=std::min(s.n-i,G);
            r.read(raw.get(),m*s.stride);
            sum=crc(raw.get(),m*s.stride,sum);
            unpack(raw.get(),tmp,int(m),s.stride);
            if(escala)escala->apply(tmp,i,m);
            if(densidad)densidad->apply(tmp,m);
            if(detector){
                detector->sumar(tmp,i,i+m,s.n);
                if(i+m<s.n)std::copy_n(tmp+2*m-4,4,tmp-4);
            }
            auto candidatas=v.tomar(tmp,int(i),int(i+m),int(s.hz)/4,512,32,int(i));
            bool activa=false;
            for(const auto& lado:candidatas)
                activa|=!lado.empty() && lado.front().votos>=votos;
            if(activa){
                U g=i/G;
                auto primero=i>conservar?(i-conservar)/G:0;
                for(U j=primero;j<g;j++)if(!requerida[j])requerida[j]=1;
                requerida[g]=2;
            }
            agenda.grupos.push_back(std::move(candidatas));
        }
        v.finalizar(agenda,32);
        check(!std::fseek(r.file.get(),origen,SEEK_SET),"No se pudo volver al primer grupo de Acorde");
        if(escala)escala->verify(sum);
        if(densidad)check(densidad->sum==sum,"Cambió el PCM antes de indexar Acorde");
        return agenda;
    }
    petal::ruta::doble::VistaPCM incorporar(const Wave& s,const I* x,U pos,U n){
        check(pos==fin && !(pos%G) && n<=G,"Grupos de Acorde fuera de orden");
        constexpr U capacidad=petal::ruta::familia::modulo;
        constexpr U espejo=8192;
        static_assert(capacidad%G==0 && capacidad>=conservar+G && G>=espejo);
        auto estado=requerida[pos/G];
        auto lugar=pos%capacidad;
        I* base=nullptr;
        if(estado){
            if(!seccion)seccion.reset(new I[2*(N+std::min(s.n,capacidad)+espejo)]);
            base=seccion.get()+2*N;
            std::copy_n(x,2*n,base+2*lugar);
            // Los tramos vecinos al borde se consultan contiguos, incluso
            // en el fundido. El espejo no modifica el retardo serializado.
            if(!lugar && s.n>capacidad)
                std::copy_n(x,2*std::min(n,espejo),base+2*capacidad);
            if(lugar+n==capacidad)
                std::copy_n(x+2*(n-N),2*N,base-2*N);
        }
        fin=pos+n;
        return {estado==2?base:nullptr,pos-lugar};
    }
    void ejecutar(const petal::ruta::Agenda& agenda,const Wave& s,const I* x,U pos,U n,
                  Job& job,const Options& op){
        auto vista=incorporar(s,x,pos,n);
        if(!vista.datos){job.refs.clear();job.compress(x,n,op);return;}
        petal::ruta::acorde::anticipar(agenda,s,pos,n,job,op,false,vista);
    }
};
void encode(const char* src,Writer& out,Options op,bool simple=false){
    Reloj stamp;Reader input(src);Wave s(input);
    std::vector<I> probe;
    bool inspect16=op.digital && grid::probe16(input,s,probe,op.density!=0);
    bool inspect=(op.map||op.gain) && possible_map(input,s,&probe);
    // Si se materializa el PCM, Espiga ya tiene acceso aleatorio.
    // Evitar que el mapeo y la copia completa ocupen RAM al mismo tiempo.
    if(!op.light)input.map(io_method());
    bool rodante=!input.base && op.workers==1 && op.memory==4 && op.quick==3 && op.density==1
                 && !op.mix && !op.route && !op.ensemble && !op.legacy && !op.light && s.n>=12*G
                 && (s.n>petal::ruta::familia::modulo || inspect || inspect16)
                 && petal::ruta::acorde::configuracion3().cfg.familia
                 && !petal::ruta::acorde::configuracion3().cfg.bandas.tipo;
    // Sólo se activa con PETAL_RAM=1 y un trabajador. Cuando se
    // solicitó entrada mapeada se conserva esa ruta.
    const char* entorno=op.workers==1?std::getenv("PETAL_RAM"):nullptr;
    bool acotar=entorno && !std::strcmp(entorno,"1") && !input.base;
    bool mapaSimple=acotar && simple && !op.memory && !op.light && !op.mix &&
                    !op.legacy && !op.affine && !op.picos && !op.quick;
    bool ruedaSilbo=acotar && op.silbo && op.memory==4 &&
                    op.density==2 && !op.light && !op.mix && !op.route && !op.ensemble &&
                    !op.legacy && !op.picos &&
                    s.n>=12*G && (s.n>petal::ruta::familia::modulo || inspect || inspect16) &&
                    petal::ruta::acorde::configuracion3().cfg.familia &&
                    !petal::ruta::acorde::configuracion3().cfg.bandas.tipo;
    // Perfiles que sólo citan pasajes con la búsqueda por votos: no hace falta la obra en memoria.
    Corta corta;
    const bool breve=op.silbo && !(op.presupuesto && op.busca_regla) && !op.faro_mira() && op.memory==4 && op.density==2 && !op.light && !op.mix && !op.route &&
                     !op.ensemble && !op.legacy && !op.picos && !op.alternar && !input.base && !ruedaSilbo && !(entorno && !std::strcmp(entorno,"0"));
    if(breve)corta.abrir(src,input,s);
    stamp.lap("wav");
    Bytes meta;
    std::unique_ptr<affine::Stream> afin;std::unique_ptr<Mapa18> mapa;
    std::unique_ptr<grid::Stream> scales;
    std::unique_ptr<density::Stream> compact;
    std::unique_ptr<alphabet::Stream> levels;
    U flags=0;op.stride=s.stride;
    auto load=[&]{
        if(!s.x){
            load_track(input,s,op.workers,load_method());
            stamp.lap("carga");
        }
    };
    if(inspect16 && rodante){
        auto e=grid::learn16(probe,op.workers,true);
        if(e[0].producto()*e[1].producto()>fijo::exp2(.10)){
            auto plan=std::make_unique<grid::Stream>(e);
            if(plan->prepare(input,s,meta)){
                flags=2;scales=std::move(plan);
            }else{
                load();
                if(grid::apply(s,e,op.workers,meta))flags=2;
            }
        }
        if(!flags){
            auto tab=std::make_unique<density::Stream>();
            if(!s.x && tab->prepare(input,s,meta)){
                flags=8;compact=std::move(tab);
            }else{
                load();
                if(density::encode(s,meta))flags=8;
            }
        }
    }else if(inspect16 && (breve || ruedaSilbo || (op.density==2 && op.light && !op.memory && !op.mix &&
       !op.legacy && !op.affine && op.workers==1))){
        auto tab=std::make_unique<density::Stream>();
        if(tab->prepare(input,s,meta)){
            flags=8;compact=std::move(tab);
        }else{
            auto e=grid::learn16(probe,op.workers,true);
            if(e[0].producto()*e[1].producto()>fijo::exp2(.10)){
                auto plan=std::make_unique<grid::Stream>(e);
                if(plan->prepare(input,s,meta)){
                    flags=2;scales=std::move(plan);
                }else if(!breve){
                    load();
                    if(grid::apply(s,e,op.workers,meta))flags=2;
                }
            }
            if(!flags && !breve)load();
        }
    }else if(inspect16){
        if(op.density==2){
            load();
            if(density::encode(s,meta))flags=8;
        }
        if(!flags && op.density!=3){
            auto e=grid::learn16(probe,op.workers,op.density!=0);
            if(e[0].producto()*e[1].producto()>fijo::exp2(.10)){
                load();
                if(grid::apply(s,e,op.workers,meta))flags=2;
            }
        }
        if(!flags && (op.density==1||op.density==3)){
            load();
            if(density::encode(s,meta))flags=8;
        }
    }
    if(inspect){
        auto e=op.gain&&!op.legacy?grid::learn(probe,op.workers):std::array<grid::Escala,2>{};
        bool grid_found=e[0].producto()*e[1].producto()>fijo::exp2(.10);
        bool rank=op.map && sparse(probe.data(),U(probe.size()/2));
        if(grid_found && op.gain && (breve || rodante || ruedaSilbo || mapaSimple || (op.light && !op.mix && !op.memory &&
           !op.legacy && !op.affine && op.workers==1))){
            auto plan=std::make_unique<grid::Stream>(e);
            if(plan->prepare(input,s,meta)){
                flags=2;scales=std::move(plan);
            }
        }
        if(!flags && rank && (op.light || mapaSimple) && !op.mix && !op.memory && !op.legacy &&
           !op.affine && op.workers==1 && e[0].producto()==1 && e[1].producto()==1){
            auto plan=std::make_unique<alphabet::Stream>();
            if(plan->prepare(input,s,meta)){
                flags=plan->raw?0:3;levels=std::move(plan);
            }
        }
        if(breve && !flags && (grid_found || rank)){
            devolver();
            if(op.affine && rank){
                afin=std::make_unique<affine::Stream>();
                if(afin->prepare(int(s.n),[&](const affine::Stream::Visita& f){corta.recorrer(f);},meta))flags=8;
                else{afin.reset();meta.clear();}
            }
            if(!flags && op.map){
                auto plan=std::make_unique<alphabet::Stream>();
                if(plan->prepare(input,s,meta)){flags=plan->raw?0:3;levels=std::move(plan);}
                else if(devolver();s.n>=(1u<<20)){ // no hay alfabeto y el descarte de G18 no alcanzó
                    mapa=std::make_unique<Mapa18>();
                    if(mapa->prepare(int(s.n),[&](const Mapa18::Visita& f){corta.recorrer(f);},meta))flags=1;
                    else{mapa.reset();meta.clear();}
                }
            }
        }
        if(!breve && !flags && !levels && (op.legacy || grid_found || rank)){
            load();
            if(op.gain && s.n<=500000000u && (op.legacy?petal::compactar(s.x.get(),s.n,meta):
                    grid::apply(s,e,op.workers,meta)))flags=2;
            if(!flags && op.affine && rank && affine::encode(s.x.get(),int(s.n),meta))flags=8;
            if(!flags && op.map){
                if(!op.legacy && alphabet::encode(s,meta))flags=3;
                else{meta=reduce(s);flags=meta.empty()?0:1;}
            }
        }
    }
    std::vector<I>().swap(probe);
    stamp.lap("mapa");
    if(meta.size()>meta_max){
        // La señal original sigue en disco y ninguna salida depende del mapa.
        if(!s.x){meta.clear();flags=0;scales.reset();levels.reset();compact.reset();afin.reset();mapa.reset();}else{
        Reader restart(src);Wave original(restart);original.load(restart);
        s=std::move(original);meta.clear();flags=0;scales.reset();levels.reset();compact.reset();
        }
    }
    if(op.picos && s.stride==4 && !flags){
        load();
        if(picos::probar(s.x.get(),int(s.n),op.picos)){
            s.stride=op.stride=6;
            flags=picos::marca;
        }
    }
    music::Analysis melody,second;
    if(op.fanal){
        int k=(op.fanal-1)%4;
        if(s.stride==6){
            op.taps=k==3?64:32;
            if(k==1 || k==3)op.basis=3;
            if(k>=2)op.order=24;
        }else{
            if(k==1 || k==3)op.basis=3;
            if(k>=2)op.order=20;
        }
    }
    const bool detallar=op.mix>=38 && std::getenv("PETAL_INFORME");
    Selection collection;
    if(op.mix){
        collection.init(op);
        load();
    }
    Options other=op;
    petal::ruta::Plan plan;
    petal::ruta::Agenda pista;
    petal::ruta::Presupuesto budget;
    budget.candidatos=8;budget.votos=6;budget.grupo_min=8192;
    if(s.n<std::min(s.hz,U(32768)))op.memory=0;
    PistaRodante pistaTemporal;
    namespace uni=petal::ruta::unisono;
    namespace sil=petal::ruta::silbo;
    std::unique_ptr<sil::Rapido> silbo;escritor::Plan plan_refs;
    std::unique_ptr<uni::Escritor> unisono;
    brujula::Foco foco;
    if(op.mix>=38){
        load();
        unisono=std::make_unique<uni::Escritor>();
        unisono->iniciar(s,uni::sencilla(),64,{60,2,true,8192,4,.05},64);
    }
    if(op.silbo){
        faro::Muestra muestra;
        bool seleccion=(op.faro>=17 && op.faro<=26) || op.faro>=43;
        auto detector=ruedaSilbo && !s.x && seleccion?&muestra:nullptr;
        if(detector)detector->iniciar(op.faro,s.n);
        if(ruedaSilbo && !s.x)
            pista=pistaTemporal.preparar(input,s,scales.get(),compact.get(),sil::Rapido::umbral,detector);
        else if(breve && !s.x){
            corta.scales=scales.get();corta.compact=compact.get();corta.levels=levels.get();corta.afin=afin.get();corta.mapa=mapa.get();
            devolver();
            if(op.presupuesto>0 && s.n>=G && s.n<=op.pares_max){plan_refs.iniciar(s,op,&corta);pista=plan_refs.m.a.a;}
            else{corta.agendar(op.workers,sil::Rapido::umbral);pista=std::move(corta.agenda);}
            devolver();
        }
        else load();
        if(op.presupuesto>0 && s.x){plan_refs.iniciar(s,op);if(plan_refs.m.a.a.n)pista=plan_refs.m.a.a;}
        silbo=std::make_unique<sil::Rapido>();
        silbo->iniciar(s,op.silbo==7?6:op.silbo,op.workers,std::move(pista));
        if(op.silbo==7){silbo->op.order=16;silbo->op.causal=5;}
        if(op.fanal)silbo->op=op;
        if(op.faro)silbo->op=faro::elegir(s,op,detector);
        stamp.lap("referencias");
    }else if(op.unison){
        load();
        if(op.foco)foco.init(op);
        unisono=std::make_unique<uni::Escritor>();
        unisono->iniciar(s,uni::sencilla(),64,
                         {60,2,true,8192,op.orden_enlace,.05,op.control_memoria},op.minlag);
        stamp.lap("referencias");
    }else if(op.memory && rodante && !s.x){
        pista=pistaTemporal.preparar(input,s,scales.get(),compact.get());
        stamp.lap("referencias");
    }else if(op.memory){
        std::array<memoria::Transformada,2> planes;
        load();
        if(op.route)plan=petal::ruta::elegir(s.x.get(),int(s.n),int(s.hz),op.route,op.ensemble);
        if(op.quick)pista=petal::ruta::votar(s.x.get(),int(s.n),int(s.hz));
        else if(!op.route || plan.habilita(2))melody.prepare(s,op,planes);
        if(op.ensemble && (!op.route || plan.habilita(1))){
            other.pre=1;
            if(op.ensemble>=2){
                other.neighbors=true;other.minlag=64;other.limit_lags=64;other.spacing=1;
            }
            second.prepare(s,other,planes);
        }
        stamp.lap("referencias");
    }
    // La búsqueda rápida necesita una vista aleatoria incluso cuando
    // el sistema no puede mapear el WAV o se descartó un mapa de niveles.
    if(op.light && !s.x){
        input.map(2);
        if(!input.base){
            load();
            if(scales){
                scales->verify(s.sum);
                scales->apply(s.x.get(),0,s.n);
                scales.reset();
            }
            if(compact){
                check(s.sum==compact->sum,"Cambió el mapa PCM16 durante la carga");
                compact->apply(s.x.get(),s.n);
                compact.reset();
            }
            if(levels){
                check(s.sum==levels->sum,"Cambió el alfabeto durante la carga");
                levels->apply(s.x.get(),s.n);
                levels.reset();
            }
        }
    }
    U h[7]={magic,signature,s.hz,s.n,s.sum,flags|(op.stride==4?4u:0u),U(meta.size())};
    auto write_header=[&]{
        out.write(h,sizeof(h));out.word(crc(meta.data(),meta.size(),crc(h,sizeof(h))));
    };
    write_header();
    out.write(meta.data(),meta.size());
    stamp.lap("cabecera");
    const B* view=!s.x && input.base?input.take(size_t(s.n)*s.stride):nullptr;
    namespace quick=petal::ruta::espiga;
    quick::Fuente source(s,view);
    source.scales=scales.get();
    source.compact=compact.get();
    source.levels=levels.get();
#if defined(__APPLE__) || defined(__linux__)
    if(view && op.light && op.workers==1){
        source.archivo=fileno(input.file.get());
        source.base=off_t(view-input.base);
    }
#endif
    VistaEspiga window;
    quick::Regla rule;
    quick::Indice index;
    if(op.light){
        rule=quick::rapida(op.light,op.depth!=0);
        index=quick::escuchar(source,rule.cfg.indice);
        // El índice no mueve la posición del descriptor WAV. Reservar la
        // vista para recortes de la fuente y usar lectura secuencial para
        // los grupos que ya necesitan una conversión de amplitudes.
        window.activa=view && op.workers==1 && input.length>=(48u<<20)
                      && index.pico()>=rule.cfg.pico;
        if(view && op.workers==1 && (scales || compact || levels || index.pico()<rule.cfg.pico))view=nullptr;
        stamp.lap("indice");
    }
    pipeline(s.n,op.workers,[&](Job& job,U,U m){
            if(!s.x && !view){
                size_t bytes=s.stride*m;
                check(std::fread(job.body(),1,bytes,input.file.get())==bytes,"Entrada incompleta");
            }
        },[&](Job& job,U i,U m){
            auto part=window.muestra(input,source.wav);
            if(!s.x){
                auto p=view?part+size_t(i)*s.stride:job.body();
                job.original_crc=crc(p,s.stride*m);
                unpack(p,job.audio.get(),m,s.stride);
                if(scales)scales->apply(job.audio.get(),i,m);
                if(compact)compact->apply(job.audio.get(),m);
                if(levels)levels->apply(job.audio.get(),m);
                if(afin)afin->apply(job.audio.get(),m);
                if(mapa)mapa->apply(job.audio.get(),i,m);
            }
            job.refs.clear();
            auto x=s.x?s.x.get()+2*i:job.audio.get();
            if(silbo){
                thread_local sil::Trabajo aux;
                if(plan_refs.toca(i)){
                    if(s.x)plan_refs.comprimir(s,i,m,job,aux,silbo->op);
                    else{auto c=corta.tomar(job.audio,i);plan_refs.comprimir(s,i,m,job,aux,silbo->op,c.get());corta.dejar(std::move(c));}
                }
                else if(pistaTemporal.activa()){
                    auto vista=pistaTemporal.incorporar(s,x,i,m);
                    if(vista.datos)silbo->comprimir(s,i,m,job,aux,vista);
                    else job.compress(x,m,silbo->op);
                }else if(breve && !s.x){
                    if(uni::votos(silbo->indice.a,int(i))<sil::Rapido::umbral)job.compress(x,m,silbo->op);
                    else{
                        auto c=corta.tomar(job.audio,i);
                        silbo->comprimir(s,i,m,job,aux,{c->grupo.get(),i,c.get()});
                        corta.dejar(std::move(c));
                    }
                }else silbo->comprimir(s,i,m,job,aux);
                // El grupo sin referencias también participa en Alternar.
                if(op.alternar){
                    thread_local sil::Alternar otro;
                    otro.probar(job,m,U(op.alternar));
                }
                return;
            }
            if(unisono && !op.mix){
                thread_local uni::Auxiliares aux;
                if(foco.abreviar(s,i,m,job,*unisono,aux))return;
                unisono->comprimir(s,i,m,job,&aux);
                foco.ajustar(s,i,m,job,aux);
                return;
            }
            if(op.light){
                auto local=source;local.wav=part;
                quick::ejecutar(local,index,x,i,m,job,op,rule);
                return;
            }
            if(op.mix){
                const I* melodia=nullptr;
                brujula::Registro registro;
                Bytes referencias;
                if(unisono){
                    thread_local uni::Auxiliares aux;
                    unisono->comprimir(s,i,m,job,&aux);
                    if(!job.refs.empty()){
                        melodia=aux.ref->audio.get();
                        referencias=job.refs;
                    }
                }
                collection.choose(s,i,m,job,op,
                    op.memory && plan.probar(int(i),2)?&melody:nullptr,
                    op.ensemble && op.memory && plan.probar(int(i),1)?&second:nullptr,
                    melodia,referencias,detallar?&registro:nullptr);
                [[maybe_unused]] size_t inicial=job.bytes(),rans=inicial;
                if(op.entropy>=2)job.condition(m);
#ifdef PETAL_PULSO
                rans=job.bytes();
                if(op.entropy>=3)job.refine(m,op.entropy-2);
                // Al recortar una cresta, la frecuencia de ceros en los
                // planos puede invertir el orden hallado con rANS.
                if(op.mix>=38)for(int perfil:{26,28}){
                    if((job.words[0]>>16)==1 && int((job.words[0]>>8)&31)==perfil)continue;
                    if(perfil==26?!picos::candidato(x,m,s.stride):
                       !op.copa || !picos::monofonico(x,m,s.stride))continue;
                    auto rail=std::make_unique<Job>();
                    auto p=policy(perfil==26?"w26":"w28");p.stride=s.stride;
                    rail->compress(x,m,p);
                    auto a=rail->bytes();
                    rail->condition(m);
                    auto b=rail->bytes();
                    rail->refine(m,3);
                    if(rail->bytes()<job.bytes()){
                        job.replace(*rail);inicial=a;rans=b;registro.origen=0;
                    }
                }
#endif
                if(detallar){
                    U indicador=job.words[0];
                    if((indicador&255)==piso::tag)indicador=job.words[1+(indicador>>8)];
                    std::fprintf(stderr,"%u,%u,%d,%d,%d,%d,%u,%zu,%zu,%zu,%zu\n",i,m,registro.pruebas,
                                 registro.origen,registro.sin_fir,registro.sin_motivos,indicador,
                                 job.refs.size(),inicial,rans,job.bytes());
                }
                return;
            }
            Options selected=op;
            if(op.selector){
                int k=op.selector==1?petal::elegir(x,int(m),s.hz):petal::elegir_tamano(x,int(m),s.hz);
                selected=candidate(k);selected.stride=s.stride;
            }
            if(op.memory && op.quick>=2){
                if(pistaTemporal.activa())pistaTemporal.ejecutar(pista,s,x,i,m,job,selected);
                else if(op.quick==3)petal::ruta::acorde::anticipar(pista,s,i,m,job,selected);
                else petal::ruta::anticipar(pista,s,i,m,job,selected,budget);
                if(op.entropy==2)job.condition(m);
                return;
            }
            job.compress(x,m,selected);
            if(op.memory){
                job.refs.clear();
                if(op.quick){
                    petal::ruta::intentar(pista,s,i,m,job,selected,budget);
                    if(op.entropy==2)job.condition(m);
                    return;
                }
                if(op.ensemble>=2){
                    auto trial=std::make_unique<Job>();
                    Options local=selected;local.basis=3;
                    trial->compress(x,m,local);
                    if(trial->bytes()<job.bytes())job.replace(*trial);
                }
                if(!op.route || plan.probar(int(i),2))melody.attempt(s,i,m,job,selected);
                if(op.ensemble && (!op.route || plan.probar(int(i),1)))second.attempt(s,i,m,job,other);
            }
            if(op.entropy==2)job.condition(m);
        },[&](Job& job,U,U m){
            if(!s.x)h[4]=U(crc32_combine(h[4],job.original_crc,s.stride*m));
            // Unísono puede encontrar una repetición dentro del primer grupo,
            // aun cuando la pista sea demasiado corta para la búsqueda larga.
            // El cuerpo ganador decide si corresponde escribir referencias.
            if(!job.refs.empty()){
                h[5]|=32;
                music::flush(out,job.refs);
            }
            job.flush(out);
        },(op.silbo || op.unison || op.mix>=38)?std::min(8,op.workers):0);
    if(pistaTemporal.activa())check(h[4]==pistaTemporal.sum,"Cambió el PCM durante la escritura de Acorde");
    if(breve && !s.x){corta.sumas.push_back(corta.sum);for(U c:corta.sumas)check(h[4]==c,"Cambió el WAV durante la escritura");}
    if(scales)scales->verify(h[4]);
    if(levels)check(h[4]==levels->sum,"Cambió el PCM del alfabeto durante la lectura");
    if(compact)check(h[4]==compact->sum,"Cambió el PCM16 durante la lectura");
    if(!s.x || (h[5]&32)){
        check(!std::fseek(out.file.get(),0,SEEK_SET),"Error al completar la cabecera");
        write_header();
    }
    stamp.lap("proceso");
}
void decode(const char* src,Writer& out,int threads){
    Reloj stamp;Reader r(src);r.map(io_method());
    U h[7];r.read(h,sizeof(h));
    U hz=h[2],n=h[3],expected=h[4],flags=h[5]&11,stride=(h[5]&4)?4:6,length=h[6],checksum=r.word();
    check(h[0]==magic && h[1]==signature,"Firma PETAL o versión inválida");
    check(hz>=8000 && hz<=384000 && n>0 && n<=riff_max,"Descripción de audio inválida");
    U indicator=h[5]&~48u;
    const bool recortar=indicator==picos::marca;
    const U salida=recortar?4:stride;
    check((h[5]&48)!=48,"Señales de motivos incompatibles");
    check((indicator<=4 || indicator==6 || indicator==8 || indicator==12 || recortar) &&
          length<=meta_max && (length!=0)==(flags!=0),"Metadatos no admitidos");
    Bytes meta(length);
    r.read(meta.data(),length);
    check(crc(meta.data(),length,crc(h,sizeof(h)))==checksum,"Cabecera dañada");
    alphabet::Decoder ranks;MapDecoder map;petal::LectorGanancias gain;
    affine::Decoder levels;
    density::Reader16 density16;
    if(indicator==8)levels.init(meta,n);
    if(indicator==12)density16.init(meta);
    if(flags==1)map.init(meta,n);
    if(flags==3)ranks.init(meta);
    if(flags==2)check(gain.iniciar(meta.data(),meta.size(),int(n)),"Descripción de rejilla inválida");
    bool memory=bool(h[5]&48);
    static_assert(G==64*petal::niveles::bloque);
    const bool parallel_gain=flags==2 && !memory && threads>1 && n>G;
    std::vector<petal::LectorGanancias::Ventana> windows(parallel_gain?(n+G-1)/G:0);
    petal::ruta::espiga::ArchivoDisperso archive;
    if(memory)archive.preparar(r,n,stride==4 && !flags,h[5]&16);
    wave_header(out,hz,n,salida);stamp.lap("cabecera");
    U sum=0;
    auto pack_group=[&](Job& job,U pos,U m){
            I* x=job.audio.get();
            if(flags==1)for(U j=0;j<m;j+=N)map.restore(x+2*j,pos+j,std::min(m-j,U(N)));
            if(flags==3)ranks.restore(x,m);
            if(indicator==8)levels.restore(x,pos,m);
            if(indicator==12)density16.restore(x,m);
            if(flags==2)check(parallel_gain?gain.aplicar(x,windows[pos/G]):gain.restaurar(x,pos,m),
                              "Error al restaurar amplitudes");
            if(recortar)for(U j=0;j<2*m;j++)x[j]=picos::recortar(x[j]);
            pack(x,job.body(),m,salida);
            job.original_crc=crc(job.body(),m*salida);
    };
    auto ordered=[&](const Job& job){
        return (flags==2 && !parallel_gain) || (memory && (flags || recortar || !job.refs.empty()));
    };
    pipeline(n,threads,[&](Job& job,U pos,U m){
            U payload=memory?music::load(r,job.refs,h[5]&16):r.word();
            job.load(r,m,payload);
            if(parallel_gain)check(gain.separar(windows[pos/G],pos,m),"Error al restaurar amplitudes");
        },[&](Job& job,U pos,U m){
            job.expand(m,stride);
            if(!ordered(job))pack_group(job,pos,m);
        },[&](Job& job,U pos,U m){
            if(memory)archive.restore(job.audio.get(),int(pos),int(m),stride,job.refs);
            if(ordered(job))pack_group(job,pos,m);
            if(memory)archive.guardar(job.body(),int(pos),int(m));
            sum=U(crc32_combine(sum,job.original_crc,salida*m));
            out.write(job.body(),salida*m);
        });
    stamp.lap("proceso");
    check(sum==expected,"Falló el CRC del PCM final");cola::terminar(r);
}
}
namespace {
struct PerfilPublico {const char *nombre, *modo, *uso;};
// Tabla única para la CLI, el paquete reproducible y el protocolo de medición.
// Los identificadores internos siguen disponibles para reproducir el laboratorio.
constexpr PerfilPublico publicados[]={
    {"instantaneo","rayo0","Transferencia de PCM con procesamiento mínimo"},
    {"ligero","espiga0","Predicción corta y lectura por columnas"},
    {"veloz","azahar2","Predicción local con análisis de costo acotado"},
    {"rapido","junco1","Junco 1. Uso general, predicción local y memoria musical"},
    {"fuerte","esc:16,1,0,0,0,16,40,12,0,7,30,0,25,48,2","Junco universal. Un poco más de ahorro, escribe casi el doble de lento"},
    {"normal","esc:16,1,0,0,0,0,0,0,0,7,30,0,20,48,1","Junco universal, el que se usa si no se indica otro"},
    {"equilibrado","armonia5","Selección por energía y relación entre canales"},
    {"memoria","arco1","Arco 1. Comparación de pasajes repetidos con variaciones"},
#ifdef PETAL_PRECISION
    {"archivo","opal3","Predicción adaptativa de alta precisión"},
#ifdef PETAL_PULSO
    {"maximo","magnolia6","Búsqueda extensa por grupos. Experimental y muy lenta"},
#endif
#endif
};
std::string resolver(std::string modo){
    if(modo=="auto")modo="normal";
    if(modo=="memoria_v4")return "memoria";
    for(const auto& p:publicados)if(modo==p.nombre)return p.modo;
    return modo;
}
}
int main(int argc,char** argv){
    using namespace onda;
    if(argc==2 && std::string(argv[1])=="--perfiles"){
        for(const auto& p:publicados)std::printf("%s\t%s\t%s\n",p.nombre,p.modo,p.uso);
        return 0;
    }
    if(argc==2 && std::string(argv[1])=="--version"){
        std::puts("PETAL G19.1 (experimental, contenedor v4)");return 0;
    }
    // Sin perfil: programa entrada salida.
    char porOmision[]="normal",*completos[]={argv[0],porOmision,argc==3?argv[1]:nullptr,argc==3?argv[2]:nullptr,nullptr};
    if(argc==3 && std::string(argv[1])!="leer"){argv=completos;argc=4;}
    if(argc!=4 && argc!=5){
        std::fprintf(stderr,"Uso: %s [perfil|leer] entrada salida [hilos]\n"
                            "Sin perfil usa «normal», con un hilo. Perfiles: %s --perfiles\n",argv[0],argv[0]);return 2;
    }
    try{
        const std::string mode=resolver(argv[1]);
        auto op=policy(mode);
        if(argc==5){
            char* end=nullptr;
            auto k=std::strtol(argv[4],&end,10);
            check(end && !*end && k>=1 && k<=32,"Se admiten entre 1 y 32 hilos");
            op.workers=int(k);
        }
        Writer out(argv[3]);
        try{
            if(mode=="leer")decode(argv[2],out,op.workers);
#ifdef PETAL_PULSO
            else if(mode=="recalcular")recode(argv[2],out,op.workers,2);
            else if(mode=="recalcular3")recode(argv[2],out,op.workers,3);
#endif
            else encode(argv[2],out,op,mode=="cascada16" || mode=="centro");
            out.end();
        }catch(...){
            out.file.reset();std::remove(argv[3]);throw;
        }
        return 0;
    }catch(const std::exception& e){std::fprintf(stderr,"PETAL · %s\n",e.what());return 1;}
}
