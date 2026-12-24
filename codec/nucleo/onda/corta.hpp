// Escritura sin guardar la obra. Primera pasada: metadatos y agenda de repeticiones. Segunda: comprimir,
// volviendo a leer del WAV sólo los pasajes que se citan. Los bytes son los del camino con la obra en memoria.
#pragma once
#include "cita.hpp"
#include "afin_corto.hpp"
#include "mapa18.hpp"
#include "../faro/indice.hpp"
#include <mutex>
namespace onda {
struct Corta {
    std::unique_ptr<FILE,decltype(&std::fclose)> archivo{nullptr,std::fclose};
    std::mutex uno,llave;
    long base=0;
    const Wave* s=nullptr;
    const grid::Stream* scales=nullptr;const density::Stream* compact=nullptr;const alphabet::Stream* levels=nullptr;const affine::Stream* afin=nullptr;const Mapa18* mapa=nullptr;
    std::vector<U> sumas; // una por pasada previa: todas tienen que coincidir con la escritura
    petal::ruta::Agenda agenda;
    U sum=0;
    std::vector<std::unique_ptr<Cita>> libres;
    bool activa()const{return s!=nullptr;}
    void abrir(const char* src,Reader& r,const Wave& w){
        base=std::ftell(r.file.get());archivo.reset(std::fopen(src,"rb"));check(archivo && base>=0,"No se pudo volver a abrir la entrada");s=&w;
    }
    void crudo(B* y,U i,U n){
        size_t largo=size_t(n)*s->stride,k=0;const auto donde=base+(long long)i*s->stride;
#if (defined(__APPLE__) || defined(__linux__)) && !defined(CORTA_PORTATIL)
        while(k<largo){auto a=::pread(fileno(archivo.get()),y+k,largo-k,off_t(donde+(long long)k));if(a<0 && errno==EINTR)continue;check(a>0,"No se pudo releer el WAV");k+=size_t(a);}
#else
        std::lock_guard g(uno);
#ifdef _WIN32
        check(!_fseeki64(archivo.get(),donde,SEEK_SET),"No se pudo releer el WAV");
#else
        check(!std::fseek(archivo.get(),long(donde),SEEK_SET),"No se pudo releer el WAV");
#endif
        check(std::fread(y+k,1,largo,archivo.get())==largo,"No se pudo releer el WAV");
#endif
    }
    void niveles(I* x,U i,U n)const{
        if(scales)scales->apply(x,i,n);
        if(compact)compact->apply(x,n);
        if(levels)levels->apply(x,n);
        if(afin)afin->apply(x,n);
        if(mapa)mapa->apply(x,i,n);
    }
    // Pasada en orden sobre el PCM original, para decidir un mapa.
    void recorrer(const affine::Stream::Visita& f){
        constexpr U lote=32768;std::unique_ptr<B[]> y(new B[lote*6]);std::unique_ptr<I[]> x(new I[2*lote]);
        U suma=0;
        for(U i=0;i<s->n;i+=lote){const U n=std::min(lote,s->n-i);crudo(y.get(),i,n);suma=crc(y.get(),n*s->stride,suma);unpack(y.get(),x.get(),int(n),s->stride);f(x.get(),int(i),int(n));}
        sumas.push_back(suma);
    }
    void agendar(int hilos,int umbral){
        namespace fi=petal::ruta::faro_indice;using namespace petal::ruta;
        constexpr int por_grupo=grupo/fi::paso;const int total=int((s->n+G-1)/G);
        constexpr U lote=16384;
        struct Taller{std::unique_ptr<B[]> y{new B[6*lote]};std::unique_ptr<I[]> x{new I[2*G]};};
        auto buscar=[&](Taller& t,int g,fi::Par* dst){
            const U i=U(g)*G,n=std::min(G,s->n-i);U c=0;
            for(U k=0;k<n;k+=lote){const U m=std::min(lote,n-k);crudo(t.y.get(),i+k,m);c=crc(t.y.get(),m*s->stride,c);unpack(t.y.get(),t.x.get()+2*k,int(m),s->stride);}
            niveles(t.x.get(),i,n);
            fi::firmas(t.x.get(),0,int(n),dst);
            return c;
        };
        interno::Votador v;agenda.n=int(s->n);agenda.hz=int(s->hz);agenda.grupos.reserve(total);
        auto anotar=[&](int g,const fi::Par* p,U c){
            const int inicio=g*grupo,n=int(std::min(G,s->n-U(inicio)));sum=g?U(crc32_combine(sum,c,size_t(n)*s->stride)):c;
            v.comenzar();
            for(int i=0,m=fi::cantidad(n);i<m;i++)for(int k=0;k<2;k++)if(p[i][k].clave)v.anotar(p[i][k].clave,inicio+p[i][k].posicion,inicio,k,int(s->hz)/4);
            auto z=v.cerrar(32);
            // Sin votos suficientes el grupo no se consulta: su lista no hace falta.
            int pico=0;for(auto& l:z)if(!l.empty())pico=std::max(pico,l.front().votos);
            if(pico<umbral)z=Listas{};
            agenda.grupos.push_back(std::move(z));
        };
        if(hilos<2 || total<4){
            Taller t;std::unique_ptr<fi::Par[]> p(new fi::Par[por_grupo]);
            for(int g=0;g<total;g++){const U c=buscar(t,g,p.get());anotar(g,p.get(),c);}
        }else{
            std::unique_ptr<fi::Par[]> p(new fi::Par[size_t(total)*por_grupo]);std::vector<U> sumas(total);std::atomic<int> k{0};
            auto tarea=[&]{Taller t;for(int g;(g=k.fetch_add(1,std::memory_order_relaxed))<total;)sumas[g]=buscar(t,g,p.get()+size_t(g)*por_grupo);};
            std::vector<std::future<void>> f;for(int i=1;i<std::min(total,hilos);i++)f.push_back(std::async(std::launch::async,tarea));
            tarea();for(auto& x:f)x.get();
            for(int g=0;g<total;g++)anotar(g,p.get()+size_t(g)*por_grupo,sumas[g]);
        }
        v.finalizar(agenda,32);
    }
    // La votación de «fuerte»: mira todas las muestras de cada grupo, no las firmas de faro. En orden.
    template<class Agenda>
    void votar(Agenda& a){
        namespace ru=petal::ruta;constexpr U lote=16384;
        std::unique_ptr<B[]> y(new B[6*lote]);std::unique_ptr<I[]> x(new I[2*G]);
        a.n=int(s->n);a.hz=int(s->hz);ru::interno::Votador v;
        for(U i=0;i<s->n;i+=G){
            const U n=std::min(G,s->n-i);
            for(U k=0;k<n;k+=lote){const U m=std::min(lote,n-k);crudo(y.get(),i+k,m);sum=crc(y.get(),m*s->stride,sum);unpack(y.get(),x.get()+2*k,int(m),s->stride);}
            niveles(x.get(),i,n);
            a.grupos.push_back(v.tomar(x.get(),int(i),int(i+n),a.hz/4,512,32,int(i)));
        }
        v.finalizar(a,32);
    }
    // Cada hilo pide una cita y la devuelve: nunca hay más que hilos.
    // El grupo cambia de dueño sin copiarse: el trabajo recibe a cambio un búfer libre.
    std::unique_ptr<Cita> tomar(std::unique_ptr<I[]>& audio,U pos){
        std::unique_ptr<Cita> c;
        {std::lock_guard g(llave);if(!libres.empty()){c=std::move(libres.back());libres.pop_back();}}
        if(!c){
            c=std::make_unique<Cita>();c->iniciar(int(s->n));c->grupo.reset(new I[2*G]);
            auto y=std::make_shared<std::vector<B>>(size_t(Cita::bloque+Cita::cola+2)*6);
            c->leer=[this,y](I* d,U i,U m){check(size_t(m)*6<=y->size(),"Pasaje más largo que el búfer");crudo(y->data(),i,m);unpack(y->data(),d,int(m),s->stride);niveles(d,i,m);};
        }
        c->grupo.swap(audio);c->inicio=int(pos);
        return c;
    }
    void dejar(std::unique_ptr<Cita> c){std::lock_guard g(llave);libres.push_back(std::move(c));}
};
}
