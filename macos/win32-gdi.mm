// Bitmaps, regions, fonts and text for the shared screens. Plain fills and
// copies work on memory directly. Core Graphics draws letters and curves.
#include "win32-private.hpp"
#import <Cocoa/Cocoa.h>
#include <mutex>

using namespace mac;

namespace mac {
// ---- Regions: lists of rectangles that never overlap ----
RECT bounds(const Rects& list){
    RECT all{};
    for(auto& r:list)UnionRect(&all,&all,&r);
    return all;
}
void clipTo(Rects& list,const RECT& r){
    size_t n=0;
    for(size_t i=0;i<list.size();++i){RECT out;if(IntersectRect(&out,&list[i],&r))list[n++]=out;}
    list.resize(n);
}
void clipTo(Rects& list,const Rects& other){
    if(other.size()==1){clipTo(list,other[0]);return;}
    Rects out;
    for(auto& a:list)for(auto& b:other){RECT r;if(IntersectRect(&r,&a,&b))out.push_back(r);}
    list=std::move(out);
}
void subtract(Rects& list,const RECT& r){
    if(IsRectEmpty(&r))return;
    Rects out;out.reserve(list.size()+4);
    for(auto& a:list){
        RECT o;
        if(!IntersectRect(&o,&a,&r)){out.push_back(a);continue;}
        if(a.top<o.top)out.push_back({a.left,a.top,a.right,o.top});
        if(a.left<o.left)out.push_back({a.left,o.top,o.left,o.bottom});
        if(o.right<a.right)out.push_back({o.right,o.top,a.right,o.bottom});
        if(o.bottom<a.bottom)out.push_back({a.left,o.bottom,a.right,a.bottom});
    }
    list=std::move(out);
}
void add(Rects& list,const RECT& r){
    if(IsRectEmpty(&r))return;
    for(auto& a:list){RECT o;if(IntersectRect(&o,&a,&r) && EqualRect(&o,&r))return;}
    subtract(list,r);list.push_back(r);
    // Many small pieces cost more to walk than the area they save.
    if(list.size()>320){auto all=bounds(list);list.assign(1,all);}
}
static CGColorSpaceRef rgbSpace(){static auto space=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);return space;}
CGContextRef Canvas::context(){
    if(cg || w<=0 || h<=0 || !px)return cg;
    cg=CGBitmapContextCreate(px,w,h,8,size_t(pitch)*4,rgbSpace(),kCGBitmapByteOrder32Little|uint32_t(kCGImageAlphaNoneSkipFirst));
    if(cg){
        CGContextTranslateCTM(cg,0,h);CGContextScaleCTM(cg,1,-1);
        CGContextSetShouldSmoothFonts(cg,false);
        CGContextSetAllowsFontSubpixelQuantization(cg,false);
    }
    return cg;
}
void retain(HGDIOBJ o){if(o && !static_cast<GdiObject*>(o)->stock)++static_cast<GdiObject*>(o)->refs;}
void letGo(HGDIOBJ p){
    if(!p)return;
    auto o=static_cast<GdiObject*>(p);
    if(o->stock || --o->refs>0)return;
    switch(o->kind){
    case GdiObject::Bitmap:delete static_cast<HBITMAP>(o);break;
    case GdiObject::Font:delete static_cast<HFONT>(o);break;
    case GdiObject::Brush:delete static_cast<HBRUSH>(o);break;
    case GdiObject::Pen:delete static_cast<HPEN>(o);break;
    case GdiObject::Region:delete static_cast<HRGN>(o);break;
    }
}
CanvasView canvas(HDC dc){
    CanvasView v;
    if(!dc || !dc->target)return v;
    auto& clip=dc->clips();
    v={dc->target->px,dc->target->pitch,dc->target->w,dc->target->h,dc->origin(),clip.data(),int(clip.size())};
    return v;
}
void touched(HDC dc,const RECT* area){
    if(!dc || !dc->window || (dc->painting && dc->same.empty()))return;
    RECT r=bounds(dc->clips());
    if(area && !IntersectRect(&r,&r,area))return;
    if(dc->painting){subtract(dc->same,r);return;}
    markDirty(dc->window,r);
}
HDC makeDC(Canvas* target,HWND window,POINT base,Rects system,bool painting){
    auto dc=new HDC__;
    dc->target=target;dc->window=window;dc->base=base;dc->system=std::move(system);dc->painting=painting;
    dc->s.font=HFONT(GetStockObject(SYSTEM_FONT));
    dc->s.brush=HBRUSH(GetStockObject(WHITE_BRUSH));
    dc->s.pen=HPEN(GetStockObject(BLACK_PEN));
    return dc;
}
static void releaseState(HDC__::State& s){letGo(s.font);letGo(s.brush);letGo(s.pen);}
void freeDC(HDC dc){
    if(!dc)return;
    releaseState(dc->s);
    for(auto& s:dc->saves)releaseState(s);
    letGo(dc->bitmap);
    delete dc;
}
static uint32_t pixel(COLORREF c){return 0xff000000u|uint32_t(GetRValue(c))<<16|uint32_t(GetGValue(c))<<8|GetBValue(c);}
static void paintRect(HDC dc,RECT r,uint32_t ink){
    auto& t=*dc->target;
    for(auto& c:dc->clips()){
        RECT o;
        if(!IntersectRect(&o,&c,&r))continue;
        for(LONG y=o.top;y<o.bottom;++y)memset_pattern4(t.px+size_t(y)*t.pitch+o.left,&ink,size_t(o.right-o.left)*4);
    }
}
static CGContextRef open(HDC dc,const RECT* area){
    auto cg=dc->target?dc->target->context():nullptr;
    if(!cg)return nullptr;
    auto& clip=dc->clips();
    if(clip.empty())return nullptr;
    CGContextSaveGState(cg);
    // One clip that already covers the area needs no work.
    RECT o;
    if(area && clip.size()==1 && IntersectRect(&o,&clip[0],area) && EqualRect(&o,area))return cg;
    std::vector<CGRect> rects;
    for(auto& c:clip)rects.push_back(CGRectMake(c.left,c.top,c.right-c.left,c.bottom-c.top));
    CGContextClipToRects(cg,rects.data(),rects.size());
    return cg;
}
}
const Rects& HDC__::clips(){
    if(stale){
        clip=system;
        if(s.user)clipTo(clip,*s.user);
        if(target)clipTo(clip,RECT{0,0,target->w,target->h});
        stale=false;
    }
    return clip;
}

