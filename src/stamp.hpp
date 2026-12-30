#pragma once
#include "saved-font.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace hud {
// A finished label or symbol, cut to the pixels it covers. Offsets are from
// the whole pixel it was drawn at. Colors are premultiplied.
struct Stamp {
    int x=0,y=0,w=0,h=0;
    std::vector<uint32_t> ink;
};
// The part of a picture a map is drawn on, for the few shapes that repeat
// thousands of times a frame. Coordinates and edges match GDI+.
struct Raster {
    uint32_t* pixels=nullptr;
    int pitch=0,width=0,height=0;
    static uint32_t scaled(uint32_t p,unsigned k){ // k of 255
        uint32_t rb=(p&0xff00ff)*k+0x800080,ga=((p>>8)&0xff00ff)*k+0x800080;
        rb=(rb+((rb>>8)&0xff00ff))>>8&0xff00ff;ga=(ga+((ga>>8)&0xff00ff))&0xff00ff00;
        return rb|ga;
    }
    void fill(float x,float y,float w,float h,Gdiplus::Color ink) const{
        const float x0=std::max(0.f,x+.5f),x1=std::min(float(width),x+w+.5f);
        const float y0=std::max(0.f,y+.5f),y1=std::min(float(height),y+h+.5f);
        if(!(x0<x1 && y0<y1))return;
        const uint32_t solid=0xff000000u|(uint32_t(ink.GetR())<<16)|(uint32_t(ink.GetG())<<8)|ink.GetB();
        const int left=int(x0),right=std::min(width,int(std::ceil(x1))),bottom=std::min(height,int(std::ceil(y1)));
        for(int j=int(y0);j<bottom;++j){
            const float row=ink.GetA()*(std::min(y1,j+1.f)-std::max(y0,float(j)));
            auto* line=pixels+size_t(j)*pitch;
            auto edge=[&](int i){
                const unsigned a=unsigned(row*(std::min(x1,i+1.f)-std::max(x0,float(i)))+.5f);
                if(a)line[i]=scaled(solid,a)+scaled(line[i],255-a);
            };
            edge(left);
            if(right-1>left)edge(right-1);
            // Everything between the two ends is covered evenly.
            if(const unsigned a=unsigned(row+.5f)){
                const uint32_t tint=scaled(solid,a);
                for(int i=left+1;i<right-1;++i)line[i]=tint+scaled(line[i],255-a);
            }
        }
    }
    void put(const Stamp& s,int x,int y) const{
        x+=s.x;y+=s.y;
        const int left=std::max(0,-x),right=std::min(s.w,width-x);
        for(int j=std::max(0,-y),end=std::min(s.h,height-y);j<end;++j){
            auto* to=pixels+size_t(y+j)*pitch+x;
            const auto* from=s.ink.data()+size_t(j)*s.w;
            for(int i=left;i<right;++i)if(const unsigned a=from[i]>>24)
                to[i]=a==255?from[i]:from[i]+scaled(to[i],255-a);
        }
    }
};
// Kept per drawing thread, and dropped as a whole when it grows too large.
struct StampBook {
    std::unordered_map<std::wstring,Stamp> pages;
    size_t held=0;
    static StampBook& mine(){static thread_local StampBook book;return book;}
    // paint(graphics) draws around the origin, inside the given bounds.
    template<class Paint>
    const Stamp& get(const std::wstring& key,int left,int top,int right,int bottom,Paint paint){
        if(auto it=pages.find(key);it!=pages.end())return it->second;
        if(held>size_t(6)<<20){pages.clear();held=0;}
        const int w=right-left,h=bottom-top;
        std::vector<uint32_t> art(size_t(w)*h);
        {
            Gdiplus::Bitmap image(w,h,w*4,PixelFormat32bppPARGB,reinterpret_cast<BYTE*>(art.data()));
            Gdiplus::Graphics g(&image);
            g.SetPageUnit(Gdiplus::UnitPixel);
            g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            g.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAliasGridFit);
            g.TranslateTransform(float(-left),float(-top));
            paint(g);
        }
        int x0=w,y0=h,x1=0,y1=0;
        for(int j=0;j<h;++j)for(int i=0;i<w;++i)if(art[size_t(j)*w+i]>>24){
            x0=std::min(x0,i);x1=std::max(x1,i+1);y0=std::min(y0,j);y1=std::max(y1,j+1);
        }
        Stamp s;
        if(x0<x1){
            s={left+x0,top+y0,x1-x0,y1-y0,{}};
            s.ink.reserve(size_t(s.w)*s.h);
            for(int j=y0;j<y1;++j)s.ink.insert(s.ink.end(),&art[size_t(j)*w+x0],&art[size_t(j)*w+x0]+s.w);
        }
        held+=s.ink.size()*4+key.size()*2+120;
        return pages[key]=std::move(s);
    }
};
}
