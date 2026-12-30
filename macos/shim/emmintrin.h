#pragma once
// The few SSE2 operations that panel-board.hpp uses, for Apple silicon.
#if defined(__SSE2__)
#include_next <emmintrin.h>
#else
#include <arm_neon.h>
using __m128i=int64x2_t;
#define RELAY_U8(x) vreinterpretq_u8_s64(x)
#define RELAY_U16(x) vreinterpretq_u16_s64(x)
#define RELAY_S16(x) vreinterpretq_s16_s64(x)
#define RELAY_U32(x) vreinterpretq_u32_s64(x)
inline __m128i _mm_setzero_si128(){return vdupq_n_s64(0);}
inline __m128i _mm_set1_epi32(int v){return vreinterpretq_s64_s32(vdupq_n_s32(v));}
inline __m128i _mm_set1_epi16(short v){return vreinterpretq_s64_s16(vdupq_n_s16(v));}
inline __m128i _mm_loadu_si128(const __m128i* p){return vreinterpretq_s64_u8(vld1q_u8(reinterpret_cast<const uint8_t*>(p)));}
inline void _mm_storeu_si128(__m128i* p,__m128i v){vst1q_u8(reinterpret_cast<uint8_t*>(p),RELAY_U8(v));}
inline __m128i _mm_or_si128(__m128i a,__m128i b){return vorrq_s64(a,b);}
inline __m128i _mm_add_epi16(__m128i a,__m128i b){return vreinterpretq_s64_u16(vaddq_u16(RELAY_U16(a),RELAY_U16(b)));}
inline __m128i _mm_mullo_epi16(__m128i a,__m128i b){return vreinterpretq_s64_u16(vmulq_u16(RELAY_U16(a),RELAY_U16(b)));}
inline __m128i _mm_srli_epi16(__m128i a,int n){return vreinterpretq_s64_u16(vshlq_u16(RELAY_U16(a),vdupq_n_s16(short(-n))));}
inline __m128i _mm_unpacklo_epi8(__m128i a,__m128i b){return vreinterpretq_s64_u8(vzip1q_u8(RELAY_U8(a),RELAY_U8(b)));}
inline __m128i _mm_unpackhi_epi8(__m128i a,__m128i b){return vreinterpretq_s64_u8(vzip2q_u8(RELAY_U8(a),RELAY_U8(b)));}
inline __m128i _mm_packus_epi16(__m128i a,__m128i b){return vreinterpretq_s64_u8(vcombine_u8(vqmovun_s16(RELAY_S16(a)),vqmovun_s16(RELAY_S16(b))));}
inline __m128i _mm_cmpeq_epi32(__m128i a,__m128i b){return vreinterpretq_s64_u32(vceqq_u32(RELAY_U32(a),RELAY_U32(b)));}
// One bit for each byte's top bit.
inline int _mm_movemask_epi8(__m128i v){
    static const uint8_t bits[16]={1,2,4,8,16,32,64,128,1,2,4,8,16,32,64,128};
    const uint8x16_t m=vandq_u8(vreinterpretq_u8_s8(vshrq_n_s8(vreinterpretq_s8_s64(v),7)),vld1q_u8(bits));
    return vaddv_u8(vget_low_u8(m))|vaddv_u8(vget_high_u8(m))<<8;
}
#endif
