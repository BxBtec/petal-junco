// Señales sintéticas de las pruebas. Sólo sumas, productos y divisiones en un orden fijo (y el seno de fijo.hpp):
// dan los mismos WAV en toda máquina, así que las huellas de los archivos comprimidos se pueden comparar.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <stdexcept>
#include <string>
#include <vector>
#include "../codec/nucleo/onda/fijo.hpp"
namespace pruebas {
using U=std::uint32_t;using I=std::int32_t;using D=std::uint64_t;using B=unsigned char;using Bytes=std::vector<B>;
struct Azar{
    D s;explicit Azar(D k=35):s(k*0x9e3779b97f4a7c15ull+0x1234567ull){for(int i=0;i<4;i++)(*this)();}
    D operator()(){s+=0x9e3779b97f4a7c15ull;D z=s;z=(z^(z>>30))*0xbf58476d1ce4e5b9ull;z=(z^(z>>27))*0x94d049bb133111ebull;return z^(z>>31);}
    U menor(D n){return U(((*this)()>>32)*n>>32);}
    double real(){return double((*this)()>>11)*0x1p-53;}
    double real(double a,double b){return a+(b-a)*real();}
    double normal(){double t=0;for(int i=0;i<12;i++)t+=real();return t-6;}
};
inline void exigir(bool b,const std::string& m){if(!b)throw std::runtime_error(m);}
inline Bytes leer_archivo(const std::string& r){
    FILE* f=std::fopen(r.c_str(),"rb");exigir(f,"no se pudo abrir "+r);
    std::fseek(f,0,SEEK_END);const long n=std::ftell(f);std::rewind(f);Bytes b(size_t(std::max(0L,n)));
    const size_t k=b.empty()?0:std::fread(b.data(),1,b.size(),f);std::fclose(f);exigir(k==b.size(),"no se pudo leer "+r);return b;
}
inline void escribir_archivo(const std::string& r,const Bytes& b){
    FILE* f=std::fopen(r.c_str(),"wb");exigir(f,"no se pudo crear "+r);
    const size_t k=b.empty()?0:std::fwrite(b.data(),1,b.size(),f);exigir(!std::fclose(f) && k==b.size(),"no se pudo escribir "+r);
}
inline void poner(Bytes& b,U v,int n){for(int j=0;j<n;j++)b.push_back(B(v>>(8*j)));}
struct Senal{
    std::string nombre;U hz=44100;int bits=16;std::vector<I> x; // intercalada
    U pares()const{return U(x.size()/2);}
    Bytes pcm()const{Bytes b;b.reserve(x.size()*size_t(bits/8));for(I v:x)poner(b,U(v),bits/8);return b;}
    Bytes wav()const{
        const U k=U(bits/4),n=pares()*k;Bytes b;b.reserve(44+n);auto t=[&](const char* s){b.insert(b.end(),s,s+4);};
        t("RIFF");poner(b,36+n,4);t("WAVE");t("fmt ");poner(b,16,4);poner(b,1,2);poner(b,2,2);poner(b,hz,4);poner(b,hz*k,4);poner(b,k,2);poner(b,U(bits),2);t("data");poner(b,n,4);
        for(I v:x)poner(b,U(v),bits/8);
        return b;
    }
};
using Onda=std::vector<double>;
// Catorce parciales con envolvente, algo de ruido y, si la obra es larga, un pasaje que vuelve con otro volumen.
inline Onda musica(U n,double g,Azar& r,bool repetir=true){
    Onda f(size_t(n)*2);
    for(int k=0;k<14;k++){
        const double a=r.real(),b=r.real(),w=r.real(.004,.6),p=r.real()*6,c=fijo::cos(w),s=fijo::sin(w);double x=fijo::cos(p),y=fijo::sin(p);
        for(U i=0;i<n;i++){f[2*size_t(i)]+=y*a;f[2*size_t(i)+1]+=y*b;const double z=x*c-y*s;y=y*c+x*s;x=z;}
    }
    const double w=1./40000,c=fijo::cos(w),s=fijo::sin(w);double x=1,y=0;
    for(U i=0;i<n;i++){
        const double e=(.4+.6*(y*y))*g/6;for(int h=0;h<2;h++)f[2*size_t(i)+h]=f[2*size_t(i)+h]*e+r.normal()*(g/200);
        const double z=x*c-y*s;y=y*c+x*s;x=z;
    }
    if(repetir && n>700000){const size_t p=n/3;for(size_t i=0;i<p/2*2;i++)f[4*p+i]=f[p/7*2+i]*.8+r.normal()*(g/2000);}
    return f;
}
struct Receta{std::string nombre;int bits;std::function<Onda(Azar&)> f;U hz=44100;};
inline std::vector<Receta> recetas(){
    using std::nearbyint;using std::trunc;std::vector<Receta> v;
    const U m=1500000;auto cada=[](Onda x,auto f){for(auto& t:x)t=f(t);return x;};
    const U hz[]={8000,11025,16000,22050,32000,44100,48000,88200,96000,176400,192000,352800,384000};
    // Bordes de ventana (71, 145), de bloque (N = 4096) y de grupo (G = 262144).
    int k=0;for(U n:{1u,2u,3u,71u,145u,300u,4095u,4096u,4097u,8192u,32767u,65536u,262143u,262144u,262145u,266241u,524288u,700001u})for(int b:{16,24})
        v.push_back({"largo"+std::to_string(n)+"_"+std::to_string(b),b,[=](Azar& r){return musica(n,b==16?9000:1800000,r);},hz[k++%13]});
    auto t=[&](const char* n,int b,std::function<Onda(Azar&)> f,U h=44100){v.push_back({n,b,std::move(f),h});};
    for(U h:{8000u,384000u})for(int b:{16,24})t(("tasa"+std::to_string(h)+"_"+std::to_string(b)).c_str(),b,[=](Azar& r){return musica(900000,b==16?9000:1800000,r);},h);
    t("silencio16",16,[=](Azar&){return Onda(2*m);});t("silencio24",24,[=](Azar&){return Onda(2*m);});
    t("casi_silencio16",16,[=](Azar& r){Onda x(600000);for(int i=0;i<40;i++)x[r.menor(600000)]=r.menor(2)?1:-1;return x;});
    t("ruido16",16,[=](Azar& r){Onda x(2*m);for(auto& t:x)t=double(I(r.menor(65536)))-32768;return x;});
    t("ruido24",24,[=](Azar& r){Onda x(2*m);for(auto& t:x)t=double(I(r.menor(16777216)))-8388608;return x;});
    for(int b:{16,24}){
        const double p=b==16?32768:8388608;const std::string s=std::to_string(b);
        t(("topes"+s).c_str(),b,[=](Azar& r){Onda x(700000);for(auto& t:x)t=r.menor(2)?p-1:-p;return x;});
        t(("alterna"+s).c_str(),b,[=](Azar&){Onda x(600000);for(size_t i=0;i<x.size();i++)x[i]=((i/2)^(i&1))&1?p-1:-p;return x;});
        t(("continua"+s).c_str(),b,[=](Azar&){Onda x(600000);for(size_t i=0;i<x.size();i++)x[i]=i&1?p-1:-p;return x;});
        t(("saturada"+s).c_str(),b,[=](Azar& r){return musica(m,p*4,r);});
        t(("tono"+s).c_str(),b,[=](Azar& r){Onda x(800000);const double w=.0626,c=fijo::cos(w),q=fijo::sin(w);double a=1,y=0;(void)r;for(size_t i=0;i<x.size();i+=2){x[i]=y*p*.9;x[i+1]=a*p*.9;const double z=a*c-y*q;y=y*c+a*q;a=z;}return x;});
        t(("mono"+s).c_str(),b,[=](Azar& r){auto x=musica(400000,p*.3,r);for(size_t i=0;i<x.size();i+=2)x[i+1]=nearbyint(x[i]);return x;});
        t(("contrafase"+s).c_str(),b,[=](Azar& r){auto x=musica(400000,p*.3,r);for(size_t i=0;i<x.size();i+=2)x[i+1]=-nearbyint(x[i]);return x;});
        t(("un_canal"+s).c_str(),b,[=](Azar& r){auto x=musica(400000,p*.3,r);for(size_t i=0;i<x.size();i+=2)x[i]=0;return x;});
        t(("impulsos"+s).c_str(),b,[=](Azar& r){Onda x(600000);for(int i=0;i<300;i++)x[r.menor(600000)]=r.menor(2)?p-1:-p;return x;});
        t(("bucle"+s).c_str(),b,[=](Azar& r){auto w=musica(200000,p*.27,r);Onda x;for(int i=0;i<9;i++)x.insert(x.end(),w.begin(),w.end());return x;});
        // El mismo pasaje vuelve con otros volúmenes y desplazado.
        t(("volumenes"+s).c_str(),b,[=](Azar& r){auto w=musica(220001,p*.27,r);Onda x;for(double g:{1.,.5,.83,.31,1.,-.7}){x.insert(x.end(),2*(r.menor(9000)+1),0);for(double t:w)x.push_back(nearbyint(t)*g);}return x;});
    }
    // Una escala fija antes de redondear.
    t("rejilla16",16,[=](Azar& r){return cada(musica(m,9000,r),[](double t){return trunc(nearbyint(t/1.7)*1.7);});});
    t("pares16",16,[=](Azar& r){return cada(musica(m,9000,r),[](double t){return nearbyint(t/2)*2;});});
    t("tercios16",16,[=](Azar& r){return cada(musica(m,9000,r),[](double t){return nearbyint(t/3)*3;});});
    t("ganancia24",24,[=](Azar& r){return cada(musica(m,9000,r),[](double t){return nearbyint(nearbyint(t/1.3)*331.7);});});
    t("fina24",24,[=](Azar& r){return cada(musica(m,30000,r),[](double t){return nearbyint(nearbyint(t)*2.37);});});
    t("dieciseis_en_24",24,[=](Azar& r){return cada(musica(m,9000,r),[](double t){return nearbyint(t)*256;});});
    // Dos ganancias sucesivas con una corrección de continua: el mapa afín.
    const float a[3][3]={{3.7f,.93f,1.9f},{1.6f,.8f,2.6f},{9.3f,.97f,1.21f}};
    for(int i=0;i<3;i++){const float g=a[i][0],h=a[i][1],q=a[i][2];t(("afin"+std::to_string(i)).c_str(),24,[=](Azar& r){return cada(musica(m,20000,r),[=](double t){
        const float u=float(nearbyint(t)+.3);return double(trunc(float(trunc(float(trunc(u*g))*h))*q));});});}
    // Niveles ralos sin rejilla: alfabetos y el mapa por bloques.
    auto ralo=[](Azar& r,int tope,int cantidad){std::vector<I> n;for(int i=0;i<cantidad;i++)n.push_back(I(r.menor(2*D(tope)))-tope);std::sort(n.begin(),n.end());n.erase(std::unique(n.begin(),n.end()),n.end());return n;};
    auto llevar=[](const std::vector<I>& n,double t){return double(n[std::min(size_t(std::lower_bound(n.begin(),n.end(),I(std::clamp(t,-1e9,1e9)))-n.begin()),n.size()-1)]);};
    t("alfabeto24",24,[=](Azar& r){auto n=ralo(r,400000,90000);return cada(musica(m,20000,r),[&](double t){return llevar(n,t*9);});});
    t("alfabeto24_desvios",24,[=](Azar& r){auto n=ralo(r,400000,90000);return cada(musica(m,20000,r),[&](double t){return llevar(n,t*9)+(r.menor(10000)?0:1);});});
    t("alfabeto24_parcial",24,[=](Azar& r){auto n=ralo(r,60000,24000);auto x=musica(m,20000,r);for(size_t i=0;i<x.size();i++)x[i]=i<m?nearbyint(x[i]*2):llevar(n,x[i]*2);return x;});
    t("alfabeto16",16,[=](Azar& r){auto n=ralo(r,15000,7000);return cada(musica(m,20000,r),[&](double t){return llevar(n,t/3);});});
    t("bloques24",24,[=](Azar& r){
        auto n=ralo(r,90000,30000);auto x=musica(3*m,20000,r);
        for(size_t i=0;i<x.size();i++)x[i]=i<m?(r.menor(25)?double(I(r.menor(16000000)))-8000000:double(I(r.menor(4096)))-2048):llevar(n,x[i]*1.5);
        return x;});
    return v;
}
inline Senal armar(const Receta& r){
    D k=14695981039346656037ull;for(char c:r.nombre)k=(k^B(c))*1099511628211ull;
    Azar z(k);const Onda f=r.f(z);Senal s;s.nombre=r.nombre;s.hz=r.hz;s.bits=r.bits;s.x.reserve(f.size());
    const double p=double(1<<(r.bits-1));for(double t:f)s.x.push_back(I(std::nearbyint(std::clamp(t,-p,p-1))));
    return s;
}
}
