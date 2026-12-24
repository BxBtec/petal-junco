// Copia de 32_fractal/nativo/diadico.hpp (23/12/2026), sin cambios. Origen anotado; ese experimento es de sólo lectura.
// 32_fractal A. Árbol diádico de filtros dentro de cada bloque de 4096.
// La señal se normaliza una vez; la autocorrelación de un tramo es la suma de la de sus mitades.
#pragma once
#include "bloque.hpp"
#include "../ruta/silbo/ajuste.hpp"
#include "../ruta/silbo/emision.hpp"
#include "correlar.hpp"
namespace onda::diadico {
constexpr int HOJA=512,HOJAS=N/HOJA;
struct Nodo{Predictor p;double costo=0;};
inline void normalizar(const I* x,int m,float* y,int modo){
    for(int i=-m-1;i<N;i++)y[i]=float(x[i]);
    if(modo<3)return;
    constexpr int s=128;float g[N/s+2];
    for(int b=0;b<N/s;b++){
        float e=s*.25f;
        for(int j=b*s;j<b*s+s;j++){float v=y[j],d=modo==3?v:modo==4?v-y[j-1]:v-2*y[j-1]+y[j-2];e+=d*d+.001f*v*v;}
        float q=std::sqrt(s/e);g[b+1]=128.f*(modo==6?std::sqrt(q):q);
    }
    g[0]=g[1];g[N/s+1]=g[N/s];
    for(int i=-m-1;i<0;i++)y[i]*=g[1];
    for(int u=-s/2,j=0;u<N;u+=s,j++){float a=g[j],d=(g[j+1]-a)/s;for(int i=std::max(0,u);i<std::min(N,u+s);i++)y[i]*=a+(i-u)*d;}
}
inline void correlar(const float* z,int n,int m,double* r){
#ifndef IGUAL_CON_NEON
    if(n==HOJA)return rapido::correlar(z,n,m,r);
#endif
    int j=0;
#ifdef IGUAL_CON_NEON
    for(;j+8<=m;j+=8){
        float32x4_t v[8],w[8];
        #pragma clang loop unroll(full)
        for(int k=0;k<8;k++)v[k]=w[k]=vdupq_n_f32(0);
        const float* p=z-j;
        for(int i=0;i<n;i+=8){
            auto a=vld1q_f32(z+i),b=vld1q_f32(z+i+4);
            #pragma clang loop unroll(full)
            for(int k=0;k<8;k++){v[k]=vfmaq_f32(v[k],a,vld1q_f32(p+i-k));w[k]=vfmaq_f32(w[k],b,vld1q_f32(p+i-k+4));}
        }
        for(int k=0;k<8;k++)r[j+k]=double(vaddvq_f32(vaddq_f32(v[k],w[k])));
    }
#endif
    for(;j<=m;j++){
        float a=0;for(int i=0;i<n;i++)a+=z[i]*z[i-j];r[j]=a;
    }
}
// Recursión de covarianza de silbo/ajuste.hpp para cualquier largo diádico.
inline Nodo resolver(const float* z,int n,int m,const double* R){
    Nodo t;Predictor& p=t.p;
    double D0[K+4],E0[2*K+4],coef[2][K+4];
    double* a=coef[0];a[0]=1.;double* e=E0+K;
    double u=R[0],w=R[0]+double(z[-1])*z[-1]-double(z[n-1])*z[n-1];
    const double piso=std::max(.10*n,R[0]*1.e-13);
    double mejor=.5*n*fijo::log2((u+piso)/n);t.costo=mejor;
    if(R[0]<1.)return t;
    std::copy_n(R,m+1,D0);e[0]=R[1];
    for(int j=1;j<=m;j++)e[j]=R[j-1]+double(z[-1])*z[-j]-double(z[n-1])*z[n-j];
    static const auto factor=[]{std::array<std::array<double,769>,4> f{};for(int h=0;h<4;h++)for(int j=0;j<769;j++)f[h][j]=fijo::exp2(2.*j/(N>>h));return f;}();
    const auto& fa=factor[std::countr_zero(unsigned(N/n))];
    double b=u+piso,err=b;int meta=0,pago=0;
    for(int k=1;k<=m;k++){
        double v=0;for(int j=0;j<k;j++)v+=a[j]*D0[k-j];
        if(!(u>0 && w>0 && std::abs(v)<=1.001*std::sqrt(u*w)))break;
        int q=petal::ruta::silbo::ajuste::indice(2.*v/(u+w));p.q[k-1]=int8_t(q);
        double c=double(reflection(q))*0x1p-21,u1=u+c*(w*c-2*v),w1=w+c*(u*c-2*v);
        meta+=qcost(k-1,q);double en=std::max(0.,u1)+piso,s=en*fa[meta];
        if(s<b){p.n=k;b=s;err=en;pago=meta;}
        if(k==m || u1<piso*.001 || (k-p.n>=6 && k>=8))break;
        double* g=coef[k&1];g[0]=1.;g[k]=-c;
        double l=z[-k-1],r=z[n-k-1],e0=R[k+1];
        for(int j=1;j<k;j++){double h=a[j]-c*a[k-j];g[j]=h;l+=h*z[j-k-1];r+=h*z[n+j-k-1];e0+=h*R[k+1-j];}
        l-=c*z[-1];r-=c*z[n-1];e0-=c*R[1];a=g;
        D0[m]-=c*e[m];
        for(int j=0;j<m;j++){double f=D0[j],h=e[j];D0[j]=f-c*h;e[j]=h-c*f+l*z[-j-1]-r*z[n-j-1];}
        *--e=e0;u=u1;w=w1+l*l-r*r;
    }
    t.costo=.5*n*fijo::log2(err/n)+pago+8;return t;
}
constexpr double tolerancia=50; // bits; elegida en ajuste, resultados/poda.csv
struct Arbol{
    Nodo nodo[16];bool rama[16]{};double R[16][K+4];alignas(64) float buf[N+K+16];int hojas=0;
    void ajustar(const I* x,int m,int modo,int menor,float precio,int azar){
        float* z=buf+K+8;normalizar(x,m,z,modo);
        const int L0=N/menor;
        for(int h=0;h<L0;h++)correlar(z+h*menor,menor,m,R[L0+h]);
        for(int i=L0-1;i>=1;i--)for(int j=0;j<=m;j++)R[i][j]=R[2*i][j]+R[2*i+1][j];
        double t[16];std::fill_n(rama,16,false);
        auto uno=[&](int i){int b=std::bit_width(unsigned(i))-1,n=N>>b;nodo[i]=resolver(z+(i-(1<<b))*n,n,m,R[i]);t[i]=nodo[i].costo;};
        // Poda: los nietos se miran sólo si los hijos no pierden más que la tolerancia.
        auto abrir=[&](auto&& f,int i)->void{
            uno(2*i);uno(2*i+1);
            if(4*i<2*L0 && t[2*i]+t[2*i+1]+precio<t[i]+tolerancia){f(f,2*i);f(f,2*i+1);}
            double s=t[2*i]+t[2*i+1]+precio;if(s<t[i]){t[i]=s;rama[i]=true;}
        };
        uno(1);if(L0>1)abrir(abrir,1);
        // Control: misma cantidad de hojas, cortes al azar.
        if(azar){
            int c=0;auto contar=[&](auto&& f,int i)->void{if(i<L0 && rama[i]){c++;f(f,2*i);f(f,2*i+1);}};contar(contar,1);
            static thread_local U s=2463534242u*U(azar);std::fill_n(rama,16,false);
            for(int k=0;k<c;k++){int o[16],q=0;for(int i=1;i<L0;i++)if(!rama[i] && (i==1||rama[i/2]))o[q++]=i;s^=s<<13;s^=s>>17;s^=s<<5;rama[o[s%U(q)]]=true;}
        }
        if(menor<N)hojas=0;
    }
    void emitir(I* x,I* r,Bits& info,int i=1,int o=0,int n=N){
        if(n>tiempo::minlen)info.put(rama[i],1);
        if(rama[i]){emitir(x,r,info,2*i,o,n/2);emitir(x,r,info,2*i+1,o+n/2,n/2);return;}
        auto& p=nodo[i].p;if(!expand(p))p={};
        petal::ruta::silbo::emision::predecir(x+o,r+o,n,p);info.model(p);hojas++;
    }
};
}
