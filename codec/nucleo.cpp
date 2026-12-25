// El núcleo se compila entero en esta unidad. Su main de laboratorio queda como nucleo_main.
#define main nucleo_main
#include "nucleo/onda/onda.cpp"
#undef main
#include "junco.h"
#include "unidades/unidades.hpp"
static void anotar(char* e,const char* m){if(e)std::snprintf(e,JUNCO_ERROR,"%s",m);}
template<class F> static int hacer(const char* destino,char* error,F&& f){
    try{
        onda::Writer out(destino);
        try{f(out);out.end();}catch(...){out.file.reset();std::remove(destino);throw;}
        return 1;
    }catch(const std::exception& e){anotar(error,e.what());return 0;}
}
extern "C" int junco_comprimir(const char* wav,const char* petal,const char* perfil,int hilos,char* error){
    return hacer(petal,error,[&](onda::Writer& out){
        const std::string p=perfil?perfil:"normal";
        onda::check(hilos>=1 && hilos<=32,"Se admiten entre 1 y 32 hilos");
        if(unidades::es_perfil(p))return unidades::comprimir(wav,out,p);
        onda::check(p=="compacto" || p=="compacto-fuerte","Los perfiles son minimo, rapido, medio, normal, fuerte, compacto y compacto-fuerte");
        auto op=onda::policy(resolver(p=="compacto"?"normal":"fuerte"));op.workers=hilos;onda::encode(wav,out,op);
    });
}
extern "C" int junco_descomprimir(const char* petal,const char* wav,int hilos,char* error){
    return hacer(wav,error,[&](onda::Writer& out){
        onda::check(hilos>=1 && hilos<=32,"Se admiten entre 1 y 32 hilos");
        if(unidades::reconocer(petal))unidades::descomprimir(petal,out);else onda::decode(petal,out,hilos);
    });
}
