// G19. Bloques compartidos por el lector y el compresor de laboratorio.
#pragma once
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>
#include <zlib.h>

extern "C" int empacar18(const int32_t*,int,uint8_t*,uint64_t*,int32_t*);
extern "C" int restaurar18(int32_t*,int,const uint8_t*,const uint64_t*);
extern "C" int64_t estereo18(const int32_t*,int,int32_t*,uint8_t*,size_t,const uint8_t*,int);
extern "C" size_t ans_write11(const int32_t*,size_t,uint16_t*,size_t);
extern "C" int ans_read11(const uint16_t*,size_t,size_t,int32_t*);

namespace alta {
using B=uint8_t;
using U=uint32_t;
using I=int32_t;
using L=int64_t;
using Bytes=std::vector<B>;
using Pcm=std::vector<I>;
using File=std::unique_ptr<FILE,decltype(&std::fclose)>;
static_assert(std::endian::native==std::endian::little,"G19 requiere little endian");
inline void exigir(bool ok,const char* msg){if(!ok)throw std::runtime_error(msg);}

template<class T>inline T entero(const void* p){
    T v;
    std::memcpy(&v,p,sizeof(T));
    return v;
}
inline void variable(Bytes& d,U v){
    while(v>=128){d.push_back(B(v)|128);v>>=7;}
    d.push_back(B(v));
}

class Lector {
    const Bytes& b;
    size_t pos=0;
public:
    explicit Lector(const Bytes& datos):b(datos){}
    size_t queda()const{return b.size()-pos;}
    B byte(){
        exigir(queda(),"Parámetro truncado");
        return b[pos++];
    }
    U variable(){
        U v=0;
        for(int s=0;s<=28;s+=7){
            B a=byte();
            exigir(s<28||a<16,"Entero fuera de rango");
            v|=U(a&127)<<s;
            if(a<128)return v;
        }
        throw std::runtime_error("Entero inválido");
    }
    void tomar(void* dest,size_t n){
        exigir(n<=queda(),"Faltan datos en la cabecera de bloque");
        if(n)std::memcpy(dest,b.data()+pos,n);
        pos+=n;
    }
};

inline Bytes compactar(const Bytes& datos){
    if(datos.empty())return {};
    exigir(datos.size()<UINT32_MAX,"Metadatos excesivos");
    uLongf n=compressBound(datos.size());
    Bytes c(n+4);
    const U m=U(datos.size());
    std::memcpy(c.data(),&m,4);
    exigir(compress2(c.data()+4,&n,datos.data(),m,1)==Z_OK,"Falla de zlib");
    c.resize(n+4);
    return c;
}

inline Bytes expandir(const Bytes& c,size_t limite){
    if(c.empty())return {};
    exigir(c.size()>4,"Metadatos truncados");
    uLongf n=entero<U>(c.data());
    exigir(n && n<=limite,"Longitud de metadatos inválida");
    Bytes d(n);
    uLong k=c.size()-4;
    exigir(uncompress2(d.data(),&n,c.data()+4,&k)==Z_OK && n==d.size() && k==c.size()-4,
           "Metadatos comprimidos inválidos");
    return d;
}
inline void leer_todo(FILE* f,void* b,size_t n){
    exigir(!n||std::fread(b,1,n,f)==n,"Archivo truncado");
}
inline void escribir_todo(FILE* f,const void* b,size_t n){
    exigir(!n || std::fwrite(b,1,n,f)==n,"Falla de escritura");
}
struct Info {
    int n=0,hz=0,bits=24;
    bool valido()const{
        return (bits==24||bits==16) && hz>=8000 && hz<=384000 && n>0 && n<=500000000;
    }
};
// Entrada RIFF clásica, dos canales. La salida conserva muestras y tasa.
inline Pcm wav(const char* ruta,Info& info){
    File f(std::fopen(ruta,"rb"),std::fclose);
    exigir(bool(f),"No se pudo abrir la entrada");
    B h[40];
    leer_todo(f.get(),h,12);
    exigir(!std::memcmp(h,"RIFF",4)&&!std::memcmp(h+8,"WAVE",4),"Se requiere WAV RIFF");
    for(;;){
        leer_todo(f.get(),h,8);
        U size=entero<U>(h+4);
        if(!std::memcmp(h,"fmt ",4)){
            exigir(size>=16,"Falta el formato de audio");
            leer_todo(f.get(),h,16);
            info.bits=entero<uint16_t>(h+14);
            exigir(entero<uint16_t>(h)==1 && entero<uint16_t>(h+2)==2 &&
                   (info.bits==24||info.bits==16) && entero<uint16_t>(h+12)==info.bits/4,
                   "Se requiere WAV PCM clásico estéreo de 16 o 24 bits");
            info.hz=I(entero<U>(h+4));
            size-=16;
        }else if(!std::memcmp(h,"data",4)){
            exigir(info.hz && size && size%(info.bits/4)==0,"Bloque de muestras inválido");
            info.n=int(size/(info.bits/4));
            exigir(info.valido(),"Frecuencia o duración fuera del ensayo");
            long p=std::ftell(f.get());
            exigir(p>=0 && !std::fseek(f.get(),0,SEEK_END) && std::ftell(f.get())>=p+size &&
                   !std::fseek(f.get(),p,SEEK_SET),"Audio incompleto");
            break;
        }
        exigir(!std::fseek(f.get(),long(size)+(size&1),SEEK_CUR),"Bloque RIFF inválido");
    }
    int n=info.n*2;
    Pcm x(n);
    constexpr int k=32768;
    B b[3*k];
    for(int i=0;i<n;i+=k){
        int m=std::min(n-i,k);
        leer_todo(f.get(),b,m*(info.bits/8));
        if(info.bits==24){
            for(int j=0;j<m;j++)x[i+j]=b[3*j]+256*b[3*j+1]+65536*I(int8_t(b[3*j+2]));
        }else{
            for(int j=0;j<m;j++)x[i+j]=entero<int16_t>(b+2*j);
        }
    }
    return x;
}

inline void wav_out(const char* ruta,const Pcm& x,const Info& info){
    U tam=U(info.n)*(info.bits/4);
    U cab[11]={0x46464952,36+tam,0x45564157,0x20746d66,16,0x20001,U(info.hz),
               U(info.hz)*(info.bits/4),(U(info.bits)<<16)|U(info.bits/4),0x61746164,tam};
    File f(std::fopen(ruta,"wbx"),std::fclose);
    exigir(bool(f),"No se pudo crear el WAV o ya existe");
    escribir_todo(f.get(),cab,sizeof(cab));
    constexpr int k=32768;
    B b[3*k];
    int n=info.n*2;
    for(int i=0;i<n;i+=k){
        int m=std::min(n-i,k);
        if(info.bits==24){
            for(int j=0;j<m;j++){
                U v=U(x[i+j]);b[3*j]=B(v);b[3*j+1]=B(v>>8);b[3*j+2]=B(v>>16);
            }
        }else{
            for(int j=0;j<m;j++){
                U v=U(x[i+j]);b[2*j]=B(v);b[2*j+1]=B(v>>8);
            }
        }
        escribir_todo(f.get(),b,m*(info.bits/8));
    }
    exigir(!std::fclose(f.release()),"Cierre incorrecto de WAV");
}

struct Ans {
    std::vector<uint16_t> d;
    size_t inicio=0;
    size_t size()const{return (d.size()-inicio)*2;}
    const uint16_t* data()const{return d.data()+inicio;}
    explicit Ans(const Pcm& r):d(2*r.size()+2048){
        size_t n=ans_write11(r.data(),r.size()/2,d.data(),d.size()*2);
        exigir(n && n<=d.size()*2 && !(n&1),"Falla de escritura rANS");
        inicio=d.size()-n/2;
    }
    Ans(FILE* f,size_t n):d(n/2){
        exigir(n>=2 && !(n&1),"Cantidad impar de bytes de rANS");
        leer_todo(f,d.data(),n);
    }
    Pcm leer(int n)const{
        Pcm r(2*n);
        exigir(!ans_read11(data(),size(),n,r.data()),"Flujo rANS inválido");
        return r;
    }
};
}
