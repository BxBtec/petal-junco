// Lector incremental del contenedor PETAL v4. Comparte el descodificador
// de residuos del núcleo. El índice se deduce de los tamaños y los motivos.
#include "Flujo.hpp"
#define PETAL_UNISONO
#define PETAL_UNISONO_RESTA
#define PETAL_UNISONO_PRISMA
#include "nucleo/onda/modos.hpp"
#include "nucleo/onda/ganancia.hpp"
#include "nucleo/onda/alfabeto.hpp"
#include "nucleo/onda/alfabeto16.hpp"
#include "nucleo/onda/afines.hpp"
#include "nucleo/onda/repeticion.hpp"
#include "nucleo/picos/curvas.hpp"
#include "cola.hpp"
#if defined(__APPLE__)
#define MARCA_DE_TIEMPO st_mtimespec
#else
#define MARCA_DE_TIEMPO st_mtim
#endif

namespace junco {
using namespace onda;
constexpr U sector = 2048;
static_assert(G % sector == 0);

struct Grupo {
    long offset;
    U payload, crcMotivos, crcPCM = 0;
    bool visto = false;
    std::vector<U> necesita;
};

// Sólo se retienen los sectores citados por otro grupo, en el dominio de
// predicción anterior a la restauración de amplitudes. Nunca un WAV lineal.
struct Sector {
    U ultimo = 0;
    std::unique_ptr<B[]> datos;
};

struct Flujo::Estado {
    Reader r;
    struct stat archivo{};
    uint64_t audio=0;
    Bytes etiquetas;
    U hz, n, esperado, flags, indicador, stride, paso;
    U activo = UINT32_MAX, expandidos = 0, vistos = 0, cursorGanancia = 0;
    bool memoria, anterior, completo = false, fallo = false;
    Bytes meta;
    MapDecoder mapa;
    alphabet::Decoder alfabeto;
    affine::Decoder niveles;
    density::Reader16 densidad;
    std::unique_ptr<petal::LectorGanancias> ganancias;
    Job job;
    std::vector<Grupo> grupos;
    std::vector<Sector> sectores;
    std::vector<U> vivos;
    std::vector<B> pendientes;

    U largo(U g) const { return std::min(G, n - g*G); }

    explicit Estado(const char *ruta) : r(ruta) {
        check(!fstat(fileno(r.file.get()), &archivo) && S_ISREG(archivo.st_mode),
              "Se requiere un archivo PETAL local.");
        U h[7];
        r.read(h, sizeof(h));
        hz=h[2]; n=h[3]; esperado=h[4]; flags=h[5]&11;
        stride=(h[5]&4)?4:6;
        indicador=h[5]&~48u;
        memoria=h[5]&48; anterior=h[5]&16;
        paso=indicador==picos::marca?4:stride;
        U longitud=h[6], suma=r.word();
        check(h[0]==0x41544550u && h[1]==0x0000044cu, "Firma PETAL o versión inválida");
        check(hz>=8000 && hz<=384000 && n && n<=riff_max, "Descripción de audio inválida");
        check((h[5]&48)!=48 && (indicador<=4 || indicador==6 || indicador==8 ||
              indicador==12 || indicador==picos::marca) && longitud<=(16u<<20) &&
              bool(longitud)==bool(flags), "Metadatos PETAL no admitidos");
        meta.resize(longitud);
        r.read(meta.data(),longitud);
        check(crc(meta.data(),longitud,crc(h,sizeof(h)))==suma, "Cabecera PETAL dañada");
        if(indicador==8) niveles.init(meta,n);
        if(indicador==12) densidad.init(meta);
        if(flags==1) mapa.init(meta,n);
        if(flags==3) alfabeto.init(meta);
        if(flags==2) reiniciarGanancias();
        grupos.resize((n+G-1)/G);
        pendientes.resize(grupos.size());
        if(memoria) sectores.resize((n+sector-1)/sector);
        for(U g=0;g<grupos.size();++g){
            auto& d=grupos[g];
            d.offset=std::ftell(r.file.get());
            d.payload=memoria?music::load(r,job.refs,anterior):r.word();
            d.crcMotivos=crc(job.refs.data(),job.refs.size());
            check(d.offset>=0 && d.payload>=8 && d.payload<=largo(g)*6+4,
                  "Tamaño de grupo inválido");
            if(!job.refs.empty()) indexar(g);
            check(!std::fseek(r.file.get(),4L+d.payload,SEEK_CUR),"No se pudo indexar la pista");
        }
        long fin=std::ftell(r.file.get());
        check(fin>=0 && fin<=archivo.st_size,"El archivo está incompleto");
        audio=uint64_t(fin);
        etiquetas=onda::cola::leer(r);
    }

