// PETAL Espiga. Lector compatible con el historial de centro y lateral
// de Onda. Especializa ventanas largas, sin cruce, de un solo retardo.
#pragma once
#include "../onda/repeticion.hpp"
#include <array>

namespace petal::ruta::espiga {
class Archivo : public onda::music::Archive {
protected:
    using U=onda::U;
    using I=onda::I;
    static constexpr int limite=onda::music::mask+1;
    static constexpr int maximos=onda::G/2048;
    // src y dst se limitan a intervalos disjuntos del historial circular.
    // El residuo se reconstruye con suma modular, incluso en los bordes.
    template<bool exacta>
    static void sumar(I* __restrict x,I* __restrict dst,const I* __restrict src,
                      int n,int g,int h){
        for(int j=0;j<2*n;j+=2){
            I m=src[j],s=src[j+1];
            if constexpr(!exacta){
                m=I(U(1024)+U(g)*U(m))>>11;
                s=I(U(1024)+U(h)*U(s))>>11;
            }
            U b=U(m)-U(s>>1);
            I l=int16_t(U(x[j])+b+U(s)),r=int16_t(U(x[j+1])+b);
            x[j]=l;x[j+1]=r;
            dst[j]=(l+r)>>1;dst[j+1]=l-r;
        }
    }
    static void copiar(const I* __restrict x,I* __restrict dst,int n){
        for(int j=0;j<2*n;j+=2){
            dst[j]=I(U(x[j])+U(x[j+1]))>>1;dst[j+1]=I(U(x[j])-U(x[j+1]));
        }
    }
    struct Par {int d,g,h;};
    using Enlaces=std::array<Par,maximos>;
    static bool extraer(Enlaces& enlaces,int& paso,int pos,int n,const onda::Bytes& refs){
        // El lector general valida cualquier otra escala o versión. Aquí
        // también se conservan su descompresión estricta y su parser.
        if(refs.size()<2 || (refs[0]&112))return false;
        int code=refs[0]&15;
        if(code<3 || code>5 || n<=0 || n>int(onda::G) ||
           (pos&(limite-1))+n>limite)return false;
        paso=onda::music::S<<(code-2);
        alignas(16) std::array<onda::B,12*maximos+4> data;
        uLongf len=data.size()-4;
        if(refs[0]&128){
            if(refs.size()-1>len)return false;
            len=refs.size()-1;std::memcpy(data.data(),refs.data()+1,len);
        }else{
            uLong entrada=refs.size()-1;
            if(uncompress2(data.data(),&len,refs.data()+1,&entrada)!=Z_OK ||
               entrada+1!=refs.size() || !len)return false;
        }
        std::memset(data.data()+len,0,4);
        onda::View v{data.data(),0,U(len*8)};
        for(int p=0,j=0;p<n;p+=paso,j++){
            auto u=onda::music::parse(v,pos+p),w=onda::music::parse(v,pos+p);
            if(u.k>1 || w.k>1 || (u.k && w.k && u.delay[0]!=w.delay[0]))return false;
            enlaces[j]={std::max(u.delay[0],w.delay[0]),u.gain[0],w.gain[0]};
        }
        onda::check(v.n==v.limit,"Sobran datos de motivos");
        return true;
    }
    bool rapida(I* x,int pos,int n,const onda::Bytes& refs){
        Enlaces enlaces;
        int paso;
        if(!extraer(enlaces,paso,pos,n,refs))return false;
        I* dst=history.get()+2*(pos&(limite-1));
        for(int p=0,j=0;p<n;p+=paso,j++){
            auto [d,g,h]=enlaces[j];
            int fin=std::min(n,p+paso);
            if(!d){copiar(x+2*p,dst+2*p,fin-p);continue;}
            int salto=std::min(d,limite-d);
            for(int k=p;k<fin;){
                int antes=(pos+k-d)&(limite-1);
                int m=std::min({salto,limite-antes,fin-k});
                auto src=history.get()+2*antes;
                if(g==2048 && h==2048)sumar<true>(x+2*k,dst+2*k,src,m,g,h);
                else sumar<false>(x+2*k,dst+2*k,src,m,g,h);
                k+=m;
            }
        }
        return true;
    }
public:
    void restore(I* x,int pos,int n,U stride,const onda::Bytes& refs){
        if(stride==4 && !refs.empty() && rapida(x,pos,n,refs))return;
        onda::music::Archive::restore(x,pos,n,stride,refs);
    }
};
}
