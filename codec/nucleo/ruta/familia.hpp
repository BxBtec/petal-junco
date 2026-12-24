// Ajuste condicional de hasta cinco retardos. Los candidatos se
// ortogonalizan de a uno sobre una muestra del tramo, y los pesos se
// recalculan con las ecuaciones normales de la ventana completa.
#pragma once
#include "derivada.hpp"
#include "../onda/repeticion.hpp"
#include "../onda/cita.hpp"
#include <array>
#include <cmath>
#include <utility>

namespace petal::ruta::familia {
// El signo del desplazamiento físico puede variar respecto del
// retardo musical. Sólo se traduce al acceder a la ventana de muestras.
constexpr int modulo=demora_max+1+2*grupo;
inline int fisico(int d,int lugar){return lugar>=0 && d>lugar?d-modulo:d;}
constexpr int P=memoria::P;
constexpr int L=36;
constexpr int M=256;
static_assert(P==5);
struct Salida {
    memoria::Link ref;
    int breves=0,completas=0;
    float ahorro=0;
};
struct Seleccion {
    int n=0;
    int indices[P]{};
    double tria[P][P]{};
    double proy[P]{};
    double energia=0,error=0;
    double mejora()const{return energia>0?std::clamp(1.-error/energia,0.,1.):0.;}
    void iniciar(double xx){energia=error=xx;}
    void agregar(int j,double xy,double yy,const double* fila){
        indices[n]=j;
        tria[n][n]=std::sqrt(yy);
        for(int k=0;k<n;k++)tria[n][k]=fila[k];
        proy[n]=xy/tria[n][n];
        error=std::max(0.,error-proy[n]*proy[n]);
        n++;
    }
    bool pesos(double* g)const{
        for(int k=n-1;k>=0;k--){
            double r=proy[k];
            for(int j=k+1;j<n;j++)r-=g[j]*tria[j][k];
            g[k]=r/tria[k][k];
            if(std::abs(g[k])>4.)return false;
        }
        return true;
    }
};
template<int orden>
inline int recortar(const I* x,int m,int partes,float* dst){
    int n=0;
    auto tramo=[&](int p,int largo){
        int j=0;
#if defined(IGUAL_CON_NEON) && !defined(PETAL_RUTA_ESCALAR)
        derivada::Serie4<orden> s(x+2*p);
        for(;j+4<=largo;j+=4)vst1q_f32(dst+n+j,s.siguiente());
#endif
        for(;j<largo;j++)dst[n+j]=float(derivada::dato<orden>(x,p+j));
        n+=largo;
    };
    if(partes*32<m-4){
        for(int h=0;h<partes;h++)tramo(4+(m-36)*(2*h+1)/(2*partes),32);
    }else tramo(4,m-4);
    return n;
}
inline double producto(const float* x,const float* y,int n){
#if defined(__clang__)
#endif
    return fijo::producto(x,y,n);
}
struct Banco {
    alignas(64) float datos[L][M];
    double yy[L],xy[L],resto[L],proy[L][P];
    Seleccion s;
    void preparar(int j,const float* objetivo,int tam){
        yy[j]=producto(datos[j],datos[j],tam);
        resto[j]=yy[j];xy[j]=producto(objetivo,datos[j],tam);
    }
    double ganancia(int j)const{
        return resto[j]>.0005*yy[j]?xy[j]*xy[j]/resto[j]:0.;
    }
    void tomar(int j,int n,int tam){
        int k=s.n;
        s.agregar(j,xy[j],resto[j],proy[j]);
        resto[j]=0;
        for(int i=0;i<n;i++){
            if(resto[i]<=.0005*yy[i])continue;
            double v=producto(datos[j],datos[i],tam);
            for(int r=0;r<k;r++)v-=proy[i][r]*proy[j][r];
            double a=v/s.tria[k][k];
            proy[i][k]=a;
            xy[i]-=a*s.proy[k];
            resto[i]-=a*a;
        }
    }
};

using Matriz=std::array<std::array<double,P+1>,P+1>;
template<int orden,int K,size_t... i>
inline Matriz medir(const I* x,int m,const I* const* d,std::index_sequence<i...>){
    constexpr int A=K+1;
    const I* p[A]={x,d[i]...};
    float sum[A][A]{};
    int j=4;
#if defined(IGUAL_CON_NEON) && !defined(PETAL_RUTA_ESCALAR)
    derivada::Serie4<orden> s[A]={derivada::Serie4<orden>(x+8),derivada::Serie4<orden>(d[i]+8)...};
    float32x4_t ac[A][A]{};
    for(;j+4<=m;j+=4){
        float32x4_t z[A];
#pragma clang loop unroll(full)
        for(int k=0;k<A;k++)z[k]=s[k].siguiente();
#pragma clang loop unroll(full)
        for(int a=0;a<A;a++){
#pragma clang loop unroll(full)
            for(int b=0;b<A;b++)if(b<=a)ac[a][b]=vfmaq_f32(ac[a][b],z[a],z[b]);
        }
    }
    for(int a=0;a<A;a++)for(int b=0;b<=a;b++)sum[a][b]=vaddvq_f32(ac[a][b]);
#endif
    float ac[A][A][4]{};
    for(;j+4<=m;j+=4){
        float z[A][4];
        for(int k=0;k<A;k++)for(int h=0;h<4;h++)z[k][h]=float(derivada::dato<orden>(p[k],j+h));
        for(int a=0;a<A;a++)for(int b=0;b<=a;b++)for(int h=0;h<4;h++)ac[a][b][h]+=z[a][h]*z[b][h];
    }
    for(int a=0;a<A;a++)for(int b=0;b<=a;b++)sum[a][b]=(ac[a][b][0]+ac[a][b][2])+(ac[a][b][1]+ac[a][b][3]);
    for(;j<m;j++){
        float z[A];
        for(int k=0;k<A;k++)z[k]=float(derivada::dato<orden>(p[k],j));
        for(int a=0;a<A;a++)for(int b=0;b<=a;b++)sum[a][b]+=z[a]*z[b];
    }
    Matriz out{};
    for(int a=0;a<A;a++)for(int b=0;b<=a;b++)out[a][b]=out[b][a]=sum[a][b];
    return out;
}
template<int orden>
inline Matriz completa(const I* x,int m,const I* const* d,int k){
    switch(k){
        case 1:return medir<orden,1>(x,m,d,std::make_index_sequence<1>{});
        case 2:return medir<orden,2>(x,m,d,std::make_index_sequence<2>{});
        case 3:return medir<orden,3>(x,m,d,std::make_index_sequence<3>{});
        case 4:return medir<orden,4>(x,m,d,std::make_index_sequence<4>{});
        case 5:return medir<orden,5>(x,m,d,std::make_index_sequence<5>{});
        default:return {};
    }
}
inline void ajustar(const Matriz& c,const int* d,int n,int m,double piso,double costo,Salida& out){
    Seleccion s;
    if(c[0][0]<=0)return;
    s.iniciar(c[0][0]);
    double xy[P]{},yy[P]{},a[P][P]{};
    for(int j=0;j<n;j++){
        xy[j]=c[0][j+1];yy[j]=c[j+1][j+1];
    }
    for(int k=0;k<n;k++){
        int j=-1;
        // Un parámetro adicional cuesta cerca de cinco bytes en el descriptor.
        double maximo=s.error*(k?std::max(costo,1.-fijo::exp2(-80./m)):piso);
        for(int t=0;t<n;t++){
            if(yy[t]<=.0005*c[t+1][t+1] || std::abs(xy[t])>4.*yy[t])continue;
            double v=xy[t]*xy[t]/yy[t];
            if(v>maximo){maximo=v;j=t;}
        }
        if(j<0)break;
        s.agregar(j,xy[j],yy[j],a[j]);
        yy[j]=0;
        double w[P];
        if(!s.pesos(w))break;
        memoria::Link link;
        for(int t=0;t<s.n;t++){
            int q=memoria::quant(w[t]);
            if(!q)continue;
            link.delay[link.k]=d[s.indices[t]];
            link.gain[link.k++]=q;
        }
        if(link.k>1)link.equal=std::all_of(link.gain+1,link.gain+link.k,[&](int q){return q==link.gain[0];});
        auto previsto=-float(m)*(1.f/16)*fijo::log2(float(std::max(1.-s.mejora(),1./65536)))-1.f-5*link.k;
        if(previsto>out.ahorro && link.k){out.ref=link;out.ahorro=previsto;}
        if(s.mejora()>=.999999)break;
        for(int t=0;t<n;t++){
            if(yy[t]<=0)continue;
            double v=c[j+1][t+1];
            for(int r=0;r<k;r++)v-=a[t][r]*a[j][r];
            double b=v/s.tria[k][k];
            a[t][k]=b;xy[t]-=b*s.proy[k];yy[t]-=b*b;
        }
    }
}
template<int orden,class Config>
inline Salida estimar(const I* x,int m,int pos,int* d,int n,const Config& cfg,int lugar=-1,onda::Cita* cita=nullptr){
    auto dir=[&](int t){return cita?cita->ver(pos-t,m):x-2*fisico(t,lugar);};
    Salida out;
    const auto& o=cfg.muestra;
    alignas(64) float objetivo[M];
    Banco b;
    int tam=recortar<orden>(x,m,o.segmentos,objetivo);
    b.s.iniciar(producto(objetivo,objetivo,tam));
    if(!b.s.energia)return out;
    int mejor=-1;
    double umbral=o.corte*b.s.energia;
    auto ensayar=[&](int j){
        recortar<orden>(dir(d[j]),m,o.segmentos,b.datos[j]);
        b.preparar(j,objetivo,tam);
        out.breves++;
        double v=b.ganancia(j);
        if(v>umbral){umbral=v;mejor=j;}
    };
    for(int j=0;j<n;j++){
        ensayar(j);
        if(umbral>=.999999*b.s.energia){n=j+1;break;}
    }
    if(mejor<0)return out;
    if(cfg.vecinos && umbral<cfg.limite*b.s.energia){
        int centro=d[mejor];
        for(int t:{centro-1,centro+1}){
            if(n>=L || t<=0 || t>pos || t>demora_max || std::find(d,d+n,t)!=d+n)continue;
            d[n]=t;ensayar(n);n++;
        }
    }
    int elegidos[P];
    int k=0;
    while(mejor>=0 && k<cfg.familia){
        elegidos[k++]=d[mejor];
        if(k>=cfg.familia)break;
        b.tomar(mejor,n,tam);
        if(b.s.mejora()>=cfg.limite)break;
        mejor=-1;
        umbral=std::max(.002*b.s.energia,b.s.error*cfg.incremento*.5);
        for(int j=0;j<n;j++){
            double v=b.ganancia(j);
            if(v>umbral){umbral=v;mejor=j;}
        }
    }
    const I* tramos[P];
    for(int j=0;j<k;j++)tramos[j]=dir(elegidos[j]);
    auto c=completa<orden>(x,m,tramos,k);
    out.completas=1;
    ajustar(c,elegidos,k,m,o.umbral,cfg.incremento,out);
    return out;
}
}
