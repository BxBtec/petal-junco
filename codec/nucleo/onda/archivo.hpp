// Selección por bytes del archivo real. Un grupo mantiene todos los
// parámetros de su predictor y todos los enlaces que usará el lector.
#pragma once
#include "modos.hpp"
#include "repeticion.hpp"
#include "../brujula/buscar.hpp"
namespace onda {
struct Selection {
    brujula::Search stages;
    std::vector<Options> local,linked;
    void init(const Options& op){
        if(op.mix>=18){stages.init(op);return;}
        auto add=[&](std::vector<Options>& dest,const char* k){
            auto variant=policy(k);variant.stride=op.stride;
            dest.push_back(variant);
        };
        if(op.mix==16 || op.mix==17){
            add(local,"w16");add(linked,"w16");
            if(op.mix==17){add(local,"parif");add(linked,"parif");}
            return;
        }
        if(op.mix>=14){
            for(auto k:{"parif","w10","w11","w14"}){add(local,k);add(linked,k);}
            for(auto k:{"w12","w13","w15"})add(local,k);
            if(op.mix==15){
                for(auto k:{"w9","w1","w2","w4","w6","parib"})add(local,k);
                for(auto k:{"w12","w13","w15","w9","w6","parib"})add(linked,k);
            }
            return;
        }
        if(op.mix>=9){
            add(local,"parif");add(linked,"parif");
            if(op.mix==9)return;
            if(op.mix==10){add(local,"parib");return;}
            if(op.mix==11){
                add(local,"parib");add(local,"w4");
                add(linked,"parib");add(linked,"w4");
            }else{
                for(auto k:{"w9","w10"}){add(local,k);add(linked,k);}
                if(op.mix==13){
                    for(auto k:{"w11","w12","parib","w4"})add(local,k);
                    add(linked,"w11");add(linked,"parib");
                }
            }
            return;
        }
        if(op.mix!=5)add(local,"parif");
        add(local,"parib");
        if(op.mix>=6){
            for(auto k:{"w1","w2","w4","w6"})add(local,k);
            if(op.mix>=7){add(local,"w7");add(local,"w8");}
            for(auto k:{"parif","w6","parib","w1"})add(linked,k);
            if(op.mix>=7){add(linked,"w7");add(linked,"w8");}
            return;
        }
        if(op.mix>1){
            add(local,"w1");add(local,"w2");
            if(op.mix!=5){add(local,"w3");add(local,"w4");}
        }
        add(linked,"parif");
        if(op.mix>1)add(linked,"w3");
        if(op.mix==3||op.mix==4)add(linked,"w1");
        add(linked,"parib");
        if(op.mix==4){add(linked,"w2");add(linked,"w4");}
    }
    void choose(const Wave& s,U pos,U m,Job& winner,const Options& op,
                const music::Analysis* first,const music::Analysis* second,
                const I* extra=nullptr,const Bytes& enlaces={},brujula::Registro* registro=nullptr)const{
        if(op.mix>=18){stages.choose(s,pos,m,winner,op,first,second,extra,enlaces,registro);return;}
        const I* x=s.x.get()+2*pos;
        winner.refs.clear();
        winner.compress(x,m,local[0]);
        auto trial=std::make_unique<Job>();
        for(size_t j=1;j<local.size();j++){
            trial->compress(x,m,local[j]);
            if(trial->bytes()<winner.bytes())winner.replace(*trial);
        }
        if(op.floor && op.stride==6 && m>=2048 && (op.floor==2 || piso::useful(x,int(m)))){
            std::vector<U> spare(m+32);
            auto end=spare.data()+spare.size();
            auto p=piso::encode(x,int(m),end);
            std::vector<I> high(2*m);
            piso::separate(x,high.data(),int(m));
            for(auto& test:local){
                if(test.precision && test.precision!=16 && (op.floor<3 || (op.mix<14?test.precision!=6:
                        (test.precision!=10 && test.precision!=11))))continue;
                trial->refs.clear();trial->compress(high.data(),m,test);
                winner.compete(p,U(end-p),*trial);
            }
        }
        if(!first && !second)return;
        size_t baseline=winner.bytes();
        // La búsqueda de retardos y pesos es independiente del modelo
        // de residuo. Un mismo intento musical alimenta varios modelos.
        auto ref=std::make_unique<Job>();
        auto test=[&](const music::Analysis& source,int div,int fade){
            Options search=op;
            search.divide=div;search.fade=fade;
            if(!source.generate(s,pos,m,*ref,search))return;
            for(size_t j=0;j<linked.size();j++){
                trial->refs=ref->refs;
                trial->compress(ref->audio.get(),m,linked[j]);
                size_t cost=trial->bytes();
                if(cost<winner.bytes())winner.replace(*trial);
                // Un patrón puede aumentar la entropía. Para decidir si
                // seguir comparando se deja margen al predictor siguiente.
                if(!j && op.mix!=4 && cost>baseline+baseline/50+64)break;
            }
        };
        if(first){
            test(*first,op.divide,2);
            if(op.mix==3||op.mix==4||(op.mix>=6 && op.mix<=8)||(op.mix>=13&&op.mix<=15))test(*first,1024,2);
            if(op.mix==4)test(*first,0,3);
        }
        if(second){
            test(*second,0,2);
            if(op.mix==4)test(*second,1024,2);
        }
    }
};
}
