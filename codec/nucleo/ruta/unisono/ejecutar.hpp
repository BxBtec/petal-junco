// API del escritor de Unísono. El índice es de sólo lectura después de
// preparar(). Cada trabajador recibe su propio Job de Onda.
#pragma once
#include "fusion.hpp"
#include "mitades.hpp"
#include "filtro_lpc.hpp"
#include "corola.hpp"

namespace petal::ruta::unisono {
// Un trabajador conserva el PCM restado mientras prueba la versión local.
// La segunda zona de compresión sólo se reserva cuando hay una competencia.
struct Resta {
    std::unique_ptr<I[]> audio{new I[2*grupo]};
    onda::Bytes refs;
};
struct Auxiliares {
    std::unique_ptr<Resta> ref;
    std::unique_ptr<onda::Job> otra;
};
inline void preparar(Indice& a,const onda::Wave& s,const Regla& regla,int minimo=0){
    a.iniciar(s,512,minimo);
    int piso=regla.conservador?6:4;
    for(U pos=0;pos<s.n;pos+=grupo){
        if(votos(a.a,int(pos))>=piso){
            a.preparar(s,2);
            break;
        }
    }
}
template<class Redes>
inline Decision ejecutar(const Indice& a,const onda::Wave& s,U mapa,U pos,U n,onda::Job& job,
                         const Regla& regla,const Redes& redes,const onda::Options* pred,
                         Auxiliares* reutilizar=nullptr,const mitades::Opciones& ajuste={}){
    auto x=s.x.get()+2*pos;
    Semilla semilla;
    bool rescate=mitades::consultar(semilla,a,s,int(pos),int(n),ajuste.rescate);
    auto entrada=regla.fijo==4?sondas(x,int(n),job,pred):
        previa(x,int(n),int(s.stride)*4,mapa,semilla,int(pos),a,job,pred);
    auto d=decidir(entrada,semilla,int(n),regla,redes);
    if(ajuste.control==1)d.modo=0;
    Auxiliares temporal;
    auto& [ref,otra]=reutilizar?*reutilizar:temporal;
    Modo modo_base;
    std::unique_ptr<Referencias> originales;
    if(d.modo){
        auto cfg=perfil(d.modo);
        Referencias enlaces;
        int cantidad=proponer(a,semilla,int(pos),int(n),cfg,enlaces);
        if(ajuste.fraccion || ajuste.nivel)
            cantidad=mitades::ajustar(a,semilla,int(pos),int(n),cfg,enlaces,cantidad,
                                      ajuste.nivel,ajuste.fraccion,ajuste.piso);
        if(cantidad && ajuste.orden_lpc)
            cantidad=filtro_lpc::depurar(a,int(pos),int(n),cfg,enlaces,
                                         ajuste.orden_lpc,ajuste.umbral_lpc);
        if(cantidad && (ajuste.control==2 || ajuste.control==3))
            cantidad=mitades::reducir(a,int(pos),int(n),cfg,enlaces,ajuste.control);
        if(cantidad){
            if(ajuste.control>=5){
                modo_base=cfg;
                originales=std::make_unique<Referencias>(enlaces);
            }
            if(!ref)ref=std::make_unique<Resta>();
            generar(s,int(pos),int(n),cfg,enlaces,*ref);
            float sonda=0;
            if(n>=32768)sonda=interno::sondeo<8,1024>(job,x,ref->audio.get(),int(n),pred[0]);
            int gastos=int(ref->refs.size())+8;
            float neto=sonda-gastos;
            if(regla.fijo==4)entrada[69]=float(gastos)/2048;
            else completar(entrada,semilla,int(n),d.modo,neto,cantidad,gastos);
            cotizar(d,entrada,int(n),regla,redes,neto);
            if(rescate){
                d.directo=false;
                d.rechazo=n>=32768 && neto< -4096;
            }
        }
    }
    bool hay=false;
    auto alternativa=[&]()->onda::Job&{
        if(!otra)otra=std::make_unique<onda::Job>();
        return *otra;
    };
    auto intentar=[&](bool memoria,Base b){
        const I* fuente=memoria?ref->audio.get():x;
        for(int j=0;j<=int(b.ambas);j++){
            // Si se prueban las dos bases, conservar la primera en empates.
            int k=b.ambas?j:b.indice;
            auto& t=hay?alternativa():job;
            if(memoria)t.refs=ref->refs;
            else t.refs.clear();
            t.compress(fuente,n,pred[k]);
            if(!hay || t.bytes()<job.bytes()){
                if(hay)job.replace(t);
                d.elegido=memoria;
            }
            hay=true;
        }
    };
    // La sonda ahorra trabajo, pero una nota o un silencio justo en las
    // posiciones sondeadas pueden desvirtuar el ahorro de todo el grupo.
    if(ajuste.control>=4)d.directo=false;
    if(!d.directo){
        intentar(false,d.local);
        if(s.stride==6 && n>=2048 && onda::piso::useful(x,int(n))){
            std::vector<U> spare(n+32);
            auto end=spare.data()+spare.size();
            auto lo=onda::piso::encode(x,int(n),end);
            std::vector<I> high(2*n);
            onda::piso::separate(x,high.data(),int(n));
            for(int j=0;j<=int(d.local.ambas);j++){
                auto& t=alternativa();
                t.refs.clear();
                t.compress(high.data(),n,pred[d.local.ambas?j:d.local.indice]);
                job.compete(lo,U(end-lo),t);
            }
        }
    }
    if(d.activo && !d.rechazo)intentar(true,d.memoria);
    if(originales && d.activo){
        std::unique_ptr<Resta> otra_ref;
        auto codificar=[&](const auto& v,const Modo& modo,int fundido){
            if(!otra_ref)otra_ref=std::make_unique<Resta>();
            generar(s,int(pos),int(n),modo,v,*otra_ref,fundido);
            if(otra_ref->refs==ref->refs)return;
            auto& t=alternativa();
            t.refs=otra_ref->refs;
            t.compress(otra_ref->audio.get(),n,pred[d.memoria.indice]);
            if(t.bytes()<job.bytes()){
                job.replace(t);
                ref.swap(otra_ref);
                d.elegido=true;
            }
        };
        auto probar=[&](int control,int fundido){
            auto v=*originales;
            if(control && !mitades::reducir(a,int(pos),int(n),modo_base,v,control))return;
            codificar(v,modo_base,fundido);
        };
        if(ajuste.control==5 || ajuste.control==6 || ajuste.control==8 || ajuste.control==9)probar(2,2);
        if(ajuste.control==6 || ajuste.control==8)probar(3,2);
        if(ajuste.control>=7 && ajuste.control<=9)probar(2,0);
        if(ajuste.control==8 || ajuste.control==9)probar(0,0);
        if(ajuste.control>=10){
            int k=ajuste.control-10;
            int paso=k==0 || k==1?modo_base.paso:k==2?2048:k==3?1024:k==4?512:k==5?256:1024;
            auto t=corola::acortar(a,int(pos),int(n),modo_base,*originales,paso,k==0?0:4,k!=0 && k!=7);
            auto modo=modo_base;modo.paso=paso;
            if(!t.empty())codificar(t,modo,k==6?0:2);
        }
    }
    onda::check(hay && (!job.refs.empty())==d.elegido,"Elección de memoria inconsistente");
    return d;
}
}
