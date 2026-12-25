// Interfaz en C de los dos lectores y de las etiquetas.
#include "junco.h"
#include "Flujo.hpp"
#include "cola.hpp"
#include "unidades/unidades.hpp"
#include <string>
#if !defined(_WIN32)
#include <unistd.h>
#endif
struct Entrada{const char* clave;size_t nclave;const uint8_t* valor;size_t nvalor;};
struct junco_lector{
    std::unique_ptr<unidades::Lector> u;std::unique_ptr<junco::Flujo> f; // uno de los dos
    std::vector<Entrada> e;std::vector<unsigned char> pcm;
    explicit junco_lector(const char* r){if(unidades::reconocer(r))u=std::make_unique<unidades::Lector>(r);else f=std::make_unique<junco::Flujo>(r);}
    const std::vector<unsigned char>& etiquetas()const{return u?u->etiquetas():f->etiquetas();}
    junco_datos datos()const{
        if(u){const auto& c=u->cabecera();return {c.hz,c.bits,c.pares,u->bytes(),u->audio(),JUNCO_UNIDADES};}
        return {f->hz(),f->paso()*4,f->pares(),f->bytes(),f->audio(),JUNCO_COMPACTO};
    }
    bool leer(uint32_t i,uint32_t n,void* p){if(!u)return f->leer(i,n,p);u->leer(i,n,p);return true;}
};
static void anotar(char* e,const char* m){if(e)std::snprintf(e,JUNCO_ERROR,"%s",m);}
extern "C" {
junco_lector *junco_abrir(const char *ruta,char *error){
    try{
        auto l=std::make_unique<junco_lector>(ruta);
        onda::cola::recorrer(l->etiquetas(),[&](const char* k,size_t nk,const uint8_t* v,size_t nv){l->e.push_back({k,nk,v,nv});});
        return l.release();
    }catch(const std::exception& e){anotar(error,e.what());return nullptr;}
}
void junco_cerrar(junco_lector *l){delete l;}
junco_datos junco_describir(const junco_lector *l){return l->datos();}
int junco_leer(junco_lector *l,uint32_t i,uint32_t n,void *pcm,char *error){
    try{return l->leer(i,n,pcm);}catch(const std::exception& e){anotar(error,e.what());return 0;}
}
int junco_leer_float(junco_lector *l,uint32_t i,uint32_t n,float *a,float *b,char *error){
    try{
        const auto d=l->datos();const uint32_t paso=d.bits/4;
        onda::check(i<=d.pares && n<=d.pares-i,"Posición fuera de la pista"); // antes de reservar memoria
        l->pcm.resize(size_t(n)*paso);
        if(!l->leer(i,n,l->pcm.data()))return 0;
        const unsigned char* p=l->pcm.data();
        if(paso==4)for(uint32_t j=0;j<n;j++,p+=4){a[j]=float(int16_t(p[0]|(p[1]<<8)))/32768.f;b[j]=float(int16_t(p[2]|(p[3]<<8)))/32768.f;}
        else{
            auto v=[](const unsigned char* q){return float(int32_t((uint32_t(q[2])<<24)|(uint32_t(q[1])<<16)|(uint32_t(q[0])<<8))>>8)/8388608.f;};
            for(uint32_t j=0;j<n;j++,p+=6){a[j]=v(p);b[j]=v(p+3);}
        }
        return 1;
    }catch(const std::exception& e){anotar(error,e.what());return 0;}
}
int junco_verificado(const junco_lector *l){return l->u?l->u->verificado():l->f->verificado();}
size_t junco_etiquetas(const junco_lector *l){return l->e.size();}
int junco_etiqueta(const junco_lector *l,size_t i,const char **k,size_t *nk,const uint8_t **v,size_t *nv){
    if(i>=l->e.size())return 0;
    *k=l->e[i].clave;*nk=l->e[i].nclave;*v=l->e[i].valor;*nv=l->e[i].nvalor;return 1;
}
int junco_etiquetar(const char *ruta,const junco_campo *c,size_t n,char *error){
    try{
        std::vector<unsigned char> b;
        for(size_t i=0;i<n;i++){
            size_t k=std::strlen(c[i].clave),v=c[i].largo;
            onda::check(k && k<65536 && v<=onda::cola::maximo,"Etiqueta demasiado grande");
            for(int j=0;j<2;j++)b.push_back((unsigned char)(k>>(8*j)));
            for(int j=0;j<4;j++)b.push_back((unsigned char)(v>>(8*j)));
            b.insert(b.end(),c[i].clave,c[i].clave+k);b.insert(b.end(),c[i].valor,c[i].valor+v);
        }
        const auto s=onda::cola::armar(b);
        // Si quedó uno de un corte anterior, no se toca: se usa el primer nombre libre.
        std::string nuevo=std::string(ruta)+".nuevo";
        for(int i=2;i<100;i++){
            std::FILE* f=std::fopen(nuevo.c_str(),"rb");if(!f)break;
            std::fclose(f);nuevo=std::string(ruta)+".nuevo"+std::to_string(i);
        }
        uint64_t audio;{junco_lector l(ruta);audio=l.datos().bytes_audio;}
        // Se arma al lado y se reemplaza de un solo paso: un corte de luz no deja el archivo a medias.
        onda::Reader r(ruta);onda::Writer w(nuevo.c_str());
        try{
            std::vector<unsigned char> t(1<<20);
            for(uint64_t q=audio;q;){size_t m=size_t(std::min<uint64_t>(q,t.size()));r.read(t.data(),m);w.write(t.data(),m);q-=m;}
            w.write(s.data(),s.size());w.end();r.file.reset();
#if defined(_WIN32)
            std::remove(ruta);
#endif
            onda::check(!std::rename(nuevo.c_str(),ruta),"No se pudo reemplazar el archivo");
        }catch(...){w.file.reset();std::remove(nuevo.c_str());throw;}
        return 1;
    }catch(const std::exception& e){anotar(error,e.what());return 0;}
}
}
