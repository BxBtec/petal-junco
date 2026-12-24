// Selección local de repeticiones. Todas las alternativas anteriores
// admiten los mismos retardos, pesos y cruce de centro/lateral exacto.
// Se vuelve a evaluar el fundido al cambiar de familia de referencias.
#pragma once
#include "../onda/modos.hpp"
#include "../onda/repeticion.hpp"
namespace onda::compas {
using memoria::Link;
struct Dual{
    Link v[2];
    int cost(int which=-1)const{
        int s=0;
        for(int c=0;c<2;c++)if(which<0 || which==c){
            auto& a=v[c];
            s+=a.k*10+(a.equal?14:a.k*14);
        }
        return s;
    }
    bool operator==(const Dual& b)const{
        for(int c=0;c<2;c++){
            auto& x=v[c];auto& y=b.v[c];
            if(x.k!=y.k)return false;
            for(int j=0;j<x.k;j++)
                if(x.delay[j]!=y.delay[j] || x.delta(j)!=y.delta(j))return false;
        }
        return true;
    }
};
struct Line {
    std::vector<Dual> trace;
    const I* audio;
    int width;
    const Dual& at(int i)const{return trace[i/width];}
    Line(const I* pcm,int pos,int n,const Bytes& ref):audio(pcm){
        if(ref.empty()){
            width=n;trace.resize(1);return;
        }
        int code=ref[0]&15;
        check(code<=5 && (ref[0]&112)==96,"Sólo se mezclan cruces exactos de 64 muestras");
        width=code<=2?music::S>>code:music::S<<(code-2);
        trace.resize((n+width-1)/width);
        Bytes data;
        if(ref[0]&128)data.assign(ref.begin()+1,ref.end());
        else{
            data.resize(music::limit-1);
            uLongf len=data.size();
            check(uncompress(data.data(),&len,ref.data()+1,ref.size()-1)==Z_OK,
                  "Referencia inválida durante la selección");
            data.resize(len);
        }
        U bits=8*U(data.size());data.resize(data.size()+4);
        View view{data.data(),0,bits};
        int index=pos;
        for(auto& d:trace){
            for(auto& a:d.v)a=music::parse(view,index);
            index+=width;
        }
        check(view.n==view.limit,"Descriptores inesperados");
    }
};
struct Blend {
    int pos,n;
    std::vector<Line> lines;
    Blend(const Wave& s,int index,int m):pos(index),n(m){
        lines.emplace_back(s.x.get()+2*index,pos,m,Bytes{});
    }
    void add(const I* audio,const Bytes& ref){
        if(!ref.empty())lines.emplace_back(audio,pos,n,ref);
    }
    int mincost(int id,int i,int length,int which=-1)const{
        auto& line=lines[id];
        int sum=0;
        for(int k=i;k<i+length;k+=line.width)
            sum+=line.at(k).cost(which)*std::min(length,line.width)/line.width;
        return sum;
    }
    static double score(const I* y,int m,Block& b,int order){
        b.reset();Bits desc;
        b.analyze(y,m,order,desc,2,true,false,0,3);
        return memoria::price(b.error,m)+memoria::price(b.error+m,m)+desc.n;
    }
    // El código del archivo admite duplicar una referencia en celdas
    // consecutivas. zlib comprime luego las series de descriptores iguales.
    bool pick(const Wave& s,Job& out,int span,int rule)const{
        if(lines.size()<=1)return false;
        int cell=span;
        for(auto& h:lines)if(h.trace.size()>1)cell=std::min(cell,h.width);
        check(cell>=256 && cell<=N && span%cell==0,"Resolución de mezcla inválida");
        Bytes desc;
        auto x=s.x.get();
        auto fetch=[&](int j,int c){
            I l=x[2*j],r=x[2*j+1];
            return c?l-r:(l+r)>>1;
        };
        const I* src=x+pos*2;
        I* y=out.audio.get();
        bool active=false;
        Dual prev;
        auto synth=[&](const Dual& r,const Dual& prior,int i,int m,I* d){
            int count=(r==prior?0:64);
            for(int t=0;t<m;t++){
                auto [a,b]=molde::blend(r.v,prior.v,pos+i+t,t,count,fetch);
                d[2*t]=music::wrap(U(src[2*(i+t)])-a,6);
                d[2*t+1]=music::wrap(U(src[2*(i+t)+1])-b,6);
            }
        };
        I buf[N*2];
        std::unique_ptr<Job> probe;
        if(rule==2 || rule==8)probe=std::make_unique<Job>();
        int last=0;
        int priorId[]={0,0};
        for(int i=0;i<n;i+=span){
            int m=std::min(n-i,span);
            double best=1e50;int win=0;
            double separate[2]={1e50,1e50};
            int own[2]{};
            for(int id=0;id<int(lines.size());id++){
                auto& line=lines[id];
                const I* p=line.audio+2*i;
                if(rule!=0){
                    int pad=std::min(m,64);
                    synth(line.at(i),prev,i,pad,buf);
                    std::memcpy(buf+2*pad,p+2*pad,8*(m-pad));
                    p=buf;
                }
                if(rule>=4){
                    auto& b=out.block;
                    b.reset();Bits desc;
                    b.analyze(p,m,rule==5?32:16,desc,0,true,false,0,rule==6?0:3);
                    double both=0;
                    for(int c=0;c<2;c++){
                        double single=memoria::price(b.error+c*m,m)+mincost(id,i,m,c);
                        if(id!=priorId[c])single+=6;
                        both+=single;
                        if(single<separate[c]){separate[c]=single;own[c]=id;}
                    }
                    if(rule<=6)continue;
                    if(rule==7){
                        both=score(p,m,b,16)+mincost(id,i,m);
                        if(both<best){best=both;win=id;}
                        continue;
                    }
                }
                double cost;
                if(rule==2 || rule==8){
                    auto opt=policy("parif");
                    opt.stride=s.stride;probe->compress(p,m,opt);
                    cost=double(probe->size)*8.;
                }else cost=score(p,m,out.block,rule==3?32:16);
                cost+=mincost(id,i,m);
                if(id!=last)cost+=rule==3?36:9;
                if(cost<best){best=cost;win=id;}
            }
            if(rule>=7 && own[0]!=own[1]){
                Dual past=prev;
                for(int j=i;j<i+m;j+=cell){
                    Dual r{lines[own[0]].at(j).v[0],lines[own[1]].at(j).v[1]};
                    synth(r,past,j,std::min(cell,i+m-j),buf+2*(j-i));
                    past=r;
                }
                double cost;
                if(rule==8){
                    auto opt=policy("parif");opt.stride=s.stride;
                    probe->compress(buf,m,opt);cost=double(probe->size)*8.;
                }else cost=score(buf,m,out.block,16);
                for(int c=0;c<2;c++)cost+=mincost(own[c],i,m,c);
                if(cost>=best)own[0]=own[1]=win;
            }else if(rule<4 || rule>=7)own[0]=own[1]=win;
            for(int j=i;j<i+m;j+=cell){
                Dual r{lines[own[0]].at(j).v[0],lines[own[1]].at(j).v[1]};
                synth(r,prev,j,std::min(cell,i+m-j),y+2*j);
                for(auto& a:r.v){
                    active|=bool(a.k);
                    music::append(a,desc);
                }
                prev=r;
            }
            last=win;
            std::copy_n(own,2,priorId);
        }
        if(!active)return false;
        out.refs=music::pack_links(desc,cell,2);
        out.refs[0]|=64;
        return true;
    }
};
}
