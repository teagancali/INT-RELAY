// Custom build: the animated alert card.
#include "alert-card.hpp"
#include "blocks.hpp"
#include <algorithm>
#include <cmath>

namespace hud {
namespace {
constexpr wchar_t cardClass[]=L"INTMON.Alert";
constexpr int cardWide=480,cardHigh=208; // Device-independent pixels.
constexpr unsigned long long leaveMs=320;
float eased(float t){t=std::clamp(t,0.f,1.f);const float u=1-t;return 1-u*u*u;}
}
void AlertCard::surface(int w,int h){
    if(w==width && h==height && pixels)return;
    if(!dc)dc=CreateCompatibleDC(nullptr);
    BITMAPINFO bi{};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth=w;bi.bmiHeader.biHeight=-h;bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;
    void* memory=nullptr;
    HBITMAP next=CreateDIBSection(nullptr,&bi,DIB_RGB_COLORS,&memory,nullptr,0);
    if(!next)return;
    SelectObject(dc,next);
    if(bitmap)DeleteObject(bitmap);
    bitmap=next;pixels=static_cast<uint32_t*>(memory);width=w;height=h;
}
void AlertCard::render(int w,int h,unsigned long long ms){
    surface(w,h);
    if(!pixels || width!=w || height!=h)return;
    const float s=w/float(cardWide);
    auto p=[&](float v){return int(v*s+.5f);};
    const COLORREF color=alarm.level>=3?RGB(255,86,72):RGB(255,176,74),ground=RGB(8,9,11),
                   line=RGB(40,43,50),white=RGB(228,232,236),grey=RGB(122,128,138);
    auto box=[&](int l,int t,int r,int b,COLORREF c){blocks::rect(dc,l,t,r,b,c);};
    box(0,0,w,h,line);box(1,1,w-1,h-1,ground);
    // A title bar, like any terminal window's.
    box(1,1,w-1,p(24),color);
    SetBkMode(dc,TRANSPARENT);
    auto font=[&](float size,int weight){return CreateFontW(-p(size),0,0,0,weight,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Consolas");};
    HFONT plain=font(13,FW_NORMAL),heavy=font(13,FW_BOLD),large=font(14,FW_BOLD);
    auto old=SelectObject(dc,plain);
    auto measure=[&](const wstring& t){SIZE z{};GetTextExtentPoint32W(dc,t.c_str(),int(t.size()),&z);return int(z.cx);};
    auto write=[&](const wstring& t,int x,int y,int right,HFONT f,COLORREF ink,UINT flags=DT_LEFT){
        SelectObject(dc,f);SetTextColor(dc,ink);
        RECT r{x,y,right,y+p(20)};
        DrawTextW(dc,t.c_str(),int(t.size()),&r,flags|DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|DT_NOPREFIX);
    };
    // Each line deciphers itself from the left, one a little after the other.
    const auto frame=ms/45;
    auto decrypt=[&](const wstring& t,int x,int y,int right,HFONT f,COLORREF ink,COLORREF waiting,unsigned long long from){
        if(ms<from || t.empty())return;
        const size_t done=size_t(std::min<unsigned long long>(t.size(),t.size()*(ms-from)/700));
        if(done>=t.size()){write(t,x,y,right,f,ink);return;}
        const auto mixed=blocks::scrambled(t,done,frame);
        write(mixed,x,y,right,f,waiting);
        SelectObject(dc,f);
        const int saved=SaveDC(dc);
        IntersectClipRect(dc,x,y,std::min(right,x+measure(t.substr(0,done))),y+p(20));
        write(mixed,x,y,right,f,ink);
        RestoreDC(dc,saved);
    };
    const COLORREF cipher=RGB(82,224,142);
    decrypt(L"INTMON // "+alarm.word,p(12),p(3),w-p(90),heavy,ground,ground,0);
    write(alarm.time,w-p(90),p(3),w-p(12),heavy,ground,DT_RIGHT);
    // The place, in flat blocks.
    wstring where=alarm.place;
    int cell=p(4);
    while(cell>2 && blocks::width(where,cell)>w-p(84))--cell;
    blocks::text(dc,where,p(14),p(35),cell,color,std::clamp(float(ms>80?ms-80:0)/700,0.f,1.f),frame);
    blocks::beacon(dc,w-p(34),p(49),p(5),color,ms);
    const int x=p(14),right=w-p(14),label=p(92);
    box(x,p(70),right,p(70)+1,line);
    // The headline over two lines: every letter here is the same width.
    SelectObject(dc,large);
    const wstring said=L"> "+alarm.headline;
    const size_t room=size_t(std::max(8,(right-x)/std::max(1,measure(L"0"))));
    size_t cut=said.size();
    if(said.size()>room){cut=said.rfind(L' ',room);if(cut==wstring::npos || cut<room/2)cut=room;}
    decrypt(said.substr(0,cut),x,p(77),right,large,white,cipher,300);
    if(cut<said.size())decrypt(L"  "+said.substr(cut+(said[cut]==L' ')),x,p(95),right,large,white,cipher,550);
    write(L"outlets",x,p(122),label,plain,grey);
    // One square for each outlet, out of sixteen.
    const int dashes=std::clamp(alarm.outlets,1,16);
    for(int i=0;i<16;++i){
        const int at=label+i*p(12);
        box(at,p(126),at+p(9),p(138),i<dashes && ms>700+55ull*i?color:RGB(27,29,34));
    }
    if(ms>700+55ull*dashes)write(std::to_wstring(alarm.outlets),label+p(200),p(122),right,heavy,white);
    write(L"type",x,p(142),label,plain,grey);
    decrypt(alarm.detail,label,p(142),right,plain,white,cipher,850);
    box(x,p(168),right,p(168)+1,line);
    auto button=[&](RECT& r,int left,const wstring& name,bool solid){
        SelectObject(dc,heavy);
        const int wide=measure(name)+p(16);
        r={left,p(177),left+wide,p(198)};
        if(solid)box(r.left,r.top,r.right,r.bottom,color);
        else{box(r.left,r.top,r.right,r.bottom,line);box(r.left+1,r.top+1,r.right-1,r.bottom-1,ground);}
        write(name,r.left,r.top,r.right,heavy,solid?ground:white,DT_CENTER);
        return r.right+p(8);
    };
    const int after=button(snoozeBox,button(openBox,x,L"OPEN",true),L"SNOOZE 1H",false);
    button(closeBox,after,L"DISMISS",false);
    // A blinking cursor at a prompt.
    if(ms/530%2==0)box(right-p(9),p(179),right,p(196),color);
    SelectObject(dc,old);DeleteObject(plain);DeleteObject(heavy);DeleteObject(large);
    // GDI leaves alpha at zero; the whole card is solid.
    GdiFlush();
    for(size_t i=0;i<size_t(w)*h;++i)pixels[i]|=0xff000000u;
}
void AlertCard::show(const Alarm& next,bool animate){
    alarm=next;moving=animate;
    if(alarm.time.empty()){const auto t=blocks::localNow();alarm.time=format(L"%02d:%02d",t.tm_hour,t.tm_min);}
    static bool registered=false;
    if(!registered){
        WNDCLASSW wc{};wc.hInstance=GetModuleHandleW(nullptr);wc.lpfnWndProc=procedure;
        wc.lpszClassName=cardClass;wc.hCursor=LoadCursorW(nullptr,IDC_HAND);
        registered=RegisterClassW(&wc)!=0;
    }
    scale=GetDpiForSystem()/96.f;
    const int w=int(cardWide*scale),h=int(cardHigh*scale);
    MONITORINFO mi{sizeof(mi)};GetMonitorInfoW(MonitorFromPoint({0,0},MONITOR_DEFAULTTOPRIMARY),&mi);
    place={LONG(mi.rcWork.right-w-int(18*scale)),LONG(mi.rcWork.top+int(18*scale))};
    born=ticked=GetTickCount64();shown=leaving=0;
    if(!window)window=CreateWindowExW(WS_EX_LAYERED|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_TOPMOST,cardClass,L"INTMON alert",WS_POPUP,
                                      place.x,place.y,w,h,nullptr,nullptr,GetModuleHandleW(nullptr),this);
    if(!window)return;
    surface(w,h);
    tick();
    ShowWindow(window,SW_SHOWNOACTIVATE);
    SetTimer(window,1,16,nullptr);
}
void AlertCard::close(){
    if(window){KillTimer(window,1);DestroyWindow(window);window=nullptr;}
    if(dc){DeleteDC(dc);dc=nullptr;}
    if(bitmap){DeleteObject(bitmap);bitmap=nullptr;}
    pixels=nullptr;width=height=0;
}
void AlertCard::tick(){
    if(!window)return;
    const auto now=GetTickCount64();
    POINT cursor{};GetCursorPos(&cursor);
    RECT area{};GetWindowRect(window,&area);
    hovered=PtInRect(&area,cursor)!=0;
    if(!hovered && !leaving)shown+=now-ticked;
    ticked=now;
    if(!leaving && stale && stale())leaving=now;
    if(!leaving && shown>(alarm.level>=3?45000u:25000u))leaving=now;
    float in=moving?eased(float(now-born)/480):1,out=0;
    if(leaving){
        out=moving?float(now-leaving)/leaveMs:1;
        if(out>=1){close();return;}
    }
    render(width,height,moving?now-born:100000);
    // It comes in from the right edge and leaves the same way.
    POINT at{LONG(place.x+(1-in)*width*.6f+out*out*width*.6f),place.y};
    SIZE size{width,height};POINT zero{};
    BLENDFUNCTION alpha{AC_SRC_OVER,0,BYTE(255*std::clamp(in*(1-out),0.f,1.f)),AC_SRC_ALPHA};
    UpdateLayeredWindow(window,nullptr,&at,&size,dc,&zero,0,&alpha,ULW_ALPHA);
}
void AlertCard::click(POINT p){
    if(leaving)return; // Already on its way out.
    const int theatre=alarm.theatre;
    if(PtInRect(&closeBox,p)){if(dismiss)dismiss();leaving=GetTickCount64();return;}
    if(PtInRect(&snoozeBox,p)){if(snooze)snooze();leaving=GetTickCount64();return;}
    // Anywhere else opens the situation.
    leaving=GetTickCount64();
    if(openApp)openApp(theatre);
}
LRESULT CALLBACK AlertCard::procedure(HWND w,UINT m,WPARAM wp,LPARAM lp){
    if(m==WM_NCCREATE)SetWindowLongPtrW(w,GWLP_USERDATA,LONG_PTR(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams));
    auto* self=reinterpret_cast<AlertCard*>(GetWindowLongPtrW(w,GWLP_USERDATA));
    if(self)switch(m){
    case WM_TIMER:self->tick();return 0;
    case WM_LBUTTONUP:self->click({short(LOWORD(lp)),short(HIWORD(lp))});return 0;
    case WM_MOUSEACTIVATE:return MA_NOACTIVATE;
    case WM_NCHITTEST:return HTCLIENT;
    }
    return DefWindowProcW(w,m,wp,lp);
}
}
