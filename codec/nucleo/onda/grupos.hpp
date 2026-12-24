// PETAL Onda. Grupos independientes para lectura con memoria acotada.
// El orden del archivo es idéntico con uno o varios trabajadores.
#pragma once
#include "bloque.hpp"
#include "duracion.hpp"
#include "columnas.hpp"
#include "diadico.hpp"
#include "conjunto.hpp"
#include "cortes.hpp"
#include "lados.hpp"
#include "directa.hpp"
#include "../pares/pares.hpp"
#include "../ruta/silbo/lectura.hpp"
#include "../ruta/silbo/tallo_analisis.hpp"
#include "../ruta/silbo/tallo_aprendido.hpp"
#include "../ruta/silbo/modelo.hpp"
#include "../ruta/silbo/neurona.hpp"
#include "../ruta/silbo/adyacente.hpp"
#include "../pisos/piso.hpp"
#include "../espectro/entrada.hpp"
#include "../alta/economico/cautela.hpp"
#include "../bandas/paridad_onda.hpp"
#ifdef PETAL_PRECISION
#include "../precision/onda.hpp"
#endif
#include <condition_variable>
#include <cstdlib>
#include <atomic>
#include <mutex>
#include <thread>
extern "C" int filtro_petal(int32_t*,int,int32_t*,int,int,int);
#include "arbol.hpp"
namespace onda {
constexpr U G=N*64,max_payload=6*G+8;
struct Options{
    bool cortes=false;int lados=0,cabeceras=0,orden_max=0,vueltas=1;float precio_lectura=0;float lados_bajo=0,lados_alto=0;
    int presupuesto=0,busca_cara=0,busca_barata=0,busca_regla=0;U pares_max=0;
    int hoja=0,azar=0;float precio_hoja=0;
    int order=32,cross=4,depth=0,taps=32,workers=1;
    bool normal=true,map=true,gain=true,cascade=false;
    U stride=6;
    int selector=0,basis=0,duration=0,temporal=0;
    bool strip=false,affine=false;
    int causal=0,precision=0,columns=0,entropy=0;
    int memory=0,window=0,minlag=0,limit_lags=48,control=0;
    bool pulse=false,neighbors=false,anchors=false;
    int spacing=0,pre=0,ensemble=0,mix=0,match=0;
    bool refine=false,robust=false,warm=false;
    int divide=0,fade=0,route=0,quick=0;
    bool legacy=false,digital=false,exact=false;
    int floor=0,density=0,light=0,composition=0,estimation=0;
    int ciclos=0;
    bool amplio=false,fase=false,unison=false;
    int foco=0,armonia=0,picos=0,orden_enlace=0,silbo=0,espectro=0;
    int control_memoria=0,copa=0,fanal=0,faro=0,alternar=0,selector_precision=0;
    int precio_silbo=0,umbral_silbo=0,precio_causal=0;
    bool tallo=false,compactar_lpc=false;
    bool faro_mira()const{return (faro>=17 && faro<=26) || faro>=43;} // elige mirando la señal
};
template<bool inverse>
inline void adapt(I* x,int n,int mode){
    using namespace petal::economico;
    switch(mode){
        case 0:return;
        case 1:paralelo<inverse,6>(x,n);return;
        case 2:detalle<inverse,0,true>(x,n);return;
        case 3:selectivo<inverse,110>(x,n);return;
        case 4:agudos<inverse,110,true>(x,n);return;
        case 5:grupo<inverse,1>(x,n);return;
        case 6:
            if constexpr(inverse)grupo<true,1>(x,n);
            paralelo<inverse,6>(x,n);
            if constexpr(!inverse)grupo<false,1>(x,n);
            return;
        case 7:cruce_corto<inverse,0>(x,n);return;
        case 8:cruce_corto<inverse,1>(x,n);return;
        case 9:cruce_corto<inverse,2>(x,n);return;
        case 10:cautela<inverse,16,1,8,0>(x,n);return;
        default:throw std::runtime_error("Modo adaptativo inválido");
    }
}
template<bool Inv>
inline void classic_tree(I* x,I* scratch,int n,int depth,int taps,bool cascade){
    if(!depth || n<2)return;
    int b=n/2,a=n-b;
    I* hi=scratch+2*a;
    if constexpr(!Inv){
        for(int i=0;i<b;i++){
            std::memcpy(scratch+2*i,x+4*i,8);std::memcpy(hi+2*i,x+4*i+2,8);
        }
        if(a!=b)std::memcpy(scratch+2*b,x+4*b,8);
        check(!filtro_petal(scratch,a,hi,b,0,taps),"Filtro de bandas inválido");
        std::memcpy(x,scratch,8*n);
    }
    classic_tree<Inv>(x,scratch,a,depth-1,taps,cascade);
    if(!cascade)classic_tree<Inv>(x+2*a,scratch,b,depth-1,taps,false);
    if constexpr(Inv){
        check(!filtro_petal(x,a,x+2*a,b,1,taps),"Error en síntesis de bandas");
        for(int i=0;i<b;i++){
            std::memcpy(scratch+4*i,x+2*i,8);
            std::memcpy(scratch+4*i+2,x+2*(a+i),8);
        }
        if(a!=b)std::memcpy(scratch+4*b,x+2*b,8);
        std::memcpy(x,scratch,8*n);
    }
}

template<bool Inv>
inline void tree(I* x,I* scratch,int n,int depth,int taps,bool cascade){
    if(!depth || n<2)return;
    if(!cascade)return classic_tree<Inv>(x,scratch,n,depth,taps,cascade);
    if constexpr(Inv){
        I* dst=octave::synthesis(x,scratch,n,depth,taps);
        if(dst!=x)std::memcpy(x,dst,8*n);
    }else octave::analysis(x,scratch,x,n,depth,taps);
}

inline bool ms_before(const I* x,U n){
    U v=0;
    for(U i=0;i<2*n;i+=2)v|=U(x[i]-x[i+1])+8388608;
    return v<16777216;
}
template<bool Inv>
inline void center(I* x,U n){
    for(U i=0;i<2*n;i+=2){
        I a=x[i],b=x[i+1];
        if constexpr(Inv){
            U r=U(a)-U(b>>1);
            x[i]=I(r+U(b));x[i+1]=I(r);
        }else{
            x[i]=(a+b)>>1;x[i+1]=a-b;
        }
    }
}
// Un máster puede haberse producido duplicando niveles después de pasar a
// centro/diferencia. Se quitan sólo los bits que son cero en todo el grupo.
inline U common(I* x,U n){
    U p=0,q=0;
    for(U i=0;i<2*n;i+=2){p|=U(x[i]);q|=U(x[i+1]);}
    int a=p?std::countr_zero(p):0,b=q?std::countr_zero(q):0;
    if(a|b)for(U i=0;i<2*n;i+=2){x[i]>>=a;x[i+1]>>=b;}
    return a|(b<<5);
}
inline void unstrip(I* x,U n,U code){
    int a=code&31,b=(code>>5)&31;
    check(a<=23 && b<=23 && (code>>10)==0,"Escala estéreo inválida");
    for(U i=0;i<2*n;i+=2){
        x[i]=I(U(x[i])<<a);x[i+1]=I(U(x[i+1])<<b);
    }
}
// Si la cabecera ocupa sólo una palabra, el predictor aprende al leer.
// No hay órdenes LPC ni pesos transmitidos. El perfil es parte del formato.
constexpr int widths_precise[]={32,64,16,128};
constexpr int post_precise[]={0,2,4,8,9,10,6,1};
template<size_t N>
inline U enum_code(int x,const int (&values)[N]){
    for(U i=0;i<N;i++)if(values[i]==x)return i;
    throw std::runtime_error("Parámetro de precisión desconocido");
}
struct Job{
    Block block;
    Bytes refs;
    static constexpr size_t cap=4*G+3*(G/16)+1024+512*(G/N);
    // Dos zonas en el mismo búfer. Las cabeceras crecen hacia la derecha y
    // el único flujo rANS del grupo hacia la izquierda.
    std::unique_ptr<U[]> words{new U[cap+ans::longest*2+4]};
    std::unique_ptr<I[]> audio{new I[2*G]};
    std::unique_ptr<I[]> scratch{new I[2*G]};
    B* body(){return reinterpret_cast<B*>(words.get());}
    U size=0,head=0,checksum=0,original_crc=0;
    const U* tail=nullptr;
    const B* borrowed=nullptr;
    bool direct=false;
    size_t bytes()const{return size+(refs.empty()?0:8+refs.size());}
    void replace(Job& other){
        std::swap(words,other.words);
        // Conservar las innovaciones junto al flujo para poder volver
        // a codificarlas con otro modelo de entropía sin leer las tablas.
        std::swap(scratch,other.scratch);
        tail=other.tail;head=other.head;size=other.size;checksum=other.checksum;
        refs.swap(other.refs);
    }
    // Elige la base estéreo del grupo antes de comprimirlo.
    void compress(const I* original,U n,const Options& op){
        if(op.cabeceras!=2 || op.columns!=6 || !op.hoja)return con_lados(original,n,op);
        // Dos candidatos: con árbol, o con un filtro por bloque y cabeceras V2.
        thread_local std::unique_ptr<Job> otra;thread_local std::vector<I> copia;
        if(!otra)otra=std::make_unique<Job>();
        if(original==audio.get()){copia.assign(original,original+2*size_t(n));original=copia.data();}
        con_lados(original,n,op);
        auto p=op;p.hoja=0;p.compactar_lpc=true;p.lados=0;p.basis=int((words[0]>>5)&3);if(!words[0])return;
        otra->refs=refs;otra->comprimir(original,n,p);
        if(otra->bytes()<bytes())replace(*otra);
    }
    void con_lados(const I* original,U n,const Options& op){
        if(!op.lados || op.basis!=1 || op.columns!=6 || n!=G || (op.stride==6 && !ms_before(original,n)))return comprimir(original,n,op);
        const float v=lados::ventaja(original,int(n));
        auto p=op;p.basis=v<op.lados_bajo?0:1;
        if(v<op.lados_bajo || v>=op.lados_alto)return comprimir(original,n,p);
        thread_local std::unique_ptr<Job> otra;
        if(!otra)otra=std::make_unique<Job>();
        p.basis=0;otra->refs=refs;otra->comprimir(original,n,p); // primero ésta: la otra puede pisar la entrada
        p.basis=1;comprimir(original,n,p);
#ifdef ESCRITOR_LOG
        std::fprintf(stderr,"lados %.4f %zu %zu\n",v,bytes(),otra->bytes());
#endif
        if(otra->bytes()<bytes())replace(*otra);
    }
    void comprimir(const I* original,U n,const Options& op){
        ETAPA_INICIO();
        const int hoja=op.columns==6?op.hoja:0; // los sondeos breves van sin árbol
        int depth=n<2*N?0:op.depth;
        if(op.columns>0 && op.columns<=5 && op.order<0 && !op.cross && !op.causal &&
                !op.precision && !op.basis && !op.temporal && !op.duration && !depth){
            U len=directa::encode(original,n,block,words.get(),op.columns,op.taps);
            if(len>=n*op.stride+4){
                words[0]=0;
                pack(original,body()+4,n,op.stride);
                len=n*op.stride+4;
            }
            head=size=len;tail=words.get()+cap;
            checksum=crc(body(),len);
            ETAPA("columnas");
            return;
        }
        // Los ID 88..112 codifican los interpoladores Q13 para PCM16.
        // En PCM24 se usa el interpolador Q26 o Q7 de ancho completo.
        int taps=op.taps;
        if(taps>=88 && taps<=112 && op.stride!=4)taps=taps==88?8:taps==96?80:16;
        const I* x=original;
        int basis=op.basis;
        U common_bits=0;
        if(basis==1 && (op.stride==6 && !ms_before(x,n)))basis=0;
        if(depth || basis==1){
            if(x!=audio.get())std::memcpy(audio.get(),x,n*8);
            if(basis==1)center<false>(audio.get(),n);
            if(basis==1 && op.strip)common_bits=common(audio.get(),n);
            ETAPA("centro");
            tree<false>(audio.get(),scratch.get(),int(n),depth,taps,op.cascade);
            x=audio.get();
        }
        U* ptr=words.get()+1;
        ETAPA("octavas");
        bool extended=(op.causal>1 || op.columns) && !op.precision;
        if(extended)*ptr++=U(taps)|(U(op.causal)<<8);
        if(common_bits)*ptr++=common_bits;
        block.reset();
        petal::ruta::silbo::modelo::Selector selector;
        namespace vec=petal::ruta::silbo::adyacente;
        vec::Escritor cabecera;
        U* inicio_lpc=ptr;
        bool predecir=op.compactar_lpc && op.columns==6 && op.cascade && op.tallo &&
                      basis<=1 && !op.precision && !op.temporal && !op.duration;
        if(op.precision){
#ifdef PETAL_PRECISION
            check(basis==0 && op.cascade,"Base de precisión inválida");
            if(op.precision==29){
                check(!depth && !op.causal && op.duration && !op.columns && op.espectro>=0 &&
                      op.espectro<=3,"Variante espectral inválida");
                petal::espectro::analizar(x,scratch.get(),int(n),ptr,op.espectro);
                ptr+=petal::espectro::palabras-1;
            }else petal::precision::analizar(x,scratch.get(),int(n),op.precision);
#else
            throw std::runtime_error("Falta el módulo de precisión");
#endif
        }else for(U i=0;i<n;i+=N){
            int m=std::min(U(N),n-i);Bits info;
            if(basis==3)petal_bandas::analizar_paridad(block,x+2*i,m,op.order,info,op.cross,op.normal,
                                                       op.temporal,op.estimation);
            else if(op.precio_silbo && !op.temporal)
                selector.analizar(block,x+2*i,m,info,basis!=0,op.normal,op.precio_silbo,4*op.stride,hoja,op.precio_hoja,op.azar,op.precio_lectura,op.orden_max,op.vueltas);
            else block.analyze(x+2*i,m,op.order,info,op.cross,op.normal,basis!=0,op.temporal,op.estimation);
            if(predecir)cabecera.agregar(info);
            std::memcpy(scratch.get()+2*i,block.error,8*m);
            std::memcpy(ptr,info.buf,4*info.words());
            ptr+=info.words();
        }
        U* end=words.get()+cap;
        ETAPA("otros");
        int modo_causal=op.causal;
        if(op.precio_causal && op.precio_silbo && op.columns==6 && op.causal==4){
            modo_causal=petal::ruta::silbo::causal::elegir(scratch.get(),int(n),4*op.stride,op.precio_causal);
            words[1]=U(taps)|(U(modo_causal)<<8);
        }
        if(modo_causal)adapt<false>(scratch.get(),int(n),modo_causal);
        ETAPA("causal");
        U marca=8;
        if(predecir){
            // Si no hay ahorro se conserva intacta la cabecera original.
            U* fin=cabecera.emitir(inicio_lpc,ptr);
            if(fin<ptr){ptr=fin;marca=vec::marca;}
        }
        U nw=U(ptr-words.get());
        check(nw<65536 && size_t(ptr-words.get())+2*n+256<cap,"Capacidad de grupo excedida");
        words[0]=(nw<<16)|(extended?0:U(taps)<<8)|(op.cascade?16:0)|U(depth)|(basis<<5)|(op.duration?128:0)
                 |((op.temporal||hoja)?256:0)|(common_bits?512:0)|(op.causal==1?1024:0);
        if(op.precision==29){
            check(nw==petal::espectro::palabras,"Cabecera espectral inválida");
            words[0]=petal::espectro::control|(U(op.espectro)<<13);
        }else if(op.precision){
            check(nw==1 && op.precision<=31,"Perfil de precisión inválido");
            words[0]=(1u<<16)|U(depth)|16|(enum_code(taps,widths_precise)<<5)|(op.duration?128:0)
                    |(U(op.precision)<<8)|(enum_code(op.causal,post_precise)<<13);
        }
        head=4*nw;
        if(op.columns==6){
            check(extended && !op.duration,"Configuración de parejas incompatible");
            words[1]|=marca<<16;
            namespace ta=petal::ruta::silbo::tallo;
            tail=op.precio_silbo?(op.cortes?petal::ruta::silbo::tallo::cortes::escribir:petal::ruta::silbo::modelo::escribir)(scratch.get(),2*n,end):
                          op.tallo?ta::escribir<2,ta::Aprendido>(scratch.get(),2*n,end):
                          pares::encode(scratch.get(),2*n,end);
            check(tail>=ptr,"Capacidad de parejas excedida");
            size=head+4*U(end-tail);
        }else if(op.columns){
            check(extended && !op.duration,"Configuración de columnas incompatible");
            const auto& writers=directa::writers;
            check(U(op.columns-1)<writers.size(),"Parámetro de columnas inválido");
            U len=U(writers[op.columns-1](scratch.get(),2*n,body()+head));
            U pad=(4-len)&3;
            words[1]|=(1u<<16)|(pad<<17);
            std::memset(body()+head+len,0,pad);
            head=size=head+len+pad;tail=end;
        }else{
            tail=op.duration?ans::adaptive(scratch.get(),n,end,op.duration>1,op.duration>=3,op.entropy==1):
                             ans::encode(scratch.get(),2*n,end);
            check(tail>=ptr,"Capacidad de grupo excedida");
            size=head+4*U(end-tail);
        }
        ETAPA("ans");
        if(size>=n*op.stride+4){
            if(depth && original==audio.get())tree<true>(audio.get(),scratch.get(),int(n),depth,taps,op.cascade);
            if(common_bits && original==audio.get())unstrip(audio.get(),n,common_bits);
            if(basis==1 && original==audio.get())center<true>(audio.get(),n);
            words[0]=0;
            pack(original,body()+4,n,op.stride);
            head=size=n*op.stride+4;
        }
        checksum=crc(tail,size-head,crc(body(),head));
        ETAPA("crc");
    }
    // Se incluye el costo de ambos flujos y del separador. Sólo se
    // separa un plano si así baja el tamaño completo del grupo.
    bool compete(const U* lo,U count,Job& candidate){
        U add=4*(count+1);
        if(add+candidate.bytes()>=bytes())return false;
        // El identificador FIR termina en 0xfd. Su nibble bajo es parte
        // de la marca del modelo y la profundidad efectiva es cero.
        U control=candidate.words[0];
        bool fir=(control&~(7u<<13))==petal::espectro::control && ((control>>13)&7)<=3;
        check(count<0x1000000u && ((control&15)<10 || fir) && control &&
              add+candidate.size<cap*4,"Prefijo de amplitud inválido");
        auto p=candidate.words.get();
        std::memmove(p+count+1,p,candidate.head);
        std::memcpy(p+1,lo,count*4);p[0]=(count<<8)|piso::tag;
        candidate.size+=add;candidate.head+=add;
        candidate.checksum=crc(candidate.tail,candidate.size-candidate.head,crc(p,candidate.head));
        replace(candidate);
        return true;
    }
    // Al terminar la selección de predictores se vuelve a codificar sólo
    // el residuo ganador. Mantener el flujo anterior cuando cuesta menos.
    void condition(U n){
        U control=(words[0]&255)==piso::tag?words[(words[0]>>8)+1]:words[0];
        if(n!=G || head==size || !(control&128))return;
        U* end=words.get()+cap;
        std::unique_ptr<U[]> trial(new U[cap]);
        U* last=trial.get()+cap;
        U* start=ans::adaptive(scratch.get(),int(n),last,true,true,true);
        if(last-start>=end-tail)return;
        size=head+4*U(last-start);
        U* dst=end-(last-start);
        std::memcpy(dst,start,size-head);tail=dst;
        checksum=crc(tail,size-head,crc(body(),head));
    }
#ifdef PETAL_PULSO
    void refine(U n,int dye){
        if(n<N || size==head)return;
        U control=(words[0]&255)==piso::tag?words[1+(words[0]>>8)]:words[0];
        if(!(control&128))return;
        U length=(size-head)/4;
        auto candidate=std::make_unique<U[]>(length);
        bool bands=(control&15)!=0 && (control&255)!=petal::espectro::marca;
        U count=planos::pulso::encode(scratch.get(),candidate.get(),length,bands,16,dye,int(n));
        if(!count || count>=length)return;
        auto p=words.get()+cap-count;
        std::memcpy(p,candidate.get(),4*count);
        size=head+4*count;tail=p;
        checksum=crc(tail,4*count,crc(body(),head));
    }
#endif
    void flush(Writer& out){
        out.word(size);out.word(checksum);out.write(body(),head);
        if(size!=head)out.write(tail,size-head);
    }
    void load(Reader& input,U n){load(input,n,input.word());}
    void load(Reader& input,U n,U payload){
        size=payload;checksum=input.word();
        check(size>=8 && size<=6*n+4,"Tamaño de grupo inválido");
        borrowed=nullptr;direct=false;
        if(input.base){
            borrowed=input.take(size);
            // Nunca se lee una palabra desalineada ni fuera de la zona
            // mapeada. Para una cola corta se reserva relleno en la copia.
            direct=input.method>=2 && !(uintptr_t(borrowed)&3) &&
                   input.remaining()>=8*ans::longest+32;
        }else{
            input.read(body(),size);
            std::fill_n(words.get()+((size+3)/4),2*ans::longest+4,0u);
        }
    }
    void expand(U n,U stride){
        ETAPA_INICIO();
        if(borrowed && !direct){
            std::memcpy(body(),borrowed,size);
            std::fill_n(words.get()+((size+3)/4),2*ans::longest+4,0u);
        }
        const B* packet=direct?borrowed:body();
        const U* stream=reinterpret_cast<const U*>(packet);
        U size=this->size;
        check(crc(packet,size)==checksum,"Error en la integridad de un grupo");
        U control=stream[0];
        const U* floor=nullptr;
        if((control&255)==piso::tag){
            U len=1+(control>>8);
            check(stride==6 && len>=1+8+piso::bands/2 && len+2<=size/4,"Longitud de paridad inválida");
            floor=stream+1;stream+=len;packet+=4*len;size-=4*len;
            control=stream[0];
            check(control && (control&255)!=piso::tag,"Prefijo recursivo o vacío");
        }
        if(!control){
            check(size==stride*n+4,"Grupo literal truncado");
            unpack(packet+4,audio.get(),n,stride);return;
        }
        U depth=control&15,taps=(control>>8)&248,nw=control>>16;
        bool cascade=bool(control&16);
        U basis=(control>>5)&3;
        check(nw>=1 && nw<size/4 && !(size&3),"Longitud de parámetros inválida");
        U j=1,common_bits=0,causal=(control&1024)?1:0;
        U precision=0,columns=0;
        bool predicho=false;
        bool spectral=(control&255)==petal::espectro::marca;
        int variante=int((control>>13)&7);
        if(spectral){
            check((control&~(7u<<13))==petal::espectro::control && variante<=3,
                  "Parámetros espectrales inválidos");
            precision=29;j=nw;causal=0;taps=64;depth=0;basis=0;
        }else if(nw==1){
            precision=(control>>8)&31;
            check(precision && precision!=29 && cascade,"Perfil de grupo inválido");
            taps=widths_precise[basis];basis=0;
            causal=post_precise[(control>>13)&7];
        }else if(!taps){
            check(nw>2 && !causal,"Extensión de grupo ausente");
            U extra=stream[j++];
            taps=extra&255;causal=(extra>>8)&255;
            columns=extra>>16;
            if(columns==petal::ruta::silbo::adyacente::marca){
                check((control&0xfdd0u)==16u && basis<=1 &&
                      nw>=4+unsigned((control&512)!=0) && (!(control&512)||basis==1),
                      "Descriptor de parámetros LPC inválido");
                predicho=true;columns=8;
            }
            check(causal<=10 && (!columns || (((columns&1 && columns<8) || columns==8) && !(control&128))),
                  "Extensión de grupo inválida");
        }
        check(depth<=(cascade?9:3) &&
              ((taps>=8 && taps<=(stride==4?112:80) && !(taps&7))||taps==128),
              "Árbol de subbandas inválido");
        ETAPA("crc");
        if(columns==8){
            namespace ta=petal::ruta::silbo::tallo;
            check(!predicho || ta::reconocido(stream[nw]),"Falta el flujo TA2 para los parámetros LPC");
            if(ta::reconocido(stream[nw]))ta::leer<ta::Aprendido>(stream+nw,stream+size/4,scratch.get(),2*n);
            else petal::ruta::silbo::anchos::decodificar<2>(stream+nw,stream+size/4,scratch.get(),2*n);
        }
        else if(columns){
            U pad=columns>>1;
            for(U i=0;i<pad;i++)check(!packet[size-i-1],"Relleno de columnas inválido");
            if(!(control&65535) && !causal && !floor && nw==directa::header(n) && directa::fixed(stream,n)){
                directa::decode(stream,size-pad,n,audio.get(),block);
                ETAPA("columnas");
                return;
            }
            lamina::franja::leer<0>(packet+4*nw,size-pad-4*nw,scratch.get(),2*n);
        }else if(control&128)ans::read_adaptive(stream+nw,stream+size/4,scratch.get(),int(n));
        else ans::decode(stream+nw,stream+size/4,scratch.get(),int(2*n));
        ETAPA("ans");
        if(causal)adapt<true>(scratch.get(),int(n),int(causal));
        ETAPA("causal");
        if(!precision && (control&512)){
            check(nw>j+1 && basis==1,"Escala de centro y diferencia sin parámetros");
            common_bits=stream[j++];
        }
        block.reset();
        I* x=audio.get();
        if(predicho){
            petal::ruta::silbo::adyacente::sintetizar(block,x,scratch.get(),n,basis==1,stream+j,stream+nw);
            j=nw;
        }else if(precision){
#ifdef PETAL_PRECISION
            if(spectral)petal::espectro::sintetizar(x,scratch.get(),int(n),stream+1,variante);
            else petal::precision::sintetizar(x,scratch.get(),int(n),int(precision));
#else
            throw std::runtime_error("Falta el módulo de precisión");
#endif
        }else for(U i=0;i<n;i+=N){
            int m=std::min(U(N),n-i);
            View side{packet+j*4,0,32*(nw-j)};
            if(basis==3)petal_bandas::leer_paridad(block,x+2*i,m,side,scratch.get()+2*i,control&256);
            else block.synthesize(x+2*i,m,side,scratch.get()+2*i,basis!=0,control&256);
            j+=side.words();
        }
        check(j==nw,"Parámetros de grupo sobrantes");
        ETAPA("otros");
        if(depth){
            U mask=0;
#ifdef UNIVERSAL_COMUN
            {U a=0,b=0,c=0,e=0;U i=0;for(;i+4<=2*n;i+=4){a|=U(x[i])+8388608;b|=U(x[i+1])+8388608;c|=U(x[i+2])+8388608;e|=U(x[i+3])+8388608;}
            for(;i<2*n;i++)a|=U(x[i])+8388608;mask=a|b|c|e;}
#else
            for(U i=0;i<2*n;i++)mask|=U(x[i])+8388608;
#endif
            check(mask<16777216,"Datos de banda fuera de rango");
            tree<true>(x,scratch.get(),int(n),int(depth),int(taps),cascade);
        }
        if(common_bits)unstrip(x,n,common_bits);
        if(basis==1)center<true>(x,n);
        if(floor)piso::decode(x,int(n),floor,stream);
        ETAPA("octavas");
    }
};
// El índice de salida sólo cambia después de que termina finish. Si otro
// trabajador concluye antes, puede seguir leyendo con un búfer libre.
template<class Start,class Work,class Finish>
void pipeline(U total,int threads,Start start,Work work,Finish finish,int reserva=0){
    const int groups=int((total+G-1)/G),count=std::min(threads,groups);
    if(count<=1){
        std::unique_ptr<Job> job(new Job);
        for(U i=0;i<total;i+=G){
            const U m=std::min(G,total-i);
            start(*job,i,m);work(*job,i,m);finish(*job,i,m);
        }
        return;
    }
    // Los grupos completos esperan por posición. Se reserva un puntero
    // por grupo, pero los datos sólo viven en los búferes de trabajo.
    using Ptr=std::unique_ptr<Job>;
    std::vector<Ptr> waiting(groups),pool;
    // Cuando el próximo grupo que hay que emitir demora más, los demás
    // hilos pueden avanzar usando una reserva acotada de grupos. Se paga
    // cada búfer sólo si en efecto queda un trabajador sin tarea.
    const char* setting=std::getenv("PETAL_COLA");
    int disponibles=std::min(groups-count,setting?std::clamp(std::atoi(setting),0,64):reserva);
    pool.reserve(count+disponibles);
    U pos=0,out=0;
    std::mutex lock,read_lock;
    std::condition_variable ready;
    std::exception_ptr error;
    std::atomic<bool> stopped{false};
    auto run=[&](){
        try{
            Ptr job(new Job);
            while(true){
                U i,m;
                {
                    std::lock_guard guard(read_lock);
                    if(stopped || pos==total)return;
                    i=pos;m=std::min(G,total-i);
                    pos+=m;start(*job,i,m);
                }
                work(*job,i,m);
                std::unique_lock guard(lock);
                if(error)return;
                if(i==out){
                    // Al soltar el bloqueo sigue habiendo un solo emisor.
                    // Los siguientes índices no coinciden con out.
                    for(;;){
                        guard.unlock();
                        finish(*job,i,m);
                        guard.lock();
                        if(error)return;
                        out+=m;
                        if(out==total){ready.notify_all();return;}
                        auto& next=waiting[out/G];
                        if(!next)break;
                        pool.push_back(std::move(job));
                        ready.notify_one();
                        job=std::move(next);
                        i=out;m=std::min(G,total-i);
                    }
                }else{
                    waiting[i/G]=std::move(job);
                    if(pool.empty() && disponibles){
                        --disponibles;
                        guard.unlock();
                        job=std::make_unique<Job>();
                        continue;
                    }
                    ready.wait(guard,[&]{return error || out==total || !pool.empty();});
                    if(error || out==total)return;
                    job=std::move(pool.back());
                    pool.pop_back();
                }
            }
        }catch(...){
            std::lock_guard guard(lock);
            stopped=true;
            if(!error)error=std::current_exception();
            ready.notify_all();
        }
    };
    std::vector<std::jthread> workers;
    for(int i=1;i<count;++i)workers.emplace_back(run);
    run();
    workers.clear();
    if(error)std::rethrow_exception(error);
}
}
