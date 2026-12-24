// Sonda de la estructura tonal de un bloque de dos canales ya separados
// en octavas. Sólo el escritor necesita evaluar los productos.
#pragma once
#include <array>
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
namespace petal::ruta::silbo::sensor {
using Nota=std::array<float,29>;
inline Nota observar(const std::int32_t* x,int n,int banda,int bits){
#if defined(__clang__)
#endif
    Nota v{};
    v[0]=float(banda);
    v[1]=float(bits);
    if(n<64)return v;
    constexpr int lag[]={1,2,3,4,8,16,32};
    float a=0,b=0,c=0,d=0;
    float t[2][7]{};
    float f[2]{},g[2]{};
    float l=0,r=0;
    for(int j=0;j<8;j++){
        int pos=32+int((n-48)*(2*j+1)/16);
        const auto* p=x+2*pos;
        float aa=0,bb=0;
        for(int i=0;i<16;i++){
            float u=float(p[2*i]),w=float(p[2*i+1]);
            aa+=u*u;bb+=w*w;c+=u*w;
            l+=float(p[2*i-2])*w;
            r+=float(p[2*i-1])*u;
        }
        a+=aa;b+=bb;d=std::max(d,aa+bb);
        for(int h=0;h<7;h++){
            float m=0,q=0;
            auto y=p-2*lag[h];
            for(int i=0;i<16;i++){
                m+=float(p[2*i])*float(y[2*i]);
                q+=float(p[2*i+1])*float(y[2*i+1]);
            }
            t[0][h]+=m;t[1][h]+=q;
        }
        for(int k=0;k<2;k++){
            float m=0,q=0;
            auto y=p+k;
            for(int i=0;i<16;i++){
                float u=y[2*i],w=y[2*i-2],j2=y[2*i-4];
                float d1=u-w,d2=d1-(w-j2);
                m+=d1*d1;q+=d2*d2;
            }
            f[k]+=m;g[k]+=q;
        }
    }
    float inv[2]={1.f/(a+1.f),1.f/(b+1.f)};
    float comun=std::sqrt(inv[0]*inv[1]);
    v[2]=fijo::log2(1.f+a);v[3]=fijo::log2(1.f+b);
    v[4]=std::abs(c*comun);
    v[5]=d/(a+b+1.f);
    v[6]=std::abs(l*comun);
    v[7]=std::abs(r*comun);
    v[8]=v[2]-v[3];
    for(int k=0;k<2;k++){
        int off=9+10*k;
        for(int h=0;h<7;h++)v[off+h]=t[k][h]*inv[k];
        v[off+7]=f[k]*inv[k];
        v[off+8]=g[k]/(f[k]+1.f);
        v[off+9]=std::abs(v[off+1]-v[off]*v[off]);
    }
    return v;
}
}
