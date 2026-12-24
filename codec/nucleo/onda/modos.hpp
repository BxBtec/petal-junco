#pragma once
#include "perfiles.hpp"
namespace onda {
// Los comandos publicados se resuelven acá. Los identificadores históricos
// permiten reproducir los cambios de a uno sin duplicar funciones del lector.
inline Options policy(const std::string& mode){
    Options op;
    if(mode.starts_with("esc:")){
        int h=0,c=0,l=0,a=0,b=0,p=0,x=0,y=0,r=0,s=0,k=0,v=0,w=0,o=0,t=0,fin=0;
        check(std::sscanf(mode.c_str(),"esc:%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d%n",&h,&c,&l,&a,&b,&p,&x,&y,&r,&s,&k,&v,&w,&o,&t,&fin)==15 && t>=0 && t<=6 && w>=0 && o>=0 && o<=48 && o%4==0 && fin==int(mode.size()) &&
              h>=-1 && h<100 && p>=0 && p<1000 && s>0 && s<100 && k>0 && k<100 && (!x || (x>=30 && x<70)) && (!y || (y>=2 && y<=20)),"Modo del escritor inválido");
        op=policy("junco1");op.hoja=h>=0?512:0;op.precio_hoja=float(h);op.cortes=c!=0;op.lados=l;op.lados_bajo=a*.001f;op.lados_alto=b*.001f;
        op.presupuesto=p;op.busca_cara=x;op.busca_barata=y;op.busca_regla=r;op.precio_silbo=s;op.precio_causal=k;op.cabeceras=v;op.precio_lectura=w*.001f;op.orden_max=o;op.vueltas=std::max(1,t);if(v==1)op.compactar_lpc=true;
        op.pares_max=36u<<20;
        return op;
    }
    // diadico_<hoja>_<precio por hoja en bits>_<semilla del control, 0 sin control>
    if(mode.starts_with("diadico_")){
        int a=0,b=0,c=0;check(std::sscanf(mode.c_str(),"diadico_%d_%d_%d",&a,&b,&c)==3 && (a==512||a==1024||a==2048||a==4096) && b>=0 && c>=0,"Modo diádico inválido");
        op=policy("junco1");op.hoja=a;op.precio_hoja=float(b);op.azar=c;return op;
    }
    if(mode.size()==7 && mode.starts_with("azahar") && mode[6]>='0' && mode[6]<='9'){
        int k=mode.back()-'0';
        static constexpr const char* raiz[]={"tulipa1","tulipa8","tulipa9","armonia1","armonia2",
                                             "armonia5","junco1","armonia2","armonia2","tulipa8"};
        op=policy(raiz[k]);op.compactar_lpc=true;
        if(k==7 || k==9){op.precio_causal=24;op.precio_silbo=6;}
        if(k==8){op.precio_causal=44;op.precio_silbo=8;op.umbral_silbo=1024;}
        return op;
    }
#ifdef PETAL_PRECISION
    if(mode.size()==5 && mode.starts_with("cala") && mode[4]>='1' && mode[4]<='9'){
        int k=mode[4]-'0';
        op=policy(k<=5?"opal3":k==6?"arco9":k==9?"opal6":"opal7");
        if(k<=4)op.selector_precision=k==4?2:k;
        if(k>=4)op.control_memoria=13;
        if(k==8)op.foco=50;
        return op;
    }
#endif
    if(mode.size()==7 && mode.starts_with("tulipa") && mode[6]>='0' && mode[6]<='9'){
        int k=mode.back()-'0';
        static constexpr const char* raiz[]={"espiga0","espiga1","espiga1","espiga6","espiga6",
                                            "espiga1","espiga6","espiga6","espiga6","espiga6"};
        op=policy(raiz[k]);
        op.columns=6;op.duration=0;op.estimation=3;op.tallo=true;
        if(k==2 || k==4)op.cross=0;
        if(k>=5){
            op.precio_silbo=k==7 || k==9?32:8;
            if(k==8 || k==9){
                op.causal=4;op.precio_causal=k==8?36:64;
            }
        }
        if(k==2)op.order=4;
        return op;
    }
    if(mode.size()==8 && mode.starts_with("armonia") && mode[7]>='1' && mode[7]<='6'){
        op=policy("junco1");
        op.faro=48+mode[7]-'0';op.alternar=13;
        if(mode.back()=='6')op.affine=false;
        return op;
    }
    if(mode=="w30" || mode=="w31"){
        op=policy("w20");op.precision=mode=="w30"?30:31;
        return op;
    }
    if(mode.size()==5 && mode.starts_with("opal") && mode[4]>='0' && mode[4]<='9'){
        op=policy("arco2");op.foco=40+mode[4]-'0';
        return op;
    }
    if(mode.size()==6 && mode.starts_with("junco") && mode[5]>='1' && mode[5]<='8'){
        static constexpr int costo[]={30,8,60,30,30,30,8,60};
        static constexpr const char* base[]={"brote1","brote1","brote1","brote2",
                                             "brote3","brote6","brote6","brote6"};
        int k=mode[5]-'1';op=policy(base[k]);op.precio_causal=costo[k];
        return op;
    }
    if(mode.size()==6 && mode.starts_with("brote") && mode[5]>='1' && mode[5]<='9'){
        static constexpr int precio[]={7,3,15,30,7,7,3,7,7};
        int k=mode.back()-'1';op=policy(k==4?"faro12":k==5?"faro46":"faro13");
        op.precio_silbo=precio[k];op.umbral_silbo=k==7?0:2048;
        // Faro reemplazaba los taps de los ensayos 7 y 9 por 104.
        // Esos dos identificadores reproducen las pruebas 2 y 1.
        return op;
    }
    if(mode.size()==6 && mode.starts_with("linfa") && mode[5]>='0' && mode[5]<='5'){
        static constexpr const char* base[]={"faro45","faro45","fanal7","faro12","faro13","silbo7"};
        int k=mode.back()-'0';op=policy(base[k]);
        op.alternar=k==1?48:13;
        return op;
    }
    if(mode=="rayo0" || mode=="rayo1" || mode=="rayo2" || mode=="rayo3"){
        static constexpr const char* base[]={"col3fija","col0fija","espiga0","col3fija"};
        int k=mode.back()-'0';op=policy(base[k]);
        op.map=op.gain=op.digital=false;
        if(k==3)op.light=2;
        return op;
    }
    if(mode.size()==6 && mode.starts_with("faro") &&
            mode[4]>='0' && mode[4]<='4' && mode[5]>='0' && mode[5]<='9'){
        op=policy("fanal7");op.faro=(mode[4]-'0')*10+mode[5]-'0';
        check(op.faro>=1 && op.faro<=48,"Opción de Faro inválida");
        return op;
    }
    if(mode=="arco9" || mode=="arco10" || mode=="arco11" || mode=="arco12"){
        op=policy("arco2");op.foco=mode=="arco9"?33:34+mode.back()-'0';
        return op;
    }
    if(mode=="arco6" || mode=="arco7" || mode=="arco8"){
        op=policy("arco2");op.foco=24+mode.back()-'0';
        return op;
    }
    if(mode.size()==6 && mode.starts_with("fanal") && mode[5]>='1' && mode[5]<='8'){
        int k=mode[5]-'0';
        op=policy("senda93");op.fanal=k;
        if(k>=5){op.quick=0;op.silbo=6;}
        return op;
    }
    if(mode=="w28"){
        op=policy("w26");op.precision=28;
        return op;
    }
    if(mode=="w27"){
        op=policy("w20");op.precision=27;
        return op;
    }
    if(mode=="trio1" || mode=="trio2"){
        op=policy("arco2");op.foco=17+mode.back()-'0';
        return op;
    }
    if(mode=="control1" || mode=="control2" || mode=="control3"){
        op=policy("arco1");op.control_memoria=mode.back()-'0';
        return op;
    }
    if(mode.size()==7 && mode.starts_with("corola") && mode[6]>='1' && mode[6]<='6'){
        op=policy("arco1");op.control_memoria=3+mode[6]-'0';
        return op;
    }
    if(mode.size()==6 && mode.starts_with("fruto") && mode[5]>='1' && mode[5]<='8'){
        op=policy("arco1");op.control_memoria=9+mode[5]-'0';
        return op;
    }
    if(mode=="w29" || mode=="w29b" || mode=="w29c" || mode=="w29d"){
        op=policy("w24");op.precision=29;
        op.espectro=mode=="w29"?0:mode=="w29b"?1:mode=="w29c"?2:3;
        return op;
    }
    if(mode=="silbo1" || mode=="silbo6" || mode=="silbo7"){
        op=policy("unisono");op.unison=false;op.silbo=mode.back()-'0';
        return op;
    }
#ifdef PETAL_PULSO
    if(mode=="magnolia4" || mode=="magnolia5" || mode=="magnolia6"){
        op=policy("magnolia1");op.copa=mode.back()-'0';
        return op;
    }
    if(mode=="magnolia1" || mode=="magnolia2" || mode=="magnolia3"){
        op=policy("cumbre9");op.mix=37+mode.back()-'0';
        if(op.mix==38)op.ensemble=0;
        return op;
    }
    if(mode=="norte1" || mode=="norte2"){
        op=policy("cuarzo3");op.orden_enlace=4;op.foco=25+mode.back()-'0';
        return op;
    }
    if(mode=="norte3" || mode=="norte4"){
        op=policy("cumbre9");op.mix=31+mode.back()-'0';
        return op;
    }
    if(mode=="norte5" || mode=="norte6"){
        op=policy("norte1");op.foco=mode=="norte5"?28:29;
        return op;
    }
    if(mode=="norte7" || mode=="norte8"){
        op=policy("cumbre9");op.mix=mode=="norte7"?36:37;
        return op;
    }
#endif
    if(mode.size()==5 && mode.starts_with("arco") && mode[4]>='1' && mode[4]<='5'){
        constexpr const char* base[]={"unisono","dueto2","foco1","dueto5","cuarzo3"};
        op=policy(base[mode[4]-'1']);
        op.minlag=64;
        op.orden_enlace=4;
        op.picos=12;
        return op;
    }
    if(mode.size()==5 && mode.starts_with("pico") && mode[4]>='1' && mode[4]<='4'){
        constexpr const char* base[]={"w20p0","dueto2","cuarzo3","cumbre9"};
        op=policy(base[mode[4]-'1']);op.picos=12;return op;
    }
    if(mode.size()==7 && mode.starts_with("cuarzo") && mode[6]>='1' && mode[6]<='5'){
        op=policy("unisono");op.foco=20+mode[6]-'0';op.minlag=64;
#ifndef PETAL_PULSO
        check(op.foco<=22,"Se necesita Pulso para este perfil");
#endif
        return op;
    }
    if(mode.size()==6 && mode.starts_with("dueto") && mode[5]>='1' && mode[5]<='7'){
        op=policy("unisono");op.foco=10+mode[5]-'0';return op;
    }
    if(mode.size()==6 && mode.starts_with("valsa") && mode[5]>='0' && mode[5]<='8'){
        op=policy("unisono");op.foco=mode[5]-'0';op.minlag=64;return op;
    }
    if(mode.size()==6 && mode.starts_with("valsb") && mode[5]>='0' && mode[5]<='8'){
        op=policy("unisono");op.foco=mode[5]-'0';op.minlag=1024;return op;
    }
    if(mode.size()==5 && mode.starts_with("foco") && mode[4]>='1' && mode[4]<='8'){
        op=policy("unisono");op.foco=mode[4]-'0';return op;
    }
    if(mode=="unisono"){
        op=policy("canto2");
        op.mix=op.quick=op.ensemble=op.route=op.minlag=0;op.memory=4;op.unison=true;
        return op;
    }
    if(mode.size()==7 && mode.starts_with("compas") && mode[6]>='0' && mode[6]<='9'){
        op=policy("canto5");
        op.mix=24+(mode[6]-'0');op.ciclos=4;op.amplio=true;
        return op;
    }
#ifdef PETAL_PULSO
    if(mode.size()==7 && mode.starts_with("cumbre") && mode[6]>='1' && mode[6]<='9'){
        op=policy(std::string("compas")+mode[6]);op.entropy=5;
        return op;
    }
    if(mode=="corona1"||mode=="corona2"){
        op=policy(mode=="corona1"?"brujula3":"brujula5");
        op.entropy=5;return op;
    }
    if(mode=="recalcular"||mode=="recalcular3")return op;
    if(mode=="semilla"||mode=="semilla2"||mode=="semilla3"){
        op=policy("canto5");op.entropy=mode=="semilla"?3:mode=="semilla2"?4:5;
        return op;
    }
#endif
    if(mode.size()==8 && mode.starts_with("brujula") && mode[7]>='0' && mode[7]<='5'){
        op=policy("canto5");op.mix=18+(mode[7]-'0');
        return op;
    }
    if(mode.size()==5 && mode[0]=='w' && mode[1]>='1' && mode[1]<='3' && mode[2]>='0' && mode[2]<='9' &&
            mode[3]=='p' && mode[4]>='0' && mode[4]<='9'){
        op=policy(mode.substr(0,3));op.depth=mode[4]-'0';return op;
    }
    if(mode.size()==7 && mode.starts_with("sonda") && mode[5]>='0' && mode[5]<='9' &&
            mode[6]>='0' && mode[6]<='6'){
        op=policy(std::string("dupla")+mode[5]);op.estimation=mode[6]-'0';
        return op;
    }
    if(mode.size()==7 && mode.starts_with("senda") && mode[5]>='0' && mode[5]<='9' &&
            mode[6]>='0' && mode[6]<='6'){
        static constexpr const char* roots[]={"espiga0","espiga1","espiga2","espiga3","espiga4",
                                              "espiga5","espiga6","espiga7","lirio8","lirio9"};
        int k=mode[5]-'0';
        op=policy(roots[k]);op.estimation=mode[6]-'0';
        if(k==4){op.cross=1;op.order=12;}
        if(k==5)op.order=12;
        if(k==8 || k==9)op.density=2;
        return op;
    }
    if(mode.size()==6 && mode.starts_with("dupla") && mode[5]>='0' && mode[5]<='9'){
        static constexpr const char* roots[]={"espiga0","espiga1","espiga2","espiga3","espiga4",
                                              "espiga5","espiga6","espiga7","lirio8","lirio9"};
        int k=mode[5]-'0';
        op=policy(roots[k]);op.columns=6;op.duration=0;
        if(k==4){op.cross=1;op.order=12;}
        if(k==5)op.order=12;
        return op;
    }
    if(mode.size()==7 && mode.starts_with("espiga") && mode[6]>='0' && mode[6]<='9'){
        static constexpr const char* roots[]={"col0fija","col0a10","col0a10x","col0b16b","a10",
                                              "a10x","b16x","vuelo5","orbita6","centroar"};
        int k=mode[6]-'0';
        op=policy(roots[k]);op.memory=op.quick=0;
        op.digital=true;op.density=2;op.light=2;
        if(k==6)op.order=12;
        return op;
    }
    if(mode.size()==7 && mode.starts_with("timbre") && mode[6]>='0' && mode[6]<='8'){
        int k=mode[6]-'0';
        op=policy("w16");op.digital=true;op.density=2;
        if(k>=5){
            op.precision=k%2?19:20;
            if(k<=6){op.quick=3;op.memory=4;}
            else op.light=2;
        }
        if(k==1){op.quick=3;op.memory=4;}
        if(k==2)op.light=2;
        if(k==3 || k==4){
            op=policy("loto0");op.mix=k==3?16:17;op.composition=1;
            op.route=80;
        }
        return op;
    }
    if(mode.size()==6 && mode.starts_with("canto") && mode[5]>='0' && mode[5]<='6'){
        int k=mode[5]-'0';
        op=policy(k<3?"loto0":"loto5");
        op.composition=k%3;
        if(k>=3)op.mix=k==6?15:14;
        if(k==6)op.composition=2;
        return op;
    }
    if(mode.size()==5 && mode.starts_with("loto") && mode[4]>='0' && mode[4]<='5'){
        int k=mode[4]-'0';
        op=policy("rocio4");op.exact=true;op.density=2;
        if(k>0)op.mix=k+8;
        if(k==1)op.route=128;
        if(k==2)op.route=96;
        if(k==3)op.entropy=2;
        if(k==4)op.memory=op.ensemble=op.route=0;
        if(k==5){op.entropy=2;op.route=48;op.floor=3;}
        return op;
    }
    if(mode.size()==6 && mode.starts_with("mapa1") && mode[5]>='0' && mode[5]<='4'){
        op=policy("acorde6");op.density=mode[5]-'0';return op;
    }
    if(mode.size()==6 && mode.starts_with("lirio") && mode[5]>='0' && mode[5]<='9'){
        static constexpr const char* base[]={"col0a10x","col0a10x","col0a10x","col0b16b",
                                            "a10","a10x","a10x","a10x","b16x","b16b"};
        int id=mode[5]-'0';op=policy(base[id]);op.digital=true;op.density=1;
        op.affine=op.strip=true;op.quick=3;op.memory=4;
        if(id==1 || id==2 || id==6 || id==7 || id==8)op.order=12;
        if(id==2 || id==7 || id==9)op.causal=9;
        if(id==7)op.duration=1;
        return op;
    }
    if(mode=="rocio4"||mode=="rocio5"||mode=="rocio6"||mode=="nucleo"||mode=="nucleo2"||mode=="nucleo3"){
        op=policy("rocio");
        op.floor=mode=="rocio4"?1:2;
        if(mode=="rocio6")op.entropy=2;
        if(mode.starts_with("nucleo")){
            op.mix=mode=="nucleo"?6:mode=="nucleo2"?7:8;
            op.route=48;op.entropy=2;op.floor=3;
        }
        return op;
    }
    if(mode.size()==7 && mode.starts_with("acorde") && mode[6]>='0' && mode[6]<='9'){
        static constexpr const char* base[]={"col0fija","col0a10","vuelo2","vuelo5","vuelo7",
                                              "orbita5","orbita6","orbita7","parif","parib"};
        op=policy(base[mode[6]-'0']);
        op.digital=true;op.quick=3;op.memory=4;
        return op;
    }
    if(mode=="rocio"||mode=="rocio2"||mode=="rocio3"){
        op=policy("brote");
        op.digital=true;op.match=5;
        if(mode=="rocio2")op.divide=1024;
        if(mode=="rocio3"){op.mix=0;op.route=128;}
        return op;
    }
    if(mode.size()==6 && mode.starts_with("calce") && mode[5]>='0' && mode[5]<='9'){
        static constexpr const char* base[]={"col0fija","col0a10","vuelo0","vuelo5","orbita6",
                                              "orbita7","parif","ruta3","brote","corola"};
        op=policy(base[mode[5]-'0']);op.digital=true;
        return op;
    }
    if(mode.size()==6 && mode.starts_with("tallo") && mode[5]>='0' && mode[5]<='9'){
        int id=mode[5]-'0';
        op=policy("nitida");
        op.order=32;op.temporal=2;op.cross=3;
        op.match=id<=5?id:id==6||id==8?0:4;
        if(id==6 || id==7)op.pre=1;
        if(id>=8)op.divide=1024;
        return op;
    }
    if(mode=="brote"||mode=="retrato"||mode=="corola"||mode=="jardin"||mode=="pistilo"){
        op=policy("nitida");
        op.mix=mode=="brote"?1:mode=="retrato"?2:mode=="corola"?3:mode=="jardin"?4:5;
        op.ensemble=1;op.route=op.mix==4?16:op.mix==3?48:64;
        if(op.mix==2)op.memory=op.ensemble=op.route=0;
        if(op.mix==4)op.limit_lags=64;
        if(op.mix==3||op.mix==4)op.entropy=2;
        return op;
    }
    if(mode.size()==7 && mode.starts_with("orbita") && mode[6]>='0' && mode[6]<='9'){
        int id=mode[6]-'0';
        op=policy(id==4||id==6||id==7||id==8?"vuelo7":"vuelo5");
        op.duration=id==0?2:3;
        op.affine=op.strip=true;
        if(id==2)op.taps=32;
        if(id==3||id==9){op.taps=112;op.order=20;op.cross=3;}
        if(id==5||id==6||id==7||id==9)op.temporal=2;
        if(id==7||id==8)op.basis=3;
        return op;
    }
    if(mode.starts_with("graves") || mode.starts_with("tinte")){
        bool direct=mode.starts_with("graves");
        auto sub=mode.substr(direct?6:5);
        check(sub=="parif"||sub=="b16b"||sub=="w4"||sub=="parib"||sub=="w1"||sub=="arco"||
              sub=="vuelo8"||sub=="vuelo5"||sub=="vuelo4","Base neural desconocida");
        op=policy(sub);op.entropy=direct?1:2;
        return op;
    }
    if(mode.size()==6 && mode.starts_with("vuelo") && mode[5]>='0' && mode[5]<='9'){
        static constexpr const char* base[]={"col0a10","e8x","b16a","a10b","b16b",
                                              "b16b","b16c","centroar","parif","parib"};
        int id=mode[5]-'0';
        op=policy(base[id]);op.memory=4;op.quick=id==4?1:2;
        if(id==3){op.order=12;op.causal=9;}
        if(id==5){op.causal=9;op.affine=true;}
        return op;
    }
    if(mode=="brisa"||mode=="borde"||mode=="trama"||mode=="pliegue"||mode=="seda"||
       mode=="puente"||mode=="comienzo"||mode=="fuerte"||mode=="nitida"||mode=="luz"||
       mode=="fondo"||mode=="arco"||mode=="fondow"||mode=="crucesw"||mode=="trenzaw"||
       mode=="trenza"||mode=="pesow"||mode=="ruta"||mode=="ruta1"||mode=="ruta2"||
       mode=="ruta3"||mode=="ruta4"||mode=="rutabase"||mode=="coro"||mode=="coro1"){
        op=policy("cruces");
        if(mode=="comienzo"){op.warm=true;return op;}
        op.refine=true;op.warm=true;op.causal=9;
        if(mode=="borde")op.fade=1;
        if(mode=="seda")op.fade=2;
        if(mode=="puente")op.fade=3;
        if(mode=="trama")op.divide=1024;
        if(mode=="pliegue"){op.divide=1024;op.fade=2;}
        if(mode=="fuerte"||mode=="nitida"||mode=="luz"||mode=="arco"||mode=="trenza"||
           mode=="trenzaw"||mode=="pesow"||mode=="coro"||mode=="coro1")op.robust=true;
        if(mode=="nitida"||mode=="arco"||mode=="trenza"||mode=="trenzaw"||mode=="pesow")op.fade=2;
        if(mode=="luz"||mode=="arco"){op.divide=1024;}
        if(mode=="fondo"||mode=="fondow"||mode=="trenza"||mode=="trenzaw")op.pre=1;
        if(mode=="coro"||mode=="coro1"){op.pre=mode=="coro"?2:1;op.minlag=64;op.limit_lags=64;op.window=2048;}
        if(mode.ends_with("w")){
            auto slim=policy("w3");op.precision=3;op.causal=0;op.depth=0;
            op.basis=0;op.strip=false;op.taps=slim.taps;
        }
        if(mode.starts_with("ruta")){
            op=policy("estrato");op.route=96;
            if(mode!="ruta1")op.ensemble=1;
            if(mode=="ruta2"||mode=="ruta3"||mode=="ruta4"){
                op.refine=true;op.warm=true;op.causal=9;
                if(mode=="ruta3"||mode=="ruta4"){
                    op.anchors=op.pulse=op.neighbors=true;op.spacing=1;
                }
                if(mode=="ruta4")op.robust=true;
            }
            if(mode=="rutabase")op.route=0;
        }
        return op;
    }
    if(mode=="fija"||mode=="fijax"||mode=="fijay"||mode=="fijao"||mode=="fijaoa"||
       mode=="fijab"||mode=="fijac"){
        op.order=-1;op.cross=mode=="fijax"?1:0;
        if(mode=="fijao"||mode=="fijaoa"||mode=="fijab"||mode=="fijac"){
            op.cascade=true;op.depth=6;op.taps=mode=="fijab"?104:mode=="fijac"?56:80;op.basis=1;
        }
        if(mode=="fijaoa"||mode=="fijay")op.causal=10;
        return op;
    }
    if(mode.starts_with("col") && mode.size()>4 && mode[3]>='0' && mode[3]<='4'){
        auto sub=mode.substr(4);
        check(sub.starts_with("fija")||sub=="v4"||sub=="v8"||sub=="a10"||sub=="a10x"||sub=="a10b"||
              sub=="b16a"||sub=="b16b"||sub=="centroar"||sub=="v8x",
              "Modo de columnas desconocido");
        op=policy(sub);
        op.columns=1+mode[3]-'0';op.duration=0;
        return op;
    }
    if(mode=="w1"||mode=="w2"||mode=="w3"||mode=="w4"||mode=="w5"||mode=="w6"||mode=="w7"||mode=="w8"||
       mode=="w9"||mode=="w10"||mode=="w11"||mode=="w12"||
       mode=="w13"||mode=="w14"||mode=="w15"||mode=="w16"||
       mode=="w17"||mode=="w18"||mode=="w19"||mode=="w20"||
       mode=="w21"||mode=="w22"||mode=="w23"||mode=="w24"||mode=="w25"||mode=="w26"||
       mode=="w5d"||mode=="w6d"||
       mode=="w3a"||mode=="w3b"||mode=="w3m"||mode=="w2m"||mode=="w4m"){
        op.precision=(mode.size()==3 && mode[2]>='0' && mode[2]<='9')?
                     10*(mode[1]-'0')+mode[2]-'0':mode[1]-'0';
        op.cascade=true;
        op.depth=op.precision<=2 || op.precision==4 || op.precision==10 ||
                 op.precision==14 || op.precision==16 || op.precision==19 || op.precision==20?6:0;
        if(op.precision==23 || op.precision==25)op.depth=2;
        op.taps=64;
        op.digital=mode.ends_with('d');
        op.affine=true;op.duration=3;
        if(mode=="w3a")op.causal=9;
        if(mode=="w3b")op.causal=8;
        if(mode.ends_with('m')){op.memory=4;op.window=4096;op.pre=2;}
        return op;
    }
    if(mode=="unico"||mode=="media"||mode=="lejano"||mode=="desfase"||mode=="pesos"||
       mode=="dueto"||mode=="petalo"||mode=="petalop"||mode=="refinar"||mode=="vecinos"||
       mode=="armonia"||mode=="variar"||mode=="cruces"||mode=="doble"||mode=="ramo"||
       mode=="timbre"||mode=="cambios"||mode=="pasajes"||mode=="lazos"||mode=="ondas"){
        op=policy("estrato");
        if(mode=="unico")op.control=1;
        if(mode=="media")op.control=2;
        if(mode=="lejano")op.control=3;
        if(mode=="desfase")op.control=4;
        if(mode=="pesos")op.control=5;
        if(mode=="dueto")op.control=6;
        if(mode=="refinar")op.refine=true;
        if(mode=="armonia")op.memory=1;
        if(mode=="vecinos"){op.minlag=64;op.spacing=1;op.neighbors=true;op.limit_lags=64;}
        if(mode=="variar"){op.minlag=64;op.spacing=1;op.neighbors=true;op.limit_lags=64;op.refine=true;}
        if(mode=="cruces"){op.anchors=true;op.pulse=true;op.spacing=1;op.neighbors=true;}
        if(mode=="petalo"||mode=="petalop"||mode=="doble"||mode=="ramo")op.causal=9;
        if(mode=="petalop")op.basis=3;
        if(mode=="doble")op.ensemble=1;
        if(mode=="ramo")op.ensemble=2;
        if(mode=="timbre"){op.pre=0;op.minlag=64;op.limit_lags=64;op.spacing=1;op.neighbors=true;}
        if(mode=="cambios"){op.pre=4;op.minlag=64;op.limit_lags=64;op.spacing=1;op.neighbors=true;}
        if(mode=="pasajes"){op.minlag=64;op.limit_lags=64;op.spacing=1;op.neighbors=true;op.window=2048;}
        if(mode=="lazos"){op.pre=1;op.minlag=64;op.limit_lags=64;op.spacing=1;op.neighbors=true;op.window=2048;}
        if(mode=="ondas"){op.pre=0;op.anchors=true;op.spacing=1;op.neighbors=true;}
        return op;
    }
    for(auto [tag,code]:{std::pair{"a6",56},{"a8",72},{"a10",80},{"b8",88},{"b12",96},{"b16",104},{"b20",112}}){
        if(mode==tag || mode==std::string(tag)+"x" || mode==std::string(tag)+"a" ||
           mode==std::string(tag)+"b"||mode==std::string(tag)+"c"){
            op.taps=code;op.cascade=true;op.depth=6;op.basis=1;
            op.order=mode.ends_with("b")?16:mode.ends_with("c")?32:8;
            op.cross=op.order==32?3:op.order==16||mode.ends_with("x")?2:0;
            op.causal=mode.ends_with("a")?10:op.order>=16?8:0;
            op.duration=op.order==8?0:1;
            return op;
        }
    }
    if(mode=="q6"||mode=="q12"||mode=="q20"||mode=="q6x"||mode=="q12x"||mode=="q20x"||
       mode=="q12a"||mode=="q20a"||mode=="q6a"||mode=="q12d"||mode=="q20d"||
       mode=="q12b"||mode=="q20b"||mode=="q20m"){
        op.taps=mode.starts_with("q6")?24:mode.starts_with("q12")?40:48;
        op.cascade=true;op.depth=6;op.basis=1;
        op.order=mode.ends_with("m")?32:mode.ends_with("b")?16:8;
        op.cross=mode.ends_with("m")?3:mode.ends_with("b")||mode.ends_with("x")?2:0;
        op.causal=mode.ends_with("a")?10:mode.ends_with("d")?7:
                  mode.ends_with("b")||mode.ends_with("m")?8:0;
        op.duration=op.order==8?0:1;
        return op;
    }
    if(mode=="v4"||mode=="v8"||mode=="v12"||mode=="e4"||mode=="e8"||mode=="e12"||
       mode=="v8x"||mode=="u8"||mode=="u12"||mode=="e16"||mode=="e8x"||mode=="e8s"){
        op.order=mode.ends_with('4')?4:mode.ends_with("12")?12:mode.ends_with("16")?16:8;
        op.cross=mode.ends_with('x')?2:0;
        op.depth=mode[0]=='e'?6:mode[0]=='u'?2:0;
        op.cascade=true;op.taps=mode.ends_with('s')?32:op.depth==6?16:8;
        op.basis=op.depth?1:0;
        return op;
    }
    if(mode=="centro"||mode=="centro16"||mode=="centro48"||mode=="centro24"||
       mode=="centroar"||mode=="centron"||mode=="centrob"||mode=="centrol"||
       mode=="parim"||mode=="paris"||mode=="parif"||mode=="parie"||mode=="parib"||
       mode=="centropre"||mode=="centropos"){
        op.cascade=true;op.depth=6;op.basis=1;op.strip=true;op.duration=1;
        op.order=mode=="centro16"||mode=="centrol"?16:mode=="centro24"?24:mode=="centro48"?48:32;
        op.cross=op.order<=16?2:op.order<=32?3:4;
        op.causal=mode=="centroar"?9:mode=="centron"?0:mode=="centrol"?10:8;
        if(mode=="centrob"){op.temporal=2;op.duration=2;}
        if(mode=="centropre"){op.duration=2;op.causal=7;}
        if(mode=="centropos")op.basis=0;
        if(mode.starts_with("pari")){
            op.affine=true;op.duration=3;op.temporal=3;op.cross=4;op.order=48;
            if(mode=="paris"||mode=="parib")op.basis=3;
            if(mode=="parif"||mode=="parib")op.causal=9;
            if(mode=="parie")op.depth=0;
        }
        return op;
    }
    int id=0;
    while(id<6 && mode!=candidates[id])++id;
    if(id<6){
        int threads=op.workers;op=candidate(id);op.workers=threads;
    }
    else if(mode=="caudal"||mode=="tercera"||mode=="fuga"||mode=="deriva8"||mode=="deriva2"||
            mode=="deriva1"||mode=="segunda8"||mode=="segunda2"||mode=="sincopa"||mode=="deritmo"||
            mode=="memoria"||mode=="estribillo"||mode=="estrato"||mode=="latido"){
        op.cascade=true;op.depth=6;op.order=48;op.basis=1;
        op.affine=true;op.strip=true;op.memory=4;op.temporal=3;op.duration=3;
        op.window=mode=="deriva8"||mode=="segunda8"?8192:
                  mode=="deriva2"||mode=="segunda2"?2048:mode=="deriva1"?1024:4096;
        op.pre=(mode=="segunda8"||mode=="segunda2"||mode=="estrato")?2:mode=="caudal"?3:
               mode=="tercera"?4:mode=="fuga"?5:1;
        if(mode=="sincopa"){op.neighbors=true;op.spacing=1;op.minlag=64;op.limit_lags=64;}
        if(mode=="deritmo")op.pulse=true;
        if(mode=="memoria"||mode=="latido"){op.causal=4;op.temporal=2;op.duration=2;op.order=32;}
        if(mode=="latido"){op.causal=3;op.temporal=0;op.duration=1;op.order=16;op.cross=2;op.limit_lags=16;}
        if(mode=="estribillo"||mode=="estrato")op.causal=2;
    }
    else if(mode=="paridad"||mode=="paridadar"||mode=="reflejo"||mode=="intercanal"||
            mode=="detalle"||mode=="agudos"||mode=="selectivo"||mode=="arcruce"||mode=="rapida"){
        op.cascade=true;op.depth=6;op.order=48;
        op.basis=mode.starts_with("paridad")?3:mode=="reflejo"?0:1;
        op.strip=true;op.affine=true;op.temporal=3;op.duration=3;
        op.causal=mode=="detalle"||mode=="paridadar"?2:mode=="agudos"?4:mode=="intercanal"?5:
                  mode=="selectivo"?3:mode=="arcruce"?6:0;
        if(mode=="rapida"){op.temporal=0;op.affine=false;op.order=16;op.duration=1;op.cross=2;op.causal=3;}
    }
    else if(mode=="ritmo"||mode=="grilla"||mode=="vecina"||mode=="ancla"||mode=="sonda"||
            mode=="derivada"||mode=="segunda"||mode=="juntas"||mode=="periodo"){
        op.cascade=true;op.depth=6;op.order=48;op.basis=1;
        op.affine=true;op.strip=true;
        op.memory=4;op.temporal=3;op.duration=3;op.window=4096;
        op.pulse=mode=="grilla"||mode=="ritmo"||mode=="juntas";
        op.anchors=mode=="ancla"||mode=="juntas";
        op.neighbors=mode=="vecina"||mode=="juntas"||mode=="ritmo";
        op.pre=mode=="derivada"?1:mode=="segunda"?2:0;
        op.spacing=op.neighbors||mode=="sonda"?1:0;
        if(mode=="periodo"||mode=="juntas"){op.minlag=96;op.limit_lags=64;op.spacing=1;}
    }
    else if(mode=="ar16"||mode=="ar32"||mode=="ar48"||mode=="arbal"||mode=="armat"||
            mode=="ardir"||mode=="arfrase"||mode=="arciclo"||mode=="ar16d"||mode=="arbase"){
        op.causal=true;op.cascade=true;op.depth=mode=="ardir"?0:6;
        op.basis=1;op.strip=true;
        op.order=mode=="ar16"||mode=="ar16d"||mode=="arbase"?16:mode=="ar32"?32:48;
        op.cross=op.order==16?2:op.order==32?3:4;
        op.duration=mode=="arbase"?0:mode=="ar16"?1:2;
        if(mode=="arbal"){op.temporal=2;op.affine=true;}
        if(mode=="armat"||mode=="ardir"||mode=="arfrase"||mode=="arciclo"){
            op.temporal=3;op.affine=true;op.duration=3;
        }
        if(mode=="arfrase"){op.memory=4;op.window=4096;}
        if(mode=="arciclo"){op.memory=4;op.window=2048;op.minlag=128;op.limit_lags=64;}
    }
    else if(mode=="frase2"||mode=="frase4"||mode=="frase8"||mode=="ciclo"||mode=="ciclo2"||
            mode=="ciclo4"||mode=="rapsodia"||mode=="ciclo8"||mode=="ciclo512"||mode=="sencilla"){
        op.memory=4;op.cascade=true;op.depth=6;op.order=48;
        op.basis=1;op.strip=true;op.affine=true;
        op.temporal=3;op.duration=3;
        op.window=mode=="ciclo512"?512:mode.ends_with("8")?8192:
                  mode.ends_with("4")?4096:mode.ends_with("2")?2048:1024;
        if(!mode.starts_with("frase")){op.minlag=128;op.limit_lags=64;}
        if(mode=="sencilla"){op.limit_lags=12;op.temporal=2;op.duration=2;}
        if(mode=="rapsodia"){op.depth=0;op.minlag=64;}
    }
    else if(mode=="motivo"||mode=="motivo512"||mode=="motivo256"||mode=="compas"||mode=="frase"||mode=="pulso"){
        op.memory=mode=="motivo512"?2:mode=="motivo256"?3:mode=="frase"?4:1;
        op.cascade=true;op.depth=6;op.order=48;
        op.basis=1;op.strip=true;op.affine=true;
        op.temporal=mode=="compas"||mode=="pulso"?2:3;
        op.duration=mode=="pulso"?2:3;
    }
    else if(mode=="afinar"||mode=="balancemax"||mode=="matizmax"||mode=="coste"){
        op.cascade=true;op.depth=6;op.order=48;
        op.basis=1;op.strip=true;op.duration=mode=="afinar"?2:3;op.affine=true;
        op.temporal=mode=="balancemax"?2:mode=="coste"?0:3;
    }
    else if(mode=="comun"||mode=="ramas"||mode=="matiz"||mode=="balance"||mode=="breve"
            ||mode=="ramas32"||mode=="ramas16"||mode=="ramas0"||mode=="ramas1"||mode=="ramas2"){
        op.cascade=true;op.depth=mode=="ramas0"?0:mode=="ramas1"?1:mode=="ramas2"?2:6;
        op.order=mode=="ramas32"?32:mode=="ramas16"?16:48;
        op.basis=1;op.strip=true;op.duration=2;
        op.temporal=mode=="matiz"?3:mode=="breve"?4:mode=="balance"?2:mode=="comun"?0:1;
    }
    else if(mode=="ms"||mode=="lr"||mode=="escalas"||mode=="duracion"||mode=="msd"||mode=="oct96"){
        op.cascade=true;op.depth=6;op.order=mode=="oct96"?96:48;
        op.basis=mode=="lr"?2:int(mode=="ms"||mode=="msd");
        op.duration=mode=="escalas"?1:((mode=="duracion"||mode=="msd")?2:0);
    }
    else if(mode=="neurona")op.selector=1;
    else if(mode=="neurona48")op.selector=2;
    else if(mode=="antigua"){op.legacy=true;op.depth=6;op.cascade=true;}
    else if(mode=="ligero")op.order=16;
    else if(mode=="profundo")op.order=64;
    else if(mode=="octavas"){op.depth=6;op.cascade=true;}
    else if(mode=="octavas16"){op.depth=6;op.cascade=true;op.taps=16;}
    else if(mode=="octavas48"){op.depth=6;op.cascade=true;op.order=48;}
    else if(mode=="octavas64"){op.depth=6;op.cascade=true;op.order=64;}
    else if(mode=="octavas4"){op.depth=4;op.cascade=true;}
    else if(mode=="onda48"){op.order=48;}
    else if(mode=="banda1")op.depth=1;
    else if(mode=="banda2")op.depth=2;
    else if(mode=="banda3")op.depth=3;
    else if(mode=="banda16"){op.depth=2;op.taps=16;}
    else if(mode=="banda64"){op.depth=2;op.taps=64;}
    else if(mode=="banda48"){op.depth=2;op.order=48;}
    else if(mode=="solo")op.cross=0;
    else if(mode=="corto")op.cross=3;
    else if(mode=="simple")op.normal=false;
    else if(mode=="plano")op.map=op.gain=false;
    else if(mode=="mapa")op.gain=false;
    else if(mode!="leer" && mode!="onda")throw std::runtime_error("Modo desconocido");
    return op;
}
}
