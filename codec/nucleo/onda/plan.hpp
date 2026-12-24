// Búsqueda de referencias con tope de trabajo por obra. El plan se hace antes de comprimir, con la
// consulta barata de Junco, así que no depende del reloj ni de la cantidad de hilos.
// Origen de la búsqueda y de la regla de aceptación: 25_margen/busca.hpp (12_0 y 40_0).
#pragma once
#include "../ruta/silbo/compartir.hpp"
#include <numeric>
namespace escritor {
using namespace onda;
namespace sil=petal::ruta::silbo;
namespace uni=petal::ruta::unisono;
struct Plan {
    sil::Motivos m;
    std::vector<B> modo;                     // 0 Junco, 1 barata, 2 cara
    std::vector<std::unique_ptr<uni::Semilla>> semilla;
    int cara=40,barata=12,regla=0;
    bool activo=false;
    // Trabajo de un grupo, en unidades cercanas al nanosegundo por par: recta contra la fracción de
    // ventanas con enlace. Los coeficientes salen de simular_tope.py, en `ajuste`.
    static float trabajo(int id,float f){
        if(id==12)return 3+16*f;
        if(id==18)return 3+8*f;
        if(id==31)return 1+34*f;
        if(id==41)return 5+47*f;
        return 6+62*f;
    }
    // Con `corta` no hay obra en memoria: una pasada para votar y otra para consultar cada grupo.
    void iniciar(const Wave& s,const Options& op,Corta* corta=nullptr){
        activo=false;
        // Las diferencias ocupan otros ocho bytes por par: por encima del tope se usa la búsqueda de Junco.
        if(op.presupuesto<=0 || (!s.x && !corta) || s.n<G || s.n>op.pares_max)return;
        cara=op.busca_cara;barata=op.busca_barata;regla=op.busca_regla;
        if(corta){corta->votar(m.a.a);m.a.cerrar();devolver();}else m.a.iniciar(s,512,0);
        m.rescate=uni::mitades::rescatar(m.a);
        const int g=int((s.n+G-1)/G);
        modo.assign(g,0);semilla.clear();semilla.resize(g);
        std::vector<float> f(g),h(g);std::vector<int> o;
        std::unique_ptr<I[]> audio;std::unique_ptr<Cita> c;
        if(corta){audio.reset(new I[2*G]);c=corta->tomar(audio,0);c->limitar(Cita::amplio);c->grupo.swap(audio);}
        for(int i=0;i<g;i++){
            const U pos=U(i)*G,n=std::min(G,s.n-pos);
            if(uni::votos(m.a.a,int(pos))<4 && !m.rescate){if(corta)m.a.a.grupos[i]=petal::ruta::Listas{};continue;}
            auto z=std::make_unique<uni::Semilla>();
            petal::ruta::doble::VistaPCM vista{};
            if(corta){c->grupo.swap(audio);c->inicio=int(pos);for(U k=0;k<n;k+=Cita::bloque)c->leer(c->grupo.get()+2*k,pos+k,std::min(U(Cita::bloque),n-k));vista={c->grupo.get(),pos,c.get()};}
            uni::mitades::consultar(*z,m.a,s,int(pos),int(n),m.rescate,vista);
            if(corta)c->grupo.swap(audio);
            const auto& e=z->estado.resumen;
            if(!e.elegido || !e.enlaces)continue;
            f[i]=e.enlaces/256.f*n/G;h[i]=float(e.estimado);semilla[i]=std::move(z);o.push_back(i);
        }
        audio.reset();if(corta){c->limitar(Cita::lugares);corta->dejar(std::move(c));devolver();}
        if(o.empty())return;
        const float tope=float(op.presupuesto)*g;float uso=0;
        std::stable_sort(o.begin(),o.end(),[&](int a,int b){return h[a]>h[b];});
        if(barata)for(int i:o)if(uso+trabajo(barata,f[i])<=tope){uso+=trabajo(barata,f[i]);modo[i]=1;}
        std::stable_sort(o.begin(),o.end(),[&](int a,int b){return h[a]*trabajo(cara,f[b])>h[b]*trabajo(cara,f[a]);});
        if(cara)for(int i:o){
            const float d=trabajo(cara,f[i])-(modo[i]?trabajo(barata,f[i]):0);
            if(uso+d<=tope){uso+=d;modo[i]=2;}
        }
        for(int i=0;i<g;i++){activo|=modo[i]!=0;if(modo[i]!=2)semilla[i].reset();}
        if(activo && !corta)m.a.preparar(s,2);
    }
    bool toca(U pos)const{return activo && modo[pos/G];}
    // Las mismas decisiones, con las diferencias a pedido y el residuo directo en el segundo trabajo.
    void comprimir_corto(const Wave& s,U pos,U n,Job& t,sil::Trabajo& aux,const Options& op,Cita& c)const{
        const I* x=c.grupo.get();petal::ruta::doble::VistaPCM vista{x,pos,&c};
        if(!aux.otra){aux.otra=std::make_unique<Job>();aux.otra->scratch.reset();}
        auto& b=*aux.otra;b.refs.clear();int citas=0;
        if(!c.fina){c.fina=std::make_unique<Innov>();c.fina->leer=c.leer;c.fina->iniciar(int(s.n));}
        c.fina->situar(x,int(pos),int(n));
        struct Activa{Activa(Innov* v){innov=v;}~Activa(){innov=nullptr;}};
        {
            Activa activa(c.fina.get());
            if(modo[pos/G]==2){
                auto& z=*semilla[pos/G];
                auto cfg=uni::perfil(cara/10);uni::Referencias v{};
                citas=uni::proponer(m.a,z,int(pos),int(n),cfg,v);
                if(cara%10!=1)citas=uni::mitades::ajustar(m.a,z,int(pos),int(n),cfg,v,citas,2,60,8192);
                if(citas)citas=uni::filtro_lpc::depurar(m.a,int(pos),int(n),cfg,v,4,.05);
                if(citas)uni::generar<true>(s,int(pos),int(n),cfg,v,b,2,vista);
            }else citas=sil::compartir::generar<true>(m,s,pos,n,barata,b,vista).citas;
        }
        t.refs.clear();
        if(!citas || b.refs.empty()){t.compress(x,n,op);return;}
        const int cargo=8+int(b.refs.size());
        if(n>=32768){
            const float bruto=petal::ruta::interno::sondeo<8,1024>(t,x,b.audio.get(),int(n),op);
            const int umbral=op.umbral_silbo?op.umbral_silbo:8192,factor=op.umbral_silbo==1024?2:op.umbral_silbo?4:8;
            if(bruto>=cargo+std::max(umbral,factor*cargo)){t.refs=b.refs;t.compress(b.audio.get(),n,op);return;}
            if(bruto<cargo-umbral){t.compress(x,n,op);return;}
        }
        t.compress(x,n,op);
        b.scratch.swap(t.scratch);
        b.compress(b.audio.get(),n,op);
        if(b.bytes()<t.bytes())t.replace(b);
        if(!t.scratch)t.scratch.swap(b.scratch);
    }
    void comprimir(const Wave& s,U pos,U n,Job& t,sil::Trabajo& aux,const Options& op,Cita* cita=nullptr)const{
        if(cita)return comprimir_corto(s,pos,n,t,aux,op,*cita);
        thread_local uni::Resta r;
        r.refs.clear();const I* x=s.x.get()+2*size_t(pos);int citas=0;
        if(modo[pos/G]==2){
            auto& z=*semilla[pos/G];
            auto cfg=uni::perfil(cara/10);uni::Referencias v{};
            citas=uni::proponer(m.a,z,int(pos),int(n),cfg,v);
            if(cara%10!=1)citas=uni::mitades::ajustar(m.a,z,int(pos),int(n),cfg,v,citas,2,60,8192);
            if(citas)citas=uni::filtro_lpc::depurar(m.a,int(pos),int(n),cfg,v,4,.05);
            if(citas)uni::generar(s,int(pos),int(n),cfg,v,r);
        }else citas=sil::compartir::generar(m,s,pos,n,barata,r).citas;
        t.refs.clear();
        if(!citas || r.refs.empty()){t.compress(x,n,op);return;}
        const int cargo=8+int(r.refs.size());
        if(n>=32768 && !regla){
            const float bruto=petal::ruta::interno::sondeo<8,1024>(t,x,r.audio.get(),int(n),op);
            const int umbral=op.umbral_silbo?op.umbral_silbo:8192,factor=op.umbral_silbo==1024?2:op.umbral_silbo?4:8;
            if(bruto>=cargo+std::max(umbral,factor*cargo)){t.refs=r.refs;t.compress(r.audio.get(),n,op);return;}
            if(bruto<cargo-umbral){t.compress(x,n,op);return;}
        }
        t.compress(x,n,op);
        if(!aux.otra)aux.otra=std::make_unique<Job>();
        auto& b=*aux.otra;b.refs=r.refs;b.compress(r.audio.get(),n,op);
        if(b.bytes()<t.bytes())t.replace(b);
    }
};
}
