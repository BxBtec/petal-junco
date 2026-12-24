#include "afin_corto.hpp"
#include <bit>
#include <cfenv>
#include <zlib.h>
namespace petal::afines::ajuste {
// Los puntos de muestra() están en orden, así que alcanza con una pasada.
struct Puntos {
    Muestra a;int j=0,n;
    explicit Puntos(int total):n(total){a.reserve(puntos);}
    int lugar()const{return int((int64_t(j)*n+n/2)/puntos);}
    template<class F> void tomar(int i0,int m,const F& dato){for(;j<puntos;j++){const int i=lugar();if(i>=i0+m)return;if(const I v=dato(i))a.push_back(v);}}
};
// frecuencias(): histograma saturado, que no depende del orden, y los puntos de precisar().
struct Barrido {
    static constexpr int H=1<<17;
    int paso,m,salto,total=0;Modelo modelo;std::vector<float> hist=std::vector<float>(H);Puntos sub;
    Barrido(int n,const Modelo& q):paso(std::max(1,n/(1<<21))),m((n+paso-1)/paso),salto(std::max(1,m/(1<<21))),modelo(q),sub(m){}
    void sumar(const I* x,int i0,int n){
        for(int k=(i0+paso-1)/paso;k*int64_t(paso)<i0+int64_t(n);k++){
            const I u=modelo.quitar(x[2*(k*paso-i0)]),v=modelo.k==1?std::abs(u):std::max(0,u);
            if(k%salto==0 && v && unsigned(v+H/2)<H && hist[v+H/2]<64){hist[v+H/2]++;total++;}
            if(sub.j<puntos && sub.lugar()==k){if(v)sub.a.push_back(v);sub.j++;}
        }
    }
    std::vector<double> cerrar(){auto f=niveles::picos_desde(hist,total,.055f);for(auto& t:f)t=niveles::precisar(sub.a,t);return f;}
};
}
namespace onda::affine {
using namespace petal::afines;
bool Stream::prepare(int n,const Pasada& pasar,Bytes& meta){
    using namespace petal::afines::ajuste;
    if(n<262144 || n>500000000 || std::fegetround()!=FE_TONEAREST)return false;
    m=Modelo{};
    // Con menos de 65536 cuadros reducidos muestra() repite puntos: no pasa, porque n>=262144.
    Puntos a(n);
    {
        Barrido b(n,m);
        pasar([&](const I* x,int i,int k){a.tomar(i,k,[&](int p){return x[2*(p-i)];});b.sumar(x,i,k);});
        if(a.a.size()<puntos/4 || !ultima(a.a,b.cerrar(),m))return false;
    }
    Puntos lado(n);
    constexpr int cerca=65536;
    Muestra borde[2];
    {
        Barrido b(n,m);std::vector<B> vistos[2]={std::vector<B>(2*cerca),std::vector<B>(2*cerca)};
        pasar([&](const I* x,int i,int k){
            lado.tomar(i,k,[&](int p){return x[2*(p-i)+1];});b.sumar(x,i,k);
            for(int j=0;j<2*k;j++){const I v=x[j];auto& s=vistos[j&1];if(v&&U(v+cerca)<2*cerca&&!s[v+cerca]){s[v+cerca]=1;borde[j&1].push_back(v);}}
        });
        if(!anteriores(a.a,b.cerrar(),m))return false;
    }
    Muestra u;
    for(int c=0;c<2;c++){
        auto& z=c?lado.a:a.a;
        if(z.size()<puntos/4)return false;
        m.fase[c]=refinar(borde[c].size()>=2048?borde[c]:z,m);
        if(errores(z,m,m.fase[c],int(z.size()/100),1)>int(z.size()/100))return false;
        for(int v:z)u.push_back(m.indice(v,m.fase[c]));
    }
    periodicidad(u,m);
    if(!m.valido())return false;
    // Niveles ocupados y excepciones de los dos canales, en una pasada.
    I limite[2]={1,1};int anterior[2]={-1,-1};Bytes error[2];bool mal=false;
    for(int c=0;c<2;c++)ocupados[c].assign(bloques,0);
    pasar([&](const I* x,int i,int k){
        if(mal)return;
        for(int j=0;j<2*k;j++){
            const int c=j&1,par=i+j/2;const I v=x[j],q=m.indice(v,m.fase[c]);
            if(q<-radio || q>radio){mal=true;return;}
            limite[c]=std::max(limite[c],std::abs(q));
            const U id=U(q+radio);ocupados[c][id>>6]|=D(1)<<(id&63);
            if(const I e=v-m.sintetizar(q,m.fase[c])){
                if(std::abs(e)>1024){mal=true;return;}
                variable(error[c],U(par-anterior[c]-1));variable(error[c],U(2*std::abs(e)-(e<0)));anterior[c]=par;
            }
        }
        mal|=error[0].size()+error[1].size()>size_t(n)/4;
    });
    if(mal)return false;
    Bytes b;
    poner(b,firma);poner(b,U(n));
    for(float f:{m.g,m.h,m.k,m.fase[0],m.fase[1]})poner(b,bits(f));
    poner(b,U(m.periodo));
    b.insert(b.end(),m.usa.begin(),m.usa.begin()+m.periodo);
    for(int c=0;c<2;c++){
        poner(b,U(limite[c]));
        Bytes extras;int j=m.resto(-limite[c]),antes=-1;
        for(int i=0;i<=2*limite[c];i++){
            const U id=U(i-limite[c]+radio);auto& palabra=ocupados[c][id>>6];const D marca=D(1)<<(id&63);
            if(m.usa[j])palabra|=marca;
            else if(palabra&marca){variable(extras,U(i-antes-1));antes=i;}
            if(++j==m.periodo)j=0;
        }
        poner(b,U(extras.size()));b.insert(b.end(),extras.begin(),extras.end());
        previos[c].resize(bloques);U t=0;
        for(U i=0;i<bloques;i++){previos[c][i]=t;t+=std::popcount(ocupados[c][i]);}
        cero[c]=numero(c,0);
        poner(b,U(error[c].size()));b.insert(b.end(),error[c].begin(),error[c].end());
    }
    if(b.size()>size_t(n)/4)return false;
    poner(b,U(crc32(0,b.data(),uInt(b.size()))));
    uLongf len=compressBound(b.size());const U size=U(b.size());
    meta.resize(4+len);std::memcpy(meta.data(),&size,4);
    check(compress2(meta.data()+4,&len,b.data(),size,1)==Z_OK,"Error al codificar el mapa afín");
    meta.resize(len+4);
    return true;
}
}
