// PETAL Red. Observaciones del PCM intercalado después del mapa de Onda.
// Ventanas espaciadas y acotadas. No se evalúa ningún candidato del códec.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace petal::rasgos {
constexpr int F=512, W=2048, D=48;
using Fila=std::array<float,D>;

// FFT para las magnitudes de un solo canal. Las constantes son de solo
// lectura y se comparten entre los trabajadores.
struct Base {
    float re[F/2],im[F/2],hann[F],notas[34];
    int orden[F];
    Base(){
        constexpr double dospi=6.283185307179586;
        for(int i=0;i<F;++i){
            int j=0;
            for(int m=1;m<F;m*=2)j=2*j+int((i&m)!=0);
            orden[i]=j;
            hann[i]=float(.5-.5*fijo::cos(i*dospi/(F-1)));
            if(i<F/2){
                re[i]=float(fijo::cos(i*dospi/F));
                im[i]=float(-fijo::sin(i*dospi/F));
            }
        }
        for(int i=0;i<34;++i)notas[i]=440.f*fijo::exp2((i+26-69)/12.f);
    }
    void magnitud(const float* x,float* out)const{
        alignas(64) float a[F],b[F]{};
        for(int i=0;i<F;++i)a[orden[i]]=x[i]*hann[i];
        for(int k=1;k<F;k*=2){
            for(int i=0;i<F;i+=2*k)for(int j=0;j<k;++j){
                int u=i+j,v=u+k,p=j*(F/2/k);
                float z=a[v]*re[p]-b[v]*im[p],t=b[v]*re[p]+a[v]*im[p];
                a[v]=a[u]-z;b[v]=b[u]-t;a[u]+=z;b[u]+=t;
            }
        }
        for(int i=0;i<=F/2;++i)out[i]=std::sqrt(a[i]*a[i]+b[i]*b[i]);
    }
};

inline float db(float n,float d){return fijo::log2((n+1.f)/(d+1.f));}
inline float rho(float a,float b,float c){return float(c/std::sqrt(1.+double(a)*b));}

inline void tono(const Base& base,const float* x,int hz,float* y){
    float z[F],m[F/2+1];
    for(int j=0;j<F;++j)z[j]=.25f*(x[4*j]+x[4*j+1]+x[4*j+2]+x[4*j+3]);
    base.magnitud(z,m);
    m[0]=0;
    float escala=4.f*F/hz;
    auto indice=[&](float f){return std::min(F/2,int(f*escala+.5f));};
    int lo=indice(260),hi=indice(1150),fin=indice(2400);
    float bajo=0,medio=0,alto=0;
    for(int j=1;j<=fin;++j){
        float e=m[j]*m[j];
        if(j<=lo)bajo+=e;
        else if(j<=hi)medio+=e;
        else alto+=e;
    }
    float total=bajo+medio+alto;
    y[0]=db(bajo,total);
    y[1]=db(medio,total);
    y[2]=db(alto,total);
    float mejor=0,raiz=0;
    for(float f:base.notas){
        float s=0,w=0;
        for(int h=1;h<=24 && f*(h+.5f)<=1140.f;++h){
            float c=m[indice(f*h)];
            float l=m[indice(f*(h-.5f))],r=m[indice(f*(h+.5f))];
            s+=(c-.5f*(l+r))/std::sqrt(float(h));w+=1.f/h;
        }
        s/=std::sqrt(w);
        if(s>mejor){raiz=f;mejor=s;}
    }
    y[3]=raiz*.01f;
    y[4]=mejor/std::sqrt(bajo+medio+1.f);
    float suma=0,alternos=0,pares=0;
    if(raiz>0){
        for(int h=2;h<=64;++h){
            if(raiz*(h-.45f)<1240 || raiz*(h+.45f)>2360)continue;
            float xh=m[indice(h*raiz)];
            suma+=xh;
            alternos+=m[indice((h+.37f)*raiz)];
            if(h%2==0)pares+=xh;
        }
    }
    y[5]=suma/std::sqrt(alto+1.f);
    y[6]=db(suma,alternos);
    y[7]=db(pares,suma);
}