    // Un fundido breve también puede citar el enlace de la ventana previa.
    void indexar(U g) {
        music::DatosEnlaces datos(job.refs);
        View v{datos.data.data(),0,datos.bits};
        memoria::Link previo[2];
        U pos=g*G;
        auto agregar=[&](const memoria::Link& link,U i,U len) {
            for(int j=0;j<link.k;++j){
                U a=pos+i-link.delay[j], fin=std::min(pos,a+len);
                for(U k=a/sector;k*sector<fin;k++){
                    if(sectores[k].ultimo!=g) grupos[g].necesita.push_back(k);
                    sectores[k].ultimo=g;
                }
            }
        };
        for(U i=0;i<largo(g);i+=datos.step){
            U m=std::min(U(datos.step),largo(g)-i);
            for(int c=0;c<2;c++){
                auto ref=music::parse(v,pos+i);
                agregar(ref,i,m);
                if(datos.fade) agregar(previo[c],i,std::min(m,U(datos.fade)));
                previo[c]=ref;
            }
        }
        check(v.n==v.limit,"Sobran datos de motivos");
    }

    // En Junco es frecuente que ambos canales usen un único retardo.
    // Operar sobre tramos disjuntos permite vectorizar la suma. Con PCM16,
    // los bits altos de la predicción no afectan los 16 bits de la salida.
    template<class M, class T>
    static void sumar(I *__restrict dst, const M *__restrict src, int n, int a, int b) {
        for(int i=0;i<2*n;i+=2) {
            I l=src[i], r=src[i+1];
            if(a!=2048 || b!=2048){
                I medio=I(U(l)+U(r))>>1, lado=I(U(l)-U(r));
                I m=I((T(1024)+T(a)*T(medio))>>11);
                I s=I((T(1024)+T(b)*T(lado))>>11);
                r=I(U(m)-U(s>>1)); l=I(U(r)+U(s));
            }
            constexpr U ancho=sizeof(T)==4 ? 4 : 6;
            dst[i]=music::wrap(U(dst[i])+U(l),ancho);
            dst[i+1]=music::wrap(U(dst[i+1])+U(r),ancho);
        }
    }

    template<class M>
    void restaurar(U g) {
        auto x=job.audio.get();
        int pos=int(g*G), m=int(largo(g));
        music::DatosEnlaces datos(job.refs);
        View v{datos.data.data(),0,datos.bits};
        memoria::Link previo[2];
        auto leer=[&](int p,int c) -> I {
            auto valor=[&](auto par) {
                return c? I(U(par[0])-U(par[1])) : I(U(par[0])+U(par[1]))>>1;
            };
            if(p>=pos) return valor(x+2*(p-pos));
            auto& s=sectores[p/sector];
            check(bool(s.datos),"Falta una referencia musical");
            return valor(reinterpret_cast<const M*>(s.datos.get())+2*(p%sector));
        };
        for(int i=0;i<m;i+=datos.step){
            memoria::Link ref[2]={music::parse(v,pos+i),music::parse(v,pos+i)};
            int fin=std::min(m,i+datos.step);
            if(!ref[0].k && !ref[1].k) fin=std::min(fin,i+datos.fade);
            if(!datos.exact && !datos.fade && ref[0].k==1 && ref[1].k==1 &&
               ref[0].delay[0]==ref[1].delay[0] && ref[0].delay[0]>=16){
                int d=ref[0].delay[0];
                for(int a=i;a<fin;){
                    int p=pos+a-d;
                    int n=std::min(d,fin-a);
                    auto aplicar=[&](auto src){
                        int u=ref[0].gain[0],v=ref[1].gain[0];
                        using S=std::remove_cvref_t<decltype(src[0])>;
                        if(stride==4) sumar<S,U>(x+2*a,src,n,u,v);
                        else sumar<S,L>(x+2*a,src,n,u,v);
                    };
                    if(p>=pos) aplicar(x+2*(a-d));
                    else {
                        auto& s=sectores[p/sector];
                        check(bool(s.datos),"Falta una referencia musical");
                        n=std::min(n,int(sector-p%sector));
                        aplicar(reinterpret_cast<const M*>(s.datos.get())+2*(p%sector));
                    }
                    a+=n;
                }
                continue;
            }
            for(int a=i;a<fin;a++){
                auto [l,r]=datos.exact?molde::blend(ref,previo,pos+a,a-i,datos.fade,leer)
                                      :music::blend(ref,previo,pos+a,a-i,datos.fade,leer);
                x[2*a]=music::wrap(U(x[2*a])+l,stride);
                x[2*a+1]=music::wrap(U(x[2*a+1])+r,stride);
            }
            if(datos.fade) std::copy_n(ref,2,previo);
        }
        check(v.n==v.limit,"Sobran datos de motivos");
    }

