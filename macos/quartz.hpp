#pragma once
#include "macos-platform.hpp"
#include "win32-private.hpp"
#include <CoreGraphics/CoreGraphics.h>
#include <CoreText/CoreText.h>
#include <map>
#include <optional>

// Only the operations used by the shared painters live here. Coordinates are
// top-left, y down. The renderer already produces premultiplied BGRA pixels.
constexpr int PixelFormat32bppPARGB=1,PixelFormat32bppRGB=2;
namespace Gdiplus {
using REAL=float;
using INT=int;
using ARGB=uint32_t;
enum {Ok,UnitPixel,CoordinateSpaceDevice,CoordinateSpaceWorld,CombineModeIntersect,
      DashStyleDash,DashStyleDot,LineJoinMiter,
      LineJoinRound,DashCapRound,FillModeAlternate,FillModeWinding,
      TextRenderingHintAntiAlias,TextRenderingHintAntiAliasGridFit,
      SmoothingModeAntiAlias,SmoothingModeAntiAlias8x8,SmoothingModeHighQuality,SmoothingModeNone,CompositingModeSourceCopy,CompositingModeSourceOver,
      InterpolationModeHighQualityBilinear,InterpolationModeHighQualityBicubic,
      InterpolationModeBilinear,PixelOffsetModeHalf,WrapModeTileFlipXY,FlushIntentionSync,
      StringTrimmingEllipsisCharacter,StringTrimmingEllipsisWord,StringTrimmingCharacter,StringTrimmingNone};
enum LineCap {LineCapFlat,LineCapRound,LineCapSquare};
enum Status {StatusOk};
enum {FontStyleRegular,FontStyleBold,FontStyleItalic,FontStyleBoldItalic};
enum {StringFormatFlagsLineLimit=8,StringFormatFlagsNoWrap=1,StringFormatFlagsNoClip=2,StringFormatFlagsMeasureTrailingSpaces=4};
enum StringAlignment {StringAlignmentNear,StringAlignmentCenter,StringAlignmentFar};
struct PointF {
    float X,Y;
    PointF(float x=0,float y=0):X(x),Y(y){}
    operator CGPoint() const{return CGPointMake(X,Y);}
};
struct RectF {
    float X,Y,Width,Height;
    RectF(float x=0,float y=0,float w=0,float h=0):X(x),Y(y),Width(w),Height(h){}
    operator CGRect()const{return CGRectMake(X,Y,Width,Height);}
    float GetRight()const{return X+Width;}
    float GetBottom()const{return Y+Height;}
    void Inflate(float x,float y){X-=x;Y-=y;Width+=2*x;Height+=2*y;}
    void Offset(float x,float y){X+=x;Y+=y;}
    bool IntersectsWith(RectF other)const{return CGRectIntersectsRect(*this,other);}
};
struct Rect {
    int X,Y,Width,Height;
    Rect(int x=0,int y=0,int w=0,int h=0):X(x),Y(y),Width(w),Height(h){}
    operator RectF()const{return RectF(float(X),float(Y),float(Width),float(Height));}
};
struct GdiplusStartupInput {};
inline int GdiplusStartup(ULONG_PTR* token,const GdiplusStartupInput*,void*){*token=1;return Ok;}
inline void GdiplusShutdown(ULONG_PTR){}
enum HatchStyle {HatchStyleWideUpwardDiagonal};
struct Color {
    static constexpr unsigned Black=0xff000000,White=0xffffffff;
    uint32_t argb;
    constexpr Color(unsigned c=Black):argb(c){}
    constexpr Color(BYTE a,BYTE r,BYTE g,BYTE b):argb(uint32_t(a)<<24|r<<16|g<<8|b){}
    constexpr Color(BYTE r,BYTE g,BYTE b):Color(255,r,g,b){}
    BYTE GetA()const{return argb>>24;}
    BYTE GetR()const{return argb>>16;}
    BYTE GetG()const{return argb>>8;}
    BYTE GetB()const{return argb;}
    unsigned GetValue()const{return argb;}
    void fill(CGContextRef c)const{
        CGContextSetRGBFillColor(c,GetR()/255.,GetG()/255.,GetB()/255.,GetA()/255.);
    }
};
struct LinearGradientBrush;
struct Pen {
    Color color;
    float width;
    const LinearGradientBrush* shade=nullptr;
    int dash=0,join=0,cap=0;
    Pen(Color c,float w=1):color(c),width(w){}
    Pen(const LinearGradientBrush* b,float w=1):width(w),shade(b){}
    void SetDashStyle(int d){dash=d;}
    void SetLineJoin(int j){join=j;}
    void SetLineCap(int a,int,int){cap=a;}
    void SetStartCap(int a){cap=a;}
    void SetEndCap(int a){cap=a;}
    void SetColor(Color ink){color=ink;}
    void SetWidth(float w){width=w;}
    void apply(CGContextRef c)const{
        CGContextSetRGBStrokeColor(c,color.GetR()/255.,color.GetG()/255.,color.GetB()/255.,color.GetA()/255.);
        CGContextSetLineWidth(c,width);
        CGContextSetLineJoin(c,join==LineJoinRound?kCGLineJoinRound:kCGLineJoinMiter);
        CGContextSetLineCap(c,cap==LineCapRound?kCGLineCapRound:cap==LineCapSquare?kCGLineCapSquare:kCGLineCapButt);
        CGFloat d[]={dash==DashStyleDot?width:width*3.,width};
        CGContextSetLineDash(c,0,d,dash?2:0);
    }
};
struct Brush {
    Color color;
    explicit Brush(Color ink):color(ink){}
    virtual ~Brush()=default;
    virtual void paint(CGContextRef c,bool even=false)const{
        color.fill(c);
        if(even)CGContextEOFillPath(c);else CGContextFillPath(c);
    }
};
using SolidBrush=Brush;
struct LinearGradientBrush:Brush {
    PointF a,b;
    std::vector<CGFloat> components,stops;
    LinearGradientBrush(PointF start,PointF end,Color first,Color last):Brush(first),a(start),b(end){
        Color values[]{first,last};
        float pos[]{0,1};
        SetInterpolationColors(values,pos,2);
    }
    void SetWrapMode(int){} // The end colors carry on past both ends.
    void SetInterpolationColors(const Color* values,const float* pos,int count){
        stops.assign(pos,pos+count);
        components.clear();
        for(int i=0;i<count;++i){
            auto ink=values[i];
            components.insert(components.end(),{ink.GetR()/255.,ink.GetG()/255.,ink.GetB()/255.,ink.GetA()/255.});
        }
    }
    void paint(CGContextRef c,bool even=false)const override{
        CGContextSaveGState(c);
        if(even)CGContextEOClip(c);else CGContextClip(c);
        auto rgb=CGColorSpaceCreateDeviceRGB();
        auto ramp=CGGradientCreateWithColorComponents(rgb,components.data(),stops.data(),stops.size());
        CGContextDrawLinearGradient(c,ramp,a,b,kCGGradientDrawsBeforeStartLocation|kCGGradientDrawsAfterEndLocation);
        CGGradientRelease(ramp);
        CGColorSpaceRelease(rgb);
        CGContextRestoreGState(c);
    }
};
struct HatchBrush:Brush {
    HatchBrush(HatchStyle,Color ink,Color=Color(0,0,0,0)):Brush(ink){}
    // Wide diagonal stripes, eight pixels apart, always lined up with the screen.
    void paint(CGContextRef c,bool even=false)const override{
        CGContextSaveGState(c);
        if(even)CGContextEOClip(c);else CGContextClip(c);
        CGContextConcatCTM(c,CGAffineTransformInvert(CGContextGetCTM(c)));
        const auto r=CGContextGetClipBoundingBox(c);
        CGContextSetRGBStrokeColor(c,color.GetR()/255.,color.GetG()/255.,color.GetB()/255.,color.GetA()/255.);
        CGContextSetLineWidth(c,2.8);CGContextSetLineCap(c,kCGLineCapButt);CGContextSetLineDash(c,0,nullptr,0);
        const double h=r.size.height;
        for(double x=std::floor((r.origin.x-r.origin.y-h)/8)*8;x<r.origin.x+r.size.width-r.origin.y;x+=8){
            CGContextMoveToPoint(c,x+r.origin.y,r.origin.y);CGContextAddLineToPoint(c,x+r.origin.y+h,r.origin.y+h);
        }
        CGContextStrokePath(c);
        CGContextRestoreGState(c);
    }
};
struct Matrix {
    CGAffineTransform t=CGAffineTransformIdentity;
    int GetElements(float* m)const{m[0]=float(t.a);m[1]=float(t.b);m[2]=float(t.c);m[3]=float(t.d);m[4]=float(t.tx);m[5]=float(t.ty);return Ok;}
};
struct StringFormat {
    int horizontal=0,vertical=0,flags=0,trimming=StringTrimmingCharacter;
    static const StringFormat* GenericTypographic(){static StringFormat fmt;return &fmt;}
    StringFormat()=default;
    StringFormat(const StringFormat* f):StringFormat(*f){}
    void SetAlignment(int a){horizontal=a;}
    void SetLineAlignment(int a){vertical=a;}
    void SetFormatFlags(int value){flags=value;}
    void SetTrimming(int value){trimming=value;}
    int GetFormatFlags()const{return flags;}
};
struct FontFamily {
    std::wstring name;
    FontFamily(const wchar_t* n):name(n){}
    int GetLastStatus()const{return Ok;}
    bool IsStyleAvailable(int)const{return true;}
    int GetEmHeight(int)const;
    int GetCellAscent(int)const;
    int GetCellDescent(int)const;
    int GetLineSpacing(int)const;
};
class Graphics;
struct Font {
    mac::FaceRef face;
    Font(const wchar_t* name,float size,int style=FontStyleRegular,int unit=UnitPixel);
    Font(const FontFamily* family,float size,int style=FontStyleRegular,int unit=UnitPixel);
    Font(HDC,HFONT);
    int GetLastStatus()const{return Ok;}
    float GetSize()const;
    float GetHeight(const Graphics*)const;
};
struct GraphicsPath {
    CGMutablePathRef path=CGPathCreateMutable();
    bool start=true;
    int mode;
    GraphicsPath(int fill=FillModeAlternate):mode(fill){}
    GraphicsPath(const GraphicsPath&)=delete;
    ~GraphicsPath(){CGPathRelease(path);}
    int GetPointCount()const{return !CGPathIsEmpty(path);}
    void SetFillMode(int m){mode=m;}
    void StartFigure(){start=true;}
    void CloseFigure(){CGPathCloseSubpath(path);start=true;}
    void Reset(){CGPathRelease(path);path=CGPathCreateMutable();start=true;}
    void connect(PointF p){
        if(start)CGPathMoveToPoint(path,nullptr,p.X,p.Y);
        else if(!CGPointEqualToPoint(CGPathGetCurrentPoint(path),p))CGPathAddLineToPoint(path,nullptr,p.X,p.Y);
        start=false;
    }
    void AddLine(float x,float y,float a,float b){AddLine(PointF(x,y),PointF(a,b));}
    void AddLine(PointF a,PointF b){connect(a);CGPathAddLineToPoint(path,nullptr,b.X,b.Y);}
    void AddLines(const PointF* p,int n){for(int i=1;i<n;++i)AddLine(p[i-1],p[i]);}
    void AddPolygon(const PointF* p,int n){StartFigure();AddLines(p,n);CloseFigure();}
    void AddRectangle(RectF r){CGPathAddRect(path,nullptr,r);start=true;}
    void AddEllipse(RectF r){CGPathAddEllipseInRect(path,nullptr,r);start=true;}
    void AddEllipse(float x,float y,float w,float h){AddEllipse({x,y,w,h});}
    void AddArc(float x,float y,float w,float h,float from,float arc){
        if(w<=0||h<=0)return;
        auto t=CGAffineTransformMake(w/2,0,0,h/2,x+w/2,y+h/2);
        double a=from*M_PI/180;
        connect({float(t.tx+t.a*cos(a)),float(t.ty+t.d*sin(a))});
        CGPathAddRelativeArc(path,&t,0,0,1,a,arc*M_PI/180);
    }
    void AddBezier(float x,float y,float a,float b,float c,float d,float e,float f){
        connect({x,y});CGPathAddCurveToPoint(path,nullptr,a,b,c,d,e,f);
    }
    void AddCurve(const PointF* p,int n,float tension=.5f){
        if(n<2)return;
        connect(p[0]);
        const float k=tension/3;
        auto slope=[&](int i){
            const auto& a=p[std::max(0,i-1)];const auto& b=p[std::min(n-1,i+1)];
            return PointF((b.X-a.X)*k,(b.Y-a.Y)*k);
        };
        for(int i=0;i+1<n;++i){
            const auto u=slope(i),v=slope(i+1);
            CGPathAddCurveToPoint(path,nullptr,p[i].X+u.X,p[i].Y+u.Y,p[i+1].X-v.X,p[i+1].Y-v.Y,p[i+1].X,p[i+1].Y);
        }
    }
    int AddString(const wchar_t*,int,const FontFamily*,int,float,PointF,const StringFormat*);
    int GetBounds(RectF* out)const{
        auto r=CGPathGetPathBoundingBox(path);
        if(CGRectIsNull(r))r=CGRectZero; // An empty path has no size.
        *out=RectF(r.origin.x,r.origin.y,r.size.width,r.size.height);
        return Ok;
    }
};
// Light that fades from the middle to the edge of a path.
struct PathGradientBrush:Brush {
    CGRect box;
    Color rim{0u};
    PathGradientBrush(const GraphicsPath* p):Brush(Color()),box(CGPathGetPathBoundingBox(p->path)){}
    void SetCenterColor(Color c){color=c;}
    int SetSurroundColors(const Color* c,int*){rim=c[0];return Ok;}
    void paint(CGContextRef c,bool even=false)const override{
        if(CGRectIsEmpty(box) || CGRectIsNull(box)){CGContextBeginPath(c);return;}
        CGContextSaveGState(c);
        if(even)CGContextEOClip(c);else CGContextClip(c);
        CGContextTranslateCTM(c,CGRectGetMidX(box),CGRectGetMidY(box));
        CGContextScaleCTM(c,box.size.width*.5,box.size.height*.5);
        auto rgb=CGColorSpaceCreateDeviceRGB();
        const CGFloat ink[]{color.GetR()/255.,color.GetG()/255.,color.GetB()/255.,color.GetA()/255.,rim.GetR()/255.,rim.GetG()/255.,rim.GetB()/255.,rim.GetA()/255.};
        auto ramp=CGGradientCreateWithColorComponents(rgb,ink,nullptr,2);
        CGContextDrawRadialGradient(c,ramp,CGPointZero,0,CGPointZero,1,0);
        CGGradientRelease(ramp);CGColorSpaceRelease(rgb);
        CGContextRestoreGState(c);
    }
};
struct ImageAttributes {void SetWrapMode(int){}};
struct Bitmap {
    int w,h,stride,format;
    BYTE* data;
    std::vector<BYTE> own; // Only when no memory was handed in.
    explicit Bitmap(int width,int height,int=0):
        w(width),h(height),stride(width*4),format(PixelFormat32bppPARGB),own(size_t(stride)*h){data=own.data();}
    Bitmap(const Bitmap&)=delete;
    const uint32_t* pixels()const{return reinterpret_cast<const uint32_t*>(data);}
    Bitmap(int width,int height,int pitch,int type,BYTE* bytes):
        w(width),h(height),stride(pitch),format(type),data(bytes){}
    CGContextRef context()const{
        if(!data||w<=0||h<=0)return nullptr;
        auto rgb=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
        auto alpha=format==PixelFormat32bppRGB?kCGImageAlphaNoneSkipFirst:kCGImageAlphaPremultipliedFirst;
        auto c=CGBitmapContextCreate(data,w,h,8,stride,rgb,kCGBitmapByteOrder32Little|uint32_t(alpha));
        CGColorSpaceRelease(rgb);
        return c;
    }
};
class Graphics {
    CGContextRef c;
    int height;
    HDC dc=nullptr;
    void stroke(const Pen* p){
        p->apply(c);
        if(p->shade){CGContextReplacePathWithStrokedPath(c);p->shade->paint(c);}
        else CGContextStrokePath(c);
    }
    void lines(const PointF* points,int n){
        if(n<1)return;
        CGContextMoveToPoint(c,points[0].X,points[0].Y);
        for(int i=1;i<n;++i)CGContextAddLineToPoint(c,points[i].X,points[i].Y);
    }
public:
    explicit Graphics(Bitmap* b):c(b->context()),height(b->h){
        if(c){CGContextTranslateCTM(c,0,height);CGContextScaleCTM(c,1,-1);}
    }
    // Draws on a window or bitmap, inside whatever part of it may be drawn on.
    explicit Graphics(HDC target):c(nullptr),height(0),dc(target){
        auto v=mac::canvas(target);
        height=v.height;
        if(!v.pixels || v.width<=0 || v.height<=0)return;
        auto rgb=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
        c=CGBitmapContextCreate(v.pixels,v.width,v.height,8,size_t(v.pitch)*4,rgb,kCGBitmapByteOrder32Little|uint32_t(kCGImageAlphaNoneSkipFirst));
        CGColorSpaceRelease(rgb);
        if(!c)return;
        CGContextTranslateCTM(c,0,height);CGContextScaleCTM(c,1,-1);
        std::vector<CGRect> area;
        for(int i=0;i<v.clips;++i){auto& r=v.clip[i];area.push_back(CGRectMake(r.left,r.top,r.right-r.left,r.bottom-r.top));}
        if(area.empty())CGContextClipToRect(c,CGRectZero);else CGContextClipToRects(c,area.data(),area.size());
        CGContextTranslateCTM(c,v.origin.x,v.origin.y);
    }
    Graphics(const Graphics&)=delete;
    ~Graphics(){
        if(c)CGContextRelease(c);
        if(dc)mac::touched(dc);
    }
    int GetLastStatus()const{return c?Ok:1;}
    int Save(){CGContextSaveGState(c);return 0;}
    void Restore(int){CGContextRestoreGState(c);}
    void TranslateTransform(float x,float y){CGContextTranslateCTM(c,x,y);}
    void ScaleTransform(float x,float y){CGContextScaleCTM(c,x,y);}
    void RotateTransform(float degrees){CGContextRotateCTM(c,degrees*M_PI/180);}
    int TransformPoints(int,int,PointF* p,int n){
        auto ctm=CGContextGetCTM(c); // Counts upward. Give the usual top-down numbers.
        for(int i=0;i<n;++i){
            auto q=CGPointApplyAffineTransform(p[i],ctm);
            p[i]=PointF(q.x,height-q.y);
        }
        return Ok;
    }
    void SetClip(RectF r,int=0){CGContextClipToRect(c,r);}
    void SetClip(const GraphicsPath* p,int=0){
        CGContextAddPath(c,p->path);
        if(p->mode==FillModeAlternate)CGContextEOClip(c);else CGContextClip(c);
    }
    void ExcludeClip(RectF r){
        CGContextAddRect(c,CGContextGetClipBoundingBox(c));CGContextAddRect(c,r);CGContextEOClip(c);
    }
    int GetClipBounds(RectF* out)const{
        auto r=CGContextGetClipBoundingBox(c);
        if(CGRectIsNull(r))r=CGRectZero;
        *out=RectF(r.origin.x,r.origin.y,r.size.width,r.size.height);return Ok;
    }
    int GetTransform(Matrix* m)const{
        // The context counts upward. Give the usual top-down numbers.
        m->t=CGAffineTransformConcat(CGContextGetCTM(c),CGAffineTransformMake(1,0,0,-1,0,height));return Ok;
    }
    void DrawCurve(const Pen* p,const PointF* pts,int n,float tension=.5f){GraphicsPath path;path.AddCurve(pts,n,tension);DrawPath(p,&path);}
    void Clear(Color ink){
        if(!c)return;
        Save();CGContextSetBlendMode(c,kCGBlendModeCopy);ink.fill(c);
        CGContextFillRect(c,CGContextGetClipBoundingBox(c));Restore(0);
    }
    void Flush(int=0){CGContextFlush(c);}
    void SetPageUnit(int){} // All coordinates are already in pixels.
    void SetPixelOffsetMode(int){}
    void SetTextRenderingHint(int){CGContextSetShouldSmoothFonts(c,false);}
    void SetSmoothingMode(int mode){CGContextSetShouldAntialias(c,mode!=SmoothingModeNone);}
    void SetInterpolationMode(int mode){CGContextSetInterpolationQuality(c,mode==InterpolationModeBilinear?kCGInterpolationLow:kCGInterpolationHigh);}
    void SetCompositingMode(int mode){CGContextSetBlendMode(c,mode==CompositingModeSourceCopy?kCGBlendModeCopy:kCGBlendModeNormal);}
    // Quartz slows down steeply with the number of lines it strokes at once,
    // so a long coastline goes in pieces, split where one line ends.
    void DrawPath(const Pen* p,const GraphicsPath* path){
        if(p->shade){CGContextAddPath(c,path->path);stroke(p);return;}
        __block int points=0;
        p->apply(c);
        CGContextRef to=c;
        CGPathApplyWithBlock(path->path,^(const CGPathElement* e){
            const CGPoint* q=e->points;
            switch(e->type){
            case kCGPathElementMoveToPoint:
                if(points>=300){CGContextStrokePath(to);points=0;}
                CGContextMoveToPoint(to,q[0].x,q[0].y);break;
            case kCGPathElementAddLineToPoint:CGContextAddLineToPoint(to,q[0].x,q[0].y);break;
            case kCGPathElementAddQuadCurveToPoint:CGContextAddQuadCurveToPoint(to,q[0].x,q[0].y,q[1].x,q[1].y);break;
            case kCGPathElementAddCurveToPoint:CGContextAddCurveToPoint(to,q[0].x,q[0].y,q[1].x,q[1].y,q[2].x,q[2].y);break;
            case kCGPathElementCloseSubpath:CGContextClosePath(to);break;
            }
            ++points;
        });
        CGContextStrokePath(c);
    }
    void FillPath(const Brush* b,const GraphicsPath* path){CGContextAddPath(c,path->path);b->paint(c,path->mode==FillModeAlternate);}
    void DrawRectangle(const Pen* p,RectF r){CGContextAddRect(c,r);stroke(p);}
    void DrawRectangle(const Pen* p,float x,float y,float w,float h){DrawRectangle(p,{x,y,w,h});}
    void FillRectangle(const Brush* b,RectF r){CGContextAddRect(c,r);b->paint(c);}
    void FillRectangle(const Brush* b,float x,float y,float w,float h){FillRectangle(b,{x,y,w,h});}
    void FillEllipse(const Brush* b,RectF r){CGContextAddEllipseInRect(c,r);b->paint(c);}
    void FillEllipse(const Brush* b,float x,float y,float w,float h){FillEllipse(b,{x,y,w,h});}
    void DrawEllipse(const Pen* p,RectF r){CGContextAddEllipseInRect(c,r);stroke(p);}
    void DrawEllipse(const Pen* p,float x,float y,float w,float h){DrawEllipse(p,{x,y,w,h});}
    void DrawLine(const Pen* p,float x,float y,float a,float b){
        CGContextMoveToPoint(c,x,y);CGContextAddLineToPoint(c,a,b);stroke(p);
    }
    void DrawLine(const Pen* p,PointF a,PointF b){DrawLine(p,a.X,a.Y,b.X,b.Y);}
    void DrawLines(const Pen* p,const PointF* pts,int n){lines(pts,n);stroke(p);}
    void DrawPolygon(const Pen* p,const PointF* pts,int n){lines(pts,n);CGContextClosePath(c);stroke(p);}
    void FillPolygon(const Brush* b,const PointF* pts,int n,int mode=FillModeAlternate){
        lines(pts,n);CGContextClosePath(c);b->paint(c,mode==FillModeAlternate);
    }
    void FillPie(const Brush* b,float x,float y,float w,float h,float a,float arc){
        GraphicsPath wedge;
        wedge.connect({x+w*.5f,y+h*.5f});
        wedge.AddArc(x,y,w,h,a,arc);wedge.CloseFigure();
        FillPath(b,&wedge);
    }
    void DrawArc(const Pen* p,float x,float y,float w,float h,float a,float arc){
        GraphicsPath path;path.AddArc(x,y,w,h,a,arc);DrawPath(p,&path);
    }
    void DrawArc(const Pen* p,RectF r,float a,float arc){DrawArc(p,r.X,r.Y,r.Width,r.Height,a,arc);}
    void DrawBezier(const Pen* p,float x,float y,float a,float b,float d,float e,float f,float h){
        CGContextMoveToPoint(c,x,y);CGContextAddCurveToPoint(c,a,b,d,e,f,h);stroke(p);
    }
    void DrawImage(Bitmap* b,RectF dest,float x,float y,float w,float h,int,ImageAttributes* =nullptr){
        if(w<=0||h<=0||!c)return;
        auto src=b->context();
        if(!src)return;
        auto image=CGBitmapContextCreateImage(src);
        CGContextRelease(src);
        if(!image)return;
        // Clip the scaled source rather than rounding fractional crop coordinates.
        Save();SetClip(dest);
        TranslateTransform(dest.X,dest.Y);ScaleTransform(dest.Width/w,dest.Height/h);
        TranslateTransform(-x,b->h-y);ScaleTransform(1,-1);
        CGContextDrawImage(c,CGRectMake(0,0,b->w,b->h),image);
        Restore(0);CGImageRelease(image);
    }
    void DrawImage(Bitmap* b,RectF dest){DrawImage(b,dest,0,0,b->w,b->h,UnitPixel);}
    void DrawImage(Bitmap* b,float x,float y,float w,float h){DrawImage(b,RectF(x,y,w,h));}
    int MeasureString(const wchar_t*,int,const Font*,RectF,const StringFormat*,RectF*,int* fitted=nullptr,int* lines=nullptr);
    int MeasureString(const wchar_t*,int,const Font*,PointF,const StringFormat*,RectF*);
    void DrawString(const wchar_t*,int,const Font*,RectF,const StringFormat*,const Brush*);
    void DrawString(const wchar_t* s,int n,const Font* f,PointF p,const StringFormat* fmt,const Brush* b){
        DrawString(s,n,f,RectF(p.X,p.Y,0,0),fmt,b);
    }
};
}
