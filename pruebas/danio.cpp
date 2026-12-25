// Archivos dañados a propósito contra los dos lectores (la biblioteca y «junco leer»). Determinista: la semilla fija todo.
// Los daños respetan la estructura y recalculan los CRC, así que llegan a la lógica de adentro.
//   danio corpus carpeta                               arma los archivos de partida
//   danio ensayar corpus temporal semilla casos seg    seg = 0: sin límite de tiempo. El caso en curso queda en temporal/caso.petal
//   danio sistematico corpus temporal                 cortes, bits y bytes cambiados, basura y cabeceras falsas
//   danio uno archivo temporal semilla                 repite un caso
#include "senales.hpp"
#include "../codec/junco.h"
#include "../codec/unidades/unidades.hpp"
#include <chrono>
#include <dirent.h>
#include <set>
#include <signal.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>
int nucleo_main(int,char**);
namespace onda{void decode(const char*,Writer&,int);} // el lector de «junco leer», para ver lo que escribió aunque falle el CRC final
using namespace pruebas;
static const U GRUPO=262144,BLOQUE=4096;
static U suma(const B* p,size_t n,U c=0){return onda::crc(p,n,c);}
static U palabra(const Bytes& b,size_t i){U v=0;if(i+4<=b.size())std::memcpy(&v,b.data()+i,4);return v;}
static void fijar(Bytes& b,size_t i,U v){if(i+4<=b.size())std::memcpy(b.data()+i,&v,4);}
struct Grupo{Bytes refs,cuerpo;};
struct Archivo{
    U h[7]{};Bytes meta,cola;std::vector<Grupo> g;bool memoria=false,anterior=false;
    bool abrir(const Bytes& b){
        if(b.size()<40)return false;
        std::memcpy(h,b.data(),28);memoria=h[5]&48;anterior=h[5]&16;size_t i=32;
        if(h[6]>b.size()-i || !h[3] || h[3]>onda::riff_max)return false;
        meta.assign(b.begin()+long(i),b.begin()+long(i+h[6]));i+=h[6];
        for(U p=0;p<h[3];p+=GRUPO){
            Grupo x;if(b.size()-i<8)return false;
            if(memoria && (anterior || palabra(b,i)>>31)){
                const U n=palabra(b,i)&0x7fffffffu;i+=4;
                if(n){if(b.size()-i<size_t(n)+4)return false;x.refs.assign(b.begin()+long(i+4),b.begin()+long(i+4+n));i+=4+n;}
            }
            if(b.size()-i<8)return false;
            const U n=palabra(b,i);i+=8;if(n>b.size()-i)return false;
            x.cuerpo.assign(b.begin()+long(i),b.begin()+long(i+n));i+=n;g.push_back(std::move(x));
        }
        cola.assign(b.begin()+long(i),b.end());return true;
    }
    Bytes cerrar(){
        h[6]=U(meta.size());Bytes b(28);std::memcpy(b.data(),h,28);poner(b,suma(meta.data(),meta.size(),suma(b.data(),28)),4);b.insert(b.end(),meta.begin(),meta.end());
        for(auto& x:g){
            if(memoria && (anterior || !x.refs.empty())){poner(b,U(x.refs.size())|(anterior?0:0x80000000u),4);if(!x.refs.empty()){poner(b,suma(x.refs.data(),x.refs.size()),4);b.insert(b.end(),x.refs.begin(),x.refs.end());}}
            poner(b,U(x.cuerpo.size()),4);poner(b,suma(x.cuerpo.data(),x.cuerpo.size()),4);b.insert(b.end(),x.cuerpo.begin(),x.cuerpo.end());
        }
        b.insert(b.end(),cola.begin(),cola.end());return b;
    }
};
static U extremo(Azar& r){
    const U v[]={0,1,2,7,8,31,32,127,128,255,256,4095,4096,4097,8191,32767,32768,65535,65536,GRUPO-1,GRUPO,GRUPO+1,0x7fffff,0x800000,0xffffff,0x1000000,0x3fffffff,0x40000000,0x7fffffff,0x80000000,0xfffffffe,0xffffffff};
    const U x=v[r.menor(sizeof v/sizeof *v)];return r.menor(4)?x:x+r.menor(5)-2;
}
static void rozar(Bytes& b,Azar& r,size_t desde,size_t hasta){ // un cambio chico en [desde, hasta)
    hasta=std::min(hasta,b.size());if(desde>=hasta)return;
    const size_t i=desde+r.menor(hasta-desde);
    switch(r.menor(7)){
        case 0:case 1:b[i]^=B(1u<<r.menor(8));break;
        case 2:b[i]=B(r());break;
        case 3:b[i]=r.menor(2)?255:0;break;
        case 4:fijar(b,i&~size_t(3),extremo(r));break;
        case 5:fijar(b,i&~size_t(3),U(r()));break;
        case 6:{const size_t n=std::min(hasta-i,size_t(1+r.menor(64)));const B v=B(r.menor(2)?r():0);for(size_t j=0;j<n;j++)b[i+j]=r.menor(2)?v:B(r());break;}
    }
}
static Bytes inflar(const B* p,size_t n,size_t tope){Bytes b(tope);uLongf k=tope;uLong m=n;return uncompress2(b.data(),&k,p,&m)==Z_OK?(b.resize(k),b):Bytes{};}
static Bytes desinflar(const Bytes& b,Azar& r){uLongf k=compressBound(b.size());Bytes s(k);compress2(s.data(),&k,b.data(),b.size(),int(r.menor(3)));s.resize(k);return s;}
// Las tablas de niveles: se abre el zlib, se daña el contenido y se vuelve a cerrar con sus sumas.
static void tablas(Archivo& a,Azar& r){
    const U f=a.h[5]&11;if(!f || a.meta.empty())return;
    const bool dieciseis=a.h[5]&4;const size_t corte=f==1?(a.h[3]+BLOQUE-1)/BLOQUE:f==2?30:f==8 && !dieciseis?4:12;
    if(corte>=a.meta.size()){rozar(a.meta,r,0,a.meta.size());return;}
    Bytes cab(a.meta.begin(),a.meta.begin()+long(corte)),x=inflar(a.meta.data()+corte,a.meta.size()-corte,size_t(16)<<20);
    if(x.empty() || !r.menor(12)){rozar(a.meta,r,0,a.meta.size());return;}
    const U n=1+r.menor(4);
    for(U k=0;k<n;k++)switch(r.menor(6)){
        case 0:rozar(cab,r,f==2 && r.menor(4)?8:0,cab.size());break;
        case 1:rozar(x,r,0,std::min<size_t>(x.size(),64));break; // el modelo afín está al comienzo
        case 2:{const size_t t=r.menor(x.size()),m=std::min<size_t>(x.size()-t,512);std::memset(x.data()+t/512*512,r.menor(2)?255:0,std::min(m,x.size()-t/512*512));break;} // una celda llena o vacía
        case 3:if(r.menor(2))x.resize(r.menor(x.size())+1);else x.insert(x.end(),1+r.menor(300),B(r()));break;
        default:rozar(x,r,0,x.size());
    }
    if(f==2)fijar(cab,26,suma(cab.data(),26));
    if(f==8 && !dieciseis){if(x.size()>=4)fijar(x,x.size()-4,suma(x.data(),x.size()-4));if(r.menor(8))fijar(cab,0,U(x.size()));}
    const Bytes z=desinflar(x,r);a.meta=cab;a.meta.insert(a.meta.end(),z.begin(),z.end());
}
// Motivos inventados: descriptores válidos con retardos y pesos que ningún compresor elegiría.
static Bytes inventar(Azar& r,U pos,U n){
    const U codigo=r.menor(6),fundido=r.menor(4);const int paso=codigo<=2?1024>>codigo:1024<<(codigo-2);Bytes d;
    const U pocos=r.menor(4),corto=r.menor(4);const U fijo=1+r.menor(std::max(1u,std::min(pos,0xffffffu)));const bool pares=r.menor(3)==0;
    for(U i=0;i<n;i+=U(paso)){
        const U tope=std::min(pos+i,0xffffffu);Bytes uno;
        for(int c=0;c<2;c++){
            if(c && pares){const Bytes t=uno;d.insert(d.end(),t.begin(),t.end());continue;}
            Bytes u;U k=tope && r.menor(4)>=pocos?1+r.menor(5):0;const bool igual=k>1 && r.menor(2);u.push_back(B(k|(igual?8:0)));
            for(U j=0;j<k;j++){
                U v=corto==0?1+r.menor(std::min(tope,40u)):corto==1?std::min(fijo,tope):corto==2 && tope>i?std::min(tope,i+1+r.menor(tope-i)):1+r.menor(tope);if(!r.menor(20))v=tope;
                poner(u,v,3);if(j && igual)continue;
                const int w=r.menor(3)==0?2048:r.menor(2)?int(r.menor(16383))-8191:(r.menor(2)?8191:-8191);poner(u,U(w),2);
            }
            if(!c)uno=u;
            d.insert(d.end(),u.begin(),u.end());
        }
    }
    Bytes s;s.push_back(B(codigo|(fundido<<4)|(r.menor(2)?64:0)));
    if(r.menor(3)==0){s[0]|=128;s.insert(s.end(),d.begin(),d.end());}else{const Bytes z=desinflar(d,r);s.insert(s.end(),z.begin(),z.end());}
    return s;
}
static void motivos(Archivo& a,Azar& r){
    if(a.g.empty())return;
    if(!a.memoria){a.memoria=true;a.h[5]|=32;}
    const U j=r.menor(a.g.size()),pos=j*GRUPO,n=a.h[3]>pos?std::min(GRUPO,a.h[3]-pos):1;auto& x=a.g[j].refs;
    if(x.empty() || r.menor(3)==0){x=inventar(r,pos,n);if(r.menor(3))return;}
    switch(r.menor(5)){
        case 0:rozar(x,r,0,1);break;
        case 1:rozar(x,r,0,x.size());break;
        case 2:x=a.g[r.menor(a.g.size())].refs;break;
        default:{
            const bool crudo=x[0]&128;Bytes d=crudo?Bytes(x.begin()+1,x.end()):inflar(x.data()+1,x.size()-1,2*(GRUPO/256)*26);if(d.empty())break;
            rozar(d,r,0,d.size());if(!r.menor(6))d.resize(1+r.menor(d.size()));
            x.resize(1);if(crudo)x.insert(x.end(),d.begin(),d.end());else{const Bytes z=desinflar(d,r);x.insert(x.end(),z.begin(),z.end());}
        }
    }
}
static void cuerpo(Archivo& a,Azar& r,const Archivo* otro){
    if(a.g.empty())return;
    const U j=r.menor(a.g.size());auto& b=a.g[j].cuerpo;const size_t cab=std::min<size_t>(b.size(),size_t(palabra(b,0)>>16)*4);
    switch(r.menor(14)){
        case 0:b.size()>=4?fijar(b,0,palabra(b,0)^(1u<<r.menor(16))):void();break; // control: profundidad, base, filtros, marcas
        case 1:b.size()>=8?fijar(b,4,palabra(b,4)^(1u<<r.menor(32))):void();break;
        case 2:rozar(b,r,0,8);break;
        case 3:case 4:case 5:rozar(b,r,4,std::max<size_t>(cab,8));break; // predictores
        case 6:case 7:rozar(b,r,cab,cab+48);break; // estados del descodificador
        case 8:case 9:rozar(b,r,cab,b.size());break;
        case 10:if(b.size()>16){const size_t i=8+r.menor(b.size()/4-3)*4,n=std::min<size_t>(b.size()-i,4*(1+r.menor(40)));if(r.menor(2) && b.size()+n<=6*size_t(GRUPO)){const Bytes t(b.begin()+long(i),b.begin()+long(i+n));b.insert(b.begin()+long(i),t.begin(),t.end());}else b.erase(b.begin()+long(i),b.begin()+long(i+n));}break;
        case 11:{const Archivo& o=otro && r.menor(2)?*otro:a;if(!o.g.empty())b=o.g[r.menor(o.g.size())].cuerpo;break;}
        case 12:if(b.size()>=4)fijar(b,0,(palabra(b,0)&0xffffu)|((r.menor(3)?r.menor(2000):extremo(r))<<16));break;
        case 13:{Bytes t;const U n=r.menor(3)?1+8+r.menor(40):r.menor(300);poner(t,(n<<8)|(palabra(b,0)&255u?0xfdu:0xffu),4);if(r.menor(2))t[0]=B(r());for(U k=0;k<n;k++)poner(t,r.menor(3)?r.menor(1u<<r.menor(32)):U(r()),4);b.insert(b.begin(),t.begin(),t.end());break;} // un prefijo de piso
    }
    if(!r.menor(40) && b.size()>4)b.resize(4+r.menor(b.size()-4));
}
static void dejar_grupos(Archivo& a,U n){ // la misma obra, más corta; sirve cuando la tabla de niveles no depende del largo
    if(n<a.g.size() && ((a.h[5]&11)==0 || (a.h[5]&11)==3 || (a.h[5]&15)==12)){a.g.resize(n);a.h[3]=n*GRUPO;}
}
static Bytes danar(const Bytes& origen,Azar& r,const Bytes* segundo){
    Archivo a,o;const bool dos=segundo && o.abrir(*segundo);
    if(!r.menor(25) || !a.abrir(origen)){ // daño bruto, sin recalcular nada
        Bytes b=origen;if(b.empty())b.push_back(0);
        switch(r.menor(5)){
            case 0:b.resize(r.menor(b.size()));break;
            case 1:for(U k=0,n=1+r.menor(8);k<n;k++)rozar(b,r,0,b.size());break;
            case 2:rozar(b,r,0,40);break;
            case 3:{const U n=r.menor(300);b.resize(std::min<size_t>(b.size(),40));for(U k=0;k<n;k++)b.push_back(B(r()));break;}
            case 4:{for(U k=0,n=1+r.menor(100);k<n;k++)b.push_back(B(r()));break;}
        }
        return b;
    }
    if(r.menor(3))dejar_grupos(a,1+r.menor(3));
    for(U k=0,n=1+r.menor(3);k<n;k++)switch(r.menor(12)){
        case 0:{const U i=2+r.menor(4);a.h[i]=r.menor(2)?extremo(r):a.h[i]^(1u<<r.menor(i==5?8:32));break;}
        case 1:a.h[3]=r.menor(3)?a.h[3]+r.menor(9)-4:r.menor(U(std::max<size_t>(a.g.size(),1))*GRUPO)+1;break;
        case 2:case 3:tablas(a,r);break;
        case 4:case 5:case 6:motivos(a,r);break;
        case 7:if(!a.g.empty()){const U i=r.menor(a.g.size()),j=r.menor(a.g.size());if(r.menor(2))std::swap(a.g[i],a.g[j]);else if(r.menor(2))a.g.erase(a.g.begin()+i);else a.g.insert(a.g.begin()+i,a.g[j]);if(r.menor(2) && !a.g.empty())a.h[3]=U(a.g.size())*GRUPO;}break;
        case 8:if(!r.menor(4)){Bytes& c=a.cola;if(c.empty()){poner(c,0x4741544a,4);poner(c,1,4);const U m=r.menor(60);poner(c,m,4);for(U j=0;j<m;j++)c.push_back(j%7==2||j%7>2?B(65+r.menor(9)):B(r.menor(3)));poner(c,0,4);}rozar(c,r,0,c.size());if(r.menor(5) && c.size()>4)fijar(c,c.size()-4,suma(c.data(),c.size()-4));break;}[[fallthrough]];
        default:cuerpo(a,r,dos?&o:nullptr);
    }
    Bytes b=a.cerrar();
    if(!r.menor(30))rozar(b,r,32+a.meta.size(),b.size()); // un tamaño o un CRC de grupo
    return b;
}
// El formato por unidades: se cambia adentro de las unidades y se rehacen sus controles.
static bool es_unidades(const Bytes& b){return palabra(b,0)==unidades::marca;}
static Bytes danar_unidades(const Bytes& origen,Azar& r){
    Bytes b=origen;std::vector<size_t> lugar;U n=palabra(b,8);
    for(size_t p=20;n && p+12<=b.size() && lugar.size()<(size_t(n)+2047)/2048;){lugar.push_back(p);p+=size_t(palabra(b,p)>>16)*4;}
    if(lugar.empty())return b;
    auto fin=[&](size_t k){return std::min(b.size(),lugar[k]+size_t(palabra(origen,lugar[k])>>16)*4);};
    auto cerrar=[&](size_t k){const size_t p=lugar[k],z=size_t(palabra(b,p)>>16)*4;if(z>=12 && p+z<=b.size())fijar(b,p+8,suma(b.data()+p+12,z-12,suma(b.data()+p,8)));};
    for(U v=1+r.menor(3);v;v--){
        const size_t k=r.menor(4)?r.menor(lugar.size()):lugar.size()-1,p=lugar[k];
        switch(r.menor(8)){
            case 0:b[p+7]^=B(1u<<r.menor(8));break;                                              // modo
            case 1:b[p+7]=B(r());break;
            case 2:rozar(b,r,p+12,std::min(fin(k),p+44));break;                                    // estados y palabras del comienzo
            case 3:fijar(b,p,0x754a|extremo(r)<<16);break;                                         // largo
            case 4:for(size_t i=p+12;i<fin(k);i++)b[i]=B(r());break;                              // carga inventada
            case 5:{const size_t o=r.menor(lugar.size());const size_t m=std::min(fin(k)-p,fin(o)-lugar[o]);if(m>12)std::memmove(b.data()+p+12,origen.data()+lugar[o]+12,m-12);break;}
            case 6:{const size_t i=p+12+4*size_t(r.menor(std::max<size_t>(1,(fin(k)-p-12)/4)));fijar(b,i,extremo(r));break;}
            default:for(int i=0;i<4;i++)rozar(b,r,p+12,fin(k));
        }
        cerrar(k);
    }
    if(!r.menor(12)){ // cabecera
        const size_t c[]={4,8,12,14,15};const size_t i=c[r.menor(5)];if(i<12)fijar(b,i,extremo(r));else b[i]=B(r.menor(3)?r():24);
        fijar(b,16,suma(b.data(),16));
    }
    if(!r.menor(10))b.resize(r.menor(b.size()));
    return b;
}
static D abiertos=0,enteros=0,arreglados=0,distintos=0,leidos=0;static std::set<std::string> mensajes;
static void ensayar(const std::string& t,const Bytes& caso,Azar& r){
    const std::string p=t+"/caso.petal",w=t+"/caso.wav";Bytes z=caso;escribir_archivo(p,z);char e[JUNCO_ERROR]="";
    // 1. Biblioteca: saltos al azar, seguir después de un error, y toda la obra en orden.
    if(junco_lector* l=junco_abrir(p.c_str(),e)){
        abiertos++;const auto d=junco_describir(l);exigir(d.pares && (d.bits==16 || d.bits==24),"descripción imposible");
        const U tope=std::min(d.pares,300000u);Bytes b(size_t(tope)*6);std::vector<float> x(tope),y(tope);
        for(U k=0,n=r.menor(5);k<n;k++){const U i=r.menor(d.pares),m=std::min(d.pares-i,1+r.menor(tope));
            if(r.menor(2))leidos+=U(junco_leer(l,i,m,b.data(),e));else leidos+=U(junco_leer_float(l,i,m,x.data(),y.data(),e));}
        for(size_t i=0;i<junco_etiquetas(l);i++){const char* k;const uint8_t* v;size_t nk,nv;exigir(junco_etiqueta(l,i,&k,&nk,&v,&nv) && nk && (nv?v[nv-1]:0)+k[nk-1]>=0,"etiqueta imposible");}
        junco_cerrar(l);
    }else mensajes.insert(e);
    // 2. El otro lector. Si todo pasó menos el CRC del PCM, se corrige ese CRC: los dos tienen que dar entonces el mismo audio.
    const int hilos=r.menor(4)?1:3;
    auto otro=[&]()->std::string{std::remove(w.c_str());onda::Writer o(w.c_str());try{if(es_unidades(z))unidades::descomprimir(p.c_str(),o);else onda::decode(p.c_str(),o,hilos);o.end();return "";}catch(const std::exception& x){return x.what();}};
    std::string m=otro();
    if(m=="Falló el CRC del PCM final"){
        const Bytes v=leer_archivo(w);fijar(z,16,suma(v.data()+44,v.size()-44));const U largo=palabra(z,24);fijar(z,28,suma(z.data()+32,largo,suma(z.data(),28)));
        escribir_archivo(p,z);m=otro();exigir(m!="Falló el CRC del PCM final","el lector no da dos veces lo mismo");arreglados+=m.empty();
    }
    if(!m.empty()){mensajes.insert(m);return;}
    enteros++;const Bytes v=leer_archivo(w);
    junco_lector* l=junco_abrir(p.c_str(),e);exigir(l,std::string("«junco leer» lo acepta y la biblioteca no: ")+e);
    const auto d=junco_describir(l);const U k=d.bits/4;Bytes b(size_t(GRUPO)*k);bool bien=true;
    for(U i=0;i<d.pares && bien;i+=GRUPO){const U n=std::min(GRUPO,d.pares-i);bien=junco_leer(l,i,n,b.data(),e) && 44+(size_t(i)+n)*k<=v.size() && !std::memcmp(b.data(),v.data()+44+size_t(i)*k,size_t(n)*k);}
    bien=bien && junco_verificado(l);junco_cerrar(l);
    if(!bien){distintos++;if(std::getenv("DANIO_DISTINTOS")){char q[64];std::snprintf(q,sizeof q,"/distinto%llu.petal",(unsigned long long)distintos);escribir_archivo(t+q,z);}}
}
// Daño sin arreglar los CRC: cortes en todo el archivo e inversiones de un bit o un byte. Ninguno puede pasar por bueno.
static int sistematico(const std::string& c,const std::string& t){
    const std::string p=t+"/caso.petal",w=t+"/caso.wav";U casos=0,fallas=0;char e[JUNCO_ERROR];
    auto rechazar=[&](const Bytes& b,const std::string& que){
        casos++;escribir_archivo(p,b);e[0]=0;bool paso=false;alarm(20);
        if(junco_lector* l=junco_abrir(p.c_str(),e)){
            const auto d=junco_describir(l);Bytes x(size_t(GRUPO)*6);bool bien=true;
            for(U i=0;i<d.pares && bien;i+=GRUPO)bien=junco_leer(l,i,std::min(GRUPO,d.pares-i),x.data(),e);
            paso=bien && junco_verificado(l);junco_cerrar(l);
        }
        const bool mudo=!paso && !e[0];e[0]=0;std::remove(w.c_str());const bool otro=junco_descomprimir(p.c_str(),w.c_str(),1+int(casos%2)*2,e);
        if(paso || otro || mudo || !e[0] || !::access(w.c_str(),F_OK)){fallas++;std::fprintf(stderr,"FALLA: %s: biblioteca %d, leer %d, mensaje «%s»\n",que.c_str(),paso,otro,e);}
    };
    for(auto n:{"largo300_16.normal","largo4097_24.fuerte","largo65536_16.normal","bucle16.normal","ganancia24.fuerte","alfabeto16.normal","largo300_16.unidades-normal","largo4097_24.unidades-fuerte","largo65536_16.unidades-minimo","silencio24.unidades-normal"}){
        const Bytes b=leer_archivo(c+"/"+n+".petal");Azar r(b.size());const size_t z=b.size();const bool chico=z<100000;
        std::set<size_t> cortes,bits;for(size_t i=0;i<48;i++)cortes.insert(i);for(size_t i=1;i<20;i++)cortes.insert(z-i);while(cortes.size()<(chico?300u:80u))cortes.insert(r.menor(z));
        for(size_t k:cortes)rechazar(Bytes(b.begin(),b.begin()+long(k)),std::string(n)+" cortado en "+std::to_string(k));
        for(size_t i=0;i<44*8;i+=chico?1:7)bits.insert(i);while(bits.size()<(chico?700u:120u))bits.insert(r.menor(z*8));
        for(size_t k:bits){Bytes x=b;x[k/8]^=B(1u<<(k%8));rechazar(x,std::string(n)+" con el bit "+std::to_string(k)+" invertido");}
        for(int k=0;k<(chico?200:40);k++){Bytes x=b;const size_t i=r.menor(z);x[i]=B(x[i]+1+r.menor(255));rechazar(x,std::string(n)+" con otro byte en "+std::to_string(i));}
        Bytes x=b;x.push_back(0);rechazar(x,std::string(n)+" con un byte de más");x=b;x.insert(x.end(),b.begin(),b.end());rechazar(x,std::string(n)+" repetido");
    }
    // Basura y cabeceras que prometen más de lo que hay.
    Azar r(9);for(size_t n:{0u,1u,7u,31u,32u,33u,100u,5000u,300000u}){Bytes x(n);for(auto& b:x)b=B(r());rechazar(x,"basura de "+std::to_string(n));std::fill(x.begin(),x.end(),0);rechazar(x,"ceros");}
    const Bytes b=leer_archivo(c+"/largo300_16.normal.petal");
    for(U n:{0u,301u,GRUPO,500000000u,onda::riff_max,onda::riff_max+1,0x7fffffffu,0xffffffffu})for(U f:{0u,1u,2u,3u,4u,8u,12u,32u,16u,48u,64u,0xffffffffu})for(U m:{0u,1u,16u<<20,(16u<<20)+1,0xffffffffu}){
        Bytes x=b;fijar(x,12,n);fijar(x,20,f);fijar(x,24,m);if(m<=x.size())x.insert(x.begin()+32,m,1);fijar(x,28,suma(x.data()+32,m<=b.size()?m:0,suma(x.data(),28)));rechazar(x,"cabecera falsa "+std::to_string(n)+" "+std::to_string(f)+" "+std::to_string(m));
    }
    alarm(0);std::remove(p.c_str());std::printf("  daño sistemático: %u casos, %u fallas\n",casos,fallas);return fallas!=0;
}
static int armar_corpus(const std::string& c){
    struct Pieza{const char *senal,*perfil;};
    std::vector<Pieza> l;
    for(auto s:{"largo300_16","largo4097_24","largo65536_16","largo266241_16","largo266241_24","bucle16","volumenes24","rejilla16","ganancia24","dieciseis_en_24","alfabeto24","alfabeto16","saturada16","silencio24","ruido16"})for(auto p:{"normal","fuerte"})l.push_back({s,p});
    for(auto s:{"largo300_16","largo4097_24","largo65536_16","largo266241_16","largo266241_24","volumenes24","dieciseis_en_24","saturada16","silencio24","ruido16","ruido24","casi_silencio16"})
        for(auto p:{"unidades-minimo","unidades-normal","unidades-fuerte"})l.push_back({s,p});
    l.push_back({"bloques24","normal"});l.push_back({"tercios16","mapa10"});l.push_back({"tercios16","lirio7"});
    // Escritores viejos y de laboratorio: usan caminos del lector que los perfiles públicos ya no usan.
    for(auto s:{"largo266241_16","largo266241_24"})for(auto p:{"rayo0","espiga0","espiga6","espiga8","azahar2","junco1","armonia5","arco1","cascada16","centro","lirio7","lirio9","rocio4","paridad","duracion","tercera","banda16","silbo7","balance","selectivo","dupla3","directa16"})l.push_back({s,p});
    for(auto s:{"rejilla16","saturada16","volumenes24"})for(auto p:{"petalo","petalop","arco1","rocio4","junco1","unisono"})l.push_back({s,p});
    const auto todas=recetas();auto wav=[&](const char* n){return c+"/"+n+".wav";};
    // Un proceso por archivo: el núcleo guarda memoria de trabajo por hilo y los escritores viejos no la comparten bien.
    size_t vivos=0;const size_t tope=std::max(2u,std::thread::hardware_concurrency());int n=0;
    auto esperar=[&](size_t k){while(vivos>k){int e=1;if(::wait(&e)>0)n+=e==0;vivos--;}};
    auto lanzar=[&](auto&& f){esperar(tope-1);const pid_t p=fork();exigir(p>=0,"no se pudo crear un proceso");if(!p){int e=1;try{e=f();}catch(...){}_exit(e);}vivos++;};
    std::set<std::string> usadas;for(auto& x:l)usadas.insert(x.senal);
    for(auto& r:todas)if(usadas.count(r.nombre))lanzar([&]{escribir_archivo(wav(r.nombre.c_str()),armar(r).wav());return 0;});
    esperar(0);exigir(n==int(usadas.size()),"no se armaron las señales");n=0;
    for(auto& x:l)lanzar([&]{
        const std::string z=c+"/"+x.senal+"."+x.perfil+".petal";std::remove(z.c_str());
        std::string a[4]={"junco",x.perfil,wav(x.senal),z};char* v[5]={a[0].data(),a[1].data(),a[2].data(),a[3].data(),nullptr};
        // «normal» y «fuerte» son acá los nombres de laboratorio de los perfiles compactos.
        const std::string q=x.perfil,u="unidades-",publico=q=="normal"?"compacto":q=="fuerte"?"compacto-fuerte":q.rfind(u,0)==0?q.substr(u.size()):"";
        if(!publico.empty()){char e[JUNCO_ERROR];return int(!junco_comprimir(v[2],v[3],publico.c_str(),1,e));}
        return nucleo_main(4,v);
    });
    esperar(0);for(auto& s:usadas)std::remove(wav(s.c_str()).c_str());
    std::printf("  corpus: %d archivos\n",n);return n!=int(l.size());
}
static Bytes romper(const Bytes& b,Azar& r,const Bytes* otro){return es_unidades(b)?danar_unidades(b,r):danar(b,r,otro);}
#ifndef CON_LIBFUZZER
int main(int argc,char** argv){
    const std::string a=argc>1?argv[1]:"";
    try{
        if(a=="corpus" && argc==3)return armar_corpus(argv[2]);
        if(a=="sistematico" && argc==4)return sistematico(argv[2],argv[3]);
        const unsigned limite=std::getenv("DANIO_LIMITE")?unsigned(std::atoi(std::getenv("DANIO_LIMITE"))):20; // segundos: más que eso es un cuelgue
        if(a=="uno" && argc==5){Azar r(std::strtoull(argv[4],nullptr,10));alarm(limite);ensayar(argv[3],leer_archivo(argv[2]),r);for(auto& m:mensajes)std::puts(m.c_str());std::printf("%llu distintos\n",(unsigned long long)distintos);return 0;}
        if(a!="ensayar" || argc!=7){std::fputs("Uso: danio corpus carpeta | sistematico corpus temporal | ensayar corpus temporal semilla casos segundos | uno archivo temporal semilla\n",stderr);return 2;}
        std::vector<std::string> n;{DIR* d=opendir(argv[2]);exigir(d,"no hay corpus");while(auto* x=readdir(d)){const std::string s=x->d_name;if(s.size()>6 && s.substr(s.size()-6)==".petal")n.push_back(s);}closedir(d);}
        std::sort(n.begin(),n.end());exigir(!n.empty(),"corpus vacío");std::vector<Bytes> c;std::vector<double> peso;double total=0;
        for(auto& s:n){c.push_back(leer_archivo(std::string(argv[2])+"/"+s));total+=1/std::sqrt(double(palabra(c.back(),12))+200000);peso.push_back(total);} // los cortos, más seguido
        const std::string t=argv[3];const D semilla=std::strtoull(argv[4],nullptr,10),casos=std::strtoull(argv[5],nullptr,10);const double seg=std::atof(argv[6]);
        const auto inicio=std::chrono::steady_clock::now();D k=0;double peor=0;
        for(;!casos || k<casos;k++){
            const auto antes=std::chrono::steady_clock::now();if(seg>0 && std::chrono::duration<double>(antes-inicio).count()>seg)break;
            Azar r(semilla*1000003+k);auto elegir=[&]{return size_t(std::lower_bound(peso.begin(),peso.end(),r.real()*total)-peso.begin());};
            const Bytes &x=c[elegir()],&y=c[elegir()];alarm(limite);const Bytes b=romper(x,r,&y);
            try{ensayar(t,b,r);}catch(const std::exception& e){std::fprintf(stderr,"FALLA: semilla %llu, caso %llu: %s\n",(unsigned long long)semilla,(unsigned long long)k,e.what());return 1;}
            peor=std::max(peor,std::chrono::duration<double>(std::chrono::steady_clock::now()-antes).count());
        }
        alarm(0);rusage u{};getrusage(RUSAGE_SELF,&u);
#ifdef __APPLE__
        const double mib=double(u.ru_maxrss)/1048576;
#else
        const double mib=double(u.ru_maxrss)/1024;
#endif
        std::remove((t+"/caso.petal").c_str());std::remove((t+"/caso.wav").c_str());
        std::printf("%llu %llu %llu %llu %llu %llu %.3f %.0f %zu\n",(unsigned long long)k,(unsigned long long)abiertos,(unsigned long long)leidos,(unsigned long long)enteros,(unsigned long long)arreglados,(unsigned long long)distintos,peor,mib,mensajes.size());
        if(std::getenv("DANIO_MENSAJES"))for(auto& m:mensajes)std::puts(m.c_str());
        return 0;
    }catch(const std::exception& e){std::fprintf(stderr,"FALLA: %s\n",e.what());return 1;}
}
#else
// Con clang de LLVM: -fsanitize=fuzzer,address,undefined -DCON_LIBFUZZER. La cobertura guía a los mismos daños.
extern "C" int LLVMFuzzerTestOneInput(const uint8_t* p,size_t n){
    static const std::string t=[]{const char* d=std::getenv("DANIO_TEMPORAL");std::string s=std::string(d?d:"/tmp")+"/danioXXXXXX";exigir(mkdtemp(s.data()),"sin carpeta temporal");return s;}();
    Azar r(n?suma(p,std::min<size_t>(n,4096)):0);try{ensayar(t,Bytes(p,p+n),r);}catch(const std::exception& e){std::fprintf(stderr,"FALLA: %s\n",e.what());std::abort();}
    return 0;
}
extern "C" size_t LLVMFuzzerCustomMutator(uint8_t* p,size_t n,size_t tope,unsigned s){Azar r(s);const Bytes b=romper(Bytes(p,p+n),r,nullptr);const size_t k=std::min(b.size(),tope);std::memcpy(p,b.data(),k);return k;}
extern "C" size_t LLVMFuzzerCustomCrossOver(const uint8_t* p,size_t n,const uint8_t* q,size_t m,uint8_t* s,size_t tope,unsigned k){Azar r(k);const Bytes o(q,q+m),b=romper(Bytes(p,p+n),r,&o);const size_t l=std::min(b.size(),tope);std::memcpy(s,b.data(),l);return l;}
#endif
