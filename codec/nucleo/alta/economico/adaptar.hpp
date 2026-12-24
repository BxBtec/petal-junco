// PETAL Alta. Prueba de predicción causal entera sobre innovaciones de Onda.
#pragma once
#include <algorithm>
#include <bit>
#include <cstdint>

namespace petal::economico {
using I=int32_t;
using U=uint32_t;
using L=int64_t;
using D=uint64_t;
constexpr I Q=4096;
// Sólo se limita la escala de los acumuladores. Las muestras se conservan completas.
inline I escala(I x){return std::clamp(x,-(1<<22),1<<22);}
template<bool Inversa> inline I sumar(I x,L p){
    U r=U((p+Q/2)>>12);
    if constexpr(Inversa)return I(U(x)+r);
    return I(U(x)-r);
}
template<bool Inversa>
inline void resta(const I* __restrict a,I* __restrict b,int n,I q){
    for(int k=0;k<n;k++) b[k]=sumar<Inversa>(b[k],L(q)*a[k]);
}
// Cubre la dirección de mayor a menor energía. Las muestras del tramo actual
// nunca participan en la elección del coeficiente que les corresponde.
template<bool Inversa,int W,int F,int G>
inline void cruce(I* a,I* b,int n){
    static_assert(W<=256&&F<=5);
    L xx=0,xy=0,yy=0;
    I q=0;
    bool rev=false;
    for(int i=0;i<n;i+=W){
        int m=std::min(W,n-i);
        auto ajustar=[&](){
            if(q){
                if(rev)resta<Inversa>(b+i,a+i,m,q);
                else resta<Inversa>(a+i,b+i,m,q);
            }
        };
        if constexpr(Inversa)ajustar();
        L u=0,v=0,w=0;
        for(int j=i;j<i+m;j++){
            I x=escala(a[j]),y=escala(b[j]);
            u+=L(x)*x;v+=L(y)*y;w+=L(x)*y;
        }
        if constexpr(!Inversa)ajustar();
        xx+=u-(xx>>F);yy+=v-(yy>>F);xy+=w-(xy>>F);
        rev=xx<yy;
        int d=std::max(0,int(std::bit_width(D(xx|yy)))-24);
        L A=std::max(xx,yy)>>d, B=std::min(xx,yy)>>d,C=xy>>d;
        q=0;
        if(B && C*C*G>A*B)
            q=I(C*Q/A-B*Q/(G*C));
    }
}
template<int K,int G>
inline void ajustar(L xx,L x1,L x2,I& q1,I& q2){
    int d=std::max(0,int(std::bit_width(D(xx)))-22);
    L A=xx>>d,B=std::clamp(x1>>d,-A,A),C=std::clamp(x2>>d,-A,A);
    q1=q2=0;
    if(!A)return;
    if constexpr(K==2){
        L den=A*A-B*B,num=C*A-B*B;
        if(den>A*A/32){
            int c=std::clamp<int>(int(num*Q/den),-Q+1,Q-1);
            if(L(c)*c*G>Q*Q)q2=c-Q*Q/(G*c);
        }
    }
    if(B*B*G>A*A)q1=I(B*(Q-q2)/A-A*Q/(G*B));
}
// Regresión temporal de uno o dos pasos con actualización por tramos.
// Codificación e inversión usan los residuos originales de los tramos pasados.
template<bool Inversa,int K,int W,int F,int G>
inline void ar(I* a,int n){
    static_assert(W<=256&&F<=5&&K>=1&&K<=2);
    L xx=0,x1=0,x2=0;
    I q1=0,q2=0,u=0,v=0;
    for(int i=0;i<n;i+=W){
        int m=std::min(W,n-i);
        L s=0,t=0,r=0;
        I p=u,pp=v;
        if constexpr(Inversa){
            if(q1||q2){
                for(int j=i;j<i+m;j++){
                    I x=sumar<true>(a[j],L(q1)*p+L(q2)*pp);pp=p;p=x;a[j]=x;
                }
            }
        }
        // El primer par empalma con el tramo anterior. La medición interior
        // usa únicamente lecturas y admite vectorización.
        auto medir=[&](I x,I h,I g){
            I y=escala(x);s+=L(y)*y;t+=L(y)*escala(h);
            if constexpr(K==2)r+=L(y)*escala(g);
        };
        medir(a[i],u,v);
        if(m>1)medir(a[i+1],a[i],u);
        for(int j=i+2;j<i+m;j++)medir(a[j],a[j-1],a[j-2]);
        I nu=a[i+m-1],nv=m==1?u:a[i+m-2];
        if constexpr(!Inversa){
            if(q1||q2){
                for(int j=i+m-1;j>=i+2;j--)
                    a[j]=sumar<false>(a[j],L(q1)*a[j-1]+L(q2)*a[j-2]);
                if(m>1)a[i+1]=sumar<false>(a[i+1],L(q1)*a[i]+L(q2)*u);
                a[i]=sumar<false>(a[i],L(q1)*u+L(q2)*v);
            }
        }
        u=nu;v=nv;
        xx+=s-(xx>>F);x1+=t-(x1>>F);x2+=r-(x2>>F);
        ajustar<K,G>(xx,x1,x2,q1,q2);
    }
}
template<bool Inv,int M>
void bloque(I* a,I* b,int n){
    if constexpr(M==1)cruce<Inv,32,2,128>(a,b,n);
    if constexpr(M==2)cruce<Inv,64,2,64>(a,b,n);
    auto propio=[&](I* p){
        if constexpr(M==3) ar<Inv,1,32,2,128>(p,n);
        if constexpr(M==4||M==5) ar<Inv,2,32,2,128>(p,n);
        if constexpr(M==6) ar<Inv,2,16,2,64>(p,n);
    };
    if constexpr(Inv && M==5)cruce<Inv,32,2,128>(a,b,n);
    propio(a);propio(b);
    if constexpr(!Inv && M==5)cruce<Inv,32,2,128>(a,b,n);
}
template<bool Inv,int M>
void grupo(I* x,int n){
    for(int i=0;i<n;i+=4096){
        int m=std::min(n-i,4096);
        bloque<Inv,M>(x+2*i,x+2*i+m,m);
    }
}
} // namespace petal::economico