    void soltar(U g) {
        std::erase_if(vivos,[&](U k){
            auto& s=sectores[k];
            if(s.ultimo+2>=g && k*sector<g*G) return false;
            s.datos.reset();
            return true;
        });
    }

    void expandir(U g) {
        auto& d=grupos[g];
        check(!std::fseek(r.file.get(),d.offset,SEEK_SET),"Error al buscar el grupo");
        U bytes=memoria?music::load(r,job.refs,anterior):r.word();
        check(bytes==d.payload && crc(job.refs.data(),job.refs.size())==d.crcMotivos,
              "Cambió la pista durante la lectura");
        job.load(r,largo(g),bytes);
        job.expand(largo(g),stride); // comprueba el CRC antes de entregar muestras
        ++expandidos;
        if(!memoria) return;
        if(!job.refs.empty()){
            if(stride==4) restaurar<int16_t>(g);
            else restaurar<I>(g);
        }
        // Si se saltó hacia atrás pueden seguir en memoria fuentes más
        // recientes necesarias para el destino. Sólo liberar las vencidas.
        std::erase_if(vivos,[&](U k){
            // Dos grupos de margen para retroceder diez segundos a 44/48 kHz.
            if(sectores[k].ultimo+2>=g) return false;
            sectores[k].datos.reset();
            return true;
        });
        for(U i=0;i<largo(g);i+=sector){
            U k=(g*G+i)/sector;
            auto& s=sectores[k];
            if(!s.ultimo || s.datos) continue;
            auto guardar=[&]<class M>() {
                s.datos.reset(new B[2*sector*sizeof(M)]);
                std::copy_n(job.audio.get()+2*i,2*std::min(sector,largo(g)-i),
                            reinterpret_cast<M*>(s.datos.get()));
            };
            if(stride==4) guardar.template operator()<int16_t>();
            else guardar.template operator()<I>();
            vivos.push_back(k);
        }
    }

    void reiniciarGanancias() {
        ganancias=std::make_unique<petal::LectorGanancias>();
        check(ganancias->iniciar(meta.data(),meta.size(),int(n)),"Descripción de rejilla inválida");
        cursorGanancia=0;
    }

