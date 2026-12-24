// Selector entrenado sólo para el escritor. Basta una instancia por grupo
// LPC. La elección queda reflejada en los coeficientes normales de Onda.
#pragma once
#include "../../onda/bloque.hpp"
#include "ajuste.hpp"
#include "emision.hpp"
#include "sensor.hpp"
#include "indicio.hpp"
#include "tallo_ritmo.hpp"
namespace petal::ruta::silbo::modelo {
namespace datos {
struct Perfil {int orden,cruce,estimacion;};
struct Nodo {int atributo;float corte;};
struct Arbol {
    Nodo nodos[31];
    std::int16_t valores[32][16];
};
#include "modelo6/bosque.hpp"
#include "modelo6/precios.hpp"
}
struct Selector {
    unsigned numero=0;
    sensor::Indicio anterior{};
    datos::Perfil elegir(const onda::I* x,int n,int precio,int bits){
        onda::check(numero<64 && precio>=0 && precio<=99 && (bits==16 || bits==24),
                    "Parámetros del selector de Silbo inválidos");
        int b=int(std::bit_width(numero));
        bool misma=numero && int(std::bit_width(numero-1))==b;
        ++numero;
        auto f=sensor::observar(x,n,b,bits);
        constexpr int indices[]={13,14,15,18,23,24,25};
        for(int j=0;j<7;j++)f[indices[j]]=misma?anterior[j]:-1.f;
        int votos[16]{};
        for(const auto& ar:datos::bosque){
            int h=0;
            for(int j=0;j<5;j++){
                auto q=ar.nodos[h];
                h=2*h+1+(q.atributo>=0 && f[q.atributo]>=q.corte);
            }
            for(int j=0;j<16;j++)votos[j]+=ar.valores[h-31][j];
        }
        const auto& costo=datos::precios[b+7*(bits==24)];
        int k=0;
        for(int j=0;j<16;j++){
            votos[j]=8*votos[j]-precio*costo[j];
            if(votos[j]>votos[k])k=j;
        }
        return datos::planes[k];
    }
    // Ajuste 0 usa el de Onda, 1 aplica las covarianzas desplazadas y 3
    // interrumpe la búsqueda después de seis órdenes sin mejora.
    template<int Ajuste=3>
    void analizar(onda::Block& block,const onda::I* x,int n,onda::Bits& info,
                  bool directo,bool normal,int precio,int bits,int hoja=0,float precio_hoja=0,int azar=0,float precio_lectura=0,int orden_max=0,int vueltas=1){
        static_assert(Ajuste>=0 && Ajuste<=4);
        onda::check(n>0 && n<=onda::N,"Tamaño de bloque LPC inválido");
        if(n<64)return block.analyze(x,n,16,info,0,normal,directo,0,3);
        auto plan=elegir(x,n,precio,bits);
        block.split(x,n,directo);
        onda::Predictor p[2];
        if(hoja && precio_lectura>0 && n==onda::N){
            static thread_local std::unique_ptr<onda::conjunto::Buscador> b(new onda::conjunto::Buscador);
            onda::I* const y[2]={block.channel(0),block.channel(1)};
            b->bloque(y,block.error,info,orden_max?orden_max:plan.orden,plan.estimacion,precio_hoja,precio_lectura,vueltas,p);
        }else if(hoja){
            static thread_local std::unique_ptr<onda::diadico::Arbol> arbol(new onda::diadico::Arbol);
            for(int c=0;c<2;c++){
                auto y=block.channel(c);
                if(n==onda::N){
                    arbol->ajustar(y,plan.orden,plan.estimacion,hoja,precio_hoja,azar);p[c]=arbol->nodo[1].p;
                    arbol->emitir(y,block.error+c*n,info);
                }else{
                    p[c]=ajuste::estimar<Ajuste>(y,n,plan.orden,plan.estimacion);
                    emision::predecir(y,block.error+c*n,n,p[c]);
                    if(n>onda::tiempo::minlen)info.put(0,1);
                    info.model(p[c]);
                }
            }
        }else
        for(int c=0;c<2;c++){
            auto y=block.channel(c);
            p[c]=ajuste::estimar<Ajuste>(y,n,plan.orden,plan.estimacion);
            emision::predecir(y,block.error+c*n,n,p[c]);
            info.model(p[c]);
        }
        auto cruce=onda::stereo::fit(block.error,n,plan.cruce,normal);
        cruce.write(info);cruce.apply<false>(block.error,n);
        anterior=sensor::indicio(p,plan.orden,n);
        block.advance(n);
    }
};
// Escribe TA2 con el mismo lector que tallo::escribir<2,Aprendido>.
inline onda::U* escribir(const onda::I* x,int muestras,onda::U* fin){
    return tallo::ritmo::escribir<7>(x,muestras,fin);
}
}
