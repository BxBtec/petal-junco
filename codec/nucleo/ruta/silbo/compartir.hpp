// Silbo. Cada visita a un candidato reutiliza la serie de diferencias
// de Unísono. Una misma porción aporta productos para todos los candidatos.
#pragma once
#include "base.hpp"

namespace petal::ruta::silbo::compartir {
using memoria::Link;
struct Plan {
    int candidatos=16,partes=8,terminos=3;
    int peso=0;
    int fase=0;
    bool pulir=false;
    double margen=-1;
    int paso=2048;
    int vecino=1;
};
inline Plan variante(int id){
    Plan q;
    switch(id){
        case 2:break;
        case 3:q.margen=.05;break;
        case 4:q.candidatos=8;q.partes=4;q.margen=.05;break;
        case 5:q.candidatos=12;q.partes=6;q.margen=.05;break;
        case 6:q.peso=1;q.margen=.05;break;
        case 7:q.peso=2;q.margen=.05;break;
        case 8:q.peso=3;q.margen=.05;break;
        case 9:q.terminos=4;q.margen=.05;break;
        case 10:q.terminos=4;q.margen=.05;q.vecino=2;break;
        case 11:q.terminos=4;q.margen=.05;q.candidatos=24;break;
        case 12:q.terminos=4;q.margen=.05;q.fase=60;break;
        case 13:q.terminos=4;q.margen=.05;q.pulir=true;break;
        case 14:q.terminos=4;q.margen=.05;q.pulir=true;q.fase=60;break;
        case 15:q.terminos=4;q.margen=.05;q.paso=4096;break;
        case 16:q.terminos=4;q.margen=.05;q.paso=4096;q.peso=3;break;
        case 17:q.terminos=4;q.margen=.10;q.paso=4096;q.pulir=true;q.fase=60;break;
        case 18:q.terminos=5;q.margen=.10;q.peso=1;q.candidatos=24;break;
        case 19:q.terminos=4;q.margen=.10;q.peso=1;q.candidatos=24;q.paso=4096;break;
        case 20:q.terminos=4;q.margen=.025;q.peso=1;q.candidatos=20;break;
        default:throw std::runtime_error("Variante de consulta de Silbo inválida");
    }
    return q;
}
// Ponderación común a todos los términos por tramos de 128 pares.
// El piso limita la importancia de un silencio tras un ataque fuerte.
template<int k>
inline familia::Matriz covarianza(onda::Fuente x,int m,const int* d,int peso,double energia){
#if defined(__clang__)
#endif
    constexpr int C=k+1;
    const I* src[C]={x};
    for(int i=0;i<k;i++)src[i+1]=x-d[i];
    familia::Matriz a{};
    double piso=.25+energia*.00001;
    int paso=peso?128:m;
    for(int b=4;b<m;b+=paso){
        int fin=std::min(m,b+paso),i=b;
        float r[C][C]{};
#if defined(IGUAL_CON_NEON)
        float32x4_t sum[C][C]{};
        for(;i+4<=fin;i+=4){
            float32x4_t v[C];
#pragma clang loop unroll(full)
            for(int j=0;j<C;j++)v[j]=vcvtq_f32_s32(vld1q_s32(src[j]+i));
#pragma clang loop unroll(full)
            for(int j=0;j<C;j++){
#pragma clang loop unroll(full)
                for(int h=0;h<C;h++)if(h<=j)sum[j][h]=vfmaq_f32(sum[j][h],v[j],v[h]);
            }
        }
        for(int j=0;j<C;j++)for(int h=0;h<=j;h++)r[j][h]=vaddvq_f32(sum[j][h]);
#endif
        float sum[C][C][4]{};
        for(;i+4<=fin;i+=4){
            float v[C][4];
            for(int j=0;j<C;j++)for(int u=0;u<4;u++)v[j][u]=float(src[j][i+u]);
            for(int j=0;j<C;j++)for(int h=0;h<=j;h++)for(int u=0;u<4;u++)sum[j][h][u]+=v[j][u]*v[h][u];
        }
        for(int j=0;j<C;j++)for(int h=0;h<=j;h++)r[j][h]=(sum[j][h][0]+sum[j][h][2])+(sum[j][h][1]+sum[j][h][3]);
        for(;i<fin;i++)for(int j=0;j<C;j++)for(int h=0;h<=j;h++)
            r[j][h]+=float(src[j][i])*float(src[h][i]);
        double s=r[0][0]/(fin-b)+piso;
        double w=peso==1?1./std::sqrt(s):peso?1./s:1.;
        for(int j=0;j<C;j++)for(int h=0;h<=j;h++)a[h][j]=a[j][h]+=w*r[j][h];
    }
    return a;
}
struct Muestra {
    int cantidad=0,inicio[8]{},m=0;
    float escala[8]{};
    int iniciar(const I* x,int n,int partes,bool normalizar){
        cantidad=32*partes<n-4?partes:0;
        m=cantidad?32*cantidad:n-4;
        for(int j=0;j<cantidad;j++){
            inicio[j]=4+(n-36)*(2*j+1)/(2*partes);
            if(normalizar){
                auto p=x+inicio[j];
                escala[j]=float(1./std::sqrt(.25+memoria::scalar(p,p,32)/32));
            }else escala[j]=1.f;
        }
        return m;
    }
    void llenar(const I* x,float* z)const{
        if(!cantidad){
            for(int i=0;i<m;i++)z[i]=float(x[4+i]);
            return;
        }
        for(int j=0;j<cantidad;j++){
            auto p=x+inicio[j];
            for(int i=0;i<32;i++)z[32*j+i]=float(p[i])*escala[j];
        }
    }
};
inline familia::Salida estimar(onda::Fuente x,int m,int pos,int* d,int n,const Plan& plan){
    familia::Salida out;
    Muestra muestra;
    int tam=muestra.iniciar(x,m,plan.partes,plan.peso==3);
    alignas(64) float objetivo[familia::M];
    muestra.llenar(x,objetivo);
    familia::Banco banco;
    banco.s.iniciar(familia::producto(objetivo,objetivo,tam));
    if(banco.s.energia<=0)return out;
    double corte=.04f*banco.s.energia;
    int mejor=-1;
    auto ensayo=[&](int j){
        muestra.llenar(x-d[j],banco.datos[j]);
        banco.preparar(j,objetivo,tam);
        out.breves++;
        double v=banco.ganancia(j);
        if(v>corte){corte=v;mejor=j;}
    };
    for(int i=0;i<n;i++){
        ensayo(i);
        if(corte>=.999999*banco.s.energia){n=i+1;break;}
    }
    if(mejor<0)return out;
    if(corte<.9975f*banco.s.energia){
        int centro=d[mejor];
        for(int salto=1;salto<=plan.vecino;salto++)for(int u:{centro-salto,centro+salto}){
            if(n>=familia::L || u<=0 || u>pos || u>demora_max || std::find(d,d+n,u)!=d+n)continue;
            d[n]=u;ensayo(n++);
        }
    }
    int elegidos[familia::P]{},k=0;
    while(mejor>=0 && k<plan.terminos){
        elegidos[k++]=d[mejor];
        if(k>=plan.terminos)break;
        banco.tomar(mejor,n,tam);
        if(banco.s.mejora()>=.9975f)break;
        mejor=-1;
        corte=std::max(.002*banco.s.energia,.5*.018f*banco.s.error);
        for(int i=0;i<n;i++){
            double v=banco.ganancia(i);
            if(v>corte){corte=v;mejor=i;}
        }
    }
    using F=familia::Matriz(*)(onda::Fuente,int,const int*,int,double);
    static constexpr F f[]={nullptr,covarianza<1>,covarianza<2>,covarianza<3>,covarianza<4>,covarianza<5>};
    auto a=f[k](x,m,elegidos,plan.peso,banco.s.energia/tam);
    familia::ajustar(a,elegidos,k,m,.02f,.018f,out);
    out.completas=1;
    return out;
}
using Enlaces=uni::Referencias;
inline Informe consultar(const uni::Indice& indice,int inicio,int n,const Plan& plan,Enlaces& v){
    check((plan.paso==2048 || plan.paso==4096) && plan.terminos>=1 && plan.terminos<=5 &&
          plan.partes>=1 && plan.partes<=8 && plan.candidatos>=1 && plan.candidatos<=30 &&
          plan.vecino>=0 && plan.vecino<=2 && n>=1 && n<=grupo && inicio>=0 &&
          inicio%grupo==0 && inicio<=indice.a.n-n,"Configuración de Silbo inválida");
    const auto& a=indice.a;
    check(indice.hay(2),"Faltan las segundas diferencias de Silbo");
    auto op=acorde::configuracion3().cfg.muestra;
    int g=inicio/grupo;
    interno::Preseleccion top[2];
    for(int c=0;c<2;c++){
        auto& t=top[c];
        t.preparar(a,g,c,op);
        for(auto& e:a.grupos[g][1-c]){
            if(e.votos<3 || t.n>=128)break;
            int j=0;
            while(j<t.n && t.lista[j].d!=e.retardo)j++;
            if(j<t.n){t.lista[j].base+=4;continue;}
            t.lista[t.n++]={e.retardo,8*int(std::bit_width(unsigned(e.votos))),&e};
        }
    }
    Informe h;
    for(int p=0,j=0;p<n;p+=plan.paso,j+=2){
        int m=std::min(plan.paso,n-p);
        for(int c=0;c<2;c++){
            auto& link=v[j+c];
            link={};
            if(m<128)continue;
            int d[familia::L];
            int q=top[c].ordenar(inicio,p,m,plan.candidatos,d);
            if(j){
                auto& previo=v[j-2+c];
                for(int i=0;i<std::min(2,previo.k);i++){
                    int t=previo.delay[i];
                    if(std::find(d,d+q,t)==d+q)d[q++]=t;
                }
            }
            if(!q)continue;
            auto x=indice.dif(2,c,inicio+p,m);
            auto r=estimar(x,m,inicio+p,d,q,plan);
            h.probetas+=r.breves;h.completas+=r.completas;
            if(!r.ref.k)continue;
            auto z=r.ref;
            if(plan.pulir)z=onda::music::polish(x,m,z);
            if(z.k && plan.fase)z=uni::fase::refinar(x,inicio+p,m,z,plan.fase);
            if(!z.k || (plan.margen>=0 && !uni::filtro_lpc::mantener(x,m,z,4,plan.margen)))continue;
            link=z;h.enlaces++;h.estimado+=r.ahorro;
        }
    }
    h.elegido=h.enlaces && h.estimado>=2048;
    return h;
}
template<bool parcial=false,class Resta>
inline Motivos::Decision generar(const Motivos& m,const Wave& s,U pos,U n,int id,Resta& r,doble::VistaPCM vista={}){
    if constexpr(!parcial){if(!id)return m.calcular(s,pos,n,r);}
    r.refs.clear();
    auto cfg=uni::perfil(0);
    auto pico=uni::votos(m.a.a,int(pos));
    if(pico<4 && !m.rescate)return {pico};
    Informe h;
    Enlaces enlaces;
    if(id==1){
        uni::Semilla z;
        uni::mitades::consultar(z,m.a,s,int(pos),int(n),m.rescate,vista);
        h=z.estado.resumen;
        enlaces=z.enlaces;
    }else{
        auto plan=variante(id);
        cfg.paso=plan.paso;
        h=consultar(m.a,int(pos),int(n),plan,enlaces);
        if(pico==2 && h.estimado<16384)h.elegido=false;
    }
    if(h.elegido)uni::generar<parcial>(s,int(pos),int(n),cfg,enlaces,r,2,vista);
    return {pico,int(h.estimado),id,h.elegido?h.enlaces:0};
}
}
