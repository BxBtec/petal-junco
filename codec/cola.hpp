// Cola de etiquetas: datos opcionales después del último grupo de audio.
// Un archivo sin cola es byte por byte el que escribe Junco 1 y sus sucesores.
//   'J''T''A''G' | versión u32 = 1 | largo u32 | entradas | CRC-32 de todo lo anterior
//   entrada: largo de clave u16 | largo de valor u32 | clave ASCII en mayúsculas | valor
#pragma once
#include "nucleo/onda/pcm.hpp"
namespace onda::cola {
constexpr U marca=0x4741544au,version=1,maximo=16u<<20;
inline size_t restante(Reader& r){
    if(r.base)return r.remaining();
    auto f=r.file.get();
    long p=std::ftell(f);
    check(p>=0 && !std::fseek(f,0,SEEK_END),"No se pudo medir el archivo");
    long fin=std::ftell(f);
    check(fin>=p && !std::fseek(f,p,SEEK_SET),"No se pudo medir el archivo");
    return size_t(fin-p);
}
// Recorre las entradas. Devuelve false si alguna se sale del bloque.
template<class F> bool recorrer(const Bytes& b,F&& f){
    size_t i=0;
    while(i<b.size()){
        if(b.size()-i<6)return false;
        size_t k=b[i]|(size_t(b[i+1])<<8);
        size_t v=b[i+2]|(size_t(b[i+3])<<8)|(size_t(b[i+4])<<16)|(size_t(b[i+5])<<24);
        i+=6;
        if(!k || k>b.size()-i || v>b.size()-i-k)return false;
        for(size_t j=0;j<k;j++){B c=b[i+j];if(c<0x20 || c>0x7d || c=='=' || (c>='a' && c<='z'))return false;}
        f(reinterpret_cast<const char*>(b.data()+i),k,b.data()+i+k,v);
        i+=k+v;
    }
    return true;
}
inline Bytes leer(Reader& r){
    Bytes b;
    size_t queda=restante(r);
    if(!queda)return b;
    check(queda>=16,"La entrada tiene datos sobrantes");
    U h[3];r.read(h,12);
    check(h[0]==marca,"La entrada tiene datos sobrantes");
    check(h[1]==version,"Versión de etiquetas desconocida");
    check(h[2]<=maximo && queda==size_t(h[2])+16,"Etiquetas incompletas");
    b.resize(h[2]);r.read(b.data(),b.size());
    check(r.word()==crc(b.data(),b.size(),crc(h,12)),"Etiquetas dañadas");
    check(recorrer(b,[](auto...){}),"Etiquetas mal formadas");
    return b;
}
inline void terminar(Reader& r){(void)leer(r);r.end();}
inline Bytes armar(const Bytes& b){
    check(b.size()<=maximo && recorrer(b,[](auto...){}),"Etiquetas mal formadas o de más de 16 MiB");
    Bytes s;if(b.empty())return s;
    U h[3]={marca,version,U(b.size())};U c=crc(b.data(),b.size(),crc(h,12));
    s.resize(16+b.size());std::memcpy(s.data(),h,12);std::memcpy(s.data()+12,b.data(),b.size());std::memcpy(s.data()+12+b.size(),&c,4);
    return s;
}
}
