// Typefaces and laid-out text, for both kinds of Windows drawing calls.
#include "quartz.hpp"
#include "win32-private.hpp"
#import <Cocoa/Cocoa.h>
#include <map>
#include <mutex>
#include <unordered_map>

namespace mac {
// The Mac face for each Windows one. The line metrics are those of the Windows
// face, in parts of its size, so labels sit where the shared layouts put them.
struct Stand {const wchar_t* windows;const char* mac;float up,down,wide;};
static const Stand stands[]={
    {L"Segoe UI",nullptr,1.079f,.251f,1},
    {L"Segoe UI Variable Text",nullptr,1.079f,.251f,1},
    {L"Bahnschrift","DIN Alternate",.998f,.202f,1},
    {L"Bahnschrift SemiCondensed","DIN Alternate",.998f,.202f,.88f},
    {L"Consolas","Menlo",.920f,.251f,.9133f},
    {L"Lucida Console","Menlo",.789f,.211f,1},
    {L"Impact","Impact",1.009f,.210f,1},
    {L"Arial","Arial",.905f,.212f,1},
    {L"Arial Narrow","Arial Narrow",.936f,.212f,1},
    {L"Yu Gothic UI","Hiragino Sans",1.079f,.251f,1},
    {L"Yu Gothic","Hiragino Sans",.880f,.410f,1},
    {L"Malgun Gothic","Apple SD Gothic Neo",1.088f,.242f,1},
    {L"Microsoft YaHei UI","PingFang SC",1.058f,.262f,1},
};
static NSFontWeight heaviness(int w){
    return w>=700?NSFontWeightBold:w>=600?NSFontWeightSemibold:w>=500?NSFontWeightMedium:w<=300?NSFontWeightLight:NSFontWeightRegular;
}
static CTFontRef named(const char* family,float size,int weight,bool italic,float wide){
    @autoreleasepool {
        NSMutableDictionary* traits=[NSMutableDictionary dictionary];
        traits[NSFontWeightTrait]=@(heaviness(weight));
        if(italic)traits[NSFontSymbolicTrait]=@(NSFontDescriptorTraitItalic);
        auto want=[NSFontDescriptor fontDescriptorWithFontAttributes:@{NSFontFamilyAttribute:@(family),NSFontTraitsAttribute:traits}];
        auto m=CGAffineTransformMakeScale(wide,1);
        return CTFontCreateWithFontDescriptor((__bridge CTFontDescriptorRef)want,size,wide==1?nullptr:&m);
    }
}
FaceRef face(const std::wstring& name,float size,int weight,bool italic){
    static std::mutex gate;
    static std::map<std::tuple<std::wstring,float,int,bool>,FaceRef> faces;
    static unsigned serial=0;
    std::lock_guard<std::mutex> lock(gate);
    if(faces.size()>800)faces.clear(); // Whoever uses one keeps it.
    auto& slot=faces[{name,size,weight,italic}];
    if(slot)return slot;
    auto made=std::make_shared<Face>();
    made->size=size;made->id=++serial;
    made->icons=name.rfind(L"Segoe MDL2",0)==0 || name.rfind(L"Segoe Fluent",0)==0;
    const Stand* stand=nullptr;
    for(auto& s:stands)if(name==s.windows)stand=&s;
    @autoreleasepool {
        if(stand && stand->mac)made->font=named(stand->mac,size,weight,italic,stand->wide);
        else if(!stand && !made->icons){
            // A theme may name any face that is installed on this Mac.
            auto key=[NSString stringWithUTF8String:utf8(name).c_str()];
            if(NSFont* f=[NSFont fontWithName:key size:size])made->font=CTFontRef(CFBridgingRetain(f));
            else if([NSFontManager.sharedFontManager.availableFontFamilies containsObject:key])made->font=named(key.UTF8String,size,weight,italic,1);
        }
        if(!made->font){
            NSFont* f=[NSFont systemFontOfSize:size weight:heaviness(weight)];
            if(italic)f=[NSFont fontWithDescriptor:[f.fontDescriptor fontDescriptorWithSymbolicTraits:NSFontDescriptorTraitItalic] size:size]?:f;
            made->font=CTFontRef(CFBridgingRetain(f));
        }
    }
    const float up=stand?stand->up:made->icons?1:float(CTFontGetAscent(made->font)/size);
    const float down=stand?stand->down:made->icons?0:float((CTFontGetDescent(made->font)+CTFontGetLeading(made->font))/size);
    made->up=std::round(up*size);made->down=std::max(0.f,std::round((up+down)*size)-made->up);
    return slot=made;
}
static CFAttributedStringRef styled(const Face& f,const wchar_t* s,size_t n,float tracking){
    auto text=CFStringCreateWithBytes(nullptr,reinterpret_cast<const UInt8*>(s),CFIndex(n*sizeof(wchar_t)),kCFStringEncodingUTF32LE,false);
    if(!text)return nullptr;
    auto extra=CFNumberCreate(nullptr,kCFNumberFloatType,&tracking);
    const void* keys[]={kCTFontAttributeName,kCTForegroundColorFromContextAttributeName,kCTKernAttributeName};
    const void* values[]={f.font,kCFBooleanTrue,extra};
    auto attrs=CFDictionaryCreate(nullptr,keys,values,tracking!=0?3:2,&kCFTypeDictionaryKeyCallBacks,&kCFTypeDictionaryValueCallBacks);
    auto out=CFAttributedStringCreate(nullptr,text,attrs);
    CFRelease(attrs);CFRelease(extra);CFRelease(text);
    return out;
}
// Labels are drawn many times between changes, so each drawing thread keeps
// the lines it has laid out, up to a limit.
struct Lines {
    std::unordered_map<std::wstring,Line> known;
    std::unordered_map<std::wstring,std::vector<std::pair<size_t,size_t>>> wraps;
    ~Lines(){clear();}
    void clear(){for(auto& [k,l]:known)if(l.line)CFRelease(l.line);known.clear();}
    static Lines& mine(){static thread_local Lines lines;return lines;}
};
static std::wstring key(const Face& f,const wchar_t* s,size_t n,float a,float b){
    std::wstring k;k.reserve(n+3);
    k+=wchar_t(f.id);k+=wchar_t(int(a*64));k+=wchar_t(int(b*8));k.append(s,n);
    return k;
}
const Line& line(const Face& f,const wchar_t* s,size_t n,float tracking){
    auto& lines=Lines::mine();
    auto k=key(f,s,n,tracking,-1);
    if(auto it=lines.known.find(k);it!=lines.known.end())return it->second;
    if(lines.known.size()>3000)lines.clear();
    Line made;
    if(auto text=n?styled(f,s,n,tracking):nullptr){
        made.line=CTLineCreateWithAttributedString(text);CFRelease(text);
        made.width=CTLineGetTypographicBounds(made.line,nullptr,nullptr,nullptr);
    }else{
        // Callers can always draw what they get.
        auto none=styled(f,L"",0,0);made.line=CTLineCreateWithAttributedString(none);CFRelease(none);
    }
    return lines.known[k]=made;
}
const Line& cut(const Face& f,const wchar_t* s,size_t n,double width,float tracking){
    auto& lines=Lines::mine();
    auto k=key(f,s,n,tracking,float(std::max(0.,width)));
    if(auto it=lines.known.find(k);it!=lines.known.end())return it->second;
    auto whole=CTLineRef(CFRetain(line(f,s,n,tracking).line));
    auto dots=CTLineRef(CFRetain(line(f,L"…",1).line));
    Line made;
    made.line=CTLineCreateTruncatedLine(whole,std::max(0.,width),kCTLineTruncationEnd,dots);
    if(!made.line)made.line=CTLineRef(CFRetain(dots));
    CFRelease(whole);CFRelease(dots);
    made.width=CTLineGetTypographicBounds(made.line,nullptr,nullptr,nullptr);
    auto& slot=lines.known[k];
    if(slot.line)CFRelease(slot.line);
    return slot=made;
}
std::vector<std::pair<size_t,size_t>> wrap(const Face& f,const wchar_t* s,size_t n,double width){
    auto& lines=Lines::mine();
    auto k=key(f,s,n,0,float(width));
    if(auto it=lines.wraps.find(k);it!=lines.wraps.end())return it->second;
    if(lines.wraps.size()>400)lines.wraps.clear();
    std::vector<std::pair<size_t,size_t>> rows;
    if(auto text=n?styled(f,s,n,0):nullptr){
        auto setter=CTTypesetterCreateWithAttributedString(text);
        const CFIndex units=CFAttributedStringGetLength(text);
        CFRelease(text);
        size_t at=0;
        for(CFIndex unit=0;unit<units && at<n;){
            CFIndex take=std::max<CFIndex>(1,CTTypesetterSuggestLineBreak(setter,unit,std::max(1.,width)));
            size_t end=at;
            for(CFIndex u=0;u<take && end<n;++end)u+=s[end]>0xffff?2:1;
            size_t shown=end;
            while(shown>at && s[shown-1]==L' ')--shown;
            rows.emplace_back(at,shown);
            unit+=take;at=end;
        }
        CFRelease(setter);
    }
    if(rows.empty())rows.emplace_back(0,n);
    lines.wraps[k]=rows;
    return rows;
}
// ---- Symbols. Windows keeps them in a font, the Mac has its own set. ----
static const struct {wchar_t code;const char* name;float scale;} symbols[]={
    {0xe128,"globe",1},{0xe12a,"newspaper",1.05f},{0xe1d6,"mic",1},{0xe700,"sidebar.left",1.15f},{0xe701,"dot.radiowaves.left.and.right",1.05f},{0xe707,"mappin",1.05f},
    {0xe708,"moon",1.05f},{0xe709,"airplane",1.05f},{0xe70d,"chevron.down",.8f},{0xe710,"plus",1},{0xe711,"xmark",.95f},
    {0xe740,"arrow.up.left.and.arrow.down.right",.95f},{0xe721,"magnifyingglass",1.05f},{0xe72c,"arrow.clockwise",1.05f},{0xe72e,"lock",1},{0xe73e,"checkmark",.95f},{0xe768,"play.fill",.95f},
    {0xe769,"pause.fill",.95f},{0xe76c,"chevron.right",.8f},{0xe774,"globe",1.1f},{0xe785,"lock.open",1},{0xe7c3,"doc",1.05f},{0xe81c,"clock.arrow.circlepath",1.1f},
    {0xe8bb,"xmark",.9f},{0xe921,"minus",.9f},{0xe922,"square",.85f},{0xe923,"square.on.square",.9f},{0xe9d2,"square.grid.2x2",1.1f},
};
// A code without a Mac symbol draws as a question mark.
bool knownSymbol(wchar_t code){
    for(auto& s:symbols)if(s.code==code)return [NSImage imageWithSystemSymbolName:@(s.name) accessibilityDescription:nil]!=nil;
    return false;
}
void drawIcon(CGContextRef cg,const Face& f,wchar_t code,CGRect box,COLORREF color){
    struct Mask {CGImageRef image=nullptr;CGFloat w=0,h=0;};
    static std::map<std::pair<wchar_t,int>,Mask> masks;
    static std::mutex gate;
    std::lock_guard<std::mutex> lock(gate);
    auto& mask=masks[{code,int(f.size*4)}];
    if(!mask.image){
        @autoreleasepool {
            const char* name="questionmark";float scale=1;
            for(auto& s:symbols)if(s.code==code){name=s.name;scale=s.scale;}
            auto image=[NSImage imageWithSystemSymbolName:@(name) accessibilityDescription:nil];
            image=[image imageWithSymbolConfiguration:[NSImageSymbolConfiguration configurationWithPointSize:f.size*scale weight:NSFontWeightRegular scale:NSImageSymbolScaleMedium]];
            if(!image)return;
            const size_t w=size_t(std::ceil(image.size.width)),h=size_t(std::ceil(image.size.height));
            auto rgb=CGColorSpaceCreateDeviceRGB(),gray=CGColorSpaceCreateDeviceGray();
            auto ctx=CGBitmapContextCreate(nullptr,w,h,8,w*4,rgb,uint32_t(kCGImageAlphaPremultipliedLast));
            auto cover=CGBitmapContextCreate(nullptr,w,h,8,w,gray,uint32_t(kCGImageAlphaNone));
            NSGraphicsContext* saved=NSGraphicsContext.currentContext;
            NSGraphicsContext.currentContext=[NSGraphicsContext graphicsContextWithCGContext:ctx flipped:NO];
            [image drawInRect:NSMakeRect(0,0,w,h)];
            NSGraphicsContext.currentContext=saved;
            // White where the symbol covers, which is what a clipping picture needs.
            auto from=static_cast<const uint8_t*>(CGBitmapContextGetData(ctx));
            auto to=static_cast<uint8_t*>(CGBitmapContextGetData(cover));
            for(size_t i=0;i<w*h;++i)to[i]=from[i*4+3];
            mask={CGBitmapContextCreateImage(cover),CGFloat(w),CGFloat(h)};
            CGContextRelease(ctx);CGContextRelease(cover);CGColorSpaceRelease(rgb);CGColorSpaceRelease(gray);
        }
    }
    const CGFloat x=std::round(box.origin.x+(box.size.width-mask.w)*.5),y=std::round(box.origin.y+(box.size.height-mask.h)*.5);
    CGContextSaveGState(cg);
    CGContextTranslateCTM(cg,x,y+mask.h);CGContextScaleCTM(cg,1,-1);
    const CGRect area=CGRectMake(0,0,mask.w,mask.h);
    CGContextClipToMask(cg,area,mask.image);
    CGContextSetRGBFillColor(cg,GetRValue(color)/255.,GetGValue(color)/255.,GetBValue(color)/255.,1);
    CGContextFillRect(cg,area);
    CGContextRestoreGState(cg);
}
}

