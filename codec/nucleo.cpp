// El núcleo se compila entero en esta unidad. Su main de laboratorio queda como nucleo_main.
#define main nucleo_main
#include "nucleo/onda/onda.cpp"
#undef main
#include "junco.h"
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
        std::string p=perfil?perfil:"normal";
        onda::check(p=="normal" || p=="fuerte","Los perfiles son normal y fuerte");
        onda::check(hilos>=1 && hilos<=32,"Se admiten entre 1 y 32 hilos");
        auto op=onda::policy(resolver(p));op.workers=hilos;onda::encode(wav,out,op);
    });
}
extern "C" int junco_descomprimir(const char* petal,const char* wav,int hilos,char* error){
    return hacer(wav,error,[&](onda::Writer& out){
        onda::check(hilos>=1 && hilos<=32,"Se admiten entre 1 y 32 hilos");onda::decode(petal,out,hilos);
    });
}
