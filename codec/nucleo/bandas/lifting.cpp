// Banco reversible. Las dos ramas conservan cada canal como entero de 24 bits.
#include <algorithm>
#include <cstdint>

namespace {
// Interpolación a medio paso, 128 coeficientes simétricos.
// sinc(j+1/2) con Kaiser(beta 12) normalizada para DC unidad y cuantizada en Q26.
constexpr int32_t h[]{
    42707625,-14195365,8468799,-5997601,4611838,-3719790,3093936,-2628154,
    2266303,-1975915,1736918,-1536243,1365019,-1217017,1087732,-973827,
    872774,-782623,701839,-629200,563713,-504560,451062,-402641,
    358806,-319130,283238,-250800,221520,-195132,171391,-150078,
    130988,-113932,98736,-85238,73286,-62739,53467,-45347,
    38264,-32115,26800,-22229,18318,-14990,12176,-9811,
    7837,-6201,4856,-3760,2875,-2167,1607,-1171,
    834,-580,391,-253,155,-89,45,-18
};
// Filtros más cortos con la misma normalización Q26. El beta depende de la longitud.
constexpr int32_t h8[]{40352441,-8412725,1705404,-90688};
constexpr int32_t h16[]{42014865,-12243580,5574777,-2580604,1076434,-366998,86199,-6661};
constexpr int32_t h32[]{
    42534439,-13685012,7646545,-4903121,3295608,-2238778,1507045,-991930,
    631351,-384334,220901,-117826,56805,-23619,7618,-1260
};
constexpr int32_t h64[]{
    42671837,-14088531,8292707,-5755160,4307005,-3357466,2679836,-2168656,
    1768285,-1446587,1183647,-966386,785760,-635221,509818,-405657,
    319572,-248909,191398,-145064,108171,-79189,56769,-39727,
    27028,-17782,11230,-6733,3768,-1908,818,-241
};
constexpr int64_t BIAS = int64_t{1} << 55;
constexpr int MID = 1 << 23;

inline int32_t modular(int64_t x){
    return int32_t(uint32_t(x + MID) & 0xffffffu) - MID;
}

template<int SHIFT> inline int64_t round_nearest(int64_t x){
    // |acumulador| <= 105311864 * 2^24 < 2^51. El sesgo evita desplazar negativos.
    return ((x + BIAS + (int64_t{1} << (SHIFT-1))) >> SHIFT) - (BIAS >> SHIFT);
}

template<const auto& H, bool UPDATE, int SIGN, bool BOUNDARY>
// GCC 15 altera el resultado de la convolución escalar en -O3, incluso
// en los bordes que comparten SSE2 y AVX2. Conservar los SIMD explícitos.
#if defined(__GNUC__) && !defined(__clang__) && __GNUC__ == 15
__attribute__((optimize("no-tree-vectorize")))
#endif
void segment(int32_t* __restrict dst, int start, int end, const int32_t* __restrict src, int m){
    constexpr int K = sizeof(H)/sizeof(H[0]);
    constexpr int shift = UPDATE ? 27 : 26;
    for(int i=start; i<end; ++i){
        // Impares se predicen entre pares i e i+1. Pares se actualizan entre
        // impares i-1 e i. La extensión constante sirve también con n impar.
        const int p = i - int(UPDATE);
        int64_t l=0, r=0;
        for(int j=0; j<K; ++j){
            const int a = 2*(BOUNDARY ? std::max(0, p-j) : p-j);
            const int b = 2*(BOUNDARY ? std::min(m-1, p+j+1) : p+j+1);
            l += int64_t(H[j])*(src[a]+src[b]);
            r += int64_t(H[j])*(src[a+1]+src[b+1]);
        }
        dst[2*i]   = modular(dst[2*i]   + SIGN*round_nearest<shift>(l));
        dst[2*i+1] = modular(dst[2*i+1] + SIGN*round_nearest<shift>(r));
    }
}

template<const auto& H, bool UPDATE, int SIGN>
void step(int32_t* dst, int n, const int32_t* src, int m){
    constexpr int K = sizeof(H)/sizeof(H[0]);
    const int start = std::min(n, K-1+int(UPDATE));
    const int end = std::max(start, std::min(n, m-K+int(UPDATE)));
    segment<H,UPDATE,SIGN,true>(dst, 0, start, src, m);
    segment<H,UPDATE,SIGN,false>(dst, start, end, src, m);
    segment<H,UPDATE,SIGN,true>(dst, end, n, src, m);
}

template<const auto& H>
int lift(int32_t* even, int n, int32_t* odd, int m, int inverse){
    if(!even || !odd || m<1 || n<m || n-m>1 || n>400000000) return 1;
    if(inverse){
        step<H,true,-1>(even, n, odd, m);
        step<H,false,1>(odd, m, even, n);
    }else{
        step<H,false,-1>(odd, m, even, n);
        step<H,true,1>(even, n, odd, m);
    }
    return 0;
}
}

extern "C" int lifting(int32_t* even, int n, int32_t* odd, int m, int inverse){
    return lift<h>(even, n, odd, m, inverse);
}

extern "C" int lifting_width(int32_t* even, int n, int32_t* odd, int m, int inverse, int taps){
    switch(taps){
        case 8: return lift<h8>(even,n,odd,m,inverse);
        case 16: return lift<h16>(even,n,odd,m,inverse);
        case 32: return lift<h32>(even,n,odd,m,inverse);
        case 64: return lift<h64>(even,n,odd,m,inverse);
        case 128: return lift<h>(even,n,odd,m,inverse);
        default: return 1;
    }
}
