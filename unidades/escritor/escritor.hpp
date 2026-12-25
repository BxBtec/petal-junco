// Escritor de unidades de 45_unidades_chicas. Una unidad por vez, sin memoria pedida al sistema.
#pragma once
#include "base.hpp"
#include <array>
#include <utility>
#ifdef METRO
#include "metro.hpp"
#define ETAPA(i,n) Et et_(i,n);
#else
#define ETAPA(i,n)
#endif
namespace es{
constexpr U MARCA=0x754a;constexpr D L0=D(1)<<31;
enum{CORTA=1,LITERAL=2,VACIA=4,REVES=8,CRUCE_CORTO=64,UNO=128};
constexpr int PARTIR[3]={1600,2048,2048},TAPS[8]={0,1,3,5,7,9,13,17};
struct Perfil{
    int orden=24;       // tope de coeficientes por filtro
    int previo=0;       // orden de la vuelta que mide el error; 0: los pesos salen de la curvatura
    int niveles=0;      // cortes del árbol: 0, 1 o 2
    int cruce=0;        // tope de tomas entre canales
    int pares=1;        // al elegir el código de un tramo mira uno de cada tantos bloques de 32
    double lambda=9;    // precio de lectura de un coeficiente, en bits cada 4096 muestras
    double piso=.02;    // piso del error, en unidades de la señal pesada
    double tope=24;     // coeficientes por muestra
    int lado=55;        // precio de abrir un tramo, en dieciseisavos
    int mira=1;         // la curvatura mira una de cada tantas muestras: 1, 2 o 4
    bool ancho=false;   // autocorrelaciones de 32 bits en vez de 16
    bool fino=false;    // cortes por programación dinámica
    int holgura=5;      // bits de precisión que acepta perder en la señal pesada antes que repetirla
    double sube=1.6;    // cuánto sube el precio cada vez que se pasa el tope
    int corre=0;        // qué escalas van con cada corrimiento
    bool vecino=true;   // prueba el corrimiento de al lado cuando gana un código de la punta
    bool doble=false;   // sumas de 64 bits sin pesos
    int cede=2;         // bits de fracción que resigna antes de mirar la señal para probar que entra en 32
    double resta=1;     // parte del ruido de redondeo de z que se descuenta de la energía
    int c0=77;          // sumando del logaritmo, en 1/256
};
struct Pred{int n=0;S16 q[K]{};I a[K+4]{},b[K+4]{};int bits=0,frio=0;double puntos=1e300;};// bits: filtro en 1/16
ENLINEA I reflexion(int q){return q<0?-REFLEX[-q]:REFLEX[q];}
struct Medios{float m[QMAX+1];B ini[257];constexpr Medios():m{},ini{}{for(int i=0;i<QMAX;i++)m[i]=float((double(REFLEX[i])+REFLEX[i+1])*.5*E21);m[QMAX]=2;int j=0;for(int i=0;i<=256;i++){while(m[j]<i/256.f)j++;ini[i]=B(j);}}};
inline constexpr Medios MD;
ENLINEA int indice(double c){const double a=c<0?-c:c;if(a>=1)return c<0?-QMAX:QMAX;const float f=float(a);int i=MD.ini[int(f*256)];while(MD.m[i]<f)i++;return c<0?-i:i;}
inline bool subir(I* a,int k,I c){
    for(int i=0;i<(k+1)/2;i++){const I u=a[i],v=a[k-1-i];const L x=L(u)-((L(c)*v+(1<<(Q-1)))>>Q),y=L(v)-((L(c)*u+(1<<(Q-1)))>>Q);if(x!=I(x)||y!=I(y))return false;a[i]=I(x);a[k-1-i]=I(y);}
    a[k]=c;return true;}
// Reflexiones por covarianza con puntas corregidas; la reflexión ya redondeada sigue en la cuenta.
APARTE void ajustar(const double* zi,const double* zf,int n,int m,const double* Re,double lambda,double piso,bool frio,Pred& p){ETAPA(1,"ajuste")
    p.n=0;p.bits=LG.cn[0];p.frio=0;m=std::min(m,n/8);
    alignas(16) double D0[K+8],E0[K+8],a[K+8],g[K+8],R[K+8];for(int j=0;j<=m;j++)R[j]=Re[j];
    const double med=.5*n;piso*=n;double u=R[0],w=R[0]+(m?zi[1]*zi[1]-zf[1]*zf[1]:0);const double base=lg2(1./n);
    double mejor=med*(lg2(u+piso)+base);p.puntos=mejor;if(m<4||R[0]<1)return;
    lambda*=n/4096.;for(int j=0;j<=m;j++)D0[j]=R[j];E0[0]=R[1];for(int j=1;j<=m;j++)E0[j]=R[j-1]+zi[1]*zi[j]-zf[1]*zf[j];
    a[0]=1;int meta=LG.cn[0];double arr=0;
    for(int k=1;k<=m;k++){
        double v0=0,v1=0;int j=0;for(;j+2<=k;j+=2){v0+=a[j]*D0[k-j];v1+=a[j+1]*D0[k-j-1];}if(j<k)v0+=a[j]*D0[k-j];const double v=v0+v1;
        if(!(u>0&&w>0&&v*v<=1.002*u*w))break;
        const int q=indice(2*v/(u+w));p.q[k-1]=S16(q);const double c=reflexion(q)*E21,u1=u+c*(w*c-2*v),w1=w+c*(u*c-2*v);
        meta+=LG.cq[k-1][q+QMAX];if(frio)arr+=k*(GANANCIA[q<0?-q:q]*(1/256.));
        const double s=med*(lg2((u1>0?u1:0)+piso)+base)+(meta-LG.cn[0]+LG.cn[k])*(1/16.)+arr+lambda*k;
        if(s<mejor){mejor=s;p.n=k;p.puntos=s;p.bits=meta-LG.cn[0]+LG.cn[k];p.frio=int(arr);}
        if(k==m||u1<piso*.001||(k-p.n>=10&&k>=12))break;
        for(int i=1;i<k;i++)g[i]=a[i]-c*a[k-i];for(int i=1;i<k;i++)a[i]=g[i];a[k]=-c;
        double l=zi[k+1],r=zf[k+1],e0=R[k+1];for(int i=1;i<=k;i++){l+=a[i]*zi[k+1-i];r+=a[i]*zf[k+1-i];e0+=a[i]*R[k+1-i];}
        double an=E0[0];for(int i=1;i<=m;i++){const double t=E0[i];E0[i]=an-c*D0[i-1]+l*zi[i]-r*zf[i];D0[i-1]-=c*an;an=t;}D0[m]-=c*an;
        E0[0]=e0;u=u1;w=w1+l*l-r*r;
    }
}
inline bool armar(Pred& p){std::memset(p.a,0,sizeof p.a);for(int k=0;k<p.n;k++)if(!subir(p.a,k,reflexion(p.q[k]))){p.n=0;p.bits=LG.cn[0];p.frio=0;std::memset(p.a,0,sizeof p.a);return false;}return true;}
inline void acortar(Pred& p,int qc){const int d=Q-qc;std::memset(p.b,0,sizeof p.b);for(int i=0;i<p.n;i++)p.b[i]=I((L(p.a[i])+(1LL<<(d-1)))>>d);}
// Cotas de |suma b[j]·x[i-1-j]|: directa, y repartida en nivel más diferencias
inline D cota(const Pred& p,D mx){D t=0;for(int j=0;j<p.n;j++)t+=D(std::abs(p.b[j]));return t*mx;}
inline D cota_fina(const Pred& p,D mx,D d1,D d2){
    L c=0,e=0;D s1=0,s2=0;for(int j=p.n-1;j>=1;j--){c+=p.b[j];s1+=D(c<0?-c:c);if(j>=2){e+=c;s2+=D(e<0?-e:e);}}// colas: suma b·x = B0·x[i-1] - sum c_j d[i-j]
    const D b0=D(std::abs(c+(p.n?p.b[0]:0))),e1=D(std::abs(e+c));return std::min(b0*mx+s1*d1,b0*mx+e1*d1+s2*d2);}
inline D cota_paso(const Pred& p,D d1,D d2){// lo más que cambia la suma de una muestra a la siguiente
    L c=0;D s1=0,s=0;for(int j=p.n-1;j>=0;j--){s+=D(std::abs(p.b[j]));c+=p.b[j];if(j)s1+=D(c<0?-c:c);}return std::min(s*d1,D(c<0?-c:c)*d1+s1*d2);}
// ---- Canal ----
struct Canal{
    alignas(64) I x_[NM+2*MARGEN];alignas(64) Y y_[NM+2*MARGEN];alignas(64) I dz_[NM+2*MARGEN];U bajos[K];int sy=0,sube=0,pista=0;I w[NV+2];D en[NM/64+1];alignas(64) I r[NM];
    int des=0,qc=0,fijo=0,nh=0;bool hecho=false;int largo[8];Pred h[8];int extra[K];U mx=0;double puntos=0;
    const I* x=nullptr;Y* y(){return y_+MARGEN;}
};
struct Tabla{D rcp;W f,cm,ini;B des,pad;};
struct Tablas{// se arman por fila cuando hacen falta
    alignas(16) W costo[3][256][8];Tabla e[32][257];U hay=0;
    void fila(int f){hay|=1u<<f;U s=0;for(int y=0;y<256;y++){const U q=masas[f][y];if(q)poner(e[f][y==255?256:y],s,q,12);if(!q||y==255)e[f][y].f=0;s+=q;}}
    static void poner(Tabla& t,U ini,U f,int p){const U M=1u<<p;t.f=W(f);t.cm=W(M-f);if(f<2){t.rcp=~D(0);t.des=0;t.ini=W(ini+M-1);}else{int s=0;while(f>(1u<<s))s++;t.rcp=D((((unsigned __int128)1<<(s+63))+f-1)/f);t.des=B(s-1);t.ini=W(ini);}}
    void armar(){// costo[0]: filas 8..11 y 24..27; costo[1]: filas 12..15 y 28..31. En 1/16 de bit
        for(int g=0;g<2;g++)for(int l=0;l<8;l++){const int f=16*(l>>2)+8+4*g+(l&3);auto c=[&](int y){return 16*12-(lgq(masas[f][y])+8)/16;};const int es=c(255)+16*32;for(int y=0;y<256;y++)costo[g][y][l]=W(std::min(16*60,masas[f][y]&&y!=255?c(y):es));}
        for(int y=0;y<256;y++)for(int l=0;l<8;l++){// costo[2]: los ocho códigos que comparten corrimiento k en grupos k (15,29,30,31) y k+1 (12,13,14,28)
            static constexpr int orden[8]={3,5,6,7,0,1,2,4};costo[2][y][l]=costo[1][y][orden[l]];}}
};
struct Tramo{int largo;B esc;B k;};
struct Bits{U w[4096];D v=0;int n=0,t=0;void nuevo(){v=0;n=0;t=0;}void put(U x,int k){v|=D(x&((D(1)<<k)-1))<<(n&31);n+=k;if((t&31)+k>=32){w[t/32]=U(v);v>>=32;}t+=k;}void fin(){w[t/32]=U(v);w[t/32+1]=0;w[t/32+2]=0;}
    U tomar(int p,int k)const{const D x=p/32<=t/32?w[p/32]|D(p/32+1<=t/32?w[p/32+1]:0)<<32:0;return U(x>>(p%32)&((D(1)<<k)-1));}};
struct Inis{U largo[8],delta[257],q[48][86],n[50];constexpr Inis():largo{},delta{},q{},n{}{U s=0;for(int i=0;i<7;i++){largo[i]=s;s+=frecuencias_largo[i];}s=0;for(int i=0;i<256;i++){delta[i]=s;s+=frecuencias_delta[i];}for(int k=0;k<48;k++){s=0;for(int i=0;i<85;i++){q[k][i]=s;s+=frec_q[k][i];}}s=0;for(int i=0;i<49;i++){n[i]=s;s+=frec_n[i];}}};
inline constexpr Inis LG_ini{};
struct Escritor{
    Perfil pf;int N=2048,bits=16;
    Canal c[2];I u_[NM+2*MARGEN],v_[NM+2*MARGEN];U cur[NV][4];Tablas T;Bits sue;
    alignas(64) U z[2*NM];D suma[2*NM/32];alignas(16) B par[NM+16];Tramo tr[2*NM/32+1];int nt=0;
    static constexpr int CAP=6*NM+4096;U sal[CAP];
    int taps=0,cdes=0,cq[17],rev=0;bool ccorto=false;
#ifdef LAB
    int n_entra=0,n_falla=0,n_uno=0,n_quie=0;
#endif
    void abrir(){T.armar();}
    // ---- Filtros de un canal ----
    // e: error medio por ventana, en 1/16. Los pesos quedan enteros y el mayor valor posible en 8191; devuelve la escala
    double pesar(Canal& k,int n,const U* e){ETAPA(2,"pesar")
        const int b=n/VEN;F g[NV+2];I* w=k.w;for(int j=0;j<b;j++)g[j+1]=1.f/F(e[j]+8);g[0]=g[1];g[b+1]=g[b];
        F t=0;for(int j=0;j<b+2;j++)t=std::max(t,g[j]);const int sube=k.sube=30-std::bit_width(k.mx);// x·2^sube < 2^30
        const F q=33000000.f/t;for(int j=0;j<b+2;j++)w[j]=I(g[j]*q);// peso < 2^25, así z < 2^24
        // el corrimiento se supone por la unidad anterior; si no entra o sobra más que la holgura, se repite
        if(pf.ancho){k.sy=0;ponderar<true>(k.x,n,w,sube,0,k.y(),k.dz_+MARGEN,k.en);}
        else for(k.sy=k.pista;;){
#ifdef LAB
            n_uno++;
#endif
            const U h=ponderar<false>(k.x,n,w,sube,k.sy,k.y(),nullptr,k.en);const int j=std::max(0,int(std::bit_width(h))-13);k.pista=j?j+pf.holgura/2:0;if(j<=k.sy&&k.sy<=j+pf.holgura)break;k.sy=k.pista;}
        return double(q)*double(1u<<sube)*0x1p-35;}
    struct Sumas{int niv=0,s0=0,orden=0,hasta=0;double R[8][K+8],zp[9][K+8],piso=0;}su_[2];// zp[h]: z hacia atrás desde el borde h·H; zp[8]: desde s0
    void sumar(Canal& k,Sumas& S,int n,int orden,int niveles,double esc){auto& R=S.R;auto& zp=S.zp;
        int niv=0;while(niv<niveles&&(n>>niv)>512&&!((n>>(niv+1))%VEN))niv++;
        // Las sumas de z salen de las de su diferencia y, que entra en 16 bits con mucho menos ruido de redondeo:
        // R[j+1]=2R[j]-R[j-1]-Ry[j]+c[j]-c[j-1], con c[j] las puntas que separan sum z[i-1]z[i-1-j] de R[j]
        const int H=n>>niv,s0=std::min((orden+7)&~7,(n/8)&~7);S.niv=niv;S.s0=s0;S.orden=orden;S.hasta=n;
        const int bor=1<<niv;for(int h=1;h<=bor;h++)for(int j=0;j<=orden+1;j++)zp[h][j]=pesada(k.x,k.w,k.sube,h*H-j);double e0=0;{for(int j=0;j<=orden+1;j++)zp[8][j]=pesada(k.x,k.w,k.sube,s0-j);for(int i=0;i<s0;i++){const double q=pesada(k.x,k.w,k.sube,i);e0+=q*q;}}
        const double u=double(D(1)<<(2*k.sy));
        for(int h=0;h<1<<niv;h++){ETAPA(3,"correlar")const int a=h?h*H:s0,e=(h+1)*H,m=h?orden:std::min(orden,s0);L Y[K+8];if(pf.ancho)correlar32(k.dz_+MARGEN,a,e,(m+3)&~3,Y);else correlar(k.y(),k.y(),a,e,(m+3)&~3,Y);
            double* r=R[(1<<niv)+h];std::fill_n(r,K+8,0.);D s=0;for(int i=h*H/64;i<e/64;i++)s+=k.en[i];const double* za=h?zp[h]:zp[8];const double* zb=zp[h+1];r[0]=double(s)-(h?0:e0);const double p=za[1],q=zb[1];double c0=p*p-q*q;r[1]=r[0]+.5*(c0-(double(Y[0])-(pf.ancho?0:pf.resta*(e-a)*(1./12)))*u);
            for(int j=1;j<m;j++){const double c1=p*za[1+j]-q*zb[1+j];r[j+1]=2*r[j]-r[j-1]-double(Y[j])*u+c1-c0;c0=c1;}}
        for(int i=(1<<niv)-1;i>=1;i--)for(int j=0;j<=orden;j++)R[i][j]=R[2*i][j]+R[2*i+1][j];
        S.piso=(1-pf.resta)*(1./12)*u+pf.piso*esc*esc;}
    // Sin pesos y en coma flotante de 64 bits: para la unidad corta y para tonos casi puros, donde 24 bits no alcanzan
    void sumar_doble(Canal& k,Sumas& S,int n,int orden){const int s0=std::min((orden+7)&~7,(n/8)&~7);S.niv=0;S.s0=s0;S.orden=orden;const I* x=k.x;const int m=std::min(orden,s0);
        for(int j=0;j<=orden+1;j++){S.zp[8][j]=s0>=j?x[s0-j]:0;S.zp[1][j]=n>=j?x[n-j]:0;}
        std::fill_n(S.R[1],K+8,0.);for(int j=0;j<=m;j++){double a=0,b=0;int i=s0;for(;i+2<=n;i+=2){a+=double(x[i])*x[i-j];b+=double(x[i+1])*x[i+1-j];}if(i<n)a+=double(x[i])*x[i-j];S.R[1][j]=a+b;}
        S.piso=1./12;S.hasta=n;}
    void elegir(Canal& k,Sumas& S,int n,double lambda){auto& R=S.R;auto& zp=S.zp;static Pred P[8];const int niv=S.niv,s0=S.s0,orden=S.orden,H=n>>niv;const double piso=S.piso;
        auto nodo=[&](int i,int o,int m){const int s=o?0:s0;ajustar(o?zp[o/H]:zp[8],zp[(o+m)/H],(niv?m:S.hasta)-s,o?orden:std::min(orden,s0),R[i],lambda,piso,!o,P[i]);};
        nodo(1,0,n);k.nh=0;k.puntos=0;
        auto rec=[&](auto&& f,int i,int o,int m,int l)->void{
            if(l<niv){nodo(2*i,o,m/2);nodo(2*i+1,o+m/2,m/2);double t=P[2*i].puntos+P[2*i+1].puntos+2;if(t<P[i].puntos){f(f,2*i,o,m/2,l+1);f(f,2*i+1,o+m/2,m/2,l+1);return;}}
            k.h[k.nh]=P[i];k.largo[k.nh++]=m;k.puntos+=P[i].puntos;};
        rec(rec,1,0,n,0);}
    // zz, ss: si no son nulos, desde la muestra 32 deja el zigzag y las sumas
    void aplicar(Canal& k,int n,U* zz,D* ss){const I* x=k.x;const Pred& p=k.h[0];
        if(zz&&p.n<=32){resto<false>(x+p.n,k.r+p.n,32-p.n,p.n,p.a,p.b,k.qc);for(int h=0,o=0;h<k.nh;h++){const int d=h?0:32;resto<true>(x+o+d,(I*)zz+o+d,k.largo[h]-d,k.h[h].n,k.h[h].a,k.h[h].b,k.qc,ss+(o+d)/32);o+=k.largo[h];}k.hecho=true;return;}
        k.hecho=false;int o=0;for(int h=0;h<k.nh;h++){const int d=h?0:p.n;resto<false>(x+o+d,k.r+o+d,k.largo[h]-d,k.h[h].n,k.h[h].a,k.h[h].b,k.qc);o+=k.largo[h];}}
    // La cuenta corta pide que toda suma S=pred·2^qc entre en 32 bits con signo. Con |S|<=c<2^32 alcanza una prueba después de hacerla:
    // si S se hubiera pasado, la suma leída sería S±2^32, de módulo mayor que 2^32-c; pero lo leído es x-r y no pasa de A=(mx+rmax+1)·2^qc.
    // Si no, alcanza con que la primera suma sea chica y cada una cambie menos de 2^32-2A: para pasarse habría que saltar por encima de ese hueco.
    void residuo(Canal& k,int n,U* zz=nullptr,D* ss=nullptr){ETAPA(4,"residuo")
        const I* x=k.x;for(int h=0;h<k.nh;h++)armar(k.h[h]);k.qc=0;D co=0;bool probado=false,paso=false;constexpr D DOS=D(1)<<32;
        const Pred& p=k.h[0];int g=0;for(int i=p.n-1;i>=0;i--){g+=GANANCIA[std::abs(p.q[i])];k.extra[i]=std::min(24,(g+128)>>8);}
        I a[K]{};for(int i=0;i<p.n;i++){L s=1<<(Q-1);for(int j=0;j<i;j++)s+=L(a[j])*x[i-1-j];k.r[i]=I(U(x[i])-U(s>>Q));subir(a,i,reflexion(p.q[i]));}
        auto todas=[&](int t,auto f){co=0;for(int h=0;h<k.nh;h++){acortar(k.h[h],t);co=std::max(co,f(k.h[h]));}co+=D(1)<<t;return co+(D(2)*k.mx<<t)<DOS;};
        auto exacta=[&](int t){int o=0;for(int h=0;h<k.nh;h++){acortar(k.h[h],t);const int d=h?0:p.n;if(!entra(x+o+d,k.largo[h]-d,k.h[h].n,k.h[h].b))return false;o+=k.largo[h];}return true;};
        auto primeras=[&]{int o=0;for(int h=0;h<k.nh;h++){const int d=h?0:p.n;if(!entra(x+o+d,1,k.h[h].n,k.h[h].b))return false;o+=k.largo[h];}return true;};// con cota_paso, co ya incluye un A de más
        if(bits==16){const int qc=std::min(15,30-int(std::bit_width(k.mx)));if(qc>=12){
            for(int t=qc;t>=qc-pf.cede&&!k.qc;t--)if(todas(t,[&](const Pred& f){return cota(f,k.mx);}))k.qc=t;
            if(!k.qc){U d1,d2;quiebres(x,n,d1,d2);
                for(int t=qc;t>=qc-pf.cede&&!k.qc;t--)if(todas(t,[&](const Pred& f){return cota_fina(f,k.mx,d1,d2);}))k.qc=t;else if(todas(t,[&](const Pred& f){return cota_paso(f,d1,d2)+(D(k.mx)<<t);})&&primeras()){k.qc=t;paso=true;}
                if(!k.qc){probado=true;if(exacta(qc))k.qc=qc;}
#ifdef LAB
                n_quie++;n_entra+=probado;n_falla+=!k.qc;
#endif
            }}}
        aplicar(k,n,zz,ss);
        if(k.qc&&!probado&&co>=(D(1)<<31)-DOS/65536){D m=0;if(k.hecho){for(int i=1;i<n/32;i++)m=std::max(m,ss[i]);m=m/2+1;for(int i=p.n;i<32;i++)m=std::max(m,D(std::abs(L(k.r[i]))));}else for(int i=p.n;i<n;i++)m=std::max(m,D(std::abs(L(k.r[i]))));
            if(co+(((paso?2*m:m)+k.mx+3)<<k.qc)>=DOS&&!exacta(k.qc)){k.qc=0;aplicar(k,n,zz,ss);}}}
    // Diferencias de orden 1 a 4
    void polinomio(Canal& k,int n){const I* y=k.x;D t[5]{};for(int i=4;i<n;i++){const I a=y[i]-y[i-1],a1=y[i-1]-y[i-2],a2=y[i-2]-y[i-3],a3=y[i-3]-y[i-4],b1=a-a1,b2=a1-a2,b3=a2-a3,c1=b1-b2,c2=b2-b3;t[1]+=std::abs(a);t[2]+=std::abs(b1);t[3]+=std::abs(c1);t[4]+=std::abs(c1-c2);}
        int f=1;for(int i=2;i<5;i++)if(t[i]<t[f])f=i;k.fijo=f;k.hecho=false;k.nh=1;k.largo[0]=n;k.h[0]=Pred{};k.h[0].bits=LG.cn[0];k.qc=0;std::fill_n(k.r,f,0);
        for(int i=f;i<n;i++){I v=y[i];if(f==1)v-=y[i-1];else if(f==2)v+=y[i-2]-2*y[i-1];else if(f==3)v+=3*(y[i-2]-y[i-1])-y[i-3];else v+=6*y[i-2]-4*(y[i-1]+y[i-3])+y[i-4];k.r[i]=v;}}
    // Medidas en 1/256 de bit de log2, sin el término parejo
    double peor_tope=0;U ref_[2][NV];int libres=0;// tomas de cruce que todavía entran
   
