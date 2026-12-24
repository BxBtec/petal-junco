#include "afines.hpp"
#include "../alta/rejilla/afines.hpp"
// Sólo escritor. El índice de 24 bits se conserva sin una segunda pista
// completa. La aproximación fija no decide ningún nivel. Se guarda y se
// suma luego su diferencia exacta o se usa la rutina de referencia.
#include <bit>
namespace petal::afines {
struct Clasificador {
    static constexpr I radio=1<<23;
    static constexpr U bloques=2*radio/64+1;
    std::vector<uint64_t> ocupados=std::vector<uint64_t>(bloques);
    std::vector<U> previos;
    I cero=0;
    void marcar(I valor){
        U i=U(valor+radio);
        ocupados[i>>6]|=uint64_t(1)<<(i&63);
    }
    I numero(I valor)const{
        U i=U(valor+radio);
        return I(previos[i>>6])+std::popcount(ocupados[i>>6]&((uint64_t(1)<<(i&63))-1));
    }
    void completar(const Modelo& m,I limite,Bytes& b){
        poner(b,U(limite));
        Bytes extras;
        int j=m.resto(-limite),anterior=-1;
        for(int i=0;i<=2*limite;i++){
            U id=U(i-limite+radio);
            auto& palabra=ocupados[id>>6];
            auto marca=uint64_t(1)<<(id&63);
            if(m.usa[j])palabra|=marca;
            else if(palabra&marca){variable(extras,U(i-anterior-1));anterior=i;}
            if(++j==m.periodo)j=0;
        }
        poner(b,U(extras.size()));
        b.insert(b.end(),extras.begin(),extras.end());
        previos.resize(bloques);
        U total=0;
        for(U i=0;i<bloques;i++){previos[i]=total;total+=std::popcount(ocupados[i]);}
        cero=numero(0);
    }
};

inline bool transformar(I* x,int n,const Modelo& m,Bytes& meta){
    Bytes b;
    poner(b,firma);poner(b,U(n));
    for(float f:{m.g,m.h,m.k,m.fase[0],m.fase[1]})poner(b,bits(f));
    poner(b,U(m.periodo));
    b.insert(b.end(),m.usa.begin(),m.usa.begin()+m.periodo);
    Clasificador tabla[2];
    auto coef=int64_t(std::nearbyint(4294967296./m.producto()));
    auto calcular=[&](I v){return I((coef*int64_t(v)+(int64_t(1)<<31))>>32);};
    Bytes correcciones(n);
    for(int c=0;c<2;c++){
        int anterior=-1;
        I limite=1;
        Bytes error;
        auto guardar=[&](int i,I u,I e){
            int delta=u-calcular(x[2*i+c]);
            if(u<-Clasificador::radio || u>Clasificador::radio || delta< -8 || delta>7)
                return false;
            limite=std::max(limite,std::abs(u));
            tabla[c].marcar(u);
            correcciones[i]|=B((delta+8)<<(4*c));
            if(e){
                if(std::abs(e)>1024)return false;
                variable(error,U(i-anterior-1));variable(error,U(2*std::abs(e)-(e<0)));
                anterior=i;
            }
            return true;
        };
        int i=0;
        for(;i<n;i++){
            I v=x[2*i+c];
            I u=m.indice(v,m.fase[c]);
            if(!guardar(i,u,v-m.sintetizar(u,m.fase[c])))return compactar(x,n,meta);
        }
        tabla[c].completar(m,limite,b);
        if(b.size()+4+error.size()>size_t(n)/4)return false;
        poner(b,U(error.size()));
        b.insert(b.end(),error.begin(),error.end());
    }
    poner(b,U(crc32(0,b.data(),uInt(b.size()))));
    for(int i=0;i<n;i++)for(int c=0;c<2;c++){
        I u=calcular(x[2*i+c])+int((correcciones[i]>>(4*c))&15)-8;
        x[2*i+c]=tabla[c].numero(u)-tabla[c].cero;
    }
    meta.swap(b);
    return true;
}
inline bool compactar_estrecho(I* x,int n,Bytes& meta){
    meta.clear();
    Modelo m;
    return ajuste::detectar(x,n,m) && transformar(x,n,m,meta);
}
}

namespace onda::affine {
bool encode(I* x,int n,Bytes& meta){
    if(n>500000000 || std::fegetround()!=FE_TONEAREST)return false;
    Bytes source;
    if(!petal::afines::compactar_estrecho(x,n,source))return false;
    uLongf len=compressBound(source.size());
    meta.resize(4+len);
    U size=U(source.size());
    std::memcpy(meta.data(),&size,4);
    check(compress2(meta.data()+4,&len,source.data(),size,1)==Z_OK,"Error al codificar el mapa afín");
    meta.resize(len+4);
    return true;
}
struct Decoder::Body{petal::afines::Lector map;};
Decoder::Decoder()=default;
Decoder::~Decoder()=default;
void Decoder::init(const Bytes& meta,int n){
    check(meta.size()>4 && n<=500000000,"Mapa afín incompleto");
    uLongf len=get<U>(meta.data());
    uLong packed=meta.size()-4;
    check(len<=U(n)/4+4 && len>36,"Longitud de mapa afín inválida");
    Bytes src(len);
    check(uncompress2(src.data(),&len,meta.data()+4,&packed)==Z_OK
          && len==src.size() && packed+4==meta.size(),"Datos del mapa afín dañados");
    state=std::make_unique<Body>();
    check(state->map.iniciar(src.data(),src.size(),n),"Parámetros de mapa afín inválidos");
}
void Decoder::restore(I* x,int pos,int n){
    check(state && state->map.ventana(x,pos,n),"Error de restauración del mapa afín");
}
}
