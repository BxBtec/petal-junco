// Lector por unidades: de corrido y con acceso aleatorio.
#include "unidades.hpp"
#include <cerrno>
struct Ruta{const char* nombre;size_t (*mesa)(int);int (*leer)(void*,const uint8_t*,size_t,int,int,uint32_t,uint8_t*);}; // igual que en lector/comun.hpp
#if defined(__x86_64__) && !defined(PETAL_SIN_SIMD)
extern const Ruta ruta_sse2,ruta_sse41,ruta_avx2;
static const Ruta& elegir(){
    static const Ruta& r=[]()->const Ruta&{
        const char* t=std::getenv("PETAL_SIMD");const std::string m=t?t:"";
        __builtin_cpu_init();
        const bool s=__builtin_cpu_supports("sse4.2") && __builtin_cpu_supports("pclmul"),a=s && __builtin_cpu_supports("avx2");
        if(a && (m.empty() || m=="avx2"))return ruta_avx2;
        if(s && (m.empty() || m=="avx2" || m=="sse41"))return ruta_sse41;
        return ruta_sse2;
    }();
    return r;
}
#elif defined(__aarch64__) && !defined(PETAL_SIN_SIMD)
extern const Ruta ruta_neon;static const Ruta& elegir(){return ruta_neon;}
#else
extern const Ruta ruta_escalar;static const Ruta& elegir(){return ruta_escalar;}
#endif
namespace unidades {
using onda::check;
#if defined(__APPLE__) || defined(__linux__)
void Salida::directo(const void* p,size_t k){
    for(const B* q=static_cast<const B*>(p);k;){const ssize_t m=::write(fileno(w.file.get()),q,k);if(m<0 && errno==EINTR)continue;check(m>0,"Error de escritura");q+=m;k-=size_t(m);}
}
Entrada::Entrada(onda::Reader& x):r(x){const long p=std::ftell(r.file.get());check(p>=0 && ::lseek(fileno(r.file.get()),off_t(p),SEEK_SET)==off_t(p),"No se pudo leer el archivo");}
size_t Entrada::hasta(void* p,size_t n){
    size_t t=0;while(t<n){const ssize_t m=::read(fileno(r.file.get()),static_cast<B*>(p)+t,n-t);if(m<0 && errno==EINTR)continue;check(m>=0,"No se pudo leer el archivo");if(!m)break;t+=size_t(m);}
    return t;
}
#else
void Salida::directo(const void* p,size_t k){w.write(p,k);}
Entrada::Entrada(onda::Reader& x):r(x){}
size_t Entrada::hasta(void* p,size_t n){const size_t t=std::fread(p,1,n,r.file.get());check(!std::ferror(r.file.get()),"No se pudo leer el archivo");return t;}
#endif
void Salida::poner(const void* p,size_t k){
    for(const B* q=static_cast<const B*>(p);k;){const size_t m=std::min(k,size_t(1<<14)-n);std::memcpy(b.get()+n,q,m);n+=m;q+=m;k-=m;if(n==1<<14)vaciar();}
}
constexpr size_t colchon=4096,sobra=256; // lo que el núcleo puede leer y escribir de más
static void revisar(const Cabecera& h){
    check(h.marca==marca,"No es un archivo de Junco por unidades");
    check(h.crc==onda::crc(&h,16),"Cabecera dañada");
    check(h.version==1 && h.N==pares_por_unidad,"Versión del formato desconocida");
    check((h.bits==16 || h.bits==24) && h.hz>=8000 && h.hz<=384000 && h.pares && h.pares<=onda::riff_max,"Formato de audio inválido");
}
// Memoria de trabajo del núcleo, en cero y alineada.
struct Mesa{
    const Ruta& r=elegir();std::unique_ptr<void,decltype(&std::free)> todo{nullptr,std::free};void* p=nullptr;
    explicit Mesa(int N){
        todo.reset(std::calloc(1,r.mesa(N)+64));check(bool(todo),"No alcanza la memoria");
        p=reinterpret_cast<void*>((reinterpret_cast<uintptr_t>(todo.get())+63)&~uintptr_t(63));
    }
    void abrir(const Cabecera& h,const B* b,size_t hay,U u,B* pcm){
        const int n=r.leer(p,b,hay,h.N,h.bits,u,pcm);
        check(n>=0 && U(n)==std::min<U>(h.N,h.pares-u*h.N),"Una unidad está dañada");
    }
};
static size_t largo(const B* b){U v;std::memcpy(&v,b,4);check((v&65535)==0x754a && v>>16>=3,"Una unidad está dañada");return size_t(v>>16)*4;}

bool reconocer(const char* ruta){
    onda::File f(std::fopen(ruta,"rb"),std::fclose);U m=0;
    return f && std::fread(&m,1,4,f.get())==4 && m==marca;
}
void descomprimir(const char* petal,onda::Writer& out){
    onda::Reader r(petal);Cabecera h;r.read(&h,sizeof h);revisar(h);
    const U paso=h.bits/4;const size_t salida=size_t(h.N)*paso,tope=salida+64,cabe=std::max<size_t>(32<<10,2*tope),lleno=std::max<size_t>(24<<10,salida);
    Mesa mesa(h.N);onda::Bytes b(cabe+colchon),s(lleno+sobra);
    onda::wave_header(out,h.hz,h.pares,paso);
    Salida sale(out);Entrada entra(r);size_t hay=0,en=0,ns=0;D audio=sizeof h;bool fin=false;
    for(U i=0,u=0;i<h.pares;i+=h.N,u++){
        if(hay-en<tope && !fin){
            std::memmove(b.data(),b.data()+en,hay-en);hay-=en;en=0;
            const size_t k=entra.hasta(b.data()+hay,cabe-hay);fin=k<cabe-hay;hay+=k;
            if(fin)std::memset(b.data()+hay,0,colchon);
        }
        check(hay-en>=12,"Entrada incompleta");
        const size_t z=largo(b.data()+en);check(z<=hay-en,"Entrada incompleta");
        mesa.abrir(h,b.data()+en,hay-en,u,s.data()+ns);
        en+=z;audio+=z;ns+=size_t(std::min<U>(h.N,h.pares-i))*paso;
        if(ns+salida>lleno){sale.directo(s.data(),ns);ns=0;}
    }
    sale.directo(s.data(),ns);
    check(!std::fseek(r.file.get(),long(audio),SEEK_SET),"No se pudo leer el archivo");
    onda::cola::terminar(r);
}

struct Lector::Estado{
    onda::Reader r;Cabecera h;D total=0,fin=0;onda::Bytes etiquetas,junto,pcm;
    std::vector<D> lugar;std::vector<bool> bien;U faltan=0,activa=UINT32_MAX;Mesa mesa{int(pares_por_unidad)};
    explicit Estado(const char* ruta):r(ruta){
        r.read(&h,sizeof h);revisar(h);
        FILE* f=r.file.get();
        check(!std::fseek(f,0,SEEK_END),"No se pudo medir el archivo");const long t=std::ftell(f);check(t>0,"No se pudo medir el archivo");total=D(t);
        const U k=(h.pares+h.N-1)/h.N;
        check((total-sizeof h)/12>=k,"Entrada incompleta"); // antes de reservar memoria por lo que diga la cabecera
        lugar.reserve(size_t(k)+1);D p=sizeof h;
        for(U u=0;u<k;u++){B c[4];lugar.push_back(p);leer_en(p,c,4);p+=largo(c);check(p<=total,"Entrada incompleta");}
        lugar.push_back(fin=p);
        check(!std::fseek(f,long(fin),SEEK_SET),"No se pudo leer el archivo");
        etiquetas=onda::cola::leer(r);
        bien.assign(k,false);faltan=k;pcm.resize(size_t(h.N)*(h.bits/4)+sobra);
    }
    void leer_en(D p,void* d,size_t n){
#if defined(__APPLE__) || defined(__linux__)
        for(B* q=static_cast<B*>(d);n;){const ssize_t k=::pread(fileno(r.file.get()),q,n,off_t(p));if(k<0 && errno==EINTR)continue;check(k>0,"Entrada incompleta");q+=k;p+=D(k);n-=size_t(k);}
#else
        check(!std::fseek(r.file.get(),long(p),SEEK_SET) && std::fread(d,1,n,r.file.get())==n,"Entrada incompleta");
#endif
    }
};
Lector::Lector(const char* ruta):e(std::make_unique<Estado>(ruta)){}
Lector::~Lector()=default;
const Cabecera& Lector::cabecera()const{return e->h;}
D Lector::bytes()const{return e->total;}
D Lector::audio()const{return e->fin;}
const onda::Bytes& Lector::etiquetas()const{return e->etiquetas;}
bool Lector::verificado()const{return !e->faltan;}
void Lector::leer(U inicio,U cantidad,void* destino){
    auto& s=*e;const auto& h=s.h;const U N=h.N,paso=h.bits/4;
    check(inicio<=h.pares && cantidad<=h.pares-inicio && (destino || !cantidad),"Posición fuera de la pista");
    if(!cantidad)return;
    B* d=static_cast<B*>(destino);const U ultima=(inicio+cantidad-1)/N;U desde=0,hasta=0; // unidades que ya están en `junto`
    for(U u=inicio/N;u<=ultima;u++){
        if(u!=s.activa){
            if(u>=hasta){ // de a 16 unidades por pedido al disco
                desde=u;hasta=std::min(ultima+1,u+16);const size_t n=size_t(s.lugar[hasta]-s.lugar[desde]);
                s.junto.resize(n+colchon);s.leer_en(s.lugar[desde],s.junto.data(),n);std::memset(s.junto.data()+n,0,colchon);
            }
            s.activa=UINT32_MAX;const B* b=s.junto.data()+(s.lugar[u]-s.lugar[desde]);const size_t z=size_t(s.lugar[u+1]-s.lugar[u]);
            check(largo(b)==z,"El archivo cambió. Volvé a abrirlo.");
            s.mesa.abrir(h,b,z,u,s.pcm.data());s.activa=u;
            if(!s.bien[u]){s.bien[u]=true;s.faltan--;}
        }
        const U base=u*N,a=std::max(inicio,base)-base,n=std::min(inicio+cantidad,std::min(h.pares,base+N))-base-a;
        std::memcpy(d,s.pcm.data()+size_t(a)*paso,size_t(n)*paso);d+=size_t(n)*paso;
    }
}
}