    static int niv_c(const U* e,int nv){int s=0;for(int j=0;j<nv;j++)s+=VEN*lgq(e[j]+8);return s;}
    int nivel(const Canal& k,int h,int nn){int s=0;const D* q=suma+h*nn/32;for(int j=0;j<nn;j+=VEN){D a=0;if(k.hecho&&j)a=(q[j/32]+q[j/32+1]+q[j/32+2]+q[j/32+3])/16;else{for(int i=0;i<VEN;i++)a+=U(std::abs((k.hecho?(i<32?k.r[i]:desz(z[h*nn+i])):k.r[j+i])>>(j+i<k.h[0].n?k.extra[i]:0)));a/=8;}s+=VEN*lgq(a+8);}return s;}
    static I desz(U z){return I(z>>1)^-I(z&1);}
    int costo(const Canal& k,int h,int n,int nn){(void)n;return nivel(k,h,nn)+8*(k.fijo?LG.cn[0]+16*(2+25*k.fijo):[&]{int b=0;for(int i=0;i<k.nh;i++)b+=k.h[i].bits+16*k.h[i].frio;return b;}());}
    // ---- Cruce: un canal explica parte del residuo del otro ----
    void cruzar(int nn){ETAPA(12,"cruce")
        const int desde=std::max({c[0].h[0].n,c[1].h[0].n,c[0].fijo,c[1].fijo}),maxt=std::min(pf.cruce,(libres-1)|1),m=maxt/2,nv=nn/VEN;const double lam=pf.lambda*nn/4096.;F g[NV];static Y x_[2][NM+2*MARGEN];Y* x[2]={x_[0]+MARGEN,x_[1]+MARGEN};
        for(int j=0;j<nv;j++){D s[2]={2*VEN/4,2*VEN/4};for(int h=0;h<2;h++)for(int i=0;i<VEN;i++)s[h]+=D(std::abs(c[h].r[VEN*j+i]));g[j]=F(400*VEN)/__builtin_sqrtf(F(s[0])*F(s[1]));}
        const int d8=(desde+m+7)&~7;if(maxt<1||nn-d8<256)return;for(int h=0;h<2;h++){std::memset(x[h]+nn,0,sizeof(Y)*MARGEN);emparejar(c[h].r,0,nn,g,x[h]);}
        L t[24],q[24];const int lg=(maxt+3)&~3,fin=nn-8;correlar(x[1],x[0]+m,d8,fin,lg,t);// t[j]=suma r1[i]·r0[i+m-j]
        double TT[24],RR[2][24];double est=0;for(int l=0;l<maxt;l++){TT[l]=double(t[m+m-l]);est+=TT[l]*TT[l];}// TT[l]: r0 adelantado l-m
        L v[4];double var[2];for(int h=0;h<2;h++){correlar(x[h],x[h],d8,fin,4,v);var[h]=double(v[0]);}const int N=fin-d8;
        if(var[0]<1||var[1]<1||est*N<12*var[0]*var[1])return;
        for(int h=0;h<2;h++){correlar(x[h],x[h],d8,fin,lg,q);for(int l=0;l<maxt;l++)RR[h][l]=double(q[l]);}
        double gm[2]={0,0};int nt_[2]={0,0},cq_[2][17],des_[2];double meta_[2];
        for(int s=0;s<2;s++){const double* R=RR[s];double Lc[17][17],u[17],mejor=0,gan=0;int lag[17],gana=0;
            for(int i=0;i<maxt;i++){lag[i]=i&1?-(i+1)/2:i/2;double e=TT[(s?-lag[i]:lag[i])+m],v=R[0]*1.0005;
                for(int j=0;j<i;j++){double z=R[std::abs(lag[i]-lag[j])];for(int k=0;k<j;k++)z-=Lc[i][k]*Lc[j][k];z*=Lc[j][j];Lc[i][j]=z;e-=z*u[j];v-=z*z;}
                Lc[i][i]=1/__builtin_sqrt(std::max(v,1e-5*R[0]));u[i]=e*Lc[i][i];gan+=u[i]*u[i];
                if(i==0||i==2||i==4||i==6||i==8||i==12||i==16){const double b=-.5*nn*lg2(std::max(1e-6,1-gan/var[1-s]))-(5+lam)*(i+1)-6;if(b>mejor){mejor=b;gana=i+1;}}}
            if(!gana)continue;double be[17],pico=1e-6;for(int i=gana-1;i>=0;i--){double v=u[i];for(int j=i+1;j<gana;j++)v-=Lc[j][i]*be[j];be[i]=v*Lc[i][i];pico=std::max(pico,be[i]<0?-be[i]:be[i]);}
            int d=8;while(d&&pico*(1<<d)>127)d--;gm[s]=mejor;nt_[s]=gana;des_[s]=d;meta_[s]=9;
            for(int i=0;i<gana;i++){const double y=std::clamp(be[i]*(1<<d),-32000.,32000.);const int q=int(y<0?y-.5:y+.5);cq_[s][gana/2+lag[i]]=q;meta_[s]+=i<1?8:1+2*(std::bit_width(1+zig(q))-1);}}
        const int s=gm[1]>gm[0];if(!nt_[s])return;
        static I a_[NM+2*MARGEN],b[NM];I* a=a_+MARGEN;std::memcpy(a,c[s].r,4*nn);std::memset(a+nn,0,4*MARGEN);std::memcpy(b,c[1-s].r,4*nn);
        D su=0;U mx=alturas(a,nn);for(int i=0;i<nt_[s];i++)su+=D(std::abs(cq_[s][i]));const bool co=su*mx+(D(1)<<des_[s])<(D(1)<<31);
        const int real=std::max({c[0].h[0].n,c[1].h[0].n,c[0].fijo,c[1].fijo});
        switch(nt_[s]){
            #define X_(k) case k:cruzar_<k>(a,b,nn,real,cq_[s],des_[s],co);break;
            X_(1)X_(3)X_(5)X_(7)X_(9)X_(13)X_(17)
            #undef X_
        }
        auto cuenta=[&](const I* r){int t=0;for(int o=0;o<nn;o+=64){D a=0;for(int i=0;i<64;i++)a+=U(std::abs(r[o+i]));t+=64*lgq(4*a+77);}return t/256.;};
        if(cuenta(c[1-s].r)-cuenta(b)-meta_[s]-lam*nt_[s]<=0)return;
        std::memcpy(c[1-s].r,b,4*nn);taps=nt_[s];cdes=des_[s];std::copy_n(cq_[s],taps,cq);rev=s;ccorto=co;}
    // ---- Cortes por programación dinámica, con todos los códigos ----
    void planear_fino(int total){ETAPA(5,"planear fino")
        const int b=total/32;static int P[2*NM/32+1][8*23+1];static int est[2*NM/32];int g0=99,g1=0;
        for(int j=0;j<b;j++){const D s=suma[j];int e=-1;if(s){const D w=s*274+(D(92)<<5);const int q=std::bit_width(w)-1;e=std::clamp(4*(q-13)+int((w>>(q-2))&3)-2,0,91)>>2;g0=std::min(g0,e);g1=std::max(g1,e);}est[j]=e;}
        if(g0>g1)g0=g1=0;g0=std::max(0,g0-1);g1=std::min(22,g1+2);const int ng=g1-g0+1,nc=8*ng+1;std::fill_n(P[0],nc,0);
        for(int j=0;j<b;j++){const int* a=P[j];int* c=P[j+1];const int e=est[j];
            if(e<0){for(int g=0;g<ng;g++)for(int l=0;l<8;l++)c[8*g+l]=a[8*g+l]+32*16*(g0+g)+16*T.costo[g0+g>0][0][l];c[nc-1]=a[nc-1];continue;}
            const int d=std::max(g0,e-1),h=std::min(g1,e+1);U S[4][8];alignas(16) B w[16];int K0=-9;int v[8];
            for(int g=d;g<=h;g++){U* s=S[g-d];std::fill_n(s,8,0);
                if(g==0){parejas(z+32*j,0,w);sumar8(w,T.costo[0],s);K0=0;for(int l=0;l<8;l++)v[l]=int(s[l]);}
                else{if(K0!=g-1)parejas(z+32*j,g-1,w);U q[8]{};sumar8(w,T.costo[1],q);parejas(z+32*j,g,w);K0=g;sumar8(w,T.costo[1],s);
                    for(int l=0;l<8;l++)v[l]=estrechar[12+(l&3)+16*(l>>2)]?int(q[l])+16*32*(g-1):int(s[l])+16*32*g;}
                for(int l=0;l<8;l++)c[8*(g-g0)+l]=a[8*(g-g0)+l]+v[l];
                if(g==d)for(int f=g0;f<d;f++)for(int l=0;l<8;l++)c[8*(f-g0)+l]=a[8*(f-g0)+l]+v[l]+4000*(d-f);
                if(g==h)for(int f=h+1;f<=g1;f++)for(int l=0;l<8;l++)c[8*(f-g0)+l]=a[8*(f-g0)+l]+v[l]+16*32*(f-h);}
            c[nc-1]=a[nc-1]+(1<<20);}
        int tmp[8*23+1],del[8*23+1]{},cod[8*23+1];static int best[2*NM/32+1],de[2*NM/32+1],que[2*NM/32+1];std::fill_n(best,b+1,1<<30);best[0]=8*16;que[0]=-1;
        for(int c=0;c<nc-1;c++)cod[c]=8+4*(g0+(c>>3))+(c&3)+((c&4)<<5);cod[nc-1]=126;
        for(int j=0;j<b;j++){const int ant=que[j];if(ant>=0)for(int c=0;c<nc;c++)del[c]=LG.del[B(cod[c]-cod[ant])];const int* p0=P[j];
            for(int h=0;h<6&&j+(1<<h)<=b;h++){const int q=j+(1<<h),base=best[j]+LG.largo[h+1];const int* p1=P[q];int m=1<<30;
                for(int c=0;c<nc;c++){const int v=p1[c]-p0[c]+del[c];tmp[c]=v;m=std::min(m,v);}
                if(base+m<best[q]){int g=0;while(tmp[g]!=m)g++;best[q]=base+m;de[q]=j;que[q]=g;}}}
        nt=0;for(int q=b;q>0;q=de[q]){const int e=cod[que[q]];tr[nt++]={32*(q-de[q]),B(e),B(e==126||(e&127)<12?0:((e&127)-8)/4-estrechar[12+(e&3)+16*(e>>7)])};}
        std::reverse(tr,tr+nt);const U* p=z;B* w=par;for(int i=0;i<nt;i++){if(tr[i].esc!=126)for(int j=0;j<tr[i].largo;j+=32)parejas(p+j,tr[i].k,w+j/2);p+=tr[i].largo;w+=tr[i].largo/2;}}
    // ---- Tramos: árbol de sumas para los cortes, después una pasada exacta por tramo ----
    ENLINEA int modelo(int n,D s){return s?n*(lgq(s*256/U(n)+pf.c0)-lgq(U(pf.c0))):0;}// bits·256, salvo un término parejo
    void planear(int total){ETAPA(5,"planear")
        nt=0;const int b=total/32,lado=pf.lado*16;
        for(int o=0;o<b;){int t=32;while(t>b-o||o%t)t/=2;
            // de abajo hacia arriba en una raíz de t bloques
            int c[64];D s[64];B corte[64];for(int i=0;i<t;i++){s[t+i]=suma[o+i];c[t+i]=modelo(32,s[t+i])+lado;corte[t+i]=0;}
            for(int i=t-1,m=0;i>=1;i--){s[i]=s[2*i]+s[2*i+1];m=32*(t>>(31-std::countl_zero(U(i))));const int e=modelo(m,s[i])+lado,d=c[2*i]+c[2*i+1];corte[i]=d<e;c[i]=d<e?d:e;}
            auto rec=[&](auto&& f,int i,int l)->void{if(corte[i]){f(f,2*i,l/2);f(f,2*i+1,l/2);return;}tr[nt].largo=32*l;tr[nt++].esc=0;suma_t[nt-1]=s[i];};rec(rec,1,t);o+=t;}
        int ant=-1;const U* p=z;B* w=par;
        for(int i=0;i<nt;i++){Tramo& t=tr[i];const int n=t.largo;const D s=suma_t[i]*32/U(n);
            if(!s&&!suma_t[i]){t.esc=126;t.k=0;ant=126;p+=n;w+=n/2;continue;}
            const D q=s*274+(D(92)<<5);const int l=std::bit_width(q)-1;int e=std::clamp(4*(l-13)+int((q>>(l-2))&3)-2,0,91);
            alignas(16) U co[8]{};int cod[8],m=1<<30,cual=0,k;
            const int salta=n>=32*pf.pares?pf.pares:1;auto sumar=[&](int g,const B* w){for(int j=0;j<n;j+=32*salta)sumar8(w+j/2,T.costo[g],co);};
            auto medir=[&](int k,int g,B* w){std::fill_n(co,8,0);for(int j=0;j<n;j+=32)parejas(p+j,k,w+j/2);sumar(g,w);};
            auto cods=[&](int g){const bool alto=g<22;const int a=8+4*g;const int s[8]={a+3,a+129,a+130,a+131,alto?a+4:-1,alto?a+5:-1,alto?a+6:-1,alto?a+132:-1};std::copy_n(s,8,cod);};
            auto elegir=[&](int kk,int fijo){for(int j=0;j<8;j++){if(cod[j]<0)continue;const int v=int(co[j])*salta+fijo+(ant<0?0:LG.del[B(cod[j]-ant)]);if(v<m){m=v;cual=cod[j];k=kk;}}};
            // e: escala en cuartos de octava, desde 8. Con corrimiento k conviven 15,29,30,31 del grupo k y 12,13,14,28 del k+1
            const int g=std::clamp((e-pf.corre)>>2,0,22);
            if(g==0){medir(0,0,w);for(int j=0;j<8;j++)cod[j]=8+(j&3)+128*(j>>2);elegir(0,0);
                std::fill_n(co,8,0);sumar(2,w);cod[0]=cod[1]=cod[2]=cod[3]=-1;cod[4]=12;cod[5]=13;cod[6]=14;cod[7]=12+128;elegir(0,0);}
            else{medir(g,2,w);cods(g);elegir(g,16*g*n);}
            // si ganó un código de la punta, puede convenir el corrimiento de al lado
            if(pf.vecino&&g){const int v=cual==8+4*g+3||cual==8+4*g+1+128?g-1:cual==14+4*g||cual==12+4*g+128?g+1:-1;
                if(v>0&&v<=22){const int antes=k;alignas(16) static B w2[NM];medir(v,2,w2);cods(v);elegir(v,16*v*n);if(k!=antes)std::memcpy(w,w2,n/2);}}
            t.esc=B(cual);t.k=B(k);ant=cual;p+=n;w+=n/2;}
    }
    D suma_t[2*NM/32+1];
    int costo_plan(){return 0;}
    // ---- rANS, de atrás para adelante ----
    struct Op{U ini;W f;B p;};Op op[2*(8*(K+1)+8)];int no=0;
    void sim(U ini,U f,int p){op[no++]={ini,W(f),B(p)};}
    static ENLINEA void meter(D& v,U*& w,const Op& a){if(v>=D(a.f)<<(63-a.p)){*--w=U(v);v>>=32;}v=((v/a.f)<<a.p)+v%a.f+a.ini;}
    // Un trozo de hasta 128 residuos. C: bits bajos dentro del estado; con 10 o más van sueltos y C=0.
    template<int NE,int C> APARTE static U* trozo(const Tabla* tb,const U* p,const B* y,int q,int k,U* w,D* x){
        D a=x[0],b=x[1],c=x[2],d=x[3];constexpr U ma=(1u<<C)-1;p+=q;y+=q/2;
        #define S_(v,h) {const U s=y[h];const Tabla* g=tb+s;U f=g->f;const U ba=C?(p[2*(h)]&ma)|(p[2*(h)+1]&ma)<<C:0;if(__builtin_expect(!f,0)){*--w=p[2*(h)]>>k|(p[2*(h)+1]>>k)<<16;g=tb+256;f=g->f;}\
            w[-1]=U(v);const bool m=(v>>(51-2*C))>=f;w-=m;v=__builtin_unpredictable(m)?v>>32:v;v=v+g->ini+(D(((unsigned __int128)v*g->rcp)>>64)>>(g->des&63))*g->cm;v=v<<(2*C)|ba;}
        if constexpr(NE==4)for(int i=0;i<q;i+=8){p-=8;y-=4;S_(d,3)S_(c,2)S_(b,1)S_(a,0)}
        else for(int i=0;i<q;i+=2){p-=2;y--;S_(a,0)}
        #undef S_
        x[0]=a;x[1]=b;x[2]=c;x[3]=d;return w;}
    template<int NE> U* cifrar(int nn,U* fin){ETAPA(6,"cifrar")
        const int total=2*nn;U* w=fin;D x[4]={};for(int j=0;j<NE;j++)x[j]=L0|sue.tomar(31*j,31);
        const int cola=sue.t-31*NE;if(cola>0){const int q=(cola+31)/32;w-=q;for(int i=0;i<q;i++)w[i]=sue.tomar(31*NE+32*i,32);}
        static constexpr auto fn=[]<int... C>(std::integer_sequence<int,C...>){return std::array<U*(*)(const Tabla*,const U*,const B*,int,int,U*,D*),10>{trozo<NE,C>...};}(std::make_integer_sequence<int,10>{});
        static constexpr auto fc=[]<int... C>(std::integer_sequence<int,C...>){return std::array<void(*)(const U*,int,U*),13>{crudos<10+C>...};}(std::make_integer_sequence<int,13>{});
        const U* p=z+total;const B* y=par+nn;
        for(int i=nt-1;i>=0;i--){const Tramo& t=tr[i];const int l=std::countr_zero(U(t.largo))-4,f=(t.esc&127)<12?16*(t.esc>>7)+(t.esc&127):16*(t.esc>>7)+12+(t.esc&3);p-=t.largo;y-=t.largo/2;
            if(t.esc!=126){if(!(T.hay>>f&1))T.fila(f);const int k=t.k;
                for(int o=(t.largo-1)&~127;o>=0;o-=128){const int q=std::min(128,t.largo-o);w=fn[k<10?k:0](T.e[f],p+o,y+o/2,q,k,w,x);
                    if(k>=10){w-=q*k/32;fc[k-10](p+o,q,w);}
                }}
            meter(x[0],w,{LG_ini.largo[l],frecuencias_largo[l],11});
            if(i)
{const B d=B(t.esc-tr[i-1].esc);meter(x[0],w,{LG_ini.delta[d],frecuencias_delta[d],11});}else meter(x[0],w,{U(t.esc)*16,16,12});}
        for(int i=no-1;i>=0;i--)meter(x[0],w,op[i]);
        for(int j=NE-1;j>=0;j--){*--w=U(x[j]>>32);*--w=U(x[j]);}
        return w;}
    const B* cerrar(U* w,U* fin,int n,U numero,int modo,size_t& largo){
ETAPA(7,"cerrar, CRC")        if(n!=N){*--w=n;modo|=CORTA;}w-=3;const U tot=U(fin-w);w[0]=MARCA|tot<<16;w[1]=numero|U(modo)<<24;U c=crc((B*)w,8);w[2]=crc((B*)(w+3),4*size_t(tot)-12,c);largo=4*size_t(tot);return (B*)w;}
    const B* simple(int modo,const B* q,size_t bytes,int n,U numero,size_t& largo){U* fin=sal+CAP;U* w=fin-(bytes+3)/4;if(bytes){fin[-1]=0;std::memcpy(w,q,bytes);}return cerrar(w,fin,n,numero,modo,largo);}
    // La última unidad, si es corta, se prueba de varias formas: es una sola por archivo
    const B* unidad(const B* q,int n,U numero,size_t& largo){const B* b=una(q,n,numero,largo);if(n>=N||n<9)return b;
        static B guarda[4*CAP];const Perfil antes=pf;std::memcpy(guarda,b,largo);
        const int veces=std::min(24,(antes.fino?24000:6000)/n);// gasto acotado: cerca de 4 millones de instrucciones
        for(int i=0;i<veces;i++){static constexpr int O[6]={16,32,8,24,4,12};pf=antes;pf.orden=O[i%6];pf.previo=0;pf.fino=antes.fino||n<=512;pf.mira=1;pf.cruce=i%12>=6?17:0;pf.doble=i<12;pf.ancho=true;size_t l;b=una(q,n,numero,l);if(l<largo){largo=l;std::memcpy(guarda,b,l);}}
        pf=antes;return guarda;}
    const B* una(const B* q,int n,U numero,size_t& largo){ETAPA(8,"unidad, abrir y copiar")
        const int paso=bits/4,nn=(n+VEN-1)/VEN*VEN,nv=nn/VEN;I* u=u_+MARGEN;I* v=v_+MARGEN;
        bits==16?abrir16(q,n,u,v):abrir24(q,n,u,v);
        for(int i=n;i<nn;i++){u[i]=u[n-1];v[i]=v[n-1];}
        const int baja=bits==16?0:4;
        {ETAPA(11,"curvatura")const int mu=pf.mira;if(mu==4)curvatura<4>(u,v,nn,cur,0);else if(mu==2)curvatura<2>(u,v,nn,cur,0);else curvatura<1>(u,v,nn,cur,baja);}
        const int aj=pf.mira==4?1:pf.mira==2?2:3-baja;for(int j=0;j<nv;j++)for(int e=0;e<4;e++)cur[j][e]=aj>=0?cur[j][e]>>aj:cur[j][e]<<-aj;// a dieciseisavos por muestra
        {const L d=L(u[0]),e=L(v[0]),d1=L(u[1])-2*d,e1=L(v[1])-2*e;auto ab=[](L x){return D(x<0?-x:x);};// las dos primeras ven el salto desde cero
            const L s[4]={L(ab(d)+ab(d1)),L(ab(e)+ab(e1)),L(ab((d+e)>>1)+ab((d1+e1)>>1)),L(ab(d-e)+ab(d1-e1))};for(int h=0;h<4;h++)cur[0][h]=U(std::max<L>(0,L(cur[0][h])-((s[h]*pf.mira)>>3)-1));}
        if(!((u[0]^u[n-1])|(v[0]^v[n-1]))&&!std::memcmp(q,q+paso,size_t(n-1)*paso)){// constante
            if(!u[0]&&!v[0])return simple(VACIA,nullptr,0,n,numero,largo);return simple(VACIA|LITERAL,q,paso,n,numero,largo);}
        int niv[4]{};for(int j=0;j<nv;j++)for(int e=0;e<4;e++)niv[e]+=lgq(cur[j][e]+8);
        {U o=0;for(int i=0;i<16;i++)o|=u[i]|v[i];if(!(o&1)){U t[4]{};for(int i=0;i<nn;i++){const U a=u[i],b=v[i];t[0]|=a;t[1]|=b;t[2]|=U(I(a+b)>>1);t[3]|=a-b;}// bits bajos en cero: cada canal los ahorra por su cuenta
            for(int e=0;e<4;e++)if(t[e]){const int d=std::countr_zero(t[e]);niv[e]=0;for(int j=0;j<nv;j++)niv[e]+=lgq((cur[j][e]>>d)+8);}}}
        static constexpr int P[4][2]={{0,1},{2,3},{0,3},{3,1}};int base=0;for(int e=1;e<4;e++)if(niv[P[e][0]]+niv[P[e][1]]<niv[P[base][0]]+niv[P[base][1]])base=e;
        taps=0;rev=0;no=0;sue.nuevo();
        for(int h=0;h<2;h++){Canal& k=c[h];const int s=P[base][h];I* x=k.x_+MARGEN;k.fijo=0;k.x=s==0?u:s==1?v:x;if(s==2)centro(u,v,nn,x);else if(s==3)diferencia(u,v,nn,x);
            {ETAPA(10,"alturas")k.mx=alturas(k.x,nn);}k.des=k.mx?std::countr_zero(k.mx):0;U e[NV];for(int j=0;j<nv;j++)e[j]=cur[j][s];U e0[NV];
            if(k.des){for(int i=0;i<nn;i++)x[i]=k.x[i]>>k.des;k.x=x;k.mx>>=k.des;for(int j=0;j<nv;j++)e[j]>>=k.des;}
            std::copy_n(e,nv,e0);double esc=pesar(k,nn,e);
            if(pf.previo){sumar(k,su_[h],nn,pf.previo,0,esc);elegir(k,su_[h],nn,0);residuo(k,nn);const int p0=k.h[0].n;for(int i=0;i<p0;i++)k.r[i]>>=k.extra[i];
                for(int j=0;j<nv;j++){D a=0;for(int i=0;i<VEN;i++)a+=U(std::abs(k.r[VEN*j+i]));e[j]=U(a>>3);}esc=pesar(k,nn,e);}
            if(pf.doble)sumar_doble(k,su_[h],n,pf.orden);else sumar(k,su_[h],nn,pf.orden,pf.niveles,esc);elegir(k,su_[h],nn,pf.lambda);std::copy_n(e0,nv,ref_[h]);}
        // precio de lectura: si los dos filtros juntos pasan el tope, se eligen de nuevo más caros sobre las mismas sumas
        auto tomas=[&]{int t=0;for(int h=0;h<2;h++)for(int i=0;i<c[h].nh;i++)t+=c[h].largo[i]*((c[h].h[i].n+3)&~3);return t;};
        int to=tomas();const int cabe=int(2*pf.tope*nn);for(double la=pf.lambda<2?2:pf.lambda;to>cabe&&la<1000;to=tomas()){la*=pf.sube;for(int h=0;h<2;h++)elegir(c[h],su_[h],nn,la);}
        for(int h=0;h<2;h++){Canal& k=c[h];const U* e0=ref_[h];
            const bool junto=n==nn&&!pf.cruce;residuo(k,nn,junto?z+h*nn:nullptr,suma+h*nn/32);
            // tono casi puro: el residuo es más de 4096 veces menor que la señal y la precisión de las sumas puede no alcanzar
            if(!pf.doble&&nivel(k,h,nn)<nn*(lgq(k.mx+1)-9*256)){const int antes=costo(k,h,n,nn);static Pred p[8];int l[8];std::copy_n(k.h,k.nh,p);std::copy_n(k.largo,k.nh,l);const int nh=k.nh;
                sumar_doble(k,su_[h],nn,pf.orden);elegir(k,su_[h],nn,pf.lambda);residuo(k,nn,junto?z+h*nn:nullptr,suma+h*nn/32);
                if(costo(k,h,n,nn)>antes||tomas()>cabe){k.nh=nh;std::copy_n(p,nh,k.h);std::copy_n(l,nh,k.largo);residuo(k,nn,junto?z+h*nn:nullptr,suma+h*nn/32);}}
            // si el filtro apenas mejora a la segunda diferencia, puede ganar un polinomio
            if(nn>8&&nivel(k,h,nn)+8*(k.h[0].bits+16*k.h[0].frio)>=niv_c(e0,nv)+8*16*50){const int antes=costo(k,h,n,nn);static Canal o;const Pred p=k.h[0];const int nh=k.nh,qc=k.qc,l0=k.largo[0];const bool he=k.hecho;std::memcpy(o.r,k.r,4*nn);polinomio(k,nn);if(costo(k,h,n,nn)>=antes){k.fijo=0;k.h[0]=p;k.nh=nh;k.largo[0]=l0;k.qc=qc;k.hecho=he;std::memcpy(k.r,o.r,4*nn);if(he)residuo(k,nn,z+h*nn,suma+h*nn/32);}}
            if(n<nn)std::memset(k.r+n,0,4*(nn-n));
            for(int i=0;i<k.h[0].n;i++){k.bajos[i]=U(k.r[i])&((1u<<k.extra[i])-1);k.r[i]>>=k.extra[i];}}
        libres=(cabe-tomas())/nn;// los reintentos pueden haber cambiado los órdenes
        if(pf.cruce)cruzar(nn);
#ifdef LAB
        if(n==N)peor_tope=std::max(peor_tope,(tomas()+taps*nn)/(2.*nn));
#endif
        return terminar(q,n,nn,numero,base,largo);}
    const B* terminar(const B* q,int n,int nn,U numero,int base,size_t& largo){
ETAPA(9,"terminar, zigzag y sueltos")        for(int h=0;h<2;h++){Canal& k=c[h];
            int hj=0;auto nodo=[&](auto&& f,int l,int nv)->void{const Pred& p=k.h[hj];if(l>512&&nv<3){const bool corte=k.largo[hj]<l;sim(corte?0:PARTIR[nv],corte?PARTIR[nv]:4096-PARTIR[nv],12);if(corte){f(f,l/2,nv+1);f(f,l/2,nv+1);return;}}
                sim(LG_ini.n[p.n],frec_n[p.n],12);for(int i=0;i<p.n;i++){const int s=p.q[i]+QMAX;sim(LG_ini.q[i][s],frec_q[i][s],12);}hj++;};nodo(nodo,nn,0);
            sue.put(k.des!=0,1);if(k.des)sue.put(k.des,5);sue.put(k.qc,4);sue.put(k.fijo!=0,1);if(k.fijo)sue.put(k.fijo-1,2);}
        for(int i=0;i<8;i++)if(TAPS[i]==taps)sue.put(i,3);
        if(taps){sue.put(cdes,4);for(int i=0;i<taps;i++){const U y=zig(cq[i])+1;const int b=std::bit_width(y)-1;sue.put(1u<<b,b+1);sue.put(y-(1u<<b),b);}}
        for(int h=0;h<2;h++){Canal& k=c[h];for(int i=0;i<k.fijo;i++)sue.put(k.x[i],25);for(int i=0;i<k.h[0].n;i++)sue.put(k.bajos[i],k.extra[i]);
            doblar(k.r,k.hecho?32:nn,z+h*nn,suma+h*nn/32);}
        sue.fin();if(pf.fino)planear_fino(2*nn);else planear(2*nn);U* fin=sal+CAP;U* w=cifrar<4>(nn,fin);int modo=base<<4|(rev?REVES:0)|(ccorto&&taps?CRUCE_CORTO:0);
        if(fin-w<88){w=cifrar<1>(nn,fin);modo|=UNO;}
        const B* r=cerrar(w,fin,n,numero,modo,largo);if(largo<size_t(n)*(bits/4)+12)return r;
        return simple(LITERAL,q,size_t(n)*(bits/4),n,numero,largo);}
};
}
