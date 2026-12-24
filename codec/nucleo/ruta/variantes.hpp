// Candidatos de la exploración. Todos comparten el mismo formato de Onda.
#pragma once
#include "doble.hpp"
#include <string>
namespace petal::ruta::doble {
inline Ajuste variante(const std::string& mode){
    Ajuste c;
    auto& o=c.muestra;
    // Amplía la prueba a grupos débiles para poder medir la frontera.
    o.votos=3;o.grupo_min=4096;
    if(mode.size()>2 && mode[0]=='b' && mode[1]=='a' && mode!="bajo"){
        c=variante("ftres2");auto& b=c.bandas;b.tipo=2;
        if(mode=="base3")b.tipo=0;
        else if(mode=="baganancia")b.tipo=1;
        else if(mode=="bapar"){}
        else if(mode=="badoble")b.tipo=3;
        else if(mode=="bacorto")b.porciones=2;
        else if(mode=="balargo")b.porciones=8;
        else if(mode=="batotal")b.porciones=16;
        else if(mode=="badescarta")b.descartar=true;
        else if(mode=="barapido"){b.porciones=3;b.iterar=1;}
        else if(mode=="basuave"){b.regular=.025;b.margen=6.;}
        else if(mode=="bafirme"){b.regular=.008;b.margen=10.;b.iterar=1;b.descartar=true;}
        else if(mode=="baclara"){b.tipo=3;b.descartar=true;b.porciones=8;}
        else if(mode=="bacorta"){b.porciones=4;b.descartar=true;o.paso=1024;}
        else if(mode=="bafina"){b.porciones=8;b.descartar=true;o.segmentos=8;}
        else if(mode=="bauno"){b.porciones=8;b.descartar=true;o.previo=1;}
        else throw std::runtime_error("Medición por octavas desconocida");
        return c;
    }
    if(mode.size()>2 && mode[0]=='f' && mode.back()>='1' && mode.back()<='4'){
        auto sub=mode.substr(1,mode.size()-2);
        c=variante(std::string("vextra")+mode.back());c.familia=3;
        if(sub=="dos")c.familia=2;
        else if(sub=="tres"){}
        else if(sub=="cuatro")c.familia=4;
        else if(sub=="cinco")c.familia=5;
        else if(sub=="fina")o.segmentos=8;
        else if(sub=="ligera"){o.candidatos=8;o.segmentos=3;}
        else if(sub=="breve")o.paso=1024;
        else if(sub=="amplia"){o.candidatos=24;o.segmentos=6;}
        else if(sub=="borde"){o.candidatos=24;o.segmentos=6;o.paso=1024;}
        else if(sub=="regular"){c.incremento=.05f;o.umbral=.05f;}
        else if(sub=="pura"){o.segmentos=6;c.limite=.99999f;}
        else throw std::runtime_error("Familia desconocida de PETAL Ruta");
        return c;
    }
    if(mode.size()>2 && mode[0]=='v' && mode.back()>='1' && mode.back()<='4'){
        auto sub=mode.substr(1,mode.size()-2);
        c.vectorial=true;c.grabar=2;
        o.paso=2048;o.previo=mode.back()-'0';
        if(sub=="dos"){}
        else if(sub=="solo")c.adicional=0;
        else if(sub=="grande")o.paso=4096;
        else if(sub=="breve")o.paso=1024;
        else if(sub=="cerca")c.vecinos=1;
        else if(sub=="lento")c.grabar=3;
        else if(sub=="pronto")c.grabar=1;
        else if(sub=="ancha"){o.candidatos=16;c.vecinos=1;}
        else if(sub=="junta"){c.compartir=true;c.arrastre=true;}
        else if(sub=="extra"){
            c.compartir=true;c.arrastre=true;c.vecinos=1;
            o.candidatos=16;o.locales=28;o.globales=24;
        }
        else if(sub=="ligera"){o.candidatos=6;o.segmentos=3;c.arrastre=true;}
        else throw std::runtime_error("Variante vectorial desconocida de PETAL Ruta");
        return c;
    }
    if(mode=="una2"){c.adicional=0;}
    else if(mode=="una1"){c.adicional=0;o.previo=1;}
    else if(mode=="dos2"){}
    else if(mode=="dos1"){o.previo=1;}
    else if(mode=="picos2"){c.adicional=1;}
    else if(mode=="picos1"){c.adicional=1;o.previo=1;}
    else if(mode=="cerca2"){c.vecinos=1;}
    else if(mode=="cerca1"){c.vecinos=1;o.previo=1;}
    else if(mode=="ancha"){o.candidatos=16;c.vecinos=1;}
    else if(mode=="bajo"){o.candidatos=4;o.segmentos=2;}
    else if(mode=="costo2"){o.segmentos=2;}
    else if(mode=="costo1"){o.segmentos=2;o.previo=1;}
    else if(mode=="robusta2"){c.robusto=1;}
    else if(mode=="robusta1"){c.robusto=1;o.previo=1;}
    else if(mode=="peso2"){c.robusto=2;}
    else if(mode=="peso1"){c.robusto=2;o.previo=1;}
    else if(mode=="fundida"){c.grabar=2;}
    else if(mode=="breve2"){o.paso=2048;}
    else if(mode=="breve1"){o.paso=2048;o.previo=1;}
    else if(mode=="larga2"){o.paso=8192;}
    else if(mode=="larga1"){o.paso=8192;o.previo=1;}
    else if(mode=="flexible"){c.incremento=.004f;o.umbral=.007f;}
    else if(mode=="firme"){c.incremento=.045f;o.umbral=.06f;}
    else if(mode=="agil"){c.adicional=1;o.segmentos=2;o.candidatos=6;}
    else if(mode=="legado"){o.votos=6;o.grupo_min=8192;c.adicional=0;}
    else throw std::runtime_error("Variante desconocida de PETAL Ruta");
    return c;
}
}
