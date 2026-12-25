// Compresor por unidades: lee el WAV de a poco y escribe una unidad cada 2048 pares.
#include "unidades.hpp"
#include "escritor/escritor.hpp"
#include <new>
namespace unidades {
static bool elegir(const std::string& s,es::Perfil& p){
    if(s=="minimo"){p.orden=4;p.mira=4;p.vecino=false;p.pares=4;p.lado=120;}
    else if(s=="rapido"){p.orden=8;p.mira=4;p.vecino=false;}
    else if(s=="medio"){p.orden=20;p.mira=2;}
    else if(s=="normal"){p.orden=24;p.niveles=2;p.cede=0;p.ancho=true;p.cruce=9;}
    else if(s=="fuerte"){p.orden=24;p.previo=8;p.niveles=2;p.cede=0;p.holgura=0;p.ancho=true;p.fino=true;p.cruce=17;}
    else return false;
    return true;
}
bool es_perfil(const std::string& s){es::Perfil p;return elegir(s,p);}
void comprimir(const char* wav,onda::Writer& out,const std::string& perfil){
    // calloc deja la memoria en cero sin ocupar las páginas que no se tocan.
    constexpr size_t al=alignof(es::Escritor);
    std::unique_ptr<void,decltype(&std::free)> lugar(std::calloc(1,sizeof(es::Escritor)+al),std::free);onda::check(bool(lugar),"No alcanza la memoria");
    static_assert(std::is_trivially_destructible_v<es::Escritor>);
    auto* e=new(reinterpret_cast<void*>((reinterpret_cast<uintptr_t>(lugar.get())+al-1)&~uintptr_t(al-1))) es::Escritor;
    onda::check(elegir(perfil,e->pf),"Perfil desconocido");
    onda::Reader r(wav);onda::Wave w(r);
    Cabecera h;h.hz=w.hz;h.pares=w.n;h.bits=B(4*w.stride);h.crc=::crc(reinterpret_cast<const B*>(&h),16);
    Salida s(out);s.poner(&h,sizeof h);
    e->N=h.N;e->bits=h.bits;e->abrir();
    Entrada en(r);onda::Bytes b(size_t(h.N)*w.stride+64); // el escritor puede mirar unos bytes de más
    for(U i=0,u=0;i<w.n;i+=h.N,u++){
        const U n=std::min<U>(h.N,w.n-i);size_t largo;
        en.leer(b.data(),size_t(n)*w.stride);
        const B* z=e->unidad(b.data(),int(n),u,largo);
        s.poner(z,largo);
    }
    s.vaciar();
}
}
