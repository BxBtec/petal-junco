// Una única búsqueda musical alimenta dos familias de predictores.
// Cuando el ahorro es chico se puede favorecer el lector LPC más barato.
#pragma once
#include "../ruta/unisono/sencilla.hpp"
#include "../onda/modos.hpp"
#include "../picos/curvas.hpp"
#ifdef PETAL_PRECISION
#include "../precision/rapido/selector/elegir.hpp"
#endif
namespace onda::brujula {
struct Foco {
    Options preciso,continuo;
    int regla=0,selector=0;
    Options elegir(const I* x,U n)const{
        auto p=preciso;
#ifdef PETAL_PRECISION
        if(selector)p.precision=petal::precision::decision::elegir(x,int(n),selector);
#else
        (void)x;(void)n;
#endif
        return p;
    }
    void init(const Options& op){
        regla=op.foco;selector=op.selector_precision;
        preciso=policy(regla==1 || regla==3?"w20":regla==5?"w16":"w19");
        preciso.stride=op.stride;
        if(regla>=10){
            preciso=policy(regla==11?"w20":regla==14?"w16":"w19");
            continuo=policy(regla==13?"w19":regla==14?"w16":"w20");
            preciso.stride=continuo.stride=op.stride;
            continuo.depth=0;
            if(regla==31 || regla==32){preciso=policy("w27");preciso.stride=op.stride;}
            if(regla>=32){continuo=policy("w27p0");continuo.stride=op.stride;}
            if(regla>=40 && regla<=50){
                preciso=policy(regla==40 || regla==42 || regla==48?"w30":"w31");
                continuo=preciso;continuo.depth=0;
                preciso.stride=continuo.stride=op.stride;
            }
        }
    }
    // Cuando no hay antecedentes útiles, el escritor puede evitar las
    // dos pruebas LPC de Unísono. Reservarlas para centros débiles, canales
    // casi iguales, crestas al límite y señales con un piso de ruido aparte.
    bool abreviar(const Wave& s,U pos,U n,Job& ganador,
                  const petal::ruta::unisono::Escritor& autor,
                  petal::ruta::unisono::Auxiliares& aux)const{
        if((regla!=18 && regla!=19 && regla!=36 && regla!=40 && regla!=41 &&
            regla!=42 && regla!=43) || n<8192)return false;
        auto x=s.x.get()+2*pos;
        if(s.stride==6 && piso::useful(x,int(n)))return false;
        if(s.stride==4){
            double centro=0,lado=0;
            int tope=0;
            for(U t=0;t<n;t+=19){
                int u=x[2*t],v=x[2*t+1];
                centro+=double(u+v)*(u+v);lado+=double(u-v)*(u-v);
                tope+=picos::borde(u) || picos::borde(v);
            }
            if(centro<1 || lado>centro*1.5 || lado*4096<centro || tope>int(n/8192))return false;
        }
        namespace uni=petal::ruta::unisono;
        uni::Semilla semilla;
        uni::mitades::consultar(semilla,autor.indice,s,int(pos),int(n),autor.ajuste.rescate);
        if(semilla.estado.resumen.elegido)return false;
        ganador.refs.clear();
        ganador.compress(x,n,elegir(x,n));
        if((regla==19 && s.stride==4) || regla==36){
            if(!aux.otra)aux.otra=std::make_unique<Job>();
            auto& t=*aux.otra;
            t.refs.clear();
            if(regla==36){
                auto firmas=policy("w27");firmas.stride=s.stride;t.compress(x,n,firmas);
            }else t.compress(x,n,continuo);
            if(t.bytes()<ganador.bytes())ganador.replace(t);
        }
        return true;
    }
    // El cuerpo que ganó la primera prueba ya contiene las decisiones de
    // melodía y de separación del último bit. Reutilizarlas en ambas ramas
    // evita repetir toda la etapa de selección.
    void duo(const Wave& s,U pos,U n,Job& ganador,petal::ruta::unisono::Auxiliares& aux)const{
        auto& prueba=*aux.otra;
        bool enlace=!ganador.refs.empty();
        bool piso_bajo=(ganador.words[0]&255)==piso::tag;
        const I* x=enlace?aux.ref->audio.get():s.x.get()+2*pos;
        std::vector<U> prefijo;
        std::unique_ptr<I[]> alto;
        if(piso_bajo){
            auto p=ganador.words.get();
            prefijo.assign(p+1,p+1+(*p>>8));
            alto.reset(new I[2*n]);
            piso::separate(x,alto.get(),int(n));
            x=alto.get();
        }
        size_t precio=ganador.bytes(),margen=regla==15?precio/300:regla==16?precio/120:0;
        auto evaluar=[&](const Options& p){
            if(enlace)prueba.refs=aux.ref->refs;else prueba.refs.clear();
            prueba.compress(x,n,p);
            size_t costo=prueba.bytes()+(piso_bajo?4+4*prefijo.size():0);
            if(costo+margen<precio && costo<ganador.bytes()){
                if(piso_bajo)ganador.compete(prefijo.data(),U(prefijo.size()),prueba);
                else ganador.replace(prueba);
            }
            return costo;
        };
        if(regla>=20 && regla<30){
            auto probar=[&](const char* id){
                Options p=policy(id);
                p.stride=s.stride;
                return evaluar(p);
            };
            if(regla<26)probar("w16");
            probar("w25");
            if(s.hz==48000 && s.stride==4)probar("w21");
            if(regla>=22){
                probar("w12");probar("w17p3");probar("w22");
            }
            if(regla>=26){
                probar("w24");
                if(s.stride==4)probar("w18p2");
                if(regla>=28 && (s.stride==4 || s.hz>48000))probar("w29");
            }else if(regla>=24){
                probar("w15");probar("w24");probar("w18p4");
            }
            if(regla==25){
                for(auto id:{"w10","w11","w13","w14","w18p2"})probar(id);
            }
            if(enlace && regla>=24 && regla!=26 && regla!=28){
                enlace=false;x=s.x.get()+2*pos;
                probar("w22");probar("w25");
                if(regla==27 || regla==29)probar("w24");
            }
            if(regla>=26 && picos::candidato(s.x.get()+2*pos,n,s.stride)){
                enlace=piso_bajo=false;x=s.x.get()+2*pos;
                probar("w26");
            }
            ganador.condition(n);
#ifdef PETAL_PULSO
            if(regla>=23)ganador.refine(n,3);
#endif
            return;
        }
        if(regla==50){
            auto probar=[&](const char* modo){
                auto p=policy(modo);p.stride=s.stride;return evaluar(p);
            };
            auto w31=evaluar(preciso);
            auto plano=probar("w27p0");
            if(plano<w31+1024)evaluar(continuo);
            probar("w27");probar("w19");
            return;
        }
        if(regla>=40 && regla<50){
            auto probar=[&](const char* modo){
                auto p=policy(modo);p.stride=s.stride;evaluar(p);
            };
            auto p=elegir(x,n);
            evaluar(p);
            if((enlace && regla>=42) || regla==45 || regla==47){
                p.depth=0;evaluar(p);
            }
            if(regla==46 || regla==47 || regla==49)probar("w19");
            if(regla==47 || regla==49){
                probar("w27");
                if(enlace || regla==47)probar("w27p0");
            }
            return;
        }
        auto a=(regla>=34 && !enlace)?precio:evaluar(continuo),b=evaluar(preciso);
        if(regla==30 || (regla>=33 && (regla!=35 || enlace))){
            auto firmas=policy("w27");firmas.stride=s.stride;
            evaluar(firmas);
        }
        if(regla==17){
            Options largo=policy("w16");largo.stride=s.stride;
            evaluar(largo);ganador.condition(n);
        }
        if(std::getenv("PETAL_DUETO"))
            std::fprintf(stderr,"%u,%u,%u,%u,%zu,%zu,%zu,%zu\n",pos,n,unsigned(enlace),unsigned(piso_bajo),
                         precio,a,b,ganador.bytes());
    }
    void ajustar(const Wave& s,U pos,U n,Job& ganador,petal::ruta::unisono::Auxiliares& aux)const{
        if(!regla)return;
        if(!aux.otra)aux.otra=std::make_unique<Job>();
        if(regla>=10){duo(s,pos,n,ganador,aux);return;}
        auto& prueba=*aux.otra;
        size_t inicial=ganador.bytes();
        // El margen es fijo para todo el grupo. Se mide en bytes reales,
        // incluidas las referencias y el prefijo de amplitud.
        size_t margen=regla<=2?0:regla<=4?inicial/200:regla==6?inicial/100:0;
        auto x=s.x.get()+2*pos;
        bool enlazado=!ganador.refs.empty();
        auto comparar=[&](bool memoria,const Options& p){
            if(memoria)prueba.refs=aux.ref->refs;
            else prueba.refs.clear();
            prueba.compress(memoria?aux.ref->audio.get():x,n,p);
            if(prueba.bytes()+margen<inicial && prueba.bytes()<ganador.bytes())ganador.replace(prueba);
        };
        comparar(enlazado,preciso);
        if(regla>=7){
            if(enlazado)comparar(false,preciso);
            Options largo=policy("w16");largo.stride=s.stride;
            comparar(enlazado,largo);
            if(enlazado)comparar(false,largo);
        }
        if(regla>=8)ganador.condition(n);
    }
};
}
