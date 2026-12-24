// Consulta de dos apariciones anteriores con ajuste conjunto. La selección
// de la segunda mide sólo la parte que la primera todavía deja sin explicar.
#pragma once
#include "propuesta.hpp"
#include "derivada.hpp"
#include "octavas.hpp"
#include "familia.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <memory>

namespace petal::ruta::doble {
struct VistaPCM{
    const I* datos=nullptr;
    U inicio=0;
    onda::Cita* cita=nullptr; // si está, datos es sólo el grupo actual
};
struct Ajuste {
    Presupuesto muestra{};
    octavas::Config bandas{};
    int adicional=2;        // 0 sólo un retardo, 1 segundo pico, 2 ortogonal
    int vecinos=0;          // 1 añade ±1 alrededor del ganador
    float incremento=.018f; // fracción explicada del error remanente
    float limite=.9975f;    // suspende el refinamiento para copias confiables
    int separacion=1;
    int grabar=0;           // fundido opcional admitido por la lectura
    int robusto=0;
    int familia=0;           // usa proyecciones sucesivas hasta este límite
    bool vectorial=false;
    bool compartir=false;  // permite heredar candidatos de la otra componente
    bool arrastre=false;   // conserva los retardos de la ventana anterior
    Ajuste(){
        muestra.candidatos=8;muestra.votos=6;muestra.grupo_min=8192;
    }
};
struct Seleccion {
    int d=0,segundo=0;
    double g=0,h=0,fraccion=0;
};
struct Cuadro {
    double xx=0,yy=0,zz=0,xy=0,xz=0,yz=0;
    double vale()const{
        return xx>0 && yy>0?std::min(1.,xy*xy/(xx*yy)):0.;
    }
    // En las ecuaciones normales el denominador yy*zz-yz² se acerca a
    // cero cuando ambos pétalos contienen casi la misma forma de onda.
    Seleccion resolver(int a,int b,double incremento)const{
        if(xx<=0)return {};
        auto uno=[&](int d,double corr,double pot){
            if(pot<=0 || std::abs(corr)>4.*pot)return Seleccion{};
            return Seleccion{d,0,corr/pot,0,std::min(1.,corr*corr/(pot*xx))};
        };
        auto y=uno(a,xy,yy);
        if(!b || zz<=0)return y;
        auto z=uno(b,xz,zz);
        auto mejor=y.fraccion>=z.fraccion?y:z;
        double det=yy*zz-yz*yz;
        if(det<=.0005*yy*zz || mejor.fraccion>=.999999)return mejor;
        double g=(xy*zz-xz*yz)/det,h=(xz*yy-xy*yz)/det;
        if(std::abs(g)>3.999 || std::abs(h)>3.999)return mejor;
        double f=std::clamp((g*xy+h*xz)/xx,0.,1.);
        if(f-mejor.fraccion<std::max(1.e-6,(1-mejor.fraccion)*incremento))return mejor;
        return {a,b,g,h,f};
    }
};
struct Estado {
    Informe resumen{};
    int pareja=0,cercanos=0;
    int gastos=0,modificados=0,filtrados=0,omitidos=0;
    bool gano=false;
    std::size_t bytes=0;
};
template<int orden,bool pareja>
inline Cuadro medir(const I* x,int m,int d,int e,int partes,int robusto=0){
#if defined(__clang__)
#endif
    const I* y=x-2*d;
    const I* z=x-2*e;
    float xx=0,yy=0,zz=0,xy=0,xz=0,yz=0;
    auto acumular=[&](int i,int n){
        for(int j=0;j<n;j++){
            float u=interno::innovacion<orden>(x,i+j);
            float v=interno::innovacion<orden>(y,i+j);
            xx+=u*u;yy+=v*v;xy+=u*v;
            if constexpr(pareja){
                float w=interno::innovacion<orden>(z,i+j);
                zz+=w*w;xz+=u*w;yz+=v*w;
            }
        }
    };
    if(partes && partes*32<m-2){
        for(int h=0;h<partes;h++)acumular(2+(m-34)*(2*h+1)/(2*partes),32);
    }else if(robusto){
        Cuadro r;
        for(int i=2;i<m;i+=128){
            int tam=std::min(128,m-i);
            xx=yy=zz=xy=xz=yz=0;
            acumular(i,tam);
            double p=1.+xx+yy+zz;
            double factor=robusto==1?1./std::sqrt(p):1./p;
            r.xx+=xx*factor;r.yy+=yy*factor;r.zz+=zz*factor;
            r.xy+=xy*factor;r.xz+=xz*factor;r.yz+=yz*factor;
        }
        return r;
    }else acumular(2,m-2);
    return {xx,yy,zz,xy,xz,yz};
}
template<int orden>
inline double cruce(const I* y,const I* z,int m,int partes){
#if defined(__clang__)
#endif
    float resultado=0;
    auto calcular=[&](int i,int n){
        for(int j=0;j<n;j++){
            float v=interno::innovacion<orden>(y,i+j);
            float w=interno::innovacion<orden>(z,i+j);
            resultado+=v*w;
        }
    };
    if(partes && partes*32<m-2){
        for(int h=0;h<partes;h++)calcular(2+(m-34)*(2*h+1)/(2*partes),32);
    }else calcular(2,m-2);
    return resultado;
}
template<int orden>
inline void resolver(const I* x,int inicio,int pos,int m,const Ajuste& cfg,
                     const interno::Preseleccion& top,memoria::Link& v,Estado& estado,
                     const memoria::Link* anterior=nullptr,int lugar=-1,onda::Cita* cita=nullptr){
    if(m<128)return;
    const auto& op=cfg.muestra;
    constexpr int capacidad=36;
    int d[capacidad];
    int n=top.ordenar(inicio,pos,m,op.candidatos,d);
    if(anterior){
        for(int j=0;j<std::min(2,anterior->k);j++){
            int t=anterior->delay[j];
            if(t>0 && t<=inicio+pos && std::find(d,d+n,t)==d+n)d[n++]=t;
        }
    }
    if(!n)return;
    if(cfg.familia){
        auto r=familia::estimar<orden>(x,m,inicio+pos,d,n,cfg,lugar,cita);
        estado.resumen.probetas+=r.breves;
        estado.resumen.completas+=r.completas;
        if(!r.ref.k)return;
        v=r.ref;
        estado.resumen.enlaces++;
        estado.resumen.estimado+=r.ahorro;
        if(v.k>=2){
            estado.pareja++;
            estado.cercanos+=std::abs(v.delay[0]-v.delay[1])<=2;
        }
        return;
    }
    Cuadro a[capacidad];
    double f[capacidad];
    int best=-1;
    double total=op.corte;
    auto medida=[&]<bool duo>(int p,int q,int partes){
        if(cfg.vectorial){
            auto t=derivada::acumular<orden,duo?2:1>(x,x-2*p,x-2*q,m,partes);
            return Cuadro{t[0],t[1],t[2],t[3],t[4],t[5]};
        }
        return medir<orden,duo>(x,m,p,q,partes,cfg.robusto);
    };
    auto evaluar=[&](int j){
        a[j]=medida.template operator()<false>(d[j],0,op.segmentos);f[j]=a[j].vale();
        if(f[j]>total){total=f[j];best=j;}
        estado.resumen.probetas++;
    };
    for(int j=0;j<n;j++){
        evaluar(j);
        if(total>=.999999){n=j+1;break;}
    }
    if(best<0)return;
    if(cfg.vecinos && total<cfg.limite){
        const int center=d[best];
        for(int shift:{-1,1}){
            int t=center+shift;
            if(t<=0 || t>inicio+pos || t>demora_max || std::find(d,d+n,t)!=d+n)continue;
            d[n]=t;evaluar(n);n++;
        }
    }
    int b=-1;
    if(cfg.adicional && total<cfg.limite){
        double mejor=cfg.adicional==1?.025:std::max(.004,(1.-total)*cfg.incremento*.5);
        const auto& p=a[best];
        for(int j=0;j<n;j++){
            if(std::abs(d[best]-d[j])<cfg.separacion || f[j]<.008)continue;
            double valor=f[j];
            if(cfg.adicional>=2){
                double yz=cfg.vectorial?
                    derivada::acumular<orden,3>(x,x-2*d[best],x-2*d[j],m,op.segmentos)[5]:
                    cruce<orden>(x-2*d[best],x-2*d[j],m,op.segmentos);
                double zz=a[j].yy-yz*yz/p.yy;
                if(zz<=.001*a[j].yy)continue;
                double xz=a[j].xy-yz*p.xy/p.yy;
                valor=xz*xz/(zz*p.xx);
            }
            if(valor>mejor){mejor=valor;b=j;}
        }
    }
    Cuadro full=b<0?medida.template operator()<false>(d[best],0,0):
                    medida.template operator()<true>(d[best],d[b],0);
    estado.resumen.completas++;
    auto res=full.resolver(d[best],b<0?0:d[b],cfg.incremento);
    if(res.fraccion<op.umbral || !res.d)return;
    float benefit=-float(m)*(1.f/16)*fijo::log2(float(std::max(1.-res.fraccion,1./65536)))-6.f;
    if(res.segundo)benefit-=5.f;
    if(benefit<=0)return;
    int g=memoria::quant(res.g),h=memoria::quant(res.h);
    if(!g && !h)return;
    if(g){v.delay[v.k]=res.d;v.gain[v.k++]=g;}
    if(h){v.delay[v.k]=res.segundo;v.gain[v.k++]=h;}
    if(v.k==2){
        estado.pareja++;
        estado.cercanos+=std::abs(v.delay[0]-v.delay[1])<=2;
        v.equal=v.gain[0]==v.gain[1];
    }
    estado.resumen.enlaces++;
    estado.resumen.estimado+=benefit;
}

inline Estado consultar(const Agenda& a,const I* x,int inicio,int n,memoria::Link* refs,const Ajuste& cfg,int origen=0,onda::Cita* cita=nullptr){
    auto& op=cfg.muestra;
    if((cita && (origen!=inicio || !cfg.familia || cfg.bandas.tipo)) || (origen && !cita && (origen<0 || origen%familia::modulo || inicio<origen ||
                     inicio-origen>=familia::modulo || !cfg.familia || cfg.bandas.tipo)) ||
       !x || !refs || inicio<0 || inicio%grupo || n<1 || n>grupo || inicio>a.n-n ||
       std::size_t(inicio/grupo)>=a.grupos.size() || (op.paso!=1024 && op.paso!=2048 && op.paso!=4096 && op.paso!=8192) ||
       op.candidatos<1 || op.candidatos>32 || op.locales<0 || op.locales>64 || op.globales<0 ||
       op.globales>64 || op.segmentos<0 || op.segmentos>32 || op.previo<1 || op.previo>(cfg.vectorial?4:2) ||
       (cfg.vectorial && cfg.robusto) ||
       cfg.separacion<1 || cfg.grabar<0 || cfg.grabar>3)
        throw std::invalid_argument("Configuración no válida de PETAL Ruta Doble");
    if(cfg.familia && (cfg.familia<1 || cfg.familia>memoria::P || !cfg.vectorial ||
                      op.segmentos<1 || op.segmentos>8))
        throw std::invalid_argument("Familia de referencias inválida");
    if(cfg.bandas.tipo<0 || cfg.bandas.tipo>3 || cfg.bandas.porciones<1 || cfg.bandas.porciones>16 ||
       cfg.bandas.iterar<1 || cfg.bandas.iterar>8)
        throw std::invalid_argument("Estimador de octavas fuera de rango");
    Estado estado;
    int maximo=0;
    auto k=inicio/grupo;
    for(auto& l:a.grupos[k])if(!l.empty())maximo=std::max(maximo,l.front().votos);
    std::fill_n(refs,2*((n+op.paso-1)/op.paso),memoria::Link{});
    if(maximo<op.votos)return estado;
    interno::Preseleccion top[2];
    for(int c=0;c<2;c++){
        top[c].preparar(a,k,c,op);
        if(cfg.compartir){
            auto& t=top[c];
            for(auto& e:a.grupos[k][1-c]){
                if(e.votos<3 || t.n>=128)break;
                int j=0;
                for(;j<t.n && t.lista[j].d!=e.retardo;j++){}
                if(j<t.n){t.lista[j].base+=4;continue;}
                int base=8*int(std::bit_width(unsigned(e.votos)));
                t.lista[t.n++]={e.retardo,base,&e};
            }
        }
    }
    for(int p=0;p<n;p+=op.paso){
        auto v=refs+2*(p/op.paso);
        auto local=x+2*(inicio+p-origen);
        int lugar=origen && !cita?inicio+p-origen:-1;
        int m=std::min(op.paso,n-p);
        const memoria::Link* antes=cfg.arrastre && p?v-2:nullptr;
        if(op.previo==1){
            resolver<1>(local,inicio,p,m,cfg,top[0],v[0],estado,antes,lugar,cita);
            resolver<3>(local,inicio,p,m,cfg,top[1],v[1],estado,antes?antes+1:nullptr,lugar,cita);
        }else if(op.previo==2){
            resolver<2>(local,inicio,p,m,cfg,top[0],v[0],estado,antes,lugar,cita);
            resolver<4>(local,inicio,p,m,cfg,top[1],v[1],estado,antes?antes+1:nullptr,lugar,cita);
        }else if(op.previo==3){
            resolver<5>(local,inicio,p,m,cfg,top[0],v[0],estado,antes,lugar,cita);
            resolver<7>(local,inicio,p,m,cfg,top[1],v[1],estado,antes?antes+1:nullptr,lugar,cita);
        }else{
            resolver<6>(local,inicio,p,m,cfg,top[0],v[0],estado,antes,lugar,cita);
            resolver<8>(local,inicio,p,m,cfg,top[1],v[1],estado,antes?antes+1:nullptr,lugar,cita);
        }
        if(cfg.bandas.tipo){
            for(int c=0;c<2;c++){
                if(!v[c].k)continue;
                auto z=c?octavas::revisar<1>(local,inicio+p,m,v[c],cfg.bandas):
                         octavas::revisar<0>(local,inicio+p,m,v[c],cfg.bandas);
                if(!z.tipo)continue;
                estado.modificados++;
                estado.filtrados+=z.tipo>=2;
                estado.omitidos+=z.tipo<0;
                estado.resumen.enlaces-=z.tipo<0;
                estado.pareja+=int(z.enlace.k>1)-int(v[c].k>1);
                v[c]=z.enlace;
            }
        }
    }
    auto& r=estado.resumen;
    r.elegido=r.enlaces && r.estimado>=op.grupo_min;
    return estado;
}

inline void restar_doble(const I* src,I* dst,int pos,int m,const memoria::Link* ref,U stride){
    if(ref[0].k<2 && ref[1].k<2){restar(src,dst,pos,m,ref,stride);return;}
    if(ref[0].k>2 || ref[1].k>2){
        auto leer=[&](int j,int c){
            I l=src[2*j],r=src[2*j+1];return c?l-r:(l+r)>>1;
        };
        for(int k=0;k<m;k++){
            auto [l,r]=onda::music::prediction(ref,pos+k,leer);
            dst[2*k]=onda::music::wrap(U(src[2*(pos+k)])-l,stride);
            dst[2*k+1]=onda::music::wrap(U(src[2*(pos+k)+1])-r,stride);
        }
        return;
    }
    auto programa=[&](int c,int j){return ref[c].k>j?ref[c].delay[j]:0;};
    auto peso=[&](int c,int j){return ref[c].k>j?ref[c].gain[j]:0;};
    int a=programa(0,0),b=programa(0,1),c=programa(1,0),d=programa(1,1);
    std::int64_t g=peso(0,0),h=peso(0,1),u=peso(1,0),v=peso(1,1);
    for(int k=0;k<m;k++){
        int i=pos+k;
        auto center=[&](int j){return (src[2*j]+src[2*j+1])>>1;};
        auto side=[&](int j){return src[2*j]-src[2*j+1];};
        U mid=U((1024+g*center(i-a)+h*center(i-b))>>11);
        U dif=U((1024+u*side(i-c)+v*side(i-d))>>11);
        U r=mid-U(I(dif)>>1);
        dst[2*k]=onda::music::wrap(U(src[2*i])-r-dif,stride);
        dst[2*k+1]=onda::music::wrap(U(src[2*i+1])-r,stride);
    }
}

inline void materializar(const onda::Wave& s,U pos,U n,const memoria::Link* enlaces,
                         onda::Job& trabajo,const Ajuste& cfg,Estado& estado,VistaPCM vista={}){
    auto dst=trabajo.audio.get();
    auto src=vista.datos?vista.datos:s.x.get();
    pos-=vista.inicio;
    int paso=cfg.muestra.paso;
    onda::Bytes raw;
    raw.reserve(24*((int(n)+paso-1)/paso));
    for(int p=0;p<int(n);p+=paso){
        auto ref=enlaces+2*(p/paso);
        onda::music::append(ref[0],raw);onda::music::append(ref[1],raw);
        int m=std::min(paso,int(n)-p);
        memoria::Link copia[4];
        if(vista.inicio){
            for(int j=(p && cfg.grabar)?-2:0;j<2;j++){
                auto& t=copia[j+2];
                t=ref[j];
                for(int k=0;k<t.k;k++)t.delay[k]=familia::fisico(t.delay[k],int(pos)+p);
            }
            ref=copia+2;
        }
        restar_doble(src,dst+2*p,int(pos)+p,m,ref,s.stride);
        if(cfg.grabar){
            memoria::Link vacio[2];
            auto leer=[&](int j,int c){
                I l=src[2*j],r=src[2*j+1];return c?l-r:(l+r)>>1;
            };
            int largo=onda::music::fade_count(cfg.grabar);
            for(int j=0;j<std::min(largo,m);j++){
                int i=int(pos)+p+j;
                auto [l,r]=onda::music::blend(ref,p?ref-2:vacio,i,j,largo,leer);
                dst[2*(p+j)]=onda::music::wrap(U(src[2*i])-l,s.stride);
                dst[2*(p+j)+1]=onda::music::wrap(U(src[2*i+1])-r,s.stride);
            }
        }
    }
    trabajo.refs=onda::music::pack_links(raw,paso,cfg.grabar);
    estado.gastos=int(8+trabajo.refs.size());
}
inline Estado intentar(const Agenda& a,const onda::Wave& s,U pos,U n,onda::Job& ganador,
                       const onda::Options& perfil,const Ajuste& cfg={}){
    std::array<memoria::Link,2*(grupo/1024)> enlaces;
    auto r=consultar(a,s.x.get(),int(pos),int(n),enlaces.data(),cfg);
    if(!r.resumen.elegido)return r;
    auto prueba=std::make_unique<onda::Job>();
    materializar(s,pos,n,enlaces.data(),*prueba,cfg,r);
    prueba->compress(prueba->audio.get(),n,perfil);r.bytes=prueba->bytes();
    r.gano=r.bytes<ganador.bytes();
    if(r.gano)ganador.replace(*prueba);
    return r;
}
}
