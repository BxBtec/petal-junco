// API de Silbo para Onda. Dos perfiles de lectura rápida en el formato
// habitual. Sólo el escritor prepara el índice y compara los candidatos.
#pragma once
#include "unisono/busqueda.hpp"
#include "../faro/indice.hpp"

namespace petal::ruta::silbo {
struct Trabajo {
    std::unique_ptr<I[]> audio;
    onda::Bytes refs;
    std::unique_ptr<onda::Job> otra;
};
struct Eleccion {
    int pico=0,estimado=0,citas=0;
    bool memoria=false;
};
struct Rapido {
    static constexpr int umbral=4;
    unisono::Indice indice;
    onda::Options op;
    void iniciar(const onda::Wave& s,int columnas=6,int hilos=1,Agenda previa={}){
        onda::check((s.x || (previa.n==int(s.n) && previa.hz==int(s.hz))) && (columnas==1 || columnas==6),"Perfil de Silbo inválido");
        op={};
        op.workers=1;op.stride=s.stride;
        op.cascade=true;op.depth=6;op.taps=104;op.basis=1;op.strip=true;
        op.order=12;op.cross=0;op.columns=columnas;op.estimation=3;
        indice={};
        indice.a=previa.n?std::move(previa):faro_indice::agendar(s.x.get(),int(s.n),int(s.hz),hilos);
    }
    Eleccion comprimir(const onda::Wave& s,U pos,U n,onda::Job& t,Trabajo& aux,doble::VistaPCM vista={})const{
        onda::check((s.x || vista.datos) && vista.inicio<=pos && U(indice.a.n)==s.n && s.stride==op.stride &&
                    pos<s.n && pos%grupo==0 && n==std::min(U(grupo),s.n-pos),
                    "Grupo de Silbo fuera de la obra");
        Eleccion r;
        auto x=(vista.datos?vista.datos:s.x.get())+2*(pos-vista.inicio);
        t.refs.clear();
        unisono::Semilla z;
        z.detectar(indice,s,int(pos),int(n),umbral,2,vista);
        auto& h=z.estado.resumen;
        r.pico=z.pico;
        r.estimado=int(h.estimado);
        if(!h.elegido){t.compress(x,n,op);return r;}
        r.citas=h.enlaces;
        if(vista.cita){if(!aux.otra){aux.otra=std::make_unique<onda::Job>();aux.otra->scratch.reset();}}
        else if(!aux.audio)aux.audio.reset(new I[2*grupo]);
        auto& restado=vista.cita?aux.otra->audio:aux.audio;
        struct Destino{std::unique_ptr<I[]>& audio;onda::Bytes& refs;} destino{restado,aux.refs};
        if(vista.datos)unisono::generar<true>(s,int(pos),int(n),unisono::Modo{},z.enlaces,destino,2,vista);
        else unisono::generar(s,int(pos),int(n),unisono::Modo{},z.enlaces,aux);
        int cargo=8+int(aux.refs.size());
        if(n>=32768){
            float bruto=interno::sondeo<8,1024>(t,x,restado.get(),int(n),op);
            int umbral=op.umbral_silbo?op.umbral_silbo:8192;
            int factor=op.umbral_silbo==1024?2:op.umbral_silbo?4:8;
            if(bruto>=cargo+std::max(umbral,factor*cargo)){
                t.refs=aux.refs;
                t.compress(restado.get(),n,op);
                r.memoria=true;
                return r;
            }
            if(bruto<cargo-umbral){t.compress(x,n,op);return r;}
        }
        t.compress(x,n,op);
        if(!aux.otra)aux.otra=std::make_unique<onda::Job>();
        auto& b=*aux.otra;
        b.refs=aux.refs;
        // El residuo intermedio ya no hace falta: los dos trabajos usan el mismo búfer.
        if(vista.cita)b.scratch.swap(t.scratch);
        b.compress(restado.get(),n,op);
        if(b.bytes()<t.bytes()){t.replace(b);r.memoria=true;}
        if(vista.cita && !t.scratch)t.scratch.swap(b.scratch);
        return r;
    }
};
}
