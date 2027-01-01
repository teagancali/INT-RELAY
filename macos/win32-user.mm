// Windows, messages, timers, controls, menus and screens for the shared code.
// Each window is one picture in memory. Child controls are painted into it, and
// only the parts that changed are handed to the display.
#include "win32-user.hpp"
#import <Cocoa/Cocoa.h>
#import <QuartzCore/QuartzCore.h>
#import <IOSurface/IOSurface.h>
#import <UserNotifications/UserNotifications.h>
#include <deque>
#include <map>
#include <mutex>
#include <set>
#include <unordered_set>
#include <mach/mach_time.h>

using namespace mac;

@class RelayView,RelayField;
namespace {
struct Subclass {SUBCLASSPROC proc;UINT_PTR id;DWORD_PTR ref;};
struct WindowClass {std::wstring name;WNDPROC proc;HCURSOR cursor;HICON icon;HBRUSH back;UINT style;};
enum class Kind {None,Button,Static,Edit,List,Combo,Track};
struct Control {
    Kind kind=Kind::None;
    HFONT font=nullptr;
    std::vector<std::wstring> items;std::vector<LPARAM> data;
    int current=-1,top=0,row=0,low=0,high=100,pos=0,page=0,limit=32767;
    bool down=false,dropped=false,grabbed=false;
    std::wstring cue;
    HICON icon=nullptr;
};
struct Bar {bool wanted=false,held=false;int low=0,high=0,pos=0,track=0;UINT page=0;LONG grab=0;};
struct Surface {IOSurfaceRef io=nullptr;Rects behind;};
// Where a window is shown. Only a screen saver over several displays has more than one.
struct Host {NSWindow* __strong window=nil;RelayView* __strong view=nil;RECT part{};std::vector<Surface> pool;size_t last=0;CGFloat scale=1;};
}
struct HWND__ {
    std::wstring cls,text;
    const WindowClass* type=nullptr;
    WNDPROC proc=nullptr;DLGPROC dialog=nullptr;
    HWND parent=nullptr,owner=nullptr;
    std::vector<HWND> kids;
    RECT rect{};
    DWORD style=0,ex=0;
    UINT_PTR id=0;LONG_PTR user=0,extra=0;
    std::map<std::wstring,HANDLE> props;
    std::vector<Subclass> subs;size_t level=0;
    bool visible=false,enabled=true,dead=false,erase=false,frozen=false,sized=false,zoomed=false,fullScreen=false,iconic=false,moving=false,layered=false,covered=false;
    Rects update;
    std::optional<Rects> shape;
    RECT normal{};
    HWND lastFocus=nullptr;
    Control c;Bar bar;
    UINT dpi=96;
    // Only for a window of its own:
    Canvas canvas;Rects dirty;std::vector<Host> hosts;double opacity=1;
    RelayField* __strong field=nil;NSScrollView* __strong page=nil;
};
namespace {
struct Timer {HWND window;UINT_PTR id;UINT period;double due;TIMERPROC proc;};
struct State {
    std::map<std::wstring,WindowClass> classes;
    std::vector<HWND> tops; // front first
    std::unordered_set<HWND> live;
    std::deque<HWND> grave;
    std::mutex gate;
    std::deque<MSG> queue;
    std::vector<MSG> held; // Frames for covered windows
    bool quit=false;int code=0;
    std::vector<Timer> timers;
    HWND focus=nullptr,capture=nullptr,hot=nullptr,tracked=nullptr,active=nullptr;
    std::optional<NSEventModifierFlags> keys; // Held while the current key was pressed.
    bool scripted=false;POINT scriptAt{};
    bool pumping=false;int modal=0; // Inside a message, and inside a menu or alert.
    bool waiting=false,pointerHidden=false,keyboardUsed=false;
    HCURSOR cursor=nullptr;
    CFRunLoopSourceRef source=nullptr;CFRunLoopTimerRef clock=nullptr;
    DWORD error=0;
    UINT nextMessage=0xC000;
    double wheelX=0,wheelY=0;
    HWND__ foreign;
}& S=*new State;
double seconds(){return CACurrentMediaTime();}
bool alive(HWND w){
    std::lock_guard<std::mutex> lock(S.gate);
    return w && S.live.count(w);
}
HWND root(HWND w){while(w && w->parent)w=w->parent;return w;}
POINT offset(HWND w){ // from the top-level picture to this window
    POINT p{};
    for(;w && w->parent;w=w->parent){p.x+=w->rect.left;p.y+=w->rect.top;}
    return p;
}
int px(HWND w,double n){return int(std::lround(n*GetDpiForWindow(w)/96.));}
int barWidth(HWND w){return (w->style&WS_VSCROLL) && w->c.kind==Kind::None?px(w,14):0;}
RECT whole(HWND w){return {0,0,w->rect.right-w->rect.left,w->rect.bottom-w->rect.top};}
RECT client(HWND w){auto r=whole(w);r.right=std::max<LONG>(0,r.right-barWidth(w));return r;}
bool shown(HWND w){for(;w;w=w->parent)if(!w->visible || (!w->parent && w->iconic))return false;return true;}
void wake();
void uncovered();
void changeFocus(HWND next,bool native=false);
void placeField(HWND);
void placeFields(HWND);
void present(HWND);

// ---- Screens ----
struct Display {
    NSScreen* __strong screen;RECT area,work;CGFloat scale;
    // Laptops show everything an eighth larger than a desk monitor, so small text stays readable.
    UINT dpi()const{return UINT(std::lround(96*scale*(screen.frame.size.width<1900?1.125:1)));}
};
std::vector<Display> displays(){
    std::vector<Display> list;
    NSArray<NSScreen*>* screens=NSScreen.screens;
    if(!screens.count)return list;
    CGFloat most=1;
    for(NSScreen* s in screens)most=std::max(most,s.backingScaleFactor);
    const CGFloat height=NSMaxY(screens[0].frame);
    for(NSScreen* s in screens){
        // Origins use the largest scale, so that displays never overlap in pixels.
        const CGFloat k=s.backingScaleFactor;
        const NSRect f=s.frame,v=s.visibleFrame;
        const LONG x=std::lround(f.origin.x*most),y=std::lround((height-NSMaxY(f))*most);
        RECT area{x,y,x+LONG(std::lround(f.size.width*k)),y+LONG(std::lround(f.size.height*k))};
        const LONG wx=x+std::lround((v.origin.x-f.origin.x)*k),wy=y+std::lround((NSMaxY(f)-NSMaxY(v))*k);
        list.push_back({s,area,{wx,wy,wx+LONG(std::lround(v.size.width*k)),wy+LONG(std::lround(v.size.height*k))},k});
    }
    return list;
}
size_t displayFor(const std::vector<Display>& list,const RECT& r){
    size_t best=0;double most=-1;
    for(size_t i=0;i<list.size();++i){
        RECT o;double share;
        if(IntersectRect(&o,&list[i].area,&r))share=double(o.right-o.left)*(o.bottom-o.top);
        else{
            const double dx=std::max({0.,double(list[i].area.left-r.right),double(r.left-list[i].area.right)}),
                dy=std::max({0.,double(list[i].area.top-r.bottom),double(r.top-list[i].area.bottom)});
            share=-1/(1+1/(1+std::hypot(dx,dy)));
        }
        if(i==0 || share>most){most=share;best=i;}
    }
    return best;
}
NSRect toPoints(const Display& d,const RECT& r){
    const NSRect f=d.screen.frame;
    return NSMakeRect(f.origin.x+(r.left-d.area.left)/d.scale,NSMaxY(f)-(r.bottom-d.area.top)/d.scale,
                      (r.right-r.left)/d.scale,(r.bottom-r.top)/d.scale);
}
POINT toPixels(NSPoint p){
    auto list=displays();
    if(list.empty())return {};
    size_t at=0;double nearest=1e30;
    for(size_t i=0;i<list.size();++i){
        const NSRect f=list[i].screen.frame;
        const double dx=std::max({0.,f.origin.x-p.x,p.x-NSMaxX(f)}),dy=std::max({0.,f.origin.y-p.y,p.y-NSMaxY(f)});
        if(dx+dy<nearest){nearest=dx+dy;at=i;}
    }
    auto& d=list[at];const NSRect f=d.screen.frame;
    return {d.area.left+LONG(std::floor((p.x-f.origin.x)*d.scale)),d.area.top+LONG(std::floor((NSMaxY(f)-p.y)*d.scale))};
}
NSPoint fromPixels(POINT p){
    auto list=displays();
    if(list.empty())return NSZeroPoint;
    auto& d=list[displayFor(list,{p.x,p.y,p.x+1,p.y+1})];
    return NSMakePoint(d.screen.frame.origin.x+(p.x-d.area.left)/d.scale,NSMaxY(d.screen.frame)-(p.y-d.area.top)/d.scale);
}
NSString* ns(const std::wstring& s){
    return [[NSString alloc] initWithBytes:s.data() length:s.size()*4 encoding:NSUTF32LittleEndianStringEncoding]?:@"";
}
std::wstring text32(NSString* s){
    NSData* d=[s dataUsingEncoding:NSUTF32LittleEndianStringEncoding];
    return d.length?std::wstring(static_cast<const wchar_t*>(d.bytes),d.length/4):std::wstring{};
}
NSColor* tint(COLORREF c){return [NSColor colorWithSRGBRed:GetRValue(c)/255. green:GetGValue(c)/255. blue:GetBValue(c)/255. alpha:1];}
}

// ---- Native window, view and text field ----
@interface RelayWindow:NSPanel <NSWindowDelegate> {@public HWND hwnd;}
@end
@interface RelayView:NSView <NSTextFieldDelegate> {@public HWND hwnd;@public BOOL taking;}
@end
@interface RelayFieldCell:NSTextFieldCell
@end
@interface RelayField:NSTextField {@public HWND hwnd;}
@end
// Shows the banner even while INTMON is in front.
@interface BannerDelegate:NSObject<UNUserNotificationCenterDelegate>
@end
@implementation BannerDelegate
- (void)userNotificationCenter:(UNUserNotificationCenter*)center willPresentNotification:(UNNotification*)note
         withCompletionHandler:(void(^)(UNNotificationPresentationOptions))done{done(UNNotificationPresentationOptionBanner);}
@end
@interface RelayApplication:NSObject <NSApplicationDelegate,NSMenuItemValidation>
- (void)command:(NSMenuItem*)item;
- (void)pick:(NSMenuItem*)item;
- (void)settle:(id)unused;
@end
static RelayApplication* helper;
static NSInteger picked;