// ---- Device contexts ----
HDC CreateCompatibleDC(HDC){return makeDC(nullptr,nullptr,{},{},false);}
bool DeleteDC(HDC dc){freeDC(dc);return true;}
int SaveDC(HDC dc){
    retain(dc->s.font);retain(dc->s.brush);retain(dc->s.pen);
    dc->saves.push_back(dc->s);
    return int(dc->saves.size());
}
bool RestoreDC(HDC dc,int level){
    int keep=level<0?int(dc->saves.size())+level:level-1;
    if(keep<0 || keep>=int(dc->saves.size()))return false;
    while(int(dc->saves.size())>keep){
        releaseState(dc->s);
        dc->s=std::move(dc->saves.back());
        dc->saves.pop_back();
    }
    dc->stale=true;
    return true;
}
static HBITMAP makeBitmap(int w,int h,uint32_t fill){
    if(w<=0 || h<=0 || int64_t(w)*h>int64_t(1)<<29)return nullptr;
    auto b=new HBITMAP__;
    b->canvas.size(w,h);
    if(fill!=0xff000000u)std::fill(b->canvas.own.begin(),b->canvas.own.end(),fill);
    return b;
}
HBITMAP CreateCompatibleBitmap(HDC,int w,int h){return makeBitmap(std::max(1,w),std::max(1,h),0xff000000u);}
HBITMAP CreateDIBSection(HDC,const BITMAPINFO* info,UINT,void** bits,HANDLE,DWORD){
    auto& b=info->bmiHeader;
    if(b.biBitCount!=32 || b.biHeight>=0)return nullptr; // Every caller asks for top-down color.
    auto made=makeBitmap(int(b.biWidth),int(-b.biHeight),0);
    if(made && bits)*bits=made->canvas.px;
    return made;
}
HGDIOBJ SelectObject(HDC dc,HGDIOBJ p){
    if(!dc || !p)return nullptr;
    auto o=static_cast<GdiObject*>(p);
    auto swap=[&](auto& slot){
        HGDIOBJ old=slot;
        retain(p);
        slot=static_cast<std::remove_reference_t<decltype(slot)>>(p);
        // The caller still owns the old one, so dropping our hold is enough.
        letGo(old);
        return old;
    };
    switch(o->kind){
    case GdiObject::Font:return swap(dc->s.font);
    case GdiObject::Brush:return swap(dc->s.brush);
    case GdiObject::Pen:return swap(dc->s.pen);
    case GdiObject::Bitmap:{
        if(dc->window)return nullptr;
        static HBITMAP empty=[]{auto b=makeBitmap(1,1,0);b->stock=true;return b;}();
        auto next=static_cast<HBITMAP>(o);
        HGDIOBJ old=dc->bitmap?dc->bitmap:empty;
        retain(next);
        letGo(dc->bitmap);
        dc->bitmap=next;dc->target=&next->canvas;
        dc->system.assign(1,RECT{0,0,next->canvas.w,next->canvas.h});
        dc->stale=true;
        return old;
    }
    case GdiObject::Region:SelectClipRgn(dc,static_cast<HRGN>(o));return nullptr;
    }
    return nullptr;
}
bool DeleteObject(HGDIOBJ o){letGo(o);return o!=nullptr;}
HGDIOBJ GetStockObject(int id){
    static HGDIOBJ list[24];
    static std::once_flag once;
    std::call_once(once,[]{
        auto brush=[](COLORREF c,bool none,bool dc){auto b=new HBRUSH__;b->stock=true;b->color=c;b->none=none;b->dc=dc;return b;};
        auto pen=[](COLORREF c,bool none,bool dc){auto b=new HPEN__;b->stock=true;b->color=c;b->none=none;b->dc=dc;return b;};
        list[WHITE_BRUSH]=brush(0xffffff,false,false);list[BLACK_BRUSH]=brush(0,false,false);
        list[NULL_BRUSH]=brush(0,true,false);list[DC_BRUSH]=brush(0,false,true);
        list[WHITE_PEN]=pen(0xffffff,false,false);list[BLACK_PEN]=pen(0,false,false);
        list[NULL_PEN]=pen(0,true,false);list[DC_PEN]=pen(0,false,true);
        auto font=HFONT(CreateFontW(-13,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,0,0,L"Segoe UI"));
        font->stock=true;list[SYSTEM_FONT]=list[DEFAULT_GUI_FONT]=font;
    });
    return id>=0 && id<24?list[id]:nullptr;
}
int GetObjectW(HANDLE p,int size,void* out){
    auto o=static_cast<GdiObject*>(p);
    if(!o || !out)return 0;
    if(o->kind==GdiObject::Bitmap && size>=int(sizeof(BITMAP))){
        auto& c=static_cast<HBITMAP>(o)->canvas;
        *static_cast<BITMAP*>(out)={0,c.w,c.h,c.pitch*4,1,32,c.px};
        return sizeof(BITMAP);
    }
    if(o->kind==GdiObject::Font && size>=int(sizeof(LOGFONTW))){
        *static_cast<LOGFONTW*>(out)=static_cast<HFONT>(o)->log;
        return sizeof(LOGFONTW);
    }
    return 0;
}
HBRUSH CreateSolidBrush(COLORREF c){auto b=new HBRUSH__;b->color=c;return b;}
HPEN CreatePen(int,int width,COLORREF c){auto p=new HPEN__;p->color=c;p->width=std::max(1,width);return p;}
HFONT CreateFontIndirectW(const LOGFONTW* l){
    auto f=new HFONT__;
    f->log=*l;
    f->face=face(l->lfFaceName,float(std::abs(l->lfHeight?l->lfHeight:-12)),int(l->lfWeight?l->lfWeight:FW_NORMAL),l->lfItalic!=0);
    return f;
}
HFONT CreateFontW(int h,int w,int esc,int orient,int weight,DWORD italic,DWORD under,DWORD strike,
                  DWORD charset,DWORD out,DWORD clip,DWORD quality,DWORD pitch,LPCWSTR name){
    LOGFONTW l{h,w,esc,orient,weight,BYTE(italic),BYTE(under),BYTE(strike),BYTE(charset),BYTE(out),BYTE(clip),BYTE(quality),BYTE(pitch),{}};
    if(name)wcsncpy(l.lfFaceName,name,31);
    return CreateFontIndirectW(&l);
}
COLORREF SetTextColor(HDC dc,COLORREF c){return std::exchange(dc->s.text,c);}
COLORREF SetBkColor(HDC dc,COLORREF c){return std::exchange(dc->s.back,c);}
int SetBkMode(HDC dc,int m){return std::exchange(dc->s.backMode,m);}
COLORREF SetDCBrushColor(HDC dc,COLORREF c){return std::exchange(dc->s.dcBrush,c);}
COLORREF SetDCPenColor(HDC dc,COLORREF c){return std::exchange(dc->s.dcPen,c);}
int SetTextCharacterExtra(HDC dc,int n){return std::exchange(dc->s.extra,n);}
int SetStretchBltMode(HDC dc,int m){return std::exchange(dc->s.stretch,m);}
bool SetBrushOrgEx(HDC,int,int,POINT*){return true;}
bool SetViewportOrgEx(HDC dc,int x,int y,POINT* old){if(old)*old=dc->s.view;dc->s.view={x,y};return true;}
bool GdiFlush(){return true;}

