// Síntesis, cruce y salida en cada ruta. Todo es entero y da lo mismo en todas.
#pragma once
#include "comun.hpp"
namespace RUTA {
#if X86
DENTRO __m128i carga(const void*p){return _mm_loadu_si128((const __m128i*)p);}
DENTRO void deja(void*p,__m128i v){_mm_storeu_si128((__m128i*)p,v);}
#endif
// ---- filtro en 64 bits: y entra con el error y sale con la señal ----
template<int R> inline void larga(I*y,int n,const I*q){int i=0;
#if NEON
 I h0=y[-1],h1=y[-2],h2=y[-3],h3=y[-4];const int64x2_t bias=vdupq_n_s64(1<<(Q-1));
 for(;i+4<=n;i+=4){int64x2_t lo=bias,hi=bias,lo1=vdupq_n_s64(0),hi1=lo1;
  ABRIR for(int j=R-1;j>=4;--j){const int32x4_t v=vld1q_s32(y+i-1-j);auto&a=j&1?lo:lo1;auto&c=j&1?hi:hi1;a=vmlal_n_s32(a,vget_low_s32(v),q[j]);c=vmlal_high_n_s32(c,v,q[j]);}
  lo=vaddq_s64(lo,lo1);hi=vaddq_s64(hi,hi1);L b[4];vst1q_s64(b,lo);vst1q_s64(b+2,hi);
  ABRIR for(int t=0;t<4;t++){const L s=b[t]+L(q[3])*h3+L(q[2])*h2+L(q[1])*h1+L(q[0])*h0;h3=h2;h2=h1;h1=h0;y[i+t]=h0=I(U(y[i+t])+U(s>>Q));}}
#elif X86
 // Cada muestra vieja se reparte en las cuatro salidas. C[m]: los coeficientes que le tocan. Las que faltan se suman aparte.
 #ifdef __AVX2__
 alignas(32) I C[R][8];ABRIR for(int m=0;m<R;m++)for(int t=0;t<4;t++){C[m][2*t]=t+m<R?q[t+m]:0;C[m][2*t+1]=0;}
 const __m256i sesgo=_mm256_set1_epi64x(1<<(Q-1));
 for(;i+4<=n;i+=4){__m256i s=sesgo,s1=_mm256_setzero_si256();ABRIR for(int m=R-1;m>=0;m--){auto&z=m&1?s:s1;z=_mm256_add_epi64(z,_mm256_mul_epi32(_mm256_set1_epi32(y[i-1-m]),_mm256_load_si256((const __m256i*)C[m])));}
  s=_mm256_add_epi64(s,s1);const __m128i lo=_mm256_castsi256_si128(s),hi=_mm256_extracti128_si256(s,1);const L b0=_mm_cvtsi128_si64(lo),b1=_mm_extract_epi64(lo,1),b2=_mm_cvtsi128_si64(hi),b3=_mm_extract_epi64(hi,1);
 #else
 // SSE2 sólo multiplica sin signo: se corren muestra y coeficiente 2^31 y se descuenta después; las cuentas son módulo 2^64.
 alignas(16) U C[R][2][4];L K_[4];ABRIR for(int m=0;m<R;m++)for(int t=0;t<4;t++){C[m][t/2][2*(t&1)]=U(t+m<R?q[t+m]:0)
 #ifndef __SSE4_1__
  ^0x80000000u
 #endif
  ;C[m][t/2][2*(t&1)+1]=0;}
 #ifndef __SSE4_1__
 for(int t=0;t<4;t++){D c=0;for(int m=t;m<R;m++)c+=D(L(q[m]));K_[t]=L(D(1<<(Q-1))-(c<<31)-(D(R)<<62));}L suma=0;for(int m=0;m<R;m++)suma+=y[-1-m];
 const __m128i signo=_mm_set1_epi32(I(0x80000000u));const __m128i sa=carga(K_),sb=carga(K_+2);
 #else
 const __m128i sa=_mm_set1_epi64x(1<<(Q-1)),sb=sa;(void)K_;
 #endif
 for(;i+4<=n;i+=4){__m128i s=sa,z=sb;ABRIR for(int m=R-1;m>=0;m--){__m128i v=_mm_shuffle_epi32(_mm_cvtsi32_si128(y[i-1-m]),0x44);
 #ifdef __SSE4_1__
   s=_mm_add_epi64(s,_mm_mul_epi32(v,_mm_load_si128((const __m128i*)C[m][0])));z=_mm_add_epi64(z,_mm_mul_epi32(v,_mm_load_si128((const __m128i*)C[m][1])));}
  const L b0=_mm_cvtsi128_si64(s),b1=_mm_extract_epi64(s,1),b2=_mm_cvtsi128_si64(z),b3=_mm_extract_epi64(z,1);
 #else
   v=_mm_xor_si128(v,signo);s=_mm_add_epi64(s,_mm_mul_epu32(v,_mm_load_si128((const __m128i*)C[m][0])));z=_mm_add_epi64(z,_mm_mul_epu32(v,_mm_load_si128((const __m128i*)C[m][1])));}
  const D r=D(suma)<<31;const L b0=L(D(_mm_cvtsi128_si64(s))-r),b1=L(D(_mm_cvtsi128_si64(_mm_unpackhi_epi64(s,s)))-r),b2=L(D(_mm_cvtsi128_si64(z))-r),b3=L(D(_mm_cvtsi128_si64(_mm_unpackhi_epi64(z,z)))-r);
 #endif
 #endif
  const L x0=y[i]=I(U(y[i])+U(b0>>Q)),x1=y[i+1]=I(U(y[i+1])+U((b1+x0*q[0])>>Q)),x2=y[i+2]=I(U(y[i+2])+U((b2+x1*q[0]+x0*q[1])>>Q));const L x3=y[i+3]=I(U(y[i+3])+U((b3+x2*q[0]+x1*q[1]+x0*q[2])>>Q));(void)x3;
 #if !defined(__SSE4_1__)
  suma+=x0+x1+x2+x3-y[i-R]-y[i-R+1]-y[i-R+2]-y[i-R+3];
 #endif
 }
#else
 for(;i+4<=n;i+=4){D a=1<<(Q-1),b=a,c=a,d=a,a_=0,b_=0,c_=0,d_=0;
  ABRIR for(int m=R;m>=1;--m){const L v=y[i-m];(m&1?a:a_)+=D(v*q[m-1]);if(m<R)(m&1?b:b_)+=D(v*q[m]);if(m+1<R)(m&1?c:c_)+=D(v*q[m+1]);if(m+2<R)(m&1?d:d_)+=D(v*q[m+2]);}
  a+=a_;b+=b_;c+=c_;d+=d_;
  const L y0=y[i]=I(U(y[i])+U(L(a)>>Q));b+=D(y0*q[0]);c+=D(y0*q[1]);d+=D(y0*q[2]);
  const L y1=y[i+1]=I(U(y[i+1])+U(L(b)>>Q));c+=D(y1*q[0]);d+=D(y1*q[1]);
  const L y2=y[i+2]=I(U(y[i+2])+U(L(c)>>Q));d+=D(y2*q[0]);y[i+3]=I(U(y[i+3])+U(L(d)>>Q));}
#endif
 for(;i<n;i++){D s=1<<(Q-1);ABRIR for(int j=0;j<R;j++)s+=D(L(q[j])*y[i-j-1]);y[i]=I(U(y[i])+U(L(s)>>Q));}
}
// ---- filtro corto: la suma entra en 32 bits ----
template<int R> inline void corta(I*y,int n,const I*q,int qc){int i=0;
#if NEON
 const int32x4_t bias=vdupq_n_s32(1<<(qc-1));U h0=y[-1],h1=y[-2],h2=y[-3],h3=y[-4];
 for(;i+4<=n;i+=4){int32x4_t s=bias,s1=vdupq_n_s32(0);
  ABRIR for(int j=R-1;j>=4;--j){auto&w=j&1?s:s1;w=vmlaq_n_s32(w,vld1q_s32(y+i-1-j),q[j]);}
  s=vaddq_s32(s,s1);const D lo=vgetq_lane_u64(vreinterpretq_u64_s32(s),0),hi=vgetq_lane_u64(vreinterpretq_u64_s32(s),1);const U b[4]={U(lo),U(lo>>32),U(hi),U(hi>>32)};
  ABRIR for(int t=0;t<4;t++){const U v=b[t]+U(q[3])*h3+U(q[2])*h2+U(q[1])*h1+U(q[0])*h0;h3=h2;h2=h1;h1=h0;y[i+t]=h0=U(y[i+t])+U(I(v)>>qc);}}
#else
 // dos salidas por multiplicación de 64 bits; en x86 sólo se usa si las muestras no entran en 16 bits
 D p[R+2];for(int j=-1;j<=R;j++)p[j+1]=D(L(j<0?0:j<R?q[j]:0))+(D(L(j+1<R?q[j+1]:0))<<32);
 const U bi=1u<<(qc-1);const D bb=D(bi)|D(bi)<<32;
 for(;i+4<=n;i+=4){D a=bb,c=bb,a_=0,c_=0;
  ABRIR for(int m=R;m>=1;--m){const D v=D(L(y[i-m]));(m&1?a:a_)+=v*p[m];if(m+1<R)(m&1?c:c_)+=v*p[m+2];}
  a+=a_;c+=c_;
  const U y0=U(y[i])+U(I(U(a))>>qc),y1=U(y[i+1])+U(I(U((a+0x80000000u)>>32)+y0*U(q[0]))>>qc);y[i]=y0;y[i+1]=y1;
  c+=D(L(I(y0)))*p[2]+D(L(I(y1)))*p[1];const U y2=U(y[i+2])+U(I(U(c))>>qc);y[i+2]=y2;y[i+3]=U(y[i+3])+U(I(U((c+0x80000000u)>>32)+y2*U(q[0]))>>qc);}
#endif
 for(;i<n;i++){U s=1u<<(qc-1);ABRIR for(int j=0;j<R;j++)s+=U(q[j])*U(y[i-j-1]);y[i]=I(U(y[i])+U(I(s)>>qc));}
}
#if X86
// Lo mismo cuando las muestras entran en 16 bits. Un coeficiente más grande se parte en alto*4096+bajo; la cuenta es módulo 2^32 y sale igual.
// Devuelve dónde dejó de valer (n si nunca): de ahí sigue la otra.
struct alignas(16) Fila{H v[8];};
template<int R> struct Pares{ // fila m: lo que las muestras i-2m-2 e i-2m-1 aportan a las salidas i..i+3
 Fila b[R/2],a[R/2];int altos=0;bool vale=true; // altos: cuántas filas, desde la primera, llevan parte alta
 #ifdef __AVX2__
 alignas(32) Fila d[R/4][2]; // de a cuatro coeficientes: mitad baja, la pareja más nueva
 #endif
 void armar(const I*q){memset(b,0,sizeof b);for(int m=0;m<R/2;m++){bool g=false;const auto c=[&](int i){const int j=2*m+i/2+1-(i&1);return j<R?q[j]:0;};for(int i=0;i<8;i++)g|=c(i)!=H(c(i));
   for(int i=0;i<8;i++){const I h=g?(c(i)+2048)>>12:0;vale&=h==H(h);a[m].v[i]=H(h);b[m].v[i]=H(c(i)-h*4096);}if(g)altos=m+1;}
 #ifdef __AVX2__
  for(int g=0;g<R/4;g++)for(int l=0;l<2;l++)d[g][l]=b[2*g+l];
 #endif
 }
};
template<int R> inline int corta16(I*y,int n,const I*q,int qc,H*h,const Pares<R>&c){ // h: historia en 16 bits, h[-K..]
 for(int j=1;j<=R;j++){if(y[-j]!=H(y[-j]))return 0;h[-j]=H(y[-j]);}
 const U q0=q[0],q1=q[1],q2=q[2];const int na=c.altos;int i=0;const __m128i sesgo=_mm_set1_epi32(1<<(qc-1));
 #ifdef __AVX2__
 const __m256i reparto=_mm256_setr_epi8(4,5,6,7,4,5,6,7,4,5,6,7,4,5,6,7,0,1,2,3,0,1,2,3,0,1,2,3,0,1,2,3);
 #endif
 for(;i+4<=n;i+=4){__m128i s=sesgo;
  if(na){__m128i z=_mm_setzero_si128();int m=0;do z=_mm_add_epi32(z,_mm_madd_epi16(_mm_shuffle_epi32(_mm_cvtsi32_si128(lee<I>(h+i-2*m-2)),0),_mm_load_si128((const __m128i*)&c.a[m])));while(++m<na);s=_mm_add_epi32(s,_mm_slli_epi32(z,12));}
 #ifdef __AVX2__
  __m256i S=_mm256_zextsi128_si256(s);ABRIR for(int g=R/4-1;g>=0;g--)S=_mm256_add_epi32(S,_mm256_madd_epi16(_mm256_shuffle_epi8(_mm256_set1_epi64x(lee<L>(h+i-4*g-4)),reparto),_mm256_load_si256((const __m256i*)c.d[g])));
  s=_mm_add_epi32(_mm256_castsi256_si128(S),_mm256_extracti128_si256(S,1));
 #else
  ABRIR for(int g=R/4-1;g>=0;g--){const __m128i v=_mm_loadl_epi64((const __m128i*)(h+i-4*g-4));
   s=_mm_add_epi32(s,_mm_madd_epi16(_mm_shuffle_epi32(v,0x55),_mm_load_si128((const __m128i*)&c.b[2*g])));s=_mm_add_epi32(s,_mm_madd_epi16(_mm_shuffle_epi32(v,0),_mm_load_si128((const __m128i*)&c.b[2*g+1])));}
 #endif
  const D lo=D(_mm_cvtsi128_si64(s)),hi=D(_mm_cvtsi128_si64(_mm_unpackhi_epi64(s,s)));
  const I x0=I(U(y[i])+U(I(U(lo))>>qc)),x1=I(U(y[i+1])+U(I(U(lo>>32)+U(x0)*q0)>>qc)),x2=I(U(y[i+2])+U(I(U(hi)+U(x1)*q0+U(x0)*q1)>>qc)),x3=I(U(y[i+3])+U(I(U(hi>>32)+U(x2)*q0+U(x1)*q1+U(x0)*q2)>>qc));
  // si alguna no entra en 16 bits, estas cuatro siguen valiendo pero las próximas no
  y[i]=x0;y[i+1]=x1;y[i+2]=x2;y[i+3]=x3;pone<D>(h+i,D(U(W(x0))|U(x1)<<16)|D(U(W(x2))|U(x3)<<16)<<32);
  if(__builtin_expect((U(x0+32768)|U(x1+32768)|U(x2+32768)|U(x3+32768))>>16,0))return i+4;}
 return i;}
#endif
template<int R> inline void uno_corto(I*y,int n,const I*q,int qc,H*h){
#if X86
 Pares<R> c;c.armar(q);for(int o=0;o<n;){const int k=n-o>=4&&c.vale?corta16<R>(y+o,n-o,q,qc,h,c):0;o+=k;if(o==n)break;const int m=menor(n-o,64);corta<R>(y+o,m,q,qc);o+=m;}
#else
 (void)h;corta<R>(y,n,q,qc);
#endif
}
inline void sintetizar(I*y,int n,int orden,const I*a,const I*b,int qc,H*h){
 #define C_(k) case k/4:if(qc)uno_corto<k>(y,n,b,qc,h);else larga<k>(y,n,a);break;
 switch((orden+3)/4){case 0:break;C_(4)C_(8)C_(12)C_(16)C_(20)C_(24)C_(28)C_(32)C_(36)C_(40)C_(44)C_(48)}
 #undef C_
}
// ---- cruce: b += f*a, con a de los dos lados ----
template<int R> inline void deshacer(const I*q,int des,const I*a,I*b,int n,int i,bool corto,H*h){const L s=(1LL<<des)>>1;
#if NEON
 const int64x2_t sh=vdupq_n_s64(-des),bi=vdupq_n_s64(s);(void)h;
 if(corto){const int32x4_t s4=vdupq_n_s32(I(s)),d4=vdupq_n_s32(-des);for(;i+4<=n;i+=4){int32x4_t v=s4;ABRIR for(int j=0;j<R;j++)v=vmlaq_n_s32(v,vld1q_s32(a+i+j-R/2),q[j]);vst1q_s32(b+i,vaddq_s32(vld1q_s32(b+i),vshlq_s32(v,d4)));}}
 for(;i+4<=n;i+=4){int64x2_t lo=bi,hi=bi;ABRIR for(int j=0;j<R;j++){const int32x4_t v=vld1q_s32(a+i+j-R/2);lo=vmlal_n_s32(lo,vget_low_s32(v),q[j]);hi=vmlal_high_n_s32(hi,v,q[j]);}
  vst1q_s32(b+i,vaddq_s32(vld1q_s32(b+i),vcombine_s32(vmovn_s64(vshlq_s64(lo,sh)),vmovn_s64(vshlq_s64(hi,sh)))));}
#elif X86
 if(corto){__m128i o=_mm_setzero_si128();for(int j=0;j<n;j+=4){const __m128i v=carga(a+j);o=_mm_or_si128(o,_mm_xor_si128(v,_mm_srai_epi32(v,31)));}
  if(!_mm_movemask_epi8(_mm_cmpgt_epi32(o,_mm_set1_epi32(32767)))){ // entran en 16 bits: dos coeficientes por producto
   for(int j=-16;j<n+16;j+=8)deja(h+j,_mm_packs_epi32(carga(a+j),carga(a+j+4)));
   const __m128i dd=_mm_cvtsi32_si128(des);
  #ifdef __AVX2__
   __m256i c[(R+1)/2];for(int j=0;j<R;j+=2)c[j/2]=_mm256_set1_epi32(I(U(W(q[j]))|U(j+1<R?q[j+1]:0)<<16));const __m256i ses=_mm256_set1_epi32(I(s));
   for(;i+16<=n;i+=16){__m256i u=ses,v=ses;ABRIR for(int j=0;j<R;j+=2){const H*p=h+i+j-R/2;const __m256i x=_mm256_loadu_si256((const __m256i*)p),y=j+1<R?_mm256_loadu_si256((const __m256i*)(p+1)):_mm256_setzero_si256();
     u=_mm256_add_epi32(u,_mm256_madd_epi16(_mm256_unpacklo_epi16(x,y),c[j/2]));v=_mm256_add_epi32(v,_mm256_madd_epi16(_mm256_unpackhi_epi16(x,y),c[j/2]));}
    u=_mm256_sra_epi32(u,dd);v=_mm256_sra_epi32(v,dd);_mm256_storeu_si256((__m256i*)(b+i),_mm256_add_epi32(_mm256_loadu_si256((const __m256i*)(b+i)),_mm256_permute2x128_si256(u,v,0x20)));_mm256_storeu_si256((__m256i*)(b+i+8),_mm256_add_epi32(_mm256_loadu_si256((const __m256i*)(b+i+8)),_mm256_permute2x128_si256(u,v,0x31)));}
  #else
   __m128i c[(R+1)/2];for(int j=0;j<R;j+=2)c[j/2]=_mm_set1_epi32(I(U(W(q[j]))|U(j+1<R?q[j+1]:0)<<16));const __m128i ses=_mm_set1_epi32(I(s));
   for(;i+8<=n;i+=8){__m128i u=ses,v=ses;ABRIR for(int j=0;j<R;j+=2){const H*p=h+i+j-R/2;const __m128i x=carga(p),y=j+1<R?carga(p+1):_mm_setzero_si128();
     u=_mm_add_epi32(u,_mm_madd_epi16(_mm_unpacklo_epi16(x,y),c[j/2]));v=_mm_add_epi32(v,_mm_madd_epi16(_mm_unpackhi_epi16(x,y),c[j/2]));}
    deja(b+i,_mm_add_epi32(carga(b+i),_mm_sra_epi32(u,dd)));deja(b+i+4,_mm_add_epi32(carga(b+i+4),_mm_sra_epi32(v,dd)));}
  #endif
  }
 #ifdef __SSE4_1__
  else{const __m128i s4=_mm_set1_epi32(I(s)),dd=_mm_cvtsi32_si128(des);for(;i+4<=n;i+=4){__m128i v=s4;ABRIR for(int j=0;j<R;j++)v=_mm_add_epi32(v,_mm_mullo_epi32(carga(a+i+j-R/2),_mm_set1_epi32(q[j])));deja(b+i,_mm_add_epi32(carga(b+i),_mm_sra_epi32(v,dd)));}}
 #endif
 }
 #ifdef __SSE4_1__
 else{const __m128i bi=_mm_set1_epi64x(s),dd=_mm_cvtsi32_si128(des);for(;i+4<=n;i+=4){__m128i u=bi,v=bi;ABRIR for(int j=0;j<R;j++){const __m128i x=carga(a+i+j-R/2),c=_mm_set1_epi32(q[j]);u=_mm_add_epi64(u,_mm_mul_epi32(x,c));v=_mm_add_epi64(v,_mm_mul_epi32(_mm_srli_epi64(x,32),c));}
   // las mitades bajas alcanzan: el corrimiento es de menos de 32 bits
   u=_mm_srl_epi64(u,dd);v=_mm_srl_epi64(v,dd);deja(b+i,_mm_add_epi32(carga(b+i),_mm_blend_epi16(u,_mm_slli_epi64(v,32),0xCC)));}}
 #endif
#endif
#if !NEON
 if constexpr(R>=3){if(corto){D p[R+1];for(int j=0;j<=R;j++)p[j]=(j<R?D(L(q[j])):0)+(D(L(j?q[j-1]:0))<<32);const D bb=D(U(s))|D(s)<<32;
  for(;i+4<=n;i+=4){D u=bb,v=bb;ABRIR for(int m=0;m<R+3;m++){const D y=D(L(a[i+m-R/2]));if(m<=R)u+=y*p[m];if(m>=2)v+=y*p[m-2];}
   b[i]=I(U(b[i])+U(I(U(u))>>des));b[i+1]=I(U(b[i+1])+U(I((u+0x80000000u)>>32)>>des));b[i+2]=I(U(b[i+2])+U(I(U(v))>>des));b[i+3]=I(U(b[i+3])+U(I((v+0x80000000u)>>32)>>des));}}
 for(;i+4<=n;i+=4){D w[4]={D(s),D(s),D(s),D(s)};ABRIR for(int m=0;m<R+3;m++){const L v=a[i+m-R/2];if(m<R)w[0]+=D(v*q[m]);if(m>=1&&m<R+1)w[1]+=D(v*q[m-1]);if(m>=2&&m<R+2)w[2]+=D(v*q[m-2]);if(m>=3)w[3]+=D(v*q[m-3]);}
  for(int t=0;t<4;t++)b[i+t]=I(U(b[i+t])+U(L(w[t])>>des));}}
#endif
 for(;i<n;i++){L v=s;ABRIR for(int j=0;j<R;j++)v+=L(q[j])*a[i+j-R/2];b[i]=I(U(b[i])+U(v>>des));}
}
// ---- salida: 0 izquierda y derecha; 1 centro y diferencia; 2 izquierda y diferencia; 3 diferencia y derecha ----
template<int BASE,class V> DENTRO void armar(V u,V v,V&l,V&d){if constexpr(BASE==0){l=u;d=v;}else if constexpr(BASE==1){d=u-(v>>1);l=d+v;}else if constexpr(BASE==2){l=u;d=u-v;}else{d=v;l=u+v;}}
template<int BASE,int BY> inline void sacar_pcm(const I*u,const I*v,B*o,int n){int i=0;
#if NEON
 if constexpr(BY==2)for(;i+8<=n;i+=8){int32x4_t a,b,c,d;armar<BASE>(vld1q_s32(u+i),vld1q_s32(v+i),a,b);armar<BASE>(vld1q_s32(u+i+4),vld1q_s32(v+i+4),c,d);const int16x8x2_t z={{vuzp1q_s16(vreinterpretq_s16_s32(a),vreinterpretq_s16_s32(c)),vuzp1q_s16(vreinterpretq_s16_s32(b),vreinterpretq_s16_s32(d))}};vst2q_s16((H*)(o+4*i),z);}
 else{static const B t24[16]={0,1,2,4,5,6,8,9,10,12,13,14,255,255,255,255};const auto tb=vld1q_u8(t24);for(;i+8<=n;i+=4){int32x4_t a,b;armar<BASE>(vld1q_s32(u+i),vld1q_s32(v+i),a,b);vst1q_u8(o+6*i,vqtbl1q_u8(vreinterpretq_u8_s32(vzip1q_s32(a,b)),tb));vst1q_u8(o+6*i+12,vqtbl1q_u8(vreinterpretq_u8_s32(vzip2q_s32(a,b)),tb));}}
#elif X86
 typedef I V4 __attribute__((vector_size(16)));
 if constexpr(BY==2)for(;i+4<=n;i+=4){V4 a,b;armar<BASE>((V4)carga(u+i),(V4)carga(v+i),a,b);deja(o+4*i,_mm_or_si128(_mm_and_si128((__m128i)a,_mm_set1_epi32(65535)),_mm_slli_epi32((__m128i)b,16)));}
 else for(;i+8<=n;i+=4){V4 a,b;armar<BASE>((V4)carga(u+i),(V4)carga(v+i),a,b);const __m128i p=_mm_unpacklo_epi32((__m128i)a,(__m128i)b),q=_mm_unpackhi_epi32((__m128i)a,(__m128i)b);
 #ifdef __SSSE3__
  const __m128i tb=_mm_setr_epi8(0,1,2,4,5,6,8,9,10,12,13,14,-1,-1,-1,-1);deja(o+6*i,_mm_shuffle_epi8(p,tb));deja(o+6*i+12,_mm_shuffle_epi8(q,tb));}
 #else
  const __m128i m0=_mm_set_epi32(0,0xffffff,0,0xffffff),m1=_mm_set_epi32(0xffff,I(0xff000000),0xffff,I(0xff000000));
  for(int g=0;g<2;g++){const __m128i w=g?q:p,z=_mm_or_si128(_mm_and_si128(w,m0),_mm_and_si128(_mm_srli_epi64(w,8),m1));_mm_storel_epi64((__m128i*)(o+6*i+12*g),z);_mm_storel_epi64((__m128i*)(o+6*i+12*g+6),_mm_unpackhi_epi64(z,z));}}
 #endif
#endif
 for(;i<n;i++){I l,d;armar<BASE>(u[i],v[i],l,d);if constexpr(BY==2)pone<U>(o+4*i,U(W(l))|U(d)<<16);else{const D w=D(U(l)&0xffffff)|D(U(d)&0xffffff)<<24;pone<U>(o+6*i,U(w));pone<W>(o+6*i+4,W(w>>32));}}
}
inline void sacar(int base,int by,const I*u,const I*v,B*o,int n){
 #define C_(b) case b:by==2?sacar_pcm<b,2>(u,v,o,n):sacar_pcm<b,3>(u,v,o,n);break;
 switch(base){C_(0)C_(1)C_(2)C_(3)}
 #undef C_
}
}
