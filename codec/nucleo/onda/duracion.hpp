// rANS de longitud adaptativa. La pareja de canales comparte el intervalo
// temporal, pero cada canal transmite su propia forma y escala de error.
#pragma once
#include "lpc.hpp"
#include "../bandas/segmentos.hpp"
#include "../bandas/ajuste.hpp"
#include "../escala/condicion.hpp"
#ifdef PETAL_PULSO
#include "../planos/pulso.hpp"
#endif
#ifdef PETAL_POLEN_RED
#include "../polen/memoria.hpp"
#include <memory>
#endif
namespace onda::ans {
inline const petal_bandas::Ajuste& adjustment(){
    static const petal_bandas::Ajuste a{tabla,delta};return a;
}
constexpr int longest=1024;
inline const SizedTab<7>& lengths(){
    static const SizedTab<7> table=[](){
    SizedTab<7> t;
    constexpr W w[7]={160,260,470,520,290,200,148};
    t.init(w,7,true);
    return t;
    }();
    return table;
}
inline void emit_small(const I* input,int pos,int c,int m,B code,const U* z,D* state,U*& p){
    const Bank& bank=tables();
    // rANS escribe al revés. Preparar primero las decisiones en el mismo
    // orden causal que va a recorrer el lector.
    constexpr int h=escala::H;
    B codes[longest/h];
    escala::Context ctx(input,pos,c,m,code);
    D sum=0;
    for(int j=0;j<m;j+=h){
        codes[j/h]=escala::adjust(ctx,j,sum);
        sum+=escala::strength(ctx.y+j,h);
    }
    for(int j=m-h;j>=0;j-=h){
        B v=codes[j/h];
        const auto& t=bank.t[index(v)];
        U k=shift(v&127),mask=(1u<<k)-1;
        for(int u=h-1;u>=0;u--)push(state[u&3],p,t,k,mask,z[j+u]);
    }
}
inline void read_small(I* dst,int pos,int c,int m,B code,D* state,const U*& p,I* y){
    const Bank& bank=tables();
    constexpr int h=escala::H;
    escala::Context ctx(dst,pos,c,m,code);
    D sum=0;
    for(int j=0;j<m;j+=h){
        B v=escala::adjust(ctx,j,sum);
        const auto& t=bank.t[index(v)];
        U k=shift(v&127),mask=(1u<<k)-1;
        petal_bandas::leer4(state,p,t.dec,k,mask,y+j,h);
        sum+=escala::strength(y+j,h);
    }
}
#ifdef PETAL_POLEN_RED
template<class Learner>
inline U* online(const I* input,int n,U* end,U marker,bool bands){
    const Bank& bank=tables();
    const auto& widths=lengths();
    check(n==64*N,"Faltan datos para el predictor en línea");
    struct Piece{int pos;W len;B code[2];};
    std::vector<Piece> spans;
    spans.reserve(n/64);
    int next[2]={-1,-1};
    // El costo del salto de escala depende de la ventana siguiente.
    for(int a=n-N;a>=0;a-=N){
        W sizes[N/16];
        int parts=petal_bandas::segmentos_libres(input+2*a,input+2*a+N,N,sizes,N/16);
        int pos=a+N;
        for(int h=parts-1;h>=0;h--){
            int m=sizes[h];pos-=m;
            Piece record{pos,W(m),{}};
            for(int c=0;c<2;c++){
                U z[longest];
                B code=mode(input+a+pos+c*N,m,z);
                record.code[c]=adjustment()(z,m,code,next[c]);
                next[c]=record.code[c];
            }
            spans.push_back(record);
        }
        check(pos==a,"Partición condicional incorrecta");
    }
    auto model=std::make_unique<Learner>(bands);
    std::unique_ptr<polen::Distribution[]> all(new polen::Distribution[n*2]);
    for(auto it=spans.rbegin();it!=spans.rend();++it){
        int pos=it->pos;
        for(int c=0;c<2;c++){
            B v=it->code[c];
            if(v==126 || v==127)continue;
            model->analysis(input,pos,c,it->len,v,all.get()+pos+(pos/N)*N+c*N);
        }
    }
    U* p=end;
    D state[4]={L0,L0,L0,L0};
    next[0]=next[1]=-1;
    for(auto& rec:spans){
        int m=rec.len;
        for(int c=1;c>=0;c--){
            int offset=rec.pos+(rec.pos/N)*N+c*N;
            B v=rec.code[c];
            if(next[c]!=-1)put(state[0],p,bank.header.enc[B(next[c]-v)],0,0);
            next[c]=v;
            if(v==126)continue;
            if(v==127){p-=m;std::memcpy(p,input+offset,m*4);continue;}
            for(int j=m-1;j>=0;j--)polen::push(state[j&3],p,input[offset+j],all[offset+j]);
        }
        U index=std::bit_width(U(m-1)/16);
        put(state[0],p,widths.enc[index],0,0);
    }
    p-=8;std::memcpy(p,state,32);
    *--p=U(next[0])|(U(next[1])<<8)|(marker<<16);
    return p;
}
#endif
inline U* adaptive(const I* input,int n,U* end,bool full,bool refine=false,int conditioned=0){
    const Bank& bank=tables();
    const auto& widths=lengths();
    if(n!=N*64)conditioned=0;
    U marker=conditioned?escala::marca:0u;
#ifdef PETAL_POLEN_RED
    if(conditioned>=2)marker=0x0201u+U(conditioned-2);
    if(conditioned==4)return online<polen::Split>(input,n,end,marker,true);
    if(conditioned==5)return online<polen::Direct>(input,n,end,marker,false);
#endif
    U* p=end;
    D state[4]{L0,L0,L0,L0};
    int next[2]={-1,-1};
    for(int a=(n-1)/N*N;a>=0;a-=N){
        int len=std::min(n-a,N);
        const I* x=input+2*a;
        W sizes[N/16];
        auto select=full?petal_bandas::segmentos_libres:petal_bandas::segmentos;
        int parts=select(x,x+len,len,sizes,N/16);
        int i=len;
        for(int part=parts-1;part>=0;--part){
            int m=sizes[part];
            check(m>=1 && m<=longest && m<=i,"Segmentación inválida");
            i-=m;
            for(int c=1;c>=0;--c){
                U z[longest];
                const I* y=x+c*len+i;
                B code=mode(y,m,z);
                if(refine)code=adjustment()(z,m,code,next[c]);
                if(next[c]!=-1)put(state[0],p,bank.header.enc[B(next[c]-code)],0,0);
                next[c]=code;
                if(code==126)continue;
                if(code==127){p-=m;std::memcpy(p,y,m*4);continue;}
                if(conditioned){
                    check(!(m%16),"Ventana neural incompleta");
#ifdef PETAL_POLEN_RED
                    if(conditioned>=2){
                        polen::emit(input,a+i,c,m,code,conditioned==2,state,p);
                        continue;
                    }
#endif
                    emit_small(input,a+i,c,m,code,z,state,p);
                    continue;
                }
                const auto& t=bank.t[index(code)];
                U k=shift(code&127),mask=(1u<<k)-1;
                int j=m;
                while(j&3){--j;push(state[j&3],p,t,k,mask,z[j]);}
                while(j){
                    j-=4;
                    push(state[3],p,t,k,mask,z[j+3]);
                    push(state[2],p,t,k,mask,z[j+2]);
                    push(state[1],p,t,k,mask,z[j+1]);
                    push(state[0],p,t,k,mask,z[j]);
                }
            }
            U index=std::bit_width(U(m-1)/16);
            put(state[0],p,widths.enc[index],0,0);
        }
        check(i==0,"Quedaron muestras sin codificar");
    }
    p-=8;std::memcpy(p,state,32);
    *--p=U(next[0])|(U(next[1])<<8)|(marker<<16);
    return p;
}
inline void read_adaptive(const U* p,const U* end,I* dst,int n){
    const Bank& bank=tables();
    const auto& widths=lengths();
#ifdef PETAL_PULSO
    if(p<end && (*p>>16==planos::pulso::split || *p>>16==planos::pulso::direct)){
        planos::pulso::decode(p,end,dst,n);
        return;
    }
#endif
    check(end-p>=9,"Faltan estados rANS");
    U marker=*p>>16;
    bool known=marker==escala::marca;
#ifdef PETAL_POLEN_RED
    known|=marker>=0x0201 && marker<=0x0204;
    std::unique_ptr<polen::Split> split;
    std::unique_ptr<polen::Direct> direct;
    if(marker==0x0203)split=std::make_unique<polen::Split>(true);
    if(marker==0x0204)direct=std::make_unique<polen::Direct>(false);
#endif
    check(!marker || (known && n==N*64),"Modelo rANS inválido");
    U code[]={*p&255,(*p>>8)&255};++p;
    D state[4];std::memcpy(state,p,32);p+=8;
    for(auto s:state)check(s>=L0 && s<(D(1)<<63),"Estado inicial inválido");
    for(int a=0;a<n;a+=N){
        int len=std::min(n-a,N);
        for(int i=0;i<len;){
            U idx=pop(state[0],p,widths,0);
            check(idx<=6 && p<=end,"Duración inválida");
            int m=std::min(16<<idx,len-i);
            for(int c=0;c<2;c++){
                I* y=dst+2*a+c*len+i;
                B v=B(code[c]);
                if(v==126)std::fill_n(y,m,0);
                else if(v==127){std::memcpy(y,p,m*4);p+=m;}
                else if(marker){
                    check(!(m%16) && (v&127)<=99,"Ventana neural inválida");
#ifdef PETAL_POLEN_RED
                    if(split)split->synthesis(dst,a+i,c,m,v,state,p,end,y);
                    else if(direct)direct->synthesis(dst,a+i,c,m,v,state,p,end,y);
                    else if(marker==0x0201 || marker==0x0202)
                        polen::read(dst,a+i,c,m,v,marker==0x0201,state,p,end,y);
                    else
#endif
                        read_small(dst,a+i,c,m,v,state,p,y);
                }
                else{
                    check((v&127)<=99,"Escala inválida");
                    const Tab& t=bank.t[index(v)];
                    U k=shift(v&127),mask=(1u<<k)-1;
                    int j=petal_bandas::leer4(state,p,t.dec,k,mask,y,m);
                    for(;j<m;++j)y[j]=pull(state[j&3],p,t,k,mask);
                }
                if(a+i+m<n)code[c]=B(v+pop(state[0],p,bank.header,0));
                check(p<=end,"Grupo rANS incompleto");
            }
            i+=m;
        }
    }
    for(auto s:state)check(s==L0,"Estado final inválido");
    check(p==end,"Bytes sin usar en el grupo");
}
}
