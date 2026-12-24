// Búsqueda de retardos en el error de predicción, independiente por canal.
// Ninguna FFT ni tabla de búsqueda se comparte con el lector.
#pragma once
#include "comun.hpp"
#include <complex>
#include "fft_canal.hpp"
#include <numbers>
#if defined(__APPLE__) && !defined(PETAL_FFT_PORTATIL) && !defined(PETAL_FFT_ECOS)
#include <Accelerate/Accelerate.h>
#include "despacho.hpp"
#endif

namespace alta::ecos {

constexpr int bloque=2048, minimo=256, Q=12;
constexpr int hojas=bloque/minimo;
struct Referencia {
    int d=0;
    int tipo=0;
    int16_t q[3]{};
    int otro=0;
    int ancho()const{return tipo==1?1:tipo==2?3:tipo==3?2:0;}
    void guardar(Bytes& v,int unidades)const{
        v.push_back(B(tipo+4*(unidades-1)));
        if(tipo)variable(v,d);
        if(tipo==3)variable(v,otro);
        for(int i=0;i<ancho();i++){
            v.push_back(B(q[i]));
            v.push_back(B(U(q[i])>>8));
        }
    }
    int leer(Lector& datos,int inicio){
        int codigo=datos.byte(),unidades=1+(codigo>>2);
        tipo=codigo&3;
        d=tipo?I(datos.variable()):0;
        otro=tipo==3?I(datos.variable()):0;
        exigir(unidades<=hojas && (unidades&(unidades-1))==0 &&
               (!tipo || (d>0 && d<=inicio)) &&
               (tipo!=2 || (d>1 && d<inicio)) &&
               (tipo!=3 || (otro>0 && otro<=inicio)),"Referencia inválida");
        datos.tomar(q,ancho()*2);
        return unidades;
    }
};

class Correlacion {
    int n;
#if defined(__APPLE__) && !defined(PETAL_FFT_PORTATIL) && !defined(PETAL_FFT_ECOS)
    int exponente;
    FFTSetup fft;
    std::vector<float> re,im;
#else
    std::vector<std::complex<float>> z;
    ::petal::fft_canal::Plan plan;
#endif
public:
    std::vector<int> retardos;
    explicit Correlacion(int ex):n(1<<ex)
#if defined(__APPLE__) && !defined(PETAL_FFT_PORTATIL) && !defined(PETAL_FFT_ECOS)
        ,exponente(ex),fft(::petal::dsp_diferido::symbols().setup(ex,kFFTRadix2)),re(n/2),im(n/2)
#else
        ,z(n),plan(n)
#endif
    {
#if defined(__APPLE__) && !defined(PETAL_FFT_PORTATIL) && !defined(PETAL_FFT_ECOS)
        exigir(fft,"No se pudo preparar la FFT");
#endif
    }
    int longitud()const{return n;}
    Correlacion(const Correlacion&)=delete;
    ~Correlacion(){
#if defined(__APPLE__) && !defined(PETAL_FFT_PORTATIL) && !defined(PETAL_FFT_ECOS)
        ::petal::dsp_diferido::symbols().close(fft);
#endif
    }
    float valor(int i)const{
#if defined(__APPLE__) && !defined(PETAL_FFT_PORTATIL) && !defined(PETAL_FFT_ECOS)
        return i%2?im[i/2]:re[i/2];
#else
        return z[i].real();
#endif
    }
    void detectar(const float* x,int m,int desde,int cantidad){
        retardos.clear();
        if(m<=desde*2)return;
#if defined(__APPLE__) && !defined(PETAL_FFT_PORTATIL) && !defined(PETAL_FFT_ECOS)
        for(int i=0;i<n/2;i++){
            re[i]=2*i<m?x[2*i]:0.f;im[i]=2*i+1<m?x[2*i+1]:0.f;
        }
        DSPSplitComplex z{re.data(),im.data()};
        ::petal::dsp_diferido::symbols().fft(fft,&z,1,exponente,kFFTDirection_Forward);
        re[0]*=re[0];im[0]*=im[0];
        for(int i=1;i<n/2;i++){re[i]=re[i]*re[i]+im[i]*im[i];im[i]=0;}
        ::petal::dsp_diferido::symbols().fft(fft,&z,1,exponente,kFFTDirection_Inverse);
#else
        plan.calcular(z.data(),x,m);
#endif
        std::array<float,64> precios{};
        float piso=valor(0)*.005f;
        if(!(piso>0))return;
        // Picos locales de correlación absoluta. La afinación fina se hace
        // sobre los enteros del propio tramo, sin usar la FFT al leer.
        int fin=std::min(n/2,m);
        for(int i=desde;i<fin;i++){
            float a=std::abs(valor(i));
            if(a<=piso || a<std::abs(valor(i-1))||a<std::abs(valor(i+1)))continue;
            int j=0;
            while(j<int(retardos.size())&&a<=precios[j])++j;
            if(j==cantidad)continue;
            if(int(retardos.size())<cantidad)retardos.push_back(0);
            for(int t=int(retardos.size())-1;t>j;t--){
                retardos[t]=retardos[t-1];precios[t]=precios[t-1];
            }
            retardos[j]=i;precios[j]=a;
            if(int(retardos.size())==cantidad)piso=precios[cantidad-1];
        }
    }
};

// Las anclas dependen de 24 signos consecutivos. El submuestreo se hace
// por contenido para que la copia pueda empezar en cualquier muestra.
struct Anclas {
    std::vector<int> indice;
    U secuencia=0;
    Anclas():indice(1<<20,-1){}
    void buscar(const I* x,int pos,int n,std::vector<int>& candidatos){
        std::array<int,bloque> votos{};
        int m=0;
        for(int i=0;i<n;i++){
            secuencia=((secuencia<<1)|U(x[i]<0))&0xffffffu;
            U llave=secuencia^(secuencia&1?0xffffffu:0);
            if(!llave || pos+i<23)continue;
            U h=llave*0x9e3779b9u;
            if(h&7)continue;
            int& ant=indice[h>>12];
            if(ant>=0 && pos+i-ant>=64)votos[m++]=pos+i-ant;
            ant=pos+i;
        }
        std::sort(votos.begin(),votos.begin()+m);
        for(int i=0;i<m;){
            int fin=i+1;
            while(fin<m && votos[fin]==votos[i])++fin;
            if(fin-i>=2)candidatos.push_back(votos[i]);
            i=fin;
        }
    }
};


template<bool leer>
inline void aplicar(const Referencia& a,const I* x,I* y,int n){
    if(!a.tipo){if constexpr(!leer)std::copy_n(x,n,y);return;}
    const I* ref=(leer?y:x)-a.d;
    auto corregir=[&](int i,L v){
        U p=U((v+(1<<(Q-1)))>>Q);
        y[i]=I(leer?U(x[i])+p:U(x[i])-p);
    };
    if(a.tipo==1){
        for(int i=0;i<n;i++)corregir(i,L(ref[i])*a.q[0]);
    }else if(a.tipo==2){
        for(int i=0;i<n;i++)corregir(i,L(ref[i-1])*a.q[0]+L(ref[i])*a.q[1]+L(ref[i+1])*a.q[2]);
    }else{
        const I* otra=(leer?y:x)-a.otro;
        for(int i=0;i<n;i++)corregir(i,L(ref[i])*a.q[0]+L(otra[i])*a.q[1]);
    }
}

inline double costo(const I* x,int n){
#if defined(__clang__)
#endif
    double total=0;
    for(int t=0;t<n;t+=128){
        int m=std::min(128,n-t);
        double q=0,s=0;
        for(int i=0;i<m;i++){
            double a=x[t+i];q+=a*a;s+=std::abs(a);
        }
        if(q>0)total+=m*std::max(0.,std::min(2.047+.5*fijo::log2(q/m),2.4427+fijo::log2(s/m)));
    }
    return total;
}

inline int16_t ganancia(double v){
    return int16_t(std::lround(std::clamp(v*(1<<Q),-32767.,32767.)));
}

inline Referencia triple(const I* x,int n,int d){
#if defined(__clang__)
#endif
    const I* y=x-d;
    double g[3][4]{};
    for(int i=0;i<n;i++){
        double a=y[i-1],b=y[i],c=y[i+1],z=x[i];
        g[0][0]+=a*a;g[0][1]+=a*b;g[0][2]+=a*c;g[0][3]+=a*z;
        g[1][1]+=b*b;g[1][2]+=b*c;g[1][3]+=b*z;
        g[2][2]+=c*c;g[2][3]+=c*z;
    }
    double eps=1e-8*(1+g[0][0]+g[1][1]+g[2][2]);
    for(int i=0;i<3;i++){
        g[i][i]+=eps;
        for(int j=0;j<i;j++)g[i][j]=g[j][i];
    }
    for(int k=0;k<3;k++){
        const double a=g[k][k];
        if(!(a>0))return {};
        for(int j=k;j<4;j++)g[k][j]/=a;
        for(int i=0;i<3;i++)if(i!=k){
            const double v=g[i][k];
            for(int j=k;j<4;j++)g[i][j]-=v*g[k][j];
        }
    }
    return {d,2,{ganancia(g[0][3]),ganancia(g[1][3]),ganancia(g[2][3])}};
}


// Ajuste conjunto de dos apariciones. Ningún audio externo forma parte del formato.
inline Referencia doble(const I* x,int n,int d,int otro){
#if defined(__clang__)
#endif
    const I* y=x-d;
    const I* z=x-otro;
    double yy=0,zz=0,yz=0,xy=0,xz=0;
    for(int i=0;i<n;i++){
        double a=y[i],b=z[i],v=x[i];
        yy+=a*a;zz+=b*b;yz+=a*b;xy+=v*a;xz+=v*b;
    }
    double det=yy*zz-yz*yz;
    if(!(det>1.e-8*yy*zz))return {};
    return {d,3,{ganancia((zz*xy-yz*xz)/det),ganancia((yy*xz-yz*xy)/det),0},otro};
}

struct Opcion {
    int d=0;
    float valor=0,ganancia=0;
};
struct Nodo {
    float xx=0;
    Opcion opt[2]{};
    Referencia ref{},unica{};
    double saldo=0;
    bool dividir=false;
    void ofrecer(int d,float xy,float yy){
        if(yy<=0||xx<=0)return;
        double a=double(xy)*xy;
        if(a<=std::max(.004f*xx,opt[1].valor)*double(yy))return;
        Opcion z{d,float(a/yy),xy/yy};
        if(z.valor>opt[0].valor){
            if(d!=opt[0].d)opt[1]=opt[0];
            opt[0]=z;
        }else if(d!=opt[0].d)opt[1]=z;
    }
    void elegir(const I* x,int n,bool usar_dos){
        if(!opt[0].d || double(opt[0].valor)*n<xx*8.)return;
        I temp[bloque];
        double base=costo(x,n);
        auto probar=[&](Referencia a){
            if(!a.tipo)return;
            aplicar<false>(a,x,temp,n);
            double extra=(a.tipo==1?29:a.tipo==2?56:57)+(a.d>65535?6:0);
            if(a.otro>65535)extra+=6;
            double valor=base-costo(temp,n)-extra;
            if(valor>saldo){ref=a;saldo=valor;}
        };
        for(const auto& o:opt){
            if(!o.d||o.valor<.6f*opt[0].valor)continue;
            probar({o.d,1,{ganancia(o.ganancia),0,0}});
            if(o.valor>.025f*xx)probar(triple(x,n,o.d));
        }
        unica=ref;
        if(usar_dos && opt[1].d && opt[1].valor*double(n)>xx*12.)
            probar(doble(x,n,opt[0].d,opt[1].d));
    }
};
struct Memoria {
    std::array<int,16> recientes{};
    void guardar(int d){
        if(!d)return;
        int i=0;
        while(i<int(recientes.size())-1&&recientes[i]!=d)i++;
        for(;i>0;i--)recientes[i]=recientes[i-1];
        recientes[0]=d;
    }
};

struct Arbol {
    Nodo nodos[hojas*2]{};
    const I* x;
    const float* a;
    int pos,n;
    Arbol(const I* x,const float* a,int p,int n):x(x),a(a),pos(p),n(n){
#if defined(__clang__)
#endif
        for(int j=0;j<n;j+=minimo){
            float xx=0;
            for(int i=j;i<std::min(n,j+minimo);i++)xx+=a[i]*a[i];
            nodos[hojas+j/minimo].xx=xx;
        }
        for(int i=hojas-1;i>0;i--)nodos[i].xx=nodos[2*i].xx+nodos[2*i+1].xx;
    }
    void evaluar(int d){
#if defined(__clang__)
#endif
        if(d<2 || d>=pos+n)return;
        float xy[2*hojas]{},yy[2*hojas]{};
        for(int j=0;j<n;j+=minimo){
            if(d>=pos+j)continue;
            const float* b=a+j-d;
            float u=0,v=0;
            for(int i=0;i<std::min(minimo,n-j);i++){u+=a[j+i]*b[i];v+=b[i]*b[i];}
            int k=hojas+j/minimo;
            xy[k]=u;yy[k]=v;
            nodos[k].ofrecer(d,u,v);
        }
        for(int k=hojas-1;k>0;k--){
            xy[k]=xy[2*k]+xy[2*k+1];
            yy[k]=yy[2*k]+yy[2*k+1];
            if(d<pos)nodos[k].ofrecer(d,xy[k],yy[k]);
        }
    }
    double elegir(int k,int j,int largo,bool dos){
        if(j>=n)return 0;
        Nodo& v=nodos[k];
        v.elegir(x+j,std::min(n-j,largo),dos);
        if(largo>minimo){
            double hijos=elegir(2*k,j,largo/2,dos)+elegir(2*k+1,j+largo/2,largo/2,dos);
            if(hijos>v.saldo+3){v.dividir=true;v.saldo=hijos-3;}
        }
        return v.saldo;
    }
    void escribir(int k,int j,int largo,I* y,Bytes& meta,Memoria& memoria,bool congelar)const{
        if(j>=n)return;
        if(nodos[k].dividir){
            escribir(2*k,j,largo/2,y,meta,memoria,congelar);
            escribir(2*k+1,j+largo/2,largo/2,y,meta,memoria,congelar);
        }else{
            // En el control de una referencia se congela la segmentación
            // del modelo de dos. También se conserva el historial de candidatos.
            const auto& ref=congelar?nodos[k].unica:nodos[k].ref;
            aplicar<false>(ref,x+j,y+j,std::min(n-j,largo));
            memoria.guardar(nodos[k].ref.otro);
            memoria.guardar(nodos[k].ref.d);
            ref.guardar(meta,largo/minimo);
        }
    }
};

inline void codificar_canal(const I* x,I* y,int n,Bytes& meta,int distancia,int cantidad){
    // La normalización impide que un golpe fuerte esconda patrones suaves.
    std::vector<float> a(n),z(n);
    for(int j=0;j<n;j+=128){
        int m=std::min(128,n-j);
        double e=0;
        for(int i=j;i<j+m;i++){a[i]=float(x[i]);e+=double(a[i])*a[i];}
        float t=float(1/std::sqrt(1.+e/m));
        for(int i=j;i<j+m;i++)z[i]=a[i]*t;
    }
    Correlacion corta(13),media(17),larga(20);
    Anclas anclas;
    Memoria memoria;
    std::vector<int> candidatos;
    for(int pos=0;pos<n;pos+=bloque){
        int m=std::min(bloque,n-pos);
        candidatos.clear();
        for(int d:memoria.recientes){
            if(!d)break;
            candidatos.push_back(d);
            candidatos.push_back(d-1);
            candidatos.push_back(d+1);
        }
        for(auto* t:{&corta,&media,&larga}){
            int k=t->longitud();
            if(k/2<distancia)continue;
            if(pos%k==0)t->detectar(z.data()+pos,std::min(k,n-pos),std::max(distancia,k/64),20);
            candidatos.insert(candidatos.end(),t->retardos.begin(),t->retardos.end());
        }
        anclas.buscar(x+pos,pos,m,candidatos);
        std::sort(candidatos.begin(),candidatos.end());
        auto end=std::unique(candidatos.begin(),candidatos.end());
        Arbol arbol(x+pos,a.data()+pos,pos,m);
        for(auto it=candidatos.begin();it!=end;++it)if(*it>=distancia)arbol.evaluar(*it);
        arbol.elegir(1,0,bloque,cantidad!=1);
        arbol.escribir(1,0,bloque,y+pos,meta,memoria,cantidad==0);
    }
}

inline Pcm codificar(const Pcm& r,Bytes& meta,int distancia,int cantidad){
    int n=int(r.size()/2);
    Pcm salida(2*n),a(n),b(n);
    for(int c=0;c<2;c++){
        for(int i=0;i<n;i++)a[i]=r[2*i+c];
        codificar_canal(a.data(),b.data(),n,meta,distancia,cantidad);
        for(int i=0;i<n;i++)salida[2*i+c]=b[i];
    }
    return salida;
}

inline void recuperar(Pcm& r,const Bytes& meta,FILE* informe=nullptr){
    if(meta.empty())return;
    int n=int(r.size()/2);
    Pcm a(n);
    Lector datos(meta);
    for(int c=0;c<2;c++){
        for(int j=0;j<n;){
            Referencia ref;
            int largo=ref.leer(datos,j)*minimo;
            exigir(j%largo==0,"Partición de ecos inválida");
            int m=std::min(largo,n-j);
            if(informe&&ref.tipo)std::fprintf(informe,"%d,%d,%d,%d,%d,%d,%d,%d,%d\n",
                c,j,m,ref.d,ref.ancho(),ref.q[0],ref.q[1],ref.q[2],ref.otro);
            for(int i=j;i<j+m;i++)a[i]=r[2*i+c];
            aplicar<true>(ref,a.data()+j,a.data()+j,m);
            j+=m;
        }
        for(int i=0;i<n;i++)r[2*i+c]=a[i];
    }
    exigir(!datos.queda(),"Referencias sobrantes");
}
}
