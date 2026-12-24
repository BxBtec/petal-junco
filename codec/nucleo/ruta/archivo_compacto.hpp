// En PCM16 sin mapa, el historial guarda los pares ya empaquetados para
// salida. Sólo se leen al aplicar un retardo. Para los demás descriptores
// se recupera la representación de Onda dentro de la misma reserva virtual.
#pragma once
#include "archivo_rapido.hpp"

namespace petal::ruta::espiga {
class ArchivoCompacto : public Archivo {
    bool compacto=false;
    int esperado=0;
    // Un tramo de PCM16 permanece en RAM hasta que el último grupo que
    // lo cita termina de reconstruirse. La unidad divide el tamaño G.
    static constexpr int unidad=4096;
    static_assert(onda::G%unidad==0 && limite%unidad==0);
    std::vector<int> ubicacion;
    // Cada celda de historia conserva centro y lateral. La fuente puede
    // estar en otra celda, o en el prefijo ya restaurado del grupo actual.
    int transitorio=-1;
    static bool rastrear(int pos,int n,const onda::Bytes& refs,std::vector<int>& ultimo){
        using namespace onda;
        music::DatosEnlaces datos(refs);
        View v{datos.data.data(),0,datos.bits};
        memoria::Link previo[2];
        auto apuntar=[&](const memoria::Link& link,int inicio,int m){
            for(int k=0;k<link.k;k++){
                int a=pos+inicio-link.delay[k];
                int b=std::min(pos,a+m);
                for(int q=a/unidad;q*unidad<b;q++)ultimo[q]=int(pos/G);
            }
        };
        for(int i=0;i<n;i+=datos.step){
            int m=std::min(n-i,datos.step);
            for(int c=0;c<2;c++){
                auto ref=music::parse(v,pos+i);
                apuntar(ref,i,m);
                if(datos.fade){
                    apuntar(previo[c],i,std::min(m,datos.fade));
                    previo[c]=ref;
                }
            }
        }
        check(v.n==v.limit,"Sobran datos de motivos");
        return true;
    }

    // En PCM16, una vuelta de 32 bits antes de desplazar por 11 y por
    // uno no cambia los 16 bits finales. PCM24 usa el acumulador de 64.
    template<int K,class T>
    static void sumar_general(I* __restrict x,I* __restrict dst,int n,const memoria::Link* ref,
                              const I* const* a,const I* const* b){
        const I* src[2][K];
        int gain[2][K];
        auto base=a[0]?a[0]:b[0];
        for(int k=0;k<K;k++)for(int c=0;c<2;c++){
            src[c][k]=k<ref[c].k?(c?b:a)[k]:base;
            gain[c][k]=k<ref[c].k?ref[c].delta(k):0;
        }
        for(int j=0;j<n;j++){
            T m=1024,s=1024;
            #pragma GCC unroll 5
            for(int k=0;k<K;k++){
                m+=T(gain[0][k])*T(src[0][k][2*j]);
                s+=T(gain[1][k])*T(src[1][k][2*j+1]);
            }
            U lado=U(s>>11),der=U(m>>11)-U(I(lado)>>1);
            U left=U(x[2*j])+der+lado,right=U(x[2*j+1])+der;
            I l,r;
            if constexpr(std::is_same_v<T,U>){l=int16_t(left);r=int16_t(right);}
            else{l=I(left<<8)>>8;r=I(right<<8)>>8;}
            x[2*j]=l;x[2*j+1]=r;
            dst[2*j]=(l+r)>>1;dst[2*j+1]=l-r;
        }
    }

