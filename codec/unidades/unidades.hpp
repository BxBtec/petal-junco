// Junco por unidades: cada 2048 pares se leen solos, sin nada de lo anterior. Ver docs/FORMAT-UNITS.md.
#pragma once
#include "../cola.hpp"
namespace unidades {
using onda::B;using onda::U;using onda::W;using onda::D;
constexpr U marca=0x31494e55,pares_por_unidad=2048; // «UNI1»
struct Cabecera{U marca=unidades::marca,hz=0,pares=0;W N=pares_por_unidad;B bits=0,version=1;U crc=0;};
static_assert(sizeof(Cabecera)==20);
// stdio parte los pedidos grandes en bloques de 4 KiB. Acá se le pide directo al sistema, de a tramos.
struct Salida{
    onda::Writer& w;std::unique_ptr<B[]> b{new B[1<<14]};size_t n=0;
    explicit Salida(onda::Writer& o):w(o){onda::check(!std::fflush(w.file.get()),"Error de escritura");}
    void directo(const void*,size_t);
    void vaciar(){directo(b.get(),n);n=0;}
    void poner(const void*,size_t);
};
struct Entrada{
    onda::Reader& r;
    explicit Entrada(onda::Reader&);
    size_t hasta(void*,size_t);          // lee lo que haya, hasta llenar
    void leer(void* p,size_t n){onda::check(hasta(p,n)==n,"Entrada incompleta");}
};
bool es_perfil(const std::string&);      // minimo, rapido, medio, normal o fuerte
bool reconocer(const char* ruta);        // mira la marca; no comprueba nada más
void comprimir(const char* wav,onda::Writer&,const std::string& perfil);
void descomprimir(const char* petal,onda::Writer&); // de corrido y con poca memoria
// Acceso aleatorio. Al abrir recorre las cabezas de las unidades y arma el índice.
class Lector{
    struct Estado;std::unique_ptr<Estado> e;
public:
    explicit Lector(const char* ruta);~Lector();
    const Cabecera& cabecera()const;
    D bytes()const,audio()const;
    const onda::Bytes& etiquetas()const;
    bool verificado()const;              // ya se leyeron bien todas las unidades
    void leer(U inicio,U cantidad,void* pcm);
};
}
