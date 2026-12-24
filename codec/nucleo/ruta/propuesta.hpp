// Capa de integración opcional con el formato de PETAL Onda.
// Reutiliza los enlaces, la comparación de tamaños y el lector de motivos.
#pragma once
#include "../onda/repeticion.hpp"
#include "rapida.hpp"
#include "coste.hpp"
#ifdef PETAL_RUTA_CONTRASTE
#include "contraste.hpp"
#endif

namespace petal::ruta {
struct Trabajo{
    Informe informe{};
    bool gana=false;
    int adicional=0;
    std::size_t candidato=0;
    interno::Indicios estimaciones{};
    std::array<float,16> contraste{};
};

inline void restar(const I* src,I* dst,int pos,int m,const memoria::Link* ref,U stride){
    using namespace onda;
    if(!ref[0].k && !ref[1].k){std::memcpy(dst,src+2*pos,8*m);return;}
    int a=ref[0].k?ref[0].delay[0]:0,b=ref[1].k?ref[1].delay[0]:0;
    int g=ref[0].k?ref[0].gain[0]:0,h=ref[1].k?ref[1].gain[0]:0;
    for(int k=0;k<m;k++){
        int i=pos+k;
        I c=(src[2*(i-a)]+src[2*(i-a)+1])>>1;
        I d=src[2*(i-b)]-src[2*(i-b)+1];
        U m0=U((1024+std::int64_t(g)*c)>>11);
        U d0=U((1024+std::int64_t(h)*d)>>11);
        U r=m0-U(I(d0)>>1);
        dst[2*k]=music::wrap(U(src[2*i])-r-d0,stride);
        dst[2*k+1]=music::wrap(U(src[2*i+1])-r,stride);
    }
}

inline std::unique_ptr<onda::Job> generar(const Agenda& a,const onda::Wave& s,U pos,U n,
                                         const Presupuesto& op,Trabajo& r){
    std::array<memoria::Link,2*(grupo/celda)> enlaces;
    r.informe=consultar(a,s.x.get(),int(pos),int(n),enlaces.data(),op);
    if(!r.informe.elegido)return nullptr;
    auto prueba=std::make_unique<onda::Job>();
    auto dst=prueba->audio.get();
    onda::Bytes raw;
    raw.reserve(14*((n+op.paso-1)/op.paso));
    for(int p=0;p<int(n);p+=op.paso){
        auto ref=enlaces.data()+2*(p/op.paso);
        onda::music::append(ref[0],raw);onda::music::append(ref[1],raw);
        int m=std::min(op.paso,int(n)-p);
        restar(s.x.get(),dst+2*p,int(pos)+p,m,ref,s.stride);
    }
    prueba->refs=onda::music::pack_links(raw,op.paso);
    r.adicional=int(8+prueba->refs.size());
    return prueba;
}

// Devuelve el diagnóstico de la consulta. Si el nuevo cuerpo completo,
// incluidos los pesos, gana en bytes, sustituye al grupo local.
inline Trabajo intentar(const Agenda& a,const onda::Wave& s,U pos,U n,
                        onda::Job& ganador,const onda::Options& perfil,
                        const Presupuesto& op={}){
    Trabajo r;
    auto prueba=generar(a,s,pos,n,op,r);
    if(!prueba)return r;
    auto dst=prueba->audio.get();
#ifdef PETAL_RUTA_PRECIOS
    r.estimaciones=interno::indicios(s.x.get()+2*pos,dst,int(n));
#endif
#ifdef PETAL_RUTA_CONTRASTE
    const I* x=s.x.get()+2*pos;
    auto a1=interno::comparar_zonas<4096,256>(x,dst,int(n));
    auto a2=interno::comparar_zonas<2048,256>(x,dst,int(n));
    std::copy(a1.begin(),a1.end(),r.contraste.begin());
    std::copy(a2.begin(),a2.end(),r.contraste.begin()+6);
    static thread_local auto control=std::make_unique<onda::Job>();
    r.contraste[12]=interno::sondeo<4,2048>(*control,x,dst,int(n),perfil);
    r.contraste[13]=interno::sondeo<8,1024>(*control,x,dst,int(n),perfil);
    r.contraste[14]=interno::sondeo<8,2048>(*control,x,dst,int(n),perfil);
    r.contraste[15]=interno::sondeo<16,1024>(*control,x,dst,int(n),perfil);
#endif
    prueba->compress(dst,n,perfil);
    r.candidato=prueba->bytes();
    r.gana=r.candidato<ganador.bytes();
    if(r.gana)ganador.replace(*prueba);
    return r;
}
}