inline void espectro(const Base& base,const float* x,float* y){
    float m[F/2+1];
    base.magnitud(x+(W-F)/2,m);
    float total=0,bandas[8]{},pico=0,media=0,entrelazado=0;
    for(int i=1;i<=F/2;++i){
        float v=m[i],e=v*v;
        bandas[(i-1)/(F/16)]+=e;
        total+=e;
        pico=std::max(pico,v);media+=v;
        if(i>1)entrelazado+=std::abs(v-m[i-1]);
    }
    for(int j=0;j<8;j++)y[j]=db(bandas[j],total);
    y[8]=db(bandas[4]+bandas[5]+bandas[6]+bandas[7],total);
    y[9]=pico/std::sqrt(total+1.f);
    y[10]=media/std::sqrt((F/2)*total+1.f);
    y[11]=entrelazado/(media+1.f);
    float ac=0;
    for(int j=F/2;total>0 && j>0;--j){
        ac+=m[j]*m[j];
        if(ac>=.001f*total){
            y[12]=float(j)/(F/2);
            break;
        }
    }
}

inline Fila ventana(const int32_t* pcm,int n,int hz,bool musical){
    static const Base base;
    Fila f{};
    alignas(64) float l[W]{},r[W]{};
    float a=0,b=0,c=0,d=0,abs=0,pico=0,ceros=0;
    for(int j=0;j<n;++j){
        float u=float(pcm[2*j]),v=float(pcm[2*j+1]);
        l[j]=u;r[j]=v;
        a+=u*u;b+=v*v;c+=u*v;d+=(u-v)*(u-v);abs+=std::abs(u)+std::abs(v);
        pico=std::max(pico,std::max(std::abs(u),std::abs(v)));
        ceros+=float(pcm[2*j]==0 && pcm[2*j+1]==0);
    }
    float nivel=(a+b)/(2*n);
    f[0]=.5f*db(nivel,0);f[1]=ceros/n;
    f[2]=db(pico,std::sqrt(nivel));
    f[3]=abs/(2*n*std::sqrt(nivel+1.f));
    f[4]=std::abs(db(a,b));f[5]=rho(a,b,c);
    f[6]=db(d,a+b);
    float a1=0,b1=0,c1=0,a4=0,b4=0,c4=0,d2=0;
    float ad=0,bd=0,cd=0,suave=0,bruto=0;
    for(int j=4;j<n;++j){
        float u=l[j]-l[j-1],v=r[j]-r[j-1];
        a1+=u*u;b1+=v*v;c1+=u*v;
        float g=u-l[j-1]+l[j-2],h=v-r[j-1]+r[j-2];
        d2+=g*g+h*h;
        float s=l[j]-4*(l[j-1]+l[j-3])+6*l[j-2]+l[j-4];
        float t=r[j]-4*(r[j-1]+r[j-3])+6*r[j-2]+r[j-4];
        a4+=s*s;b4+=t*t;c4+=s*t;
        ad+=std::abs(s)+std::abs(t);bd+=std::abs(g)+std::abs(h);
        cd+=std::abs(u)+std::abs(v);
        float u4=l[j]-l[j-4],v4=r[j]-r[j-4];
        suave+=u4*u4+v4*v4;
        bruto+=float((l[j]<0)!=(l[j-1]<0))+float((r[j]<0)!=(r[j-1]<0));
    }
    f[7]=db(a1+b1,a+b);
    f[8]=db(d2,a1+b1);f[9]=db(a4+b4,d2);
    f[10]=rho(a1,b1,c1);f[11]=rho(a4,b4,c4);
    f[12]=db(ad,bd);f[13]=db(bd,cd);
    f[14]=db(suave,a+b);f[15]=bruto/(2*n);
    float* x=a>=b?l:r;
    espectro(base,x,f.data()+16);
    if(musical)tono(base,x,hz,f.data()+40);
    return f;
}

inline Fila observar(const int32_t* x,int n,int hz,bool musical=true){
    Fila salida{};
    if(!x || n<=0 || hz<=0)return salida;
    int pasos=std::min(4,(n+W-1)/W),tam=std::min(n,W);
    constexpr int ejes[9]={0,3,5,6,7,9,11,24,28};
    float cuadrados[9]={};
    for(int j=0;j<pasos;++j){
        int inicio=(n-tam)*(2*j+1)/(2*pasos);
        auto f=ventana(x+2*inicio,tam,hz,musical);
        for(int h=0;h<D;++h)salida[h]+=f[h]/pasos;
        for(int h=0;h<9;++h)cuadrados[h]+=f[ejes[h]]*f[ejes[h]]/pasos;
    }
    for(int h=0;h<9;++h){
        float u=salida[ejes[h]];
        salida[29+h]=std::sqrt(std::max(0.f,cuadrados[h]-u*u));
    }
    salida[38]=fijo::log2(float(hz)/48000.f);
    salida[39]=fijo::log2(float(n)/262144.f);
    return salida;
}
} // namespace petal::rasgos