    void aplicar_general(I* x,int pos,int n,U stride,const onda::Bytes& refs){
        using namespace onda;
        using namespace onda::music;
        check(esperado==pos && (stride==4 || stride==6),"Historial general fuera de orden");
        I* dst=history.get()+2*transitorio;
        auto origen=[&](int q,int& m)->const I*{
            if(q>=pos)return dst+2*(q-pos);
            int celda=ubicacion[q/unidad];
            check(celda>=0,"Falta un tramo de historia");
            m=std::min(m,unidad-q%unidad);
            return history.get()+2*(celda+q%unidad);
        };
        if(refs.empty()){
            // Nunca se cita un par interno si todo el grupo es literal.
            for(int j=0;j<n;j+=unidad){
                int h=ubicacion[(pos+j)/unidad];
                if(h>=0)copiar(x+2*j,history.get()+2*h,std::min(unidad,n-j));
            }
            esperado=pos+n;return;
        }
        DatosEnlaces datos(refs);
        View v{datos.data.data(),0,datos.bits};
        memoria::Link previo[2];
        auto fetch=[&](int q,int c){int m=1;return origen(q,m)[c];};
        for(int base=0;base<n;base+=datos.step){
            memoria::Link ref[2]={parse(v,pos+base),parse(v,pos+base)};
            int fin=std::min(base+datos.step,n);
            int k=std::max(ref[0].k,ref[1].k);
            for(int i=base;i<fin;){
                if(i-base>=datos.fade){
                    if(!ref[0].k && !ref[1].k){
                        copiar(x+2*i,dst+2*i,fin-i);
                        break;
                    }
                    const I* src[2][memoria::P]{};
                    int m=std::min(fin-i,petal::ruta::exacto::tramo);
                    for(int c=0;c<2;c++)for(int j=0;j<ref[c].k;j++){
                        int d=ref[c].delay[j];
                        m=std::min(m,d);
                        src[c][j]=origen(pos+i-d,m);
                    }
                    if(m>=16){
                        auto grupo=[&]<class T>(){
                            if(datos.exact)petal::ruta::exacto::interno::par<T>(
                                  x+2*i,dst+2*i,src[0],src[1],ref,m);
                            else switch(k){
                            case 1:sumar_general<1,T>(x+2*i,dst+2*i,m,ref,src[0],src[1]);break;
                            case 2:sumar_general<2,T>(x+2*i,dst+2*i,m,ref,src[0],src[1]);break;
                            case 3:sumar_general<3,T>(x+2*i,dst+2*i,m,ref,src[0],src[1]);break;
                            case 4:sumar_general<4,T>(x+2*i,dst+2*i,m,ref,src[0],src[1]);break;
                            case 5:sumar_general<5,T>(x+2*i,dst+2*i,m,ref,src[0],src[1]);break;
                            }
                        };
                        if(stride==4)grupo.template operator()<U>();
                        else grupo.template operator()<L>();
                        i+=m;
                        continue;
                    }
                }
                auto [a,b]=datos.exact?molde::blend(ref,previo,pos+i,i-base,datos.fade,fetch):
                                       blend(ref,previo,pos+i,i-base,datos.fade,fetch);
                I l=wrap(U(x[2*i])+a,stride),r=wrap(U(x[2*i+1])+b,stride);
                x[2*i]=l;x[2*i+1]=r;
                dst[2*i]=(l+r)>>1;dst[2*i+1]=l-r;
                i++;
            }
            if(datos.fade)std::copy_n(ref,2,previo);
        }
        check(v.n==v.limit,"Sobran datos de motivos");
        for(int j=0;j<n;j+=unidad){
            int h=ubicacion[(pos+j)/unidad];
            if(h>=0)std::copy_n(dst+2*j,2*std::min(unidad,n-j),history.get()+2*h);
        }
        esperado=pos+n;
    }
protected:
    bool por_tramos()const{return !ubicacion.empty();}
    bool planificar(onda::Reader& r,U n,bool anterior,std::vector<onda::Bytes>& indices,bool directo){
        using namespace onda;
        const U grupos=(n+G-1)/G;
        std::vector<Bytes> referencias(grupos);
        std::vector<int> ultimo((n+unidad-1)/unidad);
        size_t presupuesto=512*1024;
        for(U pos=0;pos<n;pos+=G){
            U m=std::min(G,n-pos);
            auto& refs=referencias[pos/G];
            U bytes=music::load(r,refs,anterior);
            check(bytes>=8 && bytes<=m*6+4,"Tamaño de grupo inválido");
            if(!refs.empty()){
                if(refs.size()>presupuesto)return false;
                presupuesto-=refs.size();
                Enlaces enlaces;
                int paso;
                if(directo && extraer(enlaces,paso,int(pos),int(m),refs)){
                    for(int p=0,j=0;p<int(m);p+=paso,j++){
                        int d=enlaces[j].d;
                        if(d<=p)continue; // No apunta a otro grupo.
                        int a=int(pos)+p-d;
                        int b=std::min(int(pos),a+std::min(paso,int(m)-p));
                        for(int k=a/unidad;k*unidad<b;k++)ultimo[k]=int(pos/G);
                    }
                }else{
                    directo=false;
                    if(!rastrear(int(pos),int(m),refs,ultimo))return false;
                }
            }
            if(r.base)r.take(4+bytes);
            else if(std::fseek(r.file.get(),long(4+bytes),SEEK_CUR))return false;
        }
        // Al finalizar cada grupo se liberan sus fuentes vencidas antes
        // de guardar los tramos propios que requiere un grupo posterior.
        std::vector<int> lugar(ultimo.size(),-1),primero(grupos,-1),libres;
        int capacidad=0;
        for(U pos=0;pos<n;pos+=G){
            for(int k=primero[pos/G];k>=0;k=ultimo[k])libres.push_back(lugar[k]);
            for(U p=pos;p<std::min(n,pos+G);p+=unidad){
                U k=p/unidad;
                int fin=ultimo[k];
                if(!fin)continue;
                if(libres.empty()){
                    lugar[k]=capacidad;
                    capacidad+=unidad;
                    if(capacidad>=limite)return false;
                }else{
                    lugar[k]=libres.back();
                    libres.pop_back();
                }
                ultimo[k]=primero[fin];
                primero[fin]=int(k);
            }
        }
        if(!directo && U(capacidad)+G>=std::min(n,U(limite)))return false;
        transitorio=directo?-1:capacidad;
        int elementos=directo?capacidad:2*(capacidad+int(G));
        history.reset(elementos?new I[elementos]:nullptr);
        ubicacion.swap(lugar);
        indices.swap(referencias);
        compacto=directo;
        esperado=0;
        return true;
    }
private:
    template<bool par,bool exacta>
    static void sumar_pcm(I* __restrict dst,const I* __restrict src,int n,int g,int h){
        for(int j=0;j<n;j++){
            I l,r;
            if constexpr(par){l=int16_t(src[j]);r=src[j]>>16;}
            else {l=src[2*j];r=src[2*j+1];}
            if constexpr(!exacta){
                I medio=I(U(l)+U(r))>>1,lado=I(U(l)-U(r));
                I m=I(U(1024)+U(g)*U(medio))>>11;
                I s=I(U(1024)+U(h)*U(lado))>>11;
                r=m-(s>>1);l=r+s;
            }
            dst[2*j]=int16_t(U(dst[2*j])+U(l));
            dst[2*j+1]=int16_t(U(dst[2*j+1])+U(r));
        }
    }
    void expandir(int pos){
        // De atrás hacia delante, para no sobrescribir un par pendiente.
        for(int k=std::min(pos,limite);k>0;k--){
            I v=history[k-1],l=int16_t(v),r=v>>16;
            history[2*k-2]=(l+r)>>1;history[2*k-1]=l-r;
        }
        compacto=false;
    }
    bool aplicar(I* x,int pos,int n,const onda::Bytes& refs){
        if(refs.empty())return true;
        Enlaces enlaces;
        int paso;
        if(!extraer(enlaces,paso,pos,n,refs))return false;
        for(int p=0,j=0;p<n;p+=paso,j++){
            auto [d,g,h]=enlaces[j];
            if(!d)continue;
            int fin=std::min(n,p+paso);
            for(int k=p;k<fin;){
                bool exacta=g==2048 && h==2048;
                if(k<d){
                    int a=pos+k-d,antes=a&(limite-1),hasta=limite-antes;
                    if(por_tramos()){
                        int lugar=ubicacion[a/unidad];
                        onda::check(lugar>=0,"Falta un tramo de PCM16");
                        antes=lugar+a%unidad;
                        hasta=unidad-a%unidad;
                    }
                    int m=std::min({d-k,hasta,fin-k});
                    auto src=history.get()+antes;
                    if(exacta)sumar_pcm<true,true>(x+2*k,src,m,g,h);
                    else sumar_pcm<true,false>(x+2*k,src,m,g,h);
                    k+=m;
                }else{
                    int m=std::min(fin-k,d);
                    auto src=x+2*(k-d);
                    if(exacta)sumar_pcm<false,true>(x+2*k,src,m,g,h);
                    else sumar_pcm<false,false>(x+2*k,src,m,g,h);
                    k+=m;
                }
            }
        }
        return true;
    }
public:
    // Activar sólo si el WAV de salida está en PCM16 y sin mapa de niveles.
    void init(U n,bool activar){
        Archivo::init(n);compacto=activar;esperado=0;ubicacion.clear();transitorio=-1;
    }
    void restore(I* x,int pos,int n,U stride,const onda::Bytes& refs){
        if(transitorio>=0){
            aplicar_general(x,pos,n,stride,refs);return;
        }
        if(compacto){
            onda::check(stride==4 && esperado==pos,"Historial PCM16 fuera de orden");
            if(aplicar(x,pos,n,refs))return;
            onda::check(!por_tramos(),"Cambió el tipo de enlace PCM16");
            expandir(pos);
        }
        Archivo::restore(x,pos,n,stride,refs);
    }
    // Llamar al terminar el grupo, después de pack y antes de reutilizarlo.
    void guardar(const onda::B* bytes,int pos,int n){
        if(!compacto)return;
        if(por_tramos()){
            for(int k=0;k<n;k+=unidad){
                int lugar=ubicacion[(pos+k)/unidad];
                if(lugar>=0)std::memcpy(history.get()+lugar,bytes+4*k,4*std::min(unidad,n-k));
            }
            esperado=pos+n;
            return;
        }
        int inicio=pos&(limite-1),m=std::min(n,limite-inicio);
        std::memcpy(history.get()+inicio,bytes,4*m);
        if(m<n)std::memcpy(history.get(),bytes+4*m,4*(n-m));
        esperado=pos+n;
    }
};

// Se usa la reserva circular existente. Al haber pocas referencias basta
// tocar las páginas de los fragmentos que va a consultar otro grupo.
class ArchivoDisperso : public ArchivoCompacto {
    static constexpr int ancho=2048;
    static_assert(onda::G%ancho==0 && (onda::music::mask+1)%onda::G==0);
    std::vector<onda::B> usadas;
    std::vector<onda::Bytes> descriptores;

