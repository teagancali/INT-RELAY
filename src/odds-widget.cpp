#include "odds-widget.hpp"
#include <objidl.h>
#include <gdiplus.h>
#include "dash-logo.hpp"

namespace hud {
namespace {
constexpr wchar_t oddsClass[]=L"INTMON.OddsWidget";
constexpr unsigned long long turnMs=10000;
using Gdiplus::Color;
using Gdiplus::PointF;
using Gdiplus::RectF;
const Color rise(255,82,224,142),fall(255,255,104,98),amber(255,255,176,74),white(255,242,246,249),
            soft(255,160,168,180),dim(255,104,112,124);
}
void OddsWidget::open(Config& settings){
    config=&settings;
    if(window){ShowWindow(window,SW_SHOWNOACTIVATE);return;}
    static bool registered=false;
    if(!registered){
        WNDCLASSW wc{};wc.hInstance=GetModuleHandleW(nullptr);wc.lpfnWndProc=procedure;
        wc.lpszClassName=oddsClass;wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.style=CS_DBLCLKS;
        registered=RegisterClassW(&wc)!=0;
    }
    // Where it was left, or the upper right of the main screen.
    scale=GetDpiForSystem()/96.f;
    int w=config->oddsW,h=config->oddsH,x=config->oddsX,y=config->oddsY;
    if(w<200 || h<140){w=int(420*scale);h=int(300*scale);}
    RECT wanted{x,y,x+w,y+h};
    if(x<=-32000 || !MonitorFromRect(&wanted,MONITOR_DEFAULTTONULL)){
        MONITORINFO mi{sizeof(mi)};GetMonitorInfoW(MonitorFromPoint({0,0},MONITOR_DEFAULTTOPRIMARY),&mi);
        x=mi.rcWork.right-w-int(24*scale);y=mi.rcWork.top+int(24*scale);
    }
    const DWORD extra=WS_EX_LAYERED|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|(config->oddsOnTop?WS_EX_TOPMOST:0);
    window=CreateWindowExW(extra,oddsClass,L"INTMON odds",WS_POPUP,x,y,w,h,nullptr,nullptr,GetModuleHandleW(nullptr),this);
    if(!window)return;
    surface(w,h);
    turnedAt=GetTickCount64();fetchDue=0;
    tick();
    ShowWindow(window,SW_SHOWNOACTIVATE);
    SetTimer(window,1,33,nullptr);
}
void OddsWidget::close(){
    if(window){KillTimer(window,1);DestroyWindow(window);window=nullptr;}
    if(dc){DeleteDC(dc);dc=nullptr;}
    if(bitmap){DeleteObject(bitmap);bitmap=nullptr;}
    pixels=nullptr;width=height=0;grab=Grab::None;
}
void OddsWidget::surface(int w,int h){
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
void OddsWidget::render(int w,int h,unsigned long long now){
    using namespace Gdiplus;
    surface(w,h);
    // A failed resize leaves the smaller picture: never draw past its end.
    if(!pixels || width!=w || height!=h)return;
    Bitmap buffer(w,h,w*4,PixelFormat32bppPARGB,reinterpret_cast<BYTE*>(pixels));
    Graphics g(&buffer);
    // The dashes are thousands of small fills: they are drawn again only when
    // something they show has changed. The bar and the pulse go on top.
    const size_t at_=odds.empty()?0:showing%odds.size();
    const wstring key=format(L"%d %d %u %u %d %d %d %d %llu %llu %d",w,h,unsigned(at_),unsigned(odds.size()),int(inside),
        int(pointer.x),int(pointer.y),int(paused),(unsigned long long)updated,
        (unsigned long long)(updated?(utcSeconds()-updated)/60:0),int(fetching.valid()));
    const float s=std::max(.7f,std::min(w/420.f,h/300.f));
    const float pad=14*s,W=float(w),H=float(h);
    auto moving=[&]{
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        if(tipX>=0){
            const Color tip=tipUp?rise:fall;
            const float beat=float(now%1600)/1600,wave=(5+9*beat)*s;
            Pen ring(Color(BYTE(160*(1-beat)),tip.GetR(),tip.GetG(),tip.GetB()),1.2f*s);
            g.DrawEllipse(&ring,tipX-wave,tipY-wave,2*wave,2*wave);
            SolidBrush dot(tip);g.FillEllipse(&dot,tipX-3.5f*s,tipY-3.5f*s,7*s,7*s);
        }
        // Time until the next question, smooth across the whole width.
        SolidBrush track(Color(255,30,33,40));g.FillRectangle(&track,pad,H-7*s,W-2*pad,2*s);
        if(!odds.empty() && !paused && !inside){
            SolidBrush run(amber);
            g.FillRectangle(&run,pad,H-7*s,(W-2*pad)*std::min(1.f,float(now-turnedAt)/turnMs),2*s);
        }
        if(inside){
            Pen grip(Color(255,120,126,140),1.2f*s);
            for(int i=1;i<4;++i)g.DrawLine(&grip,W-4*s*i-2*s,H-3*s,W-3*s,H-4*s*i-2*s);
        }
    };
    if(key==stillOf && still.size()==size_t(w)*h){
        std::copy(still.begin(),still.end(),pixels);
        moving();
        return;
    }
    stillOf=key;tipX=-1;
    g.Clear(Color(0,0,0,0));
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintAntiAlias);
    // Everything grows with the window.
    auto rounded=[&](GraphicsPath& path,float x,float y,float bw,float bh,float r){
        path.AddArc(x,y,2*r,2*r,180.f,90.f);path.AddArc(x+bw-2*r,y,2*r,2*r,270.f,90.f);
        path.AddArc(x+bw-2*r,y+bh-2*r,2*r,2*r,0.f,90.f);path.AddArc(x,y+bh-2*r,2*r,2*r,90.f,90.f);
        path.CloseFigure();
    };
    {
        GraphicsPath card;rounded(card,.5f,.5f,W-1,H-1,14*s);
        SolidBrush back(Color(240,10,11,14));g.FillPath(&back,&card);
        Pen edge(inside?Color(255,86,90,104):Color(255,42,45,54),1);g.DrawPath(&edge,&card);
    }
    auto words=[&](const wstring& text,float x,float y,float bw,float bh,float size,Color color,
                   StringAlignment align=StringAlignmentNear,bool heavy=false,bool wrap=false){
        Font font(L"Segoe UI",size*s,heavy?FontStyleBold:FontStyleRegular,UnitPixel);
        StringFormat format;format.SetAlignment(align);format.SetTrimming(StringTrimmingEllipsisCharacter);
        if(!wrap)format.SetFormatFlags(StringFormatFlagsNoWrap);
        SolidBrush brush(color);
        g.DrawString(text.c_str(),int(text.size()),&font,RectF(x,y,bw,bh),&format,&brush);
    };
    auto button=[&](RECT& box,float x,float y,const wchar_t* mark){
        const float side=18*s;
        box={LONG(x),LONG(y),LONG(x+side),LONG(y+side)};
        if(!inside)return;
        const bool hot=PtInRect(&box,pointer);
        SolidBrush back(hot?Color(255,62,66,80):Color(255,30,33,42));
        GraphicsPath path;rounded(path,x,y,side,side,5*s);g.FillPath(&back,&path);
        words(mark,x-3*s,y+2*s,side+6*s,side,11,hot?white:soft,StringAlignmentCenter);
    };
    logo::dish(g,pad-2*s,pad-5*s,22*s,0);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    words(L"POLYMARKET",pad+24*s,pad-1*s,140*s,18*s,11,amber,StringAlignmentNear,true);
    button(closeBox,W-pad-18*s,pad-3*s,L"\u2715");
    button(nextBox,W-pad-40*s,pad-3*s,L"\u203a");
    button(pauseBox,W-pad-62*s,pad-3*s,paused?L"\u25b6":L"\u275a\u275a");
    button(previousBox,W-pad-84*s,pad-3*s,L"\u2039");
    chartBox={};
    gripBox={LONG(W-20*s),LONG(H-20*s),LONG(W),LONG(H)};
    if(odds.empty()){
        words(fetching.valid()?L"Asking Polymarket\u2026":L"Polymarket did not answer. Trying again shortly.",
              pad,H/2-10*s,W-2*pad,40*s,13,soft,StringAlignmentCenter,false,true);
    }else{
        const WireOdds& o=odds[showing%odds.size()];
        const auto& best=o.best();
        if(!inside){
            const wstring place=format(L"%u / %u",unsigned(showing%odds.size()+1),unsigned(odds.size()));
            words(place,W-pad-90*s,pad-1*s,90*s,18*s,11,dim,StringAlignmentFar);
        }
        const float top=pad+22*s,number=108*s;
        words(o.question,pad,top,W-2*pad-number-6*s,44*s,15,white,StringAlignmentNear,true,true);
        const auto& line=o.line.price;
        const bool charted=line.size()>2 && o.line.when.size()==line.size();
        // Choices under the chart when the window is tall enough for them.
        const float step=17*s,foot=H-pad-24*s;
        const int rows=o.choices.size()>1?std::clamp(int((H-255*s)/step),0,std::min(6,int(o.choices.size()))):0;
        const float chartTop=top+52*s,chartBottom=foot-rows*step-6*s;
        double shown=best.chance;
        wstring under=best.name.empty()?wstring(L"chance of yes"):best.name;
        if(charted && chartBottom-chartTop>30*s){
            chartBox={LONG(pad),LONG(chartTop),LONG(W-pad),LONG(chartBottom)};
            auto [lo,hi]=std::minmax_element(line.begin(),line.end());
            const double low=std::max(0.,*lo-.02),high=std::min(1.,*hi+.02);
            const int n=int(line.size());
            vector<PointF> at;
            for(int i=0;i<n;++i)at.push_back({pad+(W-2*pad-4*s)*i/(n-1),
                float(chartTop+4*s+(chartBottom-chartTop-8*s)*(high-line[i])/std::max(.0001,high-low))});
            for(int i=1;i<4;++i){
                Pen rule(Color(255,28,31,38),1);const float y=chartTop+(chartBottom-chartTop)*i/4;
                g.DrawLine(&rule,pad,y,W-pad,y);
            }
            const int reach=std::max(1,n/28);
            vector<bool> rose(n,line.back()>=line.front());
            for(int i=0;i<n;++i){
                const double by=line[std::min(n-1,i+reach)]-line[std::max(0,i-reach)];
                if(std::abs(by)>=.005)rose[i]=by>0;else if(i)rose[i]=rose[i-1];
            }
            // Short upright dashes under the line, bright at the top and fading.
            const float pitch=std::max(3.f,std::floor(4*s)),wide=std::max(1.f,std::floor(2*s)),
                        row=std::max(4.f,std::floor(7*s)),tall=std::max(3.f,row-2*std::floor(s+.5f));
            g.SetSmoothingMode(SmoothingModeNone);
            const float deep=std::max(1.f,(chartBottom-chartTop)*.9f);
            int k=0,column=0;
            for(float x=pad;x<=at.back().X;x+=pitch,++column){
                while(k+2<n && at[k+1].X<x)++k;
                const float span=at[k+1].X-at[k].X,part=span>0?std::clamp((x-at[k].X)/span,0.f,1.f):0;
                const float head=at[k].Y+(at[k+1].Y-at[k].Y)*part+2*s;
                const bool green=rose[part>.5f?k+1:k];
                int level=0;
                for(float y=chartBottom-row;y+tall>head;y-=row,++level){
                    const float a=std::max(y,head),b=y+tall;
                    float strength=std::max(.28f,.92f-(a-head)/deep);
                    if(logo::mix(column,level)>240)strength=std::min(1.f,strength*1.5f);
                    const Color base=green?rise:fall;
                    SolidBrush brush(Color(BYTE(255*strength),base.GetR(),base.GetG(),base.GetB()));
                    if(b-a>=1)g.FillRectangle(&brush,x,a,wide,b-a);
                }
            }
            g.SetSmoothingMode(SmoothingModeAntiAlias);
            for(int from=0;from<n-1;){
                int to=from+1;
                while(to<n-1 && rose[to]==rose[from])++to;
                Pen pen(rose[from]?rise:fall,1.8f*s);pen.SetLineJoin(LineJoinRound);
                g.DrawLines(&pen,at.data()+from,to-from+1);
                from=to;
            }
            auto mark=[&](int i,const wchar_t* name,bool above){
                Pen ring(white,1.2f*s);g.DrawEllipse(&ring,at[i].X-3*s,at[i].Y-3*s,6*s,6*s);
                const wstring text=name+format(L" %.0f%%",100*line[i]);
                const float x=std::clamp(at[i].X-30*s,pad,W-pad-60*s);
                const float y=std::clamp(above?at[i].Y-16*s:at[i].Y+4*s,chartTop-2*s,chartBottom-13*s);
                SolidBrush back(Color(220,10,11,14));g.FillRectangle(&back,x+6*s,y,48*s,13*s);
                words(text,x,y-1*s,60*s,15*s,10,soft,StringAlignmentCenter);
            };
            mark(int(hi-line.begin()),L"HIGH",true);mark(int(lo-line.begin()),L"LOW",false);
            const bool reading=inside && PtInRect(&chartBox,pointer);
            if(reading){
                const int i=std::clamp(int(std::lround((pointer.x-pad)/(W-2*pad-4*s)*(n-1))),0,n-1);
                Pen rule(Color(200,230,236,240),1);g.DrawLine(&rule,at[i].X,chartTop,at[i].X,chartBottom);
                SolidBrush dot(white);g.FillEllipse(&dot,at[i].X-4*s,at[i].Y-4*s,8*s,8*s);
                shown=line[i];
                const Tick now_=utcSeconds(),old=now_>o.line.when[i]?now_-o.line.when[i]:0;
                under=old<3600?wstring(L"under an hour ago"):old<7200?wstring(L"1 hour ago"):
                    old<36*3600?format(L"%llu hours ago",old/3600):format(L"%llu days ago",(old+43200)/86400);
            }else{tipX=at.back().X;tipY=at.back().Y;tipUp=rose.back();}
        }else words(L"No chart for this one",pad,(chartTop+chartBottom)/2,W-2*pad,20*s,12,dim,StringAlignmentCenter);
        words(format(L"%.0f%%",100*shown),W-pad-number,top-8*s,number,40*s,32,white,StringAlignmentFar,true);
        words(under,W-pad-number-40*s,top+31*s,number+40*s,17*s,11,amber,StringAlignmentFar);
        const int first=std::clamp(int(o.lead)-rows/2,0,std::max(0,int(o.choices.size())-rows));
        for(int i=0;i<rows;++i){
            const auto& choice=o.choices[size_t(first+i)];
            const bool lead=first+i==int(o.lead);
            const float y=chartBottom+6*s+i*step;
            words(choice.name,pad,y,W-2*pad-110*s,step,12,lead?white:soft);
            words(format(L"%.0f%%",100*choice.chance),W-pad-108*s,y,46*s,step,12,lead?white:soft,StringAlignmentFar,true);
            const int moved=int(std::lround(100*choice.move));
            words(moved?format(L"%ls%d",moved>0?L"+":L"",moved):wstring(L"\u00b7"),W-pad-52*s,y,52*s,step,12,
                  moved>0?rise:moved<0?fall:dim,StringAlignmentFar);
        }
        const double week=line.size()>2?best.chance-line.front():best.week;
        const int points=int(std::lround(100*week));
        words(format(L"7 days %ls%d pts",points>0?L"+":L"",points),pad,foot+6*s,130*s,17*s,11,points>0?rise:points<0?fall:soft);
        words(o.volume>=1e6?format(L"$%.1fM bet today",o.volume/1e6):format(L"$%.0fK bet today",o.volume/1e3),pad+130*s,foot+6*s,140*s,17*s,11,soft);
        if(updated){
            const Tick age=utcSeconds()>updated?utcSeconds()-updated:0;
            const bool stale=age>360;
            words(stale?L"not updating":age<60?wstring(L"just updated"):format(L"updated %llu min ago",age/60),
                  W-pad-130*s,foot+6*s,130*s,17*s,11,stale?fall:dim,StringAlignmentFar);
        }
    }
    g.Flush(FlushIntentionSync);
    still.assign(pixels,pixels+size_t(w)*h);
    moving();
}
void OddsWidget::present(){
    if(!window || !pixels)return;
    RECT r{};GetWindowRect(window,&r);
    POINT at{r.left,r.top},zero{};SIZE size{width,height};
    BLENDFUNCTION alpha{AC_SRC_OVER,0,255,AC_SRC_ALPHA};
    UpdateLayeredWindow(window,nullptr,&at,&size,dc,&zero,0,&alpha,ULW_ALPHA);
}
void OddsWidget::turn(int by){
    if(odds.empty())return;
    showing=(showing+odds.size()+by)%odds.size();
    turnedAt=GetTickCount64();
}
void OddsWidget::tick(){
    const auto now=GetTickCount64();
    if(fetching.valid() && fetching.wait_for(std::chrono::seconds(0))==std::future_status::ready){
        vector<WireOdds> next;
        try{next=fetching.get();}catch(...){}
        // A failed round keeps the old odds, which then say they are old.
        if(!next.empty()){
            const wstring kept=odds.empty()?wstring{}:odds[showing%odds.size()].link;
            odds=std::move(next);updated=utcSeconds();
            for(size_t i=0;i<odds.size();++i)if(odds[i].link==kept)showing=i;
            showing%=odds.size();
        }
    }
    if(!fetching.valid() && now>=fetchDue){
        fetchDue=now+(odds.empty()?30000:120000);
        fetching=std::async(std::launch::async,[]{return fetchOddsBoard(nullptr,3);});
    }
    // The pointer holds the question still, so it can be read.
    if(window){
        POINT p{};GetCursorPos(&p);RECT r{};GetWindowRect(window,&r);
        inside=grab!=Grab::None || PtInRect(&r,p);
        pointer=inside?POINT{p.x-r.left,p.y-r.top}:POINT{-1,-1};
    }
    if(inside || paused)turnedAt=now;
    else if(now-turnedAt>=turnMs)turn(1);
    render(width,height,now);
    present();
}
void OddsWidget::down(POINT p){
    if(PtInRect(&closeBox,p)){if(closed)closed();return;}
    if(PtInRect(&previousBox,p)){turn(-1);return;}
    if(PtInRect(&nextBox,p)){turn(1);return;}
    if(PtInRect(&pauseBox,p)){paused=!paused;return;}
    grab=PtInRect(&gripBox,p)?Grab::Size:PtInRect(&chartBox,p)?Grab::Chart:Grab::Move;
    GetCursorPos(&from);GetWindowRect(window,&start);
    SetCapture(window);
}
void OddsWidget::move(POINT){
    if(grab!=Grab::Move && grab!=Grab::Size)return;
    POINT p{};GetCursorPos(&p);
    const int dx=p.x-from.x,dy=p.y-from.y;
    if(grab==Grab::Move){
        SetWindowPos(window,nullptr,start.left+dx,start.top+dy,0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);
    }else{
        const int w=std::clamp(int(start.right-start.left)+dx,int(260*scale),int(1600*scale));
        const int h=std::clamp(int(start.bottom-start.top)+dy,int(190*scale),int(1100*scale));
        SetWindowPos(window,nullptr,0,0,w,h,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
        surface(w,h);
    }
}
void OddsWidget::up(){
    if(grab==Grab::None)return;
    const bool keep=grab!=Grab::Chart;
    grab=Grab::None;ReleaseCapture();
    if(keep && config){
        RECT r{};GetWindowRect(window,&r);
        config->oddsX=r.left;config->oddsY=r.top;config->oddsW=r.right-r.left;config->oddsH=r.bottom-r.top;
        if(save)save();
    }
}
void OddsWidget::menu(){
    HMENU m=CreatePopupMenu();
    AppendMenuW(m,MF_STRING,1,L"Open INTMON");
    AppendMenuW(m,MF_STRING|(config->oddsOnTop?MF_CHECKED:0),2,L"Keep on top");
    AppendMenuW(m,MF_SEPARATOR,0,nullptr);
    AppendMenuW(m,MF_STRING,3,L"Close widget");
    POINT p{};GetCursorPos(&p);SetForegroundWindow(window);
    const UINT cmd=TrackPopupMenu(m,TPM_RETURNCMD|TPM_RIGHTBUTTON,p.x,p.y,0,window,nullptr);
    DestroyMenu(m);
    if(cmd==1 && openApp)openApp();
    else if(cmd==2){
        config->oddsOnTop=!config->oddsOnTop;
        if(save)save();
        // Its place above or below other windows is set when it is made.
        close();open(*config);
    }else if(cmd==3 && closed)closed();
}
LRESULT CALLBACK OddsWidget::procedure(HWND w,UINT m,WPARAM wp,LPARAM lp){
    if(m==WM_NCCREATE)SetWindowLongPtrW(w,GWLP_USERDATA,LONG_PTR(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams));
    auto self=reinterpret_cast<OddsWidget*>(GetWindowLongPtrW(w,GWLP_USERDATA));
    if(!self || self->window!=w)return DefWindowProcW(w,m,wp,lp);
    const POINT p{short(LOWORD(lp)),short(HIWORD(lp))};
    switch(m){
    case WM_TIMER:self->tick();return 0;
    case WM_LBUTTONDOWN:self->down(p);return 0;
    case WM_MOUSEMOVE:self->move(p);return 0;
    case WM_LBUTTONUP:case WM_CAPTURECHANGED:self->up();return 0;
    case WM_LBUTTONDBLCLK:if(!PtInRect(&self->previousBox,p) && !PtInRect(&self->nextBox,p) && self->openApp)self->openApp();return 0;
    case WM_RBUTTONUP:self->menu();return 0;
    case WM_MOUSEACTIVATE:return MA_NOACTIVATE;
    case WM_NCHITTEST:return HTCLIENT;
    }
    return DefWindowProcW(w,m,wp,lp);
}
}
