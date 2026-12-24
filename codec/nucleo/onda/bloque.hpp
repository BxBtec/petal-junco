// PETAL Onda. Bloques de 4096 pares, historial acotado y parámetros enteros.
#pragma once
#include "pcm.hpp"
#include "cruce.hpp"
#include "temporal.hpp"
#include "medidor.hpp"
#include "../ruta/silbo/emision.hpp"
#include "../ruta/silbo/sintetizar.hpp"
namespace onda {
struct Bits{
    // Ocho modelos por canal de hasta 48 coeficientes y un cruce estéreo.
    B buf[2048]{};
    unsigned n=0;
    void put(U v,int k){
        int j=n/8,ofs=n&7;
        v<<=ofs;
        buf[j]|=B(v);buf[j+1]|=B(v>>8);buf[j+2]|=B(v>>16);n+=k;
    }
    void model(const Predictor& p){
        if(p.fixed){put(128+p.n,8);return;}
        put(p.n,8);
        for(int i=0;i<p.n;i++){
            int q=p.q[i];
            if(i<3)put(B(q),8);
            else{
                U v=zig(q)+1;int m=std::bit_width(v)-1;
                put((1+2*(v-(1u<<m)))<<m,2*m+1);
            }
        }
    }
    unsigned words()const{return (n+31)/32;}
};
struct View{
    const B* p;unsigned n=0,limit;
    U peek()const{return get<U>(p+n/8)>>(n&7);}
    U take(int m){
        check(n+m<=limit,"Cabecera de bloque truncada");
        U v=peek()&((1u<<m)-1);n+=m;
        return v;
    }
    Predictor model(){
        Predictor a{};
        a.n=take(8);
        if(a.n>=128)return polynomial(a.n-128);
        check(a.n<=K,"Orden de predictor inválido");
        for(int j=0;j<a.n;++j){
            if(j<3)a.q[j]=int8_t(take(8));
            else{
                int m=std::countr_zero(peek());
                check(m<=7,"Índice de reflexión inválido");
                n+=m+1;
                a.q[j]=int8_t(undo((1u<<m)+take(m)-1));
            }
            check(a.q[j]!=-128,"Índice de reflexión excesivo");
        }
        check(expand(a),"Predicción fuera de rango");
        return a;
    }
    unsigned words()const{return (n+31)/32;}
};

struct Block{
    alignas(64) I history[2][N+K]{};
    alignas(64) I error[2*N]{};
    static constexpr size_t capacity=N*4+512;
    alignas(64) U data[capacity+2*ans::H+4]{};
    I* channel(int c){return history[c]+K;}
    void reset(){for(auto& v:history)std::fill_n(v,K,0);}
    void advance(int n){
        if(n==N)for(auto& v:history)std::copy_n(v+N,K,v);
    }
    void split(const I* x,int n,bool direct=false){
        I* a=channel(0);I* b=channel(1);
        if(direct){
            for(int i=0;i<n;i++){a[i]=x[2*i];b[i]=x[2*i+1];}
            return;
        }
        for(int i=0;i<n;++i){
            int l=x[2*i],r=x[2*i+1];a[i]=(l+r)>>1;b[i]=l-r;
        }
    }
    void join(I* x,int n,bool direct=false){
        I* a=channel(0);I* b=channel(1);
        if(direct){
            for(int i=0;i<n;i++){x[2*i]=a[i];x[2*i+1]=b[i];}
            return;
        }
        for(int i=0;i<n;++i){
            U r=U(a[i])-U(b[i]>>1);
            x[2*i]=I(r+U(b[i]));x[2*i+1]=I(r);
        }
    }
    void analyze(const I* x,int n,int order,Bits& info,int mode=4,bool normal=true,bool direct=false,int temporal=0,int estimation=0){
        split(x,n,direct);
        ETAPA("separar");
        for(int c=0;c<2;c++){
            I* y=channel(c);
            if(temporal){
                tiempo::analyze(y,error+c*n,n,order,temporal,info);
                ETAPA("temporal");
                continue;
            }
            Predictor p=order<0?choose_poly(y,n):fit(y,n,order,nullptr,estimation);
            ETAPA("ajuste");
            petal::ruta::silbo::emision::predecir(y,error+c*n,n,p);
            info.model(p);
            ETAPA("filtro");
        }
        auto model=stereo::fit(error,n,mode,normal);
        model.write(info);model.apply<false>(error,n);
        advance(n);
        ETAPA("cruce");
    }
    void synthesize(I* x,int n,View& v,I* input,bool direct=false,bool temporal=false){
        if(temporal){
            // La corrección estéreo sólo usa innovaciones. Se invierte de
            // una vez antes de iniciar ambas recurrencias. Para árboles
            // distintos basta cortar en la unión de sus límites.
            struct Tree{
                Predictor models[8];
                int ends[8];
                int count=0;
            } trees[2];
            for(auto& t:trees){
                int pos=0;
                auto read=[&](auto&& self,int m)->void{
                    if(m>tiempo::minlen && v.take(1)){
                        self(self,m/2);self(self,m-m/2);
                    }else{
                        check(t.count<8,"Exceso de modelos temporales");
                        t.models[t.count]=v.model();pos+=m;
                        t.ends[t.count++]=pos;
                    }
                };
                read(read,n);
            }
            ETAPA("modelos");
            stereo::Model model;model.read(v);
            model.apply<true>(input,n);
            ETAPA("cruce");
            int a=0,b=0;
            for(int at=0;at<n;){
                int endA=trees[0].ends[a],endB=trees[1].ends[b];
                int to=std::min(endA,endB);
                petal::ruta::silbo::lectura::sintetizar(channel(0)+at,channel(1)+at,input+at,input+n+at,
                             to-at,trees[0].models[a],trees[1].models[b]);
                a+=to==endA;b+=to==endB;at=to;
            }
        }else{
            auto a=v.model(),b=v.model();
            ETAPA("modelos");
            stereo::Model model;model.read(v);
            model.apply<true>(input,n);
            ETAPA("cruce");
            petal::ruta::silbo::lectura::sintetizar(channel(0),channel(1),input,n,a,b);
        }
        ETAPA("filtro");
        join(x,n,direct);advance(n);
        ETAPA("unir");
    }
};
}