    void presentar(U g) {
        I *x=job.audio.get();
        U pos=g*G, m=largo(g);
        if(flags==1) for(U j=0;j<m;j+=N) mapa.restore(x+2*j,pos+j,std::min(m-j,U(N)));
        if(flags==3) alfabeto.restore(x,m);
        if(indicador==8) niveles.restore(x,pos,m);
        if(indicador==12) densidad.restore(x,m);
        if(flags==2){
            // En este perfil sólo la rejilla es secuencial. Saltar sus
            // metadatos no requiere reconstruir los grupos de audio omitidos.
            if(cursorGanancia>g) reiniciarGanancias();
            while(cursorGanancia<g){
                petal::LectorGanancias::Ventana v;
                check(ganancias->separar(v,cursorGanancia*G,largo(cursorGanancia)),
                      "Mapa de ganancias dañado");
                ++cursorGanancia;
            }
            check(ganancias->restaurar(x,pos,m),"Error al restaurar amplitudes");
            ++cursorGanancia;
        }
        if(indicador==picos::marca) for(U i=0;i<2*m;i++) x[i]=picos::recortar(x[i]);
        pack(x,job.body(),m,paso);
        auto& d=grupos[g];
        U suma=crc(job.body(),m*paso);
        check(!d.visto || d.crcPCM==suma,"Cambió el PCM de un grupo");
        if(!d.visto){
            d.visto=true;
            d.crcPCM=suma;
            if(++vistos==grupos.size()){
                U total=0;
                for(U i=0;i<grupos.size();i++)
                    total=U(crc32_combine(total,grupos[i].crcPCM,largo(i)*paso));
                check(total==esperado,"Falló el CRC del PCM final");
                completo=true;
            }
        }
    }

    bool cargar(U g,const std::atomic<uint64_t> *serie,uint64_t pedido) {
        if(g==activo) return true;
        auto cancelado=[&]{return serie && serie->load()!=pedido;};
        U previo=activo;
        activo=UINT32_MAX;
        struct stat actual{};
        check(!fstat(fileno(r.file.get()),&actual) && actual.st_size==archivo.st_size &&
              actual.MARCA_DE_TIEMPO.tv_sec==archivo.MARCA_DE_TIEMPO.tv_sec &&
              actual.MARCA_DE_TIEMPO.tv_nsec==archivo.MARCA_DE_TIEMPO.tv_nsec,
              "El archivo cambió. Volvé a abrirlo.");
        if(memoria){
            // Calcular el cierre de las referencias faltantes en orden inverso.
            // Los enlaces son estrictamente al pasado. No hay recursión.
            if(g<previo) soltar(g);
            std::fill_n(pendientes.begin(),g+1,0);
            pendientes[g]=1;
            U primero=g;
            for(int j=int(g);j>=int(primero);--j) if(pendientes[j]){
                for(U k:grupos[j].necesita) if(!sectores[k].datos){
                    U fuente=k*sector/G;
                    pendientes[fuente]=1;
                    primero=std::min(primero,fuente);
                }
            }
            for(U j=primero;j<g;++j) if(pendientes[j]){
                if(cancelado()) return false;
                expandir(j);
            }
        }
        if(cancelado()) return false;
        expandir(g);
        presentar(g);
        activo=g;
        return true;
    }
};

Flujo::Flujo(const char *ruta):e(std::make_unique<Estado>(ruta)){}
Flujo::~Flujo()=default;
uint32_t Flujo::hz() const {return e->hz;}
uint32_t Flujo::pares() const {return e->n;}
uint32_t Flujo::paso() const {return e->paso;}
uint64_t Flujo::bytes() const {return e->archivo.st_size;}
uint64_t Flujo::audio() const {return e->audio;}
const std::vector<unsigned char>& Flujo::etiquetas() const {return e->etiquetas;}
uint32_t Flujo::expansiones() const {return e->expandidos;}
bool Flujo::verificado() const {return e->completo;}
bool Flujo::leer(U inicio,U cantidad,void *pcm,const std::atomic<uint64_t> *serie,uint64_t pedido) {
    check(!e->fallo,"Reabrí el archivo para volver a comprobarlo.");
    check(inicio<=e->n && cantidad<=e->n-inicio && (pcm || !cantidad),"Posición fuera de la pista");
    auto destino=static_cast<B*>(pcm);
    while(cantidad){
        try {
            if(!e->cargar(inicio/G,serie,pedido)) return false;
        } catch(...) {
            e->fallo=true;
            throw;
        }
        U desde=inicio%G, m=std::min(cantidad,G-desde);
        std::memcpy(destino,e->job.body()+desde*e->paso,m*e->paso);
        inicio+=m;
        cantidad-=m;
        destino+=m*e->paso;
    }
    return true;
}
}
