// PETAL Ruta. Retardos candidatos sin transformar la obra entera.
// El índice persiste entre grupos. Las dos listas corresponden a centro
// y diferencia, en el mismo orden que memoria::Link.
#pragma once
#include "calendario.hpp"
#include <array>
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <utility>
#include <vector>

namespace petal::ruta {
constexpr int celda=2048;
struct Eco{
    int retardo=0,votos=0;
    std::array<std::uint8_t,grupo/celda> zona{};
    int vecindad(int p,int m)const{
        int a=p/celda,b=(p+m-1)/celda;
        int v=0;
        for(int j=a;j<=b;j++)v+=zona[j];
        return v*6+(a?zona[a-1]:0)+(b+1<int(zona.size())?zona[b+1]:0);
    }
};
using Listas=std::array<std::vector<Eco>,2>;
struct Agenda{
    std::array<std::vector<int>,2> obra;
    std::vector<Listas> grupos;
    int n=0,hz=0;
};

namespace interno {
struct Conteo{
    int d=0,ultimo=0,pos=-1;
};

struct Votador {
    // Cada clave conserva hasta cuatro apariciones anteriores por canal.
    // Al encontrar dos posiciones con la misma demora empieza el conteo.
    std::vector<Serie> memoria_hash=std::vector<Serie>(4<<ancho);
    std::vector<Conteo> contador=std::vector<Conteo>(2*periodos);
    std::array<std::vector<int>,2> consenso;
    Listas candidatas;
    void voto(const I* p,int i,int inicio,int c,int minimo){
        const U clave=c?signo<4>(p):signo<2>(p);
        anotar(clave,i,inicio,c,minimo);
    }
    void anotar(U clave,int i,int inicio,int c,int minimo){
        for(int t=0;t<2;t++){
            U h=(clave>>(t*ancho))&((1u<<ancho)-1);
            if(h==0)continue;
            auto& cache=memoria_hash[((2*c+t)<<ancho)+h];
            for(int j=0;j<memoria;j++){
                int ant=cache.anterior[j];
                if(!ant)break;
                int d=i-ant;
                if(d<minimo || d>demora_max)continue;
                auto& e=contador[c*periodos+((U(d)*2654435761u)>>(32-tabla_bits))];
                if(e.d!=d){
                    if(e.pos<0)e={d,i,-1};
                    continue;
                }
                if(i-e.ultimo<128)continue;
                auto& lista=candidatas[c];
                if(e.pos<0){
                    e.pos=int(lista.size());
                    auto& a=lista.emplace_back();
                    a.retardo=d;a.votos=1;a.zona[(e.ultimo-inicio)/celda]=1;
                }
                auto& a=lista[e.pos];
                a.votos++;
                a.zona[(i-inicio)/celda]++;
                e.ultimo=i;
            }
            for(int j=memoria-1;j>0;j--)cache.anterior[j]=cache.anterior[j-1];
            cache.anterior[0]=i;
        }
    }
    void comenzar(){
        for(auto& v:candidatas)v.clear();
        std::fill(contador.begin(),contador.end(),Conteo{});
    }
    Listas tomar(const I* x,int inicio,int fin,int minimo,int paso,int max_local,int origen=0){
        comenzar();
        for(int a=inicio+margen;a<fin-margen;a+=paso){
            int tam=std::min(fin-margen-a,paso);
            auto eventos=maximos<true>(x+2*(a-origen),tam);
            for(int c=0;c<2;c++){
                int p=eventos[1-c];
                if(p>=0)voto(x+2*(a+p-origen),a+p,inicio,c,minimo);
            }
        }
        return cerrar(max_local);
    }
    Listas cerrar(int max_local){
        Listas salida;
        for(int c=0;c<2;c++){
            auto& v=candidatas[c];
            auto cmp=[](const Eco& a,const Eco& b){
                return a.votos==b.votos?a.retardo<b.retardo:a.votos>b.votos;
            };
            int corte=std::min(max_local,int(v.size()));
            std::partial_sort(v.begin(),v.begin()+corte,v.end(),cmp);
            salida[c].assign(v.begin(),v.begin()+corte);
            for(auto& e:v){
                // El apoyo de distintas zonas evita privilegiar un único
                // episodio denso, por ejemplo una nota sostenida al final.
                int peso=1+(e.votos>=3)+(e.votos>=4)+std::min(32,e.votos/8);
                for(int k=0;k<peso;k++)consenso[c].push_back(e.retardo);
            }
        }
        return salida;
    }
    void finalizar(Agenda& a,int max_obra){
        Calendario centro(std::move(consenso[0])),lado(std::move(consenso[1]));
        for(int c=0;c<2;c++){
            auto& lista=a.obra[c];
            auto& own=c?lado.ranking:centro.ranking;
            auto& alt=c?centro.ranking:lado.ranking;
            auto incluir=[&](int d){
                if(d>0 && int(lista.size())<max_obra && std::find(lista.begin(),lista.end(),d)==lista.end())
                    lista.push_back(d);
            };
            incluir(pulso(own));
            for(size_t i=0;i<std::max(own.size(),alt.size());i++){
                if(i<own.size())incluir(own[i].second);
                if((i&1)&&i/2<alt.size())incluir(alt[i/2].second);
                if(i==1)incluir(pulso(alt));
            }
        }
    }
};
}
inline Agenda votar(const I* x,int n,int hz,int paso=512,int max_local=32,int max_obra=32,int minimo=0){
    if(!x || n<=0 || n>715827876 || hz<8000 || hz>384000 || paso<128 || paso>4096 ||
       max_local<1 || max_local>64 || max_obra<1 || max_obra>64 || minimo<0)
        throw std::invalid_argument("Parámetros inválidos al votar retardos");
    Agenda agenda;
    agenda.n=n;agenda.hz=hz;
    agenda.grupos.reserve((n+grupo-1)/grupo);
    interno::Votador v;
    for(int i=0;i<n;i+=grupo)
        agenda.grupos.push_back(v.tomar(x,i,std::min(i+grupo,n),minimo?minimo:hz/4,paso,max_local));
    v.finalizar(agenda,max_obra);
    return agenda;
}
}