// ---- Clipping ----
static HRGN region(Rects list){auto r=new HRGN__;r->rects=std::move(list);return r;}
static int complexity(const Rects& r){return r.empty()?NULLREGION:r.size()==1?SIMPLEREGION:COMPLEXREGION;}
HRGN CreateRectRgn(int a,int b,int c,int d){RECT r{a,b,c,d};return region(IsRectEmpty(&r)?Rects{}:Rects{r});}
HRGN CreateRectRgnIndirect(const RECT* r){return region(IsRectEmpty(r)?Rects{}:Rects{*r});}
HRGN CreateRoundRectRgn(int l,int t,int r,int b,int w,int h){
    // The right and bottom edges are left out, as on Windows.
    --r;--b;
    Rects list;
    const double rx=std::min(w,r-l)*.5,ry=std::min(h,b-t)*.5;
    if(r<=l || b<=t)return region({});
    const int bands=int(std::ceil(ry));
    auto inset=[&](int i){
        const double y=ry-i-.5,k=ry>0?std::max(0.,1-y*y/(ry*ry)):1;
        return int(std::floor(rx-rx*std::sqrt(k)+.5));
    };
    for(int i=0;i<bands;++i)list.push_back({l+inset(i),t+i,r-inset(i),t+i+1});
    if(b-t>2*bands)list.push_back({l,t+bands,r,b-bands});
    for(int i=std::min(bands,b-t-bands)-1;i>=0;--i)list.push_back({l+inset(i),b-1-i,r-inset(i),b-i});
    return region(std::move(list));
}
int CombineRgn(HRGN out,HRGN a,HRGN b,int mode){
    Rects r=a->rects;
    if(mode==RGN_OR)for(auto& x:b->rects)add(r,x);
    else if(mode==RGN_AND)clipTo(r,b->rects);
    else if(mode==RGN_DIFF)for(auto& x:b->rects)subtract(r,x);
    out->rects=std::move(r);
    return complexity(out->rects);
}
int OffsetRgn(HRGN r,int x,int y){for(auto& a:r->rects)OffsetRect(&a,x,y);return complexity(r->rects);}
DWORD GetRegionData(HRGN r,DWORD size,RGNDATA* out){
    const DWORD need=DWORD(offsetof(RGNDATA,Buffer)+r->rects.size()*sizeof(RECT));
    if(!out)return need;
    if(size<need)return 0;
    out->rdh={sizeof(RGNDATAHEADER),1,DWORD(r->rects.size()),DWORD(r->rects.size()*sizeof(RECT)),bounds(r->rects)};
    if(!r->rects.empty())memcpy(out->Buffer,r->rects.data(),r->rects.size()*sizeof(RECT));
    return need;
}
int SelectClipRgn(HDC dc,HRGN r){
    if(!r)dc->s.user.reset();
    else{dc->s.user=r->rects;for(auto& a:*dc->s.user)OffsetRect(&a,dc->base.x,dc->base.y);}
    dc->stale=true;
    return complexity(dc->clips());
}
static Rects& userClip(HDC dc){if(!dc->s.user)dc->s.user=dc->system;dc->stale=true;return *dc->s.user;}
int IntersectClipRect(HDC dc,int l,int t,int r,int b){
    auto o=dc->origin();clipTo(userClip(dc),RECT{l+o.x,t+o.y,r+o.x,b+o.y});return complexity(dc->clips());
}
int ExcludeClipRect(HDC dc,int l,int t,int r,int b){
    auto o=dc->origin();subtract(userClip(dc),RECT{l+o.x,t+o.y,r+o.x,b+o.y});return complexity(dc->clips());
}
int GetClipBox(HDC dc,RECT* r){auto o=dc->origin();*r=bounds(dc->clips());OffsetRect(r,-o.x,-o.y);return complexity(dc->clips());}
bool RectVisible(HDC dc,const RECT* r){
    auto o=dc->origin();RECT a=*r,x;OffsetRect(&a,o.x,o.y);
    for(auto& c:dc->clips())if(IntersectRect(&x,&c,&a))return true;
    return false;
}

