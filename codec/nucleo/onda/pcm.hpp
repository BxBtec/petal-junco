// E/S estricta de WAV PCM16/24 estéreo y verificación de integridad.
#pragma once
#include "lpc.hpp"
#include "../niveles.cpp"
#include <cstdio>
#include <cstdlib>
#if defined(__APPLE__) || defined(__linux__)
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#endif
#include <memory>
#include <string>
#include <zlib.h>
namespace onda {
using File=std::unique_ptr<FILE,decltype(&std::fclose)>;
// Los lectores de archivo pueden ceder vistas sólo de lectura a los
// trabajadores. El modo convencional se conserva como alternativa portátil.
struct Reader{
    File file;
    const B* base=nullptr;
    size_t offset=0,length=0;
    int method=0;
    explicit Reader(const char* path):file(std::fopen(path,"rb"),std::fclose){
        check(bool(file),"No se pudo abrir la entrada");
    }
    void map(int type){
#if defined(__APPLE__) || defined(__linux__)
        if(base || !type)return;
        int fd=fileno(file.get());
        struct stat st{};
        long pos=std::ftell(file.get());
        if(pos<0 || fstat(fd,&st) || !S_ISREG(st.st_mode) || st.st_size<=pos)return;
        void* ptr=mmap(nullptr,size_t(st.st_size),PROT_READ,MAP_PRIVATE,fd,0);
        if(ptr==MAP_FAILED)return;
        base=static_cast<const B*>(ptr);offset=size_t(pos);length=size_t(st.st_size);method=type;
#else
        (void)type;
#endif
    }
    ~Reader(){
#if defined(__APPLE__) || defined(__linux__)
        if(base)munmap(const_cast<B*>(base),length);
#endif
    }
    size_t remaining()const{return length-offset;}
    const B* take(size_t n){
        check(base && n<=length-offset,"Vista fuera de rango");
        const B* p=base+offset;offset+=n;
        return p;
    }
    void read(void* p,size_t n){
        if(base){if(n)std::memcpy(p,take(n),n);return;}
        check(!n || std::fread(p,1,n,file.get())==n,"Entrada incompleta");
    }
    U word(){U v;read(&v,4);return v;}
    void end(){
        if(base){check(offset==length,"La entrada tiene datos sobrantes");return;}
        check(std::fgetc(file.get())==EOF && std::feof(file.get()),"La entrada tiene datos sobrantes");
    }
};
struct Writer{
    File file;
    explicit Writer(const char* path):file(std::fopen(path,"wbx"),std::fclose){
        check(bool(file),"No se pudo crear el archivo. Revisá si ya existe");
    }
    void write(const void* p,size_t n){
        check(!n || std::fwrite(p,1,n,file.get())==n,"Error de escritura");
    }
    void word(U v){write(&v,4);}
    void end(){check(std::fclose(file.release())==0,"Fallo al cerrar la salida");}
};
inline U crc(const void* p,size_t n,U start=0){
    if(!n)return start;
    return U(crc32_z(start,static_cast<const B*>(p),n));
}
constexpr U riff_max=(UINT32_MAX-36)/6;
inline void wave_header(Writer& w,U hz,U n,U stride=6){
    const U h[11]={0x46464952,36+stride*n,0x45564157,0x20746d66,16,0x00020001,hz,stride*hz,(stride*4<<16)|stride,0x61746164,stride*n};
    w.write(h,sizeof(h));
}
#if defined(__aarch64__)
// Las dos rutas procesan cuatro valores con instrucciones de 16 bytes.
// Quedan al menos seis valores antes de la última operación vectorial.
inline void unpack24(const B* __restrict src,I* __restrict dst,int n){
    const uint8x16_t order={255,0,1,2,255,3,4,5,255,6,7,8,255,9,10,11};
    int i=0;
#if defined(__clang__)
    #pragma clang loop unroll_count(4)
#endif
    for(;i+6<=n;i+=4){
        auto w=vqtbl1q_u8(vld1q_u8(src+size_t(3)*i),order);
        vst1q_s32(dst+i,vshrq_n_s32(vreinterpretq_s32_u8(w),8));
    }
    for(;i<n;i++){
        auto p=src+size_t(3)*i;
        dst[i]=I((U(p[0])<<8)|(U(p[1])<<16)|(U(p[2])<<24))>>8;
    }
}
inline void pack24(const I* __restrict src,B* __restrict dst,int n){
    const uint8x16_t order={0,1,2,4,5,6,8,9,10,12,13,14,255,255,255,255};
    int i=0;
#if defined(__clang__)
    #pragma clang loop unroll_count(4)
#endif
    for(;i+6<=n;i+=4){
        auto w=vreinterpretq_u8_s32(vld1q_s32(src+i));
        vst1q_u8(dst+size_t(3)*i,vqtbl1q_u8(w,order));
    }
    for(;i<n;i++){
        U w=U(src[i]);
        dst[size_t(3)*i]=B(w);dst[size_t(3)*i+1]=B(w>>8);dst[size_t(3)*i+2]=B(w>>16);
    }
}
#endif
#ifdef UNIVERSAL_COMUN
// Cuatro muestras de 24 bits en 12 bytes. Aparte, para que el resto del lector no cambie cómo se compila.
PORTATIL_FUERA inline int pack24_palabras(const I* __restrict x,B* __restrict y,int n){
    int j=0;
    for(;j+4<=n;j+=4){
        const U s=U(x[j+2]);const D v=D(U(x[j])&0xffffffu)|(D(U(x[j+1])&0xffffffu)<<24)|(D(s)<<48);const U w=((s>>16)&255u)|(U(x[j+3])<<8);
        std::memcpy(y+3*j,&v,8);std::memcpy(y+3*j+8,&w,4);
    }
    return j;
}
#endif
inline void pack(const I* __restrict x,B* __restrict y,int n,U stride=6){
    if(stride==4){
        int i=0;
#if defined(UNIVERSAL_COMUN) && !defined(__aarch64__)
        for(;i+4<=2*n;i+=4){const D v=D(U(x[i])&65535u)|(D(U(x[i+1])&65535u)<<16)|(D(U(x[i+2])&65535u)<<32)|(D(U(x[i+3]))<<48);std::memcpy(y+2*i,&v,8);}
#endif
        for(;i<2*n;i++){int16_t v=int16_t(x[i]);std::memcpy(y+2*i,&v,2);}
        return;
    }
#if defined(__aarch64__)
    pack24(x,y,2*n);
#else
    int j=0;
#ifdef UNIVERSAL_COMUN
    j=pack24_palabras(x,y,2*n);
#endif
    for(;j<2*n;++j){
        const U v=U(x[j]);
        y[3*j]=B(v);y[3*j+1]=B(v>>8);y[3*j+2]=B(v>>16);
    }
#endif
}
inline void unpack(const B* __restrict y,I* __restrict x,int n,U stride=6){
    if(stride==4){
        for(int i=0;i<2*n;i++)x[i]=get<int16_t>(y+2*i);
        return;
    }
#if defined(__aarch64__)
    unpack24(y,x,2*n);
#else
    for(int i=0;i<2*n;i++){
        const auto p=y+3*i;
        x[i]=I((U(p[0])<<8)|(U(p[1])<<16)|(U(p[2])<<24))>>8;
    }
#endif
}
struct Wave{
    U hz=0,n=0,sum=0,stride=6;
    std::unique_ptr<I[]> x;
    explicit Wave(const char* path){
        Reader a(path);parse(a);load(a);
    }
    explicit Wave(Reader& a){parse(a);}
    void parse(Reader& a){
        B h[40];
        a.read(h,12);
        check(!std::memcmp(h,"RIFF",4)&&!std::memcmp(h+8,"WAVE",4),"Se requiere un WAV RIFF");
        for(;;){
            a.read(h,8);U bytes=get<U>(h+4);
            if(!std::memcmp(h,"fmt ",4)){
                check(bytes>=16,"Falta el formato WAV");a.read(h,16);
                stride=get<W>(h+12);
                U tipo=get<W>(h);
                bytes-=16;
                // WAV extensible: es la forma habitual de guardar 24 bits. Se acepta si adentro hay PCM entero.
                if(tipo==0xfffe && bytes>=24){
                    static const B pcm[14]={0,0,0,0,16,0,128,0,0,170,0,56,155,113};
                    a.read(h+16,24);bytes-=24;
                    if(get<W>(h+18)==get<W>(h+14) && get<W>(h+24)==1 && !std::memcmp(h+26,pcm,14))tipo=1;
                }
                check(tipo==1 && get<W>(h+2)==2 && (stride==4 || stride==6) && get<W>(h+14)==4*stride,
                      "Se requiere un WAV PCM estéreo de 16 o 24 bits");
                hz=get<U>(h+4);
            }else if(!std::memcmp(h,"data",4)){
                check(hz>=8000 && hz<=384000 && bytes && !(bytes%stride) && bytes/stride<=riff_max,"Formato de audio inválido");
                n=bytes/stride;
                break;
            }
            check(!std::fseek(a.file.get(),long(bytes)+(bytes&1),SEEK_CUR),"Salto WAV inválido");
        }
        long pos=std::ftell(a.file.get());
        check(pos>=0 && !std::fseek(a.file.get(),0,SEEK_END) && std::ftell(a.file.get())-pos>=long(n)*stride &&
              !std::fseek(a.file.get(),pos,SEEK_SET),"Contenido WAV incompleto");
    }
    void load(Reader& a){
        x.reset(new I[2*n]);
        constexpr U block=32768;
        Bytes b(block*6);
        for(U i=0;i<n;i+=block){
            U m=std::min(n-i,block);
            a.read(b.data(),stride*m);
            sum=crc(b.data(),stride*m,sum);
            unpack(b.data(),x.get()+2*i,m,stride);
        }
    }
};
// Si la rejilla de amplitudes es densa, contar dos muestras idénticas
// o dos niveles vecinos tiene una frecuencia muy parecida. Se muestrean
// ventanas separadas para evitar construir una FFT del histograma entero.
inline bool possible_map(Reader& input,const Wave& a,std::vector<I>* probe=nullptr){
    if(a.n<131072 || a.stride!=6)return false;
    constexpr U h=131072;
    std::vector<B> bins(2*h);
    constexpr U sample=16384;
    Bytes y(6*sample);
    if(probe)probe->resize(2*16*sample);
    long pos=std::ftell(input.file.get());
    for(U j=0;j<16;j++){
        U k=U(D(a.n-sample)*(2*j+1)/32);
        check(!std::fseek(input.file.get(),pos+long(k)*6,SEEK_SET),"Error al muestrear el WAV");
        input.read(y.data(),y.size());
        for(U i=0;i<sample*2;i++){
            auto p=y.data()+3*i;
            I t=I((U(p[0])<<8)|(U(p[1])<<16)|(U(p[2])<<24))>>8;
            if(probe)(*probe)[j*2*sample+i]=t;
            U u=U(t+65536);
            if(t && u<h){
                B& v=bins[u+(i&1)*h];
                v+=B(v<32);
            }
        }
    }
    check(!std::fseek(input.file.get(),pos,SEEK_SET),"Error al reposicionar el WAV");
    for(int c=0;c<2;c++){
        D rep=0,adj=0;
        const B* q=bins.data()+c*h;
        for(U i=1;i<h;i++){rep+=U(q[i])*U(q[i]-1);adj+=q[i]*q[i-1];}
        if(rep>1024 && adj*100<rep*92)return true;
        if(rep>100 && adj*4<rep*3)return true;
    }
    return false;
}

template<class F> inline bool sparse_scan(U n,const F& window){
    if(n<32768)return false;
    std::vector<U> bins(131072);
    // Se evitan los ceros del silencio digital. Se toman minutos distintos.
    for(U j=0;j<16;++j){
        U a=U(D(n-32768)*j/15);
        auto* x=window(a);
        for(U i=0;i<32768;++i){
            U v=U(x[2*i]+65536);
            if(v<bins.size() && v!=65536)++bins[v];
        }
    }
    D pairs=0,neighbor=0,prev=0;
    for(D v:bins){pairs+=v*(v-1);neighbor+=prev*v;prev=v;}
    return pairs>4096 && 2*neighbor<pairs;
}
inline bool sparse(const I* x,U n){
    return sparse_scan(n,[&](U i){return x+2*i;});
}
constexpr size_t map_bytes=2*niveles::palabras*8;
inline Bytes reduce(Wave& s){
    Bytes ret;
    if(s.n<(1u<<20)||!sparse(s.x.get(),s.n))return ret;
    std::vector<D> table(map_bytes/8);
    U blocks=(s.n+N-1)/N;
    Bytes mask(blocks);
    std::unique_ptr<I[]> y(new I[2*s.n]);
    int used=empacar18(s.x.get(),int(s.n),mask.data(),table.data(),y.get());
    check(used>=0,"Error en mapa de niveles");
    if(!used)return ret;
    uLongf count=compressBound(map_bytes);
    ret.resize(blocks+count);
    std::memcpy(ret.data(),mask.data(),blocks);
    check(compress2(ret.data()+blocks,&count,(B*)table.data(),map_bytes,1)==Z_OK,"Error de compresión de mapa");
    ret.resize(blocks+count);
    if(4*ret.size()>size_t(used)){ret.clear();return ret;}
    s.x.swap(y);
    return ret;
}
struct MapDecoder{
    const B* mask=nullptr;
    std::vector<int16_t> lut;
    void init(const Bytes& data,U n){
        if(data.empty())return;
        U blocks=(n+N-1)/N;
        check(data.size()>blocks,"Máscara de niveles truncada");
        mask=data.data();
        for(U i=0;i<blocks;i++)check(mask[i]<=1,"Indicador de nivel inválido");
        std::vector<D> map(map_bytes/8);
        uLongf out=map_bytes;uLong in=data.size()-blocks;
        check(uncompress2((B*)map.data(),&out,mask+blocks,&in)==Z_OK && out==map_bytes &&
              in==data.size()-blocks,"Mapa de niveles dañado");
        lut.resize(niveles::prof/2);
        for(int j=0;j<2;j++)check(niveles::tabla<true>(map.data()+j*niveles::palabras,
                    lut.data()+j*(niveles::prof/4)),"Mapa de niveles no válido");
    }
    void restore(I* y,U pos,U m){
        if(!mask || !mask[pos/N])return;
        constexpr int d=niveles::centro/4;
        for(U i=0;i<2*m;i+=2){
            I l=y[i],r=y[i+1];
            check(l>=-d && l<d && r>=-d && r<d,"Nivel fuera de rango");
            y[i]=4*l+lut[d+l];y[i+1]=4*r+lut[3*d+r];
        }
    }
};
}
