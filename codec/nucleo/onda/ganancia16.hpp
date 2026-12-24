// En un máster de 16 bits la ganancia puede cambiar entre secciones.
// Los ejemplos se distribuyen a lo largo de la obra y se evalúan por
// separado. El lector recibe sólo la transformación elegida y sus desvíos.
#pragma once
#include "ganancia.hpp"
namespace onda::grid {
constexpr int count16=16,span16=4096;
inline bool probe16(Reader& in,const Wave& s,std::vector<I>& sample,bool widen=false){
    if(s.stride!=4 || s.n<131072 || s.n>500000000u)return false;
    long pos=std::ftell(in.file.get());
    check(pos>=0,"Posición de audio no disponible");
    Bytes tmp(span16*4);
    sample.resize(2*span16*count16);
    std::vector<uint16_t> bins(2*65536);
    for(int j=0;j<count16;j++){
        U i=U(D(s.n-span16)*(2*j+1)/(2*count16));
        check(!std::fseek(in.file.get(),pos+4*long(i),SEEK_SET),"No se pudo muestrear PCM16");
        in.read(tmp.data(),tmp.size());
        auto dst=sample.data()+2*span16*j;
        unpack(tmp.data(),dst,span16,4);
        for(int k=0;k<2*span16;k++){
            int value=dst[k];
            if(std::abs(value)<8 || std::abs(value)>=32767)continue;
            auto& cell=bins[value+32768+(k&1)*65536];
            if(cell<128)cell++;
        }
    }
    check(!std::fseek(in.file.get(),pos,SEEK_SET),"Error al volver al audio");
    for(int c=0;c<2;c++){
        auto p=bins.data()+65536*c;
        D equal=0,near=0;
        for(int j=1;j<65536;j++){
            equal+=p[j]*(p[j]-1);near+=p[j]*p[j-1];
        }
        if(equal>=1024 && near*1000<equal*(widen?976:940))return true;
    }
    return false;
}
inline Escala fit16(const I* x,bool widen=false){
    using namespace petal::niveles;
    auto peaks=picos(x,span16*count16,widen?.028f:.055f);
    std::vector<I> sample;
    int edges[count16+1]{};
    for(int j=0;j<count16;j++){
        for(int k=0;k<span16;k+=8){
            int v=x[2*(span16*j+k)];
            if(v && std::abs(v)<32767)sample.push_back(v);
        }
        edges[j+1]=int(sample.size());
    }
    if(sample.size()<512)return {};
    std::vector<U> candidates;
    auto offer=[&](double gain,int slack){
        if(gain<1.025 || gain>32.)return;
        U v=bits(float(gain));
        for(int j=-slack;j<=slack;j++)candidates.push_back(v+j);
    };
    // Pasos comunes en dB y en bits. Para el resto se precisa el pico
    // espectral del histograma con un momento circular de las muestras.
    for(int i=2;i<=32;i++)offer(i,0);
    for(int i=1;i<=24;i++)offer(fijo::pow(10.,i/20.),0);
    for(double v:peaks){
        v=precisar(sample,v);
        for(double h:{v,1-v}){
            if(h<.03125 || h>.977)continue;
            double gain=1./h;
            offer(gain,4);
            offer(fijo::pow(10.,std::round(2000*fijo::log10(gain))/2000.),1);
        }
    }
    std::sort(candidates.begin(),candidates.end());
    candidates.erase(std::unique(candidates.begin(),candidates.end()),candidates.end());
    double best=.02*sample.size();
    Escala choice;
    for(U q:candidates)for(bool floor:{false,true}){
        Escala e{q,bits(1.f),floor};
        if(!e.valida())continue;
        double bits_per_value=fijo::log2(e.producto()),score=0;
        for(int j=0;j<count16;j++){
            int m=edges[j+1]-edges[j];
            if(m<64)continue;
            int errors=0;
            for(int t=edges[j];t<edges[j+1];t++){
                I v=sample[t];
                errors+=e.sintetizar(e.indice(v))!=v;
                if(errors*10>bits_per_value*m)break;
            }
            score+=std::max(0.,bits_per_value*m-errors*10.);
        }
        if(score>best){best=score;choice=e;}
    }
    return choice;
}
inline std::array<Escala,2> learn16(const std::vector<I>& probe,int workers,bool widen=false){
    if(workers<=1)return {fit16(probe.data(),widen),fit16(probe.data()+1,widen)};
    auto task=std::async(std::launch::async,[&]{return fit16(probe.data(),widen);});
    Escala b=fit16(probe.data()+1,widen);
    return {task.get(),b};
}
}
