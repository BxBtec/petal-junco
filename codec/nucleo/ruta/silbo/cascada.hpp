// En un tramo de 4J muestras se conocen desde el comienzo todas las
// contribuciones con demora de 4J o más. Se las acumula por adelantado.
#pragma once
#include "triangulo.hpp"
namespace petal::ruta::silbo::lectura {
template<int R,int J,int S,bool Matriz>
PORTATIL_FUERA void cascada(I* __restrict a,I* __restrict b,const I* __restrict r,
                              const I* __restrict t,int n,const I* __restrict u,const I* __restrict v){
    constexpr D sesgo=1u<<(Q-1);
    int i=0;
#ifdef __aarch64__
    I a0=a[-1],a1=a[-2],a2=a[-3],a3=a[-4];
    I b0=b[-1],b1=b[-2],b2=b[-3],b3=b[-4];
    for(;i+4*J<=n;i+=4*J){
        int64x2_t p0[J][S]{},p1[J][S]{},q0[J][S]{},q1[J][S]{};
        auto base=[&](const I* z){return vorrq_s64(vdupq_n_s64(sesgo),vshll_n_s32(vld1_s32(z),Q));};
        #pragma clang loop unroll(full)
        for(int h=0;h<J;h++){
            p0[h][0]=base(r+i+4*h);p1[h][0]=base(r+i+4*h+2);
            q0[h][0]=base(t+i+4*h);q1[h][0]=base(t+i+4*h+2);
        }
        #pragma clang loop unroll(full)
        for(int j=R-1;j>=4*J;j--){
            #pragma clang loop unroll(full)
            for(int h=0;h<J;h++){
                auto x=vld1q_s32(a+i+4*h-j-1),y=vld1q_s32(b+i+4*h-j-1);
                p0[h][j%S]=vmlal_n_s32(p0[h][j%S],vget_low_s32(x),u[j]);
                p1[h][j%S]=vmlal_high_n_s32(p1[h][j%S],x,u[j]);
                q0[h][j%S]=vmlal_n_s32(q0[h][j%S],vget_low_s32(y),v[j]);
                q1[h][j%S]=vmlal_high_n_s32(q1[h][j%S],y,v[j]);
            }
        }
        #pragma clang loop unroll(full)
        for(int h=0;h<J;h++){
            auto x0=p0[h][0],x1=p1[h][0],y0=q0[h][0],y1=q1[h][0];
            for(int k=1;k<S;k++){
                x0=vaddq_s64(x0,p0[h][k]);x1=vaddq_s64(x1,p1[h][k]);
                y0=vaddq_s64(y0,q0[h][k]);y1=vaddq_s64(y1,q1[h][k]);
            }
            int pos=i+h*4;
            #pragma clang loop unroll(full)
            for(int j=std::min(R,4*J)-1;j>=(Matriz?3:4);j--){
                auto x=vld1q_s32(a+pos-j-1),y=vld1q_s32(b+pos-j-1);
                x0=vmlal_n_s32(x0,vget_low_s32(x),u[j]);
                x1=vmlal_high_n_s32(x1,x,u[j]);
                y0=vmlal_n_s32(y0,vget_low_s32(y),v[j]);
                y1=vmlal_high_n_s32(y1,y,v[j]);
            }
            if constexpr(Matriz){
                auto x=vld1q_s32(a+pos-4),y=vld1q_s32(b+pos-4);
                auto xx=vextq_s32(x,vdupq_n_s32(0),1),yy=vextq_s32(y,vdupq_n_s32(0),1);
                x0=vmlal_n_s32(x0,vget_low_s32(xx),u[2]);x1=vmlal_high_n_s32(x1,xx,u[2]);
                y0=vmlal_n_s32(y0,vget_low_s32(yy),v[2]);y1=vmlal_high_n_s32(y1,yy,v[2]);
                x0=vmlal_high_n_s32(x0,x,u[1]);y0=vmlal_high_n_s32(y0,y,v[1]);
            }
            L x[4],y[4];
            vst1q_s64(x,x0);vst1q_s64(x+2,x1);
            vst1q_s64(y,y0);vst1q_s64(y+2,y1);
            #pragma clang loop unroll(full)
            for(int j=0;j<4;j++){
                D p=x[j],q=y[j];
                if(!Matriz){p+=L(u[3])*a3;q+=L(v[3])*b3;}
                if(!Matriz || j>=3){p+=L(u[2])*a2;q+=L(v[2])*b2;}
                if(!Matriz || j>=2){p+=L(u[1])*a1;q+=L(v[1])*b1;}
                p+=L(u[0])*a0;q+=L(v[0])*b0;
                a3=a2;a2=a1;a1=a0;a[pos+j]=a0=I(p>>Q);
                b3=b2;b2=b1;b1=b0;b[pos+j]=b0=I(q>>Q);
            }
        }
    }
#endif
    for(;i<n;i++){
        D p=sesgo,q=sesgo;
        for(int j=R-1;j>=0;j--){p+=L(u[j])*a[i-j-1];q+=L(v[j])*b[i-j-1];}
        a[i]=I(U(r[i])+U(p>>Q));b[i]=I(U(t[i])+U(q>>Q));
    }
}
}