    void marcar(int pos,int base,int n,const memoria::Link& link){
        for(int i=0;i<link.k;i++){
            // parse ya comprobó el retardo y que la referencia es al pasado.
            int a=pos+base-link.delay[i];
            int fin=std::min(pos,a+n);
            for(int j=a/ancho;j*ancho<fin;j++)usadas[j]=1;
        }
    }
    void analizar(int pos,int n,const onda::Bytes& refs){
        using namespace onda;
        music::DatosEnlaces datos(refs);
        View v{datos.data.data(),0,datos.bits};
        memoria::Link anteriores[2];
        for(int p=0;p<n;p+=datos.step){
            const int m=std::min(n-p,datos.step);
            for(int c=0;c<2;c++){
                auto link=music::parse(v,pos+p);
                marcar(pos,p,m,link);
                if(datos.fade){
                    marcar(pos,p,std::min(m,datos.fade),anteriores[c]);
                    anteriores[c]=link;
                }
            }
        }
        check(v.n==v.limit,"Sobran datos de motivos");
    }
    bool revisar(onda::Reader& r,U n,bool formatoAnterior){
        using namespace onda;
        const U grupos=(n+G-1)/G;
        descriptores.resize(grupos);
        usadas.resize((n+ancho-1)/ancho);
        size_t presupuesto=512*1024;
        U enlazados=0;
        for(U pos=0;pos<n;pos+=G){
            auto& refs=descriptores[pos/G];
            const U m=std::min(n-pos,G);
            U bytes=music::load(r,refs,formatoAnterior);
            check(bytes>=8 && bytes<=m*6+4,"Tamaño de grupo inválido");
            if(!refs.empty()){
                if(refs.size()>presupuesto || ++enlazados*3>grupos)return false;
                presupuesto-=refs.size();
                analizar(int(pos),int(m),refs);
                // La versión general reconstruye las referencias internas
                // en el mismo anillo. Se conserva su tramo de trabajo entero.
                for(U j=pos;j<pos+m;j+=ancho)usadas[j/ancho]=1;
            }
            if(r.base)r.take(4+bytes);
            else if(std::fseek(r.file.get(),long(4+bytes),SEEK_CUR))return false;
        }
        auto utiles=std::count(usadas.begin(),usadas.end(),onda::B(1));
        return size_t(utiles)*3<usadas.size();
    }
public:
    void preparar(onda::Reader& r,U n,bool compacto,bool formatoAnterior){
        descriptores.clear();usadas.clear();
        bool parcial=false;
        if(n>=4*onda::G){
            if(r.base){
                size_t pos=r.offset;
                {
                    bool directo=planificar(r,n,formatoAnterior,descriptores,compacto);
                    r.offset=pos;
                    if(directo)return;
                }
                parcial=revisar(r,n,formatoAnterior);
                r.offset=pos;
            }else{
#if defined(__APPLE__) || defined(__linux__)
                long pos=std::ftell(r.file.get());
                struct stat st{};
                if(pos>=0 && !::fstat(::fileno(r.file.get()),&st) && S_ISREG(st.st_mode)){
                    auto inicio=[&](){
                        onda::check(!std::fseek(r.file.get(),pos,SEEK_SET),"No se pudo volver al primer grupo");
                    };
                    {
                        bool directo=planificar(r,n,formatoAnterior,descriptores,compacto);
                        inicio();
                        if(directo)return;
                    }
                    parcial=revisar(r,n,formatoAnterior);
                    inicio();
                }
#endif
            }
        }
        if(!parcial){
            descriptores.clear();usadas.clear();
        }
        // La expansión del formato PCM16 compacto supone que todas las
        // muestras anteriores están presentes. La vía parcial evita ese paso.
        ArchivoCompacto::init(n,compacto && !parcial);
    }
    void restore(I* x,int pos,int n,U stride,const onda::Bytes& refs){
        if(descriptores.empty()){
            ArchivoCompacto::restore(x,pos,n,stride,refs);
            return;
        }
        onda::check(refs==descriptores[pos/onda::G],"Cambiaron los motivos durante la lectura");
        if(por_tramos() || !refs.empty()){
            ArchivoCompacto::restore(x,pos,n,stride,refs);
            return;
        }
        I* dst=history.get()+2*(pos&onda::music::mask);
        for(int k=0;k<n;k+=ancho){
            if(usadas[(pos+k)/ancho])copiar(x+2*k,dst+2*k,std::min(ancho,n-k));
        }
    }
};

}
