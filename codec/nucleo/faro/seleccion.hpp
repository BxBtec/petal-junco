// PETAL · Faro. Unas pocas ventanas de la propia canción permiten
// elegir el filtro a partir de bytes reales. Las pruebas se descartan.
// El lector sólo recibe los metadatos normales de la opción elegida.
#pragma once
#include "../onda/modos.hpp"
#include <array>
namespace onda::faro {
inline Options preparar(const Options& base,int id){
    Options op=base;
    auto pesos=[&](const char* clave){
        op=policy(clave);op.stride=base.stride;
    };
    auto parejas=[&]{op.columns=6;op.duration=0;op.tallo=true;};
    switch(id){
        case 0:break;
        case 1:op.taps=32;op.order=32;op.cross=3;break;
        case 2:op.taps=32;op.order=32;op.cross=3;op.temporal=2;break;
        case 3:pesos("orbita6");break;
        case 4:pesos("ramas16");break;
        case 5:op.taps=32;op.order=24;op.cross=3;op.temporal=2;op.duration=2;break;
        case 6:op.temporal=2;op.cross=3;op.duration=2;break;
        case 7:op.basis=3;break;
        case 8:op.taps=32;op.temporal=2;op.causal=0;op.order=32;op.cross=4;op.duration=2;break;
        case 9:parejas();break;
        case 10:op.taps=32;op.order=32;op.cross=3;op.temporal=2;parejas();break;
        case 11:op.order=16;op.cross=0;op.causal=5;op.taps=104;parejas();break;
        case 12:op.order=16;op.cross=0;op.causal=4;op.taps=104;parejas();break;
        case 13:op.taps=32;op.order=24;op.cross=2;op.temporal=2;op.causal=5;parejas();break;
        case 14:op.order=32;op.cross=3;op.temporal=2;op.duration=3;op.estimation=0;break;
        case 15:op.taps=32;op.order=48;op.cross=3;op.estimation=0;break;
        case 16:op.taps=32;break;
        case 17:op.taps=32;parejas();break;
        case 18:op.taps=32;op.order=24;op.cross=3;break;
        case 19:op.taps=32;op.order=24;op.cross=3;parejas();break;
        case 20:op.taps=32;op.causal=4;break;
        case 21:op.taps=32;op.causal=4;op.order=16;op.cross=0;parejas();break;
        case 22:op.taps=32;op.causal=0;op.cross=0;parejas();break;
        case 23:op.taps=32;op.temporal=1;parejas();break;
        case 24:op.taps=32;op.temporal=1;break;
        case 25:op.taps=32;op.cross=3;op.estimation=0;break;
        case 26:op.taps=32;op.duration=2;break;
        case 27:op.taps=32;op.duration=3;break;
        case 28:op.taps=32;op.order=24;op.cross=3;op.basis=3;break;
        case 29:op.taps=32;op.order=24;op.cross=3;op.causal=5;parejas();break;
        case 30:pesos("parif");break;
        case 31:pesos("parib");break;
        default:throw std::runtime_error("Opción de Faro inválida");
    }
    return op;
}

// En un pasaje de banda estrecha y canales opuestos el canal de
// diferencia puede contener casi toda la señal. Vale la pena dedicar
// más coeficientes al predictor estéreo de ese pasaje.
inline bool opuestos(const I* x,U n){
    if(n<2048)return false;
    double a=0,b=0,cruce=0;
    U paso=std::max(1u,n/8192);
    for(U i=2;i<n;i+=paso){
        auto p=x+2*i;
        cruce+=double(p[0])*p[1];
        for(int c=0;c<2;c++){
            double u=double(p[c])-p[c-2],v=u-double(p[c-2])+p[c-4];
            a+=u*u;b+=v*v;
        }
    }
    return cruce<0 && b<.25*a;
}
// En la pasada de indexación se evalúan los canales opuestos o se
// conservan sólo los tres fragmentos que comparará el selector.
struct Muestra {
    static constexpr U ancho=32768;
    U indice=2;
    double a=0,b=0,cruce=0,cruceD=0;
    std::unique_ptr<I[]> clips;
    void iniciar(int id,U n){
        check(n>=2097152,"Pista demasiado corta para la muestra de Faro");
        if(id>=17 && id<=26)clips.reset(new I[2*3*ancho]);
    }
    // A partir del segundo grupo, x incluye los dos pares anteriores.
    void sumar(const I* x,U pos,U fin,U n){
        if(clips){
            for(U j=0;j<3;j++){
                U i=U((D(n-ancho)*(2*j+1))/6),inicio=std::max(i,pos),tope=std::min(i+ancho,fin);
                if(tope>inicio)std::copy_n(x+2*(inicio-pos),2*(tope-inicio),clips.get()+2*(j*ancho+inicio-i));
            }
            return;
        }
        U paso=std::max(1u,n/8192);
        for(;indice<fin;indice+=paso){
            auto p=x+2*(indice-pos);
            cruce+=double(p[0])*p[1];
            cruceD+=(double(p[0])-p[-2])*(double(p[1])-p[-1]);
            for(int c=0;c<2;c++){
                double u=double(p[c])-p[c-2],v=u-double(p[c-2])+p[c-4];
                a+=u*u;b+=v*v;
            }
        }
    }
    bool opuestos()const{return cruce<0 && b<.25*a;}
};
// La segunda diferencia da mayor peso a la banda alta. Si su
// energía es pequeña frente a la de la primera, se puede justificar
// un predictor más largo. Las diferencias en contrafase requieren
// además cuidar el canal lateral. El lector no aplica esta regla.
inline Options armonia(const Options& base,const Muestra& m){
    bool suave=m.b<.5*m.a, lateral=m.cruceD<0;
    int k=base.faro-48;
    bool largo=suave || lateral, columnas=k==2 && suave && !lateral;
    if(k==3)largo=suave || lateral || 2*m.cruceD>.6*m.a;
    if(k==4 || k==5){
        largo=true;
        columnas=!lateral && m.b>=(k==4?.5:.75)*m.a;
    }
    if(!largo)return preparar(base,12);
    if(columnas)return preparar(base,19);
    auto op=preparar(base,m.opuestos()?30:18);
    op.precio_causal=op.precio_silbo=op.umbral_silbo=0;
    return op;
}
inline Options elegir(const Wave& s,const Options& base,const Muestra* parcial=nullptr){
    int id=base.faro;
    if(id>=49 && id<=54){
        if(parcial)return armonia(base,*parcial);
        Muestra m;
        if(s.n>=2048)m.sumar(s.x.get(),0,s.n,s.n);
        return armonia(base,m);
    }
    if(id<=16)return preparar(base,id-1);
    if(id>=27 && id<=42)return preparar(base,id-11);
    if(id>=43 && id<=48){
        static constexpr int pista[]={16,17,18,19,23,29};
        bool opuesto=parcial?parcial->opuestos():opuestos(s.x.get(),s.n);
        return preparar(base,opuesto?30:pista[id-43]);
    }
    using Plan=std::array<int,4>;
    constexpr std::array<Plan,10> planes{{
        {0,3,-1,-1},{0,2,-1,-1},{0,5,-1,-1},{0,3,7,-1},
        {0,3,4,7},{0,2,6,8},{9,10,-1,-1},{11,12,13,-1},
        {0,3,8,14},{11,12,9,10}
    }};
    check(id<=16+int(planes.size()),"Plan de Faro inválido");
    auto opciones=planes[id-17];
    if(s.n<65536)return preparar(base,opciones[0]);
    auto t=std::make_unique<Job>();
    int mejor=opciones[0];
    D bajo=~D{};
    for(int k:opciones){
        if(k<0)break;
        auto p=preparar(base,k);
        D total=0;
        int muestras=s.n<1048576?1:3;
        U ancho=s.n<2097152?16384:32768;
        for(int j=0;j<muestras;j++){
            U i=U((D(s.n-ancho)*(2*j+1))/(2*muestras));
            auto fragmento=parcial?parcial->clips.get()+2*j*ancho:s.x.get()+2*i;
            t->compress(fragmento,ancho,p);
            total+=t->bytes();
        }
        if(total<bajo){bajo=total;mejor=k;}
    }
    if(std::getenv("PETAL_FARO"))
        std::fprintf(stderr,"%d,%d,%llu\n",id,mejor,static_cast<unsigned long long>(bajo));
    return preparar(base,mejor);
}
}
