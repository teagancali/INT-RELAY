#include "ai.hpp"
#include "hud.hpp"
#include "screensaver.hpp"
#include "updater.hpp"
#include "starter-layout.hpp"
#include <commdlg.h>
#include <shellapi.h>
#include <commctrl.h>
#include <dwmapi.h>
#include <objidl.h>
#include <gdiplus.h>
#include "dash-logo.hpp"
#include <uxtheme.h>
#include <future>

namespace hud {
namespace {
constexpr COLORREF bg=RGB(22,23,27),panel=RGB(39,41,47),fg=RGB(237,238,241),muted=RGB(176,182,191);
enum Control {
    GeneralTab=100, Readings, WidgetTab, SaverTab, AiTab, SourcesTab, AboutTab, Done, ColorPick, Bright, Level, Corner, Monitor, Scale, Margin,
    Shuffle, Animate, Meter, Graph, UnitC, UnitF, City, Search, Matches, Selected, Status, DefaultColor,
    Warning, SwitchInterval, TrackLaunches, SpaceXOnly, HideEmpty, Radius, LanguagePick, Startup, NowPlaying,
    GridWidth, GridHeight, WidthValue, HeightValue, HideStarlink, HideNorad, PublicIp, AirMap,
    GovernmentOnly, SatelliteMap, MarineMap, HideStationary, MarineCredit, ReadingList, ModePick,
    Priority, Sounds, ToggleReadings, UseUtc, ShuffleNow, SkinPick, FullMap, MapHighlights, WidgetMode, AlertsOnly,
    TabRule, TestSaver, LocationHeading, NewsFeeds, Credits, OriginalProject, StylePick, LayoutPick, EditLayout, Update=95, AutoUpdate, Clocks, CategoryFirst=170, HeadingFirst=190, ModesFirst=230, BandsFirst=234, MetricStart=400, InspectStart=600, AiUse=360, AiNews, AiAction, AiOllama, AiText, BrandWord, Clock24, MuteAll, HouseSource=900, SituationSource, SourceBox, SourceAdd, SourceSwitch=910, SourceDrop=930, Suggested=960
};
static_assert(Clocks<CategoryFirst && AiText<MetricStart);
// How the screen saver looks: the Dashboard, the map or the older wall.
enum SaverStyleChoice {DashboardStyle,MapStyle,WallStyle};
int styleOf(const DisplayOptions& c){return c.fullMap?MapStyle:c.dashboard?DashboardStyle:WallStyle;}
constexpr UINT_PTR CityTyping=9; // Suggestions wait for a pause in the typing.
constexpr UINT_PTR AiTick=10;    // Download progress on the AI page.
wstring aiLine(const ai::Status& s){
    const double gb=1024.*1024*1024;
    wstring line=s.state==ai::State::Checking?L"Checking…":
        s.state==ai::State::NoOllama?(ai::ollamaHere()?L"Ollama is installed but not running. Press Open Ollama.":L"Ollama is not installed yet. Start with step 1 below."):
        s.state==ai::State::Missing?L"Not installed. INTMON is running lean.":
        s.state==ai::State::Removing?L"Removing…":
        s.state==ai::State::Installed?format(L"Installed and ready. Uses %.1f GB of disk space.",s.disk/gb):
        s.total>0?format(L"Downloading… %.0f%%  (%.1f of %.1f GB). You can close this window.",100*s.done/s.total,s.done/gb,s.total/gb):
        wstring(L"Starting the download…");
    if(s.failing && s.state==ai::State::Installed)line=L"The model is not answering. Press Open Ollama, or quit Ollama and open it again.";
    if(!s.error.empty())line+=L"\n"+s.error;
    return line;
}
constexpr UINT refreshLanguage=WM_APP+22,refreshStartup=WM_APP+23,refreshStyle=WM_APP+33;
constexpr wchar_t settingsClass[]=L"norad-at-home.Settings";
// The control coordinates below use this compact layout as their reference.
constexpr int layoutWidth=460,layoutHeight=582;
Metric switchReading(int id){
    if(id>=MetricStart && id<MetricStart+EndMetric)return Metric(id-MetricStart);
    switch(id){
        case TrackLaunches:return LaunchBar;
        case NowPlaying:return MusicBar;
        case Meter:return MeterBar;
        case Graph:return GraphBar;
        default:return Count;
    }
}
constexpr wchar_t readingClass[]=L"norad-at-home.Readings";
constexpr auto categories=modes+1;
constexpr int categoryCount=ModeCount-1;
void fill(HDC dc,RECT r,COLORREF color){
    SetDCBrushColor(dc,color);
    FillRect(dc,&r,HBRUSH(GetStockObject(DC_BRUSH)));
}
// GDI+ paints just the control surfaces. Keep native text, focus and hit testing.
struct ControlPaint {
    Gdiplus::Graphics g;
    explicit ControlPaint(HDC dc):g(dc){
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias8x8);
        g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
    }
    static Gdiplus::Color tint(COLORREF rgb,int lift=0){
        auto channel=[&](int c){return BYTE(std::clamp(c+lift,0,255));};
        return {channel(GetRValue(rgb)),channel(GetGValue(rgb)),channel(GetBValue(rgb))};
    }
    void rounded(float x,float y,float w,float h,float radius,COLORREF rgb,bool highlight=false){
        using namespace Gdiplus;
        if(w<=0 || h<=0)return;
        float d=std::min({radius*2,w,h});
        GraphicsPath path;
        if(w==h && d==h)path.AddEllipse(x,y,w,h);
        else{
            path.AddArc(x,y,d,d,180,90);
            path.AddArc(x+w-d,y,d,d,270,90);
            path.AddArc(x+w-d,y+h-d,d,d,0,90);
            path.AddArc(x,y+h-d,d,d,90,90);
            path.CloseFigure();
        }
        if(highlight){
            LinearGradientBrush brush(PointF(x,y-1),PointF(x,y+h+1),tint(rgb,7),tint(rgb,-3));
            g.FillPath(&brush,&path);
        }else{
            SolidBrush brush(tint(rgb));g.FillPath(&brush,&path);
        }
    }
    void knob(float x,float y,float r,COLORREF rgb){
        Gdiplus::SolidBrush shade(Gdiplus::Color(58,0,0,0));
        g.FillEllipse(&shade,x-r,y-r+r*.17f,r*2,r*2);
        rounded(x-r,y-r,2*r,2*r,r,rgb,true);
    }
};
void paintSlider(const NMCUSTOMDRAW& draw,const Settings& settings){
    HWND slider=draw.hdr.hwndFrom;
    RECT area{},thumb{},channel{};
    GetClientRect(slider,&area);
    SendMessageW(slider,TBM_GETTHUMBRECT,0,LPARAM(&thumb));
    SendMessageW(slider,TBM_GETCHANNELRECT,0,LPARAM(&channel));
    fill(draw.hdc,area,bg);
    float scale=settings.dpi/96.f,r=6.5f*scale;
    float inset=r+2.5f*scale; // Keep the keyboard focus ring inside both endpoints.
    float left=std::max(float(channel.left),inset),right=std::min(float(channel.right),area.right-inset);
    if(right<=left)return;
    float x=std::clamp((thumb.left+thumb.right)*.5f,left,right);
    bool ticks=draw.hdr.idFrom!=Bright;
    float y=std::max(inset,(thumb.top+thumb.bottom)*.5f),h=4*scale;
    ControlPaint paint(draw.hdc);
    paint.rounded(left,y-h/2,right-left,h,h/2,RGB(75,80,91));
    paint.rounded(left,y-h/2,x-left,h,h/2,fg);
    if(ticks){
        int step=int(SendMessageW(slider,TBM_GETPOS,0,0));
        for(int i=0;i<maxGrid;++i){
            float tick=left+(right-left)*i/(maxGrid-1);
            paint.rounded(tick-scale,area.bottom-4*scale,2*scale,2*scale,scale,
                          i<step?fg:RGB(132,139,151));
        }
    }
    if(GetFocus()==slider && !(SendMessageW(slider,WM_QUERYUISTATE,0,0)&UISF_HIDEFOCUS)){
        Gdiplus::Pen focus(ControlPaint::tint(fg),scale);
        float outer=r+2*scale;
        paint.g.DrawEllipse(&focus,x-outer,y-outer,outer*2,outer*2);
    }
    paint.knob(x,y,r,fg);
}
wstring caption(HWND w){
    wchar_t s[256]{};
    GetWindowTextW(w,s,256);return s;
}
// Keep native list behavior and keyboard navigation. Paint the closed field
// in the same neutral gray as the command buttons, including print previews.
constexpr COLORREF buttonFace=RGB(60,62,67);
LRESULT CALLBACK comboFace(HWND w,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR,DWORD_PTR){
    if(msg==WM_ERASEBKGND)return 1;
    if(msg!=WM_PAINT && msg!=WM_PRINTCLIENT){
        auto result=DefSubclassProc(w,msg,wp,lp);
        if(msg==CB_SETCURSEL || msg==WM_SETFOCUS || msg==WM_KILLFOCUS || msg==WM_ENABLE)
            InvalidateRect(w,nullptr,FALSE);
        return result;
    }
    PAINTSTRUCT paint{};
    HDC dc=msg==WM_PAINT?BeginPaint(w,&paint):HDC(wp);
    RECT r{};GetClientRect(w,&r);
    int state=SaveDC(dc);
    auto px=[&](int n){return MulDiv(n,GetDpiForWindow(w),96);};
    bool enabled=IsWindowEnabled(w);
    fill(dc,r,bg);
    {
        ControlPaint art(dc);
        art.rounded(0,0,r.right,r.bottom,px(4),enabled?buttonFace:panel,true);
        Gdiplus::Pen pen(ControlPaint::tint(enabled?fg:muted),1.3f*px(4)/4);
        int x=r.right-px(14),y=r.bottom/2-px(2);
        art.g.DrawLine(&pen,x-px(4),y,x,y+px(4));
        art.g.DrawLine(&pen,x,y+px(4),x+px(4),y);
    }
    if(GetFocus()==w){
        RECT focus=r;InflateRect(&focus,-px(2),-px(2));DrawFocusRect(dc,&focus);
    }
    SelectObject(dc,HFONT(SendMessageW(w,WM_GETFONT,0,0)));
    SetTextColor(dc,enabled?fg:muted);SetBkMode(dc,TRANSPARENT);
    r.left+=px(9);r.right-=px(26);
    DrawTextW(dc,caption(w).c_str(),-1,&r,DT_SINGLELINE|DT_NOPREFIX|DT_END_ELLIPSIS|DT_VCENTER);
    RestoreDC(dc,state);
    if(msg==WM_PAINT)EndPaint(w,&paint);
    return 0;
}
void setupCombo(HWND box,int textHeight){
    SendMessageW(box,CB_SETITEMHEIGHT,WPARAM(-1),textHeight);
    SetWindowSubclass(box,comboFace,1,0);
}
void populate(HWND combo,const wstring& text){
    SendMessageW(combo,CB_ADDSTRING,0,LPARAM(text.c_str()));
}
void choose(HWND combo,int i){SendMessageW(combo,CB_SETCURSEL,i,0);}
void title(HWND parent,int id,const wstring& text){
    auto w=GetDlgItem(parent,id);
    if(w&&caption(w)!=text)SetWindowTextW(w,text.c_str());
}
bool scrollWheel(Settings& s,WPARAM wp){
    if(!s.readingList)return false;
    s.wheelDelta+=GET_WHEEL_DELTA_WPARAM(wp);
    int steps=s.wheelDelta/WHEEL_DELTA;
    s.wheelDelta%=WHEEL_DELTA;
    if(steps)s.scrollReadings(s.readingScroll-steps*s.px(108));
    return true;
}
LRESULT CALLBACK readingProcedure(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp){
    HWND parent=GetParent(hwnd);
    auto* s=reinterpret_cast<Settings*>(GetWindowLongPtrW(parent,GWLP_USERDATA));
    if(!s)return DefWindowProcW(hwnd,msg,wp,lp);
    switch(msg){
    case WM_ERASEBKGND:{
        RECT area{};GetClientRect(hwnd,&area);
        FillRect(HDC(wp),&area,s->background);return 1;
    }
    case WM_VSCROLL:{
        SCROLLINFO info{};info.cbSize=sizeof(info);info.fMask=SIF_ALL;
        GetScrollInfo(hwnd,SB_VERT,&info);
        int pos=info.nPos;
        switch(LOWORD(wp)){
        case SB_LINEUP:pos-=s->px(36);break;
        case SB_LINEDOWN:pos+=s->px(36);break;
        case SB_PAGEUP:pos-=int(info.nPage)-s->px(36);break;
        case SB_PAGEDOWN:pos+=int(info.nPage)-s->px(36);break;
        case SB_TOP:pos=0;break;
        case SB_BOTTOM:pos=info.nMax;break;
        case SB_THUMBTRACK:case SB_THUMBPOSITION:pos=info.nTrackPos;break;
        default:return 0;
        }
        s->scrollReadings(pos);return 0;
    }
    case WM_MOUSEWHEEL:scrollWheel(*s,wp);return 0;
    case WM_COMMAND:
        if((HIWORD(wp)==BN_SETFOCUS || (LOWORD(wp)==Radius && HIWORD(wp)==CBN_SETFOCUS)) && lp){
            RECT r{},bounds{};GetWindowRect(HWND(lp),&r);GetClientRect(hwnd,&bounds);
            MapWindowPoints(nullptr,hwnd,reinterpret_cast<POINT*>(&r),2);
            if(r.top<0)s->scrollReadings(s->readingScroll+r.top-s->px(3));
            else if(r.bottom>bounds.bottom)s->scrollReadings(s->readingScroll+r.bottom-bounds.bottom+s->px(3));
            return 0;
        }
        [[fallthrough]];
    case WM_DRAWITEM:case WM_CTLCOLORSTATIC:case WM_CTLCOLORBTN:case WM_CTLCOLORLISTBOX:
        return SendMessageW(parent,msg,wp,lp);
    }
    return DefWindowProcW(hwnd,msg,wp,lp);
}
LRESULT CALLBACK procedure(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp){
    auto* s=reinterpret_cast<Settings*>(GetWindowLongPtrW(hwnd,GWLP_USERDATA));
    if(msg==WM_NCCREATE){
        s=static_cast<Settings*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
        s->window=hwnd;SetWindowLongPtrW(hwnd,GWLP_USERDATA,LONG_PTR(s));
    }
    if(!s)return DefWindowProcW(hwnd,msg,wp,lp);
    switch(msg){
    case WM_CREATE:{
        BOOL dark=TRUE;DwmSetWindowAttribute(hwnd,20,&dark,sizeof(dark));
        s->background=CreateSolidBrush(bg);s->input=CreateSolidBrush(panel);
        s->build();return 0;
    }
    case WM_ACTIVATE:
        // Let the first paint finish before checking the shell shortcut again.
        if(LOWORD(wp)!=WA_INACTIVE && s->tab==Settings::GeneralPage)
            PostMessageW(hwnd,refreshStartup,0,0);
        break;
    case refreshStartup:
        if(s->tab==Settings::GeneralPage){
            s->runAtStartup=s->startup.enabled();
            if(auto control=GetDlgItem(hwnd,Startup))InvalidateRect(control,nullptr,FALSE);
        }
        return 0;
    case refreshStyle:
        s->build();SetFocus(GetDlgItem(hwnd,int(wp)));return 0;
    case refreshLanguage:
        s->build();SetFocus(GetDlgItem(hwnd,LanguagePick));return 0;
    case WM_DPICHANGED:{
        auto r=reinterpret_cast<RECT*>(lp);
        SetWindowPos(hwnd,nullptr,r->left,r->top,r->right-r->left,r->bottom-r->top,SWP_NOZORDER|SWP_NOACTIVATE);
        s->build();return 0;
    }
    case WM_ERASEBKGND:{
        RECT area{};GetClientRect(hwnd,&area);
        FillRect(HDC(wp),&area,s->background);return 1;
    }
    case WM_CTLCOLORSTATIC:case WM_CTLCOLORBTN:case WM_CTLCOLOREDIT:case WM_CTLCOLORLISTBOX:{
        auto dc=HDC(wp);
        bool field=msg==WM_CTLCOLOREDIT||msg==WM_CTLCOLORLISTBOX;
        bool emphasis=msg==WM_CTLCOLORSTATIC && (GetDlgCtrlID(HWND(lp))==Selected || GetDlgCtrlID(HWND(lp))==LocationHeading);
        SetBkColor(dc,field?panel:bg);SetTextColor(dc,(field || emphasis)?fg:muted);
        return LRESULT(field?s->input:s->background);
    }
    case WM_DRAWITEM:
        s->paintItem(*reinterpret_cast<DRAWITEMSTRUCT*>(lp));return TRUE;
    case WM_NOTIFY:{
        const auto* h=reinterpret_cast<NMHDR*>(lp);
        if(h->code==NM_CUSTOMDRAW && (h->idFrom==Bright || h->idFrom==GridWidth || h->idFrom==GridHeight)){
            auto& draw=*reinterpret_cast<NMCUSTOMDRAW*>(lp);
            if(draw.dwDrawStage==CDDS_PREPAINT){
                paintSlider(draw,*s);
                return CDRF_SKIPDEFAULT;
            }
        }
        break;
    }
    case WM_MOUSEWHEEL:
        if(scrollWheel(*s,wp))return 0;
        break;
    case WM_HSCROLL:
        if(lp){
            int id=GetDlgCtrlID(HWND(lp));
            int* value=id==Bright?&s->display().brightness:id==GridWidth?&s->cfg->columns:id==GridHeight?&s->cfg->rows:nullptr;
            if(!value)return 0;
            int pos=int(SendMessageW(HWND(lp),TBM_GETPOS,0,0));
            if(pos==*value)return 0;
            *value=pos;
            InvalidateRect(HWND(lp),nullptr,FALSE); // Refresh the filled portion of the rail too.
            s->sync();SendMessageW(s->owner,changedMsg,s->tab==Settings::SaverPage,0);
        }
        return 0;
    case WM_COMMAND:
        if(LOWORD(wp)==IDCANCEL||LOWORD(wp)==Done){DestroyWindow(hwnd);return 0;}
        if(LOWORD(wp)==IDOK){
            if((s->tab==Settings::WidgetPage || s->tab==Settings::SaverPage) && GetFocus()==GetDlgItem(hwnd,MapHighlights)){
                s->action(MapHighlights,EN_KILLFOCUS);
                SendDlgItemMessageW(hwnd,MapHighlights,EM_SETSEL,0,-1);
                return 0;
            }
            if(s->tab==Settings::GeneralPage&&GetFocus()==GetDlgItem(hwnd,City))s->action(Search,BN_CLICKED);
            else if(GetFocus()&&IsChild(hwnd,GetFocus()))SendMessageW(GetFocus(),BM_CLICK,0,0);
            return 0;
        }
        s->action(LOWORD(wp),HIWORD(wp));return 0;
    case WM_TIMER:
        if(wp==AiTick){
            if(s->tab!=Settings::AiPage){KillTimer(hwnd,AiTick);return 0;}
            const auto now=ai::status();
            if(int(now.state)!=s->aiShown)s->build();
            else SetWindowTextW(GetDlgItem(hwnd,AiText),aiLine(now).c_str());
            return 0;
        }
        if(wp==CityTyping){
            KillTimer(hwnd,CityTyping);
            if(s->tab==Settings::GeneralPage && s->lookup.query.size()>=2)PostMessageW(s->owner,searchMsg,0,0);
            return 0;
        }
        break;
    case WM_CLOSE:DestroyWindow(hwnd);return 0;
    case WM_DESTROY:
        DeleteObject(s->ui);DeleteObject(s->heading);DeleteObject(s->background);DeleteObject(s->input);
        s->ui=s->heading=nullptr;s->readingList=nullptr;s->window=nullptr;return 0;
    }
    return DefWindowProcW(hwnd,msg,wp,lp);
}
void presentSettings(HWND window){
    if(IsIconic(window))ShowWindow(window,SW_RESTORE);
    // A tray app can be launched with SW_HIDE. An explicit user request to
    // open Settings must not inherit that first-ShowWindow startup hint.
    if(!IsWindowVisible(window))
        SetWindowPos(window,HWND_TOP,0,0,0,0,SWP_SHOWWINDOW|SWP_NOMOVE|SWP_NOSIZE);
    SetForegroundWindow(window);
    RedrawWindow(window,nullptr,nullptr,RDW_INVALIDATE|RDW_FRAME|RDW_ERASE|RDW_ALLCHILDREN|RDW_UPDATENOW);
}
}
#include "feed-editor.inc"
#include "welcome.inc"
void Settings::open(HWND parent,Config& settings,bool show,HWND dialogOwner){
    if(window){
        if(show)presentSettings(window);
        return;
    }
    owner=parent;cfg=&settings;tab=GeneralPage;readingScroll=activeCategory=wheelDelta=0;
    displays=screens();
    auto instance=GetModuleHandleW(nullptr);
    WNDCLASSW wc{};
    wc.hInstance=instance;wc.lpszClassName=settingsClass;wc.lpfnWndProc=procedure;
    wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.hIcon=LoadIconW(instance,MAKEINTRESOURCEW(100));
    RegisterClassW(&wc);
    wc.lpszClassName=readingClass;wc.lpfnWndProc=readingProcedure;
    RegisterClassW(&wc);
    auto screen=displays.front();
    if(!cfg->monitor.empty())for(auto& item:displays)if(item.id==cfg->monitor)screen=item;
    dpi=int(screen.dpi);
    DWORD style=WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX|WS_CLIPCHILDREN;
    RECT frame{};
    AdjustWindowRectExForDpi(&frame,style,FALSE,0,dpi);
    auto a=screen.work;
    // Use the extra spacing only where it fits above the taskbar.
    int borderX=frame.right-frame.left,borderY=frame.bottom-frame.top;
    int w=borderX+std::clamp<int>(a.right-a.left-borderX,px(layoutWidth),px(700));
    int h=borderY+std::clamp<int>(a.bottom-a.top-borderY,px(layoutHeight),px(674));
    int x=a.left+std::max(0L,(a.right-a.left-w)/2);
    int y=a.top+std::max(0L,(a.bottom-a.top-h)/2);
    CreateWindowExW(0,settingsClass,L"INTMON",style,x,y,w,h,dialogOwner,nullptr,instance,this);
    if(window&&show){
        presentSettings(window);
        SetFocus(GetDlgItem(window,GeneralTab));
    }
}
void Settings::about(HWND parent,Config& settings){
    open(parent,settings);
    if(!window)return;
    tab=AboutPage;build();
    SetFocus(GetDlgItem(window,AboutTab));
}
void Settings::ai(HWND parent,Config& settings){
    open(parent,settings);
    if(!window)return;
    tab=AiPage;build();
    SetFocus(GetDlgItem(window,AiTab));
}
void Settings::sources(HWND parent,Config& settings){
    open(parent,settings);
    if(!window)return;
    tab=SourcesPage;build();
    SetFocus(GetDlgItem(window,SourcesTab));
}
void Settings::scrollReadings(int position){
    if(!readingList || categoryOffsets.empty())return;
    SCROLLINFO range{};range.cbSize=sizeof(range);range.fMask=SIF_POS;range.nPos=position;
    SetScrollInfo(readingList,SB_VERT,&range,TRUE);
    int next=GetScrollPos(readingList,SB_VERT),delta=readingScroll-next;
    if(!delta)return;
    // Move every row, including the ones beyond the current clipping rectangle.
    auto batch=BeginDeferWindowPos(256);
    for(HWND row=GetWindow(readingList,GW_CHILD);row && batch;row=GetWindow(row,GW_HWNDNEXT)){
        RECT r{};GetWindowRect(row,&r);
        MapWindowPoints(nullptr,readingList,reinterpret_cast<POINT*>(&r),2);
        batch=DeferWindowPos(batch,row,nullptr,r.left,r.top+delta,0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);
    }
    if(!batch || !EndDeferWindowPos(batch))return;
    readingScroll=next;
    int selected=0;
    while(selected+1<int(categoryOffsets.size()) && categoryOffsets[selected+1]<=next)++selected;
    if(selected!=activeCategory){
        InvalidateRect(GetDlgItem(window,CategoryFirst+activeCategory),nullptr,FALSE);
        activeCategory=selected;
        InvalidateRect(GetDlgItem(window,CategoryFirst+activeCategory),nullptr,FALSE);
    }
    RedrawWindow(readingList,nullptr,nullptr,RDW_INVALIDATE|RDW_ERASE|RDW_ALLCHILDREN);
}

