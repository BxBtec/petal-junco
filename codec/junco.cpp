// Programa de línea de comandos.
#include "junco.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <vector>
int nucleo_main(int,char**);
static int uso(){
    std::fputs(
        "Junco: audio sin pérdida (.petal)\n\n"
        "  junco entrada.wav salida.petal            comprime con el perfil normal\n"
        "  junco PERFIL entrada.wav salida.petal     comprime con otro perfil\n"
        "  junco leer entrada.petal salida.wav       recupera el audio exacto\n"
        "  junco info entrada.petal                  formato, tamaño y etiquetas\n"
        "  junco comprobar entrada.petal             lee todo y verifica la integridad\n"
        "  junco etiquetar tema.petal TITLE=… ARTIST=… COVER=@tapa.jpg\n"
        "  junco etiquetar tema.petal                quita las etiquetas\n\n"
        "Perfiles, de más rápido a más chico:\n"
        "  minimo, rapido, medio, normal, fuerte     por unidades: abre y salta bajando menos que FLAC\n"
        "  compacto, compacto-fuerte                 cerca de 5 % más chico; saltar cuesta más\n\n"
        "Comprimir y leer aceptan al final la cantidad de hilos (1 a 32); sólo acelera los compactos.\n"
        "El destino no puede existir.\n",stderr);
    return 2;
}
using Lector=std::unique_ptr<junco_lector,decltype(&junco_cerrar)>;
static int fallar(const char* e){std::fprintf(stderr,"junco: %s\n",e);return 1;}
int main(int argc,char** argv){
    char e[JUNCO_ERROR]="";const std::string a=argc>1?argv[1]:"";
    if(a=="--version"){std::puts("Junco 2.0 (unidades v1, compacto PETAL v4, etiquetas v1)");return 0;}
    if(argc==3 && (a=="info" || a=="comprobar")){
        Lector l(junco_abrir(argv[2],e),junco_cerrar);if(!l)return fallar(e);
        auto d=junco_describir(l.get());
        if(a=="comprobar"){
            std::vector<unsigned char> b(size_t(65536)*(d.bits/4));
            for(uint32_t i=0;i<d.pares;i+=65536)if(!junco_leer(l.get(),i,std::min<uint32_t>(65536,d.pares-i),b.data(),e))return fallar(e);
            if(!junco_verificado(l.get()))return fallar("no coinciden los controles del audio");
            std::puts("íntegro");return 0;
        }
        const double pcm=double(d.pares)*(d.bits/4);
        std::printf("%u Hz, %u bits, estéreo, %.2f s, formato %s\n%llu bytes: %.2f %% del PCM, %.0f kbit/s\n",d.hz,d.bits,double(d.pares)/d.hz,d.formato==JUNCO_UNIDADES?"por unidades":"compacto",
                    (unsigned long long)d.bytes_archivo,100*double(d.bytes_audio)/pcm,double(d.bytes_audio)*8*d.hz/d.pares/1000);
        const char* k;const uint8_t* v;size_t nk,nv;
        for(size_t i=0;junco_etiqueta(l.get(),i,&k,&nk,&v,&nv);i++){
            if(std::string(k,nk)=="COVER")std::printf("COVER: %zu bytes\n",nv);
            else{
                // Las etiquetas pueden venir de un archivo ajeno: ningún carácter de control llega a la terminal.
                std::string t(reinterpret_cast<const char*>(v),nv);
                for(size_t j=0;j<t.size();j++){
                    const auto c=(unsigned char)t[j];
                    if(c<32 || c==127)t[j]=' ';
                    else if(c==0xc2 && j+1<t.size() && (unsigned char)t[j+1]>=0x80 && (unsigned char)t[j+1]<0xa0)t[j]=t[j+1]=' ';
                }
                std::printf("%.*s=%s\n",int(nk),k,t.c_str());
            }
        }
        return 0;
    }
    if(argc>=3 && a=="etiquetar"){
        std::vector<std::string> k;std::vector<std::vector<uint8_t>> v;std::vector<junco_campo> c;
        for(int i=3;i<argc;i++){
            const char* q=std::strchr(argv[i],'=');if(!q || q==argv[i])return uso();
            k.emplace_back(argv[i],size_t(q-argv[i]));
            if(q[1]=='@'){
                FILE* f=std::fopen(q+2,"rb");if(!f)return fallar("no se pudo abrir la imagen");
                std::vector<uint8_t> b;uint8_t t[4096];for(size_t n;(n=std::fread(t,1,sizeof t,f))>0;)b.insert(b.end(),t,t+n);
                std::fclose(f);v.push_back(std::move(b));
            }else {auto z=reinterpret_cast<const uint8_t*>(q+1);v.emplace_back(z,z+std::strlen(q+1));}
        }
        for(size_t i=0;i<k.size();i++)c.push_back({k[i].c_str(),v[i].data(),v[i].size()});
        return junco_etiquetar(argv[2],c.data(),c.size(),e)?0:fallar(e);
    }
    if(std::getenv("JUNCO_LABORATORIO"))return nucleo_main(argc,argv); // perfiles de prueba del formato compacto
    if(argc<3 || argc>5)return uso();
    const bool corto=argc==3;const char* perfil=corto?"normal":argv[1];int hilos=1;
    if(corto && a=="leer")return uso();
    if(argc==5){char* fin=nullptr;const long k=std::strtol(argv[4],&fin,10);hilos=*argv[4] && !*fin && k>=1 && k<=32?int(k):0;}
    const char *entrada=argv[corto?1:2],*salida=argv[corto?2:3];
    return (a=="leer" && !corto?junco_descomprimir(entrada,salida,hilos,e):junco_comprimir(entrada,salida,perfil,hilos,e))?0:fallar(e);
}
