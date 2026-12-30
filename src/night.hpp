#pragma once
// Custom build: night mode. Turns a finished picture warm, so every page,
// panel and menu changes together without each one knowing about it.
#include "hud.hpp"
#ifdef __SSE2__
#include <emmintrin.h>
#endif

namespace hud::night {
// Degrees above the horizon, good to a fraction of a degree.
inline double sunElevation(const Place& p,Tick utc){
    constexpr double rad=0.017453292519943295;
    const double d=(double(utc)-double(unixBase)-946728000.)/86400;
    const double g=(357.529+.98560028*d)*rad,q=280.459+.98564736*d;
    const double l=(q+1.915*std::sin(g)+.020*std::sin(2*g))*rad,e=23.439*rad;
    const double ra=std::atan2(std::cos(e)*std::sin(l),std::cos(l)),dec=std::asin(std::sin(e)*std::sin(l));
    const double hour=std::fmod(18.697374558+24.06570982441908*d,24.)*15*rad+p.lon*rad-ra;
    return std::asin(std::sin(p.lat*rad)*std::sin(dec)+std::cos(p.lat*rad)*std::cos(dec)*std::cos(hour))/rad;
}
inline bool on(const Config& c,Tick utc){
    return c.nightAuto && c.place.valid()?sunElevation(c.place,utc)<-.833:c.nightMode;
}
// White becomes amber (or red), cyan a softer amber, and red stays the
// strongest color so warnings still stand out. Black stays black.
inline uint32_t warm(uint32_t v,bool red){
    const int r=(v>>16)&255,g=(v>>8)&255,b=v&255;
    const int x=(51*r+128*g+77*b)>>8;
    const int R=r>x?r:x;
    const int G=(red?10*r+26*g+10*b:36*r+92*g+26*b)>>8;
    const int B=(red?5*r+8*g+9*b:5*r+20*g+20*b)>>8;
    return (v&0xff000000u)|uint32_t(R<<16|G<<8|B);
}
inline void warm(uint32_t* pixels,size_t count,bool red,uint32_t alpha=0){
    size_t i=0;
#ifdef __SSE2__
    // The same sums, four pixels at a time. The map needs this every frame.
    const __m128i low=_mm_set1_epi32(0x00ff00ff),one=_mm_set1_epi32(255),solid=_mm_set1_epi32(int(0xff000000u)),add=_mm_set1_epi32(int(alpha));
    auto pair=[](int r,int b){return _mm_set1_epi32(r<<16|b);};
    const __m128i xrb=pair(51,77),xg=_mm_set1_epi32(128);
    const __m128i grb=red?pair(10,10):pair(36,26),gg=_mm_set1_epi32(red?26:92);
    const __m128i brb=red?pair(5,9):pair(5,20),bg=_mm_set1_epi32(red?8:20);
    for(;i+4<=count;i+=4){
        const __m128i v=_mm_loadu_si128(reinterpret_cast<const __m128i*>(pixels+i));
        const __m128i rb=_mm_and_si128(v,low),g=_mm_and_si128(_mm_srli_epi32(v,8),one);
        auto sum=[&](__m128i a,__m128i b){return _mm_srli_epi32(_mm_add_epi32(_mm_madd_epi16(rb,a),_mm_madd_epi16(g,b)),8);};
        const __m128i R=_mm_max_epi16(_mm_srli_epi32(rb,16),sum(xrb,xg));
        __m128i out=_mm_or_si128(_mm_slli_epi32(R,16),_mm_or_si128(_mm_slli_epi32(sum(grb,gg),8),sum(brb,bg)));
        out=_mm_or_si128(out,_mm_or_si128(_mm_and_si128(v,solid),add));
        _mm_storeu_si128(reinterpret_cast<__m128i*>(pixels+i),out);
    }
#endif
    for(;i<count;++i)pixels[i]=warm(pixels[i],red)|alpha;
}
inline COLORREF warmRef(COLORREF c,bool red){
    auto v=warm(uint32_t(GetRValue(c))<<16|uint32_t(GetGValue(c))<<8|GetBValue(c),red);
    return RGB((v>>16)&255,(v>>8)&255,v&255);
}
}