// ---- Shapes and pictures ----
int FillRect(HDC dc,const RECT* area,HBRUSH brush){
    if(!dc->target || !brush || brush->none)return 0;
    auto o=dc->origin();RECT r=*area;OffsetRect(&r,o.x,o.y);
    paintRect(dc,r,pixel(brush->dc?dc->s.dcBrush:brush->color));
    touched(dc,&r);
    return 1;
}
int FrameRect(HDC dc,const RECT* a,HBRUSH b){
    for(RECT r:{RECT{a->left,a->top,a->right,a->top+1},RECT{a->left,a->bottom-1,a->right,a->bottom},
                RECT{a->left,a->top,a->left+1,a->bottom},RECT{a->right-1,a->top,a->right,a->bottom}})FillRect(dc,&r,b);
    return 1;
}
bool DrawFocusRect(HDC dc,const RECT* a){
    if(!dc->target)return false;
    auto o=dc->origin();RECT r=*a;OffsetRect(&r,o.x,o.y);
    auto dot=[&](LONG x,LONG y){
        if((x+y)&1)return;
        POINT p{x,y};
        for(auto& c:dc->clips())if(PtInRect(&c,p)){dc->target->px[size_t(y)*dc->target->pitch+x]^=0xffffff;break;}
    };
    for(LONG x=r.left;x<r.right;++x){dot(x,r.top);dot(x,r.bottom-1);}
    for(LONG y=r.top+1;y<r.bottom-1;++y){dot(r.left,y);dot(r.right-1,y);}
    touched(dc,&r);
    return true;
}
bool MoveToEx(HDC dc,int x,int y,POINT* old){if(old)*old=dc->s.pos;dc->s.pos={x,y};return true;}
bool LineTo(HDC dc,int x,int y){
    auto from=std::exchange(dc->s.pos,POINT{x,y});
    auto pen=dc->s.pen;
    if(!dc->target || pen->none)return true;
    const COLORREF color=pen->dc?dc->s.dcPen:pen->color;
    auto o=dc->origin();
    const LONG half=pen->width/2;
    if(from.x==x || from.y==y){
        RECT r=from.x==x?RECT{x-half,std::min<LONG>(from.y,y),x-half+pen->width,std::max<LONG>(from.y,y)}:
                         RECT{std::min<LONG>(from.x,x),y-half,std::max<LONG>(from.x,x),y-half+pen->width};
        OffsetRect(&r,o.x,o.y);paintRect(dc,r,pixel(color));touched(dc,&r);
        return true;
    }
    if(auto cg=open(dc,nullptr)){
        CGContextSetRGBStrokeColor(cg,GetRValue(color)/255.,GetGValue(color)/255.,GetBValue(color)/255.,1);
        CGContextSetLineWidth(cg,pen->width);
        CGContextMoveToPoint(cg,from.x+o.x+.5,from.y+o.y+.5);CGContextAddLineToPoint(cg,x+o.x+.5,y+o.y+.5);
        CGContextStrokePath(cg);CGContextRestoreGState(cg);
        touched(dc);
    }
    return true;
}
// Copy unscaled pixels to picture coordinates.
// A moving map sends the whole picture although only a few symbols moved. Copy
// the tiles that differ and remember the others, so they need not be shown again.
static bool copyChanged(HDC dc,const RECT& r,const uint32_t* src,int pitch){
    if(!dc->window || !dc->painting || !dc->same.empty())return false;
    RECT all;
    if(!IntersectRect(&all,&r,&dc->system[0]) || long(all.right-all.left)*(all.bottom-all.top)<400000)return false;
    constexpr LONG tw=192,th=64;
    auto& t=*dc->target;
    Rects same;
    for(auto& c:dc->clips()){
        RECT o;
        if(!IntersectRect(&o,&c,&r))continue;
        for(LONG y=o.top;y<o.bottom;y+=th){
            const LONG end=std::min(y+th,o.bottom);
            LONG run=o.left;
            for(LONG x=o.left;x<o.right;x+=tw){
                const LONG right=std::min(x+tw,o.right);const size_t bytes=size_t(right-x)*4;
                LONG row=y;
                for(;row<end;++row)if(memcmp(t.px+size_t(row)*t.pitch+x,src+ptrdiff_t(row-r.top)*pitch+(x-r.left),bytes))break;
                if(row==end)continue;
                if(run<x)same.push_back({run,y,x,end});
                run=right;
                for(;row<end;++row)memcpy(t.px+size_t(row)*t.pitch+x,src+ptrdiff_t(row-r.top)*pitch+(x-r.left),bytes);
            }
            if(run<o.right)same.push_back({run,y,o.right,end});
        }
    }
    dc->same=std::move(same);
    return true;
}
static void copyIn(HDC dc,RECT r,const uint32_t* src,int pitch){
    if(!dc->system.empty() && copyChanged(dc,r,src,pitch))return;
    auto& t=*dc->target;
    for(auto& c:dc->clips()){
        RECT o;
        if(!IntersectRect(&o,&c,&r))continue;
        const size_t bytes=size_t(o.right-o.left)*4;
        const bool up=src+size_t(o.top-r.top)*pitch<t.px+size_t(o.top)*t.pitch; // Safe when a picture scrolls itself.
        for(LONG i=0;i<o.bottom-o.top;++i){
            const LONG y=up?o.bottom-1-i:o.top+i;
            memmove(t.px+size_t(y)*t.pitch+o.left,src+ptrdiff_t(y-r.top)*pitch+(o.left-r.left),bytes);
        }
    }
    touched(dc,&r);
}
static void scaleIn(HDC dc,RECT r,const uint32_t* src,int pitch,int w,int h){
    if(IsRectEmpty(&r) || w<=0 || h<=0)return;
    auto cg=open(dc,&r);
    if(!cg)return;
    auto data=CGDataProviderCreateWithData(nullptr,src,size_t(pitch)*4*(h-1)+size_t(w)*4,nullptr);
    auto image=CGImageCreate(w,h,8,32,size_t(pitch)*4,rgbSpace(),kCGBitmapByteOrder32Little|uint32_t(kCGImageAlphaNoneSkipFirst),
                             data,nullptr,true,kCGRenderingIntentDefault);
    CGContextSetInterpolationQuality(cg,dc->s.stretch==HALFTONE?kCGInterpolationHigh:kCGInterpolationLow);
    CGContextSetShouldAntialias(cg,false);
    CGContextTranslateCTM(cg,r.left,r.bottom);CGContextScaleCTM(cg,1,-1);
    CGContextDrawImage(cg,CGRectMake(0,0,r.right-r.left,r.bottom-r.top),image);
    CGContextRestoreGState(cg);
    CGImageRelease(image);CGDataProviderRelease(data);
    touched(dc,&r);
}
bool BitBlt(HDC dc,int x,int y,int w,int h,HDC from,int sx,int sy,DWORD){
    if(!dc->target || !from || !from->target)return false;
    auto o=dc->origin(),q=from->origin();
    RECT r{x+o.x,y+o.y,x+o.x+w,y+o.y+h};
    LONG fx=sx+q.x,fy=sy+q.y;
    auto& s=*from->target;
    if(fx<0){r.left-=fx;fx=0;}
    if(fy<0){r.top-=fy;fy=0;}
    r.right=std::min<LONG>(r.right,r.left+s.w-fx);r.bottom=std::min<LONG>(r.bottom,r.top+s.h-fy);
    if(!IsRectEmpty(&r))copyIn(dc,r,s.px+size_t(fy)*s.pitch+fx,s.pitch);
    return true;
}
bool StretchBlt(HDC dc,int x,int y,int w,int h,HDC from,int sx,int sy,int sw,int sh,DWORD op){
    if(w==sw && h==sh)return BitBlt(dc,x,y,w,h,from,sx,sy,op);
    if(!dc->target || !from || !from->target)return false;
    auto o=dc->origin(),q=from->origin();
    auto& s=*from->target;
    const LONG fx=sx+q.x,fy=sy+q.y;
    if(fx<0 || fy<0 || fx+sw>s.w || fy+sh>s.h)return false;
    scaleIn(dc,{x+o.x,y+o.y,x+o.x+w,y+o.y+h},s.px+size_t(fy)*s.pitch+fx,s.pitch,sw,sh);
    return true;
}
int StretchDIBits(HDC dc,int x,int y,int w,int h,int sx,int sy,int sw,int sh,const void* bits,const BITMAPINFO* info,UINT,DWORD){
    auto& b=info->bmiHeader;
    if(!dc->target || b.biBitCount!=32 || b.biHeight>=0)return 0;
    const int pitch=int(b.biWidth),rows=int(-b.biHeight);
    if(sx<0 || sy<0 || sx+sw>pitch || sy+sh>rows)return 0;
    auto src=static_cast<const uint32_t*>(bits)+size_t(sy)*pitch+sx;
    auto o=dc->origin();
    RECT r{x+o.x,y+o.y,x+o.x+w,y+o.y+h};
    if(w==sw && h==sh)copyIn(dc,r,src,pitch);else scaleIn(dc,r,src,pitch,sw,sh);
    return rows;
}
int SetDIBitsToDevice(HDC dc,int x,int y,DWORD w,DWORD h,int sx,int sy,UINT,UINT,const void* bits,const BITMAPINFO* info,UINT use){
    return StretchDIBits(dc,x,y,int(w),int(h),sx,sy,int(w),int(h),bits,info,use,SRCCOPY);
}
static int transfer(HBITMAP bitmap,UINT start,UINT lines,void* bits,const BITMAPINFO* info,bool in){
    auto& b=info->bmiHeader;auto& c=bitmap->canvas;
    if(b.biBitCount!=32)return 0;
    const int w=int(std::min<LONG>(b.biWidth,c.w)),pitch=int(b.biWidth);
    int done=0;
    for(UINT i=0;i<lines && int(start+i)<c.h;++i,++done){
        // A positive height means the last row comes first.
        const int row=b.biHeight<0?int(start+i):c.h-1-int(start+i);
        auto mine=c.px+size_t(row)*c.pitch,theirs=static_cast<uint32_t*>(bits)+size_t(i)*pitch;
        if(in)memcpy(mine,theirs,size_t(w)*4);else memcpy(theirs,mine,size_t(w)*4);
    }
    return done;
}
int GetDIBits(HDC,HBITMAP b,UINT start,UINT lines,void* bits,BITMAPINFO* info,UINT){return transfer(b,start,lines,bits,info,false);}
int SetDIBits(HDC,HBITMAP b,UINT start,UINT lines,const void* bits,const BITMAPINFO* info,UINT){return transfer(b,start,lines,const_cast<void*>(bits),info,true);}
bool DrawIconEx(HDC dc,int x,int y,HICON icon,int w,int h,UINT,HBRUSH,UINT){
    @autoreleasepool {
        auto o=dc->origin();
        RECT r{x+o.x,y+o.y,x+o.x+w,y+o.y+h};
        auto cg=open(dc,&r);
        if(!cg || !icon){if(cg)CGContextRestoreGState(cg);return false;}
        NSImage* image=(__bridge NSImage*)icon->image?:NSApp.applicationIconImage;
        NSRect box=NSMakeRect(0,0,w,h);
        if(auto art=[image CGImageForProposedRect:&box context:nil hints:nil]){
            CGContextSetInterpolationQuality(cg,kCGInterpolationHigh);
            CGContextTranslateCTM(cg,r.left,r.bottom);CGContextScaleCTM(cg,1,-1);
            CGContextDrawImage(cg,CGRectMake(0,0,w,h),art);
        }
        CGContextRestoreGState(cg);
        touched(dc,&r);
        return true;
    }
}

