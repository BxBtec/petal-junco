// Segunda variante del código de parámetros LPC. El primer canal predice
// al segundo y la octava delimita el contexto temporal de cada canal.
#pragma once
#include "../../onda/bloque.hpp"

namespace petal::ruta::silbo::adyacente {
using namespace onda;
inline constexpr U marca=0x5632;
namespace datos {
#include "modelo6/adyacente.hpp"
static_assert(ans::P==11 && ans::L0==(D(1)<<31));
inline constexpr int cantidad=70;
struct Regla {D inv,limite;U extra;W factor;B desplazamiento,bits;};
template<class F>
inline void recorrer(F&& agregar){
    unsigned t=0,u=0,suma=0;
    for(auto simbolo:intervalos){
        U k=simbolo>>11,f=simbolo&2047;
        check(k<=7 && f && suma+f<=2048 && t<cantidad && !(u&((1u<<k)-1)) &&
              u+(1u<<k)<=256,"Tabla de parámetros inválida");
        agregar(t,u,suma,k,f);
        u+=1u<<k;suma+=f;
        if(u==256){
            check(suma==2048,"Frecuencia de grupo inválida");
            t++;u=0;suma=0;
        }
    }
    check(t==cantidad && !u,"Tabla incompleta");
}
struct Escribir {
    Regla tabla[256*cantidad];
    Escribir(){
        recorrer([&](U t,U u,U suma,U k,U f){
            U s=f==1?0:std::bit_width(f-1)-1;
            D inv=f==1?~D{}:portatil::inverso(s,f);
            Regla v{inv,D(f)<<(ans::top-k),suma+(f==1?2047:0),W(2048-f),B(s),B(k)};
            std::fill_n(tabla+256*t+u,1u<<k,v);
        });
    }
};
struct Leer {
    U tabla[cantidad][2048];
    Leer(){
        recorrer([&](U t,U u,U suma,U k,U f){
            // k=3..7 usa los tres bits bajos de la base, que son ceros.
            U base=k<3?u:u+k-3;
            U valor=(base<<24)|(std::min(3u,k)<<22)|(f<<11);
            for(U i=0;i<f;i++)tabla[t][suma+i]=valor|i;
        });
    }
};
template<class T>
inline const T& banco(){
    static const auto b=std::make_unique<const T>();
    return *b;
}
}
struct Contexto {
    unsigned numero=0;
    std::int8_t previo[2][K]{};
    unsigned comenzar(){
        check(numero<64,"Demasiados bloques de parámetros");
        if(std::has_single_bit(numero))std::memset(previo,0,sizeof previo);
        return std::bit_width(numero++);
    }
    static unsigned orden(unsigned b,unsigned h,const Predictor& a){
        return h?7+std::min(12u,unsigned(a.n+3)/4):b;
    }
    static unsigned coeficiente(unsigned b,unsigned h,const Predictor& v,int j){
        if(j<3)return 30+(j==0?7*h+b:7+7*j+b);
        U s=unsigned(std::abs(int(v.q[j-1]))+std::abs(int(v.q[j-2]))+std::abs(int(v.q[j-3])));
        return 58+6*(j+1==v.n)+std::min(5u,unsigned(std::bit_width(s)));
    }
    int prediccion(const Predictor& a,unsigned h,int j)const{
        int x=previo[h][j];
        if(!h)return j<3?x:(3*x+2)>>2;
        int y=j<a.n?a.q[j]:0,z=previo[0][j];
        int med=std::clamp(x+y-z,std::min(x,y),std::max(x,y));
        return j<3?med:(med+((x+y+1)>>1)+1)>>1;
    }
    void guardar(const Predictor& a,const Predictor& b){
        for(unsigned h=0;h<2;h++){
            const auto& v=h?b:a;
            std::memcpy(previo[h],v.q,v.n);
            std::memset(previo[h]+v.n,0,K-v.n);
        }
    }
};
struct Escritor : Contexto {
    W lista[64*(2*(1+K)+2+stereo::A)];
    unsigned usados=0;
    bool valido=true;
    void agregar(const Predictor& p,const Predictor& q,const stereo::Model& s){
        if(!valido)return;
        if(p.fixed || q.fixed){valido=false;return;}
        unsigned b=comenzar();
        auto anotar=[&](unsigned t,B z){lista[usados++]=W(t*256+z);};
        for(unsigned h=0;h<2;h++){
            const auto& v=h?q:p;
            check(unsigned(v.n)<=K,"Orden LPC excesivo");
            anotar(orden(b,h,p),B(v.n-(h?p.n:0)));
            for(int j=0;j<v.n;j++)
                anotar(coeficiente(b,h,v,j),B(v.q[j]-prediccion(p,h,j)));
        }
        guardar(p,q);
        check(unsigned(s.mode)<=4 && unsigned(s.shift)<=31,"Modelo estéreo fuera del intervalo");
        anotar(20+b,B(s.mode));
        if(s.mode){
            anotar(27,B(s.shift));
            int k=s.taps()/2;
            for(int j=0;j<s.taps();j++)anotar(28+(j!=k),B(s.q[j]));
        }
    }
    void agregar(const Bits& info){
        if(!valido)return;
        check(info.n+24<=sizeof(info.buf)*8,"Cabecera LPC excesiva");
        View v{info.buf,0,info.n};
        auto p=v.model(),q=v.model();
        stereo::Model s;s.read(v);
        check(v.n==info.n,"Símbolos LPC sobrantes");
        agregar(p,q,s);
    }
    U* emitir(U* inicio,U* fin)const{
        if(!valido || !numero || fin-inicio<=2)return fin;
        const auto& banco=datos::banco<datos::Escribir>();
        U tmp[8192];
        auto p=std::end(tmp);
        D estado=ans::L0;
        for(unsigned j=usados;j;){
            W z=lista[--j];
            if(p<=tmp+2)return fin;
            auto& e=banco.tabla[z];
            U emitir=estado>=e.limite;
            p[-1]=U(estado);p-=emitir;
            // Los bits uniformes entran primero. La clase ANS informa
            // al lector cuántos de ellos debe recuperar.
            D x=((estado>>(32*emitir))<<e.bits)|(z&((1u<<e.bits)-1));
            D q=portatil::alto(x,e.inv)>>e.desplazamiento;
            estado=x+q*e.factor+e.extra;
        }
        p-=2;
        auto palabras=std::end(tmp)-p;
        if(palabras>=fin-inicio)return fin;
        std::memcpy(p,&estado,sizeof estado);
        std::memcpy(inicio,p,4*palabras);
        return inicio+palabras;
    }
};
struct Lector : Contexto {
    const datos::Leer& banco;
    const U* pos;
    const U* fin;
    D estado;
    Lector(const U* p,const U* limite):banco(datos::banco<datos::Leer>()),pos(p),fin(limite){
        check(fin-pos>=2,"Falta estado de parámetros");
        estado=get<D>(pos);pos+=2;
        check(estado>=ans::L0 && estado<(D(1)<<63),"Estado de parámetros inválido");
    }
    B tomar(unsigned grupo){
        U t=banco.tabla[grupo][estado&2047];
        D x=(estado>>11)*((t>>11)&2047)+(t&2047);
        U u=t>>24,k=(t>>22)&3;
        if(k==3){k+=u&7;u&=~7u;}
        B z=B(u|(U(x)&((1u<<k)-1)));
        x>>=k;
        if(x<ans::L0){
            check(pos<fin,"Parámetros truncados");
            x=(x<<32)|*pos++;
        }
        estado=x;
        return z;
    }
    void leer(Predictor& p,Predictor& q,stereo::Model& s){
        unsigned b=comenzar();
        for(unsigned h=0;h<2;h++){
            auto& v=h?q:p;
            v.fixed=false;
            v.n=B(tomar(orden(b,h,p))+(h?p.n:0));
            check(v.n<=K,"Orden LPC inválido");
            for(int j=0;j<v.n;j++){
                int x=tomar(coeficiente(b,h,v,j))+prediccion(p,h,j);
                v.q[j]=std::int8_t(B(x));
                check(v.q[j]!=-128,"Índice de reflexión excesivo");
            }
            check(expand(v),"Predicción fuera de rango");
        }
        guardar(p,q);
        s.mode=tomar(20+b);
        check(s.mode<=4,"Modelo estéreo inválido");
        if(s.mode){
            s.shift=tomar(27);
            check(s.shift<=31,"Escala estéreo inválida");
            int k=s.taps()/2;
            for(int j=0;j<s.taps();j++)s.q[j]=std::int8_t(tomar(28+(j!=k)));
        }
    }
    void terminar()const{
        check(estado==ans::L0 && pos==fin,"Estado final de parámetros inválido");
    }
};
inline void sintetizar(Block& block,I* x,I* error,U n,bool directo,const U* p,const U* fin){
    check(n && n<=64*N,"Tamaño de grupo inválido");
    Lector v(p,fin);
    block.reset();
    for(U i=0;i<n;i+=N){
        int m=int(std::min(U(N),n-i));
        Predictor a,b;
        stereo::Model c;
        v.leer(a,b,c);
        auto e=error+2*i;
        c.apply<true>(e,m);
        lectura::sintetizar(block.channel(0),block.channel(1),e,m,a,b);
        block.join(x+2*i,m,directo);
        block.advance(m);
    }
    v.terminar();
}
}
