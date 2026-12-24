// Arma las señales y mide programas: CPU (usuario + sistema) y pico de memoria del proceso.
//   medidor senal salida.wav bits minutos
//   medidor huella archivo
//   medidor correr vueltas archivo_de_salida programa argumentos...   -> cpu_ns mediana,mínimo,máximo y pico en MiB
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include "../codec/zlib/zlib.h"
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#include <psapi.h>
#else
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>
#endif
using I=std::int32_t;using L=std::int64_t;using D=std::uint64_t;using B=unsigned char;
// Sólo enteros: la señal es idéntica en cualquier máquina. Tramos de 20 s; uno de cada tres vuelve atrás con otro volumen.
static int senal(const char* f,int bits,int minutos){
    const int hz=44100,m=hz*20,k=bits/8,tramos=minutos*3;std::vector<std::vector<I>> t;std::vector<B> b(size_t(m)*2*k);
    FILE* h=std::fopen(f,"wb");if(!h)return 1;
    B c[44];auto p=[&](int i,std::uint32_t v,int n){for(int j=0;j<n;j++)c[i+j]=B(v>>(8*j));};const std::uint32_t largo=std::uint32_t(b.size())*tramos;
    std::memcpy(c,"RIFF",4);p(4,36+largo,4);std::memcpy(c+8,"WAVEfmt ",8);p(16,16,4);p(20,1,2);p(22,2,2);p(24,hz,4);p(28,hz*2*k,4);p(32,2*k,2);p(34,bits,2);std::memcpy(c+36,"data",4);p(40,largo,4);std::fwrite(c,1,44,h);
    D s=88172645463325252ull;auto azar=[&]{s^=s<<13;s^=s>>7;s^=s<<17;return I(s>>44)-(1<<19);};
    L a1=0,a2=0,b1=0,b2=0,u=0,q=0,na=0,nb=0;const L tope=(L(1)<<(bits-1))-1;const int baja=bits==16?12:4;
    for(int z=0;z<tramos;z++){
        std::vector<I> x(size_t(m)*2);const bool vuelve=z%3==2 && z>=2;const auto& viejo=vuelve?t[(z/3)%2]:x;
        for(int i=0;i<m;i++){
            if(i%9000==0){na=L(azar())*60;nb=L(azar())*40;a1+=na;b1+=nb;}
            const L a=(a1*65100>>15)-(a2*32740>>15)+(azar()>>9),d=(b1*61000>>15)-(b2*32700>>15)+(azar()>>9);a2=a1;a1=a;b2=b1;b1=d;
            u=(u*29000>>15)+(azar()>>6);q=(q*21000>>15)+(azar()>>6);
            L l=(a+(d>>1)+u)>>baja,r=((a>>1)+d+q)>>baja;
            if(vuelve){l=(L(viejo[2*size_t(i)])*7>>3)+(azar()>>(bits==16?17:12));r=(L(viejo[2*size_t(i)+1])*7>>3)+(azar()>>(bits==16?17:12));}
            x[2*size_t(i)]=I(std::clamp<L>(l,-tope,tope));x[2*size_t(i)+1]=I(std::clamp<L>(r,-tope,tope));
        }
        for(size_t i=0;i<x.size();i++)for(int j=0;j<k;j++)b[i*k+j]=B(std::uint32_t(x[i])>>(8*j));
        if(std::fwrite(b.data(),1,b.size(),h)!=b.size())return 1;
        if(t.size()<2)t.push_back(std::move(x));
    }
    return std::fclose(h)!=0;
}
static int huella(const char* f){
    FILE* h=std::fopen(f,"rb");if(!h)return 1;
    std::vector<B> b(1<<20);uLong c=0;for(size_t n;(n=std::fread(b.data(),1,b.size(),h))>0;)c=crc32_z(c,b.data(),n);
    std::fclose(h);std::printf("%08x\n",unsigned(c));return 0;
}
static bool una(char** a,double& ns,double& mib){
#ifdef _WIN32
    std::string o;for(char** p=a;*p;p++)o+=(p==a?"\"":" \"")+std::string(*p)+"\"";
    STARTUPINFOA s{};s.cb=sizeof s;PROCESS_INFORMATION p{};
    if(!CreateProcessA(nullptr,o.data(),nullptr,nullptr,TRUE,0,nullptr,nullptr,&s,&p))return false;
    WaitForSingleObject(p.hProcess,INFINITE);DWORD e=1;GetExitCodeProcess(p.hProcess,&e);
    FILETIME x,y,k,u;GetProcessTimes(p.hProcess,&x,&y,&k,&u);auto v=[](FILETIME f){return double((D(f.dwHighDateTime)<<32)|f.dwLowDateTime);};ns=(v(k)+v(u))*100;
    PROCESS_MEMORY_COUNTERS m{};m.cb=sizeof m;K32GetProcessMemoryInfo(p.hProcess,&m,sizeof m);mib=double(m.PeakWorkingSetSize)/1048576;
    CloseHandle(p.hThread);CloseHandle(p.hProcess);return e==0;
#else
    const pid_t p=fork();if(!p){execvp(a[0],a);_exit(127);}
    int e=1;rusage u{};if(p<0 || wait4(p,&e,0,&u)!=p)return false;
    ns=(u.ru_utime.tv_sec+u.ru_stime.tv_sec)*1e9+(u.ru_utime.tv_usec+u.ru_stime.tv_usec)*1e3;
#ifdef __APPLE__
    mib=u.ru_maxrss/1048576.;
#else
    mib=u.ru_maxrss/1024.;
#endif
    return e==0;
#endif
}
int main(int argc,char** argv){
    if(argc==5 && !std::strcmp(argv[1],"senal"))return senal(argv[2],std::atoi(argv[3]),std::atoi(argv[4]));
    if(argc==3 && !std::strcmp(argv[1],"huella"))return huella(argv[2]);
    if(argc>4 && !std::strcmp(argv[1],"correr")){
        const int n=std::max(1,std::atoi(argv[2]));std::vector<double> t;double pico=0;
        for(int q=0;q<n;q++){
            std::remove(argv[3]);double ns=0,m=0;
            if(!una(argv+4,ns,m)){std::fprintf(stderr,"FALLA: %s\n",argv[4]);return 1;}
            t.push_back(ns);pico=std::max(pico,m);
        }
        std::sort(t.begin(),t.end());std::printf("%.0f,%.0f,%.0f,%.1f\n",t[n/2],t[0],t[n-1],pico);return 0;
    }
    std::fputs("Uso: medidor senal|huella|correr ...\n",stderr);return 2;
}
