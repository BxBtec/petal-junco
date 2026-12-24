// PETAL. Primero se estima el valor del enlace con dos predictores
// baratos. Las variantes de precisión se prueban sobre el resultado.
// Siempre se comparan tamaños reales incluidas las referencias y el piso.
#pragma once
#include "../onda/modos.hpp"
#include "../onda/repeticion.hpp"
#include "rasgos.hpp"
#include "../compas/alternar.hpp"
#include "../picos/curvas.hpp"
#include <string>
namespace onda::brujula {
struct Registro {
    int pruebas=0,origen=0;
    int sin_fir=0,sin_motivos=0;
    void anotar(int tipo,int modelo,int costo,bool gana){
        ++pruebas;
        if(modelo!=29 && (!sin_fir || costo<sin_fir))sin_fir=costo;
        if(tipo<=0 && (!sin_motivos || costo<sin_motivos))sin_motivos=costo;
        if(gana)origen=tipo;
    }
};
struct Base {
    int kind=0;
    const I* x=nullptr;
    Bytes refs;
    std::unique_ptr<I[]> owned;
    std::vector<U> bottom;
    int bytes[3]{};
    int price()const{return std::min(bytes[0],bytes[1]);}
    int fee()const{return int((refs.empty()?0:8+refs.size())+(bottom.empty()?0:4+4*bottom.size()));}
};
struct Search {
    std::vector<Options> base,precision;
    void init(const Options& op){
        auto add=[&](std::vector<Options>& v,const char* name){
            auto p=policy(name);p.stride=op.stride;v.push_back(p);
        };
        for(auto key:{"parif","parib"})add(base,key);
        if(op.mix>=24){
            add(base,"w16");
            if(op.mix==24)return;
            if(op.mix>=36)add(precision,"w29");
            if(op.mix>=38){
                for(auto key:{"w29c","w20p0","w19"})add(precision,key);
                if(op.copa)for(auto key:{"w29d","w27","w20","w18p4"})add(precision,key);
                if(op.copa==6)add(precision,"w27p0");
                if(op.mix<40){
                    for(auto key:{"w25","w24","w12","w17p3","w21","w22","w18p2","w15"})add(precision,key);
                    if(op.mix==39)for(auto key:{"w11","w14","w13","w17"})add(precision,key);
                    return;
                }
            }
            if(op.mix==34 || op.mix==36){
                for(auto key:{"w25","w24","w12","w17p3","w21","w22","w18p2","w15"})add(precision,key);
                return;
            }
            if(op.mix>=31){
                for(auto key:{"w25","w15","w21"})add(precision,key);
                if(op.mix>=32)for(auto key:{"w22","w24","w14","w13","w18p2","w17p3"})add(precision,key);
                if(op.mix>=33)for(auto key:{"w9","w10","w11","w12","w17","w18","w18p4","w17p2","w14p2","w23"})
                    add(precision,key);
                return;
            }
            for(auto key:{"w18","w14","w12","w10","w15","w13","w11","w17"})add(precision,key);
            if(op.mix>=28)for(auto key:{"w18p2","w18p4","w17p2","w14p2"})add(precision,key);
            return;
        }
        if(op.mix==22)add(precision,"w16");
        else for(auto key:{"w9","w10","w11","w12","w13","w14","w15"})add(precision,key);
        if(op.mix>=21)for(auto key:{"w17","w18"})add(precision,key);
        if(op.mix==23)for(auto key:{"w18p2","w18p4","w17p2","w14p2"})add(precision,key);
    }
    void choose(const Wave& s,U pos,U m,Job& winner,const Options& op,
                const music::Analysis* first,const music::Analysis* second,
                const I* extra=nullptr,const Bytes& enlaces={},Registro* registro=nullptr)const{
        const I* x=s.x.get()+2*pos;
        winner.refs.clear();
        auto trial=std::make_unique<Job>();
        bool initialized=false;
        auto evaluate=[&](const Base& source,const Options& predictor){
            trial->refs=source.refs;
            trial->compress(source.x,m,predictor);
            int bytes=int(trial->size)+source.fee();
            bool gana=!initialized || bytes<int(winner.bytes());
            if(registro)registro->anotar(source.kind,predictor.precision,bytes,gana);
            if(gana){
                if(!source.bottom.empty())
                    winner.compete(source.bottom.data(),U(source.bottom.size()),*trial);
                else winner.replace(*trial);
                initialized=true;
            }
            return bytes;
        };
        std::vector<Base> choices;
        auto admit=[&](Base&& source){
            for(int j=op.mix==38?2:0;j<int(base.size());j++)source.bytes[j]=evaluate(source,base[j]);
            if(op.mix>=24 && std::getenv("PETAL_COMPAS")){
                std::fprintf(stderr,"%u,%u,%d,%d,%d,%d,%d\n",pos,m,source.kind,source.fee(),
                              source.bytes[0],source.bytes[1],source.bytes[2]);
            }
            choices.push_back(std::move(source));
        };
        Base original;original.x=x;admit(std::move(original));
        if(extra && !enlaces.empty()){
            Base r;r.kind=17;r.x=extra;r.refs=enlaces;admit(std::move(r));
        }
        if(op.mix>=34 && picos::candidato(x,m,s.stride)){
            Options p=policy("w26");p.stride=s.stride;
            evaluate(choices[0],p);
        }
        if(op.copa && picos::monofonico(x,m,s.stride)){
            Options p=policy("w28");p.stride=s.stride;
            evaluate(choices[0],p);
        }
        if(op.floor && op.stride==6 && m>=2048 && piso::useful(x,int(m))){
            std::vector<U> spare(m+32);
            auto end=spare.data()+spare.size();
            auto p=piso::encode(x,int(m),end);
            Base high;high.kind=-1;high.bottom.assign(p,end);
            high.owned.reset(new I[2*m]);high.x=high.owned.get();
            piso::separate(x,high.owned.get(),int(m));
            admit(std::move(high));
        }
        if(first || second || extra){
            auto ref=std::make_unique<Job>();
            auto submit=[&](int kind){
                for(auto& option:choices)if(option.refs==ref->refs &&
                          !std::memcmp(option.x,ref->audio.get(),8*m))return;
                Base b;b.kind=kind;b.refs.swap(ref->refs);b.owned.swap(ref->audio);b.x=b.owned.get();
                admit(std::move(b));
                ref->audio.reset(new I[2*G]);
            };
            auto link=[&](const music::Analysis& source,int kind,int div,int comp,int window=0,int ciclos=0,bool fase=false){
                Options p=op;p.divide=div;p.composition=comp;p.fade=2;p.ciclos=ciclos;p.fase=fase;
                if(window)p.window=window;
                if(source.generate(s,pos,m,*ref,p))submit(kind);
            };
            if(first){
                link(*first,1,0,2);
                if(op.mix!=25 && op.mix!=31)link(*first,2,1024,0);
                if(op.mix==20 || op.mix==21 || op.mix==23){link(*first,3,0,1);link(*first,4,0,2,2048);}
                if(op.mix>=24){
                    link(*first,4,0,2,2048);
                    if(op.mix>=31)link(*first,14,0,2,4096,0,true);
                    if(op.mix>=32 && op.mix!=38)link(*first,15,0,2,2048,0,true);
                    if(op.mix!=25 && op.mix!=31 && op.mix!=38 && first->ritmo.aciertos){
                        link(*first,8,0,2,4096,4);link(*first,9,0,2,2048,4);
                    }
                }
            }
            if(second){
                link(*second,5,0,2);
                if(op.mix==20 || op.mix==21 || op.mix==23){link(*second,6,0,1);link(*second,7,1024,0);}
                if(op.mix==24 || op.mix>=27)link(*second,10,0,2,2048);
                if(op.mix>=33)link(*second,16,0,2,4096,0,true);
            }
            if(op.mix>=24 && m>=2048){
                compas::Blend menu(s,pos,m);
                for(auto& b:choices)if(b.kind>0 && !b.refs.empty() &&
                        (b.kind!=17 || (b.refs[0]&112)==96))menu.add(b.x,b.refs);
                auto blend=[&](int kind,int span,int rule){
                    if(menu.pick(s,*ref,span,rule))submit(kind);
                };
                if(op.mix<=26 || op.mix==29 || (op.mix>=33 && op.mix!=38))blend(11,2048,6);
                if(op.mix==24 || op.mix>=27)blend(12,2048,8);
                if(op.mix==24 || op.mix==29 || (op.mix>=32 && op.mix!=38))blend(13,4096,8);
            }
        }
        if(op.mix>=24){
            if(op.mix==24)return;
            std::stable_sort(choices.begin(),choices.end(),[](auto& a,auto& b){return a.bytes[2]<b.bytes[2];});
            int best=choices[0].bytes[2];
            bool linked=false;
            for(auto& b:choices){
                bool principal=b.kind==0 || (b.kind>0 && !linked);
                int margin=principal?4096:b.kind<0?1024:128;
                bool near=b.bytes[2]-best<=8+int(double(margin)*m/G);
                if(op.mix==38)near=&b==&choices[0];
                if(op.mix==39)near=b.bytes[2]-best<=4+int(double(principal?1280:128)*m/G);
                linked|=b.kind>0;
                if(op.mix>=31){
                    // Las pérdidas por un corte espectral y el ruido de fase
                    // no siempre son visibles en el primer predictor.
                    bool special=principal || (op.mix>=33 && b.kind==2);
                    if(!near && !special)continue;
                    std::string row;
                    if(std::getenv("PETAL_CUMBRE"))
                        row=std::to_string(pos)+","+std::to_string(m)+","+std::to_string(b.kind)+","+
                            std::to_string(b.fee())+","+std::to_string(b.bytes[0])+","+
                            std::to_string(b.bytes[1])+","+std::to_string(b.bytes[2]);
                    for(const auto& p:precision){
                        bool use=near;
                        if(p.precision==21)use=(near || special) && s.stride==4 && s.hz==48000;
                        if(p.precision==22)use=near || special;
                        if(p.precision==25 && op.mix>=32)use=near || principal;
                        if(p.precision==24 && op.mix>=34)use=near || principal;
                        if(p.precision==18 && (op.mix==34 || op.mix==36) && s.stride==6)use=false;
                        if(p.precision==29)use=(near || b.kind==0) &&
                                (s.stride==4 || s.hz>48000 || op.mix==37 || op.mix>=39);
                        if(op.mix==38){
                            use=near;
                            if(p.precision==21)use=near && s.hz==48000 && s.stride==4;
                            if(p.precision==18 || p.precision==29)use=near && (s.stride==4 || s.hz>48000);
                            if(p.precision==22)use=near || b.kind==0;
                            if(p.precision==15)use=near && (s.stride==6 || b.kind>0);
                            if(op.copa){
                                // Cuando el grupo conserva enlaces suele dar
                                // mejor resultado modelar la onda sin dividirla.
                                if(p.precision==29){
                                    use=near && (p.espectro==0?s.stride==4:
                                         p.espectro==2?s.stride==4 || b.kind>0:
                                         s.stride==6 || b.kind>0);
                                }
                                if(p.precision==18)use=near && p.depth==4 && s.stride==4 && b.kind<=0;
                                if(p.precision==15)use=near && s.stride==6;
                                if(p.precision==17)use=near && (b.kind<=0 || s.stride==6);
                                if(op.copa==5 && (p.precision==15 || p.precision==18 ||
                                        (p.precision==29 && !p.espectro)))use=false;
                            }
                        }
                        int cost=use?evaluate(b,p):0;
                        if(!row.empty())row+=","+std::to_string(cost);
                    }
                    if(!row.empty())std::fprintf(stderr,"%s\n",row.c_str());
                    continue;
                }
                if(!near)continue;
                size_t count=op.mix==25?2:op.mix==26?4:precision.size();
                for(size_t j=0;j<count;j++)evaluate(b,precision[j]);
            }
            return;
        }
        std::stable_sort(choices.begin(),choices.end(),[](auto& a,auto& b){return a.price()<b.price();});
        const int best=choices.front().price();
        for(size_t i=0;i<choices.size();i++){
            auto& b=choices[i];
            if(op.mix==23){
                if(i && (i>2 || b.price()>best+int((b.kind==0?16384.:2048.)*m/G)+best/160))continue;
            }else if(i && (op.mix==18 || i>1 || b.price()>best+int(128.*m/G)+best/160))break;
            // Cuando dos alternativas son casi iguales, comprobar además
            // si el orden se invierte al cambiar de predictor.
            auto features=describe(b.x,int(m),int(op.stride),int(s.hz),b.kind,b.bytes[0],b.bytes[1],b.fee());
            std::vector<int> bytes(precision.size());
            for(size_t j=0;j<precision.size();j++)bytes[j]=evaluate(b,precision[j]);
            if(std::getenv("PETAL_BRUJULA")){
                std::string row=std::to_string(pos)+","+std::to_string(m)+","+std::to_string(i)+","+std::to_string(b.kind);
                auto append=[&](auto v){row+=","+std::to_string(v);};
                append(b.fee());append(b.bytes[0]);append(b.bytes[1]);
                for(int k:bytes)append(k);
                for(float v:features)append(v);
                std::fprintf(stderr,"%s\n",row.c_str());
            }
        }
    }
};
}
