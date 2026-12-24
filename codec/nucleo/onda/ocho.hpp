// Ocho carriles de 16 bits para la programación dinámica de cortes, sin NEON: SSE2, o dos palabras de 64 bits.
// Enteros módulo 2^16: el flujo es el mismo que con la versión original.
#if defined(UNIVERSAL_X86) && !defined(PETAL_SIN_SIMD)
struct V{__m128i v;};
UNIVERSAL_DENTRO V todos(int a){return {_mm_set1_epi16(short(a))};}
UNIVERSAL_DENTRO V cargar(const std::uint16_t* p){return {_mm_loadu_si128(reinterpret_cast<const __m128i*>(p))};}
UNIVERSAL_DENTRO void poner(std::uint16_t* p,V a){_mm_storeu_si128(reinterpret_cast<__m128i*>(p),a.v);}
UNIVERSAL_DENTRO V operator+(V a,V b){return {_mm_add_epi16(a.v,b.v)};}
UNIVERSAL_DENTRO V operator-(V a,V b){return {_mm_sub_epi16(a.v,b.v)};}
UNIVERSAL_DENTRO V satura(V a,V b){return {_mm_adds_epu16(a.v,b.v)};}
UNIVERSAL_DENTRO V menor(V a,V b){return {_mm_sub_epi16(a.v,_mm_subs_epu16(a.v,b.v))};} // SSE2 no trae el mínimo sin signo
UNIVERSAL_DENTRO V antes(V a,V b){const __m128i s=_mm_set1_epi16(short(0x8000));return {_mm_cmplt_epi16(_mm_xor_si128(a.v,s),_mm_xor_si128(b.v,s))};}
UNIVERSAL_DENTRO V elegir(V m,V a,V b){return {_mm_or_si128(_mm_and_si128(m.v,a.v),_mm_andnot_si128(m.v,b.v))};}
UNIVERSAL_DENTRO int minimo(V a){
    a=menor(a,{_mm_shuffle_epi32(a.v,0x4e)});a=menor(a,{_mm_shufflelo_epi16(a.v,0x4e)});a=menor(a,{_mm_shufflelo_epi16(a.v,0xb1)});
    return _mm_cvtsi128_si32(a.v)&65535;
}
UNIVERSAL_DENTRO V chico(V a,V b){return {_mm_min_epi16(a.v,b.v)};} // los dos por debajo de 2^15
#else
struct V{D v[2];};
inline constexpr D altos=0x8000800080008000ull,unos=0x0001000100010001ull;
UNIVERSAL_DENTRO V todos(int a){const D x=D(std::uint16_t(a))*unos;return {{x,x}};}
UNIVERSAL_DENTRO V cargar(const std::uint16_t* p){V r;std::memcpy(r.v,p,16);return r;}
UNIVERSAL_DENTRO void poner(std::uint16_t* p,V a){std::memcpy(p,a.v,16);}
UNIVERSAL_DENTRO D sumar4(D a,D b){return ((a&~altos)+(b&~altos))^((a^b)&altos);}
UNIVERSAL_DENTRO D restar4(D a,D b){return ((a|altos)-(b&~altos))^((a^~b)&altos);}
UNIVERSAL_DENTRO D llenar(D m){return (m<<1)-(m>>15);} // 0x8000 -> 0xffff en cada carril
UNIVERSAL_DENTRO D antes4(D a,D b){const D t=(a|altos)-(b&~altos);return llenar(((~a&b)|(~(a^b)&~t))&altos);}
UNIVERSAL_DENTRO D elegir4(D m,D a,D b){return b^(m&(a^b));}
UNIVERSAL_DENTRO V operator+(V a,V b){return {{sumar4(a.v[0],b.v[0]),sumar4(a.v[1],b.v[1])}};}
UNIVERSAL_DENTRO V operator-(V a,V b){return {{restar4(a.v[0],b.v[0]),restar4(a.v[1],b.v[1])}};}
UNIVERSAL_DENTRO V antes(V a,V b){return {{antes4(a.v[0],b.v[0]),antes4(a.v[1],b.v[1])}};}
UNIVERSAL_DENTRO V elegir(V m,V a,V b){return {{elegir4(m.v[0],a.v[0],b.v[0]),elegir4(m.v[1],a.v[1],b.v[1])}};}
UNIVERSAL_DENTRO V satura(V a,V b){const V s=a+b,m=antes(s,a);return {{s.v[0]|m.v[0],s.v[1]|m.v[1]}};}
UNIVERSAL_DENTRO V menor(V a,V b){return elegir(antes(a,b),a,b);}
UNIVERSAL_DENTRO D chico4(D a,D b){const D m=((b|altos)-a)&altos;return elegir4(llenar(m),a,b);}
UNIVERSAL_DENTRO V chico(V a,V b){return {{chico4(a.v[0],b.v[0]),chico4(a.v[1],b.v[1])}};} // los dos por debajo de 2^15
UNIVERSAL_DENTRO int minimo(V a){
    D x=elegir4(antes4(a.v[0],a.v[1]),a.v[0],a.v[1]);const U y=U(x),z=U(x>>32);
    const U p=std::min(y&65535,z&65535),q=std::min(y>>16,z>>16);return int(std::min(p,q));
}
#endif