// ---- Text ----
static void putLine(HDC dc,CGContextRef cg,const Line& line,double x,double baseline){
    CGContextSetTextMatrix(cg,CGAffineTransformMake(1,0,0,-1,0,0));
    CGContextSetTextPosition(cg,x,baseline);
    CTLineDraw(line.line,cg);
}
static void ink(CGContextRef cg,COLORREF c){CGContextSetRGBFillColor(cg,GetRValue(c)/255.,GetGValue(c)/255.,GetBValue(c)/255.,1);}
bool GetTextExtentPoint32W(HDC dc,LPCWSTR s,int n,SIZE* out){
    auto& f=*dc->s.font->face;
    out->cx=n>0?LONG(std::ceil(line(f,s,size_t(n),float(dc->s.extra)).width-.05)):0;
    out->cy=LONG(f.up+f.down);
    return true;
}
bool GetTextExtentExPointW(HDC dc,LPCWSTR s,int n,int width,int* fit,int* dx,SIZE* out){
    if(out)GetTextExtentPoint32W(dc,s,n,out);
    if(!fit && !dx)return true;
    auto& l=line(*dc->s.font->face,s,size_t(std::max(0,n)),float(dc->s.extra));
    int count=0;
    CFIndex units=0;
    for(int i=0;i<n;++i){
        units+=s[i]>0xffff?2:1;
        const int x=int(std::ceil(l.line?CTLineGetOffsetForStringIndex(l.line,units,nullptr):0));
        if(dx)dx[i]=x;
        if(x<=width)count=i+1;
    }
    if(fit)*fit=count;
    return true;
}
bool GetTextMetricsW(HDC dc,TEXTMETRICW* out){
    auto& f=*dc->s.font->face;
    *out={};
    out->tmAscent=LONG(f.up);out->tmDescent=LONG(f.down);out->tmHeight=out->tmAscent+out->tmDescent;
    out->tmInternalLeading=out->tmHeight-LONG(f.size);
    out->tmAveCharWidth=LONG(std::lround(line(f,L"x",1).width));out->tmMaxCharWidth=LONG(std::lround(line(f,L"W",1).width));
    out->tmWeight=dc->s.font->log.lfWeight;
    return true;
}
int DrawTextW(HDC dc,LPCWSTR s,int n,RECT* area,UINT flags){
    if(!s || !area)return 0;
    std::wstring text(s,n<0?wcslen(s):size_t(n));
    if(!(flags&DT_NOPREFIX)){
        // One & marks the next letter as a shortcut. Two are a real one.
        std::wstring plain;
        for(size_t i=0;i<text.size();++i){if(text[i]==L'&' && ++i>=text.size())break;plain+=text[i];}
        text=std::move(plain);
    }
    auto& f=*dc->s.font->face;
    const LONG step=LONG(f.up+f.down),width=area->right-area->left;
    const float extra=float(dc->s.extra);
    struct Row {size_t from,to;};
    std::vector<Row> rows;
    if(flags&DT_SINGLELINE){
        for(auto& c:text)if(c==L'\r' || c==L'\n')c=L' ';
        rows.push_back({0,text.size()});
    }else{
        size_t at=0;
        for(;;){
            size_t end=text.find(L'\n',at);
            const bool last=end==std::wstring::npos;
            if(last)end=text.size();
            size_t stop=end;
            if(stop>at && text[stop-1]==L'\r')--stop;
            if((flags&DT_WORDBREAK) && stop>at)for(auto [a,b]:wrap(f,text.data()+at,stop-at,width))rows.push_back({at+a,at+b});
            else rows.push_back({at,stop});
            if(last)break;
            at=end+1;
        }
    }
    const LONG height=step*LONG(rows.size());
    if(flags&DT_CALCRECT){
        double widest=0;
        for(auto r:rows)widest=std::max(widest,line(f,text.data()+r.from,r.to-r.from,extra).width);
        area->right=area->left+LONG(std::ceil(widest-.05));area->bottom=area->top+height;
        return int(height);
    }
    if(!dc->target)return int(height);
    LONG y=area->top;
    if(flags&DT_SINGLELINE){
        if(flags&DT_VCENTER)y=area->top+(area->bottom-area->top-step)/2;
        else if(flags&DT_BOTTOM)y=area->bottom-step;
    }
    auto o=dc->origin();
    RECT box=*area;OffsetRect(&box,o.x,o.y);
    auto cg=open(dc,nullptr);
    if(!cg)return int(height);
    if(!(flags&DT_NOCLIP))CGContextClipToRect(cg,CGRectMake(box.left,box.top,box.right-box.left,box.bottom-box.top));
    if(f.icons){
        for(auto c:text){drawIcon(cg,f,c,CGRectMake(box.left,box.top,box.right-box.left,box.bottom-box.top),dc->s.text);break;}
    }else{
        ink(cg,dc->s.text);
        // Wrapped text that runs out of room says so on its last whole line, as Windows does.
        const size_t fits=(flags&DT_END_ELLIPSIS) && (flags&DT_WORDBREAK) && !(flags&(DT_SINGLELINE|DT_NOCLIP)) && step>0?
            size_t(std::max<LONG>(0,area->bottom-area->top)/step):0;
        const size_t shown=fits && rows.size()>fits?fits:rows.size();
        for(size_t i=0;i<shown;++i,y+=step){
            if(y>=area->bottom && !(flags&DT_NOCLIP))break;
            const auto r=rows[i];
            if(r.to<=r.from)continue;
            const Line* l=&line(f,text.data()+r.from,r.to-r.from,extra);
            if((flags&DT_END_ELLIPSIS) && l->width>width+.5)l=&cut(f,text.data()+r.from,r.to-r.from,width,extra);
            if(i+1==shown && shown<rows.size()){
                const std::wstring more=text.substr(r.from,r.to-r.from)+L'\u2026';
                l=&line(f,more.data(),more.size(),extra);
                if(l->width>width+.5)l=&cut(f,more.data(),more.size(),width,extra);
            }
            double x=box.left;
            if(flags&DT_RIGHT)x=box.right-l->width;
            else if(flags&DT_CENTER)x=box.left+std::floor((width-l->width)*.5);
            putLine(dc,cg,*l,x,y+o.y+f.up);
        }
    }
    CGContextRestoreGState(cg);
    touched(dc,(flags&DT_NOCLIP)?nullptr:&box);
    return int(height);
}
bool ExtTextOutW(HDC dc,int x,int y,UINT flags,const RECT* area,LPCWSTR s,UINT n,const int*){
    if(!dc->target)return false;
    auto o=dc->origin();
    if(area && (flags&ETO_OPAQUE)){RECT r=*area;OffsetRect(&r,o.x,o.y);paintRect(dc,r,pixel(dc->s.back));}
    auto cg=open(dc,nullptr);
    if(!cg)return true;
    if(area && (flags&ETO_CLIPPED))CGContextClipToRect(cg,CGRectMake(area->left+o.x,area->top+o.y,area->right-area->left,area->bottom-area->top));
    auto& f=*dc->s.font->face;
    if(s && n){ink(cg,dc->s.text);putLine(dc,cg,line(f,s,n,float(dc->s.extra)),x+o.x,y+o.y+f.up);}
    CGContextRestoreGState(cg);
    touched(dc);
    return true;
}
