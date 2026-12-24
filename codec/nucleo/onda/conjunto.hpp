// Copia de 33_escritor/conjunto.hpp con autocorrelaciones enteras y sumas en un orden fijo: el mismo archivo en toda máquina.
// Árbol de filtros de los DOS canales a la vez, con el precio de lectura que paga de verdad el lector.
// El lector corre un tramo con el mayor de los dos órdenes, redondeado a cuatro. Junco elige el orden de
// cada canal por separado y no lo cobra. En la recursión de Levinson el filtro de orden k es el comienzo
// del de orden mayor, así que cada nodo guarda el costo en bits de cada clase de orden y después se
// resuelven los dos árboles por turnos, cada uno contra los órdenes que dejó el otro.
// Señal normalizada, correlaciones por hoja y suma en los padres: 32_fractal/nativo/diadico.hpp.
#pragma once
#include "diadico.hpp"
#include "entera.hpp"
#include "fijo.hpp"
namespace onda::conjunto {
using diadico::HOJA;using diadico::HOJAS;
constexpr int CLASES=13; // 0, 4, 8 ... 48
// ns por par del filtro del lector congelado (costo_lector.cpp): promedio de NEON y escalar,
// cada uno como fracción de su lectura completa y llevado a la escala de NEON (7,56 ns). Así el archivo no
// favorece a una sola máquina.
inline constexpr float lectura[CLASES]={0.08f,1.02f,1.3f,1.45f,1.84f,2.02f,2.29f,2.7f,3.07f,3.86f,3.86f,4.62f,4.62f};
struct Nodo{Predictor p;float bits[CLASES];std::int8_t orden[CLASES];bool hecho=false;float mejor=0;};
// Iguala el nivel del ERROR (no el de la señal) cada 128 muestras: es el peso de máxima verosimilitud
// cuando el error cambia de volumen, y necesita un filtro previo para conocerlo.
#ifndef IGUAL_ESCALA
#define IGUAL_ESCALA 2
#endif
// Ganancias en los bordes de cada ventana y recta entre los centros; el resultado, redondeado a 16 bits.
inline void ponderar(const I* x,int m,const float* e,int modo,std::int16_t* y){
    constexpr int s=128;float g[N/s+2];
    for(int b=0;b<N/s;b++){const float q=std::sqrt(float(s)/e[b]);g[b+1]=float(128*IGUAL_ESCALA)*(modo==6?std::sqrt(q):q);}
    g[0]=g[1];g[N/s+1]=g[N/s];
    auto poner=[](float v){return std::int16_t(std::int32_t(std::min(32767.f,std::max(-32767.f,v))+32768.5f)-32768);};
    for(int i=-m-1;i<0;i++)y[i]=poner(float(x[i])*g[1]);
    for(int u=-s/2,j=0;u<N;u+=s,j++){const float a=g[j],d=(g[j+1]-a)/s;for(int i=std::max(0,u);i<std::min(N,u+s);i++)y[i]=poner(float(x[i])*(a+float(i-u)*d));}
}
inline float juntar(const float* s){return ((s[0]+s[4])+(s[2]+s[6]))+((s[1]+s[5])+(s[3]+s[7]));}
// Iguala el nivel de la señal o el de sus diferencias. Los modos 1 y 2 no igualan: se tratan como el 3.
inline void normalizar(const I* x,int m,std::int16_t* y,int modo){
    constexpr int s=128;float e[N/s];
    for(int b=0;b<N/s;b++){
        float v[8]{};const I* p=x+b*s;
        for(int i=0;i<s;i+=8)for(int k=0;k<8;k++){
            const float a=float(p[i+k]),d=modo<=3?a:modo==4?float(p[i+k]-p[i+k-1]):float(p[i+k]-2*p[i+k-1]+p[i+k-2]);v[k]+=d*d+.001f*(a*a);
        }
        e[b]=s*.25f+juntar(v);
    }
    ponderar(x,m,e,modo,y);
}
// Iguala el nivel del ERROR cada 128 muestras: necesita un filtro previo para conocerlo.
inline void nivelar(const I* x,const I* r,int m,std::int16_t* y){
    constexpr int s=128;float e[N/s];
    for(int b=0;b<N/s;b++){float v[8]{};for(int i=0;i<s;i+=8)for(int k=0;k<8;k++){const float d=float(r[b*s+i+k]);v[k]+=d*d;}e[b]=s*.25f+juntar(v);}
    ponderar(x,m,e,3,y);
}
struct Buscador{
    Nodo nodo[2][16];bool rama[2][16];std::int8_t clase[2][HOJAS],elegida[2][16];
    double R[16][K+4];alignas(64) std::int16_t buf[N+K+32];
    // La recursión es la de diadico::resolver; cambia lo que guarda.
    static void resolver(Nodo& t,const std::int16_t* w16,int n,int m,const double* R){
        // Bordes en doble una sola vez; con relleno, para sumar de a cuatro.
        alignas(32) double zi[2*K+16],zd[2*K+16];
        const double* const izq=zi+K+8;const double* const der=zd+K+8;
        for(int i=-m-1;i<0;i++){zi[K+8+i]=w16[i];zd[K+8+i]=w16[n+i];}
        for(int i=0;i<4;i++)zi[K+8+i]=zd[K+8+i]=0;
        Predictor& p=t.p;p={};t.hecho=true;
        double D0[K+4],E0[2*K+4],coef[2][K+4];
        double* a=coef[0];a[0]=1.;double* e=E0+K;
        double u=R[0],w=R[0]+izq[-1]*izq[-1]-der[-1]*der[-1];
        const double piso=std::max(.10*n,R[0]*1.e-13);
        std::fill_n(t.bits,CLASES,1e30f);std::fill_n(t.orden,CLASES,std::int8_t(0));
        t.mejor=t.bits[0]=float(.5*n*fijo::log2((u+piso)/n)+8);
        if(R[0]<1.)return;
        std::copy_n(R,m+1,D0);e[0]=R[1];
        for(int j=1;j<=m;j++)e[j]=(R[j-1]+izq[-1]*izq[-j])-der[-1]*der[-j];
        static const auto factor=[]{std::array<std::array<double,769>,4> f{};for(int h=0;h<4;h++)for(int j=0;j<769;j++)f[h][j]=fijo::exp2(2.*j/(N>>h));return f;}();
        const auto& fa=factor[std::countr_zero(unsigned(N/n))];
        double b=u+piso,local=1e300,err=0;int meta=0,pago=0,mejor=0;
        auto cerrar=[&](int k){const int c=(k+3)/4;if(local<1e299){t.bits[c]=float(.5*n*fijo::log2(err/n)+pago+8);t.mejor=std::min(t.mejor,t.bits[c]);}local=1e300;};
        int k=1;
        for(;k<=m;k++){
            double v=0;{double q[4]{};int j=0;for(;j+4<=k;j+=4)for(int h=0;h<4;h++)q[h]+=a[j+h]*D0[k-j-h];for(;j<k;j++)q[j&3]+=a[j]*D0[k-j];v=(q[0]+q[2])+(q[1]+q[3]);}
            if(!(u>0 && w>0 && std::abs(v)<=1.001*std::sqrt(u*w)))break;
            int q=petal::ruta::silbo::ajuste::indice(2.*v/(u+w));p.q[k-1]=int8_t(q);
            double c=double(reflection(q))*0x1p-21,u1=u+c*(w*c-2*v),w1=w+c*(u*c-2*v);
            meta+=qcost(k-1,q);double en=std::max(0.,u1)+piso,s=en*fa[meta];
            if(s<local){local=s;err=en;pago=meta;t.orden[(k+3)/4]=std::int8_t(k);}
            if(s<b){b=s;mejor=k;}
            if(!(k&3))cerrar(k);
            if(k==m || u1<piso*.001 || (k-mejor>=6 && k>=8))break;
            double* g=coef[k&1];g[0]=1.;g[k]=-c;
            double l=izq[-k-1],r=der[-k-1],e0=R[k+1];
            for(int j=1;j<k;j++)g[j]=a[j]-c*a[k-j];
            {double ql[4]{},qr[4]{},q0[4]{};int j=1;
             for(;j+4<=k;j+=4)for(int h=0;h<4;h++){ql[h]+=g[j+h]*izq[j+h-k-1];qr[h]+=g[j+h]*der[j+h-k-1];q0[h]+=g[j+h]*R[k+1-j-h];}
             for(;j<k;j++){const int h=(j-1)&3;ql[h]+=g[j]*izq[j-k-1];qr[h]+=g[j]*der[j-k-1];q0[h]+=g[j]*R[k+1-j];}
             l+=(ql[0]+ql[2])+(ql[1]+ql[3]);r+=(qr[0]+qr[2])+(qr[1]+qr[3]);e0+=(q0[0]+q0[2])+(q0[1]+q0[3]);}
            l-=c*izq[-1];r-=c*der[-1];e0-=c*R[1];a=g;
            D0[m]-=c*e[m];
            for(int j=0;j<m;j++){double f=D0[j],h=e[j];D0[j]=f-c*h;e[j]=(h-c*f)+(l*izq[-j-1]-r*der[-j-1]);}
            *--e=e0;u=u1;w=w1+l*l-r*r;
        }
        if(k&3)cerrar(std::min(k,m));
    }
    // Un canal contra los órdenes del otro. precio: bits por ns y par. hoja: bits por filtro nuevo.
    double resolver_canal(int c,float precio,float hoja){
        float costo[16];
        const auto& otra=clase[1-c];
        for(int i=15;i>=1;i--){
            auto& t=nodo[c][i];costo[i]=1e30f;rama[c][i]=false;
            if(t.hecho){
                const int nivel=std::bit_width(unsigned(i))-1,q=HOJAS>>nivel,o=(i-(1<<nivel))*q;
                for(int r=0;r<CLASES;r++){
                    if(t.bits[r]>1e29f)continue;
                    float s=0;for(int j=o;j<o+q;j++)s+=lectura[std::max(r,int(otra[j]))];
                    const float v=t.bits[r]+s*precio*HOJA;
                    if(v<costo[i]){costo[i]=v;elegida[c][i]=std::int8_t(r);}
                }
            }
            if(i<8 && costo[2*i]<1e29f && costo[2*i+1]<1e29f){
                const float v=costo[2*i]+costo[2*i+1]+hoja;
                if(v<costo[i]){costo[i]=v;rama[c][i]=true;}
            }
        }
        auto anotar=[&](auto&& f,int i,int o,int q)->void{if(rama[c][i]){f(f,2*i,o,q/2);f(f,2*i+1,o+q/2,q/2);}else std::fill_n(clase[c]+o,q,elegida[c][i]);};
        anotar(anotar,1,0,HOJAS);return costo[1];
    }
    void ajustar(I* const y[2],int m,int modo,float hoja,float precio,const I* error=nullptr){
        for(int c=0;c<2;c++){
            std::int16_t* z=buf+K+24;std::fill_n(buf,K+24,std::int16_t(0));if(error)nivelar(y[c],error+c*N,m,z);else normalizar(y[c],m,z,modo);
            for(int h=0;h<HOJAS;h++)entera::correlar(z+h*HOJA,HOJA,m,R[HOJAS+h]);
            for(int i=HOJAS-1;i>=1;i--)for(int j=0;j<=m;j++)R[i][j]=R[2*i][j]+R[2*i+1][j];
            for(auto& t:nodo[c])t.hecho=false;
            auto uno=[&](int i){int b=std::bit_width(unsigned(i))-1,n=N>>b;resolver(nodo[c][i],z+(i-(1<<b))*n,n,m,R[i]);return nodo[c][i].mejor;};
            auto abrir=[&](auto&& f,int i,float padre)->void{
                const float a=uno(2*i),b=uno(2*i+1);
                if(4*i<2*HOJAS && a+b+hoja<padre+float(diadico::tolerancia)){f(f,2*i,a);f(f,2*i+1,b);}
            };
            abrir(abrir,1,uno(1));
        }
        // El primer canal arranca contra órdenes nulos; dos vueltas alcanzan para que se acomoden.
        std::memset(clase,0,sizeof clase);
        for(int v=0;v<2;v++)for(int c=0;c<2;c++)resolver_canal(c,precio,hoja);
    }
    void emitir(int c,I* x,I* r,Bits& info,int i=1,int o=0,int n=N){
        if(n>tiempo::minlen)info.put(rama[c][i],1);
        if(rama[c][i]){emitir(c,x,r,info,2*i,o,n/2);emitir(c,x,r,info,2*i+1,o+n/2,n/2);return;}
        auto& p=nodo[c][i].p;p.n=nodo[c][i].orden[elegida[c][i]];if(!expand(p))p={};
        petal::ruta::silbo::emision::predecir(x+o,r+o,n,p);info.model(p);
    }
    // Bits del bloque: cabecera, error medido en ventanas de 64 y precio de lectura.
    double valor(const I* r,const Bits& info,float precio)const{
        double s=info.n;Predictor nada;
        for(int c=0;c<2;c++)s+=tiempo::cost(r+c*N,N,nada);
        for(int j=0;j<HOJAS;j++)s+=lectura[std::max(clase[0][j],clase[1][j])]*precio*HOJA;
        return s;
    }
    // Devuelve en r el error y en info las cabeceras. Con más de una vuelta se queda con la mejor.
    void bloque(I* const y[2],I* r,Bits& info,int m,int modo,float hoja,float precio,int vueltas,Predictor* p){
        alignas(64) static thread_local I otro[2*N];
        ajustar(y,m,modo,hoja,precio);
        for(int c=0;c<2;c++)emitir(c,y[c],r+c*N,info);
        for(int c=0;c<2;c++)p[c]=raiz(c);
        if(vueltas<2)return;
        double mejor=valor(r,info,precio);
        for(int v=1;v<vueltas;v++){
            ajustar(y,m,modo,hoja,precio,r);
            Bits b;for(int c=0;c<2;c++)emitir(c,y[c],otro+c*N,b);
            const double s=valor(otro,b,precio);
            if(s>=mejor)break;
            mejor=s;info=b;std::memcpy(r,otro,sizeof otro);
            for(int c=0;c<2;c++)p[c]=raiz(c);
        }
    }
    // Filtro de todo el bloque, para los indicios del selector.
    Predictor raiz(int c){auto p=nodo[c][1].p;int r=0;for(int j=1;j<CLASES;j++)if(nodo[c][1].bits[j]<nodo[c][1].bits[r])r=j;p.n=nodo[c][1].orden[r];if(!expand(p))p={};return p;}
};
}
