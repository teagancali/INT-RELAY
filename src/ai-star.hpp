// Custom build: the pixel sparkle that marks the AI switch and anything the
// local model wrote.
#pragma once
#include <algorithm>
#include <cmath>

namespace hud {
// A four-point star sampled on a fine grid, so it is all small pixels. The
// time, in milliseconds, makes a few of them twinkle; zero holds them still.
inline void aiStar(Gdiplus::Graphics& g,float x,float y,float size,bool lit,unsigned long long time=0){
    const int n=size<16?11:size<26?15:21;
    const float cell=size/n,half=(n-1)*.5f;
    g.SetSmoothingMode(Gdiplus::SmoothingModeNone);
    for(int i=0;i<n;++i)for(int j=0;j<n;++j){
        const float dx=std::abs(i-half)/half,dy=std::abs(j-half)/half;
        const float d=std::pow(dx,.62f)+std::pow(dy,.62f);
        if(d>1.06f)continue;
        const bool heart=d<.62f;
        unsigned v=unsigned(i+int(time/110))*2654435761u^unsigned(j+int(time/330))*2246822519u;
        v^=v>>13;v*=0x2c1b3c6du;v>>=24;
        int alpha=d>.9f?150:255;
        if(time && v>232)alpha=alpha*2/5;
        Gdiplus::Color ink=!lit?Gdiplus::Color(alpha,heart?150:96,heart?152:99,heart?160:108):
            time && v<10?Gdiplus::Color(255,255,255,255):heart?Gdiplus::Color(alpha,228,212,255):Gdiplus::Color(alpha,185,140,255);
        Gdiplus::SolidBrush brush(ink);
        g.FillRectangle(&brush,x+i*cell,y+j*cell,std::max(1.f,cell*.82f),std::max(1.f,cell*.82f));
    }
}
}
