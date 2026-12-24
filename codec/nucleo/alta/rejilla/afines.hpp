// PETAL. Detección de niveles con ganancias sucesivas, una corrección de
// continua distinta por canal y una máscara periódica aprendida del audio.
#pragma once
#include "../ganancias.hpp"
#include <cfenv>
#include <stdexcept>
#ifdef __clang__
#pragma clang fp contract(off)
#endif

namespace petal::afines {
using niveles::B;
using niveles::Bytes;
using niveles::I;
using niveles::U;
using niveles::bits;
using niveles::real;
using niveles::tomar;
using niveles::poner;
using niveles::variable;

struct Modelo {
    float g=1,h=1,k=1;
    float fase[2]{};
    int periodo=1;
    std::array<B,256> usa{1};
    double producto()const{return double(g)*h*k;}
    bool valido()const{
        return g>=1.f&&g<=32.f&&h>=.5f&&h<=1.f&&k>=1.f&&k<=8.f&&
               producto()>=1.1&&producto()<=32.&&fase[0]>=-1&&fase[0]<=1&&
               fase[1]>=-1&&fase[1]<=1&&periodo>0&&periodo<=256;
    }
    I sintetizar(I u,float p)const{
        float v=std::trunc((float(u)+p)*g);
        float w=std::trunc(v*h);
        return I(std::trunc(w*k));
    }
    I quitar(I x)const{
        double d=x>0?.5:x<0?-.5:0.;
        return I(std::nearbyint((double(x)+d)/k));
    }
    double centro(I v)const{
        double d=v>0?.5:v<0?-.5:0.;
        return ((v+d)/h+d)/g;
    }
    I indice(I x,float p)const{
        I u=I(std::nearbyint(centro(quitar(x))-p));
        I error=x-sintetizar(u,p);
        if(error){
            I t=u+(error>0?1:-1);
            if(std::abs(x-sintetizar(t,p))<std::abs(error))u=t;
        }
        return u;
    }
    int resto(int u)const{
        int r=u%periodo;
        return r<0?r+periodo:r;
    }
};

namespace ajuste {
using Muestra=std::vector<I>;
constexpr int puntos=65536;
inline Muestra muestra(const I* x,int n){
    Muestra a;
    a.reserve(puntos);
    for(int j=0;j<puntos;j++){
        int i=int((int64_t(j)*n+n/2)/puntos);
        if(x[i*2])a.push_back(x[2*i]);
    }
    return a;
}

inline std::vector<double> frecuencias(const I* x,int n,const Modelo& modelo){
    // El truncado desplaza en sentido opuesto los valores de cada signo.
    // Una fase previa desconocida puede invertir los picos al tomar módulos,
    // así que en la segunda búsqueda sólo se usa un semieje.
    int paso=std::max(1,n/(1<<21));
    int m=(n+paso-1)/paso;
    Muestra a(2*m);
    for(int i=0;i<m;i++){
        I v=modelo.quitar(x[2*i*paso]);
        a[2*i]=modelo.k==1 ? std::abs(v) : std::max(0,v);
    }
    auto f=niveles::picos(a.data(),m);
    if(f.empty())return {};
    auto sub=muestra(a.data(),m);
    for(auto& t:f)t=niveles::precisar(sub,t);
    return f;
}

inline bool ultima(const Muestra& a,const std::vector<double>& f,Modelo& m){
    double mejor=0;
    for(double pico:f)for(double p:{pico,1.-pico}){
        if(p<.125||p>.99)continue;
        for(int i=-3;i<=3;i++){
            Modelo t;
            t.k=real(bits(float(1./p))+i);
            int e=0,n=0;
            for(size_t j=0;j<a.size();j+=8){
                auto v=t.quitar(a[j]);
                e+=I(std::trunc(v*t.k))!=a[j];
                n++;
                if(e>96)break;
            }
            if(n==0||e>.01*n)continue;
            double costo=fijo::log2(t.k)-double(e)*12/n;
            if(costo>mejor){mejor=costo;m=t;}
        }
    }
    return mejor>.02;
}

inline double desplazamiento(const Muestra& a,const Modelo& m){
    constexpr double vuelta=6.2831853071795864769;
    double u=0,v=0;
    for(size_t i=0;i<a.size();i+=8){
        double phi=m.centro(m.quitar(a[i]))*vuelta;
        u+=fijo::cos(phi);v+=fijo::sin(phi);
    }
    return std::atan2(v,u)/vuelta;
}

inline int errores(const Muestra& a,const Modelo& m,float p,int tope,int salto=8){
    int e=0;
    for(size_t i=0;i<a.size();i+=salto){
        I u=m.indice(a[i],p);
        e+=m.sintetizar(u,p)!=a[i];
        if(e>tope)break;
    }
    return e;
}

inline bool anteriores(const Muestra& a,const std::vector<double>& f,Modelo& m){
    // Si q es la frecuencia inversa del producto g*h y p una imagen
    // espectral que se separa de q por 1/h - 1, se recuperan g y h.
    const int tope=int(a.size()/8)*6/100;
    double mejor=.01;
    Modelo opt;
    for(double pico:f)for(double q:{pico,1.-pico}){
        if(q<1./32 || q>.67)continue;
        for(double vecino:f)for(double p:{vecino,1.-vecino}){
            if(p>=q-.005)continue;
            double inversa=1.+q-p;
            Modelo t=m;
            t.h=float(1./inversa);
            t.g=float(inversa/q);
            if(!t.valido())continue;
            float fase=float(desplazamiento(a,t));
            U g=bits(t.g),h=bits(t.h);
            for(int i=-3;i<=3;i++)for(int j=-3;j<=3;j++){
                t.g=real(g+i);t.h=real(h+j);
                int e=errores(a,t,fase,tope);
                if(e>tope)continue;
                // Dos frecuencias reflejadas pueden producir el mismo número
                // de aciertos. Preferir la que reduce más el rango de índices.
                double ahorro=fijo::log2(t.producto())-96.*e/a.size();
                if(ahorro>mejor){mejor=ahorro;opt=t;}
            }
        }
    }
    if(opt.k==1)return false;
    m=opt;
    return true;
}

inline float refinar(const Muestra& a,const Modelo& m){
    // El valor reconstruido de cada índice es monótono en el desplazamiento.
    // Cerca de cero, la precisión de binary32 restringe mejor los extremos.
    double aproximada=desplazamiento(a,m);
    double bajo=aproximada-.1,alto=aproximada+.1;
    int mejor=int(a.size());
    float opt=float(aproximada);
    for(int j=0;j<24;j++){
        float p=float((bajo+alto)*.5);
        int menos=0,mas=0;
        for(I v:a){
            I u=m.indice(v,p);
            I d=v-m.sintetizar(u,p);
            menos+=d>0;mas+=d<0;
        }
        if(menos+mas<mejor){mejor=menos+mas;opt=p;}
        if(!mas&&!menos)break;
        if(menos>mas)bajo=p;
        else alto=p;
    }
    return opt;
}

inline void periodicidad(const Muestra& a,Modelo& m){
    // Elegir el período que ahorra más bits estimados, incluyendo el costo
    // de almacenar la máscara y de corregir los valores fuera de ella.
    double mejor=.01;
    for(int p=2;p<=256;p++){
        int hist[256]{};
        for(int v:a){
            int r=v%p;
            hist[r<0?r+p:r]++;
        }
        int k=0,e=0;
        for(int j=0;j<p;j++){
            if(hist[j]*5*p>int(a.size()))k++;
            else e+=hist[j];
        }
        if(!k||k==p)continue;
        double costo=fijo::log2(double(p)/k)-(e*8.+p)/a.size();
        if(costo>mejor){
            mejor=costo;
            m.periodo=p;
            for(int j=0;j<p;j++)m.usa[j]=B(hist[j]*5*p>int(a.size()));
        }
    }
}

inline bool detectar(const I* x,int n,Modelo& m){
    if(!x||n<262144||n>500000000||std::fegetround()!=FE_TONEAREST)return false;
    Muestra a=muestra(x,n);
    if(a.size()<puntos/4)return false;
    if(!ultima(a,frecuencias(x,n,m),m))return false;
    if(!anteriores(a,frecuencias(x,n,m),m))return false;
    Muestra u;
    for(int c=0;c<2;c++){
        if(c)a=muestra(x+1,n);
        if(a.size()<puntos/4)return false;
        // Refinar con los niveles pequeños distintos, incluidos los poco
        // frecuentes. Una presencia vale un voto, independientemente del volumen.
        constexpr int radio=65536;
        Bytes vistos(2*radio);
        Muestra borde;
        for(int i=0;i<n;i++){
            I v=x[2*i+c];
            if(v&&U(v+radio)<2*radio&&!vistos[v+radio]){
                vistos[v+radio]=1;
                borde.push_back(v);
            }
        }
        m.fase[c]=refinar(borde.size()>=2048?borde:a,m);
        if(errores(a,m,m.fase[c],int(a.size()/100),1)>int(a.size()/100))return false;
        for(int v:a)u.push_back(m.indice(v,m.fase[c]));
    }
    periodicidad(u,m);
    return m.valido();
}
} // namespace ajuste
} // namespace petal::afines

