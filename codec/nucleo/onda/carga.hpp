// Lectura inicial para los perfiles que consultan repeticiones antes de
// comprimir. Los intervalos no se solapan y el CRC corresponde al WAV
// canónico en orden de escucha con independencia de la cantidad de hilos.
#pragma once
#include "pcm.hpp"
#include <atomic>
#include <cerrno>
#include <future>
namespace onda {
inline int load_method(){
    auto method=std::getenv("PETAL_CARGA");
    return method?std::clamp(std::atoi(method),0,2):1;
}
inline void load_track(Reader& r,Wave& audio,int workers,int path){
#if defined(__APPLE__) || defined(__linux__)
    if(path && workers>1 && audio.n>=524288){
        constexpr U batch=262144;
        int fd=fileno(r.file.get());
        auto pos=std::ftell(r.file.get());
        if(path==2)r.map(1);
        if(r.base || (fd>=0 && pos>=0)){
            auto bytes=size_t(audio.n)*audio.stride;
            const B* mapped=r.base?r.take(bytes):nullptr;
            audio.x.reset(new I[2*audio.n]);
            U n=(audio.n+batch-1)/batch;
            std::vector<U> sums(n);
            std::atomic<U> cursor{0};
            auto task=[&](){
                std::unique_ptr<B[]> work;
                if(!mapped)work.reset(new B[batch*audio.stride]);
                for(;;){
                    U j=cursor.fetch_add(1,std::memory_order_relaxed);
                    if(j>=n)break;
                    U offset=j*batch,limit=std::min(batch,audio.n-offset);
                    size_t start=size_t(offset)*audio.stride,length=limit*audio.stride;
                    auto p=mapped?mapped+start:work.get();
                    if(!mapped){
                        size_t k=0;
                        while(k<length){
                            auto a=::pread(fd,work.get()+k,length-k,off_t(pos+start+k));
                            if(a<0 && errno==EINTR)continue;
                            check(a>0,"No se pudo leer el bloque PCM");k+=size_t(a);
                        }
                    }
                    sums[j]=crc(p,length);unpack(p,audio.x.get()+2*offset,int(limit),audio.stride);
                }
            };
            std::vector<std::future<void>> pool;
            for(U i=1;i<std::min(n,U(workers));i++)pool.push_back(std::async(std::launch::async,task));
            task();
            for(auto& done:pool)done.get();
            if(!mapped)check(std::fseek(r.file.get(),pos+long(bytes),SEEK_SET)==0,"Posición WAV incorrecta");
            audio.sum=0;
            for(U i=0;i<n;i++){
                U m=std::min(batch,audio.n-i*batch);
                audio.sum=U(crc32_combine(audio.sum,sums[i],m*audio.stride));
            }
            return;
        }
    }
#else
    (void)path;(void)workers;
#endif
    audio.load(r);
}
}
