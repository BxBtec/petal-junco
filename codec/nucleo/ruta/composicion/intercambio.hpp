// Admite en conjunto q y p+q aunque cada uno explique poco por su cuenta.
// Parte del soporte ya elegido por match5 y prueba sustituciones locales.
#pragma once
#include "rastreo.hpp"

namespace petal::ruta::composicion {
struct Ajuste {
    int familia=0;
    int ponderar=0;
    int ganadores=1;
    bool depurar=true;
};
struct Soporte {
    int n=0;
    int d[5]{};
    bool tiene(int id)const{
        for(int k=0;k<n;k++)if(d[k]==id)return true;
        return false;
    }
    void agregar(int id){if(n<5 && !tiene(id))d[n++]=id;}
    void quitar(int k){d[k]=d[n-1];n--;}
};
struct Ensamble {
    Soporte s;
    Link v;
    double costo=1.e300;
};
struct Gramo {
    static constexpr int maximo=30;
    static constexpr int paso=128;
    onda::Fuente x;
    int n,m=1;
    int retardos[maximo]{};
    float pesos[memoria::largest/paso];
    bool listo[maximo][maximo]{};
    double g[maximo][maximo];
    double precio[6]{};
    Gramo(onda::Fuente y,int count,const I* residuo,int ponderar):x(y),n(count){
        const I* u=ponderar?residuo:x.p;
        auto media=memoria::scalar(u,u,n)/n;
        double limite=1+media*.0001;
        for(int p=0;p<n;p+=paso){
            int m=std::min(paso,n-p);
            double q=(media+limite)/(limite+memoria::scalar(u+p,u+p,m)/m);
            pesos[p/paso]=float(ponderar>=2?q:std::sqrt(q));
        }
        double extra=fijo::exp2(44./n);
        precio[0]=1.;
        for(int k=1;k<=5;k++)precio[k]=precio[k-1]*extra;
    }
    int id(int d){
        for(int k=0;k<m;k++)if(retardos[k]==d)return k;
        onda::check(m<maximo,"Exceso de propuestas de composición");
        retardos[m]=d;return m++;
    }
    double producto(int a,int b){
        if(listo[a][b])return g[a][b];
        double t=0;
        auto u=x-retardos[a],v=x-retardos[b];
        for(int p=0;p<n;p+=paso)t+=pesos[p/paso]*memoria::scalar(u+p,v+p,std::min(paso,n-p));
        g[a][b]=g[b][a]=t;listo[a][b]=listo[b][a]=true;
        return t;
    }
    Ensamble resolver(const Soporte& s){
        double matriz[5][5],b[5],w[5];
        double error=producto(0,0);
        for(int i=0;i<s.n;i++){
            int d=s.d[i];
            double x=producto(d,0),v=producto(d,d);
            for(int j=0;j<i;j++){
                double q=producto(d,s.d[j]);
                for(int k=0;k<j;k++)q-=matriz[i][k]*matriz[j][k];
                q*=matriz[j][j];matriz[i][j]=q;
                v-=q*q;x-=q*b[j];
            }
            if(v<=producto(d,d)*1.e-6)return {};
            matriz[i][i]=1./std::sqrt(v+1.e-6*producto(d,d));
            b[i]=x*matriz[i][i];
            error-=b[i]*b[i];
        }
        Link v;v.k=s.n;
        for(int i=s.n-1;i>=0;i--){
            double q=b[i];
            for(int j=i+1;j<s.n;j++)q-=matriz[j][i]*w[j];
            w[i]=q*matriz[i][i];
            if(std::abs(w[i])>=4)return {};
            v.delay[i]=retardos[s.d[i]];v.gain[i]=memoria::quant(w[i]);
        }
        return {s,v,precio[s.n]*std::max(0.,error)};
    }
};
struct Favoritos {
    std::array<Ensamble,4> v;
    int n=0,limite=1;
    void incluir(const Ensamble& z){
        if(z.costo>=1.e300 || (n==limite && z.costo>=v[n-1].costo))return;
        for(int i=0;i<n;i++)if(v[i].s.n==z.s.n){
            bool repetida=true;
            for(int k=0;k<z.s.n;k++)repetida&=v[i].s.tiene(z.s.d[k]);
            if(repetida)return;
        }
        int j=std::min(n,limite-1);
        while(j && z.costo<v[j-1].costo){v[j]=v[j-1];j--;}
        v[j]=z;n=std::min(n+1,limite);
    }
};
inline Link intercambiar(onda::Fuente x,int pos,int n,const std::vector<int>& lags,int hz,
                         const memoria::Config& cfg,const Link& base,const Modo& modo,
                         const Ajuste& ajuste,Cuenta& c){
    if(!ajuste.familia)return ampliar(x,pos,n,lags,hz,cfg,base,modo,c);
    if(n<256 || !base.k || pos<16)return base;
    c.intentos++;
    auto propuestas=rastrear(x,pos,n,lags,hz,cfg,base,modo,c);
    if(!propuestas.n)return base;
    c.grupos++;
    alignas(64) I error[memoria::largest];
    Link ganador=base;
    double anterior=onda::music::cost_link(x,n,base,error),mejor=anterior;
    Gramo g(x,n,error,ajuste.ponderar);
    Soporte principio;
    for(int i=0;i<base.k;i++)principio.agregar(g.id(base.delay[i]));
    struct Candidata {int p,q,d;};
    std::array<Candidata,12> ids;
    for(int j=0;j<propuestas.n;j++){
        auto& t=propuestas.v[j];
        ids[j]={g.id(t.p),g.id(t.q),g.id(t.d)};
    }
    Favoritos mejores;mejores.limite=ajuste.ganadores;
    auto medir=[&](const Soporte& s){
        auto v=g.resolver(s);
        mejores.incluir(v);
        return v;
    };
    auto crecer=[&](Soporte s,int limite){
        auto actual=medir(s);
        while(actual.s.n && actual.s.n<5){
            auto original=actual;
            for(int i=1;i<limite;i++)if(!original.s.tiene(i)){
                Soporte v=original.s;v.agregar(i);
                auto candidato=medir(v);
                if(candidato.costo<actual.costo)actual=candidato;
            }
            if(actual.s.n==original.s.n)break;
        }
    };
    // En cada terna se puede recuperar una o dos apariciones adicionales.
    for(int j=0;j<propuestas.n;j++){
        auto t=ids[j];
        Soporte s;s.agregar(t.p);s.agregar(t.q);s.agregar(t.d);
        crecer(s,ajuste.familia>=3?g.m:principio.n+1);
    }
    if(ajuste.familia>=2){
        auto cambiar=[&](const Soporte& s){
            for(int i=1;i<g.m;i++)if(!s.tiene(i)){
                if(s.n<5){Soporte q=s;q.agregar(i);medir(q);}
                else for(int j=0;j<s.n;j++){Soporte q=s;q.d[j]=i;medir(q);}
            }
        };
        cambiar(principio);
        if(ajuste.familia>=4 && mejores.n){Soporte s=mejores.v[0].s;cambiar(s);}
    }
    bool fijo=false;
    auto intentar=[&](Link v,bool exacta){
        if(iguales(v,base) || !v.k)return;
        if(!exacta && ajuste.depurar)v=onda::music::polish(x,n,v);
        double ahora=onda::music::cost_link(x,n,v,error);
        if(ahora<mejor){ganador=v;mejor=ahora;fijo=exacta;}
    };
    for(int i=0;i<mejores.n;i++)intentar(mejores.v[i].v,false);
    if(modo.fijo)for(int j=0;j<propuestas.n;j++){
        auto& t=propuestas.v[j];
        if(t.nota<modo.exactitud)continue;
        Link q;q.k=3;
        q.delay[0]=t.p;q.delay[1]=t.q;q.delay[2]=t.d;
        q.gain[0]=2048*t.a;q.gain[1]=2048*t.b;q.gain[2]=-2048*t.a*t.b;
        intentar(q,true);
    }
    if(iguales(ganador,base))return base;
    c.cambios++;c.fijos+=fijo;c.bits+=anterior-mejor;
    for(int j=0;j<ganador.k;j++)c.referencias+=!contiene(base,ganador.delay[j]);
    for(int i=0;i<propuestas.n;i++){
        auto& q=propuestas.v[i];
        if((contiene(ganador,q.q) && !contiene(base,q.q)) ||
           (contiene(ganador,q.d) && !contiene(base,q.d))){
            c.sumas+=q.tipo==1;c.restas+=q.tipo==2;c.ocultos+=q.tipo==3;break;
        }
    }
    return ganador;
}
}
