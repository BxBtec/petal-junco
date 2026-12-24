// Atajos para los cuatro tamaños exactos del árbol LPC de Onda.
// Conserva el formato del predictor y el cálculo de coeficientes enteros.
#pragma once
#include "poda.hpp"
#include <limits>
#ifdef PETAL_UNISONO_CORRELACION
#include "correlacion.hpp"
#endif
#ifdef PETAL_UNISONO_COSTO
#include "costo.hpp"
#endif

namespace petal::ruta::ramas::atajo {
// Para y=1-|v|, su exponente decide el número de intervalos. La mantisa
// aproxima el código por redondeo al entero más cercano. En un empate se
// elige el mayor índice, igual que en reflect_code.
inline int codigo(double v){
    double t=1.-std::min(std::abs(v),1.-0x1p-14);
    static_assert(std::numeric_limits<double>::is_iec559 && sizeof(double)==8);
    auto u=std::bit_cast<std::uint64_t>(t);
    int e=1022-int(u>>52),s=e<5?48:49;
    auto m=u&((1ULL<<52)-1);
    int valor=(e<5?16*(e+1):80+8*(e-4))-int((m+(1ULL<<(s-1))-1)>>s);
    valor=std::min(valor,127);
    return v<0?-valor:valor;
}
struct Recargos {
    // La prueba de orden compara log2(E)*n/2+metadatos. Al exponenciar
    // se evita un logaritmo por orden de reflexión.
    double factor[4][720]{};
    Recargos(){
        for(int i=0;i<4;i++)for(int j=0;j<720;j++)factor[i][j]=fijo::exp2(double(j)/(256<<i));
    }
};
inline const double* recargos(int n){
    static const Recargos t;
    return t.factor[std::countr_zero(U(n))-9];
}
// Sin normalizar la señal, la correlación de un intervalo es la suma de
// las de sus hijos. Hay que incluir antes de cada hoja el contexto real
// de las m muestras anteriores, incluso si pertenecen al intervalo previo.
struct Correlaciones {
    static constexpr int hojas=N/tiempo::minlen;
    static_assert(N==4096 && hojas==8);
    alignas(64) double total[2*hojas][52];
    void iniciar(const I* x,int n,int m,[[maybe_unused]] bool digitos=false){
        check(n<=N && n>=tiempo::minlen && std::has_single_bit(U(n)) &&
              m<=48 && m>0 && !(m&3),"Árbol de correlación inválido");
        alignas(64) double entrada[N+48];
        auto z=entrada+48;
        int h=n/tiempo::minlen;
#ifdef PETAL_UNISONO_CORRELACION
        if(digitos){
            for(int i=0;i<h;i++){
                auto y=x+i*tiempo::minlen;
                if(petal::ruta::correlacion::calcular<PETAL_UNISONO_CORRELACION>(
                    y,tiempo::minlen,m,total[h+i]))continue;
                for(int j=-m;j<tiempo::minlen;j++)z[j]=y[j];
                corr(z,tiempo::minlen,m,total[h+i]);
            }
        }else
#endif
        {
            for(int j=-m;j<n;j++)z[j]=x[j];
            for(int i=0;i<h;i++)corr(z+i*tiempo::minlen,tiempo::minlen,m,total[h+i]);
        }
        for(int i=h-1;i>0;i--)for(int j=0;j<=m;j++)total[i][j]=total[i*2][j]+total[i*2+1][j];
    }
};
template<int salto>
inline Predictor ajustar(const I* x,int n,int m,const I* innovation=nullptr,const double* cache=nullptr){
#if defined(__clang__)
#endif
    if(n<512 || !std::has_single_bit(U(n)) || m>48)return fit(x,n,m,innovation);
    Predictor p;
    if(m<4)return p;
    alignas(64) double tmp[N+48],R[52],D0[52],E0[52],a[52]={1},next[52];
    double* z=tmp+48;
    if(cache && !innovation){
        // Los términos del interior ya están en R. La corrección de Burg
        // sólo lee los m pares anteriores y los m últimos de este nodo.
        for(int i=-m;i<0;i++){z[i]=x[i];z[n+i]=x[n+i];}
        std::copy_n(cache,m+1,R);
    }else{
        for(int i=-m;i<n;i++)z[i]=x[i];
        if(innovation)normalize(z,innovation,n,m);
        corr(z,n,m,R);
    }
    if(R[0]<1.)return p;
    double u=R[0],w=R[0]+z[-1]*z[-1]-z[n-1]*z[n-1];
    std::copy_n(R,m+1,D0);
    E0[0]=R[1];
    for(int j=1;j<=m;j++)E0[j]=R[j-1]+z[-1]*z[-j]-z[n-1]*z[n-j];
    const double floor=std::max(.10*n,R[0]*1.e-13);
    double best=u+floor;
    int meta=0;
    auto factor=recargos(n);
    for(int k=1;k<=m;k++){
        double v=0;
        for(int j=0;j<k;j++)v+=a[j]*D0[k-j];
        if(!(u>0 && w>0 && v*v<=1.002001*u*w))break;
        int q=codigo(2.*v/(u+w));
        p.q[k-1]=int8_t(q);
        double c=double(reflection(q))*0x1p-21;
        double u1=u+c*(w*c-2*v),w1=w+c*(u*c-2*v);
        meta+=qcost(k-1,q);
        double score=(std::max(0.,u1)+floor)*factor[meta];
        if(score<best){p.n=k;best=score;}
        if(k==m || u1<floor*.001)break;
        if constexpr(salto){
            if(k>=salto+4 && k-p.n>=salto && score>best*1.001)break;
        }
        // Misma corrección de extremos que en onda/lpc.hpp, con la
        // cuantización de cada coeficiente dentro de la recurrencia.
        for(int j=1;j<k;j++)next[j]=a[j]-c*a[k-j];
        next[0]=1.;next[k]=-c;
        std::copy_n(next+1,k,a+1);
        double left=0,right=0,e0=0;
        for(int j=0;j<=k;j++){
            left+=a[j]*z[j-k-1];
            right+=a[j]*z[n+j-k-1];
            e0+=a[j]*R[k+1-j];
        }
        for(int j=m;j>=1;--j){
            D0[j]-=c*E0[j];
            E0[j]=E0[j-1]-c*D0[j-1]+left*z[-j]-right*z[n-j];
        }
        D0[0]-=c*E0[0];
        E0[0]=e0;
        u=u1;w=w1+left*left-right*right;
    }
    if(!expand(p))p={};
    return p;
}
struct Config {
    int red;
    int salto;
    float omitir;
    int primer[4],segundo[4];
    bool cache=false,digitos=false;
#ifdef PETAL_UNISONO_COSTO
    int costo=0;
#endif
    const Plan& umbrales()const{return politica(red);}
    std::array<float,2> puntuar(const Datos& d)const{return predecir(true,d);}
};
inline const Config& config(int k){
    static constexpr Config reglas[]={
        {7,0,0,{48,48,48,48},{48,48,48,48}}, // 19
        {7,0,3,{48,48,48,48},{48,48,48,48}},
        {7,0,1,{48,48,48,48},{48,48,48,48}},
        {7,0,0,{32,24,20,16},{48,48,48,48}},
        {7,0,0,{24,20,16,12},{48,48,32,24}},
        {7,0,0,{48,32,24,16},{48,48,44,32}},
        {7,12,0,{48,48,48,48},{48,48,48,48}},
        {7,20,0,{48,48,48,48},{48,48,48,48}},
        {7,12,2,{48,32,24,16},{48,48,44,32}},
        {8,12,2,{48,32,24,16},{48,48,44,32}},
        {8,0,2,{32,32,24,16},{48,48,44,32}},
        {6,12,2,{48,32,24,16},{48,48,44,32}},
        {6,0,2,{32,24,20,16},{48,48,44,32}},
        {7,12,2,{48,44,40,32},{48,44,40,32}},
        {8,20,2,{48,44,40,32},{48,44,40,32}},
        {7,0,0,{48,48,48,48},{48,48,48,48},true}, // 34
        {7,12,2,{48,48,48,48},{48,48,48,48},true},
        {7,12,2,{48,32,24,16},{48,48,44,32},true},
        {7,12,2,{32,24,20,16},{48,48,44,32},true},
        {6,12,2,{32,24,20,16},{48,48,44,32},true},
        {8,12,2,{48,32,24,16},{48,48,44,32},true},
        {8,20,2,{48,44,40,32},{48,44,40,32},true},
        {7,0,2,{48,48,48,48},{48,48,48,48},true},  // 41
        {7,12,0,{48,48,48,48},{48,48,48,48},true},
        {8,0,2,{48,48,48,48},{48,48,48,48},true},
        {8,12,0,{48,48,48,48},{48,48,48,48},true},
        {7,20,0,{48,48,48,48},{48,48,48,48},true},
        {8,20,0,{48,48,48,48},{48,48,48,48},true},
        {8,0,0,{48,48,48,48},{48,48,48,48},true},
    };
    check(k>=19 && k<19+int(std::size(reglas)),"Atajo de predictor inexistente");
    return reglas[k-19];
}
inline Predictor intento(const I* x,int n,int m,const I* r,int salto,const double* cache=nullptr){
    if(!salto)return ajustar<0>(x,n,m,r,cache);
    if(salto==12)return ajustar<12>(x,n,m,r,cache);
    return ajustar<20>(x,n,m,r,cache);
}
template<class Search,class Regla>
inline double visitar(Search& s,I* x,int n,int i,int nivel,int inicio,const Regla& t,const Correlaciones* cache){
    auto dst=s.r[nivel]+inicio;
    auto& p=s.pred[i];
    auto& plan=t.umbrales();
    p=intento(x,n,std::min(s.order,t.primer[nivel]),nullptr,t.salto,cache?cache->total[i]:nullptr);
    predict<false>(x,dst,n,p);
    if(n<tiempo::minlen)return tiempo::cost(dst,n,p);
    Datos d;
    double mejor=observar<true>(x,dst,n,p,d);
#ifdef PETAL_UNISONO_COSTO
    if(t.costo)mejor=petal::ruta::costo::puntuar(dst,n,p,mejor,t.costo);
#endif
    auto score=t.puntuar(d);
    double dividido=1.e300;
    if(n>tiempo::minlen && score[1]>=plan.dividir){
        int a=n/2;
        dividido=visitar(s,x,a,i*2,nivel+1,inicio,t,cache);
        dividido+=visitar(s,x+a,n-a,i*2+1,nivel+1,inicio+a,t,cache);
    }
    if(p.n && score[0]>=plan.repetir &&
       (!t.omitir || dividido>=mejor || mejor-dividido<32+16*t.omitir*fijo::exp(score[0]))){
        auto q=intento(x,n,std::min(s.order,t.segundo[nivel]),dst,t.salto);
        predict<false>(x,s.trial,n,q);
        double otro=tiempo::cost(s.trial,n,q);
#ifdef PETAL_UNISONO_COSTO
        if(t.costo)otro=petal::ruta::costo::puntuar(s.trial,n,q,otro,t.costo);
#endif
        if(otro<mejor){
            mejor=otro;p=q;
            std::memcpy(dst,s.trial,4*n);
        }
    }
    if(n<=tiempo::minlen)return mejor;
    if(dividido<mejor){
        s.branch[i]=true;
        std::memcpy(dst,s.r[nivel+1]+inicio,4*n);
        mejor=dividido;
    }
    return mejor+1;
}
template<class Search,class Regla>
inline double seleccionar(Search& s,I* x,int n,int i,int nivel,int inicio,const Regla& t){
    if(!t.cache || i!=1 || n<=tiempo::minlen || !std::has_single_bit(U(n)) || s.order<4 || s.order%4)
        return visitar(s,x,n,i,nivel,inicio,t,nullptr);
    Correlaciones datos;
    datos.iniciar(x,n,std::min(s.order,t.primer[0]),t.digitos);
    return visitar(s,x,n,i,nivel,inicio,t,&datos);
}
}
