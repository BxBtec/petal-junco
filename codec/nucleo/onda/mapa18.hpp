// El mapa de niveles de G18 (empacar18) por pasadas, sin cargar la obra. Mismas decisiones y misma tabla.
#pragma once
#include "pcm.hpp"
#include "ralo.hpp"
namespace onda {
struct Mapa18 {
    using Visita=std::function<void(const I*,int,int)>;
    using Pasada=std::function<void(const Visita&)>;
    Bytes mascara;
    Ralo r[2];
    std::vector<D> p;
    bool prepare(int n,const Pasada& pasar,Bytes& meta){
        namespace nv=::niveles;
        const int grupos=(n+nv::tile-1)/nv::tile;int activos=n;
        p.assign(2*nv::palabras,0);
        {
            std::vector<D> dos(2*nv::palabras);
            pasar([&](const I* x,int,int k){for(int i=0;i<2*k;i++){const int j=nv::pos(x[i],i&1);const D b=nv::bit(x[i]);dos[j]|=p[j]&b;p[j]|=b;}});
            mascara.assign(grupos,1);
            if(!nv::admisible(p.data())){
                std::fill(p.begin(),p.end(),0);activos=0;
                pasar([&](const I* x,int i0,int k){
                    for(int a=0;a<k;a+=nv::tile){
                        const int b=std::min(k,a+nv::tile);int cuenta[2]={};
                        for(int i=2*a;i<2*b;i++)cuenta[i&1]+=bool(dos[nv::pos(x[i],i&1)]&nv::bit(x[i]));
                        if(10*std::min(cuenta[0],cuenta[1])<9*(b-a)){mascara[(i0+a)/nv::tile]=0;continue;}
                        activos+=b-a;
                        for(int i=2*a;i<2*b;i++)p[nv::pos(x[i],i&1)]|=nv::bit(x[i]);
                    }
                });
                if(activos<n/3 || !nv::admisible(p.data()))return false;
            }
        }
        for(int c=0;c<2;c++){
            const D* q=p.data()+c*nv::palabras;r[c].iniciar(q,nv::palabras);auto& v=r[c].grande;v.reserve(r[c].total+1);
            for(int j=0;j<nv::prof;j+=nv::tile){ // la cuenta de niveles::tabla<false>, en orden
                int faltan=0;for(int k=0;k<nv::tile/64;k++)faltan+=std::popcount(q[j/64+k]);
                int anterior=-1;
                for(int k=0;k<nv::tile/64;k++)for(D w=q[j/64+k];w;w&=w-1){
                    const int original=64*k+std::countr_zero(w),movido=std::clamp((original+2)/4,anterior+1,nv::paso-faltan);
                    v.push_back(std::int16_t(movido-original/4));anterior=movido;--faltan;
                }
            }
            v.push_back(0);
        }
        uLongf largo=compressBound(map_bytes);std::unique_ptr<B[]> tmp(new B[largo]);Bytes b(mascara);
        check(compress2(tmp.get(),&largo,(B*)p.data(),map_bytes,1)==Z_OK,"Error de compresión de mapa");
        b.insert(b.end(),tmp.get(),tmp.get()+largo);tmp.reset();
        if(!activos || 4*b.size()>size_t(activos))return false;
        b.shrink_to_fit();meta.swap(b);return true;
    }
    void apply(I* x,U i0,U n)const{
        for(U i=0;i<2*n;i++)if(mascara[(i0+i/2)/::niveles::tile]){const U id=U(x[i]+::niveles::centro);check(r[i&1].hay(id),"Cambió un nivel del PCM después del sondeo");x[i]=(x[i]>>2)+r[i&1].valor(id);}
    }
};
}
