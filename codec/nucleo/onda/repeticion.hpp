// PETAL. Ajustar la repetición en el error de predicción permite oír los
// ataques con tanta claridad como los graves. Las referencias se aplican en
// el dominio original, antes de descomponer en bandas, para admitir retardos
// que no sean múltiplos de una octava de la transformada.
#pragma once
#include "grupos.hpp"
#include "../memoria/motivos.hpp"
#include "ritmo.hpp"
#include "../compas/ciclos.hpp"
#include "../compas/armonia.hpp"
#include "ponderar.hpp"
#include "../molde/par.hpp"
#include "../ruta/composicion.hpp"
#include "../ruta/resta_exacta.hpp"
#include "../ruta/fase.hpp"
#include "../ruta/archivo_exacto.hpp"
#include <future>
namespace onda::music {
using memoria::Link;
constexpr int S=memoria::S,mask=memoria::MaxDelay;
inline I wrap(U x,U stride){
    return stride==4?I(int16_t(x)):I(x<<8)>>8;
}
template<class F>
inline std::pair<U,U> prediction(const Link* links,int i,const F& read){
    U m=links[0].estimate(i,[&](int j){return read(j,0);});
    U d=links[1].estimate(i,[&](int j){return read(j,1);});
    U r=m-U(I(d)>>1);
    return {r+d,r};
}
// El mismo cruce corto en los dos extremos evita un salto al cambiar la
// referencia. Sólo se usa la ventana anterior y se redondea en enteros.
inline int fade_count(int fade){return fade==0?0:1<<(2*fade+2);}
template<class F>
inline std::pair<U,U> blend(const Link* ref,const Link* previous,int pos,int t,int length,const F& read){
    auto v=prediction(ref,pos,read);
    if(t>=length)return v;
    auto old=prediction(previous,pos,read);
    auto mix=[&](U a,U b){
        return U((L(I(a))*(length-1-t)+L(I(b))*(t+1)+length/2)>>std::countr_zero(U(length)));
    };
    return {mix(old.first,v.first),mix(old.second,v.second)};
}
inline void append(const Link& v,Bytes& b){
    b.push_back(B(v.k+(v.equal?8:0)));
    for(int j=0;j<v.k;j++){
        U d=v.delay[j];
        b.push_back(B(d));b.push_back(B(d>>8));b.push_back(B(d>>16));
        if(j && v.equal)continue;
        U q=v.gain[j];
        b.push_back(B(q));b.push_back(B(q>>8));
    }
}
inline Link parse(View& v,int pos){
    Link x;
    U code=v.take(8);
    x.k=code&7;x.equal=(code&8)!=0;
    check(code<16 && x.k<=memoria::P && (!x.equal||x.k>=2),"Número de motivos inválido");
    for(int j=0;j<x.k;j++){
        int d=int(v.take(24));
        check(d>0 && d<=pos,"Se requiere una referencia al pasado");
        x.delay[j]=d;
        if(j && x.equal)continue;
        x.gain[j]=int16_t(v.take(16));
        check(x.gain[j]>=-8191 && x.gain[j]<=8191,"Peso de motivo fuera de rango");
    }
    return x;
}
// Para evitar un flujo de bits por muestra, los descriptores se transmiten
// juntos, con compresión de las sucesiones frecuentes y los ceros.
inline Bytes pack_links(const Bytes& data,int step,int fade=0){
    uLongf len=compressBound(data.size());
    Bytes out(len+1);
    check(compress2(out.data()+1,&len,data.data(),data.size(),1)==Z_OK,"Error al codificar motivos");
    out[0]=step<=S?B(std::countr_zero(unsigned(S/step))):B(2+std::countr_zero(unsigned(step/S)));
    out[0]|=B(fade<<4);
    if(len>=data.size()){
        std::copy(data.begin(),data.end(),out.data()+1);
        len=data.size();out[0]|=128;
    }
    out.resize(len+1);return out;
}
constexpr U limit=2u*(G/256)*(5*memoria::P+1)+1;
inline void flush(Writer& out,const Bytes& meta){
    // Los tamaños de grupo nunca usan el bit 31. Sólo los grupos con
    // descriptores llevan esta palabra adicional y su CRC.
    if(!meta.empty()){
        out.word(U(meta.size())|0x80000000u);
        out.word(crc(meta.data(),meta.size()));
        out.write(meta.data(),meta.size());
    }
}
inline void read_meta(Reader& r,Bytes& meta,U bytes){
    check(bytes<=limit,"Exceso de datos de motivos");
    meta.resize(bytes);
    if(bytes){
        U expected=r.word();r.read(meta.data(),bytes);
        check(crc(meta.data(),bytes)==expected,"Error en datos de motivos");
    }
}
inline void load(Reader& r,Bytes& meta){read_meta(r,meta,r.word());}
inline U load(Reader& r,Bytes& meta,bool legacy){
    U bytes=r.word();
    if(!legacy){
        if(!(bytes>>31)){meta.clear();return bytes;}
        bytes&=0x7fffffffu;
        check(bytes!=0,"Tabla vacía de motivos");
    }
    read_meta(r,meta,bytes);
    return r.word();
}
struct DatosEnlaces {
    Bytes data;
    int step=S,fade=0;
    bool exact=false;
    U bits=0;
    explicit DatosEnlaces(const Bytes& refs){
        if(!refs.empty()){
            int code=(refs[0]&15);
            fade=fade_count((refs[0]>>4)&3);
            check(refs.size()>=2 && code<=5,"Escala de motivos inválida");
            exact=(refs[0]&64)!=0;
            step=code<=2?S>>code:S<<(code-2);
            if(refs[0]&128)data.assign(refs.begin()+1,refs.end());
            else{
                data.resize(limit-1);
                uLongf len=data.size();uLong in=refs.size()-1;
                check(uncompress2(data.data(),&len,refs.data()+1,&in)==Z_OK &&
                      in+1==refs.size() && len,"Datos de motivos truncados");
                data.resize(len);
            }
        }
        bits=U(data.size()*8);
        data.resize(data.size()+4);
    }
};
struct Archive {
    // Un bloque puede calcularse antes de escribir el historial si ningún
    // retardo apunta dentro del propio bloque. Dividir también en cada vuelta
    // del anillo, tanto para las fuentes como para el destino.
    template<int K>
    static void lane16(I* __restrict out,const I* const* src,const Link& link,int n){
        if constexpr(!K){
            std::fill_n(out,n,0);
        }else{
            const U g0=U(link.delta(0));
            const U g1=K>=2?U(link.delta(1)):0;
            const U g2=K>=3?U(link.delta(2)):0;
            for(int j=0;j<n;j++){
                U s=1024u+g0*U(src[0][2*j]);
                if constexpr(K>=2)s+=g1*U(src[1][2*j]);
                if constexpr(K>=3)s+=g2*U(src[2][2*j]);
                out[j]=I(s)>>11;
            }
        }
    }
    static int restore16(I* __restrict x,I* __restrict ring,int pos,int n,const Link* links){
        constexpr int span=1024;
        int offset=pos&mask;
        n=std::min({span,n,mask+1-offset});
        const I* src[2][3]{};
        for(int c=0;c<2;c++){
            if(links[c].k>3)return 0;
            for(int t=0;t<links[c].k;t++){
                int d=links[c].delay[t],p=(pos-d)&mask;
                n=std::min({n,d,mask+1-p});
                src[c][t]=ring+2*p+c;
            }
        }
        if(n<16)return 0;
        I* dst=ring+2*offset;
        if(!links[0].k && !links[1].k){
            for(int j=0;j<2*n;j+=2){
                dst[j]=I(U(x[j])+U(x[j+1]))>>1;
                dst[j+1]=I(U(x[j])-U(x[j+1]));
            }
            return n;
        }
        alignas(64) I v[2][span];
        for(int c=0;c<2;c++){
            switch(links[c].k){
                case 0:lane16<0>(v[c],src[c],links[c],n);break;
                case 1:lane16<1>(v[c],src[c],links[c],n);break;
                case 2:lane16<2>(v[c],src[c],links[c],n);break;
                case 3:lane16<3>(v[c],src[c],links[c],n);break;
                default:return 0;
            }
        }
        // Fuera del fundido sólo importan los 16 bits inferiores del par.
        // Una vuelta modular de la suma cambia la predicción en 2^21, o
        // 2^20 para el lateral dividido por dos. Ambas se anulan en PCM16.
        for(int j=0;j<n;j++){
            I side=v[1][j];
            U base=U(v[0][j])-U(side>>1);
            I l=int16_t(U(x[2*j])+base+U(side)),r=int16_t(U(x[2*j+1])+base);
            x[2*j]=l;x[2*j+1]=r;
            dst[2*j]=(l+r)>>1;dst[2*j+1]=l-r;
        }
        return n;
    }
    std::unique_ptr<I[]> history;
    void init(U n){history.reset(new I[2*std::min(n,U(mask+1))]);}
    void restore(I* x,int pos,int n,U stride,const Bytes& refs){
        if(refs.empty() && (pos&mask)+n<=mask+1){
            I* dst=history.get()+2*(pos&mask);
            for(int i=0;i<2*n;i+=2){
                dst[i]=I(U(x[i])+U(x[i+1]))>>1;dst[i+1]=I(U(x[i])-U(x[i+1]));
            }
            return;
        }
        DatosEnlaces datos(refs);
        auto& data=datos.data;
        const auto step=datos.step,fade=datos.fade;
        const U bits=datos.bits;
        const bool exact=datos.exact;
        View v{data.data(),0,bits};
        auto fetch=[&](int j,int c){return history[2*(j&mask)+c];};
        Link prev[2];
        for(int base=0;base<n;base+=step){
            Link ref[2];
            if(bits)for(auto& d:ref)d=parse(v,pos+base);
            int m=std::min(n,base+step);
            bool fast=stride==4 && !exact && ref[0].k<=3 && ref[1].k<=3;
            for(int c=0;c<2;c++)for(int j=0;j<ref[c].k;j++)fast&=ref[c].delay[j]>=16;
            for(int a=base;a<m;a++){
                if(exact && a-base>=fade && m-a>=16){
                    int done=petal::ruta::exacto::restaurar(x+2*a,history.get(),pos+a,m-a,stride,ref);
                    if(done){a+=done-1;continue;}
                }
                if(fast && a-base>=fade && m-a>=16){
                    int done=restore16(x+2*a,history.get(),pos+a,m-a,ref);
                    if(done){a+=done-1;continue;}
                }
                I& l=x[2*a];I& r=x[2*a+1];
                if(ref[0].k||ref[1].k||a-base<fade){
                    auto [u,w]=exact?molde::blend(ref,prev,pos+a,a-base,fade,fetch)
                                    :blend(ref,prev,pos+a,a-base,fade,fetch);
                    l=wrap(U(l)+u,stride);r=wrap(U(r)+w,stride);
                }
                U i=2*((pos+a)&mask);
                history[i]=I(U(l)+U(r))>>1;history[i+1]=I(U(l)-U(r));
            }
            if(fade)std::copy_n(ref,2,prev);
        }
        check(v.n==v.limit,"Sobran datos de motivos");
    }
};
struct Analysis {
    compas::Ciclo ritmo;
    std::unique_ptr<I[]> y[2];
    std::vector<int> delays[2];
    std::vector<std::vector<int>> hints[2];
    void prepare(const Wave& s,const Options& op){
        std::array<memoria::Transformada,2> planes;
        prepare(s,op,planes);
    }
    void prepare(const Wave& s,const Options& op,std::array<memoria::Transformada,2>& planes){
        for(auto& ch:y)ch.reset(new I[s.n]);
        std::atomic<U> begin{0};
        auto analyze=[&](){
            Block b;
            for(;;){
                U pos=begin.fetch_add(G);
                if(pos>=s.n)break;
                b.reset();
                if(op.warm && pos>=N){
                    b.split(s.x.get()+2*(pos-N),N);b.advance(N);
                }
                U end=std::min(pos+G,s.n);
                for(U i=pos;i<end;i+=N){
                    int m=std::min(U(N),end-i);
                    b.split(s.x.get()+2*i,m);
                    for(int c=0;c<2;c++){
                        I* x=b.channel(c);
                        I* v=y[c].get()+i;
                        if(op.pre==1){
                            for(int a=0;a<m;a++)v[a]=x[a]-x[a-1];
                        }else if(op.pre==2){
                            for(int a=0;a<m;a++)v[a]=x[a]-2*x[a-1]+x[a-2];
                        }else if(op.pre==3){
                            std::copy_n(x,m,v);
                        }else if(op.pre==4){
                            for(int a=0;a<m;a++)v[a]=x[a]-3*(x[a-1]-x[a-2])-x[a-3];
                        }else if(op.pre==5){
                            for(int a=0;a<m;a++)v[a]=x[a]-(x[a-1]-(x[a-1]>>6));
                        }else{
                            Predictor p=fit(x,m,16);
                            predict<false>(x,v,m,p);
                        }
                    }
                    b.advance(m);
                }
            }
        };
        std::vector<std::jthread> pool;
        for(int i=1;i<op.workers;i++)pool.emplace_back(analyze);
        analyze();pool.clear();
        auto lags=[&](int c){
            // detectar borra los retardos y escribe ambas mitades completas.
            // Cada análisis concurrente conserva su propio espacio de trabajo.
            auto& plan=planes[op.workers>1?c:0];
            delays[c]=memoria::phrases(y[c].get(),int(s.n),s.hz,op.minlag,op.limit_lags,&plan);
            if(op.control==4)for(auto& d:delays[c])d+=37+d%151;
            memoria::unique(delays[c]);
            if(op.anchors){
                alta::ecos::Anclas index;
                hints[c].resize((s.n+N-1)/N);
                for(int i=0;i<int(s.n);i+=alta::ecos::bloque)
                    index.buscar(y[c].get()+i,i,std::min(alta::ecos::bloque,int(s.n)-i),hints[c][i/N]);
            }
        };
        if(op.workers>1){
            auto t=std::async(std::launch::async,lags,1);
            lags(0);t.get();
        }else{lags(0);lags(1);}
        if(op.ciclos)ritmo.fit(delays,s.hz);
        if(op.pulse){
            Pulse pulse;
            auto d=delays[0];
            d.insert(d.end(),delays[1].begin(),delays[1].end());
            memoria::unique(d);
            pulse.fit(d,s.hz);
            if(std::getenv("PETAL_RELOJ"))
                std::fprintf(stderr,"periodo=%.5f picos=%d ",pulse.samples,pulse.hits);
            for(auto& list:delays)pulse.add(list,int(s.n));
        }
    }
    bool generate(const Wave& s,U pos,U n,Job& trial,const Options& op)const{
        int step=op.window?op.window:op.memory==2?512:op.memory==3?256:S;
        memoria::Config cfg;cfg.blend=true;cfg.periods=op.memory!=4;
        cfg.neighbors=op.neighbors;cfg.spacing=op.spacing;cfg.refine=op.refine;
        cfg.match=op.match;
        if(op.control==1)cfg.many=1;
        if(op.control==2){cfg.blend=false;cfg.equal=true;}
        if(op.control==3)cfg.seconds=15;
        if(op.control==5)cfg.blend=false;
        if(op.control==6)cfg.many=2;
        if(!cfg.periods && !op.anchors && delays[0].empty() && delays[1].empty())return false;
        auto src=s.x.get();
        auto fetch=[&](int j,int c){
            I l=src[2*j],r=src[2*j+1];return c?l-r:(l+r)>>1;
        };
        Bytes raw;
        bool activity=false;
        I* output=trial.audio.get();
        int unit=op.divide?op.divide:step,fade=fade_count(op.fade);
        check(unit>=256 && unit<=step && step<=memoria::largest && step%unit==0,"Ventana no admitida");
        Link prev[2];
        for(int i=int(pos);i<int(pos+n);i+=std::max(N,step)){
            int end=std::min(i+std::max(N,step),int(pos+n));
            std::vector<int> candidates[2];
            std::vector<int> pitch;
            if(cfg.periods)pitch=memoria::tones(src+2*i,std::min(N,end-i),s.hz,false);
            for(int c=0;c<2;c++){
                candidates[c]=delays[c];
                candidates[c].insert(candidates[c].end(),pitch.begin(),pitch.end());
                if(op.anchors){
                    int from=std::max(0,i/N-1),to=std::min(int(hints[c].size()),(end-1)/N+2);
                    for(int k=from;k<to;k++){
                        const auto& extra=hints[c][k];
                        candidates[c].insert(candidates[c].end(),extra.begin(),extra.end());
                    }
                }
                if(op.ciclos)ritmo.proponer(y[c].get()+i,i,end-i,candidates[c],op.ciclos);
                memoria::unique(candidates[c]);
            }
            for(int a=i;a<end;a+=step){
                int m=std::min(end-a,step);
                Link rows[2][memoria::largest/256];
                for(int c=0;c<2;c++){
                    if(unit!=step){
                        Partition parts{y[c].get(),candidates[c],int(s.hz),unit,op.robust,cfg};
                        parts.pick(rows[c],a,m);
                    }else{
                        auto p=y[c].get()+a;
                        auto r=match(p,a,m,candidates[c],s.hz,cfg);
                        rows[c][0]=op.robust?polish(p,m,r):r;
                        if(op.composition)
                            rows[c][0]=petal::ruta::contrapunto::ampliar(p,a,m,candidates[c],int(s.hz),cfg,
                                                                          rows[c][0],op.composition);
                        if(op.fase)
                            rows[c][0]=petal::ruta::unisono::fase::refinar(p,a,m,rows[c][0],60);
                        if(op.armonia)
                            rows[c][0]=armonia::ajustar(p,a,m,rows[c][0],op.armonia);
                    }
                }
                for(int t=0;t<m;t+=unit){
                    int z=std::min(unit,m-t);
                    Link refs[2]={rows[0][t/unit],rows[1][t/unit]};
                    append(refs[0],raw);append(refs[1],raw);
                    I* dst=output+2*(a+t-int(pos));
                    const I* original=src+2*(a+t);
                    bool present=refs[0].k||refs[1].k;
                    activity|=present;
                    if(!present && (!fade || !(prev[0].k||prev[1].k))){
                        std::memcpy(dst,original,8*z);
                    }else if(!(op.exact && petal::ruta::resta::restar(original,dst,a+t,z,
                                            op.amplio?6:s.stride,refs,prev,fade)))for(int j=0;j<z;j++){
                        auto [u,v]=op.exact?molde::blend(refs,prev,a+t+j,j,fade,fetch)
                                          :blend(refs,prev,a+t+j,j,fade,fetch);
                        // PCM16 permite elegir un representante continuo del error
                        // dentro de 24 bits, aunque el par final sea de 16.
                        U bits=op.amplio?6:s.stride;
                        dst[2*j]=wrap(U(original[2*j])-u,bits);
                        dst[2*j+1]=wrap(U(original[2*j+1])-v,bits);
                    }
                    if(fade)std::copy_n(refs,2,prev);
                }
            }
        }
        if(!activity)return false;
        trial.refs=pack_links(raw,unit,op.fade);
        if(op.exact)trial.refs[0]|=64;
        return true;
    }
    void attempt(const Wave& s,U pos,U n,Job& winner,const Options& op)const{
        auto trial=std::make_unique<Job>();
        if(!generate(s,pos,n,*trial,op))return;
        trial->compress(trial->audio.get(),n,op);
        if(trial->bytes()<winner.bytes())winner.replace(*trial);
    }
};
}