namespace Gdiplus {
Font::Font(const wchar_t* name,float size,int style,int):
    face(mac::face(name,size,style&FontStyleBold?700:400,style&FontStyleItalic)){}
Font::Font(const FontFamily* family,float size,int style,int unit):Font(family->name.c_str(),size,style,unit){}
Font::Font(HDC,HFONT f):face(f->face){}
float Font::GetSize()const{return face->size;}
float Font::GetHeight(const Graphics*)const{return face->up+face->down;}
int FontFamily::GetEmHeight(int)const{return 2048;}
int FontFamily::GetCellAscent(int s)const{auto f=mac::face(name,2048,s&1?700:400,false);return int(f->up);}
int FontFamily::GetCellDescent(int s)const{auto f=mac::face(name,2048,s&1?700:400,false);return int(f->down);}
int FontFamily::GetLineSpacing(int s)const{return GetCellAscent(s)+GetCellDescent(s);}
int GraphicsPath::AddString(const wchar_t* text,int n,const FontFamily* family,int style,float em,PointF p,const StringFormat*){
    auto f=mac::face(family->name,em,style&1?700:400,style&2);
    auto& l=mac::line(*f,text,n<0?wcslen(text):size_t(n));
    // Outlines hang from the top of the line, as they do on Windows.
    auto runs=CTLineGetGlyphRuns(l.line);
    for(CFIndex i=0;i<CFArrayGetCount(runs);++i){
        auto run=CTRunRef(CFArrayGetValueAtIndex(runs,i));
        auto font=CTFontRef(CFDictionaryGetValue(CTRunGetAttributes(run),kCTFontAttributeName));
        const CFIndex count=CTRunGetGlyphCount(run);
        std::vector<CGGlyph> glyphs(count);std::vector<CGPoint> at(count);
        CTRunGetGlyphs(run,CFRangeMake(0,0),glyphs.data());CTRunGetPositions(run,CFRangeMake(0,0),at.data());
        for(CFIndex g=0;g<count;++g){
            auto flip=CGAffineTransformMake(1,0,0,-1,p.X+at[g].x,p.Y+f->up-at[g].y);
            if(auto outline=CTFontCreatePathForGlyph(font,glyphs[g],&flip)){
                CGPathAddPath(path,nullptr,outline);CGPathRelease(outline);
            }
        }
    }
    start=true;
    return Ok;
}
static size_t count(const wchar_t* s,int n){return n<0?wcslen(s):size_t(n);}
static double shown(const mac::Line& l,const StringFormat* fmt){
    return fmt && (fmt->flags&StringFormatFlagsMeasureTrailingSpaces)?l.width:l.width-CTLineGetTrailingWhitespaceWidth(l.line);
}
int Graphics::MeasureString(const wchar_t* s,int n,const Font* f,PointF p,const StringFormat* fmt,RectF* r){
    return MeasureString(s,n,f,RectF(p.X,p.Y,0,0),fmt,r);
}
struct Row {size_t from,to;};
static std::vector<Row> rows(const wchar_t* s,size_t n,const mac::Face& f,double width,bool breaks){
    std::vector<Row> out;
    for(size_t at=0;;){
        size_t end=at;
        while(end<n && s[end]!=L'\n')++end;
        size_t stop=end>at && s[end-1]==L'\r'?end-1:end;
        if(breaks && width>0 && stop>at)for(auto [a,b]:mac::wrap(f,s+at,stop-at,width))out.push_back({at+a,at+b});
        else out.push_back({at,stop});
        if(end>=n)break;
        at=end+1;
    }
    return out;
}
int Graphics::MeasureString(const wchar_t* s,int n,const Font* f,RectF r,const StringFormat* fmt,RectF* out,int* fitted,int* lines){
    const bool breaks=r.Width>0 && !(fmt && (fmt->flags&StringFormatFlagsNoWrap));
    double width=0;
    auto list=rows(s,count(s,n),*f->face,r.Width,breaks);
    for(auto row:list)width=std::max(width,shown(mac::line(*f->face,s+row.from,row.to-row.from),fmt));
    const float step=f->face->up+f->face->down;
    float height=step*list.size();
    size_t seen=list.size();
    if(r.Height>0 && height>r.Height){
        seen=std::max<size_t>(1,size_t(r.Height/step));
        height=step*std::min(seen,list.size());
    }
    if(fitted)*fitted=int(seen<list.size()?list[seen-1].to:count(s,n));
    if(lines)*lines=int(std::min(seen,list.size()));
    *out=RectF(r.X,r.Y,float(width),height);
    return Ok;
}
void Graphics::DrawString(const wchar_t* s,int n,const Font* f,RectF r,const StringFormat* fmt,const Brush* ink){
    if(!c)return;
    if(!fmt)fmt=StringFormat::GenericTypographic();
    const size_t length=count(s,n);
    const auto& face=*f->face;
    const float step=face.up+face.down;
    const bool breaks=r.Width>0 && !(fmt->flags&StringFormatFlagsNoWrap);
    auto list=rows(s,length,face,r.Width,breaks);
    if(breaks && r.Height>0 && list.size()>1){
        // Only lines that fit, with the last one saying that more follows.
        const size_t fit=std::max<size_t>(1,size_t((r.Height+step*(fmt->flags&StringFormatFlagsLineLimit?.02f:.35f))/step));
        if(list.size()>fit){list.resize(fit);if(fmt->trimming!=StringTrimmingNone)list.back().to=length;}
    }
    float y=r.Y+(r.Height-step*list.size())*.5f*fmt->vertical;
    CGContextSaveGState(c);
    ink->color.fill(c);
    const auto m=CGContextGetCTM(c);
    const bool upright=std::abs(m.b)<1e-6 && std::abs(m.c)<1e-6;
    for(auto row:list){
        if(row.to>row.from){
            const mac::Line* l=&mac::line(face,s+row.from,row.to-row.from);
            if(r.Width>0 && shown(*l,fmt)>r.Width+.75 && !(fmt->flags&StringFormatFlagsNoClip && fmt->trimming==StringTrimmingNone))
                l=&mac::cut(face,s+row.from,row.to-row.from,r.Width);
            const double x=r.X+(r.Width-shown(*l,fmt))*.5*fmt->horizontal;
            double base=y+face.up;
            if(upright && std::abs(m.d)>1e-6){
                // Rest letters on a whole pixel, so that small print stays crisp.
                const double device=m.d*base+m.ty;
                base=(std::round(device)-m.ty)/m.d;
            }
            CGContextSetTextMatrix(c,CGAffineTransformMake(1,0,0,-1,0,0));
            CGContextSetTextPosition(c,x,base);
            CTLineDraw(l->line,c);
        }
        y+=step;
    }
    CGContextRestoreGState(c);
}
}
