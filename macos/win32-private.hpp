#pragma once
// Shared between the drawing half and the window half of the Mac layer.
#include "macos-platform.hpp"
#include <CoreGraphics/CoreGraphics.h>
#include <CoreText/CoreText.h>
#include <atomic>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace mac {
using Rects=std::vector<RECT>;
RECT bounds(const Rects&);
void clipTo(Rects&,const RECT&);
void clipTo(Rects&,const Rects&);
void subtract(Rects&,const RECT&);
void add(Rects&,const RECT&);

// A picture in memory: 32 bits a pixel, blue first, top row first.
struct Canvas {
    uint32_t* px=nullptr;
    int pitch=0,w=0,h=0;
    std::vector<uint32_t> own;
    CGContextRef cg=nullptr;
    Canvas()=default;
    Canvas(const Canvas&)=delete;
    Canvas& operator=(const Canvas&)=delete;
    ~Canvas(){release();}
    void release(){if(cg)CGContextRelease(cg);cg=nullptr;}
    void size(int width,int height){
        release();
        w=std::max(0,width);h=std::max(0,height);pitch=std::max(1,w);
        own.assign(size_t(pitch)*std::max(1,h),0xff000000u);px=own.data();
    }
    CGContextRef context(); // y grows downward
};

// Typefaces, with the line metrics of the Windows face they stand in for.
struct Face {
    CTFontRef font=nullptr;
    float size=0,up=0,down=0;
    bool icons=false;
    unsigned id=0;
    ~Face(){if(font)CFRelease(font);}
};
using FaceRef=std::shared_ptr<const Face>;
FaceRef face(const std::wstring& name,float size,int weight,bool italic);
struct Line {CTLineRef line=nullptr;double width=0;};
// Laid out once per drawing thread and kept while it is in use.
const Line& line(const Face&,const wchar_t*,size_t n,float tracking=0);
const Line& cut(const Face&,const wchar_t*,size_t n,double width,float tracking=0); // with an ellipsis
std::vector<std::pair<size_t,size_t>> wrap(const Face&,const wchar_t*,size_t n,double width);
void drawIcon(CGContextRef,const Face&,wchar_t,CGRect,COLORREF);
}

struct GdiObject {
    enum Kind {Bitmap=1,Font,Brush,Pen,Region};
    int kind;
    bool stock=false;
    std::atomic<int> refs{1};
    explicit GdiObject(int k):kind(k){}
};
struct HBITMAP__:GdiObject {mac::Canvas canvas;HBITMAP__():GdiObject(Bitmap){}};
struct HFONT__:GdiObject {mac::FaceRef face;LOGFONTW log{};HFONT__():GdiObject(Font){}};
struct HBRUSH__:GdiObject {COLORREF color=0;bool none=false,dc=false;HBRUSH__():GdiObject(Brush){}};
struct HPEN__:GdiObject {COLORREF color=0;int width=1;bool none=false,dc=false;HPEN__():GdiObject(Pen){}};
struct HRGN__:GdiObject {mac::Rects rects;HRGN__():GdiObject(Region){}};
struct HICON__ {int id=0;bool cursor=false;void* image=nullptr;};

struct HDC__ {
    struct State {
        HFONT font=nullptr;HBRUSH brush=nullptr;HPEN pen=nullptr;
        COLORREF text=0,back=0xffffff,dcBrush=0xffffff,dcPen=0;
        int backMode=OPAQUE,extra=0,stretch=COLORONCOLOR;
        POINT view{},pos{};
        std::optional<mac::Rects> user; // in picture coordinates
    };
    mac::Canvas* target=nullptr;
    HBITMAP bitmap=nullptr;
    HWND window=nullptr;
    bool painting=false;
    POINT base{};
    mac::Rects same;   // while painting: parts that came out exactly as they were
    mac::Rects system; // what may be drawn on at all, in picture coordinates
    State s;
    std::vector<State> saves;
    mac::Rects clip;bool stale=true;
    const mac::Rects& clips();
    POINT origin() const{return {base.x+s.view.x,base.y+s.view.y};}
};
namespace mac {
void retain(HGDIOBJ);
void letGo(HGDIOBJ);
HDC makeDC(Canvas*,HWND,POINT base,Rects system,bool painting);
void freeDC(HDC);
void markDirty(HWND,const RECT&); // win32-user.mm: this part of the window needs showing
}
