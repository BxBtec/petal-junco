// Si los instrumentos suben y bajan de volumen, el mínimo cuadrático
// pondera sobre todo los ataques fuertes. Ajustar también sobre las colas
// y los silencios, que ocupan tiempo y pueden costar más bits en conjunto.
// El lector sigue recibiendo hasta cinco ganancias Q11 por canal.
#pragma once
#include "../memoria/motivos.hpp"
#include "../onda/lpc.hpp"
namespace onda::armonia {
using memoria::Link;
constexpr int P=memoria::P,span=64;
struct Momentos {
    double gram[P+1][P+1];
    double costo(const double* a,int k)const{
        double sum=gram[0][0];
        for(int j=0;j<k;j++){
            auto y=gram[j+1];
            double z=y[0];
            for(int l=0;l<j;l++)z-=y[l+1]*a[l];
            sum+=a[j]*(a[j]*y[j+1]-2*z);
        }
        return std::max(0.,sum);
    }
    bool resolver(double* a,int k){
        // Cholesky con regularización relativa a la energía de cada fuente.
        for(int j=1;j<=k;j++){
            auto v=gram[j];
            double floor=v[j]*.000003+1.e-7;
            for(int l=1;l<j;l++){
                auto u=gram[l];
                double c=v[l];
                for(int t=1;t<l;t++)c-=v[t]*u[t];
                v[l]=c/u[l];
                v[0]-=v[l]*u[0];
                v[j]-=v[l]*v[l];
            }
            v[j]=std::sqrt(std::max(0.,v[j])+floor);
            v[0]/=v[j];
        }
        for(int j=k;j>=1;j--){
            auto v=gram[j];
            double y=v[0];
            for(int l=j+1;l<=k;l++)y-=a[l-1]*gram[l][j];
            a[j-1]=y/v[j];
            if(!(std::abs(a[j-1])<4.))return false;
        }
        return true;
    }
};
struct Taller {
    alignas(64) I y[P+1][N];
    Momentos cell[N/span];
    Link ajustar(I* x,int pos,int m,const Link& previo,int modo){
        if(!previo.k || m<128 || m>N || pos<32 || modo<=0)return previo;
        Link prueba=previo;
        int orden=modo==1 || modo==5?0:modo==3 || modo==7?32:16;
        if(modo>=5){
            int d=previo.delay[0];
            for(int off:{-1,1,-2,2}){
                if(prueba.k==P)break;
                int t=d+off;
                if(t<=0 || t>memoria::MaxDelay || t>pos-orden ||
                   std::find(prueba.delay,prueba.delay+prueba.k,t)!=prueba.delay+prueba.k)continue;
                prueba.delay[prueba.k++]=t;
            }
        }
        int k=prueba.k;
        for(int i=0;i<k;i++)if(pos-prueba.delay[i]<orden)return previo;
        auto p=orden?fit(x,m,orden):Predictor{};
        const I* src[P+1]{};
        for(int j=0;j<=k;j++){
            auto z=x-(j?prueba.delay[j-1]:0);
            if(p.n){predict<false>(z,y[j],m,p);src[j]=y[j];}
            else src[j]=z;
        }
        double energia=0;
        for(int t=0;t<m;t+=span){
            auto& g=cell[t/span].gram;
            int n=std::min(span,m-t);
            for(int j=0;j<=k;j++)for(int l=0;l<=j;l++)
                g[j][l]=memoria::scalar(src[j]+t,src[l]+t,n);
            energia+=g[0][0];
        }
        if(energia<m)return previo;
        auto bits=[](const Link& r){return 16.*r.k+14*(r.equal?1:r.k);};
        double w[P]{};
        for(int j=0;j<previo.k;j++)w[j]=double(previo.delta(j))/memoria::Unit;
        auto mejor=previo;
        double min=1.e100;
        int pasadas=modo==4 || modo==8?1:3;
        // El costo suma entropías locales. La derivada del logaritmo
        // pondera cada matriz por la inversa de la energía residual.
        for(int paso=0;paso<=pasadas;paso++){
            double loss=0;
            Momentos a{};
            for(int t=0;t<m;t+=span){
                auto& b=cell[t/span];int n=std::min(span,m-t);
                double v=.25+b.costo(w,k)/n;
                loss+=.5*n*fijo::log2(v);
                double peso=pasadas==1?1.:1./(v+0.00003*energia/m);
                if(paso==pasadas)continue;
                for(int j=1;j<=k;j++)for(int l=0;l<=j;l++)
                    a.gram[j][l]+=b.gram[j][l]*peso;
            }
            const auto& actual=paso?prueba:previo;
            loss+=bits(actual);
            if(loss<min){min=loss;mejor=actual;}
            if(paso==pasadas || !a.resolver(w,k))break;
            prueba.equal=false;
            for(int j=0;j<k;j++){
                prueba.gain[j]=memoria::quant(w[j]);
                w[j]=double(prueba.gain[j])/memoria::Unit;
            }
        }
        return mejor;
    }
};
inline Link ajustar(I* x,int pos,int m,const Link& v,int modo){
    thread_local std::unique_ptr<Taller> t;
    if(!t)t.reset(new Taller);
    return t->ajustar(x,pos,m,v,modo);
}
}
