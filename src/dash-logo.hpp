// Custom build: the dish and the name, filled with the short upright dashes of
// the odds chart. Drawn from shapes, so it needs no font and looks the same on
// Windows and a Mac.
#pragma once
#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

namespace hud::logo {
using Point=std::pair<float,float>;
using Contour=std::vector<Point>;
// One shape is filled even-odd, which lets a ring have its hole. Shapes add up.
using Shape=std::vector<Contour>;
constexpr float turn=6.2831853f;

struct Dashes {int pitch,wide,row,tall;};
// Sized for a mark this many pixels high.
inline Dashes dashesFor(float height){
    const int pitch=std::max(2,int(std::lround(1+height/25)));
    const int row=std::max(3,int(std::lround(pitch*1.7f)));
    return {pitch,std::max(1,int(std::lround(pitch*.55f))),row,row-std::max(1,int(std::lround(row*.28f)))};
}
inline unsigned mix(unsigned a,unsigned b){
    unsigned v=a*2654435761u^b*2246822519u;v^=v>>13;v*=0x2c1b3c6du;return v>>24;
}
struct Style {
    BYTE r,g,b;
    float fade=1,floor=.6f,rise=1,sweep=9;
};
// Fills the shapes with dashes inside the box, which anchors the rows.
inline void fill(Gdiplus::Graphics& g,const std::vector<Shape>& shapes,float left,float top,float width,float height,
                 const Dashes& m,const Style& style,unsigned long long ms){
    std::vector<Point> runs,merged;
    std::vector<float> cuts;
    const int columns=int(std::ceil(width/m.pitch));
    for(int c=0;c<columns;++c){
        const float x=left+c*m.pitch,mid=x+m.wide*.5f,along=(c*m.pitch)/std::max(1.f,width);
        runs.clear();
        for(const auto& shape:shapes){
            cuts.clear();
            for(const auto& ring:shape)for(size_t i=0;i<ring.size();++i){
                const auto a=ring[i],b=ring[(i+1)%ring.size()];
                if((a.first<=mid)!=(b.first<=mid))cuts.push_back(a.second+(b.second-a.second)*(mid-a.first)/(b.first-a.first));
            }
            std::sort(cuts.begin(),cuts.end());
            for(size_t i=0;i+1<cuts.size();i+=2)runs.push_back({cuts[i],cuts[i+1]});
        }
        if(runs.empty())continue;
        std::sort(runs.begin(),runs.end());
        merged.clear();
        for(const auto& run:runs)
            if(!merged.empty() && run.first<=merged.back().second+.5f)merged.back().second=std::max(merged.back().second,run.second);
            else merged.push_back(run);
        const float grown=std::clamp(style.rise*1.9f-along*.9f,0.f,1.f);
        const float off=std::abs(along-style.sweep);
        for(const auto& run:merged){
            const float bottom=std::floor(run.second+.5f),head=std::floor(bottom-(bottom-run.first)*grown+.5f);
            if(bottom-head<1)continue;
            const float deep=std::max(8.f,(bottom-head)*1.3f);
            auto paint=[&](float from,float high,float strength){
                if(off<.06f)strength=1;
                const bool white=off<.035f;
                Gdiplus::SolidBrush brush(Gdiplus::Color(BYTE(255*std::clamp(strength*style.fade,0.f,1.f)),
                    white?255:style.r,white?255:style.g,white?255:style.b));
                g.FillRectangle(&brush,x,from,float(m.wide),high);
            };
            int line=0;
            for(float y=std::floor(top+height+.5f)-m.row;y+m.tall>head;y-=m.row,++line){
                const float a=std::max(y,head),b=std::min(y+m.tall,bottom);
                if(b-a<1)continue;
                // Small marks have few pixels to spare, so they stay nearly solid.
                float strength=std::max(m.pitch<=2?std::max(style.floor,.86f):style.floor,1-(a-head)/deep);
                if(mix(c,line)>240)strength=std::min(1.f,strength*1.5f);
                if(ms && mix(c+7,line+unsigned(ms/180))>248)strength=1;
                paint(a,b-a,strength);
            }
            paint(head,std::max(1.f,std::floor(m.tall*.4f)),1); // The bright top edge.
        }
    }
}
// How far the highlight has crossed, every four seconds with a rest between.
inline float sweepAt(unsigned long long ms){return ms?float(ms%4000)/4000*2-.25f:9;}

inline Contour arc(float cx,float cy,float r,float from,float to,int steps){
    Contour out;
    for(int i=0;i<=steps;++i){const float a=from+(to-from)*i/steps;out.push_back({cx+std::cos(a)*r,cy+std::sin(a)*r});}
    return out;
}
// The dish and its signal in a square of this size. It sways and sends rings
// while time passes; with no time it holds still with its rings out.
inline void dish(Gdiplus::Graphics& g,float x,float y,float size,unsigned long long ms,float rise=1){
    const float k=size/22,tilt=ms?std::sin(float(ms%4000)/4000*turn)*.13f:0;
    g.SetSmoothingMode(Gdiplus::SmoothingModeNone);
    auto put=[&](float px,float py,bool sway){
        if(sway){
            const float dx=px-10.5f,dy=py-12,c=std::cos(tilt),s=std::sin(tilt);
            px=10.5f+dx*c-dy*s;py=12+dx*s+dy*c;
        }
        return Point{x+px*k,y+py*k};
    };
    auto moved=[&](const Contour& ring,bool sway){Contour out;for(const auto& p:ring)out.push_back(put(p.first,p.second,sway));return out;};
    const std::vector<Shape> body{
        {moved({{8.6f,15},{11.6f,16.5f},{14,22},{5.4f,22}},false)},
        {moved(arc(10.5f,12,7,turn/8,turn*5/8,20),true)},
        {moved({{9.9f,11.4f},{14,7.3f},{15.2f,8.5f},{11.1f,12.6f}},true)},
        {moved(arc(14.6f,7.9f,1.8f,0,turn,14),true)}};
    const Dashes m=dashesFor(size);
    fill(g,body,x,y,size,size,m,{240,244,248,1,.58f,rise},ms);
    if(rise>=1){
        const float aim=tilt-turn/8,fx=10.5f+std::cos(aim)*5.8f,fy=12+std::sin(aim)*5.8f;
        const float thick=std::max(1.15f,m.row/k*.55f);
        for(int w=0;w<(ms?3:2);++w){
            const float phase=ms?float(std::fmod(ms/2000.+w/3.,1.)):.3f+w*.4f;
            const float r=3+phase*7,fade=ms?std::sin(phase*turn/2):1;
            if(fade<.08f)continue;
            Contour ring=arc(fx,fy,r+thick/2,aim-.65f,aim+.65f,12),inner=arc(fx,fy,r-thick/2,aim+.65f,aim-.65f,12);
            ring.insert(ring.end(),inner.begin(),inner.end());
            const bool fresh=phase<.25f && ms;
            fill(g,{{moved(ring,false)}},x,y-size*.25f,size*1.35f,size*1.25f,m,
                 {BYTE(fresh?200:104),BYTE(fresh?244:220),255,fade,.7f},ms);
        }
    }
}
// Widths of the letters and the gap between them, as parts of their height.
constexpr float letterGap=.24f;
inline float wordWidth(float height){return height*(.24f+.82f+.8f+1.04f+.98f+.82f+5*letterGap);}
// INTMON, this many pixels high: INT in white and MON in cyan.
inline void word(Gdiplus::Graphics& g,float x,float y,float height,unsigned long long ms,float rise=1){
    g.SetSmoothingMode(Gdiplus::SmoothingModeNone);
    const float h=height,s=h*.24f;
    float at=x;
    const Dashes m=dashesFor(height);
    auto box=[&](float left,float top,float w,float high){return Shape{{{left,top},{left+w,top},{left+w,top+high},{left,top+high}}};};
    std::vector<Shape> ink,cyan;
    // I
    ink.push_back(box(at,y,s,h));at+=s+h*letterGap;
    auto n=[&](std::vector<Shape>& into){
        const float w=h*.82f;
        into.push_back(box(at,y,s,h));into.push_back(box(at+w-s,y,s,h));
        into.push_back({{{at,y},{at+s*1.15f,y},{at+w,y+h},{at+w-s*1.15f,y+h}}});
        at+=w+h*letterGap;
    };
    n(ink);
    // T
    {const float w=h*.8f;ink.push_back(box(at,y,w,h*.22f));ink.push_back(box(at+(w-s)/2,y,s,h));at+=w+h*letterGap;}
    // M
    {
        const float w=h*1.04f;
        cyan.push_back(box(at,y,s,h));cyan.push_back(box(at+w-s,y,s,h));
        cyan.push_back({{{at,y},{at+s*1.1f,y},{at+w/2+s/2,y+h*.68f},{at+w/2-s/2,y+h*.68f}}});
        cyan.push_back({{{at+w-s*1.1f,y},{at+w,y},{at+w/2+s/2,y+h*.68f},{at+w/2-s/2,y+h*.68f}}});
        at+=w+h*letterGap;
    }
    // O
    {
        const float w=h*.98f,cx=at+w/2,cy=y+h/2;
        Contour outer,inner;
        for(int i=0;i<36;++i){
            const float a=turn*i/36;
            outer.push_back({cx+std::cos(a)*w/2,cy+std::sin(a)*h*.52f});
            inner.push_back({cx+std::cos(a)*(w/2-s),cy+std::sin(a)*(h*.52f-s*.95f)});
        }
        cyan.push_back({outer,inner});at+=w+h*letterGap;
    }
    n(cyan);
    const float width=wordWidth(height),sweep=sweepAt(ms);
    fill(g,ink,x,y,width,h,m,{240,244,248,1,.62f,rise,sweep},ms);
    fill(g,cyan,x,y,width,h,m,{104,220,255,1,.66f,rise,sweep},ms);
}
}
