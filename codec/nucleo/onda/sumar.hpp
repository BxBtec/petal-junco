#if defined(UNIVERSAL_X86) && !defined(PETAL_SIN_SIMD)
    __m128i s=_mm_setzero_si128();const __m128i d=_mm_cvtsi32_si128(k),cero=s,byte=_mm_set1_epi64x(255);
    for(int i=0;i<unidad;i+=8){
        // Dos parejas por registro: el índice es a|(b<<4), o 255 si alguna no entra en cuatro bits.
        auto par=[&](const U* p){
            const __m128i v=_mm_srl_epi32(_mm_loadu_si128(reinterpret_cast<const __m128i*>(p)),d);
            __m128i ok=_mm_cmpeq_epi32(_mm_srli_epi32(v,4),cero);ok=_mm_and_si128(ok,_mm_srli_epi64(ok,32));
            return _mm_and_si128(_mm_or_si128(_mm_or_si128(v,_mm_srli_epi64(v,28)),_mm_xor_si128(ok,_mm_set1_epi32(-1))),byte);
        };
        const __m128i a=par(z+i),b=par(z+i+4);
        const auto* p=reinterpret_cast<const __m128i*>(t);
        s=_mm_add_epi16(s,_mm_add_epi16(_mm_add_epi16(_mm_load_si128(p+_mm_cvtsi128_si32(a)),_mm_load_si128(p+_mm_extract_epi16(a,4))),
                                        _mm_add_epi16(_mm_load_si128(p+_mm_cvtsi128_si32(b)),_mm_load_si128(p+_mm_extract_epi16(b,4)))));
    }
    return {s};
#else
    // Dieciséis parejas de costo menor que 2^12: la suma no pasa de un carril al otro.
    D s0=0,s1=0;const D quita=D(~0u>>k)*0x100000001ull;
    for(int i=0;i<unidad;i+=2){
        D w;std::memcpy(&w,z+i,8);w=(w>>k)&quita;
        const D e=w|(w>>28);
        const auto* p=t[(w&0xfffffff0fffffff0ull)?255:U(e&255)];
        D x[2];std::memcpy(x,p,16);s0+=x[0];s1+=x[1];
    }
    return {{s0,s1}};
#endif
