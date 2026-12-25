// Una unidad entera. La memoria es una sola pieza: los errores se vuelven señal en el lugar.
#pragma once
#include "nucleos.hpp"
namespace RUTA {
constexpr int QC=K+HOLGURA; // lugar antes, entre y después de los canales
struct F{U frec,com;};struct Pareja{B s[4096];F f[256];}; // símbolo de cada lugar; por símbolo, frecuencia y comienzo
struct Mesa{Pareja*par[32];bool comun;B largo[2048],delta[2048];F flargo[7],fdelta[256];W iq[48][86],in[50];B fila[256];signed char k[256];Pareja*libre;alignas(64) I r[1];}; // r[..2nn+3QC], después h[nn+..], después las tablas de parejas que hagan falta
inline size_t cuerpo(int N){return 4*size_t(2*N+3*QC)+2*size_t(N+2*QC);}
inline size_t mesa(int N){return sizeof(Mesa)+cuerpo(N)+32*sizeof(Pareja)+64;}
inline void llenar(B*t,F*f,const W*w,int n){U s=0;for(int i=0;i<n;i++){f[i]={w[i],s};memset(t+s,i,w[i]);s+=w[i];}}
inline void preparar(Mesa&m,int N){llenar(m.largo,m.flargo,frecuencias_largo,7);llenar(m.delta,m.fdelta,frecuencias_delta,256);for(int k=0;k<48;k++){U s=0;for(int i=0;i<85;i++){m.iq[k][i]=s;s+=frec_q[k][i];}m.iq[k][85]=s;}U s=0;for(int i=0;i<49;i++){m.in[i]=s;s+=frec_n[i];}m.in[49]=s;
 for(int c=0;c<256;c++){const int s=c&127;m.fila[c]=16*(c>>7)+(s<12?s:12+(s&3));m.k[c]=(s<8?0:(s-8)>>2)-estrechar[m.fila[c]];}
 m.libre=(Pareja*)((B*)m.r+((cuerpo(N)+63)&~size_t(63)));m.comun=true;}
inline U tomar_de(D&x,const U*&p,const B*t,const F*f,int P){const U l=x&((1u<<P)-1),e=t[l];D v=(x>>P)*f[e].frec+l-f[e].com;if(v<L0)v=v<<32|*p++;x=v;return e;}
inline U lineal(D&x,const U*&p,const W*ini,int n){const U s=x&4095;int i=0;while(i+8<n&&ini[i+8]<=s)i+=8;while(i+1<n&&ini[i+1]<=s)i++;D v=(x>>12)*(ini[i+1]-ini[i])+s-ini[i];if(v<L0)v=v<<32|*p++;x=v;return i;}
inline bool subir(I*a,int k,I c){for(int i=0;i<(k+1)/2;i++){const I u=a[i],v=a[k-1-i];const L x=L(u)-((L(c)*v+(1<<(Q-1)))>>Q),y=L(v)-((L(c)*u+(1<<(Q-1)))>>Q);if(x!=I(x)||y!=I(y))return false;a[i]=I(x);a[k-1-i]=I(y);}a[k]=c;return true;}
struct Hoja{int largo,n;signed char q[K];};
// Los datos sueltos: 31 bits de cada estado y después las palabras que siguen.
struct Sueltos{D e[4];int ne;const U*p;long i,n;bool mal=false;U va(int k){if(i+k>n){mal=true;return 0;}U v=0;int h=0;const long su=31*ne;while(h<k&&i<su){const int o=int(i%31),m=menor(k-h,31-o);v|=(U(e[i/31])>>o&((1u<<m)-1))<<h;h+=m;i+=m;}
  if(h<k){const long j=i-su;const D w=lee<D>(p+j/32);v|=U(w>>(j%32)&((D(1)<<(k-h))-1))<<h;i+=k-h;}return v;}};
inline int leer(void*mesa_,const B*b,size_t disp,int N,int bits,U numero,B*sal){
 Mesa&m=*(Mesa*)mesa_;if(!m.comun)preparar(m,N);
 if(disp<12)return -1;const U h0=lee<U>(b),h1=lee<U>(b+4);if((h0&65535)!=0x754a)return -2;const size_t nb=size_t(h0>>16)*4;if(nb<12||nb>disp)return -3;if((h1&0xffffff)!=numero)return -4;
#ifndef SIN_CONTROL
 if(crc(b+12,nb-12,crc(b,8))!=lee<U>(b+8))return -5;
#endif
 const int modo=h1>>24,paso=bits/4;int n=N;const U*p=(const U*)(b+12);const U*const fin=(const U*)(b+nb);if(modo&CORTA){if(p>=fin)return -6;const U z=*p++;if(!z||z>U(N))return -6;n=int(z);}
 if(modo&VACIA){B v[8]{};if(modo&LITERAL){if(size_t(fin-p)*4<size_t(paso))return -7;memcpy(v,p,paso);for(int i=0;i<n;i++)memcpy(sal+i*paso,v,paso);}else memset(sal,0,size_t(n)*paso);return n;}
 if(modo&LITERAL){if(size_t(n)*paso>size_t(fin-p)*4)return -8;memcpy(sal,p,size_t(n)*paso);return n;}
 const int ne=modo&UNO?1:4;if(fin-p<2*ne)return -9;D e[4]{L0,L0,L0,L0};memcpy(e,p,8*ne);p+=2*ne;const int nn=(n+127)/128*128;
 // 1. árbol y reflexiones
 Hoja hojas[2][8];int nh[2]{};constexpr int PARTIR[3]={1600,2048,2048};
 for(int c=0;c<2;c++){int pila[8],niv[8],s=1;pila[0]=nn;niv[0]=0;while(s){const int l=pila[--s],v=niv[s];if(l>512&&v<3){const W t[3]={0,W(PARTIR[v]),4096};if(!lineal(e[0],p,t,2)){pila[s]=pila[s+1]=l/2;niv[s]=niv[s+1]=v+1;s+=2;continue;}}
   if(p>fin)return -10;Hoja&q=hojas[c][nh[c]++];q.largo=l;q.n=lineal(e[0],p,m.in,49);if(q.n>l)return -10;for(int k=0;k<q.n;k++)q.q[k]=(signed char)(int(lineal(e[0],p,m.iq[k],85))-QX);if(p>fin)return -10;}}
 // 2. errores plegados y desplegados, los dos canales de corrido
 I*const r=m.r+QC;{int faltan=2*nn,esc=-1;I*o=r;
 while(faltan){
  if(esc<0){esc=(e[0]&4095)>>4;D v=(e[0]>>12)*16+(e[0]&15);if(v<L0)v=v<<32|*p++;e[0]=v;}else esc=(esc+tomar_de(e[0],p,m.delta,m.fdelta,11))&255;
  const int l=16<<tomar_de(e[0],p,m.largo,m.flargo,11);if(l>faltan)return -11;faltan-=l;if(esc==126){memset(o,0,4*size_t(l));o+=l;if(p>fin)return -11;continue;}if((esc&127)>100)return -12;
  const int f=m.fila[esc],k=m.k[esc];if(!m.par[f]){Pareja*t=m.libre++;llenar(t->s,t->f,masas[f],256);m.par[f]=t;}const B*const t=m.par[f]->s;const F*const fr=m.par[f]->f;
  for(int q0=0;q0<l;q0+=128){const int q=menor(128,l-q0);if(p>fin)return -13;D x0=e[0],x1=e[1],x2=e[2],x3=e[3];const U ma=(1u<<k)-1;
   #define PAR_(x) const U lu=x&4095,w=t[lu];const F fw=fr[w];D v=(x>>12)*fw.frec+lu-fw.com;{const bool c=v<L0;const D mas=v<<32|*p;x=__builtin_unpredictable(c)?mas:v;p+=c;}U z0=w&15,z1=w>>4;if(__builtin_expect(w==255,0)){const U z=*p++;z0=z&65535;z1=z>>16;}
   #define CH_(x,i) {const U ba=U(x);x>>=2*k;PAR_(x)o[i]=desz(z0<<k|(ba&ma));o[(i)+1]=desz(z1<<k|(ba>>k&ma));}
   #define LA_(x,i) {PAR_(x)const D vv=lee<D>(g+(bp>>3))>>(bp&7);o[i]=desz(z0<<k|(U(vv)&ma));o[(i)+1]=desz(z1<<k|(U(vv>>k)&ma));bp+=2*k;}
   if(k<10){if(__builtin_expect(ne==1,0))for(int i=0;i<q;i+=2)CH_(x0,i) else for(int i=0;i<q;i+=8){CH_(x0,i)CH_(x1,i+2)CH_(x2,i+4)CH_(x3,i+6)}}
   else{const B*g=(const B*)p;p+=q*k/32;size_t bp=0;if(__builtin_expect(ne==1,0))for(int i=0;i<q;i+=2)LA_(x0,i) else for(int i=0;i<q;i+=8){LA_(x0,i)LA_(x1,i+2)LA_(x2,i+4)LA_(x3,i+6)}}
   e[0]=x0;e[1]=x1;e[2]=x2;e[3]=x3;o+=q;}}}
 if(p>fin)return -14;
#if PARAR==1
 return n;
#endif
 I*const r1=r+nn+QC;memmove(r1,r+nn,4*size_t(nn));memset(r-QC,0,4*QC);memset(r+nn,0,4*QC);memset(r1+nn,0,4*HOLGURA);H*const h=(H*)(r1+nn+QC)+QC;
 // 3. datos sueltos
 Sueltos s;memcpy(s.e,e,sizeof e);s.ne=ne;s.p=p;s.i=0;s.n=31*ne+32*(fin-p);for(D v:e)if(v>>31!=1)return -15;
 int des[2],qc[2],fijo[2];for(int c=0;c<2;c++){des[c]=s.va(1)?s.va(5):0;qc[c]=s.va(4);fijo[c]=s.va(1)?1+s.va(2):0;if(fijo[c]&&(nh[c]!=1||hojas[c][0].n||nn<=8))return -16;}
 constexpr int TAPS[8]={0,1,3,5,7,9,13,17};const int taps=TAPS[s.va(3)];int cd=0;I cq[17];if(taps){cd=s.va(4);for(int i=0;i<taps;i++){int g=0;while(!s.va(1))if(++g>=20||s.mal)return -17;cq[i]=desz((1u<<g)+s.va(g)-1);}}
 B ex[2][K];for(int c=0;c<2;c++){int g=0;const Hoja&q=hojas[c][0];for(int k=q.n-1;k>=0;k--){g+=gan_fija[q.q[k]<0?-q.q[k]:q.q[k]];ex[c][k]=B(menor(24,(g+128)>>8));}}
 if(s.mal)return -18;I*const x[2]={r,r1};
 if(taps){const int a=modo&REVES?1:0,frio=mayor(mayor(hojas[0][0].n,hojas[1][0].n),mayor(fijo[0],fijo[1]));
  #define C_(k) case k:deshacer<k>(cq,cd,x[a],x[1-a],nn,frio,modo&CRUCE_CORTO,h);break;
  switch(taps){C_(1)C_(3)C_(5)C_(7)C_(9)C_(13)C_(17)}
  #undef C_
 }
 // 4. filtros
#if PARAR==2
 return n;
#endif
 for(int c=0;c<2;c++){I*y=x[c];memset(y-QC,0,4*QC);
  if(const int k=fijo[c]){for(int i=0;i<k;i++)y[i]=I(s.va(25)<<7)>>7;
   if(k==1)for(int i=1;i<nn;i++)y[i]=I(U(y[i])+U(y[i-1]));else if(k==2)for(int i=2;i<nn;i++)y[i]=I(U(y[i])+2u*U(y[i-1])-U(y[i-2]));
   else if(k==3)for(int i=3;i<nn;i++)y[i]=I(U(y[i])+3u*U(y[i-1])-3u*U(y[i-2])+U(y[i-3]));else for(int i=4;i<nn;i++)y[i]=I(U(y[i])+4u*U(y[i-1])-6u*U(y[i-2])+4u*U(y[i-3])-U(y[i-4]));}
  else{int o=0;for(int g=0;g<nh[c];g++){const Hoja&q=hojas[c][g];I a[K+4],f[K+4];memset(a,0,sizeof a);int d=0;
    if(!g){d=q.n;for(int i=0;i<q.n;i++){const int k=ex[c][i];const I v=I(U(y[i])<<k|s.va(k));L z=1<<(Q-1);for(int j=0;j<i;j++)z+=L(a[j])*y[i-1-j];y[i]=I(U(v)+U(z>>Q));if(!subir(a,i,q.q[i]<0?-refl_fija[-q.q[i]]:refl_fija[q.q[i]]))return -19;}}
    else for(int i=0;i<q.n;i++)if(!subir(a,i,q.q[i]<0?-refl_fija[-q.q[i]]:refl_fija[q.q[i]]))return -19;
    if(qc[c]){const int z=Q-qc[c];for(int i=0;i<K+4;i++)f[i]=I((L(a[i])+(1LL<<(z-1)))>>z);}
    sintetizar(y+o+d,q.largo-d,q.n,a,f,qc[c],h);o+=q.largo;}}
  if(des[c])for(int i=0;i<nn;i++)y[i]=I(U(y[i])<<des[c]);}
 if(s.mal)return -20;
#if PARAR==3
 return n;
#endif
 sacar(modo>>4&3,bits/8,r,r1,sal,n);return n;}
}




extern const Ruta PEGAR(ruta_,RUTA)={TEXTO(RUTA),RUTA::mesa,RUTA::leer};
