// La transformación afín requiere IEEE-754 con redondeo separado de cada
// operación. La unidad de compilación que la implementa desactiva la FMA.
#pragma once
#include "ans.hpp"
#include <memory>
namespace onda::affine {
bool encode(I* x,int n,Bytes& meta);
struct Decoder {
    struct Body;
    std::unique_ptr<Body> state;
    Decoder();
    ~Decoder();
    void init(const Bytes& meta,int n);
    void restore(I* x,int pos,int n);
};
}
