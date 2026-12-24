// Correlación local en los retardos más votados de la obra.
// La señal completa sólo se consulta al escribir el archivo.
#pragma once
#include "huellas.hpp"
#include <utility>
#include <numeric>
#include <limits>
#include <bit>

namespace petal::ruta {
using Senales=std::array<float,64>;
namespace interno {
using Voto=std::pair<int,int>;
struct Calendario{
    std::vector<Voto> ranking;
    explicit Calendario(std::vector<int> raw){
        std::sort(raw.begin(),raw.end());
        for(size_t i=0;i<raw.size();){
            size_t j=i+1;
            while(j<raw.size() && raw[i]==raw[j])j++;
            if(j-i>=2)ranking.emplace_back(int(j-i),raw[i]);
            i=j;
        }
        std::sort(ranking.begin(),ranking.end(),[](Voto a,Voto b){
            return a.first==b.first?a.second<b.second:a.first>b.first;
        });
        if(ranking.size()>64)ranking.resize(64);
    }
};

// Un retardo apoyado por varios múltiplos puede anticipar un bucle aun
// cuando sólo una parte de la obra repita las mismas muestras en fase.
// El límite evita gastar tiempo en una rejilla combinatoria de subdivisiones.
inline int pulso(const std::vector<Voto>& ranking){
    int votes=0,best=0;
    for(auto [n,d]:ranking){
        if(n<2)break;
        int support=0;
        for(auto [m,e]:ranking){
            if(e<=d || e>32*d)continue;
            int k=(e+d/2)/d;
            if(std::abs(e-k*d)<=1)support+=std::min(m,8);
        }
        if(support>votes){votes=support;best=d;}
    }
    return votes>=8?best:0;
}
struct Candidatos{
    int cantidad=0;
    int d[24]{};
    void agregar(int x){
        if(!x || cantidad==24)return;
        if(std::find(d,d+cantidad,x)==d+cantidad)d[cantidad++]=x;
    }
    Candidatos(const Calendario& c,const Calendario& otro){
        agregar(pulso(c.ranking));agregar(pulso(otro.ranking));
        for(size_t i=0;i<16;i++){
            if(i<c.ranking.size())agregar(c.ranking[i].second);
            if(i<8 && i<otro.ranking.size())agregar(otro.ranking[i].second);
        }
    }
};

// Cada ancla se contrasta con una ventana ajena a la elegida por amplitud.
// La referencia de control está desplazada para estimar el parecido casual.
// No se transmite ninguna de estas medidas al lector.
template<int orden,int ventanas=12,int ancho_muestra=128,int limite=8>
inline void muestra(const I* x,int n,int inicio,const Candidatos& c,float* out){
    int fin=std::min(inicio+grupo,n);
    constexpr int margen=208;
    if(fin-inicio<margen+ancho_muestra || !c.cantidad)return;
    int validos=0,retardos=0;
    float pot[ventanas]{},neto[ventanas]{};
    float mejor=0,mejor_neto=0,maximo=0,cargas=0;
    for(int j=0;j<c.cantidad && retardos<limite;j++){
        int d=c.d[j];
        if(d+margen+ancho_muestra>fin)continue;
        retardos++;
        float ss=0,nn=0;
        for(int k=0;k<ventanas;k++){
            int i=inicio+margen+int(std::int64_t(fin-inicio-margen-ancho_muestra)*(2*k+1)/(2*ventanas));
            if(i<d+margen)continue;
            validos++;
            float q=validar<orden>(x+2*i,d,ancho_muestra);
            float control=q>.025f?validar<orden>(x+2*i,d+37+d%151,ancho_muestra):0.f;
            float delta=std::max(0.f,q-control);
            ss+=q;nn+=delta;cargas+=delta>.1f;
            maximo=std::max(maximo,delta);
            pot[k]=std::max(pot[k],q);neto[k]=std::max(neto[k],delta);
        }
        mejor=std::max(mejor,ss);mejor_neto=std::max(mejor_neto,nn);
    }
    float s=0,t=0,v=0,repite=0,estrecho=0,fuerte=0;
    for(int i=0;i<ventanas;i++){
        s+=pot[i];t+=neto[i];v+=neto[i]*neto[i];
        repite+=neto[i]>.1f;estrecho+=neto[i]>.45f;fuerte+=neto[i]>.8f;
    }
    out[0]=float(retardos);out[1]=float(validos);
    out[2]=s;out[3]=t;out[4]=v;out[5]=maximo;
    out[6]=mejor;out[7]=mejor_neto;out[8]=repite;out[9]=estrecho;
    out[10]=fuerte;out[11]=cargas;
}
}

template<int paso=256,int ventanas=12,int ancho_muestra=128,int limite=8>
inline std::vector<Senales> detectar(const I* x,int n,int hz){
    interno::Indice<true,true,paso> index;
    std::vector<Senales> z;
    z.reserve((n+grupo-1)/grupo);
    for(int i=0;i<n;i+=grupo){
        auto local=index.registrar(x,n,hz,i);
        auto& v=z.emplace_back();
        std::copy(local.begin(),local.end(),v.begin());
    }
    interno::Calendario lateral(std::move(index.votos_cancion[0]));
    interno::Calendario centro(std::move(index.votos_cancion[1]));
    interno::Candidatos a(lateral,centro),b(centro,lateral);
    for(int i=0;i<n;i+=grupo){
        auto p=z[i/grupo].data();
        interno::muestra<4,ventanas,ancho_muestra,limite>(x,n,i,a,p+40);
        interno::muestra<2,ventanas,ancho_muestra,limite>(x,n,i,b,p+52);
    }
    return z;
}
}
