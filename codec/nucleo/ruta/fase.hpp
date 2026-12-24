// Un factor de retardo entero y otro de dos muestras vecinas. Al expandir
// el producto caben exactamente cinco términos en un enlace existente.
#pragma once
#include "composicion.hpp"

namespace petal::ruta::unisono::fase {
using onda::I;
using memoria::Link;
struct Plan {
    int origen=0; // 0 terna previa, 1 pares, 2 búsqueda después de cancelar
    int limite=2,ponderacion=1,conservar=1;
    bool fijo=true,libre=true,vecino=false;
    int muestra=0,anclas=1;
    bool ambos=false;
    double umbral=0;
};
inline Plan variante(int k){
    Plan p;
    if(k>=60 && k<=69){
        p=variante(25);
        p.anclas=5;
        if(k==61)p.umbral=.975;
        if(k==62)p.umbral=.95;
        if(k==63)p.umbral=0;
        if(k==64)p.ponderacion=1;
        if(k==65){p.limite=0;p.umbral=.98;}
        if(k==66)p.muestra=16;
        if(k==67)p.muestra=64;
        if(k==68 || k==69){p.ambos=true;if(k==69)p.umbral=0;}
        return p;
    }
    switch(k){
        case 0:case 1:break;
        case 2:p.libre=false;break;
        case 3:p.fijo=false;break;
        case 4:p.origen=1;break;
        case 5:p.origen=1;p.limite=3;p.conservar=2;break;
        case 6:p.origen=1;p.limite=3;p.conservar=2;p.ponderacion=2;break;
        case 7:p.origen=2;break;
        case 8:p.origen=2;p.limite=3;p.conservar=2;break;
        case 9:p.origen=2;p.limite=3;p.conservar=2;p.ponderacion=2;break;
        case 10:p.vecino=true;p.limite=0;break;
        case 11:p.vecino=true;p.origen=1;break;
        case 12:p.vecino=true;p.origen=2;p.limite=3;p.conservar=2;break;
        case 13:case 14:case 15:case 16:case 17:case 18:case 19:case 20:
        case 21:case 22:case 23:case 24:case 25:case 26:case 27:case 28:case 29:
            p.vecino=true;p.origen=1;p.muestra=32;
            if(k==13)p.muestra=64;
            if(k==15)p.muestra=16;
            if(k==16)p.muestra=8;
            if(k==17)p.conservar=2;
            if(k==18)p.umbral=.99;
            if(k==19)p.umbral=.975;
            if(k==20)p.umbral=.95;
            if(k==21){p.umbral=.99;p.muestra=64;}
            if(k==22){p.umbral=.99;p.limite=1;}
            if(k==23){p.umbral=.995;p.muestra=0;}
            if(k==24){p.umbral=.99;p.limite=0;}
            if(k==25){p.umbral=.99;p.ponderacion=2;}
            if(k>=26){
                p.anclas=k<=27?2:5;
                p.muestra=k%2?0:32;
            }
            break;
        default:throw std::runtime_error("Variante de Fase inexistente");
    }
    return p;
}
inline composicion::Hallazgos parejas(onda::Fuente x,int pos,int n,int hz,const std::vector<int>& lista,
                                      const Link& base,const Plan& plan){
    composicion::Hallazgos tesis;
    if(!plan.limite)return tesis;
    if(plan.origen==2){
        memoria::Config cfg;cfg.match=5;cfg.spacing=1;cfg.refine=true;cfg.blend=true;
        composicion::Cuenta c;
        auto m=contrapunto::regla(2);m.cantidad=plan.limite;
        tesis=composicion::rastrear(x,pos,n,lista,hz,cfg,base,m,c);
    }
    int maximo=std::min(pos,memoria::MaxDelay);
    for(int i=0;i<base.k;i++)for(int j=0;j<base.k;j++){
        int p=base.delay[i],q=base.delay[j];
        if(p>=q || p<8 || q-p<8)continue;
        int a=base.delta(i)<0?-1:1,b=base.delta(j)<0?-1:1;
        auto soporte=[&](int y,int d,int s){
            if(y<8 || d>maximo || std::abs(y-p)<8)return;
            bool previo=composicion::contiene(base,y)&&composicion::contiene(base,d);
            if(!previo && !plan.origen)return;
            double potencia=double(std::abs(base.delta(i)))*std::abs(base.delta(j));
            float peso=float(std::min(1.,potencia/(2048.*2048.)));
            if(previo)peso+=1.f;
            tesis.agregar({p,y,d,a,s,1,peso},plan.limite);
        };
        soporte(q,p+q,b);
        soporte(q-p,q,-a*b);
    }
    return tesis;
}
struct Mejor {
    Link v;
    double costo=1.e300;
};
struct Opciones {
    Mejor lista[2]{};
    int n=0;
    void agregar(Link v,double score){
        if(!v.k || !(score<lista[1].costo))return;
        for(int i=0;i<n;i++)if(composicion::iguales(v,lista[i].v))return;
        if(score<lista[0].costo){lista[1]=lista[0];lista[0]={v,score};}
        else lista[1]={v,score};
        n=std::min(2,n+1);
    }
};
// x-a*Xp se predice a partir de b*(Xq-a*Xpq) y su vecino. Al imponer
// b+c=signo, el óptimo es una sola proyección y se cuantiza en Q11.
template<class Matriz>
inline void interpolar(Matriz& g,const composicion::Soporte& s,int a,int b,Opciones& o){
    int id[6]={0,s.d[0],s.d[1],s.d[2],s.d[3],s.d[4]};
    int r[6]={1,-a,-b,0,a*b,0};
    int d[6]={0,0,-b,b,a*b,-a*b};
    double rr=0,rd=0,dd=0;
    for(int j=0;j<6;j++)for(int k=0;k<6;k++){
        double v=g.producto(id[j],id[k]);
        rr+=r[j]*r[k]*v;rd+=r[j]*d[k]*v;dd+=d[j]*d[k]*v;
    }
    if(!(dd>0))return;
    int z=std::clamp(memoria::quant(rd/dd),0,memoria::Unit);
    if(!z || z==memoria::Unit)return;
    int u[5]={a*2048,b*(2048-z),b*z,-a*b*(2048-z),-a*b*z};
    Link v;v.k=5;
    for(int j=0;j<5;j++){v.delay[j]=g.retardos[id[j+1]];v.gain[j]=u[j];}
    double w=z/2048.;
    o.agregar(v,std::max(0.,rr-2*w*rd+w*w*dd)*g.precio[5]);
}
// Los productos parciales sólo ordenan los candidatos de cinco demoras.
// La comparación que autoriza el cambio usa el residuo completo.
struct Muestra:composicion::Gramo {
    int tomar;
    Muestra(onda::Fuente x,int n,const I* error,const Plan& p):
        composicion::Gramo(x,n,error,p.ponderacion),tomar(p.muestra){}
    double puntaje(const I* a,const I* b)const{
        double suma=0;
        for(int j=0;j<n;j+=paso){
            int largo=std::min(paso,n-j),m=tomar?std::min(tomar,largo):largo;
            int desplazamiento=((j/paso)*73+37)%paso;
            int i=j+((largo-m)*desplazamiento)/paso;
            suma+=pesos[j/paso]*memoria::scalar(a+i,b+i,m);
        }
        return suma;
    }
    double producto(int a,int b){
        if(listo[a][b])return g[a][b];
        double s=puntaje(x-retardos[a],x-retardos[b]);
        g[a][b]=g[b][a]=s;listo[a][b]=listo[b][a]=true;
        return s;
    }
    composicion::Ensamble resolver(const composicion::Soporte& s){
        if(tomar){
            producto(0,0);
            for(int i=0;i<s.n;i++){
                producto(0,s.d[i]);
                for(int j=0;j<=i;j++)producto(s.d[i],s.d[j]);
            }
        }
        return composicion::Gramo::resolver(s);
    }
};
template<class Informe>
inline Link proponer(onda::Fuente x,int pos,int n,int hz,const std::vector<int>& lista,const Link& base,
                     const Plan& plan,Informe& r){
    if(n<256 || n>4096 || !base.k || pos<16)return base;
    auto t=parejas(x,pos,n,hz,lista,base,plan);
    if(!t.n && !plan.vecino)return base;
    r.activos++;
    alignas(64) I error[4096];
    double anterior=onda::music::cost_link(x,n,base,error),mejor=anterior;
    if(anterior<256)return base;
    Muestra g(x,n,error,plan);
    Opciones opciones;
    int maximo=std::min(pos,memoria::MaxDelay);
    for(int i=0;i<t.n;i++){
        auto q=t.v[i];
        for(int invertir=0;invertir<=1;invertir++){
            for(int h:{-1,1}){
                if(q.q+h<1 || q.q+h>maximo || q.d+h<1 || q.d+h>maximo)continue;
                if(g.m+5>g.maximo)break;
                composicion::Soporte s;
                for(int z:{q.p,q.q,q.q+h,q.d,q.d+h})s.agregar(g.id(z));
                if(s.n!=5)continue;
                r.candidatos++;
                if(plan.fijo)interpolar(g,s,q.a,q.b,opciones);
                if(plan.libre){auto v=g.resolver(s);opciones.agregar(v.v,v.costo);}
            }
            std::swap(q.p,q.q);std::swap(q.a,q.b);
        }
    }
    if(plan.vecino && g.m+7<=g.maximo){
        composicion::Soporte inicio;
        for(int j=0;j<base.k;j++)inicio.agregar(g.id(base.delay[j]));
        for(int i=0;i<std::min(plan.anclas,base.k);i++)for(int h:{-1,1}){
            int d=base.delay[i]+h;
            if(d<=0 || d>maximo || composicion::contiene(base,d))continue;
            if(g.m>=g.maximo)break;
            for(int j=inicio.n==5?0:inicio.n;j<=std::min(4,inicio.n);j++){
                if(j==i)continue;
                auto s=inicio;
                if(inicio.n==5)s.d[j]=g.id(d);
                else s.agregar(g.id(d));
                auto v=g.resolver(s);opciones.agregar(v.v,v.costo);
                r.candidatos++;
            }
        }
        if(plan.ambos && inicio.n<5)for(int i=0;i<inicio.n;i++){
            int p=base.delay[i];
            if(p<2 || p>=maximo || g.m+2>g.maximo ||
               composicion::contiene(base,p-1) || composicion::contiene(base,p+1))continue;
            for(int k=inicio.n==4?0:inicio.n;k<=std::min(inicio.n,3);k++){
                if(k==i)continue;
                auto s=inicio;
                if(s.n==4)s.quitar(k);
                s.agregar(g.id(p-1));s.agregar(g.id(p+1));
                auto v=g.resolver(s);opciones.agregar(v.v,v.costo);
                r.candidatos++;
            }
        }
    }
    Link ganador=base;
    if(plan.umbral>0 && opciones.n && opciones.lista[0].costo>=g.puntaje(error,error)*g.precio[base.k]*plan.umbral)
        return base;
    for(int i=0;i<std::min(opciones.n,plan.conservar);i++){
        auto u=onda::music::polish(x,n,opciones.lista[i].v);
        double costo=onda::music::cost_link(x,n,u,error);
        if(costo<mejor){ganador=u;mejor=costo;}
    }
    if(mejor<anterior){
        r.cambios++;
        for(int j=0;j<ganador.k;j++)r.nuevos+=!composicion::contiene(base,ganador.delay[j]);
        r.mejora+=anterior-mejor;
    }
    return ganador;
}
// Entrada de bajo acoplamiento para Onda y Compás. x apunta al primer
// valor de la ventana de diferencias y tiene pos muestras de historia.
// Las variantes con búsqueda global deben usar proponer con lista y Hz.
inline Link refinar(onda::Fuente x,int pos,int n,const Link& base,int modo=28){
    if(!modo || !base.k || n<256 || n>4096 || pos<16)return base;
    auto p=variante(modo);
    onda::check(p.origen!=2,"Esta variante de Fase necesita la lista de demoras");
    struct {int activos=0,candidatos=0,cambios=0,nuevos=0;double mejora=0;} r;
    return proponer(x,pos,n,0,{},base,p,r);
}
}
