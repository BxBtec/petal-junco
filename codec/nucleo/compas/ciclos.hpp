// PETAL. Búsqueda sobre una retícula temporal inferida de la propia pista.
// Anclas de ventanas lejanas, evaluadas sólo por el escritor. Ningún BPM
// ni resultado flotante se necesita al restaurar el archivo.
#pragma once
#include "../onda/ritmo.hpp"
namespace onda::compas {
struct Ciclo {
    double periodo=0;
    int aciertos=0;
    void fit(const std::vector<int> (&lags)[2],int hz){
        auto delays=lags[0];
        delays.insert(delays.end(),lags[1].begin(),lags[1].end());
        memoria::unique(delays);
        music::Pulse pulse;
        pulse.fit(delays,hz);
        periodo=pulse.samples;
        aciertos=pulse.hits;
    }
    // Escoger primero con una muestra dispersa. Los candidatos finalistas
    // pasan al ajuste con los 4096 pares y al cobro de sus metadatos.
    template<int K>
    static void recortar(const I* p,int m,const std::vector<int>& test,
                         std::vector<int>& dst){
#if defined(__clang__)
#endif
        if(m<256)return;
        constexpr int trozos=16,largo=8;
        int offset[trozos]{};
        float senal[trozos][largo],peso[trozos];
        float media=float(memoria::scalar(p,p,m)/m);
        if(media<1.e-6f)return;
        for(int i=0;i<trozos;i++){
            // Desfasar los recortes para no favorecer múltiplos de dos.
            int t=(m*i)/trozos+int((U(i+17)*0x9e3779b9u>>24)*(m/trozos-largo)/256);
            offset[i]=t;
            float v=1.f+media*.001f;
            for(int j=0;j<largo;j++){
                float a=senal[i][j]=float(p[t+j]);v+=a*a;
            }
            peso[i]=1.f/std::sqrt(v);
        }
        memoria::Proposals<K> list;
        for(int d:test){
            float xx=0,xy=0;
            for(int i=0;i<trozos;i++){
                auto y=p+offset[i]-d;
                float aa=0,ab=0;
                for(int j=0;j<largo;j++){
                    float a=float(y[j]);aa+=a*a;ab+=a*senal[i][j];
                }
                xx+=aa*peso[i];xy+=ab*peso[i];
            }
            if(xx>0)list.add(d,xx,xy);
        }
        for(int j=0;j<list.n;j++)dst.push_back(list.d[j]);
    }
    void proponer(const I* x,int pos,int n,std::vector<int>& out,int modo)const{
        if(periodo<1 || pos<64 || n<64 || !modo)return;
        int limite=std::min(pos,memoria::MaxDelay);
        double u=periodo/(modo==1?1:modo==2?2:4);
        int pasos=std::min(8192,int((limite+.5)/u));
        std::vector<int> extra;
        extra.reserve(pasos*2);
        for(int k=1;k<=pasos;k++){
            double a=k*u;
            int d=int(a+.5);
            if(d>limite)break;
            if(d<64)continue;
            extra.push_back(d);
            if(modo>=4 && std::abs(a-d)>.035){
                int e=d+(a>d?1:-1);
                if(e<=limite)extra.push_back(e);
            }
        }
        if(modo==5 || extra.size()<=96)out.insert(out.end(),extra.begin(),extra.end());
        else if(modo==6){
            for(int i=0;i<n;i+=1024)
                recortar<24>(x+i,std::min(n-i,1024),extra,out);
        }else recortar<72>(x,n,extra,out);
    }
};
}
