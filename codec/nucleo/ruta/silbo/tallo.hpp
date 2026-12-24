// Tallo. Parejas de cocientes con escala estable de 16 a 1024 muestras.
// El campo de la primera escala identifica el flujo sin cambiar el número
// de estados ni la disposición de las columnas largas de parejas.
#pragma once
#include "lectura.hpp"

namespace petal::ruta::silbo::tallo {
using namespace onda;
namespace pp=onda::pares;
inline constexpr U marca=0x54414c00u; // TAL y una escala de 8 bits
inline constexpr int maximo=1024;
inline bool propio(U cabecera){return (cabecera&0xffffff00u)==marca;}
inline const ans::SizedTab<7>& largos(){
    static const ans::SizedTab<7> tabla=[](){
        ans::SizedTab<7> t;
        constexpr W pesos[7]={160,260,470,520,290,200,148};
        t.init(pesos,7,true);return t;
    }();
    return tabla;
}
struct Original {
    static constexpr U identificador=marca;
    static auto& tabla(B code){return pp::dictionary().t[pp::index(code)];}
    static U bits(B code){return pp::bits(code);}
    static auto& longitudes(){return largos();}
    static auto& delta(){return ans::tables().header;}
};

inline void empaquetar(const U* z,U* p,U k,int n){
    if(n==128){
#if defined(PETAL_TALLO_ESCALAR)
        // La posición de la columna determina los 32 residuos sucesivos.
        for(U c=0;c<4;c++){
            D v=0;U bits=0,j=0;
            for(U i=0;i<32;i++){
                v|=D(z[4*i+c]&((1u<<k)-1))<<bits;
                bits+=k;
                if(bits>=32){p[4*j+c]=U(v);++j;bits-=32;v>>=32;}
            }
        }
#else
        columnas::pack[k](z,reinterpret_cast<B*>(p));
#endif
        return;
    }
    D v=0;U bits=0;
    for(int i=0;i<n;i++){
        v|=D(z[i]&((1u<<k)-1))<<bits;
        bits+=k;
        if(bits>=32){*p++=U(v);bits-=32;v>>=32;}
    }
    if(bits)*p=U(v);
}
inline void combinar(const U* p,const U* z,I* dst,U k,int n){
    if(n==128){
#if defined(PETAL_TALLO_ESCALAR)
        for(U c=0;c<4;c++){
            D v=0;U bits=0,j=0;
            for(U i=0;i<32;i++){
                if(bits<k){v|=D(p[4*j+c])<<bits;++j;bits+=32;}
                dst[4*i+c]=undo((z[4*i+c]<<k)|(U(v)&((1u<<k)-1)));
                bits-=k;v>>=k;
            }
        }
#else
        columnas::unpack[k](reinterpret_cast<const B*>(p),z,dst);
#endif
        return;
    }
    D v=0;U bits=0;
    for(int i=0;i<n;i++){
        if(bits<k){v|=D(*p++)<<bits;bits+=32;}
        dst[i]=undo((z[i]<<k)|(U(v)&((1u<<k)-1)));
        bits-=k;v>>=k;
    }
    check(!v,"Relleno de columnas de Tallo no nulo");
}

template<class C>
inline void guardar(D* estado,U*& p,const U* z,int n,B code){
    const auto& t=C::tabla(code);
    U k=C::bits(code),r=k<10?k:0,mask=(1u<<r)-1;
    int m=std::min(128,n);
    for(int j=n-m;j>=0;j-=m){
        alignas(64) U hi[64],lo[64];
        U maximo_z=0;
        for(int i=0;i<m/2;i++){
            U a=z[j+2*i],b=z[j+2*i+1];
            maximo_z|=a|b;
            hi[i]=(a>>k)|((b>>k)<<4);
            lo[i]=(a&mask)|((b&mask)<<r);
        }
        if((maximo_z>>(k+4))==0){
            for(int i=m/2-4;i>=0;i-=4){
                pp::insert(estado[3],p,t,hi[i+3],2*r,lo[i+3]);
                pp::insert(estado[2],p,t,hi[i+2],2*r,lo[i+2]);
                pp::insert(estado[1],p,t,hi[i+1],2*r,lo[i+1]);
                pp::insert(estado[0],p,t,hi[i],2*r,lo[i]);
            }
        }else for(int i=j+m-8;i>=j;i-=8){
            pp::push(estado[3],p,t,z[i+6],z[i+7],k,r,mask);
            pp::push(estado[2],p,t,z[i+4],z[i+5],k,r,mask);
            pp::push(estado[1],p,t,z[i+2],z[i+3],k,r,mask);
            pp::push(estado[0],p,t,z[i],z[i+1],k,r,mask);
        }
        if(k>=10){
            p-=(m*k+31)/32;
            empaquetar(z+j,p,k,m);
        }
    }
}
inline U leer_corto(D* estado,const U* p,U* z,const pp::Table& t,U r,int n){
    U desplazamiento=0,mascara=(1u<<r)-1;
    for(int i=0;i<n;i+=8){
        pp::pull(estado[0],p,desplazamiento,t,r,mascara,z+i);
        pp::pull(estado[1],p,desplazamiento,t,r,mascara,z+i+2);
        pp::pull(estado[2],p,desplazamiento,t,r,mascara,z+i+4);
        pp::pull(estado[3],p,desplazamiento,t,r,mascara,z+i+6);
    }
    return desplazamiento;
}
template<class C>
inline void recuperar(D* estado,const U*& p,const U* fin,I* dst,int n,B code){
    const auto& t=C::tabla(code);
    U k=C::bits(code),r=k<10?k:0;
    int m=std::min(128,n);
    for(int j=0;j<n;j+=m){
        const U* bajos=p;
        if(k>=10){
            U palabras=(m*k+31)/32;
            check(fin-p>=palabras,"Columnas incompletas en Tallo");
            p+=palabras;
        }
        alignas(64) U z[128];
        auto leer=[&](const U* datos){
            return m==128?anchos::extraer<2>(estado,datos,t,r,z):leer_corto(estado,datos,z,t,r,m);
        };
        if(fin-p>=m)p+=leer(p);
        else{
            U relleno[128]{};
            std::memcpy(relleno,p,4*(fin-p));
            U usados=leer(relleno);
            check(usados<=fin-p,"Parejas incompletas en Tallo");
            p+=usados;
        }
        if(k>=10)combinar(bajos,z,dst+j,k,m);
        else for(int i=0;i<m;i++)dst[j+i]=undo(z[i]);
    }
}
template<class Tabla>
inline U siguiente(D& estado,const U*& p,const U* fin,const Tabla& t){
    if(p<fin)return ans::pop(estado,p,t,0);
    const U cero=0;
    const U* vacio=&cero;
    U c=ans::pop(estado,vacio,t,0);
    check(vacio==&cero,"Fin prematuro de la cabecera de Tallo");
    return c;
}
template<class C=Original>
inline void leer(const U* p,const U* fin,I* dst,int n){
    check(n>=0 && fin-p>=9+(n&15) && (*p&0xffffff00u)==C::identificador,
          "Cabecera de Tallo incorrecta");
    int cola=n&15;
    if(cola){fin-=cola;n-=cola;std::memcpy(dst+n,fin,4*cola);}
    B code=B(*p++);
    check(n || !code,"Escala de Tallo sin muestras");
    D estado[4];
    std::memcpy(estado,p,32);p+=8;
    for(auto x:estado)check(x>=pp::L0 && x<(D(1)<<63),"Estado de Tallo inválido");
    const auto& t=C::longitudes();
    const auto& cab=C::delta();
    for(int j=0;j<n;){
        U h=siguiente(estado[0],p,fin,t);
        check(h<=6,"Largo de Tallo inválido");
        int m=16<<h;
        check(m<=n-j,"Bloque de Tallo mayor que el espacio disponible");
        if(code==126)std::fill_n(dst+j,m,0);
        else if(code==127){
            check(fin-p>=m,"Muestras literales de Tallo incompletas");
            std::memcpy(dst+j,p,4*m);p+=m;
        }else{
            check((code&127)<=100,"Escala de Tallo inválida");
            recuperar<C>(estado,p,fin,dst+j,m,code);
        }
        j+=m;
        if(j<n)code=B(code+siguiente(estado[0],p,fin,cab));
    }
    for(auto x:estado)check(x==pp::L0,"Estado final de Tallo incorrecto");
    check(p==fin,"Datos sobrantes en Tallo");
}
}