namespace petal::afines {
constexpr U firma=0x31304150; // PA01
inline bool compactar(I* x,int n,Bytes& meta){
    meta.clear();
    Modelo m;
    if(!ajuste::detectar(x,n,m))return false;
    Bytes b;
    poner(b,firma);poner(b,U(n));
    for(float f:{m.g,m.h,m.k,m.fase[0],m.fase[1]})poner(b,bits(f));
    poner(b,U(m.periodo));
    b.insert(b.end(),m.usa.begin(),m.usa.begin()+m.periodo);
    std::vector<I> y(2*n);
    for(int c=0;c<2;c++){
        I limite=1;
        for(int i=c;i<2*n;i+=2){
            I v=m.indice(x[i],m.fase[c]);
            limite=std::max(limite,std::abs(v));y[i]=v;
        }
        if(limite>8388608)return false;
        // A la máscara periódica se le agregan los niveles excepcionales.
        // Se paga una sola vez por nivel, aunque aparezca en muchas muestras.
        std::vector<I> rango(2*limite+1);
        for(int i=c;i<2*n;i+=2)rango[y[i]+limite]=1;
        poner(b,U(limite));
        Bytes extras;
        int r=0,cero=0,anterior=-1;
        int j=m.resto(-limite);
        for(int i=0;i<=2*limite;i++){
            if(i==limite)cero=r;
            if(!m.usa[j]&&rango[i]){
                variable(extras,U(i-anterior-1));anterior=i;
            }
            if(m.usa[j]||rango[i])rango[i]=r++;
            if(++j==m.periodo)j=0;
        }
        poner(b,U(extras.size()));
        b.insert(b.end(),extras.begin(),extras.end());
        Bytes error;
        anterior=-1;
        for(int i=c;i<2*n;i+=2){
            I u=y[i];
            I e=x[i]-m.sintetizar(u,m.fase[c]);
            if(e){
                if(std::abs(e)>1024)return false;
                variable(error,U(i/2-anterior-1));
                variable(error,U(2*std::abs(e)-(e<0)));
                anterior=i/2;
            }
            y[i]=rango[u+limite]-cero;
        }
        poner(b,U(error.size()));
        b.insert(b.end(),error.begin(),error.end());
    }
    if(b.size()>size_t(n)/4)return false;
    poner(b,U(crc32(0,b.data(),uInt(b.size()))));
    std::copy(y.begin(),y.end(),x);
    meta.swap(b);
    return true;
}

class Lector {
    struct Error {int par; I delta;};
    struct Canal {
        std::vector<I> lut;
        std::vector<Error> errores;
        U cero=0;
    };
    Canal canal[2];
    int total=0,pos=0;
    static bool var(const B*& p,const B* fin,U& valor){
        valor=0;
        for(int i=0;i<=28;i+=7){
            if(p==fin)return false;
            U a=*p++;
            if(i==28&&a>=16)return false;
            valor|=(a&127)<<i;
            if(a<128)return true;
        }
        return false;
    }
    bool leer_canal(Canal& c,int lado,const Modelo& m,const B*& p,const B* fin,int n){
        if(fin-p<8)return false;
        U limite=tomar(p),bytes=tomar(p+4);
        p+=8;
        if(!limite||limite>8388608||bytes>size_t(fin-p))return false;
        const B* final=p+bytes;
        int r=m.resto(-int(limite));
        U sig=UINT32_MAX;
        int cantidad=int(std::count(m.usa.begin(),m.usa.begin()+m.periodo,B(1)));
        c.lut.reserve((2*limite/m.periodo+1)*cantidad+std::min(bytes,2*limite));
        for(U i=0;i<=2*limite;i++){
            if(i==limite)c.cero=U(c.lut.size());
            if(sig==UINT32_MAX && p<final){
                U v=0;
                if(!var(p,final,v)||v>2*limite-i)return false;
                sig=i+v;
            }
            if(i==sig&&m.usa[r])return false;
            if(m.usa[r]||i==sig)c.lut.push_back(m.sintetizar(I(i)-I(limite),m.fase[lado]));
            if(i==sig)sig=UINT32_MAX;
            if(++r==m.periodo)r=0;
        }
        if(sig!=UINT32_MAX||p!=final||fin-p<4)return false;
        bytes=tomar(p);p+=4;
        if(bytes>size_t(fin-p))return false;
        final=p+bytes;
        U par=0;
        while(p<final){
            U d=0,e=0;
            if(!var(p,final,d)||d>=U(n)-par||!var(p,final,e)||!e||e>2048)return false;
            par+=d;
            c.errores.push_back({int(par),(e&1)?-I((e+1)/2):I(e/2)});
            par++;
        }
        return true;
    }
public:
    bool iniciar(const B* p,size_t tam,int n){
        if(!p||total||n<=0||n>500000000||tam<=36||tam>size_t(n)/4+4||
           std::fegetround()!=FE_TONEAREST)return false;
        const B* fin=p+tam-4;
        if(tomar(p)!=firma||tomar(p+4)!=U(n)||tomar(fin)!=crc32(0,p,uInt(tam-4)))return false;
        Modelo m;
        m.g=real(tomar(p+8));m.h=real(tomar(p+12));m.k=real(tomar(p+16));
        m.fase[0]=real(tomar(p+20));m.fase[1]=real(tomar(p+24));
        m.periodo=I(tomar(p+28));p+=32;
        if(!m.valido()||fin-p<m.periodo)return false;
        int cantidad=0;
        for(int j=0;j<m.periodo;j++){
            if(*p>1)return false;
            cantidad+=*p;
            m.usa[j]=*p++;
        }
        if(!cantidad)return false;
        for(int c=0;c<2;c++){
            canal[c]=Canal{};
            if(!leer_canal(canal[c],c,m,p,fin,n))return false;
        }
        if(p!=fin)return false;
        total=n;
        return true;
    }
    // Los errores ya están ordenados por posición. Cada grupo consulta
    // únicamente los suyos y no modifica el cursor de los demás grupos.
    bool ventana(I* x,int offset,int n)const{
        if(!x||offset<0||n<=0||offset>total||n>total-offset)return false;
        for(int lado=0;lado<2;lado++){
            const auto& c=canal[lado];
            for(int i=lado;i<2*n;i+=2){
                U k=U(x[i])+c.cero;
                if(k>=c.lut.size())return false;
                x[i]=c.lut[k];
            }
            auto first=std::lower_bound(c.errores.begin(),c.errores.end(),offset,
                [](const Error& e,int p){return e.par<p;});
            for(auto it=first;it!=c.errores.end() && it->par<offset+n;++it)
                x[2*(it->par-offset)+lado]+=it->delta;
        }
        return true;
    }
    bool restaurar(I* x,int offset,int n){
        if(pos!=offset || !ventana(x,offset,n))return false;
        pos+=n;
        return true;
    }
};
inline bool restaurar(I* x,int n,const B* p,size_t tam){
    Lector lector;
    return lector.iniciar(p,tam,n)&&lector.restaurar(x,0,n);
}
}