namespace {
LRESULT call(HWND w,UINT m,WPARAM a,LPARAM b){
    const auto level=w->level;
    w->level=w->subs.size();
    auto r=DefSubclassProc(w,m,a,b);
    w->level=level;
    return r;
}
LRESULT notify(HWND w,int code){ // a control tells its parent
    return w->parent?SendMessageW(w->parent,WM_COMMAND,WPARAM(WORD(w->id))|WPARAM(WORD(code))<<16,LPARAM(w)):0;
}
void postInput(HWND w,UINT m,WPARAM a,LPARAM b){
    MSG msg{w,m,a,b,DWORD(GetTickCount64()),{}};
    GetCursorPos(&msg.pt);
    std::lock_guard<std::mutex> lock(S.gate);
    if(!S.queue.empty()){
        auto& back=S.queue.back();
        // Only the latest pointer position matters. Wheel turns add up.
        if(back.hwnd==w && back.message==m && m==WM_MOUSEMOVE){back=msg;return;}
        if(back.hwnd==w && back.message==m && (m==WM_MOUSEWHEEL || m==WM_MOUSEHWHEEL)){
            const int sum=std::clamp(GET_WHEEL_DELTA_WPARAM(back.wParam)+GET_WHEEL_DELTA_WPARAM(a),-32000,32000);
            msg.wParam=MAKEWPARAM(LOWORD(a),sum);back=msg;return;
        }
    }
    S.queue.push_back(msg);
    if(S.waiting || S.modal)wake();
}

// ---- What needs painting ----
void invalidate(HWND w,const RECT* area,bool erase,int kids){ // kids: -1 as the style says, 0 no, 1 yes
    for(auto p=w;p;p=p->parent)if(p->frozen)return;
    if(!shown(w))return;
    RECT r=client(w);
    if(area && !IntersectRect(&r,&r,area))return;
    add(w->update,r);
    w->erase|=erase;
    if(kids<0)kids=!(w->style&WS_CLIPCHILDREN);
    if(kids)for(auto k:w->kids)if(k->visible){
        RECT part=r;OffsetRect(&part,-k->rect.left,-k->rect.top);
        RECT o,all=whole(k);
        if(IntersectRect(&o,&all,&part)){
            if(barWidth(k))k->bar.wanted=true;
            invalidate(k,&o,erase,1);
        }
    }
    if(!pthread_main_np() || S.waiting || S.modal)wake();
}
// The part of the picture this window may draw on.
Rects reach(HWND w,bool clipKids){
    auto o=offset(w);
    RECT r=client(w);OffsetRect(&r,o.x,o.y);
    Rects list;if(!IsRectEmpty(&r))list.push_back(r);
    if(w->shape){auto s=*w->shape;for(auto& x:s)OffsetRect(&x,o.x,o.y);clipTo(list,s);}
    for(auto k=w;k->parent;k=k->parent){
        auto up=offset(k->parent);
        RECT box=client(k->parent);OffsetRect(&box,up.x,up.y);clipTo(list,box);
        for(auto s:k->parent->kids){ // siblings in front
            if(s==k)break;
            if(!s->visible)continue;
            RECT x=s->rect;OffsetRect(&x,up.x,up.y);
            if(s->shape)for(auto part:*s->shape){OffsetRect(&part,x.left,x.top);subtract(list,part);}
            else subtract(list,x);
        }
    }
    if(clipKids)for(auto k:w->kids)if(k->visible){
        RECT x=k->rect;OffsetRect(&x,o.x,o.y);
        if(k->shape)for(auto part:*k->shape){OffsetRect(&part,x.left,x.top);subtract(list,part);}
        else subtract(list,x);
    }
    return list;
}
bool worthPainting(HWND top){return top->visible && !top->iconic && !top->covered && !top->layered;}
HWND needsPaint(HWND w){
    if(!w->visible)return nullptr;
    if(!w->update.empty())return w;
    for(auto it=w->kids.rbegin();it!=w->kids.rend();++it)if(auto k=needsPaint(*it))return k;
    return nullptr;
}
HWND needsPaint(){
    for(auto t:S.tops)if(worthPainting(t))if(auto w=needsPaint(t))return w;
    return nullptr;
}
void drawBar(HWND w){
    const int width=barWidth(w);
    if(!width || !shown(w))return;
    auto top=root(w);auto o=offset(w);
    RECT r=whole(w);r.left=r.right-width;OffsetRect(&r,o.x,o.y);
    Rects clip{r};RECT box=client(w->parent?w->parent:w);auto up=offset(w->parent?w->parent:w);OffsetRect(&box,up.x,up.y);clipTo(clip,box);
    auto dc=makeDC(&top->canvas,w,{},clip,false);
    auto brush=HBRUSH(SendMessageW(w->parent?w->parent:w,WM_CTLCOLORSTATIC,WPARAM(dc),LPARAM(w)));
    FillRect(dc,&r,brush?brush:HBRUSH(GetStockObject(BLACK_BRUSH)));
    auto& b=w->bar;
    const int span=b.high-b.low+1;
    if(int(b.page)<span && b.page){
        const LONG h=r.bottom-r.top,size=std::max<LONG>(px(w,28),LONG(int64_t(h)*b.page/span));
        const LONG y=r.top+LONG(int64_t(h-size)*(b.pos-b.low)/std::max(1,span-int(b.page)));
        const LONG in=px(w,4);
        auto shape=CreateRoundRectRgn(int(r.left+in),int(y),int(r.right-in+1),int(y+size+1),width-2*in,width-2*in);
        SelectClipRgn(dc,shape);DeleteObject(shape);
        SetDCBrushColor(dc,b.held?RGB(150,154,162):RGB(94,98,107));
        FillRect(dc,&r,HBRUSH(GetStockObject(DC_BRUSH)));
    }
    freeDC(dc);
    b.wanted=false;
}

// ---- Showing the picture ----
IOSurfaceRef makeSurface(int w,int h){
    NSDictionary* spec=@{(id)kIOSurfaceWidth:@(w),(id)kIOSurfaceHeight:@(h),(id)kIOSurfaceBytesPerElement:@4,
                         (id)kIOSurfacePixelFormat:@(uint32_t('BGRA'))};
    auto s=IOSurfaceCreate((__bridge CFDictionaryRef)spec);
    if(s)IOSurfaceSetValue(s,CFSTR("IOSurfaceColorSpace"),kCGColorSpaceSRGB);
    return s;
}
void dropPool(Host& h){for(auto& s:h.pool)if(s.io)CFRelease(s.io);h.pool.clear();h.last=0;}
void present(HWND w){
    if(w->dirty.empty() || w->hosts.empty())return;
    if(!w->visible || w->iconic)return;
    auto dirty=std::move(w->dirty);w->dirty.clear();
    [CATransaction begin];
    [CATransaction setDisableActions:YES];
    for(auto& h:w->hosts){
        const int pw=int(h.part.right-h.part.left),ph=int(h.part.bottom-h.part.top);
        if(pw<=0 || ph<=0)continue;
        if(!h.pool.empty() && (int(IOSurfaceGetWidth(h.pool[0].io))!=pw || int(IOSurfaceGetHeight(h.pool[0].io))!=ph))dropPool(h);
        for(auto& s:h.pool)for(auto& r:dirty)add(s.behind,r);
        size_t pick=SIZE_MAX;
        for(size_t i=1;i<=h.pool.size();++i){
            const size_t at=(h.last+i)%h.pool.size();
            if(at!=h.last && !IOSurfaceIsInUse(h.pool[at].io)){pick=at;break;}
        }
        if(pick==SIZE_MAX && h.pool.size()<4){
            Surface s;s.io=makeSurface(pw,ph);
            if(!s.io)continue;
            s.behind.push_back(h.part);
            h.pool.push_back(std::move(s));pick=h.pool.size()-1;
        }
        if(pick==SIZE_MAX)pick=(h.last+1)%h.pool.size();
        auto& s=h.pool[pick];
        clipTo(s.behind,h.part);clipTo(s.behind,RECT{0,0,w->canvas.w,w->canvas.h});
        IOSurfaceLock(s.io,0,nullptr);
        auto base=static_cast<uint8_t*>(IOSurfaceGetBaseAddress(s.io));
        const size_t row=IOSurfaceGetBytesPerRow(s.io);
        const uint32_t solid=w->layered?0:0xff000000u;
        for(auto& r:s.behind)for(LONG y=r.top;y<r.bottom;++y){
            auto from=w->canvas.px+size_t(y)*w->canvas.pitch+r.left;
            auto to=reinterpret_cast<uint32_t*>(base+size_t(y-h.part.top)*row)+(r.left-h.part.left);
            const LONG n=r.right-r.left;
            for(LONG x=0;x<n;++x)to[x]=from[x]|solid;
        }
        IOSurfaceUnlock(s.io,0,nullptr);
        s.behind.clear();h.last=pick;
        h.view.layer.contentsScale=h.scale;
        h.view.layer.contents=(__bridge id)s.io;
    }
    [CATransaction commit];
}
void presentAll(){for(auto t:S.tops)if(!t->dirty.empty())present(t);}

// ---- Keeping the native window in step ----
bool frameless(HWND w){return (w->style&WS_CAPTION)!=WS_CAPTION;}
bool resizable(HWND w){return w->style&WS_THICKFRAME;}
// The main window draws its own title bar, with the real close, minimize and
// zoom buttons over it. AppKit puts them back at the top whenever it lays the
// window out, so they are centered again after every change.
bool titled(HWND w){return frameless(w) && resizable(w) && (w->style&WS_MINIMIZEBOX) && !(w->ex&WS_EX_LAYERED);}
constexpr CGFloat titleBar=48;
void placeButtons(HWND w){
    if(w->hosts.empty() || !titled(w) || w->fullScreen)return;
    auto win=w->hosts[0].window;
    NSButton* close=[win standardWindowButton:NSWindowCloseButton];
    NSView* bar=close.superview.superview;
    if(!bar)return;
    const CGFloat high=titleBar*w->dpi/96/w->hosts[0].scale,k=high/titleBar;
    NSRect r=bar.frame;r.size.height=high;r.origin.y=NSHeight(win.frame)-high;
    if(!NSEqualRects(r,bar.frame))bar.frame=r;
    CGFloat x=13*k;
    for(auto kind:{NSWindowCloseButton,NSWindowMiniaturizeButton,NSWindowZoomButton}){
        auto b=[win standardWindowButton:kind];
        const NSPoint at=NSMakePoint(x,std::round((high-NSHeight(b.frame))/2));
        if(!NSEqualPoints(at,b.frame.origin))[b setFrameOrigin:at];
        x+=std::max(20.,NSWidth(b.frame)+6);
    }
}
void makeHosts(HWND w){
    auto list=displays();
    if(list.empty())return;
    std::vector<size_t> on;
    if((w->ex&WS_EX_TOPMOST) && list.size()>1){
        RECT o;for(size_t i=0;i<list.size();++i)if(IntersectRect(&o,&list[i].area,&w->rect))on.push_back(i);
    }
    if(on.empty())on.push_back(displayFor(list,w->rect));
    for(size_t i:on){
        auto& d=list[i];
        Host h;h.scale=d.scale;
        RECT part=w->rect;
        if(on.size()>1)IntersectRect(&part,&part,&d.area);
        h.part=part;OffsetRect(&h.part,-w->rect.left,-w->rect.top);
        NSWindowStyleMask mask=NSWindowStyleMaskBorderless;
        if(!frameless(w))mask=NSWindowStyleMaskTitled|NSWindowStyleMaskClosable;
        if(titled(w))mask=NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskFullSizeContentView;
        if(resizable(w))mask|=NSWindowStyleMaskResizable;
        if(w->style&WS_MINIMIZEBOX)mask|=NSWindowStyleMaskMiniaturizable;
        if(w->ex&WS_EX_NOACTIVATE)mask|=NSWindowStyleMaskNonactivatingPanel;
        NSRect box=toPoints(d,part);
        box.size.width=std::max(1.,box.size.width);box.size.height=std::max(1.,box.size.height);
        auto win=[[RelayWindow alloc] initWithContentRect:box styleMask:mask backing:NSBackingStoreBuffered defer:NO];
        win->hwnd=w;
        win.delegate=win;win.releasedWhenClosed=NO;win.hidesOnDeactivate=NO;win.floatingPanel=NO;win.becomesKeyOnlyIfNeeded=NO;
        win.appearance=[NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
        win.animationBehavior=NSWindowAnimationBehaviorNone;
        win.title=ns(w->text);
        win.acceptsMouseMovedEvents=YES;
        win.colorSpace=nil;
        win.tabbingMode=NSWindowTabbingModeDisallowed;
        const bool glass=w->ex&WS_EX_LAYERED;
        if(titled(w)){win.titlebarAppearsTransparent=YES;win.titleVisibility=NSWindowTitleHidden;}
        win.opaque=!glass;win.backgroundColor=glass?NSColor.clearColor:NSColor.blackColor;
        win.hasShadow=!(w->ex&WS_EX_LAYERED) && !(w->ex&(WS_EX_TOPMOST|WS_EX_NOACTIVATE));
        if(w->ex&WS_EX_TRANSPARENT)win.ignoresMouseEvents=YES;
        if(w->ex&WS_EX_TOPMOST){
            win.level=NSScreenSaverWindowLevel;
            win.collectionBehavior=NSWindowCollectionBehaviorCanJoinAllSpaces|NSWindowCollectionBehaviorFullScreenAuxiliary|NSWindowCollectionBehaviorIgnoresCycle;
        }else if(w->ex&WS_EX_NOACTIVATE){
            // The widget rests on the desktop, under every ordinary window.
            win.level=NSNormalWindowLevel-1;
            win.collectionBehavior=NSWindowCollectionBehaviorCanJoinAllSpaces|NSWindowCollectionBehaviorStationary|NSWindowCollectionBehaviorIgnoresCycle;
        }else win.collectionBehavior=NSWindowCollectionBehaviorManaged|NSWindowCollectionBehaviorParticipatesInCycle|(titled(w)?NSWindowCollectionBehaviorFullScreenPrimary:NSWindowCollectionBehaviorFullScreenNone);
        auto view=[[RelayView alloc] initWithFrame:NSMakeRect(0,0,box.size.width,box.size.height)];
        view->hwnd=w;
        view.wantsLayer=YES;
        view.layerContentsRedrawPolicy=NSViewLayerContentsRedrawNever;
        view.layer.contentsGravity=kCAGravityTopLeft;
        view.layer.opaque=!glass;
        view.layer.contentsScale=d.scale;
        if(background){win.level=NSNormalWindowLevel-2;win.ignoresMouseEvents=YES;win.collectionBehavior=NSWindowCollectionBehaviorIgnoresCycle;}
        win.contentView=view;
        h.window=win;h.view=view;
        w->hosts.push_back(std::move(h));
    }
    w->dirty.assign(1,whole(w));
    placeButtons(w);
}
void syncFrame(HWND w){ // our rectangle changed, move the native window to it
    if(w->hosts.empty())return;
    if(w->hosts.size()>1){
        const bool was=w->visible;
        for(auto& h:w->hosts){dropPool(h);[h.window orderOut:nil];static_cast<RelayWindow*>(h.window)->hwnd=nullptr;h.view->hwnd=nullptr;}
        w->hosts.clear();makeHosts(w);
        if(was)for(auto& h:w->hosts){if(background)[h.window orderBack:nil];else [h.window orderFrontRegardless];}
        return;
    }
    auto list=displays();if(list.empty())return;
    auto& d=list[displayFor(list,w->rect)];
    auto& h=w->hosts[0];
    h.scale=d.scale;h.part=whole(w);
    NSRect frame=[h.window frameRectForContentRect:toPoints(d,w->rect)];
    if(!NSEqualRects(frame,h.window.frame)){
        w->moving=true;[h.window setFrame:frame display:NO];w->moving=false;
    }
    placeButtons(w);
}
void resized(HWND w,WPARAM how){
    auto r=whole(w);
    if(!w->parent && (w->canvas.w!=r.right || w->canvas.h!=r.bottom)){
        // Keep what was on screen until the new layout is painted over it.
        std::vector<uint32_t> old=std::move(w->canvas.own);
        const int ow=w->canvas.w,oh=w->canvas.h,op=w->canvas.pitch;
        w->canvas.size(int(r.right),int(r.bottom));
        if(w->layered)std::fill(w->canvas.own.begin(),w->canvas.own.end(),0);
        else for(int y=0;y<std::min(oh,w->canvas.h);++y)memcpy(w->canvas.px+size_t(y)*w->canvas.pitch,old.data()+size_t(y)*op,size_t(std::min(ow,w->canvas.w))*4);
        w->dirty.assign(1,r);
        if(!w->hosts.empty() && w->hosts.size()==1)w->hosts[0].part=r;
    }
    auto c=client(w);
    SendMessageW(w,WM_SIZE,how,MAKELPARAM(int(c.right),int(c.bottom)));
}
void placeField(HWND w){
    NSView* control=w->page?(NSView*)w->page:w->field;
    if(!control)return;
    auto top=root(w);
    const bool show=shown(w) && !top->hosts.empty();
    if(!show){control.hidden=YES;return;}
    auto& h=top->hosts[0];
    if(control.superview!=h.view)[h.view addSubview:control];
    if(w->field)w->field.delegate=h.view;
    auto o=offset(w);
    control.frame=NSMakeRect(o.x/h.scale,o.y/h.scale,(w->rect.right-w->rect.left)/h.scale,(w->rect.bottom-w->rect.top)/h.scale);
    control.hidden=NO;
    // The parent chooses the colors, exactly as it does for a Windows edit box.
    auto dc=CreateCompatibleDC(nullptr);
    SetTextColor(dc,RGB(237,238,241));SetBkColor(dc,RGB(39,41,47));
    if(w->parent)SendMessageW(w->parent,WM_CTLCOLOREDIT,WPARAM(dc),LPARAM(w));
    NSColor* ink=tint(dc->s.text),*back=tint(dc->s.back);
    DeleteDC(dc);
    NSFont* font=nil;
    if(w->c.font){
        auto& f=*w->c.font->face;
        font=[NSFont fontWithDescriptor:(NSFontDescriptor*)CFBridgingRelease(CTFontCopyFontDescriptor(f.font)) size:f.size/h.scale];
    }
    if(w->field){
        w->field.textColor=ink;w->field.layer.backgroundColor=back.CGColor;
        if(font)w->field.font=font;
        if(!w->c.cue.empty())w->field.placeholderAttributedString=[[NSAttributedString alloc] initWithString:ns(w->c.cue)
            attributes:@{NSForegroundColorAttributeName:[ink colorWithAlphaComponent:.5],NSFontAttributeName:w->field.font?:[NSFont systemFontOfSize:13]}];
        w->field.enabled=IsWindowEnabled(w);
        if(auto editor=(NSTextView*)w->field.currentEditor)editor.insertionPointColor=ink;
    }else{
        NSTextView* t=w->page.documentView;
        t.textColor=ink;t.backgroundColor=back;w->page.backgroundColor=back;
        if(font)t.font=font;
    }
}
void placeFields(HWND w){
    if(w->c.kind==Kind::Edit)placeField(w);
    for(auto k:w->kids)placeFields(k);
}

// ---- Focus ----
void changeFocus(HWND next,bool native){
    if(next && (!alive(next) || !IsWindowEnabled(next)))return;
    auto old=S.focus;
    if(old!=next){
        S.focus=next;
        if(next)root(next)->lastFocus=next;
        if(old && alive(old)){
            SendMessageW(old,WM_KILLFOCUS,WPARAM(next),0);
            if(S.focus!=next)return;
        }
        if(next && alive(next))SendMessageW(next,WM_SETFOCUS,WPARAM(old),0);
        if(S.focus!=next)return;
    }
    if(native || !next || !alive(next))return;
    auto top=root(next);
    if(top->hosts.empty())return;
    auto& h=top->hosts[0];
    NSResponder* want=h.view;
    if(next->field && !next->field.hidden)want=next->field;
    else if(next->page && !next->page.hidden)want=next->page.documentView;
    if(want==next->field && next->field && next->field.currentEditor)return;
    if(h.window.firstResponder!=want){
        h.view->taking=YES;
        [h.window makeFirstResponder:want];
        h.view->taking=NO;
    }
}

// ---- The pointer ----
HWND childAt(HWND w,POINT p){ // p from the top left of w
    for(auto k:w->kids){
        if(!k->visible)continue;
        POINT q{p.x-k->rect.left,p.y-k->rect.top};
        auto r=whole(k);
        if(!PtInRect(&r,q))continue;
        if(k->shape){bool in=false;for(auto& s:*k->shape)in|=PtInRect(&s,q);if(!in)continue;}
        if(!k->enabled)return w; // A disabled control leaves clicks to its parent.
        if(k->c.kind==Kind::Static && !(k->style&SS_NOTIFY))continue;
        return childAt(k,q);
    }
    return w;
}
NSUInteger pressed=0; // By a test script.
WPARAM buttons(){
    WPARAM w=0;auto b=S.scripted?pressed:NSEvent.pressedMouseButtons;auto f=NSEvent.modifierFlags;
    if(b&1)w|=1;if(b&2)w|=2;if(f&NSEventModifierFlagShift)w|=4;if(f&(NSEventModifierFlagCommand|NSEventModifierFlagControl))w|=8;
    return w;
}
bool barHit(HWND w,POINT p){auto c=client(w);return barWidth(w) && p.x>=c.right;}
void scrollTo(HWND w,int code,int pos){w->bar.track=pos;SendMessageW(w,WM_VSCROLL,MAKEWPARAM(code,pos),0);}
void barMouse(HWND w,UINT m,POINT p){
    auto& b=w->bar;
    const LONG h=w->rect.bottom-w->rect.top;const int span=b.high-b.low+1;
    if(int(b.page)>=span || !b.page)return;
    const LONG size=std::max<LONG>(px(w,28),LONG(int64_t(h)*b.page/span)),room=std::max<LONG>(1,h-size);
    const LONG y=LONG(int64_t(room)*(b.pos-b.low)/std::max(1,span-int(b.page)));
    if(m==WM_LBUTTONDOWN){
        if(p.y>=y && p.y<y+size){b.held=true;b.grab=p.y-y;SetCapture(w);drawBar(w);}
        else scrollTo(w,p.y<y?SB_PAGEUP:SB_PAGEDOWN,b.pos);
    }else if(b.held && m==WM_MOUSEMOVE)
        scrollTo(w,SB_THUMBTRACK,b.low+int(std::clamp<int64_t>(int64_t(p.y-b.grab)*(span-int(b.page))/room,0,span-int(b.page))));
    else if(b.held && m==WM_LBUTTONUP){b.held=false;ReleaseCapture();drawBar(w);}
}
void pointer(HWND top,NSEvent* e,UINT m,WPARAM extra=0){
    if(!top || !alive(top))return;
    auto at=toPixels(NSEvent.mouseLocation);
    if(e && e.window){
        // An event may be older than where the pointer is now.
        at=toPixels([e.window convertPointToScreen:e.locationInWindow]);
    }
    HWND w=S.capture && alive(S.capture)?S.capture:nullptr;
    if(!w){
        POINT p{at.x-top->rect.left,at.y-top->rect.top};
        w=top->enabled?childAt(top,p):nullptr;
        if(!w)return;
        if(w==top && !(top->ex&WS_EX_TRANSPARENT) && (m==WM_LBUTTONDOWN || m==WM_MOUSEMOVE)){
            const auto where=SendMessageW(top,WM_NCHITTEST,0,MAKELPARAM(int(at.x),int(at.y)));
            if(m==WM_LBUTTONDOWN && where==HTCAPTION){
                SendMessageW(top,WM_NCLBUTTONDOWN,HTCAPTION,MAKELPARAM(int(at.x),int(at.y)));
                if(e.clickCount==2)ShowWindow(top,top->zoomed?SW_RESTORE:SW_MAXIMIZE);
                else if(!top->hosts.empty())[top->hosts[0].window performWindowDragWithEvent:e];
                return;
            }
        }
    }
    auto o=offset(w);auto r=root(w);
    POINT p{at.x-r->rect.left-o.x,at.y-r->rect.top-o.y};
    if(m==WM_MOUSEMOVE && S.hot!=w){
        if(S.tracked && S.tracked!=w && alive(S.tracked))postInput(S.tracked,WM_MOUSELEAVE,0,0);
        if(S.tracked!=w)S.tracked=nullptr;
        S.hot=w;
    }
    if(w->bar.held || (!S.capture && barHit(w,p))){
        if(m==WM_MOUSEMOVE || m==WM_LBUTTONDOWN || m==WM_LBUTTONUP)barMouse(w,m,p);
        if(!S.capture || w->bar.held)SetCursor(LoadCursorW(nullptr,IDC_ARROW));
        if(m!=WM_MOUSEWHEEL)return;
    }
    if(m==WM_LBUTTONDOWN && e.clickCount==2 && (w->c.kind!=Kind::None || (w->type && (w->type->style&CS_DBLCLKS))))m=WM_LBUTTONDBLCLK;
    if(m==WM_MOUSEMOVE)SendMessageW(w,WM_SETCURSOR,WPARAM(w),MAKELPARAM(HTCLIENT,m));
    postInput(w,m,buttons()|extra,m==WM_MOUSEWHEEL || m==WM_MOUSEHWHEEL?MAKELPARAM(int(at.x),int(at.y)):MAKELPARAM(int(p.x),int(p.y)));
}
int virtualKey(NSEvent* e){
    switch(e.keyCode){
    case 36:case 76:return VK_RETURN;case 48:return VK_TAB;case 49:return VK_SPACE;case 51:return VK_BACK;case 53:return VK_ESCAPE;
    case 115:return VK_HOME;case 119:return VK_END;case 116:return VK_PRIOR;case 121:return VK_NEXT;case 117:return VK_DELETE;
    case 123:return VK_LEFT;case 124:return VK_RIGHT;case 125:return VK_DOWN;case 126:return VK_UP;case 109:return VK_F10;case 103:return VK_F11;case 43:return VK_OEM_COMMA;
    }
    NSString* s=e.charactersIgnoringModifiers.uppercaseString;
    if(!s.length)return 0;
    const auto c=[s characterAtIndex:0];
    return (c>='A' && c<='Z') || (c>='0' && c<='9')?c:0;
}
// A quick tap is over before its message is read. Keep Command and Shift with it,
// where Windows has the scan code.
constexpr LPARAM keyFlags=1<<24;
LPARAM keyData(NSEventModifierFlags f){return 1|keyFlags|LPARAM(f>>16&0xff)<<16;}
bool keyDown(HWND top,NSEvent* e){
    HWND to=S.focus && alive(S.focus) && root(S.focus)==top?S.focus:top;
    const int k=virtualKey(e);
    const auto f=e.modifierFlags;
    S.keyboardUsed=true;
    // Control-Command-F is the usual way to fill the screen on a Mac.
    if(k=='F' && (f&NSEventModifierFlagCommand) && (f&NSEventModifierFlagControl)){postInput(to,WM_KEYDOWN,VK_F11,1);return true;}
    if(k)postInput(to,(f&NSEventModifierFlagOption) && !(f&NSEventModifierFlagCommand)?WM_SYSKEYDOWN:WM_KEYDOWN,WPARAM(k),keyData(f));
    if(!(f&(NSEventModifierFlagCommand|NSEventModifierFlagControl))){
        auto text=text32(e.characters);
        for(auto c:text)if(c>=32 && c<0xf700 && c!=127)postInput(to,WM_CHAR,WPARAM(c),1);
    }
    return k!=0;
}
void activate(HWND w,bool on){
    if(on){
        if(S.active==w)return;
        if(S.active && alive(S.active) && S.active!=w)activate(S.active,false);
        S.active=w;
        SendMessageW(w,WM_NCACTIVATE,TRUE,0);
        SendMessageW(w,WM_ACTIVATE,WA_ACTIVE,0);
        if(alive(w) && S.active==w){
            auto f=w->lastFocus && alive(w->lastFocus)?w->lastFocus:nullptr;
            if(f && (!S.focus || root(S.focus)!=w))changeFocus(f);
        }
    }else{
        if(S.active!=w)return;
        S.active=nullptr;
        SendMessageW(w,WM_NCACTIVATE,FALSE,0);
        SendMessageW(w,WM_ACTIVATE,WA_INACTIVE,0);
        if(S.focus && alive(S.focus) && root(S.focus)==w){auto keep=S.focus;changeFocus(nullptr,true);w->lastFocus=keep;}
    }
}

// ---- The message loop ----
void wake(){
    if(S.source){CFRunLoopSourceSignal(S.source);CFRunLoopWakeUp(CFRunLoopGetMain());}
}
void uncovered(){
    {std::lock_guard<std::mutex> lock(S.gate);for(auto& m:S.held)S.queue.push_back(m);S.held.clear();}
    wake();
}
// Nobody sees a window that others cover completely, so its animations wait.
// Slower timers, which keep the readings current, go on.
bool resting(const Timer& t){return t.period<1000 && alive(t.window) && root(t.window)->covered;}
double nextDue(){double d=1e18;for(auto& t:S.timers)if(!resting(t))d=std::min(d,t.due);return d;}
void armClock(){
    if(!S.clock)return;
    const double due=nextDue();
    CFRunLoopTimerSetNextFireDate(S.clock,due>1e17?CFAbsoluteTimeGetCurrent()+1e8:CFAbsoluteTimeGetCurrent()+std::max(0.,due-seconds()));
}
bool popQueue(MSG* out){
    std::lock_guard<std::mutex> lock(S.gate);
    while(!S.queue.empty()){
        *out=S.queue.front();S.queue.pop_front();
        S.keys.reset();
        if((out->message==WM_KEYDOWN || out->message==WM_SYSKEYDOWN) && out->lParam&(1<<24))S.keys=NSEventModifierFlags(out->lParam>>16&0xff)<<16;
        if(!out->hwnd)return true;
        if(!S.live.count(out->hwnd))continue;
        // The map draws its next frame only after this one is taken.
        if(out->message==frameMessage && root(out->hwnd)->covered){S.held.push_back(*out);continue;}
        return true;
    }
    return false;
}
bool dueTimer(MSG* out,HWND only=nullptr){
    const double now=seconds();
    Timer* first=nullptr;
    for(auto& t:S.timers)if((!only || t.window==only) && t.due<=now && (!first || t.due<first->due) && !resting(t))first=&t;
    if(!first)return false;
    // Late frames are skipped, never made up for in a burst.
    first->due=std::max(first->due+first->period/1000.,now+first->period/2000.);
    S.keys.reset();
    *out={first->window,WM_TIMER,first->id,LPARAM(first->proc),DWORD(GetTickCount64()),{}};
    return true;
}
// Menus, alerts and window resizing run their own loops inside AppKit. The
// app keeps running underneath them.
void serviceNested(){
    MSG m;
    for(int i=0;i<200 && popQueue(&m);++i)DispatchMessageW(&m);
    for(int i=0;i<4 && dueTimer(&m);++i)DispatchMessageW(&m);
    for(int i=0;i<100;++i){auto w=needsPaint();if(!w)break;SendMessageW(w,WM_PAINT,0,0);if(alive(w))w->update.clear();}
    presentAll();
    armClock();
}
void poke(){
    [NSApp postEvent:[NSEvent otherEventWithType:NSEventTypeApplicationDefined location:NSZeroPoint modifierFlags:0 timestamp:0
                                    windowNumber:0 context:nil subtype:0 data1:0 data2:0] atStart:YES];
}
void serviced(){if(S.waiting)poke();else serviceNested();}
}
namespace mac {
void (*onCommand)(Command)=nullptr;
UINT frameMessage=0;
bool alwaysShown=false;
bool background=false;
void markDirty(HWND w,const RECT& r){add(root(w)->dirty,r);}
std::vector<HWND> topWindows(){return S.tops;}
void* nativeWindow(HWND w){w=root(w);return w && !w->hosts.empty()?(__bridge void*)w->hosts[0].window:nullptr;}
void updatePresence(){
    if(background)return;
    // Once there, the Dock icon stays: with no windows open it is the way back.
    static bool any=false;
    // The desktop widget counts too: a click on the Dock icon is the way back to the main window.
    for(auto t:S.tops)any|=t->visible && (t->ex&WS_EX_LAYERED || !(t->ex&(WS_EX_NOACTIVATE|WS_EX_TOPMOST)));
    const auto want=any?NSApplicationActivationPolicyRegular:NSApplicationActivationPolicyAccessory;
    if(NSApp.activationPolicy!=want)[NSApp setActivationPolicy:want];
}
bool savePicture(HWND w,const std::string& path){
    @autoreleasepool {
        w=root(w);
        if(!w || w->canvas.w<=0)return false;
        auto space=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
        auto cg=CGBitmapContextCreate(w->canvas.px,w->canvas.w,w->canvas.h,8,size_t(w->canvas.pitch)*4,space,
            kCGBitmapByteOrder32Little|uint32_t(w->layered?kCGImageAlphaPremultipliedFirst:kCGImageAlphaNoneSkipFirst));
        // Text boxes are real Mac controls on top of the picture.
        if(!w->hosts.empty())for(NSView* v in w->hosts[0].view.subviews)if(!v.hidden){
            auto rep=[v bitmapImageRepForCachingDisplayInRect:v.bounds];
            [v cacheDisplayInRect:v.bounds toBitmapImageRep:rep];
            const CGFloat k=w->hosts[0].scale;const NSRect f=v.frame;
            CGContextDrawImage(cg,CGRectMake(f.origin.x*k,w->canvas.h-(f.origin.y+f.size.height)*k,f.size.width*k,f.size.height*k),rep.CGImage);
        }
        auto image=CGBitmapContextCreateImage(cg);
        CGContextRelease(cg);CGColorSpaceRelease(space);
        NSData* png=[[[NSBitmapImageRep alloc] initWithCGImage:image] representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
        CGImageRelease(image);
        return [png writeToFile:@(path.c_str()) atomically:YES];
    }
}
// Clicks and keys for the tests, one per line. Points are pixels in the front window.
void script(const std::string& text,const std::string& folder){
    auto lines=std::make_shared<std::deque<std::string>>();
    for(size_t at=0;at<text.size();){auto end=text.find('\n',at);if(end==std::string::npos)end=text.size();lines->push_back(text.substr(at,end-at));at=end+1;}
    S.scripted=true;
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Warc-retain-cycles"
    __block void (^next)(void)=nil;
    next=^{
        if(lines->empty()){next=nil;return;}
        auto line=lines->front();lines->pop_front();
        char verb[16]{};int x=0,y=0,n=0;double wait=.06;
        sscanf(line.c_str(),"%15s",verb);
        const std::string rest=line.size()>strlen(verb)+1?line.substr(strlen(verb)+1):"";
        sscanf(rest.c_str(),"%d %d %d",&x,&y,&n);
        HWND top=nullptr;
        if(S.active)top=S.active;
        else for(auto t:S.tops)if(t->visible && !(t->ex&WS_EX_LAYERED)){top=t;break;}
        std::string v=verb;
        if(top && !top->hosts.empty()){
            auto win=top->hosts[0].window;const CGFloat k=top->hosts[0].scale;
            const NSPoint p=NSMakePoint(x/k,(top->rect.bottom-top->rect.top-y)/k);
            auto mouse=[&](NSEventType type,int clicks){
                S.scriptAt={top->rect.left+x,top->rect.top+y};
                [NSApp sendEvent:[NSEvent mouseEventWithType:type location:p modifierFlags:0 timestamp:NSProcessInfo.processInfo.systemUptime windowNumber:win.windowNumber
                    context:nil eventNumber:0 clickCount:clicks pressure:1]];
            };
            auto key=[&](NSString* c,unsigned short code,NSEventModifierFlags f){
                for(auto t:{NSEventTypeKeyDown,NSEventTypeKeyUp})[NSApp sendEvent:[NSEvent keyEventWithType:t location:NSZeroPoint modifierFlags:f timestamp:0
                    windowNumber:win.windowNumber context:nil characters:c charactersIgnoringModifiers:c isARepeat:NO keyCode:code]];
            };
            if(v=="move")pointer(top,[NSEvent mouseEventWithType:NSEventTypeMouseMoved location:p modifierFlags:0 timestamp:0 windowNumber:win.windowNumber context:nil eventNumber:0 clickCount:0 pressure:0],WM_MOUSEMOVE),S.scriptAt={top->rect.left+x,top->rect.top+y};
            else if(v=="down"){pressed=1;mouse(NSEventTypeLeftMouseDown,1);}
            else if(v=="drag")mouse(NSEventTypeLeftMouseDragged,1);
            else if(v=="up"){pressed=0;mouse(NSEventTypeLeftMouseUp,1);}
            else if(v=="click"){pressed=1;mouse(NSEventTypeLeftMouseDown,1);pressed=0;mouse(NSEventTypeLeftMouseUp,1);}
            else if(v=="hwheel"){
                S.scriptAt={top->rect.left+x,top->rect.top+y};
                postInput(childAt(top,{x,y}),WM_MOUSEHWHEEL,MAKEWPARAM(0,n),MAKELPARAM(int(S.scriptAt.x),int(S.scriptAt.y)));
            }
            else if(v=="wheel"){
                S.scriptAt={top->rect.left+x,top->rect.top+y};
                auto o=childAt(top,{x,y});
                postInput(o,WM_MOUSEWHEEL,MAKEWPARAM(0,n),MAKELPARAM(int(S.scriptAt.x),int(S.scriptAt.y)));
            }else if(v=="type"){
                if(auto e=(NSTextView*)([win.firstResponder isKindOfClass:NSTextView.class]?win.firstResponder:nil))[e insertText:@(rest.c_str()) replacementRange:e.selectedRange];
                else for(char c:rest)key([NSString stringWithFormat:@"%c",c],0,0);
            }else if(v=="key"){
                static const std::map<std::string,std::pair<unsigned short,unichar>> keys{{"return",{36,13}},{"escape",{53,27}},{"tab",{48,9}},{"up",{126,0xf700}},{"down",{125,0xf701}},
                    {"left",{123,0xf702}},{"right",{124,0xf703}},{"f11",{103,0xf70e}},{"space",{49,32}},{"pagedown",{121,0xf72d}},{"home",{115,0xf729}}};
                if(auto it=keys.find(rest);it!=keys.end())key([NSString stringWithCharacters:&it->second.second length:1],it->second.first,0);
            }else if(v=="cmd")key(@(rest.c_str()),0,NSEventModifierFlagCommand);
            else if(v=="size")SetWindowPos(top,nullptr,0,0,x,y,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
        }
        if(v=="wait")wait=atof(rest.c_str());
        else if(v=="show")[NSApp unhide:nil];
        else if(v=="menu" && onCommand)onCommand(Command(x));
        else if(v=="pic"){
            int i=0;
            presentAll();
            for(auto w:std::vector<HWND>(S.tops))if(IsWindowVisible(w)){savePicture(w,folder+"/"+rest+(i?"-"+std::to_string(i+1):"")+".png");++i;}
        }
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW,int64_t(wait*1e9)),dispatch_get_main_queue(),next);
    };
    next();
#pragma clang diagnostic pop
}
// Nothing goes in the menu bar. What the Windows icon offers is in the app menu
// and in the Dock icon's menu, which ask for the same menu through this.
static NOTIFYICONDATAW options;
static void showOptions(){
    if(!options.hWnd || !IsWindow(options.hWnd))return;
    POINT p;GetCursorPos(&p);
    PostMessageW(options.hWnd,options.uCallbackMessage,WPARAM(DWORD(MAKELPARAM(int(p.x),int(p.y)))),MAKELPARAM(int(WM_CONTEXTMENU),int(options.uID)));
}
static NSMenuItem* entry(NSMenu* menu,NSString* title,SEL action,NSString* key,NSInteger tag=0,id target=nil){
    auto item=[menu addItemWithTitle:title action:action keyEquivalent:key];
    item.target=target;item.tag=tag;
    return item;
}
void startApplication(){
    if(helper)return;
    [NSApplication sharedApplication];
    helper=[RelayApplication new];
    NSApp.delegate=helper;
    [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
    auto bar=[NSMenu new];
    auto section=[&](NSString* title){
        auto item=[bar addItemWithTitle:title action:nil keyEquivalent:@""];
        auto menu=[[NSMenu alloc] initWithTitle:title];item.submenu=menu;return menu;
    };
    auto app=section(@"INTMON");
    entry(app,@"About INTMON",@selector(command:),@"",NSInteger(Command::About),helper);
    [app addItem:NSMenuItem.separatorItem];
    entry(app,@"Settings…",@selector(command:),@",",NSInteger(Command::Settings),helper);
    entry(app,@"Screensaver",@selector(command:),@"",NSInteger(Command::Saver),helper);
    entry(app,@"More Options…",@selector(command:),@"",NSInteger(Command::Options),helper);
    [app addItem:NSMenuItem.separatorItem];
    entry(app,@"Hide INTMON",@selector(hide:),@"h");
    entry(app,@"Hide Others",@selector(hideOtherApplications:),@"h").keyEquivalentModifierMask=NSEventModifierFlagCommand|NSEventModifierFlagOption;
    entry(app,@"Show All",@selector(unhideAllApplications:),@"");
    [app addItem:NSMenuItem.separatorItem];
    entry(app,@"Quit INTMON",@selector(command:),@"q",NSInteger(Command::Quit),helper);
    auto edit=section(@"Edit");
    entry(edit,@"Cut",@selector(cut:),@"x");entry(edit,@"Copy",@selector(copy:),@"c");
    entry(edit,@"Paste",@selector(paste:),@"v");entry(edit,@"Select All",@selector(selectAll:),@"a");
    auto window=section(@"Window");
    entry(window,@"Open Window",@selector(command:),@"0",NSInteger(Command::Map),helper);
    entry(window,@"Close",@selector(performClose:),@"w");
    entry(window,@"Minimize",@selector(performMiniaturize:),@"m");
    entry(window,@"Full View",@selector(command:),@"f",NSInteger(Command::Full),helper).keyEquivalentModifierMask=NSEventModifierFlagCommand|NSEventModifierFlagControl;
    NSApp.mainMenu=bar;NSApp.windowsMenu=window;
    CFRunLoopSourceContext ctx{};ctx.perform=[](void*){serviced();};
    S.source=CFRunLoopSourceCreate(nullptr,0,&ctx);
    CFRunLoopAddSource(CFRunLoopGetMain(),S.source,kCFRunLoopCommonModes);
    S.clock=CFRunLoopTimerCreateWithHandler(nullptr,CFAbsoluteTimeGetCurrent()+1e8,1e8,0,0,^(CFRunLoopTimerRef){if(!S.waiting)serviceNested();});
    CFRunLoopAddTimer(CFRunLoopGetMain(),S.clock,kCFRunLoopCommonModes);
    [NSNotificationCenter.defaultCenter addObserverForName:NSApplicationDidChangeScreenParametersNotification object:nil queue:nil usingBlock:^(NSNotification*){
        for(auto t:std::vector<HWND>(S.tops))if(alive(t)){
            // Bring back windows that were on a display that is gone.
            auto list=displays();RECT o;bool on=false;
            for(auto& d:list)on|=IntersectRect(&o,&d.area,&t->rect);
            if(!on && !list.empty() && t->visible && !(t->ex&WS_EX_LAYERED))SetWindowPos(t,nullptr,int(list[0].work.left),int(list[0].work.top),0,0,SWP_NOSIZE|SWP_NOZORDER);
            PostMessageW(t,WM_DISPLAYCHANGE,32,0);
        }
    }];
    [NSWorkspace.sharedWorkspace.notificationCenter addObserverForName:NSWorkspaceDidWakeNotification object:nil queue:nil usingBlock:^(NSNotification*){
        for(auto t:S.tops)PostMessageW(t,WM_POWERBROADCAST,PBT_APMRESUMEAUTOMATIC,0);
    }];
    [NSApp finishLaunching];
}
}

@implementation RelayWindow
- (BOOL)canBecomeKeyWindow{return hwnd && !(hwnd->ex&WS_EX_NOACTIVATE);}
- (BOOL)canBecomeMainWindow{return hwnd && !(hwnd->ex&(WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW));}
// The app decides where its window goes, including over the menu bar in Full View.
- (NSRect)constrainFrameRect:(NSRect)r toScreen:(NSScreen*)s{return r;}
- (void)performClose:(id)sender{if(hwnd)PostMessageW(hwnd,WM_CLOSE,0,0);}
- (void)performMiniaturize:(id)sender{if(hwnd && (hwnd->style&WS_MINIMIZEBOX))ShowWindow(hwnd,SW_MINIMIZE);}
- (void)cancelOperation:(id)sender{}
- (BOOL)windowShouldClose:(NSWindow*)w{if(hwnd)PostMessageW(hwnd,WM_CLOSE,0,0);return NO;}
- (void)windowWillEnterFullScreen:(NSNotification*)n{
    if(!hwnd)return;
    if(!hwnd->zoomed && !hwnd->fullScreen)hwnd->normal=hwnd->rect;
    hwnd->fullScreen=true;
}
- (void)windowDidFailToEnterFullScreen:(NSWindow*)w{if(hwnd){hwnd->fullScreen=false;resized(hwnd,SIZE_RESTORED);placeButtons(hwnd);}}
- (void)windowDidEnterFullScreen:(NSNotification*)n{[self follow];}
- (void)windowWillExitFullScreen:(NSNotification*)n{if(hwnd)hwnd->fullScreen=false;}
- (void)windowDidExitFullScreen:(NSNotification*)n{
    if(!hwnd)return;
    [self follow];resized(hwnd,SIZE_RESTORED);invalidate(hwnd,nullptr,true,1);placeButtons(hwnd);
}
- (void)windowDidBecomeKey:(NSNotification*)n{if(hwnd){activate(hwnd,true);placeButtons(hwnd);}}
- (void)windowDidResignKey:(NSNotification*)n{if(hwnd && alive(hwnd))activate(hwnd,false);}
- (void)windowDidMiniaturize:(NSNotification*)n{
    if(!hwnd)return;
    hwnd->iconic=true;SendMessageW(hwnd,WM_SIZE,SIZE_MINIMIZED,0);
}
- (void)windowDidDeminiaturize:(NSNotification*)n{
    if(!hwnd)return;
    hwnd->iconic=false;resized(hwnd,hwnd->zoomed?SIZE_MAXIMIZED:SIZE_RESTORED);placeButtons(hwnd);
    invalidate(hwnd,nullptr,true,1);hwnd->dirty.assign(1,whole(hwnd));wake();
}
- (void)windowDidChangeOcclusionState:(NSNotification*)n{
    if(!hwnd || hwnd->hosts.size()>1)return;
    // Nothing is painted while other windows cover all of it.
    hwnd->covered=!alwaysShown && !(self.occlusionState&NSWindowOcclusionStateVisible);
    if(!hwnd->covered)uncovered();
}
- (void)follow{
    if(!hwnd || hwnd->moving || hwnd->hosts.size()!=1 || hwnd->iconic)return;
    auto list=displays();if(list.empty())return;
    size_t at=0;for(size_t i=0;i<list.size();++i)if(list[i].screen==self.screen)at=i;
    auto& d=list[at];
    const NSRect c=[self contentRectForFrameRect:self.frame],f=d.screen.frame;
    RECT r;r.left=d.area.left+std::lround((c.origin.x-f.origin.x)*d.scale);r.top=d.area.top+std::lround((NSMaxY(f)-NSMaxY(c))*d.scale);
    r.right=r.left+std::lround(c.size.width*d.scale);r.bottom=r.top+std::lround(c.size.height*d.scale);
    auto w=hwnd;
    if(EqualRect(&r,&w->rect))return;
    const bool size=r.right-r.left!=w->rect.right-w->rect.left || r.bottom-r.top!=w->rect.bottom-w->rect.top;
    w->rect=r;
    const UINT dpi=d.dpi();
    if(dpi!=w->dpi){
        w->dpi=dpi;w->hosts[0].scale=d.scale;
        SendMessageW(w,WM_DPICHANGED,MAKEWPARAM(int(dpi),int(dpi)),LPARAM(&r));
        if(!alive(w))return;
    }
    if(size && alive(w)){
        w->zoomed=false;
        resized(w,SIZE_RESTORED);
        invalidate(w,nullptr,true,1);placeFields(w);
        serviceNested();[self invalidateShadow];
    }
    [NSObject cancelPreviousPerformRequestsWithTarget:helper];
    [helper performSelector:@selector(settle:) withObject:self afterDelay:.35];
}
- (void)windowDidMove:(NSNotification*)n{[self follow];}
- (void)windowDidResize:(NSNotification*)n{[self follow];if(hwnd && alive(hwnd))placeButtons(hwnd);}
- (void)windowDidChangeBackingProperties:(NSNotification*)n{[self follow];}
- (void)windowWillStartLiveResize:(NSNotification*)n{
    if(!hwnd || hwnd->hosts.empty())return;
    MINMAXINFO info{};info.ptMinTrackSize={100,100};
    SendMessageW(hwnd,WM_GETMINMAXINFO,0,LPARAM(&info));
    const CGFloat k=hwnd->hosts[0].scale;
    self.contentMinSize=NSMakeSize(info.ptMinTrackSize.x/k,info.ptMinTrackSize.y/k);
    SendMessageW(hwnd,WM_ENTERSIZEMOVE,0,0);
}
- (void)windowDidEndLiveResize:(NSNotification*)n{if(hwnd){placeFields(hwnd);SendMessageW(hwnd,WM_EXITSIZEMOVE,0,0);}}
@end

@implementation RelayView
- (BOOL)isFlipped{return YES;}
- (BOOL)wantsUpdateLayer{return YES;}
- (void)updateLayer{}
- (BOOL)acceptsFirstMouse:(NSEvent*)e{return YES;}
// Clicking a picture must not take the caret out of a text box by itself.
- (BOOL)acceptsFirstResponder{return taking || !self.window.firstResponder || self.window.firstResponder==self.window || self.window.firstResponder==self;}
- (BOOL)mouseDownCanMoveWindow{return NO;}
- (void)updateTrackingAreas{
    [super updateTrackingAreas];
    for(NSTrackingArea* a in self.trackingAreas)[self removeTrackingArea:a];
    [self addTrackingArea:[[NSTrackingArea alloc] initWithRect:NSZeroRect options:NSTrackingMouseMoved|NSTrackingMouseEnteredAndExited|NSTrackingActiveAlways|NSTrackingInVisibleRect|NSTrackingCursorUpdate owner:self userInfo:nil]];
}
- (void)cursorUpdate:(NSEvent*)e{}
- (void)mouseMoved:(NSEvent*)e{
    if(!hwnd)return;
    // A covered window hears moves too. Only the front one under the pointer answers.
    if(!S.scripted && !S.capture && [NSWindow windowNumberAtPoint:NSEvent.mouseLocation belowWindowWithWindowNumber:0]!=self.window.windowNumber)return;
    pointer(hwnd,e,WM_MOUSEMOVE);
}
- (void)mouseDragged:(NSEvent*)e{pointer(hwnd,e,WM_MOUSEMOVE);}
- (void)rightMouseDragged:(NSEvent*)e{pointer(hwnd,e,WM_MOUSEMOVE);}
- (void)mouseExited:(NSEvent*)e{
    if(S.tracked && alive(S.tracked) && root(S.tracked)==hwnd && !S.capture)postInput(S.tracked,WM_MOUSELEAVE,0,0);
    S.tracked=S.hot=nullptr;
}
- (void)mouseDown:(NSEvent*)e{pointer(hwnd,e,e.modifierFlags&NSEventModifierFlagControl?WM_RBUTTONDOWN:WM_LBUTTONDOWN);}
- (void)mouseUp:(NSEvent*)e{pointer(hwnd,e,e.modifierFlags&NSEventModifierFlagControl?WM_RBUTTONUP:WM_LBUTTONUP);}
- (void)rightMouseDown:(NSEvent*)e{pointer(hwnd,e,WM_RBUTTONDOWN);}
- (void)rightMouseUp:(NSEvent*)e{pointer(hwnd,e,WM_RBUTTONUP);}
- (void)otherMouseDown:(NSEvent*)e{pointer(hwnd,e,e.buttonNumber==2?WM_MBUTTONDOWN:WM_XBUTTONDOWN);}
- (void)scrollWheel:(NSEvent*)e{
    const double unit=e.hasPreciseScrollingDeltas?2.4:40;
    auto turn=[&](double& rest,double by,UINT m){
        if((by>0)!=(rest>0))rest=0;
        rest+=std::clamp(by*unit,-1200.,1200.);
        const int n=int(rest);rest-=n;
        if(n)pointer(hwnd,e,m,MAKEWPARAM(0,n));
    };
    // One direction at a time, whichever the fingers mean.
    if(std::abs(e.scrollingDeltaX)>std::abs(e.scrollingDeltaY))turn(S.wheelX,-e.scrollingDeltaX,WM_MOUSEHWHEEL);
    else turn(S.wheelY,e.scrollingDeltaY,WM_MOUSEWHEEL);
}
- (void)magnifyWithEvent:(NSEvent*)e{
    if(int n=int(std::lround(e.magnification*700)))pointer(hwnd,e,WM_MOUSEWHEEL,MAKEWPARAM(0,n));
}
- (void)keyDown:(NSEvent*)e{if(hwnd)keyDown(hwnd,e);}
- (void)doCommandBySelector:(SEL)s{}
- (void)controlTextDidChange:(NSNotification*)n{
    auto f=(RelayField*)n.object;
    if(!f->hwnd || !alive(f->hwnd))return;
    auto w=f->hwnd;
    NSString* s=f.stringValue;
    if(w->style&ES_NUMBER)s=[[s componentsSeparatedByCharactersInSet:[NSCharacterSet characterSetWithCharactersInString:@"0123456789"].invertedSet] componentsJoinedByString:@""];
    if(NSInteger(s.length)>w->c.limit)s=[s substringToIndex:NSUInteger(w->c.limit)];
    if(![s isEqualToString:f.stringValue])f.stringValue=s;
    w->text=text32(s);
    notify(w,EN_CHANGE);
}
- (BOOL)control:(NSControl*)c textView:(NSTextView*)t doCommandBySelector:(SEL)s{
    auto w=((RelayField*)c)->hwnd;
    int k=0;
    if(s==@selector(insertNewline:))k=VK_RETURN;
    else if(s==@selector(cancelOperation:))k=VK_ESCAPE;
    else if(s==@selector(moveUp:))k=VK_UP;
    else if(s==@selector(moveDown:))k=VK_DOWN;
    else if(s==@selector(insertTab:) || s==@selector(insertBacktab:))k=VK_TAB;
    else if(s==@selector(scrollPageUp:) || s==@selector(pageUp:))k=VK_PRIOR;
    else if(s==@selector(scrollPageDown:) || s==@selector(pageDown:))k=VK_NEXT;
    if(!k || !w)return NO;
    S.keyboardUsed=true;
    postInput(w,WM_KEYDOWN,WPARAM(k),1);
    return YES;
}
@end
@implementation RelayFieldCell
- (NSRect)middle:(NSRect)r{
    const CGFloat h=[super cellSizeForBounds:r].height;
    r=NSInsetRect(r,4,0); // The same small margin as on Windows.
    if(h<r.size.height){r.origin.y+=std::floor((r.size.height-h)*.5);r.size.height=h;}
    return r;
}
- (NSRect)drawingRectForBounds:(NSRect)r{return [super drawingRectForBounds:[self middle:r]];}
- (void)selectWithFrame:(NSRect)r inView:(NSView*)v editor:(NSText*)t delegate:(id)d start:(NSInteger)a length:(NSInteger)n{
    [super selectWithFrame:[self middle:r] inView:v editor:t delegate:d start:a length:n];
}
- (void)editWithFrame:(NSRect)r inView:(NSView*)v editor:(NSText*)t delegate:(id)d event:(NSEvent*)e{
    [super editWithFrame:[self middle:r] inView:v editor:t delegate:d event:e];
}
@end
@implementation RelayField
+ (Class)cellClass{return RelayFieldCell.class;}
- (BOOL)becomeFirstResponder{
    const BOOL ok=[super becomeFirstResponder];
    if(ok && hwnd && alive(hwnd)){
        if(auto t=(NSTextView*)self.currentEditor)t.insertionPointColor=self.textColor;
        changeFocus(hwnd,true);
    }
    return ok;
}
@end

@implementation RelayApplication
- (void)command:(NSMenuItem*)item{
    if(Command(item.tag)==Command::Options){showOptions();return;}
    if(Command(item.tag)==Command::Full){
        if(S.active && alive(S.active))postInput(S.focus && alive(S.focus)?S.focus:S.active,WM_KEYDOWN,VK_F11,1);
        return;
    }
    if(onCommand)onCommand(Command(item.tag));
}
- (BOOL)validateMenuItem:(NSMenuItem*)item{return YES;}
- (void)pick:(NSMenuItem*)item{picked=item.tag;}
- (void)settle:(RelayWindow*)w{
    if(w->hwnd && alive(w->hwnd) && !w.inLiveResize && !NSEvent.pressedMouseButtons)PostMessageW(w->hwnd,WM_EXITSIZEMOVE,0,0);
    else if(w->hwnd && alive(w->hwnd))[self performSelector:@selector(settle:) withObject:w afterDelay:.35];
}
- (BOOL)applicationShouldHandleReopen:(NSApplication*)a hasVisibleWindows:(BOOL)any{if(onCommand)onCommand(Command::Map);return NO;}
- (NSApplicationTerminateReply)applicationShouldTerminate:(NSApplication*)a{
    // Logging out or shutting down. Settings are saved the way Windows asks for it.
    for(auto t:std::vector<HWND>(S.tops))if(alive(t))SendMessageW(t,WM_ENDSESSION,TRUE,0);
    _exit(0);
}
- (NSMenu*)applicationDockMenu:(NSApplication*)a{
    auto menu=[NSMenu new];
    entry(menu,@"Open Window",@selector(command:),@"",NSInteger(Command::Map),self);
    entry(menu,@"Screensaver",@selector(command:),@"",NSInteger(Command::Saver),self);
    entry(menu,@"Settings…",@selector(command:),@"",NSInteger(Command::Settings),self);
    entry(menu,@"More Options…",@selector(command:),@"",NSInteger(Command::Options),self);
    return menu;
}
@end

// ---- Messages ----
LRESULT DefSubclassProc(HWND w,UINT m,WPARAM a,LPARAM b){
    if(w->level>0 && w->level<=w->subs.size()){
        const size_t i=--w->level;auto s=w->subs[i];
        auto r=s.proc(w,m,a,b,s.id,s.ref);
        w->level=i+1;
        return r;
    }
    return w->proc?w->proc(w,m,a,b):DefWindowProcW(w,m,a,b);
}
bool SetWindowSubclass(HWND w,SUBCLASSPROC p,UINT_PTR id,DWORD_PTR ref){
    for(auto& s:w->subs)if(s.proc==p && s.id==id){s.ref=ref;return true;}
    w->subs.push_back({p,id,ref});return true;
}
bool RemoveWindowSubclass(HWND w,SUBCLASSPROC p,UINT_PTR id){
    for(size_t i=0;i<w->subs.size();++i)if(w->subs[i].proc==p && w->subs[i].id==id){w->subs.erase(w->subs.begin()+long(i));return true;}
    return false;
}
LRESULT SendMessageW(HWND w,UINT m,WPARAM a,LPARAM b){return alive(w)?call(w,m,a,b):0;}
LRESULT SendDlgItemMessageW(HWND w,int id,UINT m,WPARAM a,LPARAM b){return SendMessageW(GetDlgItem(w,id),m,a,b);}
LRESULT SendMessageTimeoutW(HWND w,UINT m,WPARAM a,LPARAM b,UINT,UINT,DWORD_PTR* out){auto r=SendMessageW(w,m,a,b);if(out)*out=DWORD_PTR(r);return 1;}
bool PostMessageW(HWND w,UINT m,WPARAM a,LPARAM b){
    {
        std::lock_guard<std::mutex> lock(S.gate);
        if(w && !S.live.count(w))return false;
        S.queue.push_back({w,m,a,b,DWORD(GetTickCount64()),{}});
    }
    // The main loop looks again by itself after each message.
    if(!pthread_main_np() || !S.pumping || S.modal)wake();
    return true;
}
void PostQuitMessage(int code){S.quit=true;S.code=code;wake();}
bool PeekMessageW(MSG* out,HWND w,UINT low,UINT high,UINT remove){
    if(w || low || high){
        // Just one kind of message, or those of one window.
        auto wanted=[&](HWND to,UINT m){return (!w || to==w) && ((!low && !high) || (m>=low && m<=high));};
        {
            std::lock_guard<std::mutex> lock(S.gate);
            auto at=std::find_if(S.queue.begin(),S.queue.end(),[&](const MSG& m){return wanted(m.hwnd,m.message) && (!m.hwnd || S.live.count(m.hwnd));});
            if(at!=S.queue.end()){*out=*at;if(remove)S.queue.erase(at);return true;}
        }
        return remove && wanted(w,WM_TIMER) && dueTimer(out,w);
    }
    if(!remove){std::lock_guard<std::mutex> lock(S.gate);if(S.queue.empty())return false;*out=S.queue.front();return true;}
    return popQueue(out) || dueTimer(out);
}
namespace {
struct Pump {bool was=S.pumping;Pump(){S.pumping=true;}~Pump(){S.pumping=was;}};
struct Modal {Modal(){++S.modal;armClock();presentAll();}~Modal(){--S.modal;}};
void send(NSEvent* e){
    const bool was=std::exchange(S.pumping,false);
    if(e.type==NSEventTypeLeftMouseDown)armClock(); // It may start a drag or a resize.
    [NSApp sendEvent:e];
    S.pumping=was;
}
}
int GetMessageW(MSG* out,HWND,UINT,UINT){
    startApplication();
    for(;;){
        if(popQueue(out))return 1;
        if(S.quit){S.quit=false;*out={nullptr,WM_QUIT,WPARAM(S.code),0,0,{}};return 0;}
        @autoreleasepool {
            while(NSEvent* e=[NSApp nextEventMatchingMask:NSEventMaskAny untilDate:nil inMode:NSDefaultRunLoopMode dequeue:YES]){
                send(e);
                std::lock_guard<std::mutex> lock(S.gate);
                if(!S.queue.empty())break;
            }
        }
        if(popQueue(out))return 1;
        if(S.quit)continue;
        if(auto w=needsPaint()){*out={w,WM_PAINT,0,0,DWORD(GetTickCount64()),{}};return 1;}
        for(auto t:S.tops){
            std::function<void(HWND)> bars=[&](HWND w){if(w->bar.wanted)drawBar(w);for(auto k:w->kids)bars(k);};
            if(t->visible)bars(t);
        }
        if(dueTimer(out)){
            // Show a finished frame before starting on the next one.
            presentAll();return 1;
        }
        presentAll();
        @autoreleasepool {
            const double due=nextDue();
            armClock();
            S.waiting=true;
            {std::lock_guard<std::mutex> lock(S.gate);if(!S.queue.empty()){S.waiting=false;continue;}}
            NSEvent* e=[NSApp nextEventMatchingMask:NSEventMaskAny untilDate:due>1e17?NSDate.distantFuture:[NSDate dateWithTimeIntervalSinceNow:std::max(0.,due-seconds())]
                                             inMode:NSDefaultRunLoopMode dequeue:YES];
            S.waiting=false;
            if(e && e.type!=NSEventTypeApplicationDefined)send(e);
        }
    }
}
bool TranslateMessage(const MSG*){return true;} // Letters are already queued behind their key.
LRESULT DispatchMessageW(const MSG* m){
    Pump pump;
    if(!m->hwnd || !alive(m->hwnd))return 0;
    if(m->message==WM_TIMER && m->lParam){reinterpret_cast<TIMERPROC>(m->lParam)(m->hwnd,WM_TIMER,m->wParam,m->time);return 0;}
    @autoreleasepool {
        auto r=call(m->hwnd,m->message,m->wParam,m->lParam);
        // A window that ignores WM_PAINT must not be asked forever.
        if(m->message==WM_PAINT && alive(m->hwnd))m->hwnd->update.clear();
        return r;
    }
}
UINT RegisterWindowMessageW(LPCWSTR){return S.nextMessage++;}
UINT_PTR SetTimer(HWND w,UINT_PTR id,UINT ms,TIMERPROC proc){
    if(!alive(w))return 0;
    // Windows' own window timers come about 64 times a second at the most. The
    // map's motion timers ask for less, and a fast Mac screen can use it.
    const UINT period=ms<=10?8u:std::max(16u,ms);
    const double due=seconds()+period/1000.;
    for(auto& t:S.timers)if(t.window==w && t.id==id){t={w,id,period,due,proc};if(!S.waiting)armClock();return id;}
    S.timers.push_back({w,id,period,due,proc});
    if(!S.waiting)armClock();
    return id?id:1;
}
bool KillTimer(HWND w,UINT_PTR id){
    for(size_t i=0;i<S.timers.size();++i)if(S.timers[i].window==w && S.timers[i].id==id){
        S.timers.erase(S.timers.begin()+long(i));
        std::lock_guard<std::mutex> lock(S.gate);
        std::erase_if(S.queue,[&](auto& m){return m.hwnd==w && m.message==WM_TIMER && m.wParam==id;});
        return true;
    }
    return false;
}

// ---- Built-in controls ----
namespace {
UINT itemState(HWND w){
    UINT s=0;
    if(!IsWindowEnabled(w))s|=ODS_DISABLED;
    if(S.focus==w){s|=ODS_FOCUS;if(!S.keyboardUsed)s|=ODS_NOFOCUSRECT;}
    if(w->c.down)s|=ODS_SELECTED;
    return s;
}
HBRUSH colors(HWND w,HDC dc,UINT m){
    SetTextColor(dc,RGB(237,238,241));SetBkColor(dc,RGB(39,41,47));SetBkMode(dc,TRANSPARENT);
    if(w->c.font)SelectObject(dc,w->c.font);
    return w->parent?HBRUSH(SendMessageW(w->parent,m,WPARAM(dc),LPARAM(w))):nullptr;
}
void drawItem(HWND w,HDC dc,UINT type,UINT index,RECT r,UINT state,LPARAM data=0){
    DRAWITEMSTRUCT d{type,UINT(w->id),index,ODA_DRAWENTIRE,state,w,dc,r,ULONG_PTR(data)};
    if(w->parent)SendMessageW(w->parent,WM_DRAWITEM,w->id,LPARAM(&d));
}
int listBar(HWND w){
    auto& c=w->c;const int h=int(w->rect.bottom-w->rect.top);
    return c.row>0 && int(c.items.size())*c.row>h?px(w,12):0;
}
int listFit(HWND w){return std::max(1,int(w->rect.bottom-w->rect.top)/std::max(1,w->c.row));}
void listShow(HWND w,int i){
    auto& c=w->c;const int fit=listFit(w);
    if(i>=0){if(i<c.top)c.top=i;else if(i>=c.top+fit)c.top=i-fit+1;}
    c.top=std::clamp(c.top,0,std::max(0,int(c.items.size())-fit));
    InvalidateRect(w,nullptr,FALSE);
}
void trackRects(HWND w,RECT* channel,RECT* thumb){
    auto r=whole(w);auto& c=w->c;
    const LONG in=px(w,9),mid=px(w,12);
    RECT ch{in,mid-px(w,2),r.right-in,mid+px(w,2)};
    const double at=c.high>c.low?double(c.pos-c.low)/(c.high-c.low):0;
    const LONG x=ch.left+LONG(std::lround((ch.right-ch.left)*at));
    if(channel)*channel=ch;
    if(thumb)*thumb={x-px(w,6),mid-px(w,10),x+px(w,6),mid+px(w,10)};
}
void trackMove(HWND w,int pos,int code){
    auto& c=w->c;pos=std::clamp(pos,c.low,c.high);
    if(pos==c.pos)return;
    c.pos=pos;InvalidateRect(w,nullptr,FALSE);
    if(w->parent)SendMessageW(w->parent,WM_HSCROLL,MAKEWPARAM(code,pos),LPARAM(w));
}
void comboPick(HWND w,int i){
    auto& c=w->c;
    c.current=i;InvalidateRect(w,nullptr,FALSE);
    c.dropped=true;notify(w,CBN_SELCHANGE);
    if(!alive(w))return;
    c.dropped=false;notify(w,CBN_SELENDOK);
}
void comboOpen(HWND w){
    auto& c=w->c;
    if(c.items.empty() || c.dropped)return;
    @autoreleasepool {
        NSMenu* menu=[NSMenu new];menu.autoenablesItems=NO;
        menu.appearance=[NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
        for(size_t i=0;i<c.items.size();++i){
            auto item=[menu addItemWithTitle:ns(c.items[i]) action:@selector(pick:) keyEquivalent:@""];
            item.target=helper;item.tag=NSInteger(i)+1;item.state=int(i)==c.current?NSControlStateValueOn:NSControlStateValueOff;
        }
        auto top=root(w);if(top->hosts.empty())return;
        auto o=offset(w);auto& h=top->hosts[0];
        menu.minimumWidth=(w->rect.right-w->rect.left)/h.scale;
        picked=0;c.dropped=true;
        ++S.modal;armClock();presentAll();
        [menu popUpMenuPositioningItem:c.current>=0?[menu itemAtIndex:c.current]:nil atLocation:NSMakePoint(o.x/h.scale,(o.y+px(w,4))/h.scale) inView:h.view];
        --S.modal;
        if(!alive(w))return;
        c.dropped=false;
        if(picked>0)comboPick(w,int(picked)-1);
    }
}
void makeField(HWND w){
    NSRect r=NSMakeRect(0,0,10,10);
    if(w->style&ES_MULTILINE){
        auto scroll=[[NSScrollView alloc] initWithFrame:r];
        auto text=[[NSTextView alloc] initWithFrame:r];
        text.editable=!(w->style&ES_READONLY);text.richText=NO;text.autoresizingMask=NSViewWidthSizable;
        text.verticallyResizable=YES;text.textContainerInset=NSMakeSize(4,6);
        scroll.documentView=text;scroll.hasVerticalScroller=YES;scroll.hidden=YES;
        w->page=scroll;
        return;
    }
    auto f=[[RelayField alloc] initWithFrame:r];
    f->hwnd=w;f.hidden=YES;
    f.bordered=NO;f.bezeled=NO;f.drawsBackground=NO;f.wantsLayer=YES;f.layer.cornerRadius=4;f.focusRingType=NSFocusRingTypeNone;
    f.cell.usesSingleLineMode=YES;f.cell.scrollable=YES;f.cell.wraps=NO;
    f.alignment=(w->style&3)==ES_CENTER?NSTextAlignmentCenter:NSTextAlignmentLeft;
    if(w->style&WS_BORDER){f.layer.borderWidth=1;f.layer.borderColor=[NSColor colorWithWhite:.36 alpha:1].CGColor;}
    f.stringValue=ns(w->text);
    w->field=f;
}
LRESULT controlProc(HWND w,UINT m,WPARAM a,LPARAM b){
    auto& c=w->c;
    POINT p{GET_X_LPARAM(b),GET_Y_LPARAM(b)};
    auto r=whole(w);
    switch(m){
    case WM_CREATE:if(c.kind==Kind::Edit)makeField(w);return 0;
    case WM_NCDESTROY:
        if(w->field){w->field->hwnd=nullptr;w->field.delegate=nil;[w->field removeFromSuperview];w->field=nil;}
        if(w->page){[w->page removeFromSuperview];w->page=nil;}
        return 0;
    case WM_SETFONT:
        c.font=HFONT(a);
        if(c.kind==Kind::List && !c.row && c.font)c.row=int(c.font->face->up+c.font->face->down);
        if(c.kind==Kind::Edit)placeField(w);
        if(b)InvalidateRect(w,nullptr,TRUE);
        return 0;
    case WM_GETFONT:return LRESULT(c.font);
    case WM_ERASEBKGND:return 1;
    case WM_ENABLE:case WM_SETTEXT:
        if(m==WM_SETTEXT){
            w->text=b?reinterpret_cast<LPCWSTR>(b):L"";
            if(w->field){
                w->field.stringValue=ns(w->text);
                notify(w,EN_CHANGE);
            }
            if(w->page)[(NSTextView*)w->page.documentView setString:ns(w->text)];
        }
        if(alive(w)){if(c.kind==Kind::Edit)placeField(w);InvalidateRect(w,nullptr,TRUE);}
        return TRUE;
    case WM_SETFOCUS:
        InvalidateRect(w,nullptr,FALSE);
        if(c.kind==Kind::Button && (w->style&BS_NOTIFY))notify(w,BN_SETFOCUS);
        else if(c.kind==Kind::Combo)notify(w,CBN_SETFOCUS);
        else if(c.kind==Kind::Edit)notify(w,EN_SETFOCUS);
        return 0;
    case WM_KILLFOCUS:
        InvalidateRect(w,nullptr,FALSE);c.down=false;
        if(c.kind==Kind::Edit)notify(w,EN_KILLFOCUS);
        else if(c.kind==Kind::Combo)notify(w,CBN_KILLFOCUS);
        else if(c.kind==Kind::Button && (w->style&BS_NOTIFY))notify(w,BN_KILLFOCUS);
        return 0;
    case WM_QUERYUISTATE:return S.keyboardUsed?0:UISF_HIDEFOCUS;
    case WM_CAPTURECHANGED:c.down=c.grabbed=false;InvalidateRect(w,nullptr,FALSE);return 0;
    case WM_SETCURSOR:break;
    }
    switch(c.kind){
    case Kind::Button:
        switch(m){
        case WM_PAINT:{
            PAINTSTRUCT ps;auto dc=BeginPaint(w,&ps);
            auto back=colors(w,dc,WM_CTLCOLORBTN);
            if((w->style&0xf)==BS_OWNERDRAW)drawItem(w,dc,ODT_BUTTON,0,r,itemState(w));
            else{
                if(back)FillRect(dc,&r,back);
                DrawTextW(dc,w->text.c_str(),-1,&r,DT_SINGLELINE|DT_CENTER|DT_VCENTER);
            }
            EndPaint(w,&ps);return 0;
        }
        case WM_LBUTTONDOWN:case WM_LBUTTONDBLCLK:
            S.keyboardUsed=false;
            changeFocus(w);if(!alive(w))return 0;
            c.down=true;SetCapture(w);InvalidateRect(w,nullptr,FALSE);return 0;
        case WM_MOUSEMOVE:
            if(S.capture==w){const bool in=PtInRect(&r,p);if(in!=c.down){c.down=in;InvalidateRect(w,nullptr,FALSE);}}
            return 0;
        case WM_LBUTTONUP:{
            const bool hit=S.capture==w && c.down;
            if(S.capture==w)ReleaseCapture();
            if(hit && alive(w))notify(w,BN_CLICKED);
            return 0;
        }
        case WM_KEYDOWN:if(a==VK_SPACE)notify(w,BN_CLICKED);return 0;
        case BM_CLICK:notify(w,BN_CLICKED);return 0;
        }
        break;
    case Kind::Static:
        if(m==STM_SETICON){auto old=c.icon;c.icon=HICON(a);InvalidateRect(w,nullptr,TRUE);return LRESULT(old);}
        if((m==WM_LBUTTONDOWN || m==WM_LBUTTONDBLCLK) && (w->style&SS_NOTIFY)){notify(w,m==WM_LBUTTONDOWN?0:1);return 0;}
        if(m==WM_PAINT){
            PAINTSTRUCT ps;auto dc=BeginPaint(w,&ps);
            const DWORD type=w->style&0x1f;
            auto back=colors(w,dc,WM_CTLCOLORSTATIC);
            if(type==SS_OWNERDRAW)drawItem(w,dc,ODT_STATIC,0,r,itemState(w));
            else{
                if(back)FillRect(dc,&r,back);
                if(type==SS_ICON){if(c.icon)DrawIconEx(dc,0,0,c.icon,int(r.right),int(r.bottom),0,nullptr,DI_NORMAL);}
                else{
                    UINT f=type==SS_RIGHT?DT_RIGHT:type==SS_CENTER?DT_CENTER:DT_LEFT;
                    if(w->style&SS_NOPREFIX)f|=DT_NOPREFIX;
                    if(w->style&SS_ENDELLIPSIS)f|=DT_SINGLELINE|DT_END_ELLIPSIS;else f|=DT_WORDBREAK;
                    if(w->style&SS_CENTERIMAGE)f=(f&~UINT(DT_WORDBREAK))|DT_SINGLELINE|DT_VCENTER;
                    DrawTextW(dc,w->text.c_str(),-1,&r,f);
                }
            }
            EndPaint(w,&ps);return 0;
        }
        break;
    case Kind::Edit:
        switch(m){
        case WM_PAINT:{PAINTSTRUCT ps;BeginPaint(w,&ps);EndPaint(w,&ps);return 0;}
        case EM_SETLIMITTEXT:c.limit=a?int(a):32767;return 0;
        case EM_SETCUEBANNER:c.cue=reinterpret_cast<LPCWSTR>(b);placeField(w);return TRUE;
        case EM_SETSEL:
            if(auto t=(NSTextView*)w->field.currentEditor){
                const NSUInteger n=t.string.length;
                const NSUInteger from=std::min<NSUInteger>(NSUInteger(std::max<int>(0,int(a))),n),to=int(b)<0?n:std::min<NSUInteger>(NSUInteger(b),n);
                t.selectedRange=NSMakeRange(std::min(from,to),std::max(from,to)-std::min(from,to));
            }
            return 0;
        }
        break;
    case Kind::List:
        switch(m){
        case LB_ADDSTRING:c.items.push_back(reinterpret_cast<LPCWSTR>(b));InvalidateRect(w,nullptr,TRUE);return LRESULT(c.items.size())-1;
        case LB_RESETCONTENT:c.items.clear();c.current=-1;c.top=0;InvalidateRect(w,nullptr,TRUE);return 0;
        case LB_SETCURSEL:c.current=int(a)>=0 && int(a)<int(c.items.size())?int(a):-1;listShow(w,c.current);return c.current;
        case LB_GETCURSEL:return c.current;
        case LB_GETCOUNT:return LRESULT(c.items.size());
        case LB_GETTOPINDEX:return c.top;
        case LB_SETTOPINDEX:c.top=int(a);listShow(w,-1);return 0;
        case LB_SETITEMHEIGHT:c.row=int(b);return 0;
        case LB_GETITEMRECT:{
            auto out=reinterpret_cast<RECT*>(b);
            if(int(a)<0 || int(a)>=int(c.items.size())){*out={};return LB_ERR;}
            const LONG y=(int(a)-c.top)*c.row;*out={0,y,r.right-listBar(w),y+c.row};return 1;
        }
        case LB_ITEMFROMPOINT:{
            const int i=c.top+int(p.y)/std::max(1,c.row);
            const bool out=p.y<0 || i>=int(c.items.size());
            return MAKELPARAM(std::clamp(i,0,std::max(0,int(c.items.size())-1)),out);
        }
        case WM_PAINT:{
            PAINTSTRUCT ps;auto dc=BeginPaint(w,&ps);
            auto back=colors(w,dc,WM_CTLCOLORLISTBOX);
            FillRect(dc,&r,back?back:HBRUSH(GetStockObject(BLACK_BRUSH)));
            const int side=listBar(w);
            for(int i=c.top;i<int(c.items.size()) && (i-c.top)*c.row<r.bottom;++i){
                RECT row{0,(i-c.top)*c.row,r.right-side,(i-c.top+1)*c.row};
                const UINT state=i==c.current?ODS_SELECTED:0;
                if(w->style&LBS_OWNERDRAWFIXED){
                    const int saved=SaveDC(dc);
                    IntersectClipRect(dc,int(row.left),int(row.top),int(row.right),int(row.bottom));
                    drawItem(w,dc,ODT_LISTBOX,UINT(i),row,state);RestoreDC(dc,saved);
                }else{
                    if(state){SetDCBrushColor(dc,RGB(38,92,118));FillRect(dc,&row,HBRUSH(GetStockObject(DC_BRUSH)));}
                    RECT t=row;t.left+=px(w,8);
                    DrawTextW(dc,c.items[size_t(i)].c_str(),-1,&t,DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX|DT_END_ELLIPSIS);
                }
            }
            if(side){
                const LONG all=LONG(c.items.size())*c.row,size=std::max<LONG>(px(w,24),r.bottom*r.bottom/all),room=r.bottom-size;
                const LONG y=room*c.top/std::max(1,int(c.items.size())-listFit(w));
                RECT grip{r.right-side+px(w,3),y+px(w,2),r.right-px(w,3),y+size-px(w,2)};
                SetDCBrushColor(dc,RGB(94,98,107));FillRect(dc,&grip,HBRUSH(GetStockObject(DC_BRUSH)));
            }
            EndPaint(w,&ps);return 0;
        }
        case WM_LBUTTONDOWN:case WM_LBUTTONDBLCLK:{
            S.keyboardUsed=false;changeFocus(w);
            if(!alive(w))return 0;
            if(listBar(w) && p.x>=r.right-listBar(w)){
                c.grabbed=true;SetCapture(w);
            }else{
                const int i=c.top+int(p.y)/std::max(1,c.row);
                if(i>=0 && i<int(c.items.size())){
                    c.current=i;listShow(w,i);notify(w,LBN_SELCHANGE);
                    if(m==WM_LBUTTONDBLCLK && alive(w))notify(w,LBN_DBLCLK);
                }
                return 0;
            }
            [[fallthrough]];
        }
        case WM_MOUSEMOVE:
            if(c.grabbed){c.top=int(std::clamp<double>(double(p.y)/std::max<LONG>(1,r.bottom),0,1)*std::max(0,int(c.items.size())-listFit(w))+.5);listShow(w,-1);}
            return 0;
        case WM_LBUTTONUP:if(c.grabbed)ReleaseCapture();return 0;
        case WM_MOUSEWHEEL:{
            c.page+=GET_WHEEL_DELTA_WPARAM(a);const int n=c.page/40;c.page%=40;
            if(n){c.top-=n;listShow(w,-1);}
            return 0;
        }
        case WM_KEYDOWN:{
            int i=c.current;const int last=int(c.items.size())-1;
            switch(a){
            case VK_UP:--i;break;case VK_DOWN:++i;break;case VK_HOME:i=0;break;case VK_END:i=last;break;
            case VK_PRIOR:i-=listFit(w);break;case VK_NEXT:i+=listFit(w);break;default:return 0;
            }
            i=std::clamp(i,0,std::max(0,last));
            if(last>=0 && i!=c.current){c.current=i;listShow(w,i);notify(w,LBN_SELCHANGE);}
            return 0;
        }
        }
        break;
    case Kind::Combo:
        switch(m){
        case CB_ADDSTRING:c.items.push_back(reinterpret_cast<LPCWSTR>(b));c.data.push_back(0);return LRESULT(c.items.size())-1;
        case CB_RESETCONTENT:c.items.clear();c.data.clear();c.current=-1;InvalidateRect(w,nullptr,TRUE);return 0;
        case CB_SETCURSEL:c.current=int(a)>=0 && int(a)<int(c.items.size())?int(a):-1;InvalidateRect(w,nullptr,FALSE);return c.current;
        case CB_GETCURSEL:return c.current;
        case CB_GETCOUNT:return LRESULT(c.items.size());
        case CB_FINDSTRING:case CB_FINDSTRINGEXACT:{
            const std::wstring want=reinterpret_cast<LPCWSTR>(b);
            for(size_t n=c.items.size(),i=0;i<n;++i){
                const size_t at=(size_t(int(a)+1)+i)%n;
                const auto item=m==CB_FINDSTRING?c.items[at].substr(0,want.size()):c.items[at];
                if(!_wcsicmp(item.c_str(),want.c_str()))return LRESULT(at);
            }
            return CB_ERR;
        }
        case CB_GETITEMDATA:return a<c.data.size()?c.data[a]:CB_ERR;
        case CB_SETITEMDATA:if(a<c.data.size())c.data[a]=b;return 0;
        case CB_SETITEMHEIGHT:if(int(a)==-1)SetWindowPos(w,nullptr,0,0,int(r.right),int(b)+px(w,8),SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);return 0;
        case CB_GETDROPPEDSTATE:return c.dropped;
        case CB_SHOWDROPDOWN:if(a)comboOpen(w);return TRUE;
        case CB_SETDROPPEDWIDTH:case CB_SETMINVISIBLE:return TRUE;
        case WM_LBUTTONDOWN:case WM_LBUTTONDBLCLK:S.keyboardUsed=false;changeFocus(w);if(alive(w))comboOpen(w);return 0;
        case WM_KEYDOWN:
            if(a==VK_SPACE || a==VK_RETURN)comboOpen(w);
            else if((a==VK_DOWN || a==VK_UP) && !c.items.empty()){
                const int i=std::clamp(c.current+(a==VK_DOWN?1:-1),0,int(c.items.size())-1);
                if(i!=c.current)comboPick(w,i);
            }
            return 0;
        case WM_PAINT:{PAINTSTRUCT ps;BeginPaint(w,&ps);EndPaint(w,&ps);return 0;}
        }
        break;
    case Kind::Track:
        switch(m){
        case TBM_SETRANGE:c.low=short(LOWORD(uintptr_t(b)));c.high=short(HIWORD(uintptr_t(b)));c.pos=std::clamp(c.pos,c.low,c.high);InvalidateRect(w,nullptr,FALSE);return 0;
        case TBM_SETPOS:c.pos=std::clamp(int(b),c.low,c.high);InvalidateRect(w,nullptr,FALSE);return 0;
        case TBM_GETPOS:return c.pos;
        case TBM_GETRANGEMIN:return c.low;
        case TBM_GETRANGEMAX:return c.high;
        case TBM_SETPAGESIZE:c.page=int(b);return 0;
        case TBM_GETTHUMBRECT:trackRects(w,nullptr,reinterpret_cast<RECT*>(b));return 0;
        case TBM_GETCHANNELRECT:trackRects(w,reinterpret_cast<RECT*>(b),nullptr);return 0;
        case WM_PAINT:{
            PAINTSTRUCT ps;auto dc=BeginPaint(w,&ps);
            NMCUSTOMDRAW d{{w,w->id,NM_CUSTOMDRAW},CDDS_PREPAINT,dc,r,0,0,0};
            if(w->parent)SendMessageW(w->parent,WM_NOTIFY,w->id,LPARAM(&d));
            EndPaint(w,&ps);return 0;
        }
        case WM_LBUTTONDOWN:case WM_LBUTTONDBLCLK:
            S.keyboardUsed=false;changeFocus(w);if(!alive(w))return 0;
            SetCapture(w);c.grabbed=true;[[fallthrough]];
        case WM_MOUSEMOVE:
            if(c.grabbed){
                RECT ch;trackRects(w,&ch,nullptr);
                trackMove(w,c.low+int(std::lround(std::clamp(double(p.x-ch.left)/std::max<LONG>(1,ch.right-ch.left),0.,1.)*(c.high-c.low))),SB_THUMBTRACK);
            }
            return 0;
        case WM_LBUTTONUP:if(c.grabbed){c.grabbed=false;ReleaseCapture();}return 0;
        case WM_KEYDOWN:{
            const int page=c.page?c.page:std::max(1,(c.high-c.low)/5);
            int to=c.pos;
            switch(a){case VK_LEFT:case VK_UP:--to;break;case VK_RIGHT:case VK_DOWN:++to;break;case VK_PRIOR:to-=page;break;case VK_NEXT:to+=page;break;
            case VK_HOME:to=c.low;break;case VK_END:to=c.high;break;default:return 0;}
            trackMove(w,to,SB_THUMBPOSITION);return 0;
        }
        }
        break;
    case Kind::None:break;
    }
    return DefWindowProcW(w,m,a,b);
}
Kind builtin(const std::wstring& s){
    auto is=[&](const wchar_t* n){return !_wcsicmp(s.c_str(),n);};
    return is(L"BUTTON")?Kind::Button:is(L"STATIC")?Kind::Static:is(L"EDIT")?Kind::Edit:is(L"LISTBOX")?Kind::List:
        is(L"COMBOBOX")?Kind::Combo:is(TRACKBAR_CLASSW)?Kind::Track:Kind::None;
}
}

// ---- Window life ----
ATOM RegisterClassW(const WNDCLASSW* c){
    auto& slot=S.classes[c->lpszClassName];
    if(slot.proc){S.error=ERROR_CLASS_ALREADY_EXISTS;return 0;}
    slot={c->lpszClassName,c->lpfnWndProc,c->hCursor,c->hIcon,c->hbrBackground,c->style};
    return 1;
}
HWND CreateWindowExW(DWORD ex,LPCWSTR cls,LPCWSTR text,DWORD style,int x,int y,int width,int height,HWND parent,HMENU id,HINSTANCE instance,void* param){
    startApplication();
    auto w=new HWND__;
    w->cls=cls;w->text=text?text:L"";w->style=style;w->ex=ex;
    w->rect={x,y,x+std::max(0,width),y+std::max(0,height)};w->normal=w->rect;
    w->layered=ex&WS_EX_LAYERED;
    w->c.kind=builtin(w->cls);
    if(w->c.kind!=Kind::None)w->proc=controlProc;
    else{
        auto it=S.classes.find(w->cls);
        if(it==S.classes.end() || !it->second.proc){delete w;return nullptr;}
        w->type=&it->second;w->proc=it->second.proc;
    }
    w->enabled=!(style&WS_DISABLED);
    if(style&WS_CHILD){w->parent=parent;w->id=UINT_PTR(id);parent->kids.push_back(w);}
    else{
        w->owner=parent;S.tops.insert(S.tops.begin(),w);
        auto list=displays();
        if(!list.empty())w->dpi=list[displayFor(list,w->rect)].dpi();
        w->canvas.size(int(whole(w).right),int(whole(w).bottom));
        if(w->layered)std::fill(w->canvas.own.begin(),w->canvas.own.end(),0);
    }
    {std::lock_guard<std::mutex> lock(S.gate);S.live.insert(w);}
    CREATESTRUCTW cs{param,instance,id,parent,height,width,y,x,LONG(style),text,cls,ex};
    if(w->c.kind==Kind::None && !SendMessageW(w,WM_NCCREATE,0,LPARAM(&cs))){DestroyWindow(w);return nullptr;}
    if(SendMessageW(w,WM_CREATE,0,LPARAM(&cs))==-1){DestroyWindow(w);return nullptr;}
    if(!alive(w))return nullptr;
    if(w->parent){auto c=client(w);SendMessageW(w,WM_SIZE,SIZE_RESTORED,MAKELPARAM(int(c.right),int(c.bottom)));}
    if((style&WS_VISIBLE) && alive(w))ShowWindow(w,SW_SHOWNA);
    return alive(w)?w:nullptr;
}
bool DestroyWindow(HWND w){
    if(!alive(w) || w->dead)return false;
    w->dead=true;
    if(w->visible)ShowWindow(w,SW_HIDE);
    if(S.active==w)activate(w,false);
    if(S.focus && (S.focus==w || IsChild(w,S.focus))){
        auto next=w->parent && !w->parent->dead?root(w):nullptr;
        S.focus=nullptr;
        if(next && S.active==next)changeFocus(next);
    }
    SendMessageW(w,WM_DESTROY,0,0);
    for(auto k:std::vector<HWND>(w->kids))DestroyWindow(k);
    SendMessageW(w,WM_NCDESTROY,0,0);
    if(S.capture==w)S.capture=nullptr;
    if(S.hot==w)S.hot=nullptr;
    if(S.tracked==w)S.tracked=nullptr;
    std::erase_if(S.timers,[&](auto& t){return t.window==w;});
    if(w->parent)std::erase(w->parent->kids,w);
    std::erase(S.tops,w);
    for(auto t:S.tops)if(t->lastFocus==w)t->lastFocus=nullptr;
    for(auto& h:w->hosts){
        static_cast<RelayWindow*>(h.window)->hwnd=nullptr;h.view->hwnd=nullptr;
        [NSObject cancelPreviousPerformRequestsWithTarget:helper selector:@selector(settle:) object:h.window];
        h.window.delegate=nil;[h.window orderOut:nil];h.view.layer.contents=nil;dropPool(h);[h.window close];
    }
    w->hosts.clear();w->canvas.size(0,0);w->update.clear();w->dirty.clear();
    {
        std::lock_guard<std::mutex> lock(S.gate);
        S.live.erase(w);S.grave.push_back(w);
        // Late messages may still mention a closed window for a moment.
        if(S.grave.size()>3000){delete S.grave.front();S.grave.pop_front();}
    }
    if(!w->parent)updatePresence();
    return true;
}
LRESULT DefWindowProcW(HWND w,UINT m,WPARAM a,LPARAM b){
    switch(m){
    case WM_NCCREATE:return TRUE;
    case WM_ERASEBKGND:
        if(w->type && w->type->back){RECT r=client(w);FillRect(HDC(a),&r,w->type->back);return 1;}
        return 0;
    case WM_PAINT:{PAINTSTRUCT ps;BeginPaint(w,&ps);EndPaint(w,&ps);return 0;}
    case WM_CLOSE:DestroyWindow(w);return 0;
    case WM_NCHITTEST:return HTCLIENT;
    case WM_NCACTIVATE:return TRUE;
    case WM_MOUSEACTIVATE:return MA_ACTIVATE;
    case WM_ACTIVATE:if(LOWORD(a)!=WA_INACTIVE && !w->lastFocus)changeFocus(w);return 0;
    case WM_SETCURSOR:
        if(w->parent && SendMessageW(w->parent,m,a,b))return TRUE;
        if(w->type && w->type->cursor){SetCursor(w->type->cursor);return FALSE;}
        if(w->c.kind!=Kind::None)SetCursor(LoadCursorW(nullptr,w->c.kind==Kind::Edit?IDC_IBEAM:IDC_ARROW));
        return FALSE;
    case WM_SETTEXT:
        w->text=b?reinterpret_cast<LPCWSTR>(b):L"";
        for(auto& h:w->hosts)h.window.title=ns(w->text);
        return TRUE;
    case WM_SETREDRAW:w->frozen=!a;return 0;
    case WM_MOUSEWHEEL:return w->parent?SendMessageW(w->parent,m,a,b):0;
    case WM_CTLCOLORSTATIC:case WM_CTLCOLORBTN:case WM_CTLCOLOREDIT:case WM_CTLCOLORLISTBOX:return 0;
    case WM_QUERYUISTATE:return S.keyboardUsed?0:UISF_HIDEFOCUS;
    }
    return 0;
}
LONG_PTR SetWindowLongPtrW(HWND w,int i,LONG_PTR v){
    switch(i){
    case GWLP_USERDATA:return std::exchange(w->user,v);
    case DWLP_USER:return std::exchange(w->extra,v);
    case GWL_STYLE:return LONG_PTR(std::exchange(w->style,DWORD(v)));
    case GWL_EXSTYLE:{
        const auto before=std::exchange(w->ex,DWORD(v));
        // Click-through can be switched while the window is up.
        if((before^w->ex)&WS_EX_TRANSPARENT)for(auto& h:w->hosts)h.window.ignoresMouseEvents=(w->ex&WS_EX_TRANSPARENT)!=0;
        return LONG_PTR(before);
    }
    case GWLP_WNDPROC:return reinterpret_cast<LONG_PTR>(std::exchange(w->proc,reinterpret_cast<WNDPROC>(v)));
    }
    return 0;
}
LONG_PTR GetWindowLongPtrW(HWND w,int i){
    if(!w)return 0;
    switch(i){
    case GWLP_USERDATA:return w->user;case DWLP_USER:return w->extra;case GWLP_ID:return LONG_PTR(w->id);
    case GWL_STYLE:return LONG_PTR(w->style|(w->visible?WS_VISIBLE:0));case GWL_EXSTYLE:return LONG_PTR(w->ex);
    }
    return 0;
}
bool SetPropW(HWND w,LPCWSTR n,HANDLE v){if(!alive(w))return false;w->props[n]=v;return true;}
HANDLE GetPropW(HWND w,LPCWSTR n){if(!alive(w))return nullptr;auto it=w->props.find(n);return it==w->props.end()?nullptr:it->second;}
HANDLE RemovePropW(HWND w,LPCWSTR n){auto v=GetPropW(w,n);if(alive(w))w->props.erase(n);return v;}

// ---- Place, size and visibility ----
bool SetWindowPos(HWND w,HWND after,int x,int y,int width,int height,UINT f){
    if(!alive(w))return false;
    RECT was=w->rect,r=was;
    if(!(f&SWP_NOMOVE)){r.right+=x-r.left;r.bottom+=y-r.top;r.left=x;r.top=y;}
    if(!(f&SWP_NOSIZE)){r.right=r.left+std::max(0,width);r.bottom=r.top+std::max(0,height);}
    const bool moved=r.left!=was.left || r.top!=was.top;
    const bool size=r.right-r.left!=was.right-was.left || r.bottom-r.top!=was.bottom-was.top;
    if(w->parent){
        if((moved || size) && w->visible && !(f&SWP_NOREDRAW))invalidate(w->parent,&was,true,1);
        w->rect=r;
        if(!(f&SWP_NOZORDER) && after==HWND_TOP){auto& k=w->parent->kids;std::erase(k,w);k.insert(k.begin(),w);}
        if(size)resized(w,SIZE_RESTORED);
        if(!alive(w))return true;
        if(f&SWP_SHOWWINDOW)ShowWindow(w,SW_SHOWNA);
        else if(f&SWP_HIDEWINDOW)ShowWindow(w,SW_HIDE);
        else if((moved || size) && w->visible){if(barWidth(w))w->bar.wanted=true;invalidate(w,nullptr,true,1);}
        if(moved || size)placeFields(w);
        return true;
    }
    w->rect=r;
    if(moved || size){
        auto list=displays();
        if(!list.empty()){const UINT dpi=list[displayFor(list,r)].dpi();if(!w->visible)w->dpi=dpi;}
        if(!w->zoomed && !w->iconic && !w->fullScreen)w->normal=r;
        syncFrame(w);
    }
    if(size){resized(w,w->zoomed?SIZE_MAXIMIZED:SIZE_RESTORED);if(alive(w)){invalidate(w,nullptr,true,1);placeFields(w);}}
    if(!alive(w))return true;
    if(f&SWP_SHOWWINDOW)ShowWindow(w,f&SWP_NOACTIVATE?SW_SHOWNA:SW_SHOW);
    else if(f&SWP_HIDEWINDOW)ShowWindow(w,SW_HIDE);
    else if(!(f&SWP_NOZORDER) && w->visible && !w->hosts.empty()){
        if(after==HWND_BOTTOM || background)[w->hosts[0].window orderBack:nil];
        else if(f&SWP_NOACTIVATE)[w->hosts[0].window orderFrontRegardless];
        else SetForegroundWindow(w);
    }
    return true;
}
bool MoveWindow(HWND w,int x,int y,int width,int height,WBOOL){return SetWindowPos(w,nullptr,x,y,width,height,SWP_NOZORDER|SWP_NOACTIVATE);}
struct HDWP__ {struct Move {HWND w,after;int x,y,cx,cy;UINT f;};std::vector<Move> moves;};
HDWP BeginDeferWindowPos(int n){auto d=new HDWP__;d->moves.reserve(size_t(n));return d;}
HDWP DeferWindowPos(HDWP d,HWND w,HWND after,int x,int y,int cx,int cy,UINT f){d->moves.push_back({w,after,x,y,cx,cy,f});return d;}
bool EndDeferWindowPos(HDWP d){for(auto& m:d->moves)SetWindowPos(m.w,m.after,m.x,m.y,m.cx,m.cy,m.f);delete d;return true;}
static void orderIn(HWND w,bool activateIt){
    if(w->hosts.empty())makeHosts(w);
    updatePresence();
    for(auto& h:w->hosts){
        if(background)[h.window orderBack:nil];
        else if(activateIt && [h.window canBecomeKeyWindow]){[NSApp activateIgnoringOtherApps:YES];[h.window makeKeyAndOrderFront:nil];}
        else [h.window orderFrontRegardless];
    }
    if(w->owner && !w->owner->hosts.empty() && (w->ex&WS_EX_NOACTIVATE) && !w->hosts.empty())
        [w->hosts[0].window orderWindow:NSWindowAbove relativeTo:w->owner->hosts[0].window.windowNumber];
}
bool ShowWindow(HWND w,int how){
    if(!alive(w))return false;
    const bool was=w->visible;
    if(w->parent){
        const bool on=how!=SW_HIDE;
        if(on==was)return was;
        w->visible=on;
        if(on){if(barWidth(w))w->bar.wanted=true;invalidate(w,nullptr,true,1);}
        else{
            if(S.focus && (S.focus==w || IsChild(w,S.focus)) && !w->dead)changeFocus(root(w));
            if(alive(w))invalidate(w->parent,&w->rect,true,1);
        }
        placeFields(w);
        return was;
    }
    auto first=[&]{
        if(w->sized)return;
        w->sized=true;resized(w,w->zoomed?SIZE_MAXIMIZED:SIZE_RESTORED);
    };
    auto fill=[&](RECT r){
        if(EqualRect(&r,&w->rect))return;
        w->rect=r;syncFrame(w);resized(w,w->zoomed?SIZE_MAXIMIZED:SIZE_RESTORED);w->sized=true;
    };
    switch(how){
    case SW_HIDE:
        if(!was)return false;
        w->visible=false;w->iconic=false;
        for(auto& h:w->hosts)[h.window orderOut:nil];
        if(S.active==w)activate(w,false);
        placeButtons(w);updatePresence();
        return true;
    case SW_MINIMIZE:case SW_SHOWMINIMIZED:
        if(!w->hosts.empty())[w->hosts[0].window miniaturize:nil];
        return was;
    case SW_MAXIMIZE:{
        if(!w->zoomed)w->normal=w->rect;
        w->zoomed=true;
        MINMAXINFO info{};SendMessageW(w,WM_GETMINMAXINFO,0,LPARAM(&info));
        auto list=displays();
        if(!list.empty())fill(list[displayFor(list,w->rect)].work);
        break;
    }
    case SW_RESTORE:
        if(w->iconic){
            if(!w->hosts.empty())[w->hosts[0].window deminiaturize:nil];
            w->iconic=false;
        }else if(w->zoomed){w->zoomed=false;fill(w->normal);}
        break;
    }
    if(!alive(w))return was;
    w->visible=true;
    first();
    if(!alive(w))return was;
    const bool take=how!=SW_SHOWNA && how!=SW_SHOWNOACTIVATE;
    if(std::exchange(w->covered,false))uncovered();
    orderIn(w,take);
    invalidate(w,nullptr,true,1);
    placeFields(w);placeButtons(w);
    if(take && S.active!=w && NSApp.active)activate(w,true);
    return was;
}
bool GetWindowPlacement(HWND w,WINDOWPLACEMENT* p){
    if(!alive(w))return false;
    p->flags=w->iconic && w->zoomed?WPF_RESTORETOMAXIMIZED:0;
    p->showCmd=w->iconic?SW_SHOWMINIMIZED:w->zoomed?SW_SHOWMAXIMIZED:SW_SHOWNORMAL;
    p->ptMinPosition=p->ptMaxPosition={-1,-1};p->rcNormalPosition=w->zoomed || w->fullScreen?w->normal:w->rect;
    return true;
}
bool SetWindowPlacement(HWND w,const WINDOWPLACEMENT* p){
    if(!alive(w))return false;
    auto r=p->rcNormalPosition;
    w->zoomed=false;
    SetWindowPos(w,nullptr,int(r.left),int(r.top),int(r.right-r.left),int(r.bottom-r.top),SWP_NOZORDER|SWP_NOACTIVATE);
    ShowWindow(w,int(p->showCmd));
    return true;
}
int SetWindowRgn(HWND w,HRGN r,WBOOL redraw){
    if(!alive(w))return 0;
    if(r){w->shape=r->rects;DeleteObject(r);}else w->shape.reset();
    if(redraw)invalidate(w,nullptr,true,1);
    return 1;
}
bool GetWindowRect(HWND w,RECT* r){
    if(!alive(w))return false;
    auto top=root(w);auto o=offset(w);*r=whole(w);
    OffsetRect(r,top->rect.left+o.x,top->rect.top+o.y);
    return true;
}
bool GetClientRect(HWND w,RECT* r){if(!alive(w)){*r={};return false;}*r=client(w);return true;}
bool ClientToScreen(HWND w,POINT* p){RECT r;if(!GetWindowRect(w,&r))return false;p->x+=r.left;p->y+=r.top;return true;}
bool ScreenToClient(HWND w,POINT* p){RECT r;if(!GetWindowRect(w,&r))return false;p->x-=r.left;p->y-=r.top;return true;}
int MapWindowPoints(HWND from,HWND to,POINT* p,UINT n){
    for(UINT i=0;i<n;++i){if(from)ClientToScreen(from,p+i);if(to)ScreenToClient(to,p+i);}
    return 1;
}
// Sizes here always mean the inside. The Mac adds the title bar around it.
bool AdjustWindowRectExForDpi(RECT*,DWORD,WBOOL,DWORD,UINT){return true;}
bool IsWindow(HWND w){return alive(w);}
bool IsWindowVisible(HWND w){if(!alive(w))return false;for(;w;w=w->parent)if(!w->visible)return false;return true;}
bool IsWindowEnabled(HWND w){if(!alive(w))return false;for(;w;w=w->parent)if(!w->enabled)return false;return true;}
bool IsIconic(HWND w){return alive(w) && root(w)->iconic;}
bool IsZoomed(HWND w){return alive(w) && w->zoomed;}
bool macFullScreen(HWND w){return alive(w) && w->fullScreen;}
void macSetFullScreen(HWND w,bool on){
    if(!alive(w) || w->hosts.empty() || w->fullScreen==on)return;
    if(background){ // Tests stay out of the way: the same size, without taking the screen.
        if(on && !w->zoomed)w->normal=w->rect;
        w->fullScreen=on;
        auto list=displays();
        const RECT r=on?list[displayFor(list,w->rect)].area:w->normal;
        SetWindowPos(w,nullptr,int(r.left),int(r.top),int(r.right-r.left),int(r.bottom-r.top),SWP_NOZORDER|SWP_NOACTIVATE);
        return;
    }
    [w->hosts[0].window toggleFullScreen:nil];
}
bool IsChild(HWND up,HWND w){if(!alive(w))return false;for(w=w->parent;w;w=w->parent)if(w==up)return true;return false;}
bool EnableWindow(HWND w,WBOOL on){
    if(!alive(w))return false;
    const bool was=w->enabled;
    if(was!=bool(on)){
        w->enabled=on;
        if(!on && S.focus==w)changeFocus(root(w));
        SendMessageW(w,WM_ENABLE,WPARAM(on),0);
        if(alive(w))invalidate(w,nullptr,true,1);
    }
    return !was;
}
HWND GetParent(HWND w){return alive(w)?w->parent?w->parent:w->owner:nullptr;}
HWND GetAncestor(HWND w,UINT how){if(w==&S.foreign)return w;return alive(w)?how==GA_ROOT?root(w):w->parent:nullptr;}
HWND GetWindow(HWND w,UINT how){
    if(!alive(w))return nullptr;
    if(how==GW_CHILD)return w->kids.empty()?nullptr:w->kids.front();
    if(how==GW_OWNER)return w->owner;
    if(!w->parent)return nullptr;
    auto& k=w->parent->kids;
    auto it=std::find(k.begin(),k.end(),w);
    if(how==GW_HWNDNEXT)return it!=k.end() && it+1!=k.end()?*(it+1):nullptr;
    return it!=k.begin() && it!=k.end()?*(it-1):nullptr;
}
HWND GetDlgItem(HWND w,int id){if(alive(w))for(auto k:w->kids)if(int(k->id)==id)return k;return nullptr;}
int GetDlgCtrlID(HWND w){return alive(w)?int(w->id):0;}
bool SetDlgItemTextW(HWND w,int id,LPCWSTR s){return SetWindowTextW(GetDlgItem(w,id),s);}
HWND FindWindowW(LPCWSTR,LPCWSTR){return nullptr;}
int GetClassNameW(HWND w,LPWSTR out,int n){
    const std::wstring s=w==&S.foreign?L"Other":alive(w)?w->cls:L"";
    wcsncpy(out,s.c_str(),size_t(n));out[n-1]=0;return int(wcslen(out));
}
HWND WindowFromPoint(POINT p){
    const NSInteger number=[NSWindow windowNumberAtPoint:fromPixels(p) belowWindowWithWindowNumber:0];
    for(auto t:S.tops)for(auto& h:t->hosts)if(h.window.windowNumber==number)return childAt(t,{p.x-t->rect.left,p.y-t->rect.top});
    // Anything below ordinary windows is the desktop itself.
    const void* one=reinterpret_cast<const void*>(uintptr_t(number));
    auto ids=CFArrayCreate(nullptr,&one,1,nullptr);
    NSArray* info=CFBridgingRelease(CGWindowListCreateDescriptionFromArray(ids));
    CFRelease(ids);
    NSDictionary* d=info.firstObject;
    if(!d || [d[(__bridge NSString*)kCGWindowLayer] integerValue]<0)return nullptr;
    return &S.foreign;
}
bool SetWindowTextW(HWND w,LPCWSTR s){
    if(!alive(w))return false;
    SendMessageW(w,WM_SETTEXT,0,LPARAM(s));
    return true;
}
int GetWindowTextW(HWND w,LPWSTR out,int n){
    if(n>0)*out=0;
    if(!alive(w) || n<=0)return 0;
    const auto& s=w->c.kind==Kind::Combo?(w->c.current>=0?w->c.items[size_t(w->c.current)]:w->text):w->text;
    wcsncpy(out,s.c_str(),size_t(n));out[n-1]=0;return int(wcslen(out));
}
int GetWindowTextLengthW(HWND w){return alive(w)?int(w->text.size()):0;}
DWORD GetWindowThreadProcessId(HWND w,DWORD* pid){if(pid)*pid=w==&S.foreign?0:DWORD(getpid());return alive(w)?1:0;}

// ---- Input ----
HWND SetFocus(HWND w){auto old=S.focus;changeFocus(w);return old;}
HWND GetFocus(){return S.focus && alive(S.focus)?S.focus:nullptr;}
HWND SetCapture(HWND w){
    auto old=S.capture;S.capture=w;
    if(old && old!=w && alive(old))SendMessageW(old,WM_CAPTURECHANGED,0,LPARAM(w));
    return old;
}
HWND GetCapture(){return S.capture;}
bool ReleaseCapture(){auto old=std::exchange(S.capture,nullptr);if(old && alive(old))SendMessageW(old,WM_CAPTURECHANGED,0,0);return true;}
bool TrackMouseEvent(TRACKMOUSEEVENT* t){S.tracked=t->hwndTrack;return true;}
HWND GetForegroundWindow(){
    if(NSApp.active || mac::background)return S.active;
    return &S.foreign;
}
bool SetForegroundWindow(HWND w){
    if(!alive(w))return false;
    w=root(w);
    if(!w->visible)return false;
    std::erase(S.tops,w);S.tops.insert(S.tops.begin(),w);
    orderIn(w,true);
    if(S.active!=w && !(w->ex&WS_EX_NOACTIVATE))activate(w,true);
    return true;
}
SHORT GetKeyState(int k){
    const auto f=S.keys.value_or(NSEvent.modifierFlags);
    bool on=false;
    if(k==VK_CONTROL)on=f&(NSEventModifierFlagCommand|NSEventModifierFlagControl);
    else if(k==VK_SHIFT)on=f&NSEventModifierFlagShift;
    else if(k==VK_MENU)on=f&NSEventModifierFlagOption;
    else if(k==VK_LBUTTON)on=NSEvent.pressedMouseButtons&1;
    return on?SHORT(0x8000):0;
}
SHORT GetAsyncKeyState(int k){return GetKeyState(k);}
bool GetCursorPos(POINT* p){
    if(S.scripted){*p=S.scriptAt;return true;}
    *p=toPixels(NSEvent.mouseLocation);return true;}
HCURSOR LoadCursorW(HINSTANCE,LPCWSTR name){
    static std::map<int,HCURSOR> made;
    auto& c=made[int(uintptr_t(name))];
    if(!c){c=new HICON__;c->id=int(uintptr_t(name));c->cursor=true;}
    return c;
}
static NSCursor* cursorNamed(NSString* name,NSCursor* other){
    // The diagonal and four-way shapes became public in macOS 15.
    SEL s=NSSelectorFromString(name);
    if([NSCursor respondsToSelector:s]){
        auto f=reinterpret_cast<NSCursor*(*)(id,SEL)>([NSCursor methodForSelector:s]);
        if(auto c=f(NSCursor.class,s))return c;
    }
    return other;
}
HCURSOR SetCursor(HCURSOR c){
    auto old=S.cursor;S.cursor=c;
    if(background)return old;
    if(!c){if(!S.pointerHidden){[NSCursor hide];S.pointerHidden=true;}return old;}
    if(S.pointerHidden){[NSCursor unhide];S.pointerHidden=false;}
    NSCursor* n=NSCursor.arrowCursor;
    switch(c->id){
    case 32513:n=NSCursor.IBeamCursor;break;
    case 32649:n=NSCursor.pointingHandCursor;break;
    case 32644:n=NSCursor.resizeLeftRightCursor;break;
    case 32645:n=NSCursor.resizeUpDownCursor;break;
    case 32642:n=cursorNamed(@"_windowResizeNorthWestSouthEastCursor",NSCursor.crosshairCursor);break;
    case 32643:n=cursorNamed(@"_windowResizeNorthEastSouthWestCursor",NSCursor.crosshairCursor);break;
    case 32646:n=NSEvent.pressedMouseButtons?NSCursor.closedHandCursor:NSCursor.openHandCursor;break;
    }
    if(NSCursor.currentCursor!=n)[n set];
    return old;
}

// ---- Painting ----
HDC GetDC(HWND w){
    if(!w)return CreateCompatibleDC(nullptr);
    if(!alive(w))return nullptr;
    auto top=root(w);
    return makeDC(&top->canvas,w,offset(w),shown(w)?reach(w,w->style&WS_CLIPCHILDREN):Rects{},false);
}
int ReleaseDC(HWND,HDC dc){if(dc)freeDC(dc);return 1;}
HDC BeginPaint(HWND w,PAINTSTRUCT* ps){
    auto o=offset(w);auto area=reach(w,w->style&WS_CLIPCHILDREN);
    auto update=std::move(w->update);w->update.clear();
    const bool erase=std::exchange(w->erase,false);
    RECT box=bounds(update);
    for(auto& r:update)OffsetRect(&r,o.x,o.y);
    clipTo(area,update);
    auto dc=makeDC(&root(w)->canvas,w,o,std::move(area),true);
    *ps={dc,false,box};
    if(erase && !IsRectEmpty(&box))ps->fErase=!SendMessageW(w,WM_ERASEBKGND,WPARAM(dc),0);
    return dc;
}
bool EndPaint(HWND w,const PAINTSTRUCT* ps){
    if(alive(w)){
        auto shown=std::move(ps->hdc->system);
        for(auto& r:ps->hdc->same)subtract(shown,r);
        for(auto& r:shown)markDirty(w,r);
    }
    freeDC(ps->hdc);
    return true;
}
bool InvalidateRect(HWND w,const RECT* r,WBOOL erase){if(!alive(w))return false;invalidate(w,r,erase,-1);return true;}
bool ValidateRect(HWND w,const RECT* r){if(!alive(w))return false;if(r)subtract(w->update,*r);else w->update.clear();return true;}
static void paintNow(HWND w){
    if(!alive(w) || !w->visible)return;
    if(!w->update.empty()){SendMessageW(w,WM_PAINT,0,0);if(alive(w))w->update.clear();else return;}
    for(auto k:std::vector<HWND>(w->kids.rbegin(),w->kids.rend()))paintNow(k);
}
bool RedrawWindow(HWND w,const RECT* r,HRGN,UINT f){
    if(!alive(w))return false;
    if(f&RDW_INVALIDATE)invalidate(w,r,f&RDW_ERASE,f&RDW_ALLCHILDREN?1:f&RDW_NOCHILDREN?0:-1);
    if((f&RDW_UPDATENOW) && worthPainting(root(w)))paintNow(w);
    return true;
}
bool UpdateWindow(HWND w){
    if(!alive(w) || !shown(w) || !worthPainting(root(w)))return false;
    if(!w->update.empty()){SendMessageW(w,WM_PAINT,0,0);if(alive(w))w->update.clear();}
    return true;
}
bool GetUpdateRect(HWND w,RECT* r,WBOOL){if(!alive(w))return false;if(r)*r=bounds(w->update);return !w->update.empty();}
int GetUpdateRgn(HWND w,HRGN r,WBOOL){
    if(!alive(w))return RGN_ERROR;
    r->rects=w->update;return r->rects.empty()?NULLREGION:r->rects.size()==1?SIMPLEREGION:COMPLEXREGION;
}
bool UpdateLayeredWindow(HWND w,HDC,POINT* at,SIZE* size,HDC from,POINT* start,COLORREF,BLENDFUNCTION* blend,DWORD){
    if(!alive(w) || !from || !from->target)return false;
    RECT r=w->rect;
    const LONG cx=size?size->cx:r.right-r.left,cy=size?size->cy:r.bottom-r.top;
    const LONG x=at?at->x:r.left,y=at?at->y:r.top;
    RECT next{x,y,x+cx,y+cy};
    if(!EqualRect(&next,&r)){
        w->rect=next;
        if(w->canvas.w!=cx || w->canvas.h!=cy){w->canvas.size(int(cx),int(cy));}
        syncFrame(w);
    }
    auto& s=*from->target;auto& d=w->canvas;
    const LONG sx=start?start->x:0,sy=start?start->y:0;
    const LONG cols=std::min<LONG>(d.w,s.w-sx),rows=std::min<LONG>(d.h,s.h-sy);
    // Find the rows that differ, so a still widget costs nothing to show.
    LONG first=-1,last=-1;
    for(LONG row=0;row<rows;++row){
        auto a=d.px+size_t(row)*d.pitch;auto b=s.px+size_t(row+sy)*s.pitch+sx;
        if(memcmp(a,b,size_t(cols)*4)){memcpy(a,b,size_t(cols)*4);if(first<0)first=row;last=row;}
    }
    if(first>=0)add(w->dirty,RECT{0,first,d.w,last+1});
    if(blend){
        w->opacity=blend->SourceConstantAlpha/255.;
        for(auto& h:w->hosts)if(std::abs(h.window.alphaValue-w->opacity)>.002)h.window.alphaValue=w->opacity;
    }
    return true;
}
int SetScrollInfo(HWND w,int,const SCROLLINFO* s,WBOOL){
    if(!alive(w))return 0;
    auto& b=w->bar;
    if(s->fMask&SIF_RANGE){b.low=s->nMin;b.high=s->nMax;}
    if(s->fMask&SIF_PAGE)b.page=s->nPage;
    if(s->fMask&SIF_POS)b.pos=s->nPos;
    b.pos=std::clamp(b.pos,b.low,std::max(b.low,b.high-std::max(0,int(b.page)-1)));
    b.wanted=true;
    return b.pos;
}
bool GetScrollInfo(HWND w,int,SCROLLINFO* s){
    if(!alive(w))return false;
    auto& b=w->bar;s->nMin=b.low;s->nMax=b.high;s->nPage=b.page;s->nPos=b.pos;s->nTrackPos=b.held?b.track:b.pos;return true;
}
int GetScrollPos(HWND w,int){return alive(w)?w->bar.pos:0;}

// ---- Dialog keys ----
static void stops(HWND w,std::vector<HWND>& out){
    for(auto k:w->kids){
        if(!k->visible || !k->enabled)continue;
        if(k->style&WS_TABSTOP && k->c.kind!=Kind::Static && k->c.kind!=Kind::None)out.push_back(k);
        if(k->ex&WS_EX_CONTROLPARENT)stops(k,out);
    }
}
bool IsDialogMessageW(HWND dialog,MSG* m){
    if(!alive(dialog) || !m->hwnd || (m->hwnd!=dialog && !IsChild(dialog,m->hwnd)))return false;
    if(m->message==WM_KEYDOWN){
        auto focus=GetFocus();
        const auto kind=focus?focus->c.kind:Kind::None;
        const bool page=focus && focus->page;
        const bool arrows=kind==Kind::Button && (m->wParam==VK_LEFT || m->wParam==VK_UP || m->wParam==VK_RIGHT || m->wParam==VK_DOWN);
        if(m->wParam==VK_TAB || arrows){
            std::vector<HWND> list;stops(dialog,list);
            if(!list.empty()){
                const bool back=arrows?m->wParam==VK_LEFT || m->wParam==VK_UP:GetKeyState(VK_SHIFT)&0x8000;
                auto it=std::find(list.begin(),list.end(),focus);
                const int n=int(list.size());
                int i=it==list.end()?(back?0:-1):int(it-list.begin());
                i=(i+(back?-1:1)+n)%n;
                changeFocus(list[size_t(i)]);
                RedrawWindow(dialog,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN);
            }
            return true;
        }
        if(m->wParam==VK_RETURN && !page && kind!=Kind::Combo){SendMessageW(dialog,WM_COMMAND,IDOK,0);return true;}
        if(m->wParam==VK_ESCAPE){SendMessageW(dialog,WM_COMMAND,IDCANCEL,0);return true;}
    }
    TranslateMessage(m);DispatchMessageW(m);
    return true;
}
// The one dialog in the shared resources: the text of a radio packet.
static LRESULT dialogProc(HWND w,UINT m,WPARAM a,LPARAM b){
    if(w->dialog)if(auto r=w->dialog(w,m,a,b))return r;
    if(m==WM_SIZE)if(auto e=GetDlgItem(w,101)){auto c=client(w);const int in=px(w,10);MoveWindow(e,in,in,int(c.right)-2*in,int(c.bottom)-2*in,TRUE);}
    if(m==WM_CTLCOLOREDIT){SetTextColor(HDC(a),RGB(237,238,241));SetBkColor(HDC(a),RGB(22,23,27));return 0;}
    if(m==WM_ERASEBKGND){RECT r=client(w);SetDCBrushColor(HDC(a),RGB(22,23,27));FillRect(HDC(a),&r,HBRUSH(GetStockObject(DC_BRUSH)));return 1;}
    if(m==WM_CLOSE){DestroyWindow(w);return 0;}
    return DefWindowProcW(w,m,a,b);
}
HWND CreateDialogParamW(HINSTANCE instance,LPCWSTR,HWND owner,DLGPROC proc,LPARAM param){
    WNDCLASSW c{};c.lpszClassName=L"INTMON dialog";c.lpfnWndProc=dialogProc;c.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    RegisterClassW(&c);
    auto list=displays();if(list.empty())return nullptr;
    auto& d=list[0];
    const int width=int(580*d.scale),height=int(400*d.scale);
    auto w=CreateWindowExW(0,c.lpszClassName,L"INTMON",WS_CAPTION|WS_SYSMENU|WS_CLIPCHILDREN,
        int(d.work.left+d.work.right-width)/2,int(d.work.top+d.work.bottom-height)/2,width,height,owner,nullptr,instance,nullptr);
    if(!w)return nullptr;
    auto edit=CreateWindowExW(0,L"EDIT",L"",WS_CHILD|WS_VISIBLE|WS_TABSTOP|WS_VSCROLL|ES_MULTILINE|ES_READONLY,0,0,10,10,w,reinterpret_cast<HMENU>(intptr_t(101)),instance,nullptr);
    static HFONT mono=nullptr;
    if(mono)DeleteObject(mono);
    mono=CreateFontW(-px(w,13),0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Consolas");
    SendMessageW(edit,WM_SETFONT,WPARAM(mono),0);
    w->dialog=proc;
    SendMessageW(w,WM_INITDIALOG,WPARAM(edit),param);
    if(alive(w)){ShowWindow(w,SW_SHOW);SetFocus(edit);}
    return alive(w)?w:nullptr;
}

// ---- Screens and system values ----
UINT GetDpiForWindow(HWND w){w=root(w);return w?w->dpi:96;}
UINT GetDpiForSystem(){auto l=displays();return l.empty()?96:l[0].dpi();}
static size_t monitorIndex(HMONITOR m){return size_t(uintptr_t(m))-1;}
HMONITOR MonitorFromRect(const RECT* r,DWORD how){
    auto l=displays();if(l.empty())return nullptr;
    RECT o;const auto i=displayFor(l,*r);
    if(!IntersectRect(&o,&l[i].area,r) && how!=MONITOR_DEFAULTTONEAREST)return how==MONITOR_DEFAULTTOPRIMARY?HMONITOR(uintptr_t(1)):nullptr;
    return HMONITOR(uintptr_t(i+1));
}
HMONITOR MonitorFromWindow(HWND w,DWORD how){RECT r{};GetWindowRect(w,&r);return MonitorFromRect(&r,how);}
HMONITOR MonitorFromPoint(POINT p,DWORD how){RECT r{p.x,p.y,p.x+1,p.y+1};return MonitorFromRect(&r,how);}
bool GetMonitorInfoW(HMONITOR m,MONITORINFO* out){
    auto l=displays();const auto i=monitorIndex(m);
    if(i>=l.size())return false;
    out->rcMonitor=l[i].area;out->rcWork=l[i].work;out->dwFlags=i==0?MONITORINFOF_PRIMARY:0;
    if(out->cbSize>=sizeof(MONITORINFOEXW)){
        // The same display keeps the same name between starts.
        auto ex=static_cast<MONITORINFOEXW*>(out);
        auto number=CGDirectDisplayID([l[i].screen.deviceDescription[@"NSScreenNumber"] unsignedIntValue]);
        auto uuid=CGDisplayCreateUUIDFromDisplayID(number);
        NSString* s=uuid?CFBridgingRelease(CFUUIDCreateString(nullptr,uuid)):@"";
        if(uuid)CFRelease(uuid);
        auto name=L"MAC-"+text32([s substringToIndex:std::min<NSUInteger>(23,s.length)]);
        wcsncpy(ex->szDevice,name.c_str(),31);ex->szDevice[31]=0;
    }
    return true;
}
bool EnumDisplayMonitors(HDC,const RECT*,MONITORENUMPROC proc,LPARAM p){
    auto l=displays();
    for(size_t i=0;i<l.size();++i)if(!proc(HMONITOR(uintptr_t(i+1)),nullptr,&l[i].area,p))return false;
    return true;
}
HRESULT GetDpiForMonitor(HMONITOR m,int,UINT* x,UINT* y){
    auto l=displays();const auto i=monitorIndex(m);if(i>=l.size())return -1;
    *x=*y=l[i].dpi();return 0;
}
int GetSystemMetrics(int which){
    auto l=displays();RECT all{};
    for(auto& d:l)UnionRect(&all,&all,&d.area);
    const CGFloat k=l.empty()?1:l[0].scale;
    switch(which){
    case SM_CXSCREEN:return l.empty()?0:int(l[0].area.right-l[0].area.left);
    case SM_CYSCREEN:return l.empty()?0:int(l[0].area.bottom-l[0].area.top);
    case SM_XVIRTUALSCREEN:return int(all.left);case SM_YVIRTUALSCREEN:return int(all.top);
    case SM_CXVIRTUALSCREEN:return int(all.right-all.left);case SM_CYVIRTUALSCREEN:return int(all.bottom-all.top);
    case SM_CXDRAG:case SM_CYDRAG:return int(4*k);case SM_CXVSCROLL:return int(14*k);
    }
    return 0;
}
bool SystemParametersInfoW(UINT what,UINT,void* out,UINT){
    if(what==SPI_GETCLIENTAREAANIMATION){*static_cast<int*>(out)=!NSWorkspace.sharedWorkspace.accessibilityDisplayShouldReduceMotion;return true;}
    if(what==SPI_GETWORKAREA){auto l=displays();if(l.empty())return false;*static_cast<RECT*>(out)=l[0].work;return true;}
    return false;
}
DWORD GetLastError(){return S.error;}
bool QueryPerformanceCounter(LARGE_INTEGER* n){n->QuadPart=LONGLONG(mach_continuous_time());return true;}
bool QueryPerformanceFrequency(LARGE_INTEGER* n){mach_timebase_info_data_t t;mach_timebase_info(&t);n->QuadPart=LONGLONG(1e9*t.denom/t.numer);return true;}
DWORD GetModuleFileNameW(HMODULE,LPWSTR out,DWORD n){
    auto s=text32(NSBundle.mainBundle.executablePath);
    if(s.size()>=n)return n;
    wcscpy(out,s.c_str());return DWORD(s.size());
}
int FoldStringW(DWORD,LPCWSTR s,int n,LPWSTR out,int size){
    // One letter with its accent, instead of the two apart.
    auto text=text32(ns(std::wstring(s,n<0?wcslen(s)+1:size_t(n))).precomposedStringWithCanonicalMapping);
    if(!out || !size)return int(text.size());
    if(int(text.size())>size)return 0;
    std::copy(text.begin(),text.end(),out);
    return int(text.size());
}
HICON LoadIconW(HINSTANCE,LPCWSTR name){
    // The app's own icon, and the amber and red ones the watch board uses.
    static HICON__ app{100},amber{101},red{102};
    return name==MAKEINTRESOURCEW(101)?&amber:name==MAKEINTRESOURCEW(102)?&red:&app;
}
HANDLE LoadImageW(HINSTANCE,LPCWSTR name,UINT,int,int,UINT){return LoadIconW(nullptr,name);}

// ---- Questions, colors, menus and the menu bar icon ----
long mac::runAlert(void* alert){
    if(!background)[NSApp activateIgnoringOtherApps:YES];
    Modal modal;
    return [(__bridge NSAlert*)alert runModal];
}
int MessageBoxW(HWND,LPCWSTR text,LPCWSTR title,UINT f){
    @autoreleasepool {
        // The tests must never put a window in front of someone.
        if([NSProcessInfo.processInfo.arguments containsObject:@"--test"]){
            fprintf(stderr,"Message: %s\n",mac::utf8(text?text:L"").c_str());
            return (f&0xf)==MB_YESNO?IDNO:IDCANCEL;
        }
        auto a=[NSAlert new];
        a.messageText=ns(title?title:L"INTMON");a.informativeText=ns(text?text:L"");
        a.alertStyle=(f&0x70)==MB_ICONWARNING || (f&0x70)==MB_ICONERROR?NSAlertStyleWarning:NSAlertStyleInformational;
        const UINT kind=f&0xf;
        auto yes=[a addButtonWithTitle:kind==MB_YESNO?@"Yes":@"OK"];
        if(kind==MB_YESNO || kind==MB_OKCANCEL){
            auto no=[a addButtonWithTitle:kind==MB_YESNO?@"No":@"Cancel"];
            if(f&MB_DEFBUTTON2){yes.keyEquivalent=@"";no.keyEquivalent=@"\r";}
            else no.keyEquivalent=@"\e";
        }
        const auto r=mac::runAlert((__bridge void*)a);
        if(kind==MB_YESNO)return r==NSAlertFirstButtonReturn?IDYES:IDNO;
        return r==NSAlertFirstButtonReturn?IDOK:IDCANCEL;
    }
}
bool ChooseColorW(CHOOSECOLORW* c){
    @autoreleasepool {
        auto panel=NSColorPanel.sharedColorPanel;
        panel.showsAlpha=NO;panel.continuous=YES;
        panel.color=tint(c->rgbResult);
        id done=[NSNotificationCenter.defaultCenter addObserverForName:NSWindowWillCloseNotification object:panel queue:nil usingBlock:^(NSNotification*){[NSApp stopModal];}];
        Modal modal;
        [NSApp runModalForWindow:panel];
        [NSNotificationCenter.defaultCenter removeObserver:done];
        [panel orderOut:nil];
        auto n=[panel.color colorUsingColorSpace:NSColorSpace.sRGBColorSpace];
        const auto next=RGB(unsigned(std::lround(n.redComponent*255)),unsigned(std::lround(n.greenComponent*255)),unsigned(std::lround(n.blueComponent*255)));
        if(next==c->rgbResult)return false;
        c->rgbResult=next;return true;
    }
}
struct HMENU__ {NSMenu* __strong menu;};
HMENU CreatePopupMenu(){auto m=new HMENU__;m->menu=[NSMenu new];m->menu.autoenablesItems=NO;return m;}
bool AppendMenuW(HMENU m,UINT f,UINT_PTR id,LPCWSTR text){
    if(f&MF_SEPARATOR){[m->menu addItem:NSMenuItem.separatorItem];return true;}
    std::wstring s(text?text:L""),plain;
    if(auto tab=s.find(L'\t');tab!=std::wstring::npos)s.resize(tab);
    for(size_t i=0;i<s.size();++i){if(s[i]==L'&' && ++i>=s.size())break;plain+=s[i];}
    auto item=[m->menu addItemWithTitle:ns(plain) action:@selector(pick:) keyEquivalent:@""];
    item.target=helper;item.enabled=!(f&(MF_GRAYED|MF_DISABLED));
    item.state=f&MF_CHECKED?NSControlStateValueOn:NSControlStateValueOff;
    if(f&MF_POPUP){item.action=nil;item.submenu=HMENU(id)->menu;}
    else item.tag=NSInteger(id);
    return true;
}
bool SetMenuDefaultItem(HMENU,UINT,UINT){return true;}
bool DestroyMenu(HMENU m){delete m;return true;}
int TrackPopupMenu(HMENU m,UINT,int x,int y,int,HWND,const RECT*){
    @autoreleasepool {
        picked=0;
        Modal modal;
        [m->menu popUpMenuPositioningItem:nil atLocation:fromPixels({x,y}) inView:nil];
        return int(picked);
    }
}
static NSString* alertPicture(HICON icon){
    const int id=icon?icon->id:100;
    return id==100?nil:[NSBundle.mainBundle pathForResource:id==102?@"alert-red":@"alert-amber" ofType:@"png"];
}
// A banner from macOS. It keeps the app's own icon, so the coloured one rides beside it.
static void postNotification(NSString* title,NSString* text,NSString* picture){
    auto args=NSProcessInfo.processInfo.arguments;
    // Tests and background runs must not ask anyone for permission.
    if([args containsObject:@"--test"] || [args containsObject:@"--background"] || !NSBundle.mainBundle.bundleIdentifier)return;
    static BannerDelegate* delegate=[BannerDelegate new];
    auto center=UNUserNotificationCenter.currentNotificationCenter;
    center.delegate=delegate;
    [center requestAuthorizationWithOptions:UNAuthorizationOptionAlert completionHandler:^(BOOL granted,NSError*){
        if(!granted)return;
        auto content=[UNMutableNotificationContent new];
        content.title=title;content.body=text;
        if(picture){
            // macOS moves the file it is given, so hand it a copy.
            auto copy=[NSTemporaryDirectory() stringByAppendingPathComponent:[NSUUID.UUID.UUIDString stringByAppendingString:@".png"]];
            if([NSFileManager.defaultManager copyItemAtPath:picture toPath:copy error:nil]){
                auto attachment=[UNNotificationAttachment attachmentWithIdentifier:@"level" URL:[NSURL fileURLWithPath:copy] options:nil error:nil];
                if(attachment)content.attachments=@[attachment];
            }
        }
        [center addNotificationRequest:[UNNotificationRequest requestWithIdentifier:NSUUID.UUID.UUIDString content:content trigger:nil] withCompletionHandler:nil];
    }];
}
bool Shell_NotifyIconW(DWORD what,NOTIFYICONDATAW* d){
    if(what==NIM_ADD)options=*d;
    else if(what==NIM_MODIFY){
        auto picture=alertPicture(d->hIcon);
        // nil puts the app's own icon back in the Dock.
        NSApp.applicationIconImage=picture?[[NSImage alloc] initWithContentsOfFile:picture]:nil;
        if(d->uFlags&NIF_INFO)postNotification(ns(d->szInfoTitle),ns(d->szInfo),picture);
    }
    else if(what==NIM_DELETE)options={};
    return true;
}
