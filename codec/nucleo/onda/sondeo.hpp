// Estimaciones de autocovarianza para el escritor. Se transmiten los
// coeficientes enteros, de modo que la lectura no depende de estas cuentas.
#pragma once
namespace onda::sondeo {
template<int step>
inline void moments(const float* z,int n,int m,double* r){
#if defined(__clang__)
#endif
    int inicio=0;
#ifdef IGUAL_CON_NEON
    if constexpr(step==4)for(;inicio+8<=m && !(n&7);inicio+=8){
        float32x4_t v[8],w[8];
        #pragma clang loop unroll(full)
        for(int k=0;k<8;k++)v[k]=w[k]=vdupq_n_f32(0);
        const float* p=z-inicio;
        for(int i=0;i<n;i+=8){
            auto y0=vld1q_f32(z+i),y1=vld1q_f32(z+i+4);
            #pragma clang loop unroll(full)
            for(int k=0;k<8;k++){v[k]=vfmaq_f32(v[k],y0,vld1q_f32(p+i-k));w[k]=vfmaq_f32(w[k],y1,vld1q_f32(p+i-k+4));}
        }
        for(int k=0;k<8;k++)r[inicio+k]=double(vaddvq_f32(vaddq_f32(v[k],w[k])));
    }
#endif
    for(int j=inicio;j<m;j+=4){
        float a=0,b=0,c=0,d=0;
        int i=0;
#ifdef IGUAL_CON_NEON
        auto v0=vdupq_n_f32(0),v1=v0,v2=v0,v3=v0;
        for(;i+step<=n;i+=step){
            auto y=vld1q_f32(z+i);
            v0=vfmaq_f32(v0,y,vld1q_f32(z+i-j));
            v1=vfmaq_f32(v1,y,vld1q_f32(z+i-j-1));
            v2=vfmaq_f32(v2,y,vld1q_f32(z+i-j-2));
            v3=vfmaq_f32(v3,y,vld1q_f32(z+i-j-3));
        }
        a=vaddvq_f32(v0);b=vaddvq_f32(v1);
        c=vaddvq_f32(v2);d=vaddvq_f32(v3);
#endif
        for(;i<n;i++){
            float y=z[i];
            a+=y*z[i-j];b+=y*z[i-j-1];c+=y*z[i-j-2];d+=y*z[i-j-3];
        }
        r[j]=double(a)*(step/4);r[j+1]=double(b)*(step/4);
        r[j+2]=double(c)*(step/4);r[j+3]=double(d)*(step/4);
    }
    float a=0;
    for(int i=0;i<n;i++)a+=z[i]*z[i-m];
    r[m]=a;
}
inline void measure(const I* x,int n,int m,double* z,double* r,int mode){
#if defined(__clang__)
#endif
    alignas(64) float tmp[N+K];
    auto y=tmp+K;
    for(int i=-m;i<n;i++)y[i]=float(x[i]);
    if(mode>=3){
        constexpr int span=128;
        float gain[N/span+2];
        int blocks=0;
        for(int i=0;i<n;i+=span){
            int length=std::min(n-i,span);
            float energy=length*.25f;
            for(int j=i;j<i+length;j++){
                float v=y[j];
                float d=mode==3?v:mode==4?v-y[j-1]:v-2*y[j-1]+y[j-2];
                energy+=d*d+.001f*v*v;
            }
            float g=std::sqrt(length/energy);
            gain[++blocks]=128.f*(mode==6?std::sqrt(g):g);
        }
        gain[0]=gain[1];gain[blocks+1]=gain[blocks];
        for(int i=-m;i<0;i++)y[i]*=gain[1];
        for(int u=-span/2,j=0;u<n;u+=span,j++){
            float g=gain[j],d=(gain[j+1]-g)/span;
            for(int i=std::max(0,u);i<std::min(n,u+span);i++)y[i]*=g+(i-u)*d;
        }
    }
    for(int j=0;j<m;j++){z[-j-1]=y[-j-1];z[n-1-j]=y[n-1-j];}
    if(mode==2)moments<8>(y,n,m,r);
    else moments<4>(y,n,m,r);
}
}
