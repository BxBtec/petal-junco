// PETAL. Los niveles de amplitud ausentes en ambos extremos pueden
// deberse al volumen bajo. Se estima la pendiente donde la escala está
// más poblada y se preserva el orden de los niveles observados.
#pragma once
#include "pcm.hpp"
namespace onda::density {
constexpr U tag=0x31364150;
constexpr int bins=65536,words=bins/64;
constexpr int marker=65536;
inline bool present(const D* set,int index){return (set[index>>6]>>(index&63))&1;}
template<bool undo>
inline void lookup(const D* set,U scale,std::vector<I>& table){
    table.assign(bins,marker);
    // Convención simétrica. Para los negativos, -1 se trata como el cero.
    for(int c=0;c<2;c++){
        int last=-1;
        for(int j=0;j<32768;j++){
            int v=c?32767-j:32768+j;
            if(!present(set,v))continue;
            int target=std::max(last+1,int((U(j)*scale+32768)>>16));
            check(target<=j,"Mapa PCM16 excedido");
            last=target;
            int q=c?32767-target:32768+target;
            table[undo?q:v]=(undo?v:q)-32768;
        }
    }
}
inline U slope(const D* set){
    // Máximo de ventanas de 1024 niveles avanzando en pasos de 64.
    int live=0,maximum=0;
    for(int j=0;j<words;j++){
        live+=std::popcount(set[j]);
        if(j>=16)live-=std::popcount(set[j-16]);
        maximum=std::max(maximum,live);
    }
    return maximum>=1016 || maximum<128 ? 65536u:U(maximum*64);
}
inline bool describe(U n,const std::vector<D>& occupancy,const U* steps,D total,D remapped,Bytes& meta){
    if(!total || remapped*100>total*99)return false;
    constexpr U len=words*2*sizeof(D);
    uLongf k=compressBound(len);
    Bytes tmp(12+k);
    std::memcpy(tmp.data(),&tag,4);std::memcpy(tmp.data()+4,steps,8);
    check(compress2(tmp.data()+12,&k,reinterpret_cast<const B*>(occupancy.data()),len,3)==Z_OK,
          "Error en mapa PCM16");
    if((k+12)*8>=1.5*n*fijo::log2(double(total)/std::max(D(1),remapped)))return false;
    tmp.resize(12+k);
    tmp.swap(meta);return true;
}
// Los conteos por nivel permiten sumar exactamente el valor absoluto
// antes y después del mapa, sin retener todas las muestras del WAV.
struct Stream {
    std::vector<I> map[2];
    U sum=0;
    bool prepare(Reader& input,const Wave& s,Bytes& result){
        if(input.base || s.stride!=4)return false;
        auto start=std::ftell(input.file.get());
        if(start<0)return false;
        std::vector<U> hits(2*bins);
        constexpr U batch=32768;
        std::unique_ptr<I[]> pcm(new I[2*batch]);
        std::unique_ptr<B[]> raw(new B[4*batch]);
        for(U i=0;i<s.n;i+=batch){
            U m=std::min(s.n-i,batch);
            input.read(raw.get(),4*m);
            sum=crc(raw.get(),4*m,sum);
            unpack(raw.get(),pcm.get(),int(m),4);
            for(U k=0;k<2*m;k++)++hits[(k&1)*bins+U(pcm[k]+32768)];
        }
        check(!std::fseek(input.file.get(),start,SEEK_SET),"Error al reposicionar el PCM16");
        std::vector<D> occupancy(2*words);
        for(U i=0;i<2*bins;i++)if(hits[i])occupancy[i>>6]|=D(1)<<(i&63);
        U steps[]={slope(occupancy.data()),slope(occupancy.data()+words)};
        if(steps[0]==65536 && steps[1]==65536)return false;
        D total=0,remapped=0;
        for(int c=0;c<2;c++){
            lookup<false>(occupancy.data()+c*words,steps[c],map[c]);
            for(int j=0;j<bins;j++){
                D copies=hits[c*bins+j];
                total+=copies*std::abs(j-32768);
                remapped+=copies*std::abs(map[c][j]);
            }
        }
        return describe(s.n,occupancy,steps,total,remapped,result);
    }
    void apply(I* x,U n)const{
        for(U k=0;k<2*n;k++){
            int v=map[k&1][x[k]+32768];
            check(v!=marker,"Nuevo nivel PCM16 después del sondeo");
            x[k]=v;
        }
    }
};

inline bool encode(Wave& s,Bytes& meta){
    check(s.stride==4 && s.x,"La tabla de amplitudes necesita PCM16");
    std::vector<D> occupancy(2*words);
    auto p=s.x.get();
    for(U i=0;i<2*s.n;i++){
        U a=U(p[i]+32768);
        occupancy[(i&1)*words+(a>>6)]|=D(1)<<(a&63);
    }
    U steps[]={slope(occupancy.data()),slope(occupancy.data()+words)};
    if(steps[0]==65536 && steps[1]==65536)return false;
    std::vector<I> map[2];
    for(int c=0;c<2;c++)lookup<false>(occupancy.data()+c*words,steps[c],map[c]);
    D total=0,remapped=0;
    for(U i=0;i<2*s.n;i++){
        total+=std::abs(p[i]);
        remapped+=std::abs(map[i&1][p[i]+32768]);
    }
    if(!describe(s.n,occupancy,steps,total,remapped,meta))return false;
    for(U i=0;i<2*s.n;i++)p[i]=map[i&1][p[i]+32768];
    return true;
}
struct Reader16{
    std::vector<I> map[2];
    void init(const Bytes& meta){
        check(meta.size()>12 && get<U>(meta.data())==tag,"Mapa PCM16 desconocido");
        std::vector<D> occupancy(2*words);
        constexpr U len=words*2*sizeof(D);
        uLongf n=len,size=meta.size()-12;
        check(uncompress2(reinterpret_cast<B*>(occupancy.data()),&n,meta.data()+12,&size)==Z_OK &&
              n==len && size==meta.size()-12,"Mapa PCM16 dañado");
        for(int c=0;c<2;c++){
            U scale=get<U>(meta.data()+4+4*c);
            check(scale<=65536 && scale>0,"Pendiente PCM16 fuera de rango");
            lookup<true>(occupancy.data()+c*words,scale,map[c]);
        }
    }
    void restore(I* x,U n)const{
        for(U i=0;i<2*n;i++){
            U k=U(x[i])+32768u;
            check(k<bins && map[i&1][k]!=marker,"Nivel PCM16 inválido");
            x[i]=map[i&1][k];
        }
    }
};
}
