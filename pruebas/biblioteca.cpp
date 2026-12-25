// Pruebas de la biblioteca: ida y vuelta de las señales sintéticas, acceso aleatorio, hilos y etiquetas.
//   biblioteca todo carpeta huellas.txt     corre todo y compara las huellas de los archivos
//   biblioteca huellas carpeta              imprime las huellas
//   biblioteca senal nombre salida.wav      escribe una señal
//   biblioteca nombres
#include "senales.hpp"
#include "../codec/junco.h"
#include "../codec/zlib/zlib.h"
#include <atomic>
#include <map>
#include <mutex>
#include <set>
#include <thread>
#include <unistd.h>
#if defined(__GLIBC__)
#include <malloc.h>
#endif
using namespace pruebas;
static const U N=4096,G=N*64;
// Los dos primeros son del formato compacto; el resto, por unidades.
static const char* const perfiles[]={"compacto","compacto-fuerte","minimo","rapido","medio","normal","fuerte"};static const int P=7;
static bool por_unidades(const std::string& p){return p.rfind("compacto",0)!=0;}
static std::string dir;static std::mutex llave;static std::atomic<int> fallas{0},casos{0};
static void anotar(const std::string& m){std::lock_guard g(llave);std::fprintf(stderr,"FALLA: %s\n",m.c_str());fallas++;}
template<class F> static void caso(const std::string& n,F&& f){casos++;try{f();}catch(const std::exception& e){anotar(n+": "+e.what());}}
static std::string arch(const std::string& n){return dir+"/"+n;}
struct Lector{
    junco_lector* l;char e[JUNCO_ERROR]="";explicit Lector(const std::string& r):l(junco_abrir(r.c_str(),e)){exigir(l,"no abre: "+std::string(e));}
    Lector(const Lector&)=delete;~Lector(){junco_cerrar(l);}
    Bytes leer(U i,U n){Bytes b(size_t(n)*(junco_describir(l).bits/4));exigir(junco_leer(l,i,n,b.data(),e),"no lee: "+std::string(e));return b;}
};
static void igual(const Bytes& a,const Bytes& todo,size_t desde,const char* que){exigir(a.size()<=todo.size()-desde && std::equal(a.begin(),a.end(),todo.begin()+long(desde)),que);}
static void comprimir(const std::string& w,const std::string& p,const char* perfil,int hilos){
    char e[JUNCO_ERROR]="";std::remove(p.c_str());exigir(junco_comprimir(w.c_str(),p.c_str(),perfil,hilos,e),std::string("no comprime: ")+e);
}
static U palabra(const Bytes& b,size_t i){return b[i]|(U(b[i+1])<<8)|(U(b[i+2])<<16)|(U(b[i+3])<<24);}
static void flotar(junco_lector* l,const Senal& s,U i,U n){
    char e[JUNCO_ERROR]="";std::vector<float> a(n),b(n);exigir(junco_leer_float(l,i,n,a.data(),b.data(),e),std::string("no lee en float: ")+e);
    const double p=double(1<<(s.bits-1));for(U k=0;k<n;k++)exigir(double(a[k])*p==s.x[2*size_t(i+k)] && double(b[k])*p==s.x[2*size_t(i+k)+1],"el float no es exacto");
}
// Posiciones al azar, hacia atrás y a caballo de los grupos, todo contra el PCM original.
static void saltos(const std::string& p,const Senal& s,const Bytes& pcm,D semilla,int veces){
    Lector l(p);Azar r(semilla);const U n=s.pares(),k=U(s.bits/4);
    auto mirar=[&](U i,U m){m=std::min(m,n-i);if(r.menor(3))igual(l.leer(i,m),pcm,size_t(i)*k,"el acceso aleatorio no coincide");else flotar(l.l,s,i,m);};
    for(int j=0;j<veces;j++)mirar(r.menor(n),1+r.menor(j%7?5000:300000));
    for(U g=(n-1)/G*G;g;g-=G)mirar(g-std::min(g,1+r.menor(700)),1400); // del final al comienzo
    mirar(0,1);mirar(n-1,1);
    Bytes b(1);exigir(junco_leer(l.l,n,0,b.data(),l.e),"la lectura vacía al final tiene que andar");
    exigir(!junco_leer(l.l,n,1,nullptr,l.e) && l.e[0],"leer fuera de la obra tiene que fallar");
    float f;l.e[0]=0;exigir(!junco_leer_float(l.l,1,UINT32_MAX,&f,&f,l.e) && l.e[0],"el float fuera de la obra tiene que fallar");
    mirar(n/2,1000); // un pedido mal hecho no arruina al lector
}
struct Resultado{std::string linea;U marcas=0;};
static std::map<std::string,Resultado> huellas;
static void ida_y_vuelta(const Receta& receta,const char* perfil){
    const std::string id=receta.nombre+"."+perfil,w=arch(id+".wav"),p=arch(id+".petal"),q=arch(id+".3.petal"),v=arch(id+".leido.wav");
    const Senal s=armar(receta);const Bytes wav=s.wav(),pcm=s.pcm();escribir_archivo(w,wav);char e[JUNCO_ERROR]="";
    comprimir(w,p,perfil,1);const Bytes z=leer_archivo(p);comprimir(w,q,perfil,3);exigir(z==leer_archivo(q),"el archivo cambia con la cantidad de hilos");
    for(int h:{1,3}){std::remove(v.c_str());exigir(junco_descomprimir(p.c_str(),v.c_str(),h,e),std::string("no descomprime: ")+e);exigir(wav==leer_archivo(v),"el WAV leído no es idéntico");}
    std::remove(v.c_str());std::remove(q.c_str());std::remove(w.c_str());
    {
        Lector l(p);const auto d=junco_describir(l.l);exigir(d.hz==s.hz && int(d.bits)==s.bits && d.pares==s.pares() && d.bytes_archivo==z.size() && d.bytes_audio==z.size() && d.formato==(por_unidades(perfil)?JUNCO_UNIDADES:JUNCO_COMPACTO),"descripción incorrecta");
        exigir(!junco_verificado(l.l),"verificado antes de leer");Azar r(7);
        for(U i=0;i<d.pares;){const U m=std::min(d.pares-i,1+r.menor(90000));igual(l.leer(i,m),pcm,size_t(i)*(d.bits/4),"la lectura en orden no coincide");i+=m;}
        exigir(junco_verificado(l.l),"no se verificó el CRC del PCM");flotar(l.l,s,0,std::min(d.pares,20000u));
    }
    saltos(p,s,pcm,z.size(),24);
    char t[160];std::snprintf(t,sizeof t,"%s %s %08x %08x",receta.nombre.c_str(),perfil,U(crc32_z(0,wav.data(),wav.size())),U(crc32_z(0,z.data(),z.size())));
    {std::lock_guard g(llave);huellas[id]={t,por_unidades(perfil)?0xffffffffu:palabra(z,20)};}
    std::remove(p.c_str());
}
static void en_paralelo(int hilos,int n,const std::function<void(int)>& f){
    std::atomic<int> k{0};std::vector<std::thread> t;for(int i=0;i<hilos;i++)t.emplace_back([&]{for(int j;(j=k++)<n;)f(j);});for(auto& x:t)x.join();
}
static Receta buscar(const std::string& n){for(auto& r:recetas())if(r.nombre==n)return r;throw std::runtime_error("no existe la señal "+n);}
static void hilos(){
    // Varias obras y perfiles a la vez en el mismo proceso: los mismos bytes que de a una.
    std::vector<std::string> w;std::vector<Bytes> solo;std::vector<Senal> s;const char* nombres[]={"volumenes16","afin0","alfabeto24","bucle24","rejilla16","largo700001_24"};
    for(auto n:nombres){s.push_back(armar(buscar(n)));w.push_back(arch(std::string("par_")+n+".wav"));escribir_archivo(w.back(),s.back().wav());
        for(auto p:{"compacto","normal"}){const auto z=arch("solo.petal");comprimir(w.back(),z,p,1);solo.push_back(leer_archivo(z));}}
    en_paralelo(8,48,[&](int j){caso("compresión en paralelo",[&]{const int c=j%12;const auto z=arch("par"+std::to_string(j)+".petal");comprimir(w[size_t(c/2)],z,c%2?"normal":"compacto",1+j%3);exigir(leer_archivo(z)==solo[size_t(c)],"cambiaron los bytes");});});
    // Dos lectores (y ocho) del mismo archivo en hilos distintos.
    for(size_t o=0;o<s.size();o++){const Bytes pcm=s[o].pcm();
        for(size_t f:{0,1})for(int h:{2,8}){const auto z=arch("comun.petal");escribir_archivo(z,solo[2*o+f]);en_paralelo(h,h,[&](int j){caso(std::string("lectores a la vez en ")+nombres[o],[&]{saltos(z,s[o],pcm,D(j)+100,16);});});}}
}
using Campos=std::vector<std::pair<std::string,Bytes>>;
static bool etiquetar(const std::string& p,const Campos& c,char* e){std::vector<junco_campo> v;for(auto& x:c)v.push_back({x.first.c_str(),x.second.data(),x.second.size()});return junco_etiquetar(p.c_str(),v.data(),v.size(),e);}
static Bytes texto(const char* s){return Bytes(s,s+std::strlen(s));}
static void etiquetas(const char* perfil){
    const Senal s=armar(buscar("largo266241_16"));const auto w=arch("e.wav"),p=arch("e.petal");escribir_archivo(w,s.wav());comprimir(w,p,perfil,1);
    const Bytes z=leer_archivo(p),pcm=s.pcm();char e[JUNCO_ERROR]="";
    auto comparar=[&](const Campos& c){
        Lector l(p);exigir(junco_etiquetas(l.l)==c.size(),"cantidad de etiquetas");
        for(size_t i=0;i<c.size();i++){const char* k;const uint8_t* v;size_t nk,nv;exigir(junco_etiqueta(l.l,i,&k,&nk,&v,&nv) && std::string(k,nk)==c[i].first && Bytes(v,v+nv)==c[i].second,"la etiqueta "+c[i].first+" no vuelve igual");}
        const char* k;const uint8_t* v;size_t nk,nv;exigir(!junco_etiqueta(l.l,c.size(),&k,&nk,&v,&nv),"una etiqueta de más");
        const auto d=junco_describir(l.l);exigir(d.bytes_audio==z.size() && d.bytes_archivo==leer_archivo(p).size(),"tamaños con etiquetas");
        igual(l.leer(0,s.pares()),pcm,0,"las etiquetas cambiaron el audio");exigir(junco_verificado(l.l),"sin verificar");
        const Bytes t=leer_archivo(p);exigir(std::equal(z.begin(),z.end(),t.begin()),"las etiquetas tocaron los grupos");
    };
    Azar r(5);Bytes tapa(3000000);for(auto& b:tapa)b=B(r());
    Campos uno={{"TITLE",texto("Ñandú, «el éxito» 🎵 日本")},{"ARTIST",texto("")},{"ARTIST",texto("a=b\nc")},{"COVER",tapa},{"X}",Bytes{0,255,0}}};
    caso("etiquetas",[&]{exigir(etiquetar(p,uno,e),e);comparar(uno);});
    caso("reemplazo de etiquetas",[&]{Campos dos={{"ALBUM",texto("otro")}};exigir(etiquetar(p,dos,e),e);comparar(dos);const Bytes a=leer_archivo(p);exigir(etiquetar(p,dos,e) && a==leer_archivo(p),"repetir las etiquetas cambia el archivo");});
    caso("quitar etiquetas",[&]{exigir(etiquetar(p,{},e),e);exigir(leer_archivo(p)==z,"sin etiquetas el archivo no vuelve al original");comparar({});});
    auto rechazar=[&](const char* n,const Campos& c){caso(n,[&]{e[0]=0;exigir(!etiquetar(p,c,e) && e[0],"se aceptó");exigir(leer_archivo(p)==z,"el archivo cambió");exigir(::access((p+".nuevo").c_str(),F_OK),"quedó el archivo temporal");});};
    rechazar("clave en minúsculas",{{"title",texto("x")}});rechazar("clave vacía",{{"",texto("x")}});rechazar("clave con igual",{{"A=B",texto("x")}});rechazar("clave fuera de ASCII",{{"AÑO",texto("x")}});
    rechazar("etiquetas de más de 16 MiB",{{"COVER",Bytes((16u<<20)-5)}});
    caso("etiquetas de 16 MiB justos",[&]{Campos g={{"COVER",Bytes((16u<<20)-11)}};exigir(etiquetar(p,g,e),e);comparar(g);exigir(etiquetar(p,{},e),e);});
    // Colas dañadas. El CRC se recalcula cuando lo que se prueba es otra cosa.
    auto cola=[&](U marca,U version,U largo,const Bytes& c,bool bien=true){Bytes b;poner(b,marca,4);poner(b,version,4);poner(b,largo,4);b.insert(b.end(),c.begin(),c.end());poner(b,U(crc32_z(0,b.data(),b.size()))^U(!bien),4);return b;};
    const U J=0x4741544a;Bytes c;poner(c,1,2);poner(c,3,4);c.push_back('A');for(B b:{1,2,3})c.push_back(b);
    auto mala=[&](const char* n,const Bytes& b,const char* parte){caso(n,[&]{
        Bytes t=z;t.insert(t.end(),b.begin(),b.end());const auto q=arch("cola.petal"),v=arch("cola.wav");escribir_archivo(q,t);e[0]=0;
        junco_lector* l=junco_abrir(q.c_str(),e);const std::string m=e;if(l)junco_cerrar(l);exigir(!l,"la biblioteca la aceptó");exigir(m.find(parte)!=m.npos,"mensaje inesperado: "+m);
        e[0]=0;std::remove(v.c_str());exigir(!junco_descomprimir(q.c_str(),v.c_str(),1,e) && std::string(e)==m,"el otro lector dice otra cosa: "+std::string(e));exigir(::access(v.c_str(),F_OK),"quedó el WAV a medias");
        exigir(!junco_etiquetar(q.c_str(),nullptr,0,e) && leer_archivo(q)==t,"se reescribió un archivo dañado");});};
    {Bytes t=z,b=cola(J,1,U(c.size()),c);t.insert(t.end(),b.begin(),b.end());escribir_archivo(p,t);caso("cola armada a mano",[&]{Lector x(p);exigir(junco_etiquetas(x.l)==1,"no se leyó");});escribir_archivo(p,z);}
    mala("cola de una versión futura",cola(J,2,U(c.size()),c),"Versión de etiquetas");mala("cola con CRC malo",cola(J,1,U(c.size()),c,false),"dañadas");
    mala("cola con otra marca",cola(J+1,1,U(c.size()),c),"sobrantes");mala("cola con largo de más",cola(J,1,U(c.size())+1,c),"incompletas");mala("cola con largo enorme",cola(J,1,0xfffffff0u,c),"incompletas");
    {const Bytes b=cola(J,1,U(c.size()),c);for(size_t k=1;k<b.size();k++)mala("cola truncada",Bytes(b.begin(),b.begin()+long(k)),"");Bytes d=b;d.push_back(0);mala("cola con un byte de más",d,"incompletas");}
    Bytes q=c;q[2]=200;mala("valor más largo que la cola",cola(J,1,U(q.size()),q),"mal formadas");q=c;q[0]=255;q[1]=255;mala("clave más larga que la cola",cola(J,1,U(q.size()),q),"mal formadas");
    q=c;q[0]=0;mala("clave de largo cero",cola(J,1,U(q.size()),q),"mal formadas");q=c;q[6]='a';mala("clave en minúsculas",cola(J,1,U(q.size()),q),"mal formadas");q=c;q[5]=255;mala("valor de 4 GiB",cola(J,1,U(q.size()),q),"mal formadas");
}
int main(int argc,char** argv){
#if defined(__GLIBC__)
    malloc_trim(0); // con ASan nadie más inicia la memoria de glibc, y hacerlo desde varios hilos a la vez la rompe
#endif
    const std::string a=argc>1?argv[1]:"";
    try{
        if(a=="nombres"){for(auto& r:recetas())std::puts(r.nombre.c_str());return 0;}
        if(a=="senal" && argc==4){escribir_archivo(argv[3],armar(buscar(argv[2])).wav());return 0;}
        if((a!="todo" || argc!=4) && (a!="huellas" || argc!=3)){std::fputs("Uso: biblioteca todo carpeta huellas.txt | huellas carpeta | senal nombre salida.wav | nombres\n",stderr);return 2;}
        dir=argv[2];const auto lista=recetas();const int h=int(std::clamp(std::thread::hardware_concurrency(),2u,16u));
        en_paralelo(h,int(lista.size())*P,[&](int j){const auto& r=lista[size_t(j/P)];const char* p=perfiles[j%P];caso(r.nombre+" "+p,[&]{ida_y_vuelta(r,p);});});
        if(a=="huellas"){for(auto& [k,r]:huellas)std::puts(r.linea.c_str());return fallas!=0;}
        // Cada transformación de niveles tiene que haber aparecido, y con motivos.
        std::map<U,int> con,sin;for(auto& [k,r]:huellas)if(r.marcas!=0xffffffffu)(r.marcas&48?con:sin)[r.marcas&~48u]++;
        caso("cobertura de las señales",[&]{
            // 1 bloques, 2 escala, 3 alfabeto, 8 afín, 12 niveles de 16 bits; el 4 marca los 16 bits.
            for(U m:{0u,1u,2u,3u,8u,4u,12u})exigir(con[m]+sin[m]>0,"ninguna señal usa la transformación "+std::to_string(m));for(U m:{0u,2u,3u,8u,4u,12u})exigir(con[m]>0,"ningún archivo con motivos usa la transformación "+std::to_string(m));});
        std::string t;for(auto& m:{&sin,&con}){t+=m==&sin?"sin motivos:":"; con motivos:";for(auto& [k,v]:*m)t+=" "+std::to_string(k)+"×"+std::to_string(v);}
        std::printf("  transformaciones, %s\n",t.c_str());
        std::set<std::string> ref;{const Bytes b=leer_archivo(argv[3]);std::string l;for(B c:b){if(c=='\n'){if(!l.empty())ref.insert(l);l.clear();}else l+=char(c);}}
        caso("huellas de las señales sintéticas",[&]{std::string d;for(auto& [k,r]:huellas)if(!ref.count(r.linea))d+="\n    "+r.linea;exigir(d.empty(),"distintas de la referencia:"+d);exigir(ref.size()==huellas.size(),"faltan señales");});
        hilos();etiquetas("compacto");etiquetas("normal");
    }catch(const std::exception& e){anotar(e.what());}
    std::printf("  biblioteca: %d casos, %d fallas\n",casos.load(),fallas.load());return fallas!=0;
}
