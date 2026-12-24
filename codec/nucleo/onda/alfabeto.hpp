// Alfabeto reversible. Generaliza la malla de paso 1/4 de G18 cuando un
// nivel ocupado de cada tres o de cada dos sería más representativo.
// Se cobra íntegro el mapa de niveles que necesita el lector.
#pragma once
#include "pcm.hpp"
#include "ralo.hpp"
namespace onda::alphabet {
constexpr int Width=4096,Tiles=4096,Zero=Tiles/2;
constexpr U Size=1u<<24;
constexpr U words=Size/64;
constexpr U tag=0x31304152;
// La aproximación se calcula igual al crear y consultar cada tabla.
// El desplazamiento guarda toda la diferencia, sin cuantizar la señal.
inline constexpr I project(U pos,U width){return I((D(pos)*width+2048)>>12);}
inline constexpr I back(U pos,D inv){return I((D(pos)*inv+(1u<<23))>>24);}
inline constexpr I correct(B item,U pos,D inv){
    return item?back(pos,inv)+I(item)-128-I(Size>>1):0;
}
template<bool inverse,class T>
inline bool build(const D* marks,T* table,int width){
    D inv=inverse && sizeof(T)==1?((D(1)<<36)+width-1)/width:0;
    for(int j=0;j<Tiles;j++){
        int count=0;
        for(int k=0;k<Width/64;k++)count+=std::popcount(marks[j*64+k]);
        if(!count)continue;
        check(count<=width,"Más niveles que posiciones disponibles");
        int prev=-1;
        for(int k=0;k<Width/64;k++){
            D w=marks[j*64+k];
            while(w){
                int source=k*64+std::countr_zero(w);
                int index=std::clamp((source*width+Width/2)/Width,prev+1,width-count);
                if constexpr(sizeof(T)==1){
                    U a=U(j*Width+source),b=U(j*width+index);
                    I difference=inverse?I(a)-back(b,inv):I(b)-project(a,U(width));
                    if(difference < -127 || difference > 127)return false;
                    table[inverse?b:a]=B(difference+128);
                }else if constexpr(inverse){
                    if constexpr(sizeof(T)==2)table[j*width+index]=W(source+1);
                    else table[j*width+index]=(j-Zero)*Width+source;
                }else{
                    if constexpr(sizeof(T)==2)table[j*Width+source]=W(index);
                    else table[j*Width+source]=(j-Zero)*width+index;
                }
                count--;prev=index;w&=w-1;
            }
        }
    }
    return true;
}
inline bool describe(U samples,std::vector<D>& bits,U (&width)[2],Bytes& result){
    double available=0;
    for(U c=0;c<2;c++){
        for(U j=0;j<words;j+=64){
            U count=0;
            for(U k=0;k<64;k++)count+=std::popcount(bits[c*words+j+k]);
            width[c]=std::max(width[c],count);
        }
        if(width[c]>3640 || width[c]<2){
            width[c]=0;std::fill_n(bits.data()+c*words,words,D(0));continue;
        }
        available+=fijo::log2(double(Width)/width[c]);
    }
    if(available<.20)return false;
    uLongf n=compressBound(map_bytes);
    std::unique_ptr<B[]> tmp(new B[n]); // sin inicializar: sólo ocupa lo que se escribe
    check(compress2(tmp.get(),&n,reinterpret_cast<B*>(bits.data()),map_bytes,1)==Z_OK,
          "Error al guardar el alfabeto");
    Bytes meta(n+12);
    std::memcpy(meta.data(),&tag,4);std::memcpy(meta.data()+4,width,8);std::memcpy(meta.data()+12,tmp.get(),n);tmp.reset();
    if(meta.size()*8.>.78*available*samples)return false;
    result.swap(meta);
    return true;
}
inline bool encode(Wave& s,Bytes& result){
    if(s.n<(1u<<20) || s.stride!=6)return false;
    U width[2]{};
    std::vector<D> bits(2*words);
    auto* x=s.x.get();
    for(U i=0;i<2*s.n;i++){
        U v=U(x[i])+(Size>>1);
        bits[(i&1)*words+(v>>6)]|=D(1)<<(v&63);
    }
    if(!describe(s.n,bits,width,result))return false;
    std::unique_ptr<B[]> fine(new B[Size]);
    std::unique_ptr<W[]> forward;
    for(U c=0;c<2;c++)if(width[c]){
        if(fine && build<false>(bits.data()+words*c,fine.get(),int(width[c]))){
            for(U i=c;i<2*s.n;i+=2){
                U pos=U(x[i])+(Size>>1);
                x[i]=project(pos,width[c])+I(fine[pos])-128-Zero*I(width[c]);
            }
            continue;
        }
        if(!forward){
            fine.reset();
            forward.reset(new W[Size]);
        }
        build<false>(bits.data()+words*c,forward.get(),int(width[c]));
        for(U i=c;i<2*s.n;i+=2){
            I sample=x[i];
            x[i]=(sample>>12)*I(width[c])+forward[U(sample)+(Size>>1)];
        }
    }
    return true;
}
// Conservar un índice por canal sólo cuando las dos tablas caben en un
// byte por posición. Si no caben se vuelve al camino de PCM materializado.
// Prueba sólo de descarte para el mapa G18 sobre PCM24. El archivo
// vuelve siempre al comienzo de los datos y se contrasta el CRC al final.
inline bool descartar18(Reader& input,const Wave& s,std::vector<D> vistos={}){
    if(s.n<(1u<<20))return true;
    if(input.base || s.stride!=6)return false;
    auto pos=std::ftell(input.file.get());
    if(pos<0)return false;
    auto seek=[&](U i){
        check(!std::fseek(input.file.get(),pos+long(i)*6,SEEK_SET),"No se pudo consultar el mapa G18");
    };
    constexpr U lote=32768;
    std::unique_ptr<B[]> raw(new B[6*lote]);
    std::unique_ptr<I[]> pcm(new I[2*lote]);
    auto tramo=[&](U n){
        input.read(raw.get(),size_t(6)*n);
        unpack(raw.get(),pcm.get(),int(n),6);
        return pcm.get();
    };
    bool candidato=sparse_scan(s.n,[&](U i){seek(i);return tramo(lote);});
    seek(0);
    if(!candidato)return true;

    // Un nivel ya repetido en el prefijo se repite también en la obra.
    // Si ambas pistas alcanzan el 90 % de repeticiones en una celda,
    // empacar18 la incluirá tanto con máscara como sin ella. Si la unión
    // de esas celdas excede la tabla de G18, ninguna máscara puede servir.
    static_assert(lote%niveles::tile==0 && Size==niveles::prof);
    vistos.assign(2*words,0);std::vector<D> repetidos(2*words),seguros(2*words);
    std::vector<U> cuenta(2*Tiles);
    for(U i=0;i<s.n;i+=lote){
        U n=std::min(lote,s.n-i);
        I* x=tramo(n);
        for(U k=0;k<2*n;k++){
            int id=niveles::pos(x[k],k&1);
            D bit=niveles::bit(x[k]);
            repetidos[id]|=vistos[id]&bit;
            vistos[id]|=bit;
        }
        for(U a=0;a<n;a+=niveles::tile){
            U b=std::min(n,a+niveles::tile),presentes[2]{};
            for(U k=2*a;k<2*b;k++)
                presentes[k&1]+=bool(repetidos[niveles::pos(x[k],k&1)]&niveles::bit(x[k]));
            if(10*std::min(presentes[0],presentes[1])<9*(b-a))continue;
            for(U k=2*a;k<2*b;k++){
                int id=niveles::pos(x[k],k&1);
                D bit=niveles::bit(x[k]);
                if(seguros[id]&bit)continue;
                seguros[id]|=bit;
                if(++cuenta[id/(niveles::tile/64)]>niveles::paso){
                    seek(0);return true;
                }
            }
        }
    }
    seek(0);
    return false; // Sin prueba suficiente, ejecutar el camino original.
}

struct Stream {
    bool raw=false;
    U sum=0;
    U width[2]{};
    Ralo codes[2];
    std::vector<D> bits;
    bool prepare(Reader& input,const Wave& s,Bytes& out){
        if(input.base || s.n<(1u<<20) || s.stride!=6)return false;
        auto pos=std::ftell(input.file.get());
        if(pos<0)return false;
        bits.assign(2*words,0);
        constexpr U block=32768;
        std::unique_ptr<B[]> raw(new B[6*block]);
        std::unique_ptr<I[]> values(new I[2*block]);
        for(U i=0;i<s.n;i+=block){
            U m=std::min(block,s.n-i);
            input.read(raw.get(),size_t(6)*m);
            sum=crc(raw.get(),size_t(6)*m,sum);
            unpack(raw.get(),values.get(),int(m),6);
            for(U j=0;j<2*m;j++){
                U v=U(values[j])+(Size>>1);
                bits[(j&1)*words+(v>>6)]|=D(1)<<(v&63);
            }
        }
        check(!std::fseek(input.file.get(),pos,SEEK_SET),"No se pudo reposicionar el PCM");
        Bytes meta;
        if(!describe(s.n,bits,width,meta)){
            raw.reset();values.reset();devolver();
            if(!descartar18(input,s,std::move(bits)))return false;
            width[0]=width[1]=0;
            this->raw=true;
            return true;
        }
        for(U c=0;c<2;c++)if(width[c]){
            const D* q=bits.data()+words*c;const int w=int(width[c]);auto& r=codes[c];r.iniciar(q,words);r.chico.reserve(r.total);
            for(int j=0;j<Tiles;j++){ // la cuenta de build<false>, en orden
                int count=0;for(int k=0;k<Width/64;k++)count+=std::popcount(q[j*64+k]);
                check(count<=w,"Más niveles que posiciones disponibles");
                int prev=-1;
                for(int k=0;k<Width/64;k++)for(D z=q[j*64+k];z;z&=z-1){
                    const int source=k*64+std::countr_zero(z),index=std::clamp((source*w+Width/2)/Width,prev+1,w-count);
                    const int dif=I(U(j*w+index))-project(U(j*Width+source),U(w));count--;prev=index;
                    if(r.grande.empty() && dif>=-127 && dif<=127)r.chico.push_back(B(dif+128));
                    else{if(r.grande.empty()){for(B v:r.chico)r.grande.push_back(std::int16_t(int(v)-128));std::vector<B>().swap(r.chico);}r.grande.push_back(std::int16_t(dif));}
                }
            }
        }
        out.swap(meta);
        return true;
    }
    void apply(I* x,U pairs)const{
        for(U c=0;c<2;c++)if(width[c]){
            U w=width[c];
            const auto& table=codes[c];
            for(U i=c;i<2*pairs;i+=2){
                U pos=U(x[i])+(Size>>1);
                check(table.hay(pos),"Cambió un nivel del PCM después del sondeo");
                x[i]=project(pos,w)+table.valor(pos)-Zero*I(w);
            }
        }
    }
};

struct Decoder{
    struct Liberar {void operator()(void* p)const{std::free(p);}};
    std::unique_ptr<B[],Liberar> fine[2];
    std::unique_ptr<W[],Liberar> table[2];
    U extent[2]{};
    D inv[2]{};
    // Para j < 4096 * ancho y ancho <= 3640, el redondeo hacia arriba
    // del recíproco agrega menos de j/2^36 < 1/ancho. No cruza el
    // siguiente entero. Al valor cero de una posición vacía le sigue
    // correspondiendo PCM cero, como en la tabla de 32 bits.
    static constexpr D reciprocal(U width){
        return ((D(1)<<36)+width-1)/width;
    }
    static constexpr I expand(W item,U j,D factor){
        return item?(I((D(j)*factor)>>36)-Zero)*Width+I(item)-1:0;
    }
    void init(const Bytes& meta){
        check(meta.size()>12 && get<U>(meta.data())==tag,"Alfabeto desconocido");
        std::vector<D> bits(2*words);
        uLongf n=map_bytes,len=meta.size()-12;
        check(uncompress2(reinterpret_cast<B*>(bits.data()),&n,meta.data()+12,&len)==Z_OK &&
              n==map_bytes && len==meta.size()-12,"Mapa de alfabeto corrupto");
        for(int c=0;c<2;c++){
            U width=get<U>(meta.data()+4+c*4);
            check(width<=3640,"Ancho de alfabeto inválido");
            if(!width)continue;
            // Las páginas sin niveles conservan el valor cero.
            extent[c]=Tiles*width;
            inv[c]=reciprocal(width);
            fine[c].reset(static_cast<B*>(std::calloc(extent[c],1)));
            if(fine[c] && build<true>(bits.data()+c*words,fine[c].get(),int(width)))continue;
            fine[c].reset();
            table[c].reset(static_cast<W*>(std::calloc(extent[c],sizeof(W))));
            check(bool(table[c]),"Falta memoria para el alfabeto");
            build<true>(bits.data()+c*words,table[c].get(),int(width));
        }
    }
    void restore(I* x,U n)const{
        for(U c=0;c<2;c++){
            U size=extent[c];
            if(!size)continue;
            if(fine[c]){
                for(U i=c;i<2*n;i+=2){
                    U j=U(x[i])+size/2;
                    check(j<size,"Índice de alfabeto incorrecto");
                    x[i]=correct(fine[c][j],j,inv[c]);
                }
                continue;
            }
            for(U i=c;i<2*n;i+=2){
                U j=U(x[i])+size/2;
                check(j<size,"Índice de alfabeto incorrecto");
                x[i]=expand(table[c][j],j,inv[c]);
            }
        }
    }
};
}
