// Una sonda de 32 muestras por bloque estéreo. La primera pareja de LPC
// se reconstruye sin predicción adaptativa, así que está disponible sin
// modificar la tarea del lector.
#pragma once
#include "../../alta/economico/selectivo.hpp"
#include <array>
#include <cmath>
namespace petal::ruta::silbo::causal {
using I=std::int32_t;
using U=std::uint32_t;
using Datos=std::array<float,32>;
template<bool Dos>
inline Datos observar(const I* x,int n,int bits){
#if defined(__clang__)
#endif
    int m=n<8192?0:std::min(n,((n+1)/2+2047)&~4095);
    Datos v{};
    v[0]=float(n);v[1]=float(bits);
    for(int alto=0;alto<2;alto++){
        int fin=alto?n:m;
        float* d=v.data()+2+15*alto;
        int tramos=0,activos=0,piezas=0;
        for(int u=alto?m:0;u<fin;u+=3*4096){
            int limite=std::min(fin,u+3*4096),k=0;
            U c=0;
            for(int j=u;j<limite;j+=4096){
                int h=std::min(4096,limite-j);
                if(h<32)continue;
                c+=petal::economico::concentracion(x+2*j)+petal::economico::concentracion(x+2*j+h);
                ++k;
                for(int q=0;q<(Dos?2:1);q++){
                    int inicio=q?(h-32)/2:0;
                    const I* a=x+2*j+inicio;
                    const I* b=a+h;
                    float xx=1,yy=1,xy=0,x1=0,y1=0,x2=0,y2=0,s=0;
                    for(int i=2;i<32;i++){
                        float r=a[i],t=b[i];
                        xx+=r*r;yy+=t*t;xy+=r*t;
                        x1+=r*a[i-1];y1+=t*b[i-1];x2+=r*a[i-2];y2+=t*b[i-2];
                        s+=std::abs(r)+std::abs(t);
                    }
                    float ix=1.f/xx,iy=1.f/yy;
                    float corr=std::clamp(xy*std::sqrt(ix*iy),-1.f,1.f);
                    float f=std::clamp(x1*ix,-1.f,1.f),g=std::clamp(y1*iy,-1.f,1.f);
                    float p=std::clamp(x2*ix,-1.f,1.f),r=std::clamp(y2*iy,-1.f,1.f);
                    d[1]+=std::abs(corr);d[2]+=corr*corr;d[3]+=corr;
                    d[4]+=std::max(xx,yy)/(xx+yy);
                    d[5]+=f;d[6]+=g;d[7]+=p;d[8]+=r;
                    d[9]+=f*f+g*g;d[10]+=p*p+r*r;
                    d[11]+=s*s/(xx+yy);
                    d[12]+=float(xx<1.5f)+float(yy<1.5f);
                    d[13]+=float(std::bit_width(U(std::min(s,4.e9f))));
                    d[14]+=std::abs(f-g)+std::abs(p-r);
                    ++piezas;
                }
            }
            tramos+=k;
            if(c>=U(220*k))activos+=k;
        }
        if(tramos)d[0]=float(activos)/tramos;
        if(piezas)for(int j=1;j<15;j++)d[j]/=piezas;
    }
    return v;
}
}
