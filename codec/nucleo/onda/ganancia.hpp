// PETAL Onda. Propone ganancias en una muestra distribuida de la obra.
// Las verifica en todos los pares que transforma y conserva cada excepción.
#pragma once
#include "../alta/ganancias.hpp"
#include "pcm.hpp"
#include <atomic>
#include <future>
#include <thread>
namespace onda::grid {
using petal::niveles::Escala;
using petal::niveles::bits;
using petal::niveles::variable;
using petal::niveles::poner;
inline Escala estimate(const I* x,int n){
    auto peaks=petal::niveles::picos(x,n);
    if(peaks.empty())return {};
    std::vector<I> sample;
    sample.reserve(8192);
    for(int j=0;j<8192;j++){
        int i=int((L(j)*n+n/2)/8192);
        if(x[2*i])sample.push_back(x[2*i]);
    }
    if(sample.size()<1024)return {};
    for(double& v:peaks)v=petal::niveles::precisar(sample,v);
    Escala winner;
    double best=.07;
    auto offer=[&](const Escala& e){
        const double score=petal::niveles::puntuacion(e,sample);
        if(score>best){best=score;winner=e;}
    };
    std::vector<double> freqs;
    for(double f:peaks){
        freqs.push_back(f);freqs.push_back(1-f);
        if(f<.03 || f>=.5)continue;
        for(double v:{f,1.-f})for(int i=-3;i<=3;i++)for(bool floor:{true,false})
            offer({bits(float(1/v))+i,bits(1.f),floor});
    }
    auto last=freqs;
    for(size_t i=0;i<peaks.size();i++)for(size_t j=i+1;j<peaks.size();j++){
        freqs.push_back(std::abs(peaks[i]-peaks[j]));
        freqs.push_back(peaks[i]+peaks[j]);
        freqs.push_back(1.-peaks[i]-peaks[j]);
    }
    for(double p:freqs)for(double u:last){
        if(!(p>.03125 && u>p*1.02 && u<.98 && -fijo::log2(p)>best))continue;
        for(int i=-2;i<=2;i++)for(int j=-2;j<=2;j++)
            offer({bits(float(u/p))+i,bits(float(1/u))+j,false});
    }
    return winner;
}
inline std::array<Escala,2> learn(const std::vector<I>& probe,int threads){
    const int n=int(probe.size()/2);
    if(n<8192)return {};
    if(threads==1)return {estimate(probe.data(),n),estimate(probe.data()+1,n)};
    auto first=std::async(std::launch::async,[&]{return estimate(probe.data(),n);});
    Escala r=estimate(probe.data()+1,n);
    return {first.get(),r};
}
// Unidades de trabajo contiguas que no comparten escrituras.
struct Seccion{
    std::vector<W> moves;
    bool active=false;
};
// Sólo afecta a la búsqueda de índices del escritor. Las divisiones y los
// dos redondeos respetan la precisión y el orden de Escala::indice.
// Los pares de una misma posición quedan juntos en las dos vías de FP64.
#if defined(__aarch64__)
struct AnalizadorNeon {
    float64x2_t a,b,piso,previo;
    float32x4_t fa,fb;
    uint32x4_t mask;
    bool enabled=false;
    explicit AnalizadorNeon(const Escala* e){
        uint64_t control;
        __asm__ volatile("mrs %0, fpcr" : "=r"(control));
        enabled=(control&(3ull<<22))==0;
        double coeff[2][2]={{e[0].primera(),e[1].primera()},{e[0].segunda(),e[1].segunda()}};
        double offset[2]{},before[2]{};
        U pick[2]{};
        for(int c=0;c<2;c++)if(e[c].piso){
            offset[c]=.5;
            if(e[c].b!=bits(1.f))before[c]=.5;
            pick[c]=~U(0);
        }
        a=vld1q_f64(coeff[0]);b=vld1q_f64(coeff[1]);
        piso=vld1q_f64(offset);previo=vld1q_f64(before);
        fa=vcombine_f32(vcvt_f32_f64(a),vcvt_f32_f64(a));
        fb=vcombine_f32(vcvt_f32_f64(b),vcvt_f32_f64(b));
        mask=vcombine_u32(vld1_u32(pick),vld1_u32(pick));
    }
    template<bool dos>
    int32x2_t indice(int32x2_t x)const{
        float64x2_t v=vcvtq_f64_s64(vmovl_s32(x));
        if constexpr(dos)v=vrndnq_f64(vdivq_f64(vaddq_f64(v,previo),b));
        return vmovn_s64(vcvtnq_s64_f64(vdivq_f64(vaddq_f64(v,piso),a)));
    }
    template<int modo>
    int32x4_t redondear(float32x4_t y)const{
        if constexpr(modo==0)return vcvtnq_s32_f32(y);
        if constexpr(modo==1)return vcvtmq_s32_f32(y);
        return vbslq_s32(mask,vcvtmq_s32_f32(y),vcvtnq_s32_f32(y));
    }
    template<bool dos,int modo>
    int32x4_t sintetizar(int32x4_t x)const{
        auto y=redondear<modo>(vmulq_f32(vcvtq_f32_s32(x),fa));
        if constexpr(dos)y=redondear<modo>(vmulq_f32(vcvtq_f32_s32(y),fb));
        return y;
    }
    template<bool dos,int modo>
    int bloque(const I* orig,I* compact,int pares,Bytes& errs,int& count,int& last,double margen,Seccion* part)const{
        int k=0;
        for(;k+4<=2*pares;k+=4){
            auto x=vld1q_s32(orig+k);
            auto q=vcombine_s32(indice<dos>(vget_low_s32(x)),indice<dos>(vget_high_s32(x)));
            auto err=vsubq_s32(x,sintetizar<dos,modo>(q));
            if(vmaxvq_u32(vreinterpretq_u32_s32(err))){
                auto step=vorrq_s32(vshrq_n_s32(err,31),vdupq_n_s32(1));
                auto next=vaddq_s32(q,step);
                auto other=vsubq_s32(x,sintetizar<dos,modo>(next));
                auto use=vcltq_s32(vabsq_s32(other),vabsq_s32(err));
                if(part && vmaxvq_u32(use)){
                    I delta[4];vst1q_s32(delta,vandq_s32(vreinterpretq_s32_u32(use),step));
                    for(int s=0;s<4;s++)if(delta[s])
                        part->moves.push_back(W(2*(k+s)+(delta[s]<0)));
                }
                q=vbslq_s32(use,next,q);
                I residual[4];
                vst1q_s32(residual,vbslq_s32(use,other,err));
                for(int t=0;t<4;t++)if(I d=residual[t]){
                    U z=U(std::abs(d));
                    variable(errs,U(k+t-last-1)*4+U(d<0)+U(z>1)*2);
                    if(z>1)errs.push_back(B(z-2));
                    count++;last=k+t;
                }
                // Los bytes de excepciones sólo pueden crecer. El llamador
                // descartará este bloque sin copiar el prefijo transformado.
                if((errs.size()+2)*8>margen)return 2*pares;
            }
            if(!part)vst1q_s32(compact+k,q);
        }
        return k;
    }
    using Serie=int (AnalizadorNeon::*)(const I*,I*,int,Bytes&,int&,int&,double,Seccion*)const;
    template<bool dos>
    static Serie seleccionar(const Escala* e){
        if(e[0].piso!=e[1].piso)return &AnalizadorNeon::bloque<dos,2>;
        return e[0].piso?&AnalizadorNeon::bloque<dos,1>:&AnalizadorNeon::bloque<dos,0>;
    }
    Serie elegir(const Escala* e)const{
        if(!enabled)return nullptr;
        if(e[0].b!=bits(1.f) || e[1].b!=bits(1.f))return seleccionar<true>(e);
        return seleccionar<false>(e);
    }
};
#endif

struct Record{
    Bytes bytes;
    U active=0;
};
inline Record analyze(I* x,U size,const Escala* e,double budget,Seccion* plan=nullptr){
    Record ret;Bytes exceptions;I compact[2*N];
#if defined(__aarch64__)
    AnalizadorNeon neon(e);
    auto procedimiento=neon.elegir(e);
#endif
    for(U j=0;j<size;j+=N){
        U n=std::min(U(N),size-j);
        I* orig=x+2*j;
        exceptions.clear();
        int count=0,last=-1;
        auto part=plan?plan+j/N:nullptr;
        int inicio=0;
#if defined(__aarch64__)
        if(procedimiento)inicio=(neon.*procedimiento)(orig,compact,int(n),exceptions,count,last,n*budget*.9,part);
#endif
        for(int k=inicio;k<int(n*2);++k){
            const Escala& g=e[k&1];
            I value=orig[k];
            I q=g.indice(value);
            I err=value-g.sintetizar(q);
            if(err){
                I next=q+(err>0?1:-1);
                I other=value-g.sintetizar(next);
                if(std::abs(other)<std::abs(err)){
                    if(part)part->moves.push_back(W(2*k+(next<q)));
                    q=next;err=other;
                }
            }
            compact[k]=q;
            if(err){
                U a=U(std::abs(err));
                variable(exceptions,U(k-last-1)*4+U(err<0)+U(a>1)*2);
                if(a>1)exceptions.push_back(B(a-2));
                ++count;last=k;
            }
        }
        if((exceptions.size()+2)*8>n*budget*.9){
            if(part)*part={};
            variable(ret.bytes,0);continue;
        }
        ret.active+=n;
        variable(ret.bytes,count+1);
        ret.bytes.insert(ret.bytes.end(),exceptions.begin(),exceptions.end());
        if(part)part->active=true;
        else std::copy_n(compact,2*n,orig);
    }
    return ret;
}
inline bool finish(U n,const std::array<Escala,2>& e,U active,const Bytes& errors,Bytes& result){
    Bytes hdr;
    poner(hdr,0x31304750);poner(hdr,n);
    for(auto& g:e){poner(hdr,g.a);poner(hdr,g.b);hdr.push_back(B(g.piso));}
    poner(hdr,crc(hdr.data(),hdr.size()));
    if(!active)return false;
    uLongf k=compressBound(errors.size());
    const size_t start=hdr.size();
    hdr.resize(start+k);
    check(compress2(hdr.data()+start,&k,errors.data(),errors.size(),1)==Z_OK,"Fallo en mapa de excepciones");
    hdr.resize(start+k);result.swap(hdr);
    return true;
}
// Conservar sólo las decisiones de las celdas y sus correcciones a q±1.
// El lector de PETAL ya recibe los mismos residuos en la cabecera.
struct Stream {
    std::array<Escala,2> e;
    std::vector<Seccion> cells;
    U sum=0;
    explicit Stream(const std::array<Escala,2>& scale):e(scale){}
    bool prepare(Reader& input,const Wave& s,Bytes& result){
        if(input.base || (s.stride!=4 && s.stride!=6) || s.n>500000000u)return false;
        const double budget=fijo::log2(e[0].producto()*e[1].producto());
        if(!(budget>.10))return false;
        auto start=std::ftell(input.file.get());
        if(start<0)return false;
        cells.resize((s.n+N-1)/N);
        constexpr U batch=8*N;
        std::unique_ptr<I[]> pcm(new I[2*batch]);
        std::unique_ptr<B[]> raw(new B[6*batch]);
        Bytes errors;
        U active=0;
        for(U p=0;p<s.n;p+=batch){
            U n=std::min(batch,s.n-p);
            input.read(raw.get(),s.stride*n);
            sum=crc(raw.get(),s.stride*n,sum);
            unpack(raw.get(),pcm.get(),int(n),s.stride);
            auto rec=analyze(pcm.get(),n,e.data(),budget,cells.data()+p/N);
            active+=rec.active;
            errors.insert(errors.end(),rec.bytes.begin(),rec.bytes.end());
        }
        check(!std::fseek(input.file.get(),start,SEEK_SET),"Error al volver al comienzo del PCM");
        return finish(s.n,e,active,errors,result);
    }
    void verify(U observed)const{
        check(sum==observed,"Cambió el PCM después del sondeo de la ganancia");
    }
    void apply(I* x,U start,U length)const{
#if defined(__aarch64__)
        AnalizadorNeon neon(e.data());
        const bool dos=e[0].b!=bits(1.f) || e[1].b!=bits(1.f);
#endif
        auto end=start+length;
        for(U pos=start;pos<end;){
            const Seccion& cell=cells[pos/N];
            U skip=pos%N,m=std::min(U(N)-skip,end-pos);
            if(cell.active){
                I* y=x+2*(pos-start);
                U k=0;
#if defined(__aarch64__)
                if(neon.enabled){
                    auto transformar=[&]<bool dosPasos>(){
                        for(;k+4<=2*m;k+=4){
                            auto v=vld1q_s32(y+k);
                            auto l=neon.indice<dosPasos>(vget_low_s32(v));
                            auto h=neon.indice<dosPasos>(vget_high_s32(v));
                            vst1q_s32(y+k,vcombine_s32(l,h));
                        }
                    };
                    if(dos)transformar.template operator()<true>();
                    else transformar.template operator()<false>();
                }
#endif
                for(;k<2*m;k++)y[k]=e[k&1].indice(y[k]);
                if(!cell.moves.empty()){
                    auto it=cell.moves.begin();
                    if(skip)it=std::lower_bound(it,cell.moves.end(),4*skip);
                    for(;it!=cell.moves.end() && *it<4*(skip+m);it++)
                        y[(*it>>1)-2*skip]+=1-2*(*it&1);
                }
            }
            pos+=m;
        }
    }
};

inline bool apply(Wave& s,const std::array<Escala,2>& e,int threads,Bytes& result){
    const double budget=fijo::log2(e[0].producto()*e[1].producto());
    if(!(budget>.10))return false;
    Bytes errors;
    constexpr U batch=N*32;
    auto total=(s.n+batch-1)/batch;
    std::vector<Record> info(total);
    std::atomic<U> next{0};
    auto run=[&](){
        for(;;){
            U k=next++;
            if(k>=total)return;
            info[k]=analyze(s.x.get()+k*batch*2,std::min(batch,s.n-k*batch),e.data(),budget);
        }
    };
    std::vector<std::future<void>> workers;
    for(int i=1;i<std::min(threads,int(total));i++)workers.emplace_back(std::async(std::launch::async,run));
    run();
    for(auto& w:workers)w.get();
    U active=0;
    for(auto& z:info){
        active+=z.active;
        errors.insert(errors.end(),z.bytes.begin(),z.bytes.end());
    }
    return finish(s.n,e,active,errors,result);
}
}
