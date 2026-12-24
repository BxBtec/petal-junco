// PETAL Memoria. Una familia de apariciones se representa como una
// combinación cuantizada de hasta cinco fragmentos ya reconstruidos.
// No se guardan muestras de referencia externas al archivo.
#pragma once
#include "../onda/bloque.hpp"
#include "../alta/ecos.hpp"
#include <set>
#include <unordered_map>
#include <numeric>
#include <memory>
#include <utility>
#include "../ruta/unisono/entero.hpp"

namespace memoria {
using namespace onda;
constexpr int S=1024,P=5,MaxDelay=(1<<24)-1,Frac=11,Unit=1<<Frac,Cap=14;
constexpr int largest=8192;
static_assert(N%S==0);
struct Link{
    int k=0;
    int delay[P]{};
    int gain[P]{};
    bool equal=false;
    int delta(int j)const{return equal?gain[0]:gain[j];}
    // Referencias a muestras ya decodificadas, aun cuando las dos ventanas
    // se solapen. Se resta en sentido modular para cubrir todo int32.
    template<class Fetch>
    U estimate(int i,Fetch fetch)const{
        L w=Unit/2;
        for(int j=0;j<k;j++)w+=L(delta(j))*fetch(i-delay[j]);
        return U(w>>Frac);
    }
    void encode(onda::Fuente x,I* dst,int n)const{
        static_assert(Unit==2048 && P==5);
        petal::ruta::entero::codificar(*this,x,dst,n);
    }
};
struct Config{
    int many=P;
    int seconds=0;
    bool equal=false,periods=false,phrases=true,sham=false,drift=false,shuffle=false;
    bool blend=false,neighbors=false,refine=false;
    int spacing=0,match=0;
};
template<int Count> struct Proposals{
    int d[Count]{};
    double norm[Count]{},score[Count]{},match[Count]{};
    int n=0;
    void add(int lag,double v,double xy){
        if(v<=0)return;
        double r=xy*xy/v;
        if(n==Count && r<=score[n-1])return;
        int at=std::min(n,Count-1);
        while(at && r>score[at-1]){
            score[at]=score[at-1];d[at]=d[at-1];norm[at]=norm[at-1];match[at]=match[at-1];
            --at;
        }
        d[at]=lag;norm[at]=v;score[at]=r;match[at]=xy;
        n=std::min(Count,n+1);
    }
};
using Candidates=Proposals<Cap>;
inline double scalar(const I* a,const I* b,int n){
#if defined(__clang__)
#endif
    float s[8]{};int i=0;
    for(;i+8<=n;i+=8)for(int h=0;h<8;h++)s[h]+=float(a[i+h])*float(b[i+h]);
    for(;i<n;i++)s[i&7]+=float(a[i])*float(b[i]);
    return double(fijo::juntar(s));
}
inline double price(const I* a,int n){
#if defined(__clang__)
#endif
    double v=0;
    for(int i=0;i<n;i+=ans::H){
        int m=std::min(ans::H,n-i);
        float sum=0,sq=0;
        float p[8]{},q[8]{};int j=0;
        for(;j+8<=m;j+=8)for(int h=0;h<8;h++){const float s=float(a[i+j+h]);p[h]+=std::abs(s);q[h]+=s*s;}
        for(;j<m;++j){const float s=float(a[i+j]);p[j&7]+=std::abs(s);q[j&7]+=s*s;}
        sum=fijo::juntar(p);sq=fijo::juntar(q);
        if(sum>0)v+=m*std::max(0.,std::min(2.0471+.5*fijo::log2(double(sq)/m),2.4427+fijo::log2(double(sum)/m)));
    }
    return v;
}
inline int quant(double g){
    return int(std::lround(std::clamp(g*Unit,-8191.,8191.)));
}
// Gram-Schmidt incremental. Se prueba el vecino de mayor explicación
// parcial, se reajustan todos los pesos y se cobra cada parámetro.
// En el control de media se obliga a dar el mismo peso a cada aparición.
template<int Count,class Product>
inline Link choose_by(onda::Fuente x,int n,const Proposals<Count>& pool,double var,int spacing,
                      const Config& cfg,const Product& product){
    Link winner;
    if(!pool.n || pool.score[0]*n<var*17 || !var)return winner;
    double best=price(x,n),remaining=var;
    double ch[Count][P]{},res[Count],power[Count],u[P]{},q[P]{};
    int pick[P]{};
    bool omit[Count]{};
    std::copy_n(pool.norm,pool.n,power);
    std::copy_n(pool.match,pool.n,res);
    for(int k=0;k<cfg.many && k<pool.n;++k){
        int w=-1;
        double peak=0;
        for(int j=0;j<pool.n;j++){
            if(omit[j] || power[j]<=.0005*pool.norm[j])continue;
            double s=res[j]*res[j]/power[j];
            if(s>peak){w=j;peak=s;}
        }
        if(w<0 || peak*n<(cfg.refine?remaining:var)*5)break;
        remaining=std::max(var*1.e-6,remaining-peak);
        pick[k]=w;
        ch[w][k]=std::sqrt(power[w]+(cfg.refine?.000001:.00005)*pool.norm[w]);
        u[k]=res[w]/ch[w][k];
        for(int i=k;i>=0;--i){
            double t=u[i];
            for(int j=i+1;j<=k;j++)t-=q[j]*ch[pick[j]][i];
            q[i]=t/ch[pick[i]][i];
        }
        Link v;v.k=k+1;
        for(int i=0;i<=k;i++){v.delay[i]=pool.d[pick[i]];v.gain[i]=quant(q[i]);}
        check(n>0 && n<=largest,"Ventana musical inválida");
        I y[largest];
        auto evaluate=[&]{
            v.encode(x,y,n);
            double cost=price(y,n)+8+8*(k+1)+14*(v.equal?1:k+1);
            if(cost<best){best=cost;winner=v;}
        };
        if(!cfg.equal || !k || cfg.blend)evaluate();
        if(!k && cfg.refine && v.gain[0]!=Unit && v.gain[0]!=-Unit){
            v.gain[0]=v.gain[0]>0?Unit:-Unit;
            evaluate();
        }
        if((cfg.equal || cfg.blend) && k>0){
            double numer=0,denom=0;
            for(int i=0;i<=k;i++){
                numer+=pool.match[pick[i]];
                double sum=0;
                for(int j=i;j<=k;j++)sum+=ch[pick[j]][i];
                denom+=sum*sum;
            }
            v.gain[0]=quant(numer/denom);v.equal=true;
            evaluate();
        }
        if(k+1==cfg.many)break;
        for(int j=0;j<pool.n;j++){
            if(std::abs(pool.d[w]-pool.d[j])<spacing)omit[j]=true;
            if(omit[j])continue;
            double d=product(pool.d[w],pool.d[j]);
            for(int i=0;i<k;i++)d-=ch[w][i]*ch[j][i];
            ch[j][k]=d/ch[w][k];
            power[j]-=ch[j][k]*ch[j][k];
            res[j]-=ch[j][k]*u[k];
        }
    }
    return winner;
}
inline Link choose(const I* x,int n,const Candidates& pool,double var,int spacing,const Config& cfg){
    return choose_by(x,n,pool,var,spacing,cfg,[&](int a,int b){return scalar(x-a,x-b,n);});
}
inline Link search(const I* x,int pos,int n,const std::vector<int>& delays,int hz,const Config& cfg){
#if defined(__clang__)
#endif
    const double xx=scalar(x,x,n);
    if(!xx || n<64 || !cfg.many)return {};
    Candidates pool;
    auto consider=[&](int d){
        if(d>pos || d<1 || d>MaxDelay || d<cfg.seconds*hz)return;
        const I* y=x-d;
        float xy=0,yy=0;
        for(int i=0;i<n;i++){
            float u=float(x[i]),v=float(y[i]);xy+=u*v;yy+=v*v;
        }
        if(double(xy)*xy*n>3.*xx*yy)pool.add(d,yy,xy);
    };
    for(int d:delays)consider(d);
    if(cfg.neighbors && pool.n>0 && pool.score[0]*n>xx*24){
        int top[4];
        int k=std::min(pool.n,4);
        std::copy_n(pool.d,k,top);
        for(int i=0;i<k;i++){
            for(int j:{-1,1}){
                int d=top[i]+j;
                if(std::find(pool.d,pool.d+pool.n,d)==pool.d+pool.n)consider(d);
            }
        }
    }
    int spacing=cfg.spacing?cfg.spacing:(cfg.periods?5:std::max(128,hz/5));
    return choose(x,n,pool,xx,spacing,cfg);
}

// Estimación de período en la banda baja. Primeras diferencias de medias
// a ~6 kHz. Se interpola el máximo normalizado y se prueban ciclos enteros
// en los residuos de banda completa. El decodificador nunca estima el tono.
inline std::vector<int> tones(const I* x,int n,int hz,bool shifted){
    if(n<512)return {};
    int step=std::clamp(hz/6000,2,64);
    int m=0;
    float a[N/2];float last=0;
    for(int i=0;i+step<=n;i+=step){
        float b=0;
        for(int j=0;j<step;j++)b+=float(x[2*(i+j)])+float(x[2*(i+j)+1]);
        if(i)a[m++]=b-last;
        last=b;
    }
    int lo=std::max(2,hz/(step*1000));
    int hi=std::min({256,hz/(step*42),m/2});
    if(hi<=lo)return {};
    double score[260]{};
    for(int j=lo-1;j<=hi+1;j++){
        double v=stereo::prod(a,a+j,m-j);
        double t=stereo::prod(a,a,m-j)+stereo::prod(a+j,a+j,m-j);
        if(t>0)score[j]=2*v/t;
    }
    std::vector<std::pair<double,double>> peaks;
    for(int j=lo;j<=hi;j++){
        double y=score[j],l=score[j-1],r=score[j+1];
        if(y<.23 || y<=l || y<r)continue;
        double dx=.5*(r-l)/(2*y-r-l);
        peaks.emplace_back(y+.25*(r-l)*dx,(j+dx)*step);
    }
    std::sort(peaks.rbegin(),peaks.rend());
    std::vector<int> lags;
    for(size_t i=0;i<std::min(size_t(3),peaks.size());i++){
        double period=peaks[i].second*(shifted?1.029302236643492:1.0);
        for(int h=1;h<=4;h++){
            int d=int(std::round(period*h));
            for(int k=-1;k<=1;k++)if(d+k>1)lags.push_back(d+k);
        }
    }
    return lags;
}

// Autocorrelación larga de innovaciones normalizadas. La reducción se usa
// para localizar candidatos. El ajuste y la codificación usan cada muestra.
using Transformada=std::unique_ptr<alta::ecos::Correlacion>;
inline std::vector<int> phrases(const I* x,int n,int hz,int first=0,int count=48,
                                Transformada* guardar=nullptr){
    int step=1;
    while(n/step>(1<<22))step*=2;
    int m=n/step;
    if(m<256 || n<hz)return {};
    std::vector<float> v(m);
    for(int i=0;i<m;i+=256){
        float ss=0;
        int end=std::min(i+256,m);
        for(int k=i;k<end;k++){
            float s=0;
            for(int j=0;j<step;j++)s+=float(x[step*k+j]);
            v[k]=s;ss+=s*s;
        }
        float scale=1/std::sqrt(1.f+ss/(end-i));
        for(int k=i;k<end;k++)v[k]=std::clamp(v[k]*scale,-3.f,3.f);
    }
    int e=std::bit_width(unsigned(2*m-1));
    Transformada local;
    auto& plan=guardar?*guardar:local;
    if(!plan || plan->longitud()!=(1<<e))plan=std::make_unique<alta::ecos::Correlacion>(e);
    auto& peaks=*plan;
    peaks.detectar(v.data(),m,std::max(2,(first?first:hz/4)/step),std::clamp(count,1,64));
    std::vector<int> result;
    for(int t:peaks.retardos){
        int lag=step*t;
        if(lag>MaxDelay+step || lag>n-1024)continue;
        double best=0;int winner=lag;
        if(step>1){
            for(int k=lag-step;k<=lag+step;k++){
                if(k<=0 || k+512>=n)continue;
                double score=0;
                for(int j=0;j<48;j++){
                    int p=k+int(L(n-k-512)*(2*j+1)/96);
                    double a=scalar(x+p,x+p,512),b=scalar(x+p-k,x+p-k,512);
                    double c=scalar(x+p,x+p-k,512);
                    if(a && b)score+=c*c/(a*b);
                }
                if(score>best){best=score;winner=k;}
            }
        }
        if(winner>0 && winner<=MaxDelay)result.push_back(winner);
    }
    return result;
}
inline void unique(std::vector<int>& lags){
    std::sort(lags.begin(),lags.end());
    lags.erase(std::unique(lags.begin(),lags.end()),lags.end());
}
}
