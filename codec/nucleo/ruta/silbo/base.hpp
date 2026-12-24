// Silbo. Se mantiene el formato de Onda y se prueban cuerpos de lectura
// económica sobre la resta de Unísono antes de cargar cada grupo.
#pragma once
#include "../../onda/modos.hpp"
#include "../unisono/sencilla.hpp"

namespace petal::ruta::silbo {
namespace uni=petal::ruta::unisono;
using onda::Job;
using onda::Options;
using onda::Wave;
using onda::check;
struct Motivos {
    uni::Indice a;
    bool rescate=false;
    void iniciar(const Wave& s){
        uni::preparar(a,s,uni::sencilla());
        rescate=uni::mitades::rescatar(a);
    }
    struct Decision {
        int pico=0;
        int estimado=0;
        int modo=0;
        int citas=0;
    };
    Decision calcular(const Wave& s,U pos,U n,uni::Resta& ref)const{
        ref.refs.clear();
        uni::Semilla z;
        uni::mitades::consultar(z,a,s,int(pos),int(n),rescate);
        auto& h=z.estado.resumen;
        int modo=h.elegido?(h.estimado>=49152?6:4):0;
        int k=0;
        if(modo){
            auto cfg=uni::perfil(modo);
            uni::Referencias v{};
            k=uni::proponer(a,z,int(pos),int(n),cfg,v);
            k=uni::mitades::ajustar(a,z,int(pos),int(n),cfg,v,k,2,60,8192);
            if(k)k=uni::filtro_lpc::depurar(a,int(pos),int(n),cfg,v,4,.05);
            if(k)uni::generar(s,int(pos),int(n),cfg,v,ref);
        }
        return {z.pico,int(h.estimado),modo,k};
    }
};
inline Options cuerpo(const std::string& nombre,U stride){
    Options op;
    if(nombre.starts_with("c_") || nombre.starts_with("p_") || nombre.starts_with("l_")){
        int fin=0;
        check(std::sscanf(nombre.c_str()+2,"%d_%d_%d_%d_%d_%d_%d_%d%n",
                          &op.depth,&op.taps,&op.order,&op.cross,&op.causal,&op.columns,
                          &op.estimation,&op.duration,&fin)==8 && fin+2==int(nombre.size()),
              "Faltan opciones del cuerpo de Silbo");
        check(op.depth>=0 && op.depth<=9 && op.taps>=8 && op.taps<=112 && op.taps%8==0 &&
              op.order>=4 && op.order<=32 && op.order%4==0 && op.cross>=0 && op.cross<=3 &&
              op.causal>=0 && op.causal<=10 && op.columns>=0 && op.columns<=6 &&
              op.estimation>=0 && op.estimation<=6 && op.duration>=0 && op.duration<=3 &&
              !(op.duration && op.columns) && !(op.causal==1 && op.columns),
              "Opciones del cuerpo de Silbo inválidas");
        op.cascade=true;
        op.basis=nombre[0]=='p'?3:nombre[0]=='l'?0:op.depth?1:0;
        op.strip=true;
    }else op=onda::policy(nombre);
    op.workers=1;
    op.stride=stride;
    return op;
}
}
