// PETAL Ruta. Consulta de un retardo y una ganancia por canal y ventana.
// La memoria leída es el original ya mapeado. La descripción se adjunta al
// archivo con el contenedor de motivos de Onda.
#pragma once
#include "votos.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <limits>

namespace petal::ruta {
struct Presupuesto{
    int paso=4096;           // pares por ventana
    int candidatos=3;       // máximo probado por ventana y canal
    int locales=16,globales=12;
    int votos=3;            // evidencia mínima para inspeccionar el grupo
    int segmentos=4;        // porciones de 32 pares en la prueba económica
    int segunda=1;          // candidatos con evaluación sobre la ventana entera
    int previo=2;           // orden de la diferencia de la señal
    float corte=.04f;       // correlación al cuadrado, prueba económica
    float umbral=.020f;     // correlación al cuadrado de ventana completa
    float grupo_min=4096.f; // bytes aproximados necesarios para proponer
};
struct Informe{
    float estimado=0;
    int enlaces=0,completas=0,probetas=0;
    bool elegido=false;
};
namespace interno {
struct Aspirante{
    int d,base;
    const Eco* eco;
};
struct Preseleccion {
    int n=0;
    Aspirante lista[128]{};
    void preparar(const Agenda& a,int k,int c,const Presupuesto& op){
        n=0;
        auto& local=a.grupos[k][c];auto& global=a.obra[c];
        int cantidad=std::min(op.locales,int(local.size()));
        for(int j=0;j<cantidad;j++){
            auto& e=local[j];
            int base=10*int(std::bit_width(unsigned(e.votos)))+std::max(0,12-j);
            lista[n++]={e.retardo,base,&e};
        }
        int m=std::min(op.globales,int(global.size()));
        for(int j=0;j<m;j++){
            int i=0;while(i<n && lista[i].d!=global[j])i++;
            if(i<n)lista[i].base+=std::max(0,18-j);
            else lista[n++]={global[j],std::max(1,29-j),nullptr};
        }
    }
    int ordenar(int inicio,int pos,int len,int maximo,int* d)const{
        int cantidad=0;
        int prior[32]{};
        for(int j=0;j<n;j++){
            const auto& a=lista[j];
            if(a.d>inicio+pos)continue;
            int score=a.base;
            if(a.eco)score+=a.eco->vecindad(pos,len)*10;
            if(cantidad==maximo && score<=prior[cantidad-1])continue;
            int k=std::min(cantidad,maximo-1);
            for(;k>0 && score>prior[k-1];k--){prior[k]=prior[k-1];d[k]=d[k-1];}
            prior[k]=score;d[k]=a.d;
            if(cantidad<maximo)cantidad++;
        }
        return cantidad;
    }
};

struct Similitud{
    float rho2=0,pendiente=0;
    int retardo=0;
};

template<int orden>
inline Similitud ajustar(const I* x,int m,int d,int partes){
#ifdef __clang__
#endif
    const I* y=x-2*d;
    float xx=0,yy=0,xy=0;
    // Ambas ventanas dejan dos valores de prefijo para calcular diferencias.
    auto medir=[&](int i,int n){
        for(int j=0;j<n;j++){
            float a=innovacion<orden>(x,i+j),b=innovacion<orden>(y,i+j);
            xx+=a*a;yy+=b*b;xy+=a*b;
        }
    };
    if(partes && 32*partes<m-2){
        for(int h=0;h<partes;h++){
            int i=2+(m-34)*(2*h+1)/(2*partes);
            medir(i,32);
        }
    }else medir(2,m-2);
    if(xx==0 || yy==0)return {};
    float w=xy/yy;
    return {std::min(1.f,float(double(xy)*xy/(double(xx)*yy))),w,d};
}

template<int orden,class Link>
inline void decidir(const I* x,int inicio,int pos,int m,const Presupuesto& op,
                    const Preseleccion& top,Link& v,Informe& informe){
    if(m<128)return;
    int d[32];
    int n=top.ordenar(inicio,pos,m,op.candidatos,d);
    if(!n)return;
    informe.probetas+=n;
    Similitud mejores[4]{};
    int count=0;
    for(int j=0;j<n;j++){
        auto r=ajustar<orden>(x,m,d[j],op.segmentos);
        if(r.rho2<op.corte || (count==op.segunda && r.rho2<=mejores[count-1].rho2))continue;
        int k=std::min(count,op.segunda-1);
        for(;k>0 && r.rho2>mejores[k-1].rho2;k--)mejores[k]=mejores[k-1];
        mejores[k]=r;
        if(count<op.segunda)count++;
        if(r.rho2>=.999999f)break;
    }
    Similitud mejor;
    for(int j=0;j<count;j++){
        informe.completas++;
        auto r=op.segmentos?ajustar<orden>(x,m,mejores[j].retardo,0):mejores[j];
        if(r.rho2>mejor.rho2 && std::abs(r.pendiente)<=4.f)mejor=r;
        if(mejor.rho2>=.999999f)break;
    }
    if(mejor.rho2<op.umbral || !mejor.retardo)return;
    int q=std::clamp(int(std::lround(mejor.pendiente*2048)),-8191,8191);
    if(!q)return;
    // Varianza residual relativa 1-r² para una única regresión. La prueba
    // definitiva se realiza con los bytes reales, incluido el descriptor.
    float ahorro=-float(m)*(1.f/16.f)*fijo::log2(std::max(1.f-mejor.rho2,1.f/65536.f))-6.f;
    if(ahorro<=0)return;
    v.k=1;v.delay[0]=mejor.retardo;v.gain[0]=q;
    informe.enlaces++;informe.estimado+=ahorro;
}
template<class Link>
inline void evaluar(const Agenda& a,const I* x,int inicio,int n,const Presupuesto& op,Link* refs,Informe& stats){
    auto k=inicio/grupo;
    Preseleccion propuestas[2];
    for(int c=0;c<2;c++)propuestas[c].preparar(a,k,c,op);
    for(int p=0;p<n;p+=op.paso){
        int m=std::min(n-p,op.paso);
        auto v=refs+2*(p/op.paso);
        const I* z=x+2*(inicio+p);
        if(op.previo==1){
            decidir<1>(z,inicio,p,m,op,propuestas[0],v[0],stats);
            decidir<3>(z,inicio,p,m,op,propuestas[1],v[1],stats);
        }else{
            decidir<2>(z,inicio,p,m,op,propuestas[0],v[0],stats);
            decidir<4>(z,inicio,p,m,op,propuestas[1],v[1],stats);
        }
    }
}
}
// refs debe admitir 2*ceil(n/paso) elementos de tipo memoria::Link.
// El puntero x señala el inicio de la obra, no el inicio del grupo.
template<class Link>
inline Informe consultar(const Agenda& a,const I* x,int inicio,int n,Link* refs,const Presupuesto& op={}){
    if(!x || !refs || inicio<0 || inicio%grupo || n<1 || n>grupo || inicio>a.n-n ||
       std::size_t(inicio/grupo)>=a.grupos.size() || (op.paso!=2048 && op.paso!=4096 && op.paso!=8192) ||
       op.candidatos<1 || op.candidatos>32 || op.segunda<1 || op.segunda>4 ||
       op.locales<0 || op.locales>64 || op.globales<0 || op.globales>64 || op.segmentos<0 ||
       op.segmentos>32 || (op.previo!=1 && op.previo!=2))
        throw std::invalid_argument("Consulta de motivos fuera de rango");
    Informe stats;
    int apoyo=0;
    for(auto& lista:a.grupos[inicio/grupo])if(!lista.empty())apoyo=std::max(apoyo,lista[0].votos);
    std::fill_n(refs,2*((n+op.paso-1)/op.paso),Link{});
    if(apoyo<op.votos)return stats;
    interno::evaluar(a,x,inicio,n,op,refs,stats);
    stats.elegido=stats.enlaces && stats.estimado>=op.grupo_min;
    return stats;
}
}