void Settings::buildReadings(int top,int bottom){
    RECT area{};GetClientRect(window,&area);
    auto x=[&](int n){return MulDiv(n,area.right,700);};
    auto make=[&](HWND parent,int id,const wchar_t* title,int left,int y,int width,int h,bool label=false){
        auto handle=CreateWindowExW(0,label?L"STATIC":L"BUTTON",title,WS_CHILD|WS_VISIBLE|
            (label?SS_OWNERDRAW:BS_OWNERDRAW|BS_NOTIFY|WS_TABSTOP),left,y,width,h,
            parent,HMENU(INT_PTR(id)),GetModuleHandleW(nullptr),nullptr);
        SendMessageW(handle,WM_SETFONT,WPARAM(ui),0);
    };
    int restore=readingScroll;
    readingScroll=activeCategory=wheelDelta=0;
    categoryOffsets.clear();
    int height=bottom-top;
    make(window,ToggleReadings,L"",x(21),top,x(149),px(32));
    int navTop=top+px(40),navHeight=bottom-navTop;
    for(int i=0;i<categoryCount;++i){
        int start=MulDiv(i,navHeight,categoryCount),end=MulDiv(i+1,navHeight,categoryCount);
        make(window,CategoryFirst+i,cfg->tr(categories[i]),x(21),navTop+start,x(149),end-start-px(4));
    }
    readingList=CreateWindowExW(WS_EX_CONTROLPARENT,readingClass,L"",WS_CHILD|WS_VISIBLE|WS_CLIPCHILDREN|WS_VSCROLL,
        x(187),top,x(492),height,window,HMENU(INT_PTR(ReadingList)),GetModuleHandleW(nullptr),nullptr);
    if(!readingList)return;
    RECT list{};GetClientRect(readingList,&list);
    int width=list.right-px(9),gutter=px(10),col=(width-gutter)/2;
    int y=0;
    auto section=[&]{
        int i=int(categoryOffsets.size());
        categoryOffsets.push_back(y);
        make(readingList,HeadingFirst+i,cfg->tr(categories[i]),0,y,width,px(26),true);
        y+=px(32);
    };
    // Separate keyboard and pointer targets for the label and power switch.
    auto item=[&](int id,const wchar_t* text,int left,int span){
        auto metric=switchReading(id);
        if(metric!=Count){
            int body=span-px(57);
            make(readingList,InspectStart+metric,cfg->tr(text),left,y,body,px(30));
            left+=body+px(2);span=px(55);
        }
        make(readingList,id,cfg->tr(text),left,y,span,px(30));
    };
    auto pair=[&](int first,const wchar_t* a,int second,const wchar_t* b){
        item(first,a,0,col);
        item(second,b,col+gutter,col);
        y+=px(36);
    };
    auto metrics=[&](Metric a,Metric b){pair(MetricStart+a,names[a],MetricStart+b,names[b]);};
    auto instrument=[&](const Channel& spec){
        item(MetricStart+spec.id,spec.name,0,width);
        y+=px(36);
    };
    auto instruments=[&](Group group){
        for(auto& spec:channels)if(spec.group==group && !mapOnly(spec.id)){
            instrument(spec);
            if(spec.id==Road){instrument(channel(Roads));instrument(channel(RoadCameras));}
        }
    };
    // Categories are bookmarks into a single list. Nothing is filtered out.
    section();
    metrics(Cpu,Ram);
    metrics(Gpu,Disk);
    metrics(SystemInfo,Processes);
    metrics(Audio,Idle);
    pair(NowPlaying,L"Now playing",MetricStart+Battery,names[Battery]);
    pair(Meter,L"Segment meter",Graph,L"History graph");
    section();
    metrics(Temperatures,Fans);
    instruments(HardwareGroup);
    section();
    metrics(Rx,Tx);
    pair(MetricStart+Adapter,names[Adapter],PublicIp,L"Public IP");
    instruments(NetworkGroup);
    section();
    // Each filter follows its own reading, including in keyboard tab order.
    auto tracker=[&](int id,const wchar_t* name){
        item(id,name,0,width);y+=px(34);
    };
    auto filter=[&](int id,const wchar_t* label){
        item(id,label,px(14),width-px(14));y+=px(34);
    };
    tracker(MetricStart+Aircraft,names[Aircraft]);
    filter(AirMap,L"Flight map");
    filter(GovernmentOnly,L"Government aircraft only");
    y+=px(6);
    tracker(MetricStart+Marine,names[Marine]);
    filter(MarineMap,L"Marine map");
    filter(HideStationary,L"Hide stationary vessels");
    make(readingList,MarineCredit,L"Data: AISHub contributors   ·   www.aishub.net ↗",px(14),y,width-px(14),px(27));
    y+=px(35);
    instruments(TrafficGroup);
    section();
    instruments(RadioGroup);
    make(readingList,HeadingFirst+categoryCount,cfg->tr(L"Repeater filters"),0,y,width,px(26),true);
    y+=px(30);
    const wchar_t* filters[]={L"FM",L"DMR",L"D-STAR",L"Fusion",L"2 m",L"70 cm",L"Other"};
    for(int k=0;k<7;k++){
        int slot=(width+px(6))/4;
        make(readingList,ModesFirst+k,cfg->tr(filters[k]),(k%4)*slot,y+(k/4)*px(36),slot-px(6),px(30));
    }
    y+=px(72);
    section();
    tracker(TrackLaunches,L"Rocket launches");
    filter(SpaceXOnly,L"SpaceX only");
    filter(HideEmpty,L"Hide strip when no launches match");
    auto radiusText=CreateWindowExW(0,L"STATIC",cfg->tr(L"Search radius"),
        WS_CHILD|WS_VISIBLE|SS_NOPREFIX|SS_CENTERIMAGE,px(26),y,col-px(26),px(29),
        readingList,nullptr,GetModuleHandleW(nullptr),nullptr);
    auto radius=CreateWindowExW(0,L"COMBOBOX",L"",WS_CHILD|WS_VISIBLE|WS_TABSTOP|WS_VSCROLL|CBS_DROPDOWNLIST|CBS_HASSTRINGS,
        col+gutter,y,col,px(210),readingList,HMENU(INT_PTR(Radius)),GetModuleHandleW(nullptr),nullptr);
    for(auto control:{radiusText,radius})SendMessageW(control,WM_SETFONT,WPARAM(ui),0);
    setupCombo(radius,px(22));
    for(int i=0;i<int(std::size(launchRadii));++i){
        populate(radius,format(cfg->tr(L"%d miles"),launchRadii[i]));
        if(cfg->launchRadius==launchRadii[i])choose(radius,i);
    }
    y+=px(40);
    tracker(MetricStart+Satellites,names[Satellites]);
    filter(HideStarlink,L"Hide Starlink");
    filter(HideNorad,L"Hide NORAD-only satellites");
    filter(SatelliteMap,L"Ground map with cities");
    y+=px(6);
    instruments(SpaceGroup);
    section();
    metrics(Weather,Weekly);
    instruments(EarthGroup);
    section();
    pair(MetricStart+Clock,cfg->useUtc?L"UTC clock":names[Clock],MetricStart+LocalDate,names[LocalDate]);
    item(MetricStart+Uptime,names[Uptime],0,col);y+=px(36);
    instruments(TimeGroup);
    section();
    instrument(channel(PcPower));
    instrument(channel(EnergyUse));
    for(auto& spec:channels)if(spec.group==InfrastructureGroup && spec.id!=PcPower && spec.id!=EnergyUse)instrument(spec);
    section();
    instruments(NewsGroup);
    SCROLLINFO range{};range.cbSize=sizeof(range);
    range.fMask=SIF_RANGE|SIF_PAGE|SIF_POS;range.nPage=height;
    range.nMax=std::max(y,categoryOffsets.back()+height)-1;
    SetScrollInfo(readingList,SB_VERT,&range,TRUE);
    scrollReadings(restore);
}
void Settings::build(){
    // WM_SETREDRAW(TRUE) sets WS_VISIBLE even during WM_CREATE. Only
    // suspend and restore painting for an already visible settings window.
    const bool visible=IsWindowVisible(window);
    if(visible)SendMessageW(window,WM_SETREDRAW,FALSE,0);
    SetWindowTextW(window,(wstring(L"INTMON   /   ")+cfg->tr(L"Settings")).c_str());
    readingList=nullptr;
    while(HWND child=GetWindow(window,GW_CHILD))DestroyWindow(child);
    DeleteObject(ui);DeleteObject(heading);
    dpi=GetDpiForWindow(window);
    ui=CreateFontW(-px(14),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,cfg->locale().font);
    heading=CreateFontW(-px(14),0,0,0,FW_SEMIBOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,cfg->locale().font);
    // Spread rows and widen labels while keeping native control heights and font sizes.
    RECT client{};
    GetClientRect(window,&client);
    auto horizontal=[&](int x){return MulDiv(x,client.right,layoutWidth);};
    int offset=0;
    auto child=[&](const wchar_t* cls,int id,const wstring& label,int x,int y,int w,int h,DWORD style){
        int left=horizontal(x),top=MulDiv(y+offset,client.bottom,layoutHeight);
        auto handle=CreateWindowExW(0,cls,label.c_str(),WS_CHILD|WS_VISIBLE|style,
            left,top,horizontal(x+w)-left,px(h),window,HMENU(INT_PTR(id)),GetModuleHandleW(nullptr),nullptr);
        SendMessageW(handle,WM_SETFONT,WPARAM(ui),0);return handle;
    };
    auto button=[&](int id,const wstring& text,int x,int y,int w,int h=37){
        return child(L"BUTTON",id,text,x,y,w,h,WS_TABSTOP|BS_OWNERDRAW);
    };
    auto text=[&](const wstring& str,int x,int y,int w,int h=22,int id=-1){
        child(L"STATIC",id,str,x,y,w,h,SS_NOPREFIX);
    };
    auto combo=[&](int id,int x,int y,int width){
        auto box=child(L"COMBOBOX",id,L"",x,y,width,210,WS_TABSTOP|WS_VSCROLL|CBS_DROPDOWNLIST|CBS_HASSTRINGS);
        setupCombo(box,px(22));return box;
    };
    auto tr=[&](const wchar_t* key){return cfg->tr(key);};
    auto locationSearch=[&](int y){
        auto input=child(L"EDIT",City,lookup.query,20,y,301,34,ES_AUTOHSCROLL|WS_BORDER|WS_TABSTOP);
        SendMessageW(input,EM_SETLIMITTEXT,100,0);
        button(Search,tr(L"Search"),331,y-1,109,36);
        auto cities=combo(Matches,20,y+45,420);
        populate(cities,tr(lookup.results.empty()?L"Search to choose a new location":L"Choose a location"));
        for(const auto& p:lookup.results)populate(cities,p.name+p.region);
        choose(cities,0);
    };
    auto updates=[&](int x,int y,int width){
        if(!panelOnly && update::available())
            button(Update,newVersion.empty()?L"Check for updates":L"Update to "+newVersion,x,y,width,34);
    };
    auto styles=[&](int y){
        auto box=combo(StylePick,245,y,195);
        for(auto name:{L"Dashboard",L"Full size map",L"Classic wall"})populate(box,name);
        choose(box,styleOf(cfg->screenSaver));
    };
    // The saved Dashboard layouts. The first row follows the Dashboard itself.
    auto layouts=[&](int x,int y,int width,const wchar_t* first){
        auto box=combo(LayoutPick,x,y,width);
        populate(box,first);
        int row=0,selected=0;
        for(const auto& name:layoutNames()){
            populate(box,name);++row;
            if(name==display().layout)selected=row;
        }
        choose(box,selected);
    };
    auto monitors=[&](int x,int y,int width){
        displays=screens();
        auto mon=combo(Monitor,x,y,width);populate(mon,tr(L"Primary display"));
        int selected=0;
        for(size_t i=0;i<displays.size();i++){
            auto& s=displays[i];
            populate(mon,format(tr(L"Display %u   ·   %ld × %ld"),unsigned(i+1),s.work.right-s.work.left,s.work.bottom-s.work.top));
            if(s.id==display().monitor)selected=int(i)+1;
        }
        choose(mon,selected);
    };
    const wchar_t* sections[]={L"General",L"Readings",L"Widget",L"Screen Saver",L"AI",L"Sources",L"About"};
    static_assert(std::size(sections)==PageCount && AboutTab-GeneralTab+1==PageCount);
    for(int i=0;i<PageCount;++i){
        int span=(layoutWidth-16)/PageCount;
        button(GeneralTab+i,tr(sections[i]),8+i*span,10,span);
    }
    // Keep rules one physical pixel thick, including at fractional display scales.
    auto divider=[&](int inset,int y,int extra=0){
        auto rule=child(L"STATIC",TabRule,L"",inset,y,layoutWidth-2*inset,1,SS_OWNERDRAW);
        SetWindowPos(rule,nullptr,horizontal(inset),MulDiv(y,client.bottom,layoutHeight)+extra,
                     horizontal(layoutWidth-inset)-horizontal(inset),1,SWP_NOZORDER|SWP_NOACTIVATE);
    };
    divider(8,10,px(37));
    if(tab==GeneralPage){
        runAtStartup=startup.enabled();
        auto startupButton=button(Startup,tr(L"Run at startup"),20,63,205,34);
        if(startup.path.empty())EnableWindow(startupButton,FALSE);
        button(UseUtc,tr(L"Use UTC (Zulu)"),235,63,120,34);
        button(Clock24,tr(L"24-hour"),360,63,80,34);
        text(tr(L"Language"),20,118,204);
        auto language=combo(LanguagePick,245,111,195);
        for(auto& item:locales)populate(language,item.name);
        choose(language,int(cfg->language));
        text(tr(L"Temperature unit"),20,163,204);
        button(UnitC,L"°C",245,154,95,34);
        button(UnitF,L"°F",345,154,95,34);
        button(AlertsOnly,tr(L"Alerts only"),20,196,420,32);
        divider(20,237);
        auto section=child(L"STATIC",LocationHeading,tr(L"Current location"),20,249,158,22,SS_NOPREFIX);
        auto place=child(L"STATIC",Selected,L"",180,249,260,22,SS_RIGHT|SS_NOPREFIX|SS_ENDELLIPSIS);
        for(HWND label:{section,place})SendMessageW(label,WM_SETFONT,WPARAM(heading),0);
        text(tr(L"Weather, launches, aircraft, satellites and vessels share this location."),20,271,420,38);
        text(tr(L"Find a city or postal code"),20,307,420);
        locationSearch(329);
        text(L"",20,407,420,40,Status);
        divider(20,449);
        text(tr(L"Open-Meteo receives searches and weather coordinates, OpenStreetMap receives searches Open-Meteo cannot answer, adsb.lol receives flight coordinates and Open Waters receives the marine search area. Launch and satellite distances stay local."),20,460,420,70);
        button(NewsFeeds,L"News feeds…",20,534,134,34);
        updates(162,534,164);
    }else if(tab==SaverPage && styleOf(cfg->screenSaver)==DashboardStyle){
        const auto& options=cfg->screenSaver;
        text(L"Style",20,64,204);
        styles(59);
        text(L"Layout",20,104,204);
        layouts(245,99,195,L"Same as my Dashboard");
        if(!panelOnly){
            button(EditLayout,options.layout==saverLayoutName?L"Edit layout…":L"Customize layout…",245,139,195,34);
            text(options.layout==saverLayoutName?
                L"Opens on the Dashboard. Move, resize, add or remove panels there, and every change is kept.":
                L"Makes a separate copy called “Screen saver”, so changes to it leave your Dashboard alone.",20,182,420,40);
        }
        divider(20,232);
        button(Clocks,L"World clocks along the top",20,246,420,32);
        button(Animate,L"Motion and fades",20,284,420,32);
        text(tr(L"Brightness"),20,334,150);
        text(L"",186,334,48,22,Level);
        auto track=child(TRACKBAR_CLASSW,Bright,L"",240,330,204,32,WS_TABSTOP|TBS_HORZ|TBS_NOTICKS);
        SendMessageW(track,TBM_SETRANGE,TRUE,MAKELPARAM(20,100));
        SendMessageW(track,TBM_SETPOS,TRUE,options.brightness);
        text(tr(L"Monitor"),20,378,180);
        monitors(20,400,420);
        text(L"Night mode also warms the screen saver.",20,444,420);
    }else if(tab==WidgetPage || tab==SaverPage){
        const bool saver=tab==SaverPage;
        const int style=styleOf(display()),lower=saver?44:0; // The Style row comes first.
        if(saver){text(L"Style",20,64,204);styles(59);}
        if(!saver)button(WidgetMode,tr(L"Widget mode"),20,56,420,32);
        offset=saver?lower:42;
        text(tr(L"Primary color"),20,58,155);
        button(ColorPick,tr(L"Choose color"),20,78,134,36);
        button(DefaultColor,tr(L"Reset"),160,78,72,36);
        text(tr(L"Brightness"),245,58,130);
        text(L"",398,58,48,22,Level);
        auto track=child(TRACKBAR_CLASSW,Bright,L"",240,81,204,32,WS_TABSTOP|TBS_HORZ|TBS_NOTICKS);
        SendMessageW(track,TBM_SETRANGE,TRUE,MAKELPARAM(20,100));
        SendMessageW(track,TBM_SETPOS,TRUE,display().brightness);
        if(saver)offset=lower+8;
        text(tr(L"Monitor"),20,118,180);
        monitors(20,138,saver?420:204);
        if(!saver){
            text(tr(L"Anchor corner"),245,118,182);
            auto corner=combo(Corner,245,138,195);
            for(auto label:corners)populate(corner,tr(label));
            choose(corner,cfg->corner);
            text(tr(L"UI scale"),20,169,180);text(tr(L"Edge margin"),245,169,182);
            auto margin=combo(Margin,245,189,195);
            for(int v=0;v<=120;v+=5)populate(margin,format(L"%d px",v));
            choose(margin,cfg->margin/5);
            auto dimension=[&](int id,int readout,const wchar_t* label,int x,int w,int value){
                text(label,x,220,54,20);
                child(L"STATIC",readout,L"",x+54,220,w-54,20,SS_RIGHT|SS_NOPREFIX|SS_CENTERIMAGE);
                auto slider=child(TRACKBAR_CLASSW,id,label,x-4,240,w+8,25,WS_TABSTOP|TBS_HORZ|TBS_AUTOTICKS);
                SendMessageW(slider,TBM_SETRANGE,TRUE,MAKELPARAM(1,maxGrid));
                SendMessageW(slider,TBM_SETPAGESIZE,0,1);
                SendMessageW(slider,TBM_SETPOS,TRUE,value);
            };
            dimension(GridWidth,WidthValue,tr(L"Width"),20,204,cfg->columns);
            dimension(GridHeight,HeightValue,tr(L"Height"),245,195,cfg->rows);
        }
        auto addScale=[&](int x,int y,int width){
            auto size=combo(Scale,x,y,width);
            int pos=0;
            for(auto scale:scales){
                populate(size,format(L"%d%%    ·    %d px",scale,320*scale/100));
                if(scale==display().scale)choose(size,pos);
                pos++;
            }
        };
        if(saver)offset=lower-73;
        else addScale(20,189,204);
        text(tr(L"Switching pace"),20,271,204);
        auto interval=combo(SwitchInterval,245,266,195);
        for(int i=0;i<int(std::size(switchIntervals));++i){
            int seconds=switchIntervals[i];
            populate(interval,seconds==originalSwitchSeconds?tr(L"~4 s per shuffle (original)"):
                     seconds<60?format(tr(L"~%d s per shuffle"),seconds):format(tr(L"~%d min per shuffle"),seconds/60));
            if(seconds==display().switchSeconds)choose(interval,i);
        }
        if(saver){
            offset=lower-61;
            button(Shuffle,tr(L"Shuffle sections"),20,300,420,32);
        }else{
            // Separate native buttons keep mouse, touch and keyboard activation
            // independent. Reserve the same switch width at every monitor DPI.
            int switchWidth=MulDiv(px(60),layoutWidth,client.right);
            button(ShuffleNow,tr(L"Shuffle sections"),20,300,420-switchWidth-3,32);
            button(Shuffle,tr(L"Automatic shuffle"),440-switchWidth,300,switchWidth,32);
        }
        if(saver)offset=lower-61;
        if(saver)button(Animate,tr(L"Fade between readings"),20,338,420,32);
        else{
            button(Animate,tr(L"Fade between readings"),20,338,204,32);
            button(MuteAll,L"Mute all sound",236,338,204,32);
        }
        if(saver)offset=lower-61;
        else button(FullMap,tr(L"Full size map"),20,376,204,32);
        if(!saver || style==MapStyle){
            if(saver)text(L"Reports shown for each reading (1–"+std::to_wstring(mapFeedLimit)+L")",20,383,360);
            else text(wstring(tr(L"Per reading"))+format(L" (1–%d)",int(mapFeedLimit)),245,383,144);
            auto count=child(L"EDIT",MapHighlights,std::to_wstring(display().mapStopLimit()),
                             390,380,50,24,ES_CENTER|ES_NUMBER|WS_BORDER|WS_TABSTOP);
            SendMessageW(count,EM_SETLIMITTEXT,2,0);
        }
        if(saver){
            offset=lower-(style==MapStyle?59:97);
            text(tr(L"UI scale"),20,419,204);
            addScale(245,414,195);
            offset+=40;
        }
        text(tr(L"Skin"),20,419,204);
        auto skin=combo(SkinPick,245,414,195);
        // Keep stored skin IDs and custom skins independent of the menu order.
        const auto& options=skins();
        auto addSkin=[&](size_t index){
            auto row=SendMessageW(skin,CB_ADDSTRING,0,LPARAM(tr(options[index].name.c_str())));
            if(row<0)return;
            SendMessageW(skin,CB_SETITEMDATA,row,index);
            if(display().skin==index)choose(skin,int(row));
        };
        addSkin(Skin::Default);
        addSkin(Skin::Quasar);
        for(size_t i=1;i<options.size();++i)if(i!=Skin::Quasar)addSkin(i);
        if(!saver){
            text(L"Readings shown",20,454,204);
            layouts(245,449,195,L"Same as the Dashboard");
        }
    }else if(tab==ReadingsPage){
        text(tr(L"Operating mode"),14,69,105);
        auto mode=combo(ModePick,123,65,104);
        for(auto key:modes)populate(mode,tr(key));
        SendMessageW(mode,CB_SETMINVISIBLE,ModeCount,0);
        SendMessageW(mode,CB_SETDROPPEDWIDTH,px(185),0);
        choose(mode,int(cfg->mode));
        button(Priority,tr(L"Event priority"),235,62,102,32);
        button(Sounds,tr(L"Sound effects"),344,62,102,32);
        buildReadings(MulDiv(105,client.bottom,layoutHeight),MulDiv(524,client.bottom,layoutHeight));
        // Only show actionable warnings, in the space beside Done.
        text(L"",14,532,310,42,Warning);
    }else if(tab==AiPage){
        const auto now=ai::status();
        aiShown=int(now.state);
        auto title=child(L"STATIC",-1,L"AI model (optional)",20,60,420,22,SS_NOPREFIX);
        SendMessageW(title,WM_SETFONT,WPARAM(heading),0);
        text(L"Adds short summaries to the Newswire and the Analysis page. It runs on this computer, so no headline or question leaves it. Everything else works the same without it.",20,86,420,56);
        divider(20,150);
        child(L"STATIC",AiText,aiLine(now).c_str(),20,164,420,62,SS_NOPREFIX);
        const bool ready=now.state==ai::State::Installed;
        const wchar_t* action=now.state==ai::State::Downloading?L"Cancel download":ready?L"Remove the model":L"Install the model";
        auto act=button(AiAction,action,20,234,200,36);
        if(now.state==ai::State::NoOllama || now.state==ai::State::Checking || now.state==ai::State::Removing)EnableWindow(act,FALSE);
        const bool openable=(now.state==ai::State::NoOllama || now.failing) && ai::ollamaHere();
        button(AiOllama,openable?L"Open Ollama":now.state==ai::State::NoOllama?L"Get Ollama (free)…":L"Ollama website…",232,234,208,36);
        divider(20,280);
        button(AiUse,L"Use the AI model in INTMON",20,290,420,32);
        auto news=button(AiNews,L"Short summaries on the Newswire",20,326,420,32);
        if(!cfg->aiEnabled)EnableWindow(news,FALSE);
        divider(20,368);
        text(L"How to set it up\n"
             L"1. Get Ollama (free), install it and open it once. It then sits by the clock.\n"
             L"2. Press Install the model here. It is Qwen 3.5 (4B), about 4 GB.\n"
             L"3. Wait for Installed and ready, then turn on Use the AI model.\n"
             L"If it stops working, press Open Ollama.",20,378,420,108);
        text(L"It uses about 5 GB of memory while answering and can be wrong, so its answers are marked AI. Removing it frees the disk space.",20,488,420,36);
        SetTimer(window,AiTick,1000,nullptr);
    }else if(tab==SourcesPage){
        auto title=child(L"STATIC",-1,L"OSINTwire sources",20,60,420,22,SS_NOPREFIX);
        SendMessageW(title,WM_SETFONT,WPARAM(heading),0);
        text(L"What the OSINTwire reads. Posts are unverified.",20,82,420,22);
        button(HouseSource,L"Built-in X list",20,108,420,32);
        divider(20,148);
        text(L"Open source reporting",20,156,420,22);
        int cell=0;
        auto choice=[&](int id,const wstring& name){
            button(id,name,20+(cell%2)*213,178+(cell/2)*28,207,26);++cell;
        };
        for(int i=0;i<int(std::size(suggestedSources));++i)choice(Suggested+i,suggestedSources[i].name);
        choice(SituationSource,L"Monitor the Situation");
        divider(20,320);
        text(L"Added by you",20,326,420,22);
        int mine=0;
        for(size_t i=0;i<cfg->sources.size() && mine<int(maxSources);++i){
            const auto& source=cfg->sources[i];
            if(suggestedSource(source.address))continue;
            const int x=20+(mine%2)*213,y=350+(mine/2)*32;++mine;
            button(SourceSwitch+int(i),sourceName(source.address),x,y,171,28);
            button(SourceDrop+int(i),L"\u00d7",x+175,y,32,28);
        }
        if(!mine)text(L"Nothing yet.",20,350,420,22);
        child(L"EDIT",SourceBox,L"",20,482,330,24,ES_AUTOHSCROLL|WS_BORDER|WS_TABSTOP);
        button(SourceAdd,L"Add",358,478,82,32);
        text(sourceNote.empty()?L"Paste an X list link or an RSS feed address.":sourceNote,20,510,420,20);
    }else if(tab==AboutPage){
        auto icon=child(L"STATIC",-1,L"",20,62,48,48,SS_ICON|SS_REALSIZECONTROL);
        SendMessageW(icon,STM_SETICON,WPARAM(LoadImageW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(100),IMAGE_ICON,px(48),px(48),LR_SHARED)),0);
        SetWindowPos(icon,nullptr,0,0,px(48),px(48),SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
        auto title=[&](const wchar_t* label,int x,int y){
#ifdef __APPLE__
            const int end=y<100?276:440; // Clear of the update button
            auto handle=child(L"STATIC",-1,label,x,y,end-x,22,SS_NOPREFIX);
#else
            auto handle=child(L"STATIC",-1,label,x,y,440-x,22,SS_NOPREFIX);
#endif
            SendMessageW(handle,WM_SETFONT,WPARAM(heading),0);
        };
        child(L"STATIC",BrandWord,L"INTMON",64,61,170,24,SS_OWNERDRAW);
        text(L"Version " APP_VERSION,64,84,200);
        updates(280,70,160);
        text(L"Live public data on a map, a dashboard, a newswire and a screen saver.",20,122,420,40);
        divider(20,166);
        title(L"Where it came from",20,180);
        text(L"INTMON started from NORAD@home 1.30.0, an open source program by Chris Toumanian (ZIPFX). That project is the base. Teagan Cali has since rebuilt and upgraded most of what you see: the movable dashboard, the national and world maps, the Newswire, the news sources, night mode, the look and the speed.",20,204,420,90);
        divider(20,300);
        title(L"Free and open source",20,314);
        text(L"INTMON is open source under the MIT License, like the original. Use it, change it, share it or sell it. Just keep the license notice with any copy.",20,338,420,44);
        text(L"The live data belongs to its sources, and some of them set their own terms.",20,386,420,26);
        divider(20,424);
        text(L"Not connected with or endorsed by NORAD or any government.",20,438,420,40);
        if(update::available())button(AutoUpdate,L"Check for updates when the app opens",20,484,420,32);
        button(Credits,L"Credits and licenses",20,534,140,34);
        button(OriginalProject,L"Original project",168,534,120,34);
    }
    offset=0;
    if(tab==SaverPage)button(TestSaver,tr(L"Test"),20,534,106,34);
    button(Done,tr(L"Done"),334,534,106,34);
    sync();
    if(visible){
        SendMessageW(window,WM_SETREDRAW,TRUE,0);
        RedrawWindow(window,nullptr,nullptr,RDW_INVALIDATE|RDW_ERASE|RDW_ALLCHILDREN);
    }
}
static bool optionAvailable(const Config& c,int id){
    if(id>=ModesFirst && id<BandsFirst+3)return c.on(Repeater);
    switch(id){
    case AirMap:case GovernmentOnly:return c.on(Aircraft);
    case MarineMap:case HideStationary:return c.on(Marine);
    case HideStarlink:case HideNorad:case SatelliteMap:return c.on(Satellites);
    case Radius:case SpaceXOnly:case HideEmpty:return c.launches;
    case PublicIp:return c.on(Adapter);
    default:return true;
    }
}
bool Settings::checked(int id)const{
    if(tab==ReadingsPage && !optionAvailable(*cfg,id))return false;
    if(id>=ModesFirst && id<BandsFirst)return cfg->radioModes&(1u<<(id-ModesFirst));
    if(id>=BandsFirst && id<BandsFirst+3)return cfg->radioBands&(1u<<(id-BandsFirst));
    if(id>=SourceSwitch && id<SourceDrop){const size_t at=size_t(id-SourceSwitch);return at<cfg->sources.size() && cfg->sources[at].on;}
    if(id>=Suggested && id<Suggested+int(std::size(suggestedSources))){
        const auto& s=suggestedSources[id-Suggested];
        return std::any_of(cfg->sources.begin(),cfg->sources.end(),[&](const PostSource& p){return p.address==s.address && p.on;});
    }
    switch(id){
    case AlertsOnly:return cfg->alertsOnly;
    case UseUtc:return cfg->useUtc;
    case Clock24:return cfg->clock24;
    case Priority:return cfg->priority;
    case Sounds:return cfg->tones;
    case Startup:return runAtStartup;
    case NowPlaying:return cfg->nowPlaying;
    case PublicIp:return cfg->publicIp && cfg->on(Adapter);
    case Shuffle:return display().shuffle;
    case Animate:return display().animate;
    case MuteAll:return cfg->mute;
    case HouseSource:return cfg->houseOn;
    case SituationSource:return cfg->situation;
    case FullMap:return display().fullMap;
    case AutoUpdate:return cfg->checkUpdates;
    case AiUse:return cfg->aiEnabled;
    case AiNews:return cfg->aiEnabled && cfg->aiNews;
    case Clocks:return cfg->screenSaver.clocks;
    case Meter:return cfg->meter;
    case Graph:return cfg->graph;
    case WidgetMode:return !cfg->windowed;
    case UnitC:return !cfg->fahrenheit;
    case UnitF:return cfg->fahrenheit;
    case HideStarlink:return cfg->hideStarlink;
    case HideNorad:return cfg->hideNorad;
    case AirMap:return cfg->aircraftMap;
    case GovernmentOnly:return cfg->governmentAircraftOnly;
    case SatelliteMap:return cfg->satelliteMap;
    case MarineMap:return cfg->marineMap;
    case HideStationary:return cfg->hideStationary;
    case TrackLaunches:return cfg->launches;
    case SpaceXOnly:return cfg->spaceXOnly;
    case HideEmpty:return cfg->hideEmptyLaunches;
    default:return id>=MetricStart&&id<MetricStart+EndMetric&&cfg->on(Metric(id-MetricStart));
    }
}
void Settings::sync(){
    if(!window)return;
    if(tab==ReadingsPage && readingList){
        title(window,ToggleReadings,cfg->tr(cfg->anyReading()?L"Clear all":L"Turn all on"));
        const wchar_t* hint=L"";
        if(lockLimit)hint=cfg->tr(L"No free slots. Unlock a reading or enlarge the grid.");
        else if(!cfg->anyReading())
            hint=cfg->tr(L"All off. “Turn all on” includes network probes, audio analysis and app names.");
        title(window,Warning,hint);
        for(int id:{PublicIp,AirMap,GovernmentOnly,MarineMap,HideStationary,HideStarlink,HideNorad,SatelliteMap,SpaceXOnly,HideEmpty,Radius})
            EnableWindow(GetDlgItem(readingList,id),optionAvailable(*cfg,id));
        for(int id=ModesFirst;id<BandsFirst+3;++id)
            EnableWindow(GetDlgItem(readingList,id),optionAvailable(*cfg,id));
        for(auto id:{LaunchBar,Aircraft,Marine,Satellites})
            InvalidateRect(GetDlgItem(readingList,InspectStart+id),nullptr,FALSE);
        for(auto& spec:channels)InvalidateRect(GetDlgItem(readingList,InspectStart+spec.id),nullptr,FALSE);
        return;
    }
    title(window,Level,format(L"%d%%",display().brightness));
    if(tab==WidgetPage && !displays.empty()){
        auto target=displays.front();
        for(const auto& display:displays)if(display.id==cfg->monitor)target=display;
        auto grid=fitGrid(target,*cfg);
        auto value=[](int requested,int actual,int pixels){
            return requested==actual?format(L"%d×  ·  %d px",actual,pixels):
                                     format(L"%d× → %d× · %d px",requested,actual,pixels);
        };
        title(window,WidthValue,value(cfg->columns,grid.columns,grid.width()));
        title(window,HeightValue,value(cfg->rows,grid.rows,grid.height()));
    }
    const auto& place=cfg->place;
    title(window,Selected,place.name+place.region);
    if(tab!=GeneralPage)return;
    wstring message;
    if(lookup.searching)message=cfg->tr(L"Looking up cities…");
    else if(!lookup.notice.empty())message=cfg->tr(lookup.notice);
    else if(!cfg->wantsWeather())message=cfg->tr(L"Weather is off.");
    else if(!status.empty())message=cfg->tr(status);
    else if(forecastTime.wYear)message=format(cfg->tr(L"Forecast updated at %ls. Hourly updates. Rain shows each day's highest hourly chance."),clockText(forecastTime.wHour,forecastTime.wMinute).c_str());
    title(window,Status,message);
    if(auto button=GetDlgItem(window,Search))EnableWindow(button,!lookup.searching);
}
void Settings::updateStatus(wstring text){status=std::move(text);sync();}
void Settings::found(Report reply,bool worldwide){
    auto& results=lookup.results;
    lookup.searching=false;results=std::move(reply.matches);
    lookup.notice=!results.empty()?L"Choose a matching city from the list.":worldwide?reply.error:L"Press Search to look further.";
    if(window&&tab==GeneralPage){
        auto list=GetDlgItem(window,Matches);
        SendMessageW(list,CB_RESETCONTENT,0,0);
        populate(list,cfg->tr(results.empty()?L"No results":L"Choose a location"));
        for(const auto& p:results)populate(list,p.name+p.region);
        choose(list,0);sync();
        // Suggestions wait in the list. Only Search opens it.
        if(worldwide && !results.empty()&&GetForegroundWindow()==window){
            SetFocus(list);SendMessageW(list,CB_SHOWDROPDOWN,TRUE,0);
        }
    }
}
void Settings::action(int id,int code){
    if(id==TestSaver && code==BN_CLICKED){
        PostMessageW(owner,testSaverMsg,0,0);
        return;
    }
    if(id==Update && code==BN_CLICKED){
        update::show(window,owner,*cfg);
        return;
    }
    if(id==EditLayout && code==BN_CLICKED){
        PostMessageW(owner,editSaverMsg,0,0);
        return;
    }
    if(code==BN_CLICKED && tab==SourcesPage && id>=HouseSource && id<Suggested+int(std::size(suggestedSources))){
        const size_t at=size_t(id>=SourceDrop?id-SourceDrop:id-SourceSwitch);
        sourceNote.clear();
        if(id==HouseSource)cfg->houseOn=!cfg->houseOn;
        else if(id==SituationSource)cfg->situation=!cfg->situation;
        else if(id>=Suggested){
            const auto& s=suggestedSources[id-Suggested];
            const auto at=std::find_if(cfg->sources.begin(),cfg->sources.end(),[&](const PostSource& p){return p.address==s.address;});
            if(at!=cfg->sources.end() && at->on)cfg->sources.erase(at);else addSource(*cfg,s.address);
        }
        else if(id==SourceAdd){
            wchar_t typed[320]{};GetWindowTextW(GetDlgItem(window,SourceBox),typed,320);
            wstring why;
            const auto address=sourceAddress(typed,&why);
            if(address.empty())sourceNote=why;
            else if(!addSource(*cfg,address))sourceNote=L"Eight sources is the most. Remove one first.";
            else sourceNote=L"Added "+sourceName(address)+L".";
        }else if(id>=SourceDrop){if(at<cfg->sources.size())cfg->sources.erase(cfg->sources.begin()+at);}
        else if(id>=SourceSwitch){if(at<cfg->sources.size())cfg->sources[at].on=!cfg->sources[at].on;}
        else return;
        SendMessageW(owner,changedMsg,0,0);
        build();SetFocus(GetDlgItem(window,SourcesTab));
        return;
    }
    if(id==NewsFeeds && code==BN_CLICKED){
        feedEditor.open(window,owner,cfg,dpi);
        return;
    }
    if(id==MapHighlights){
        if(code!=EN_CHANGE && code!=EN_KILLFOCUS)return;
        auto field=GetDlgItem(window,id);
        if(!field)return;
        // ES_NUMBER filters keystrokes but pasted text still needs checking.
        auto value=caption(field);
        if(!value.empty() && value.size()<=2 && value.find_first_not_of(L"0123456789")==wstring::npos){
            int n=int(wcstol(value.c_str(),nullptr,10));
            if(code==EN_KILLFOCUS)n=std::clamp(n,1,int(mapFeedLimit));
            if(n>=1 && n<=int(mapFeedLimit) && n!=display().mapHighlights){
                display().mapHighlights=n;
                SendMessageW(owner,changedMsg,tab==SaverPage,0);
            }
        }
        if(code==EN_KILLFOCUS)title(window,id,std::to_wstring(display().mapStopLimit()));
        return;
    }
    if(id==ShuffleNow && code==BN_CLICKED){
        SendMessageW(owner,shuffleMsg,0,0);
        return;
    }
    if(id>=CategoryFirst && id<CategoryFirst+categoryCount && code==BN_CLICKED){
        if(readingList)scrollReadings(categoryOffsets.at(id-CategoryFirst));
        return;
    }
    if(code==BN_CLICKED)lockLimit=false;
    const bool row=id>=InspectStart && id<InspectStart+ReadingEnd;
    auto reading=row?Metric(id-InspectStart):switchReading(id);
    if(code==BN_CLICKED && reading!=Count){
        bool enabled=cfg->readingOn(reading);
        if(row && enabled && !mapOnly(reading)){
            Grid grid{0,cfg->columns,cfg->rows};
            for(auto& screen:displays)if(screen.id==cfg->monitor){grid=fitGrid(screen,*cfg);break;}
            lockLimit=!cfg->toggleLock(reading,grid.capacity(),grid.columns*grid.lanes());
        }else if(!row || !enabled)cfg->setReading(reading,!enabled);
        sync();
        SendMessageW(owner,changedMsg,tab==SaverPage,0);
        if(owner && cfg->readingOn(reading))PostMessageW(owner,previewMsg,reading,0);
        RedrawWindow(readingList,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN);
        return;
    }
    if(id==City&&code==EN_CHANGE){
        lookup.query=caption(GetDlgItem(window,City));
        if(!lookup.searching)SetTimer(window,CityTyping,300,nullptr);
        return;
    }
    if(id==Credits && code==BN_CLICKED){PostMessageW(owner,creditsMsg,0,0);return;}
    if(id==OriginalProject && code==BN_CLICKED){
        ShellExecuteW(window,L"open",L"https://github.com/ChrisToumanian/norad-at-home",nullptr,nullptr,SW_SHOWNORMAL);
        return;
    }
    if(id>=GeneralTab&&id<=AboutTab&&code==BN_CLICKED){
        tab=id-GeneralTab;build();SetFocus(GetDlgItem(window,id));return;
    }
    // Windows also sends SELENDOK when the user clicks the current item.
    // Wait for a committed choice before resetting a mode or a skin color.
    const bool preset=id==ModePick || id==SkinPick;
    if(preset && code==CBN_SELCHANGE && SendDlgItemMessageW(window,id,CB_GETDROPPEDSTATE,0,0))return;
    if(code==CBN_SELCHANGE || (preset && code==CBN_SELENDOK)){
        int selected=int(SendDlgItemMessageW(id==Radius?readingList:window,id,CB_GETCURSEL,0,0));
        if(selected<0)return;
        switch(id){
        case ModePick:lockLimit=false;if(selected<ModeCount)cfg->selectMode(Mode(selected));break;
        case SkinPick:
            selected=int(SendDlgItemMessageW(window,id,CB_GETITEMDATA,selected,0));
            if(size_t(selected)>=skins().size())return;
            display().skin=size_t(selected);display().color=display().skinPrimary();break;
        case StylePick:{
            auto& c=cfg->screenSaver;
            if(selected==styleOf(c))return;
            c.fullMap=selected==MapStyle;
            if(selected!=MapStyle)c.dashboard=selected==DashboardStyle;
            PostMessageW(window,refreshStyle,StylePick,0);
            break;
        }
        case LayoutPick:
            display().layout=selected?caption(GetDlgItem(window,id)):L"";
            if(selected){
                auto names=layoutNames();
                display().layout=size_t(selected)<=names.size()?names[selected-1]:L"";
            }
            if(tab==SaverPage)PostMessageW(window,refreshStyle,LayoutPick,0);
            break;
        case LanguagePick:
            if(selected>=int(std::size(locales))||selected==int(cfg->language))return;
            cfg->language=Language(selected);
            // Let the combo finish handling the selection before destroying it.
            PostMessageW(window,refreshLanguage,0,0);
            break;
        case Corner:cfg->corner=selected;cfg->widgetX=cfg->widgetY=-32768;break;
        case Scale:if(tab!=SaverPage)cfg->widgetScale=0;display().scale=scales[selected];break;
        case SwitchInterval:display().switchSeconds=switchIntervals[selected];break;
        case Radius:cfg->launchRadius=launchRadii[selected];break;
        case Margin:cfg->margin=selected*5;break;
        case Monitor:display().monitor=selected?displays.at(selected-1).id:L"";break;
        case Matches:
            if(!selected||selected>int(lookup.results.size()))return;
            lookup.notice.clear();
            cfg->place=lookup.results[selected-1];
            if(cfg->wantsWeather())status=L"Updating forecast…";
            break;
        default:return;
        }
    }else if(code==BN_CLICKED){
        switch(id){
        case ToggleReadings:cfg->setAllReadings(!cfg->anyReading());break;
        case AlertsOnly:cfg->alertsOnly=!cfg->alertsOnly;break;
        case UseUtc:cfg->useUtc=!cfg->useUtc;cfg->useClockStyle();break;
        case Clock24:cfg->clock24=!cfg->clock24;cfg->useClockStyle();break;
        case Priority:cfg->priority=!cfg->priority;break;
        case Sounds:cfg->tones=!cfg->tones;break;
        case ColorPick:{
            static COLORREF colors[16]{orange,RGB(255,174,42),RGB(129,228,242),RGB(114,252,160),RGB(242,76,52)};
            CHOOSECOLORW c{};c.lStructSize=sizeof(c);c.hwndOwner=window;c.rgbResult=display().color;
            c.lpCustColors=colors;c.Flags=CC_RGBINIT|CC_FULLOPEN;
            if(!ChooseColorW(&c))return;
            display().color=c.rgbResult;break;
        }
        case DefaultColor:display().color=display().skinPrimary();break;
        case Startup:{
            const bool requested=!runAtStartup;
            const bool changed=startup.setEnabled(requested);
            runAtStartup=startup.enabled();
            InvalidateRect(GetDlgItem(window,Startup),nullptr,FALSE);
            if(!changed || runAtStartup!=requested)
#ifdef __APPLE__
                MessageBoxW(window,L"Could not change the login item. Check System Settings, General, Login Items.",
#else
                MessageBoxW(window,cfg->tr(L"Could not update the startup shortcut. Check INTMON.lnk in shell:startup."),
#endif
                            L"INTMON",MB_OK|MB_ICONWARNING);
            return;
        }
        case Shuffle:display().shuffle=!display().shuffle;break;
        case Animate:display().animate=!display().animate;break;
        case MuteAll:cfg->mute=!cfg->mute;muteSounds(cfg->mute);break;
        case WidgetMode:cfg->windowed=!cfg->windowed;if(!cfg->windowed)cfg->widgetOff=false;break;
        case FullMap:display().fullMap=!display().fullMap;break;
        case AutoUpdate:cfg->checkUpdates=!cfg->checkUpdates;break;
        case AiUse:cfg->aiEnabled=!cfg->aiEnabled;if(!cfg->aiEnabled)ai::unload();break;
        case AiNews:cfg->aiNews=!cfg->aiNews;break;
        case AiOllama:{
            const auto now=ai::status();
            if((now.state==ai::State::NoOllama || now.failing) && ai::startOllama())return;
            ShellExecuteW(window,L"open",L"https://ollama.com/download",nullptr,nullptr,SW_SHOWNORMAL);return;
        }
        case AiAction:{
            const auto now=ai::status();
            if(now.state==ai::State::Downloading)ai::cancel();
            else if(now.state==ai::State::Missing){
                if(MessageBoxW(window,L"Download the AI model now? It is about 4 GB.",L"INTMON",MB_YESNO|MB_ICONINFORMATION)==IDYES)ai::install();
            }else if(now.state==ai::State::Installed){
                if(MessageBoxW(window,L"Remove the AI model? This frees about 4 GB. You can install it again later.",L"INTMON",MB_YESNO|MB_ICONWARNING)==IDYES)ai::remove();
            }
            build();return;
        }
        case Clocks:cfg->screenSaver.clocks=!cfg->screenSaver.clocks;break;
        case PublicIp:cfg->publicIp=!cfg->publicIp;break;
        case UnitC:case UnitF:
            if(checked(id))return;
            cfg->fahrenheit=id==UnitF;
            break;
        case HideStarlink:cfg->hideStarlink=!cfg->hideStarlink;break;
        case HideNorad:cfg->hideNorad=!cfg->hideNorad;break;
        case AirMap:cfg->aircraftMap=!cfg->aircraftMap;break;
        case GovernmentOnly:cfg->governmentAircraftOnly=!cfg->governmentAircraftOnly;break;
        case SatelliteMap:cfg->satelliteMap=!cfg->satelliteMap;break;
        case MarineMap:cfg->marineMap=!cfg->marineMap;break;
        case HideStationary:cfg->hideStationary=!cfg->hideStationary;break;
        case MarineCredit:ShellExecuteW(window,L"open",L"https://www.aishub.net/",nullptr,nullptr,SW_SHOWNORMAL);return;
        case SpaceXOnly:cfg->spaceXOnly=!cfg->spaceXOnly;break;
        case HideEmpty:cfg->hideEmptyLaunches=!cfg->hideEmptyLaunches;break;
        case Search:
            if(lookup.searching)return;
            lookup.query=caption(GetDlgItem(window,City));
            if(lookup.query.size()<2){lookup.notice=L"Enter at least two characters.";sync();return;}
            KillTimer(window,CityTyping);lookup.searching=true;sync();PostMessageW(owner,searchMsg,1,0);return;
        default:
            if(id>=ModesFirst && id<BandsFirst+3){
                bool bands=id>=BandsFirst;
                auto& bits=bands?cfg->radioBands:cfg->radioModes;
                unsigned toggle=1u<<(id-(bands?BandsFirst:ModesFirst));
                if(bits!=toggle)bits^=toggle;
                break;
            }
            return;
        }
    }else return;
    sync();SendMessageW(owner,changedMsg,tab==SaverPage,0);
    RedrawWindow(window,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN);
}
void Settings::paintItem(const DRAWITEMSTRUCT& item){
    auto dc=item.hDC;auto r=item.rcItem;
    int id=item.CtlID;
    if(id==TabRule){fill(dc,r,RGB(65,67,73));return;}
    if(id==BrandWord){
        fill(dc,r,bg);
        Gdiplus::Graphics g(dc);
        const float high=float(r.bottom-r.top)*.78f;
        logo::word(g,float(r.left),float(r.top)+(r.bottom-r.top-high)/2,high,0);
        return;
    }
    bool category=id>=CategoryFirst && id<CategoryFirst+categoryCount;
    bool headingRow=item.CtlType==ODT_STATIC && id>=HeadingFirst && id<=HeadingFirst+categoryCount;
    bool tabButton=id>=GeneralTab&&id<=AboutTab,active=tabButton&&id==GeneralTab+tab;
    if(category)active=id==CategoryFirst+activeCategory;
    if(id==UnitC||id==UnitF)active=checked(id);
    bool toggle=id==HouseSource||id==SituationSource||(id>=SourceSwitch&&id<SourceDrop)||(id>=Suggested&&id<Suggested+64)||id==AiUse||id==AiNews||(id>=HideStarlink&&id<=HideStationary)||id==NowPlaying||id==Startup||id==UseUtc||id==Clock24||id==AlertsOnly||id==FullMap||id==Clocks||id==AutoUpdate||id==WidgetMode||(id>=Shuffle&&id<=Graph)||(id>=TrackLaunches&&id<=HideEmpty)||(id>=MetricStart&&id<InspectStart)||id==Priority||id==Sounds||(id>=ModesFirst&&id<BandsFirst+3);
    bool readingRow=id>=InspectStart && id<InspectStart+ReadingEnd;
    auto metric=readingRow?Metric(id-InspectStart):Count;
    bool locked=readingRow && cfg->locks[metric];
    bool solid=id==AiAction||id==AiOllama||id==TestSaver||id==EditLayout||id==Update||id==Credits||id==OriginalProject||id==NewsFeeds||id==SourceAdd||(id>=SourceDrop&&id<SourceDrop+64)||id==Done||id==Search||id==ToggleReadings||id==ColorPick||
               id==DefaultColor||id==ShuffleNow||id==UnitC||id==UnitF;
    constexpr COLORREF accent=fg;
    fill(dc,r,bg);
    auto color=solid?buttonFace:headingRow || ((tabButton||category)&&!active)?bg:panel;
    if(item.itemState&ODS_SELECTED)color=solid?RGB(46,48,52):RGB(63,64,69);
    const int switchX=r.right-px(switchReading(id)!=Count?46:48);
    if(color!=bg){
        ControlPaint paint(dc);
        paint.rounded(r.left,r.top,r.right-r.left,r.bottom-r.top,px(5),color,!(item.itemState&ODS_SELECTED));
        if(toggle){
            bool on=checked(id);
            float y=r.bottom*.5f,half=px(10);
            paint.rounded(switchX,y-half,px(36),2*half,half,on?accent:RGB(91,96,107),true);
            paint.knob(switchX+(on?px(36)-half:half),y,px(7),on?bg:fg);
        }else if(locked){
            float x=r.right-px(19),y=r.bottom*.5f;
            Gdiplus::Pen pen(ControlPaint::tint(accent),float(px(2)));
            paint.g.DrawArc(&pen,x-px(4),y-px(8),float(px(8)),float(px(10)),180.f,180.f);
            paint.rounded(x-px(6),y-px(3),px(12),px(10),px(2),accent);
            paint.rounded(x-px(1),y,px(2),px(4),px(1),bg);
        }else if(id==ColorPick){
            paint.rounded(px(10),px(7),px(28),r.bottom-2*px(7),px(3),display().color);
        }
    }
    auto old=SelectObject(dc,solid||active||headingRow?heading:ui);
    SetBkMode(dc,TRANSPARENT);
    SetTextColor(dc,(item.itemState&ODS_DISABLED)?muted:active||headingRow||id==ToggleReadings?accent:tabButton||category?muted:fg);
    auto label=caption(item.hwndItem);
    UINT flags=DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX|DT_CENTER;
    if(headingRow || category){
        flags&=~DT_CENTER;
        if(category)r.left+=px(10);
        if(headingRow){
            SIZE extent{};GetTextExtentPoint32W(dc,label.c_str(),int(label.size()),&extent);
            fill(dc,{extent.cx+px(12),r.bottom/2,r.right,r.bottom/2+px(1)},RGB(60,62,68));
        }
    }else if(readingRow){
        flags&=~DT_CENTER;r.left+=px(10);r.right-=px(locked?33:6);
        if(extra(metric) || metric==LaunchBar || metric==Marine || metric==Aircraft || metric==Satellites){
            RECT status=r;
            r.right=item.rcItem.right/2+px(4);status.left=r.right+px(6);
            wstring message;
            if(!cfg->readingOn(metric))message=cfg->tr(L"Off");
            else if(metric==LaunchBar)message=launchStatus;
            else if(metric==Marine)message=marineStatus;
            else if(metric==Aircraft)message=aircraftStatus;
            else if(metric==Satellites)message=satelliteStatus;
            else message=reports[metric].empty()?channel(metric).source:reports[metric];
            auto ink=SetTextColor(dc,muted);
            DrawTextW(dc,message.c_str(),-1,&status,flags|DT_END_ELLIPSIS);
            SetTextColor(dc,ink);
        }
    }else if((id==Shuffle && tab==WidgetPage) || switchReading(id)!=Count){
        // The native name labels the switch for accessibility.
        label.clear();
    }else if(id==ShuffleNow){
        flags&=~DT_CENTER;r.left+=px(12);
    }else if(toggle){
        flags&=~DT_CENTER;r.left+=px(12);r.right=switchX-px(4);
    }else if(id==ColorPick){
        auto c=display().color;
        r.left=px(35);label=format(L"#%02X%02X%02X",GetRValue(c),GetGValue(c),GetBValue(c));
    }
    HFONT fitted=nullptr;
    if(readingRow || tabButton || toggle || category || id==ToggleReadings || id==ShuffleNow){
        SIZE bounds{};
        GetTextExtentPoint32W(dc,label.c_str(),int(label.size()),&bounds);
        int available=r.right-r.left-px(6);
        LOGFONTW font{};
        if(bounds.cx>available && GetObjectW(solid||active?heading:ui,sizeof(font),&font)){
            font.lfHeight=MulDiv(font.lfHeight,available,bounds.cx);
            fitted=CreateFontIndirectW(&font);
            if(fitted)SelectObject(dc,fitted);
        }
    }
    DrawTextW(dc,label.c_str(),-1,&r,flags);
    if(category && active)fill(dc,{0,px(5),px(3),r.bottom-px(5)},accent);
    else if(active)fill(dc,{0,r.bottom-px(2),r.right,r.bottom},accent);
    if(item.itemState&ODS_FOCUS){
        RECT focus=item.rcItem;InflateRect(&focus,-2,-2);DrawFocusRect(dc,&focus);
    }
    SelectObject(dc,old);
    if(fitted)DeleteObject(fitted);
}
}
