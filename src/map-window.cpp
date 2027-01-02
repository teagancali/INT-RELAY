#include "assist.hpp"
#include "map-window.hpp"
#include "window-view.hpp"
#include "panel-board.hpp"
#include "night.hpp"
#include "wire.hpp"
#include "watch.hpp"
#include "ai.hpp"
#include "instruments.hpp"
#include "vector-tile.hpp"
#include <windowsx.h>
#include <commctrl.h>
#include <atomic>
#include <dwmapi.h>
#include <objidl.h>
#include <gdiplus.h>
#include "ai-star.hpp"
#include "dash-logo.hpp"

namespace hud {
namespace {
constexpr wchar_t windowClass[]=L"NORAD-custom.Map";
constexpr COLORREF canvas=RGB(0,0,0),rail=RGB(0,0,0),ink=RGB(239,238,240),
    text=RGB(209,205,208),muted=RGB(149,144,147),over=RGB(43,40,42),selected=RGB(48,45,48);
constexpr int modeActions=4; // Quick controls above the preset divider.
enum { ReportLinkItem=700,MenuItem=1000,PanelButton=1,FileButton,ModeButton,Minimize,Maximize,Close,WidgetButton,SaverButton,SettingsButton,
       MapPage,ReadingsPage,ScrollThumb,WatchPage,AnalysisPage,Density,Age,ReturnHome,ReportThumb,TopoButton,WaterButton,ViewButton,NewsPage,OsintPage,MilitaryButton,JammingButton,InfoEdge,InfoBottom,InfoCorner,LogEdge,LogBottom,LogCorner,RailEdge,AllButton,WorldButton,GroupButton=40,RowButton=100,SwitchButton=RowButton+ReadingEnd,
       ChipFirst=600,ChipLast=650,ChipAdd=651,ChipLock=652,ChipMenu=653,ChipAddMenu=654,ChipReplay=655,ReplayPlay=656,ReplayTrack=657,ReplayClose=658,ChipNight=659,ViewLocal=660,ViewNational=661,ViewWorld=662,ChipPlaces=663,ChipFull=664,PanelMenu=665,ToolMeasure=666,ToolCircle,ToolDraw,ToolNote,ToolSatellite,ToolGlobe,ToolClear,ToolBack,ChipAI,SkyEarlier,SkyLater,SkyHome,SkyClose,SkyDate,ChipCountries,ChipEnd=699};
static_assert(SwitchButton+ReadingEnd<=ChipFirst && WorldButton<GroupButton);
constexpr int OpenPlace=200; // Menu commands for the saved places.
constexpr int OpenCountry=400; // Zero is the United States, then the added ones.
constexpr int WireRow=3000; // Feeds in the rail of the News page.
constexpr UINT openPlaceMessage=WM_APP+40;
constexpr UINT_PTR CityTimer=10,ReplayTimer=11;
constexpr bool isMenu(int id){return id==FileButton || id==ModeButton || id==ViewButton;}
constexpr bool isChip(int id){return id>=ChipFirst && id<=ChipEnd;}
constexpr int footerButtons[]={WidgetButton,SaverButton,SettingsButton};
constexpr Mode groups[]={TrafficMode,EnvironmentMode,SpaceMode,RadioMode,
                         NetworkMode,InfrastructureMode,NewsMode};
using windowView::belongs;
void fill(HDC dc,RECT r,COLORREF color){
    SetDCBrushColor(dc,color);
    FillRect(dc,&r,HBRUSH(GetStockObject(DC_BRUSH)));
}
void label(HDC dc,HFONT font,const wchar_t* title,RECT r,COLORREF color,UINT align=DT_LEFT){
    SelectObject(dc,font);SetTextColor(dc,color);SetBkMode(dc,TRANSPARENT);
    DrawTextW(dc,title,-1,&r,DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS|DT_NOPREFIX|align);
}
void pill(HDC dc,RECT r,int radius,COLORREF color){
    Gdiplus::Graphics g(dc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    Gdiplus::SolidBrush brush(Gdiplus::Color(GetRValue(color),GetGValue(color),GetBValue(color)));
    int w=r.right-r.left,h=r.bottom-r.top,d=std::min({2*radius,w,h});
    if(d<=0)return;
    if(w==h && w==d){g.FillEllipse(&brush,r.left,r.top,w,h);return;}
    Gdiplus::GraphicsPath path;
    path.AddArc(r.left,r.top,d,d,180,90);path.AddArc(r.right-d,r.top,d,d,270,90);
    path.AddArc(r.right-d,r.bottom-d,d,d,0,90);path.AddArc(r.left,r.bottom-d,d,d,90,90);
    path.CloseFigure();g.FillPath(&brush,&path);
}
}

#include "map-search-ui.inc"
#include "map-details.inc"

bool MapWindow::supports(Metric id){return windowView::supports(id);}
bool MapWindow::has(Metric id) const{
    if(!prefs)return false;
    return readings?prefs->readingOn(id):prefs->mapReadingOn(id);
}
bool MapWindow::anyOn() const{
    if(!prefs)return false;
    if(readings || !prefs->mapOwn)return prefs->anyReading();
    const auto& list=prefs->mapList;
    return list.mask || list.enabled.any() || list.launches;
}
void MapWindow::toggleGroup(Config& config,Mode group){
    // Use the same membership as the rail, even when a category is folded.
    // A Map click must leave the other readings in that category alone.
    ReadingSet members;
    bool any=false;
    for(int i=0;i<ReadingEnd;++i){
        auto id=Metric(i);
        if(!belongs(group,id,readings))continue;
        members.set(i);
        any|=config.readingOn(id);
    }
    if(!readings && group==EnvironmentMode){
        any|=config.topography || config.waterways;
        config.topography=config.waterways=!any;
    }
    for(int i=0;i<ReadingEnd;++i)if(members[i])config.setReading(Metric(i),!any);
    focus=Count;
}
// Fit whole widget cells at the current DPI. Density changes the space
// allotted to each cell without overwriting the desktop grid settings.
Grid MapWindow::readingGrid() const {
    if(!prefs)return Grid{1};
    return fitReadings(area.right-area.left,area.bottom-area.top,dpi,panelDensity,*prefs);
}
Grid MapWindow::fitReadings(int w,int h,int dpi,int density,const Config& source){
    return windowView::fitReadings(w,h,dpi,density,source);
}
Config MapWindow::selection(const Config& source) const {
    if(readings){
        auto c=source.active();
        c.setReading(RoadCameras,false);c.setReading(Roads,false);
        for(auto id:{Clock,Uptime,LocalDate})c.setReading(id,false); // On the strip above.
        auto grid=readingGrid();
        c.columns=grid.columns;c.rows=grid.rows;c.corner=0;
        c.skin=Skin::Default;c.color=ink;c.brightness=100;
        c.fullMap=c.browsingMap=false;
        c.shuffle=false;c.keepOld=true;
        return c;
    }
    const Config list=source.forMap();
    Config c=list;
    c.setAllReadings(false);
    // The map window has its own neutral inspector. Keep the saved HUD
    // skin and custom tint for the widget and the screen saver.
    c.skin=Skin::Default;c.color=orange;c.brightness=100;
    c.governmentAircraftOnly|=source.militaryMap;
    c.fullMap=true;c.browsingMap=true;c.windowRadius=manual.miles;
    auto plot=plotRect();
    if(plot.bottom>plot.top && plot.right>plot.left)
        c.windowAspect=double(plot.right-plot.left)/(plot.bottom-plot.top);
    if(location.valid()){c.place=location;c.mapPanned=true;}
    if(worldView())c.windowRadius=WorldMap::height(c.windowAspect);
    c.newsTown=newsTown.valid()?newsTown:home;
    if(window){c.windowDensity=density;c.windowMinutes=minutes;}
    bool solo=supports(focus) && list.readingOn(focus);
    for(int i=0;i<ReadingEnd;++i){
        auto id=Metric(i);
        if(supports(id) && (solo && id!=Roads?id==focus:list.readingOn(id)))c.setReading(id,true);
    }
    // Out here the national or world headlines take over from the local ones.
    if(!solo && c.mapScope()!=MapScope::Local){
        c.setReading(WorldNews,true);c.setReading(LocalNews,false);c.setReading(GoogleNews,false);
    }
    return c;
}
bool MapWindow::open(HWND owner,const Config& config,const RECT& work){
    host=owner;prefs=&config;
    const bool opening=!window;
    if(!window){
        readings=config.openReadings || config.openNews;news=config.openNews;
        if(news){parked=board;board.reset();}
        home=config.place;location={};newsTown={};density=config.windowDensity;minutes=config.windowMinutes;
        panelDensity=config.panelDensity?config.panelDensity:PanelBoard::fileDensity(density);
        expanded=config.windowGroups;
        railWidth=config.railWidth;infoWidth=config.infoWidth;infoHeight=config.infoHeight;logWidth=config.logWidth;logRows=config.logRows;
        auto module=GetModuleHandleW(nullptr);
        WNDCLASSW wc{};
        wc.lpfnWndProc=procedure;wc.hInstance=module;wc.lpszClassName=windowClass;
        wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);
        wc.hIcon=LoadIconW(module,MAKEINTRESOURCEW(100));
        RegisterClassW(&wc);
        dpi=GetDpiForSystem();
        RECT bounds=work;
        bool restore=false;
        for(const auto& display:screens()){
            if(EqualRect(&display.work,&work))dpi=display.dpi;
            if(!config.windowDisplay.empty() && display.id==config.windowDisplay){
                dpi=display.dpi;bounds=display.work;restore=true;break;
            }
        }
        int w=std::min<int>(bounds.right-bounds.left,px(config.windowWidth));
        int h=std::min<int>(bounds.bottom-bounds.top,px(config.windowHeight));
        int roomX=bounds.right-bounds.left-w,roomY=bounds.bottom-bounds.top-h;
        int x=bounds.left+(restore?std::clamp(px(config.windowLeft),0,roomX):roomX/2);
        int y=bounds.top+(restore?std::clamp(px(config.windowTop),0,roomY):roomY/2);
        // WS_CAPTION would add a second set of title controls on first show.
        constexpr DWORD style=WS_CLIPCHILDREN|WS_POPUP|WS_THICKFRAME|WS_MINIMIZEBOX|WS_MAXIMIZEBOX|WS_SYSMENU;
        if(!CreateWindowExW(WS_EX_APPWINDOW,windowClass,L"INTMON",style,
            x,y,
            w,h,nullptr,nullptr,module,this))return false;
    }
    ShowWindow(window,opening && config.windowMaximized?SW_SHOWMAXIMIZED:IsIconic(window)?SW_RESTORE:SW_SHOW);
    SetForegroundWindow(window);
    return true;
}
bool MapWindow::rememberSize(Config& config) const {
    // The restored rectangle survives minimize and maximize. Never persist
    // the size of a taskbar icon or replace the user's normal window size.
    if(!window || full)return false;
#ifdef __APPLE__
    if(macFullScreen(window))return false; // Keep the size it goes back to.
#endif
    WINDOWPLACEMENT placement{};placement.length=sizeof(placement);
    if(!GetWindowPlacement(window,&placement))return false;
    RECT r=placement.rcNormalPosition;
    const bool maximized=IsZoomed(window) || (IsIconic(window) && (placement.flags&WPF_RESTORETOMAXIMIZED));
    // Normal placement uses workspace coordinates. Convert to screen
    // coordinates even with a top or left taskbar on a second display.
    MONITORINFOEXW display{};display.cbSize=sizeof(display);
    if(!GetMonitorInfoW(MonitorFromWindow(window,MONITOR_DEFAULTTONEAREST),&display))return false;
    if(!IsIconic(window) && !maximized)GetWindowRect(window,&r);
    else OffsetRect(&r,display.rcWork.left-display.rcMonitor.left,display.rcWork.top-display.rcMonitor.top);
    int w=MulDiv(r.right-r.left,96,dpi),h=MulDiv(r.bottom-r.top,96,dpi);
    int x=MulDiv(r.left-display.rcWork.left,96,dpi),y=MulDiv(r.top-display.rcWork.top,96,dpi);
    if(w<810 || h<520)return false;
    unsigned groups=expanded.to_ulong();
    if(w==config.windowWidth && h==config.windowHeight && config.windowMaximized==maximized &&
       config.openReadings==(readings && !news) && config.openNews==news && config.windowDisplay==display.szDevice && x==config.windowLeft && y==config.windowTop &&
       groups==config.windowGroups && (sliding || (density==config.windowDensity && panelDensity==config.panelDensity && minutes==config.windowMinutes)))return false;
    config.windowDisplay=display.szDevice;config.windowLeft=x;config.windowTop=y;
    config.windowGroups=groups;config.openReadings=readings && !news;config.openNews=news;
    if(!sliding){config.windowDensity=density;config.panelDensity=panelDensity;config.windowMinutes=minutes;}
    config.windowWidth=w;config.windowHeight=h;config.windowMaximized=maximized;
    return true;
}
void MapWindow::close(){
    details.stop(window,manual);
    startReplay(false);
    if(news){board=parked;parked.reset();news=false;}
    map.reset();if(board)board->sleep();readings=false;
    if(window)DestroyWindow(window);
    focus=Count;pressed=hover=cursor=-1;dragging=false;
    fetching.reset();waiting.reset();expanded.reset();offset=0;wheel=0;pointer={-1,-1};
    auto bulletins=manual.bulletins;
    manual={};manual.bulletins=std::move(bulletins);
    location={};pan={};mapPressed=panning=sliding=clockHover=redrawSoon=false;
}
void MapWindow::rememberReports(const Model& model,const Config& config,Tick utc){
    history.refresh(model,config,manual,utc);
}
void MapWindow::submit(const Model& model,const Config& active){
    checkNight();
    if(!window || IsIconic(window) || area.right-area.left<64 || area.bottom-area.top<64)return;
    if(news)return;
    if(readings){
        if(stripsShown!=stripRows()){layout();InvalidateRect(window,nullptr,FALSE);}
        if(!board)board=std::make_shared<PanelBoard>();
        board->locked=prefs->panelsLocked;
        board->fitPage=true;
        if(HDC screen=GetDC(window)){
            board->submit(model,active,area.right-area.left,area.bottom-area.top,dpi,panelDensity,screen);
            ReleaseDC(window,screen);
        }
        // Keep the arrangement from before named layouts existed as the first one.
        if(board->layouts.empty() && !board->saved.empty() && prefs->panelLayout.empty() && !board->stale &&
           board->store(L"My layout",*prefs))edit([](Config& c){c.panelLayout=L"My layout";});
        // The screen saver's own layout has no Save step.
        if(prefs->panelLayout==saverLayoutName && !pendingEdit && !board->stale && !board->gesture())
            if(auto item=board->layout(saverLayoutName);item && !board->matches(item->step,*prefs))board->store(saverLayoutName,*prefs);
        layoutChips();
        if(board->hasTitles())SetTimer(window,4,40,nullptr);
        else KillTimer(window,4);
        if(board->running && !board->sharesFrames())SetTimer(window,PanelTimer,10,nullptr);
        if(board->animated())SetTimer(window,AccentTimer,30,nullptr); // Two system ticks, 32 frames a second.
        else KillTimer(window,AccentTimer);
        showPanels();
        return;
    }
    if(worldView())manual.miles=active.windowRadius;
    auto all=active;
    for(int i=0;i<ReadingEnd;++i)if(supports(Metric(i)))all.setReading(Metric(i),has(Metric(i)));
    history.refresh(model,all,manual,model.viewUtc?model.viewUtc:utcSeconds());
    if(finder.active && finder.needReports){
        finder.live=search::reports(model,all,finder.query,manual.recent);
        // Narrowing a fleet search can reuse recently returned positions
        // even while the provider is cooling down between requests.
        if(all.on(Marine) && finder.movingOnly==all.hideStationary && GetTickCount64()<finder.shipCacheUntil &&
           finder.shipOrigin.lat==all.place.lat && finder.shipOrigin.lon==all.place.lon){
            search::Results cached;
            auto q=search::fold(finder.query);
            for(auto r:finder.shipCache){
                auto key=search::fold(r.place.name);
                auto i=key.find(q);
                if(i==wstring::npos && q!=std::to_wstring(r.key.track))continue;
                r.rank=i==wstring::npos || key==q?0:i?6:3;
                cached.push_back(std::move(r));
            }
            search::combine(finder.live,std::move(cached));
        }
        finder.needReports=false;
        showMatches();
    }
    replayFrame();
    manual.layer=focus;
    manual.startingCity=home;
    manual.dpi=dpi/96.f;
    manual.info=prefs->mapInfo;manual.infoWidth=infoWidth;manual.infoHeight=infoHeight;manual.logWidth=logWidth;manual.logRows=logRows;
    details.update(window,manual,active,plotRect());
    map.submitWindow(window,model,active,area,manual);
}
void MapWindow::refresh(){
    stopSearch();
    if(board){++board->revision;board->whole=true;}
    if(alertFilter!=prefs->alertsOnly){
        alertFilter=prefs->alertsOnly;
        finder.shipCache.clear();
        if(manual.selected.type!=Parks && manual.selected.type!=Count)manual.setSelection();
        manual.catalogShip.clear();
    }
    if(home.lat!=prefs->place.lat || home.lon!=prefs->place.lon || home.name!=prefs->place.name){
        home=prefs->place;location={};newsTown={};manual.miles=ManualMap::homeRadius;manual.setSelection();pan={};
    }
    if(focus!=Count && (!supports(focus) || !has(focus)))focus=Count;
    auto id=manual.selected.type;
    if(id!=Count && (!has(id) || (focus!=Count && id!=focus)))manual.setSelection();
    checkNight();
    if(!sizing && !pendingEdit){railWidth=prefs->railWidth;infoWidth=prefs->infoWidth;infoHeight=prefs->infoHeight;logWidth=prefs->logWidth;logRows=prefs->logRows;}
    fonts();layout();
    if(news)drawWire();
    InvalidateRect(window,nullptr,FALSE);
}
wstring MapWindow::estimate(const Config& c,Tick deadline,Tick utc){return windowView::estimate(c,deadline,utc);}
wstring MapWindow::sources(Metric id){return windowView::sources(id);}
void MapWindow::updateFacts(ReadingSet& pending,ReadingSet& queued,Deadlines& times){
    const Tick now=utcSeconds();
    baseBusy=pending;
    factBusy.reset();
    // A late response belongs to its original ID, even after a selection
    // change. Only a cache hit on the current key can populate the panel.
    if(lookup.valid() && lookup.wait_for(std::chrono::seconds(0))==std::future_status::ready){
        RegistryFacts reply;
        try{reply=lookup.get();}catch(...){reply.retry=30;}
        lookupAt=std::max(lookupAt,now+reply.retry);
        Tick until=now+std::max(reply.retry,reply.fields.empty()?600u:21600u);
        if(facts.size()>=128)facts.erase(std::min_element(facts.begin(),facts.end(),
            [](auto& a,auto& b){return a.second.until<b.second.until;}));
        facts[looking]={std::move(reply),until};
    }
    if(lookup.valid() && looking.first!=Count){
        pending.set(looking.first);factBusy.set(looking.first);
    }
    auto id=manual.selected.type;
    if(readings || !prefs)return;
    MapSubject subject;
    if(id==Count){
        if(!manual.namedPin.valid())return;
        subject.object=manual.namedPin;
    }else{
        auto& frame=map.image.picks;
        if(!has(id) || !(frame.selected==manual.selected) || frame.subject.type!=id)return;
        subject=frame.subject;
    }
    subject.language=prefs->language;
    FactKey key{id,subject.cacheKey()};
    if(key.second.empty())return;
    auto cached=facts.find(key);
    if(cached!=facts.end() && cached->second.until>now){
        manual.registry=cached->second.facts.fields;
        manual.attribution=cached->second.facts.source;
        return;
    }
    if(lookup.valid() && looking==key)return;
    if(id!=Count)factBusy.set(id);
    if(lookup.valid() || now<lookupAt){
        if(id==Count)return;
        if(!queued[id] || times[id]>lookupAt)times[id]=lookupAt;
        queued.set(id);return;
    }
    lookupAt=now+5;
    looking=key;
    try{
        lookup=std::async(std::launch::async,[subject]{return objectFacts(subject);});
        if(id!=Count)pending.set(id);
    }catch(...){lookupAt=now+30;queued.set(id);times[id]=lookupAt;}
}
void MapWindow::indicate(ReadingSet pending,ReadingSet queued,Deadlines times){
    auto previous=factBusy,previousBase=baseBusy;
    if(details.streets && details.streets->active && details.streets->camera.roads && details.streets->busy())pending.set(Roads);
    updateFacts(pending,queued,times);
    queued&=~pending;
    deadlines=times;
    if(fetching==pending && waiting==queued && previous==factBusy && previousBase==baseBusy){
        // The feed timer ticks once per second. Repaint a countdown only
        // while someone is looking at it.
        if(clockHover){
            RECT list{0,0,side,last};InvalidateRect(window,&list,FALSE);
        }
        return;
    }
    fetching=pending;waiting=queued;
    if(fetching.any())SetTimer(window,3,65,nullptr);
    else KillTimer(window,3);
    RECT railArea{0,0,side,last};InvalidateRect(window,&railArea,FALSE);
}
void MapWindow::fonts(){
    for(auto f:{normal,bold,icons})if(f)DeleteObject(f);
    auto make=[&](int size,int weight,const wchar_t* family){
        return CreateFontW(-px(size),0,0,0,weight,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,family);
    };
    auto face=prefs->language==Language::English?L"Segoe UI Variable Text":prefs->locale().font;
    normal=make(14,FW_MEDIUM,face);bold=make(14,FW_SEMIBOLD,face);
    icons=make(12,FW_NORMAL,L"Segoe MDL2 Assets");
    if(finder.edit)SendMessageW(finder.edit,WM_SETFONT,WPARAM(normal),TRUE);
}
int MapWindow::titleLeft() const{
#ifdef __APPLE__
    return macFullScreen(window)?0:px(64);
#else
    return 0;
#endif
}
int MapWindow::titleRight() const{
#ifdef __APPLE__
    return width;
#else
    return width-px(138);
#endif
}
int MapWindow::stripRows() const{return !readings || news || !prefs?0:int(prefs->timeEnabled())+int(prefs->worldStrip);}
void MapWindow::layout(){
    dismiss();
    auto placeStrips=[&]{
        stripsShown=stripRows();
        stripBox={area.left,area.top,area.right,area.top+stripsShown*px(26)};
        if(!stripsShown){stripBox={};return;}
        area.top=stripBox.bottom+px(8);
        SetTimer(window,ClockTimer,200,nullptr);
    };
    top=px(44);side=collapsed?0:px(railWidth);
    listed=top+px(188);first=news?listed:listed+px(36);last=height-px(55);
    int margin=px(17);
    area={side+margin,top+px(40),width-margin,height-margin};
    raised=0;
    if(news)area.top=top+px(2);
    if(full){
        // The page alone. Everything else waits outside the window.
        const RECT away{-100,-100,-90,-90};
        top=side=0;first=listed=0;last=height;
        // The name stays, on a strip of its own.
        const int strip=px(48),wide=px(36)+px(10)+int(logo::wordWidth(float(px(22))))+1+px(14);
        area=readings?RECT{px(10),strip,width-px(10),height-px(10)}:RECT{0,strip,width,height};
        placeStrips();
        slider=ageSlider=homeButton=file=mode=view=finder.box=away;
        brandBox={(width-wide)/2,0,(width+wide)/2,strip};
        rows.clear();chips.clear();limit=offset=0;
        MARGINS none{0,0,0,0};DwmExtendFrameIntoClientArea(window,&none);
        InvalidateRect(window,nullptr,FALSE);
        return;
    }
    HDC dc=GetDC(window);
    auto old=SelectObject(dc,normal);
    auto menu=[&](int left,const wchar_t* s){
        SIZE sz{};GetTextExtentPoint32W(dc,s,lstrlenW(s),&sz);
        return RECT{left,px(3),left+sz.cx+px(24),top-px(3)};
    };
    SIZE name{};
    auto caption=tr(L"Density");
    GetTextExtentPoint32W(dc,caption,lstrlenW(caption),&name);
    SIZE ageName{};
    auto ageCaption=tr(L"Updated within");
    GetTextExtentPoint32W(dc,ageCaption,lstrlenW(ageCaption),&ageName);
    file=menu(titleLeft()+px(45),tr(L"File"));
    mode=menu(file.right,tr(L"Mode"));
    view=menu(mode.right,tr(L"View"));
    chips.clear();layoutChips();
    // The Dashboard's slider and city go in the title bar when they fit, so
    // the panels start right below it.
    if(readings && !news){
        SIZE city{};GetTextExtentPoint32W(dc,prefs->place.name.c_str(),int(prefs->place.name.size()),&city);
        // They sit left of Night, with room kept for at least the dish.
        int used=view.right,corner=titleRight();
        for(const auto& chip:chips){
            if(chip.id==ChipNight)corner=chip.box.left;
            else if(chip.id!=ChipFull)used=std::max<int>(used,chip.box.right);
        }
        used+=px(56);
        const int town=corner-px(16)-std::min<int>(city.cx,px(150))-px(36),bar=town-px(54)-px(80),from=bar-px(12)-name.cx;
        if(from>=used+px(18)){
            raised=from;
            slider={bar,px(5),bar+px(80),top-px(5)};
            homeButton={town,px(3),corner-px(8),top-px(3)};
            area.top=top+px(2);
            layoutChips(); // The logo moves out of their way.
        }
    }
    // A second toolbar row keeps both controls usable at minimum width.
    int available=width-side-name.cx-ageName.cx;
    bool wrap=!readings && available<px(610);
    const int second=wrap?px(38):0;
    area.top+=second;
    placeStrips();
    int field=std::clamp((wrap?width-side-px(245):(available-px(310))/2),px(136),px(272));
    finder.box={area.left,top+px(4),area.left+field,top+px(34)};
    searchLayout();
    int a=(readings || wrap?side+px(36):finder.box.right+px(30))+name.cx;
    int length=readings?std::clamp((width-side)/7,px(74),px(158)):
        std::clamp((available-(wrap?px(175):field+px(385)))/2,px(63),px(144));
    const RECT lifted=slider,town=homeButton;
    slider={a,top+second+px(6),a+length,top+second+px(32)};
    a=slider.right+px(72)+ageName.cx;
    ageSlider={a,slider.top,a+length,slider.bottom};
    int end=wrap?finder.box.right:readings?slider.right+px(46):ageSlider.right+px(59);
    homeButton={std::max<LONG>(end+px(73),width-px(204)),top+px(2),width-px(14),top+px(36)};
    if(raised){slider=lifted;homeButton=town;}
    if(news)slider=ageSlider=homeButton=finder.box={-100,-100,-90,-90};
    SelectObject(dc,old);ReleaseDC(window,dc);
    // Extend the system material only behind the rail. The map stays opaque.
    MARGINS m{side,0,top,0};
    DwmExtendFrameIntoClientArea(window,&m);
    rows.clear();
    int y=0;
    if(news){
        int topic=-1;
        if(wire->view==Wire::NewsView)for(const auto& s:wire->sources){if(s.topic!=topic){topic=s.topic;y+=px(32);}y+=px(26);}
        limit=std::max(0,y+px(8)-(last-first));
        scroll(this->offset);
        return;
    }
    const int groupCount=readings?ModeCount-1:int(std::size(groups));
    for(int n=0;n<groupCount;++n){
        Mode group=readings?Mode(n+1):groups[n];
        bool heading=false;
        for(int i=0;i<ReadingEnd;++i)if(belongs(group,Metric(i),readings)){
            if(!heading){
                rows.push_back({group,Count,y});y+=px(34);heading=true;
                if(!expanded[group])break;
                if(!readings && group==EnvironmentMode){
                    rows.push_back({group,Count,y,TopoButton});y+=px(31);
                    rows.push_back({group,Count,y,WaterButton});y+=px(31);
                }
            }
            if(mapOnly(Metric(i)))continue;
            rows.push_back({group,Metric(i),y});y+=px(31);
            if(i==LocalDate && readings){rows.push_back({group,Count,y,WorldButton});y+=px(31);}
            if(i==Aircraft && !readings){
                if(has(Aircraft)){rows.push_back({group,Count,y,MilitaryButton});y+=px(31);}
                rows.push_back({group,Count,y,JammingButton});y+=px(31);
            }
            if(i==Road && !readings){
                rows.push_back({group,Roads,y});y+=px(31);
                rows.push_back({group,RoadCameras,y});y+=px(31);
            }
        }
        if(heading)y+=px(expanded[group]?7:2);
    }
    limit=std::max(0,y-(last-first));
    scroll(offset);
}
void MapWindow::scroll(int y){
    offset=std::clamp(y,0,limit);
    int h=std::max(1,last-first),size=std::max(px(28),h*h/(h+limit));
    int pos=first+(limit?MulDiv(offset,h-size,limit):0);
    thumb={side-px(6),pos,side-px(2),pos+size};
    RECT r{0,first,side,last};InvalidateRect(window,&r,FALSE);
}
void MapWindow::scrollReport(int y){
    const int next=std::clamp(y,0,map.image.picks.maxScroll);
    if(next==manual.scroll)return;
    manual.scroll=next;
    PostMessageW(host,mapEvent,RedrawMap,0);
}
void MapWindow::dragReport(int y){
    const auto& image=map.image;
    const auto& track=image.picks.scrollTrack;
    const auto& grip=image.picks.scrollThumb;
    int travel=track.bottom-track.top-(grip.bottom-grip.top);
    if(travel<=0 || area.bottom<=area.top)return;
    int pos=MulDiv(y-area.top,image.height,area.bottom-area.top)-track.top-grab;
    scrollReport(MulDiv(pos,image.picks.maxScroll,travel));
}
const ReadingLink* MapWindow::readingAt(POINT p) const{
    if(!readings || openMenu || !board || !anyOn() || !PtInRect(&area,p))return nullptr;
    return board->linkAt({p.x-area.left,p.y-area.top});
}
wstring MapWindow::linkTarget(int id,POINT p) const{
    if(id<ReportLinkItem || id>=MenuItem)return {};
    if(readings){
        auto link=readingAt(p);
        return link?link->source.url:wstring{};
    }
    size_t i=id-ReportLinkItem;
    return i<map.image.picks.links.size()?map.image.picks.links[i].second:wstring{};
}
// Share the same DPI-scaled bounds for painting and pointer input.
RECT MapWindow::footerButton(int id) const{
    int x=px(8+40*(id-WidgetButton-(prefs && prefs->widgetOff))),y=last+px(8);
    return {x,y,id==SettingsButton?side-px(10):x+px(36),y+px(36)};
}
int MapWindow::hit(POINT p) const {
    if(openMenu && PtInRect(&dropdown,p)){
        int offset=p.y-dropdown.top-px(5);
        if(const int split=divider();split && offset>=split*px(29)){
            if(offset<split*px(29)+px(9))return -1;
            offset-=px(9);
        }
        int i=offset/px(29);
        return MenuItem+std::clamp(i,0,int(items.size())-1);
    }
    if(p.y<top){
        if(p.x<titleLeft())return -1;
        if(p.x<titleLeft()+px(46))return PanelButton;
        if(PtInRect(&file,p))return FileButton;
        if(PtInRect(&mode,p))return ModeButton;
        if(PtInRect(&view,p))return ViewButton;
        if(raised){
            RECT track=slider;InflateRect(&track,px(8),0);
            if(PtInRect(&track,p))return Density;
            if(PtInRect(&homeButton,p))return ReturnHome;
        }
        for(const auto& chip:chips)if(PtInRect(&chip.box,p))return p.x<chip.box.right-px(26)?chip.id:chip.id==ViewLocal?int(ChipPlaces):chip.id==ViewNational?int(ChipCountries):chip.id;
#ifndef __APPLE__
        if(p.x>=width-px(46))return Close;
        if(p.x>=width-px(92))return Maximize;
        if(p.x>=width-px(138))return Minimize;
#endif
        return -1;
    }
    if(manual.replayAt && !readings && !openMenu){
        auto bar=replayBar();
        if(PtInRect(&bar,p)){
            if(p.x<bar.left+px(40))return ReplayPlay;
            if(p.x>=bar.right-px(38))return ReplayClose;
            return ReplayTrack;
        }
    }
    if(auto bar=satelliteBar();!openMenu && PtInRect(&bar,p)){
        const int x=p.x-bar.left,w=bar.right-bar.left;
        // The date between the arrows does nothing when clicked.
        return x<px(40)?SkyEarlier:x>=w-px(34)?SkyClose:x>=w-px(106)?SkyHome:x>=w-px(146)?SkyLater:int(SkyDate);
    }
    if(auto box=toolBox();!openMenu && PtInRect(&box,p)){
        auto button=toolButton();
        const int first=box.top+(box.top<button.top?px(3):px(36));
        const int row=(p.y-first)/px(28);
        return toolsOpen && p.y>=first && row<toolRows() && !PtInRect(&button,p)?ToolMeasure+row:int(ToolBack);
    }
    RECT track=slider;InflateRect(&track,px(8),0);
    if(PtInRect(&track,p))return Density;
    track=ageSlider;InflateRect(&track,px(8),0);
    if(!readings && PtInRect(&track,p))return Age;
    if(!readings && PtInRect(&homeButton,p))return ReturnHome;
    if(readingAt(p))return ReportLinkItem;
    if(!full && !collapsed && p.y>top && p.x>=side-px(2) && p.x<side+px(8))return RailEdge;
    if(auto box=infoRect();!openMenu && !IsRectEmpty(&box)){
        const int slack=px(5);
        const bool beside=p.x>=box.left-slack && p.x<box.left+slack && p.y<box.bottom+slack,
            below=p.y>=box.bottom-slack && p.y<box.bottom+slack && p.x>=box.left-slack && p.x<box.right;
        if(p.y>=box.top && (beside || below))
            return p.x<box.left+px(14) && p.y>=box.bottom-px(14)?InfoCorner:beside?InfoEdge:InfoBottom;
    }
    if(auto box=logRect();!openMenu && !IsRectEmpty(&box)){
        const int slack=px(5);
        const bool beside=p.x>=box.right-slack && p.x<box.right+slack,below=p.y>=box.bottom-slack && p.y<box.bottom+slack;
        if(p.x>=box.left && p.y>=box.top && p.x<box.right+slack && p.y<box.bottom+slack && (beside || below))
            return p.x>=box.right-px(14) && p.y>=box.bottom-px(14)?LogCorner:beside?LogEdge:LogBottom;
    }
    if(inInspector(p,map.image.picks.scrollTrack))return ReportThumb;
    if(!readings && !openMenu)for(size_t i=0;i<map.image.picks.links.size();++i)
        if(inInspector(p,map.image.picks.links[i].first))return ReportLinkItem+int(i);
    if(p.x<0 || p.x>=side || full)return -1;
    if(p.y>=last){
        for(int id:footerButtons){
            if(id==WidgetButton && prefs && prefs->widgetOff)continue;
            auto r=footerButton(id);
            if(PtInRect(&r,p))return id;
        }
        return -1;
    }
    if(p.y>=listed-px(180) && p.y<listed)
        return p.y<listed-px(144)?MapPage:p.y<listed-px(108)?OsintPage:p.y<listed-px(72)?NewsPage:p.y>=listed-px(36)?ReadingsPage:
               analysisShown() && p.x>=side/2?AnalysisPage:WatchPage;
    if(auto all=allButton();!news && PtInRect(&all,p))return AllButton;
    if(news)return p.x>=side-px(9) && limit?int(ScrollThumb):wireRow(p);
    if(p.y>=first && p.y<last){
        if(p.x>=side-px(9) && limit)return ScrollThumb;
        for(auto row:rows){
            int y=first+row.y-offset;
            if(row.overlay){
                if(p.y>=y && p.y<y+px(31))return row.overlay;
                continue;
            }
            if(row.id==Count && p.y>=y && p.y<y+px(34))return GroupButton+row.group;
            if(row.id!=Count && p.y>=y && p.y<y+px(31))
                return (p.x>=side-px(55)?SwitchButton:RowButton)+row.id;
        }
    }
    return -1;
}
void MapWindow::act(int id){
    if(id>=WireRow){
        if(!news || size_t(id-WireRow)>=wire->sources.size())return;
        wire->toggle(size_t(id-WireRow),*prefs);
        edit([off=wire->switchedOff()](Config& c){c.wireOff=off;});
        RECT r{0,first,side,last};InvalidateRect(window,&r,FALSE);
        return;
    }
    if(id>=MenuItem){
        const int i=id-MenuItem;
        // The dots at the end of a saved place open its own menu.
        if(openMenu==ChipPlaces && i<int(prefs->places.size()) && pointer.x>=dropdown.right-px(40)){menuChip=i;popup(ChipMenu);}
        else choose(i);
        return;
    }
    if(id>=ReportLinkItem){
        if(pressedLink.rfind(L"retry:",0)==0)PostMessageW(host,mapEvent,RetryFeed,_wtoi(pressedLink.c_str()+6));
        else if(pressedLink.rfind(L"layer:",0)==0)spotlight(Metric(_wtoi(pressedLink.c_str()+6)));
        else if(pressedLink.rfind(L"explain:",0)==0)explain(pressedLink.substr(8));
        else if(!pressedLink.empty())openReport(window,pressedLink);
        return;
    }
    if(isMenu(id)){popup(id);return;}
    if(id>=ToolMeasure && id<=ToolClear){
        if(id==ToolDraw && manual.drawing && manual.shape.size()>=3){finishArea();return;}
        const int commands[]{ToggleMeasure,ToggleCircle,ToggleDraw,ToggleNote,ToggleSatellite,ShowGlobe,ClearDrawings};
        if(id==ToolGlobe)toolsOpen=false;
        chipCommand(commands[id-ToolMeasure]);
        InvalidateRect(window,&area,FALSE);return;
    }
    if(id==ChipReplay || id==ReplayClose){startReplay(id==ChipReplay && !manual.replayAt);return;}
    if(id==ReplayPlay){playReplay(!replayRunning);return;}
    if(id==SkyDate)return;
    if(id==SkyClose){manual.skyBack=0;chipCommand(ToggleSatellite);return;}
    if(id==SkyEarlier || id==SkyLater){
        const int back=std::clamp(manual.skyBack+(id==SkyEarlier?1:-1),0,60);
        if(back==manual.skyBack)return;
        manual.skyBack=back;
        InvalidateRect(window,nullptr,FALSE);PostMessageW(host,mapEvent,RedrawMap,0);return;
    }
    if(id==SkyHome){
        pan={};pointer={-1,-1};
        fly(prefs->place,150);
        InvalidateRect(window,nullptr,FALSE);return;
    }
    if(id==ChipLock){edit([](Config& c){c.panelsLocked=!c.panelsLocked;},true);return;}
    if(id==ChipNight){chipCommand(ToggleNight);return;}
    if(id==ChipAI){
        if(!ai::installed()){popup(ChipAI);return;} // Offer the way to set it up.
        aiFlippedAt=GetTickCount64();SetTimer(window,AiTimer,16,nullptr);
        const bool on=!prefs->aiEnabled;
        edit([on](Config& c){c.aiEnabled=on;},true);
        if(!on)ai::unload(); // Give the memory back at once.
        return;
    }
    if(id==AllButton){toggleAll();return;}
    if(id==WorldButton){chipCommand(ToggleWorldStrip);return;}
    if(id==ChipFull){toggleFull();return;}
    if(id==JammingButton){
        edit([on=!prefs->jammingMap](Config& c){c.jammingMap=on;if(on){auto list=c.forMap();list.setReading(Aircraft,true);c.keepMap(list);}},true);
        return;
    }
    if(id==MilitaryButton){
        edit([on=!prefs->militaryMap](Config& c){c.militaryMap=on;if(on){auto list=c.forMap();list.setReading(Aircraft,true);c.keepMap(list);}},true);
        return;
    }
    if(id==ChipPlaces || (id==ViewLocal && showing(ViewLocal))){popup(ChipPlaces);return;}
    if(id==ChipCountries || (id==ViewNational && showing(ViewNational))){popup(ChipCountries);return;}
    if(id>=ViewLocal && id<=ViewWorld){if(!readings)openView(id);return;}
    if(id==ChipAdd){
        if(readings)chipCommand(SaveLayout);
        return;
    }
    if(id>=ChipFirst && id<=ChipLast){
        if(readings)openLayout(size_t(id-ChipFirst));
        return;
    }
    if(isChip(id))return;
    if(id==ReturnHome){recenter();return;}
    if(id==Minimize){ShowWindow(window,SW_MINIMIZE);return;}
    if(id==Maximize){ShowWindow(window,IsZoomed(window)?SW_RESTORE:SW_MAXIMIZE);return;}
    if(id==Close){PostMessageW(host,mapEvent,CloseMap,0);return;}
    if(id==WidgetButton){PostMessageW(host,mapEvent,MapWidget,0);return;}
    if(id==SaverButton){PostMessageW(host,mapEvent,MapSaver,0);return;}
    if(id==SettingsButton){PostMessageW(host,mapEvent,MapSettings,0);return;}
    if(id==TopoButton || id==WaterButton){
        PostMessageW(host,mapEvent,id==TopoButton?ToggleTopography:ToggleWaterways,0);
        return;
    }
    if(id==PanelButton){collapsed=!collapsed;layout();}
    else if(id==NewsPage || id==OsintPage || id==WatchPage || id==AnalysisPage){
        if(wire)wire->show(id==WatchPage?Wire::WatchView:id==AnalysisPage?Wire::AnalysisView:id==OsintPage?Wire::OsintView:Wire::NewsView);
        showNews(true);layout();drawWire();InvalidateRect(window,nullptr,FALSE);return;
    }
    else if(id==MapPage || id==ReadingsPage){
        focus=Count;
        if(news)showNews(false);
        if(readings!=(id==ReadingsPage)){
            details.stop(window,manual);
            startReplay(false);
            readings=id==ReadingsPage;
            // Keep the map's center, zoom and selection but stop its renderer.
            map.reset();pan={};if(board)board->sleep();KillTimer(window,4);KillTimer(window,PanelTimer);
            endNaming(false);
            PostMessageW(host,mapEvent,SaveWindow,0);
            indicate({},{},{});
            offset=0;hover=-1;layout();
        }else if(!readings)manual.setSelection();
    }
    else if(id>=GroupButton && id<GroupButton+ModeCount){
        expanded.flip(id-GroupButton);
        PostMessageW(host,mapEvent,SaveWindow,0);
        layout();
        RECT r{0,first,side,last};InvalidateRect(window,&r,FALSE);
        return;
    }
    else if(id>=SwitchButton){
        if(readings && board && !has(Metric(id-SwitchButton)))board->arrive(Metric(id-SwitchButton));
        PostMessageW(host,mapEvent,ChangeReading,id-SwitchButton);
        return;
    }else if(id>=RowButton){
        auto reading=Metric(id-RowButton);
        if(readings){
            if(!has(reading)){
                if(board)board->arrive(reading);
                PostMessageW(host,mapEvent,ChangeReading,reading);
            }
            PostMessageW(host,previewMsg,reading,0);
            return;
        }
        focus=focus==reading?Count:reading;
        manual.setSelection();
        if(!has(reading)){
            PostMessageW(host,mapEvent,ChangeReading,reading);
            return;
        }
    }else return;
    InvalidateRect(window,nullptr,FALSE);
    PostMessageW(host,mapEvent,RefreshMap,0);
}
// The drop-down shares the client surface so the live map can show
// through it without a second rectangular Windows menu border.
void MapWindow::popup(int id){
    stopSearch();
    bool closing=id==openMenu;
    dismiss();
    if(closing)return;
    openMenu=id;
    auto add=[&](int command,const wchar_t* title,const wchar_t* shortcut=L"",bool checked=false){
        wstring name(title);
        name.erase(std::remove(name.begin(),name.end(),L'&'),name.end());
#ifdef __APPLE__
        if(!wcsncmp(shortcut,L"Ctrl+",5)){items.push_back({command,name,L"\u2318"+wstring(shortcut+5),checked});return;}
#endif
        items.push_back({command,name,shortcut,checked});
    };
    if(id==ModeButton){
        add(ToggleAlerts,tr(L"Alerts only"),L"",prefs->alertsOnly);
        add(TogglePriority,tr(L"Event priority"),L"",prefs->priority);
        add(ToggleSounds,tr(L"Sound effects"),L"",prefs->tones);
        add(ToggleAll,tr(anyOn()?L"Clear all":L"Turn all on"));
        for(int i=0;i<ModeCount;++i){
            if(i && std::none_of(rows.begin(),rows.end(),[i](auto r){return r.group==i;}))continue;
            add(100+i,tr(modes[i]),L"",prefs->mode==i);
        }
    }else if(id==ViewButton){
        if(readings){
            add(ToggleClocks,L"Date and time strip",L"",prefs->timeEnabled());
            add(ToggleWorldStrip,L"World time strip",L"",prefs->worldStrip);
            add(ToggleLock,L"Lock panels",L"",prefs->panelsLocked);
            if(board && !prefs->panelsLocked){
                if(board->anySides(false))add(CompactAll,L"Compact all panels");
                if(board->anySides(true))add(ExpandAll,L"Expand all panels");
                add(TidyPanels,L"Close the gaps");
            }
        }else{
            add(ToggleTopography,tr(L"Topography"),L"",prefs->topography);
            add(ToggleWaterways,tr(L"Waterways"),L"",prefs->waterways);
            add(ToggleBlack,L"True black map",L"",prefs->blackMap);
            add(ToggleTidy,L"Less clutter",L"",prefs->tidyMap);
            add(ToggleLog,tr(L"Event history"),L"",prefs->mapLog);
            add(ToggleInfo,L"Info box",L"",prefs->mapInfo);
        }
        add(ToggleNight,L"Night mode",L"",night);
        add(ToggleNightAuto,L"Night from sunset",L"",prefs->nightAuto);
        add(ToggleNightRed,L"Night color: red",L"",prefs->nightRed);
#ifdef __APPLE__
        add(ToggleFull,L"Full view",L"\u2303\u2318F",full); // F11 shows the desktop on a Mac.
#else
        add(ToggleFull,L"Full view",L"F11",full);
#endif
    }else if(id==ChipPlaces){
        const auto& here=location.valid()?location:prefs->place;
        for(size_t i=0;i<prefs->places.size();++i){
            const auto& p=prefs->places[i].place;
            add(OpenPlace+int(i),p.name.c_str(),L"\u22ef",distanceMiles(here.lat,here.lon,p.lat,p.lon)<std::max(1.,manual.miles*.05));
        }
        add(SaveView,L"Save this view…");
        add(FindCity,L"Add a city…");
    }else if(id==ChipCountries){
        add(OpenCountry,L"United States",L"",prefs->country.empty());
        for(size_t i=0;i<prefs->countries.size();++i)
            add(OpenCountry+1+int(i),prefs->countries[i].c_str(),L"",prefs->countries[i]==prefs->country);
        add(AddCountry,L"Add a country…");
        if(!prefs->country.empty())add(RemoveCountry,(L"Remove "+prefs->country).c_str());
    }else if(id==PanelMenu){
        auto t=board?board->tile(panelKey):nullptr;
        if(!t){openMenu=0;return;}
        if(t->sides)add(PanelCompact,t->slot.compact?L"Expand":L"Compact");
        if(t->slot.w!=t->slot.unitW)add(PanelReset,L"Original size");
        if(!t->strip && t->panel.focus!=Count)add(PanelOff,L"Turn off");
        if(items.empty()){openMenu=0;return;}
    }else if(id==ChipAI){
        add(MapAiSettings,L"Set up the free AI model…");
    }else if(id==ChipMenu){
        if(readings){
            add(UpdateLayout,L"Update to what's on screen");
            add(RenameLayout,L"Rename…");
            add(DeleteLayout,L"Delete");
        }else{
            add(UpdatePlace,L"Update to this view");
            add(RenamePlace,L"Rename…");
            add(DeletePlace,L"Remove");
        }
    }else{
        if(readings && !prefs->panelsLocked){
            if(board && !board->history.empty())add(UndoPanels,L"Undo panel change",L"Ctrl+Z");
            add(ResetPanels,L"Reset panel layout");
        }
        add(MapSettings,tr(L"&Settings…"),L"Ctrl+,");
        if(!prefs->widgetOff)add(MapWidget,tr(L"Widget mode"));
        add(MapOddsWidget,L"Prediction odds widget",L"",prefs->oddsWidget);
        add(MapSaver,tr(L"Screensaver"));
        add(MapTour,L"Quick tour");
        add(MapAbout,tr(L"About INTMON"));
        add(CloseMap,tr(L"Close window"),L"Ctrl+W");
        add(MapQuit,tr(L"&Quit"),L"Ctrl+Q");
    }
    int left=id==ModeButton?mode.left:id==ViewButton?view.left:file.left;
    if(isChip(id))for(const auto& chip:chips)
        if(chip.id==(id==ChipAI?int(ChipAI):readings?ChipFirst+menuChip:int(id==ChipCountries?ViewNational:ViewLocal)))left=chip.box.left;
    int y=top-px(5);
    if(id==PanelMenu){
        left=std::min<int>(menuAt.x,width-px(220));
        y=std::min<int>(menuAt.y,height-px(20)-int(items.size())*px(29));
    }
    dropdown={left,y,left+px(id==FileButton || id==ChipMenu || id==ChipPlaces || id==ChipCountries || id==ChipAI?228:209),y+px(divider()?19:10)+int(items.size())*px(29)};
    InvalidateRect(window,nullptr,FALSE);
}
void MapWindow::dismiss(){
    if(!openMenu)return;
    items.clear();openMenu=0;choice=-1;hover=-1;
    InvalidateRect(window,nullptr,FALSE);
}
// How many entries come before the line in the open menu, if it has one.
int MapWindow::divider() const{
    return openMenu==ModeButton?modeActions:openMenu==ChipPlaces?int(prefs->places.size()):
           openMenu==ChipCountries?1+int(prefs->countries.size()):0;
}
void MapWindow::choose(int index){
    if(index<0 || index>=int(items.size()))return;
    int cmd=items[index].command;
    dismiss();
    if(cmd>=OpenCountry){
        const size_t i=size_t(cmd-OpenCountry);
        if(!i)pickCountry(L"United States");
        else if(i<=prefs->countries.size())pickCountry(prefs->countries[i-1]);
        return;
    }
    if(cmd>=OpenPlace){openPlace(size_t(cmd-OpenPlace));return;}
    if(cmd>=LocalActions && cmd<100){chipCommand(cmd);return;}
    if(cmd==ResetPanels){
        if(board)board->resetAll();
        PostMessageW(host,mapEvent,RedrawMap,0);
    }
    else if(cmd==UndoPanels)undoPanels();
    else if(cmd>=100)PostMessageW(host,mapEvent,ChangeMode,cmd-100);
    else PostMessageW(host,mapEvent,cmd,0);
}
void MapWindow::drawMenu(HDC dc){
    using namespace Gdiplus;
    const auto& r=dropdown;
    int diam=px(16);
    {
        Graphics g(dc);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        GraphicsPath path;
        path.AddArc(r.left,r.top,diam,diam,180,90);
        path.AddArc(r.right-diam,r.top,diam,diam,270,90);
        path.AddArc(r.right-diam,r.bottom-diam,diam,diam,0,90);
        path.AddArc(r.left,r.bottom-diam,diam,diam,90,90);
        path.CloseFigure();
#ifdef __APPLE__
        // A soft shadow turns into a solid ring where it crosses the sidebar
        // here, so the menu has a solid face and a fine edge instead.
        SolidBrush surface(Color(255,32,32,32));
        g.FillPath(&surface,&path);
        Pen edge(Color(255,63,63,65),1.f);
        g.DrawPath(&edge,&path);
#else
        for(int i=1;i<=4;++i){
            Pen shade(Color(14,0,0,0),float(px(4*i)));
            g.DrawPath(&shade,&path);
        }
        SolidBrush surface(Color(237,32,32,32));
        g.FillPath(&surface,&path);
#endif
    }
    for(int i=0;i<int(items.size());++i){
        auto& e=items[i];
        int y=r.top+px(5)+i*px(29);
        if(const int split=divider();split && i>=split){
            if(i==split)fill(dc,{r.left+px(12),y+px(4),r.right-px(12),y+px(4)+1},RGB(63,63,65));
            y+=px(9);
        }
        RECT item{r.left+px(5),y,r.right-px(5),y+px(28)};
        if(choice==i)pill(dc,item,px(6),RGB(50,50,50));
        if(e.checked)label(dc,icons,L"\ue73e",{r.left+px(10),y,r.left+px(29),item.bottom},ink,DT_CENTER);
        item.left+=px(openMenu==ModeButton || openMenu==ViewButton || openMenu==ChipPlaces || openMenu==ChipCountries?28:10);item.right-=px(10);
        label(dc,normal,e.shortcut.c_str(),item,muted,DT_RIGHT);
        if(!e.shortcut.empty())item.right-=px(60);
        label(dc,normal,e.title.c_str(),item,ink);
    }
}

void MapWindow::chrome(HDC dc){
    if(full){fill(dc,{0,0,width,height},canvas);drawStrips(dc);drawBrand(dc);return;}
    fill(dc,{0,0,width,height},rail);
    pill(dc,{side,top,width+px(14),height+px(14)},px(13),canvas);
    auto icon=[&](const wchar_t* glyph,int center,int y,COLORREF color){
        label(dc,icons,glyph,{center-px(13),y-px(13),center+px(13),y+px(13)},color,DT_CENTER);
    };
    auto hoverBox=[&](int id,RECT r){
        if(hover==id || openMenu==id)pill(dc,r,px(6),id==Close?RGB(181,45,55):pressed==id?selected:over);
    };
    const int start=titleLeft();
    hoverBox(PanelButton,{start+px(6),px(3),start+px(40),top-px(3)});
    icon(L"\ue700",start+px(23),top/2,muted);
    auto menuHover=[&](int id,RECT r){
        r.top+=px(2);r.bottom-=px(2);
        hoverBox(id,r);
    };
    menuHover(FileButton,file);menuHover(ModeButton,mode);menuHover(ViewButton,view);
    label(dc,normal,tr(L"View"),view,hover==ViewButton||openMenu==ViewButton?ink:muted,DT_CENTER);
    drawChips(dc);
    drawBrand(dc);
    label(dc,normal,tr(L"File"),file,hover==FileButton||openMenu==FileButton?ink:muted,DT_CENTER);
    label(dc,normal,tr(L"Mode"),mode,hover==ModeButton||openMenu==ModeButton?ink:muted,DT_CENTER);
#ifndef __APPLE__ // A Mac window has its own three buttons, at the left.
    const wchar_t* glyphs[]={L"\ue921",IsZoomed(window)?L"\ue923":L"\ue922",L"\ue8bb"};
    for(int i=0;i<3;i++){
        int x=width-(3-i)*px(46);
        hoverBox(Minimize+i,{x,0,x+px(46),top});
        icon(glyphs[i],x+px(23),top/2,text);
    }
#endif
    drawStrips(dc);
    if(news){
        if(!collapsed){pages(dc);wireRail(dc);footer(dc);pageTip(dc);}
        return;
    }
    // The row with the slider and the city, which can be the title bar.
    const int rowTop=raised?0:top,rowEnd=raised?top:top+px(38);
    int center=(rowTop+rowEnd)/2,right=raised?homeButton.right-px(8):width-px(23);
    // Logarithmic spacing keeps the lower, commonly used counts easy to set.
    double fraction=std::log(shownDensity()/10.)/std::log(maxDensity/10.);
    int knob=slider.left+int(std::round(fraction*(slider.right-slider.left)));
    auto& f=finder;
    if(!readings){
        RECT b=f.box;
        pill(dc,b,px(8),f.active?RGB(79,79,82):RGB(fieldBorder>>16,(fieldBorder>>8)&255,fieldBorder&255));
        InflateRect(&b,-1,-1);
        pill(dc,b,px(8),fieldColor);
        bool busy=f.active && !f.query.empty() && f.busy();
        if(busy){
            Gdiplus::Graphics g(dc);
            g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            Gdiplus::Pen pen(Gdiplus::Color(169,168,173),1.45f*dpi/96);
            g.DrawArc(&pen,int(b.left)+px(10),center-px(6),px(12),px(12),float(GetTickCount64()%950)*360/950,244.f);
        }else icon(L"\ue721",b.left+px(15),center,muted);
        // What was found stays named here, with its own way to clear it.
        if(!f.active && manual.found){
            label(dc,bold,manual.found->name.c_str(),{b.left+px(30),b.top,b.right-px(28),b.bottom},RGB(255,122,214));
            icon(L"\ue711",b.right-px(14),center,ink);
        }else if(!f.active)label(dc,normal,tr(L"Search"),{b.left+px(30),b.top,b.right-px(5),b.bottom},muted);
        if(f.active && !f.query.empty())icon(L"\ue711",b.right-px(14),center,muted);
    }
    bool wrap=slider.top>top+px(35);
    auto control=[&](const RECT& bar,int id,int left,int thumb,const wchar_t* title,const wstring& value){
        int y=(bar.top+bar.bottom)/2;
        label(dc,normal,title,{left,bar.top,bar.left-px(6),bar.bottom},text);
        pill(dc,{bar.left,y-px(2),bar.right,y+px(2)},px(2),RGB(72,72,75));
        if(thumb>bar.left)pill(dc,{bar.left,y-px(2),thumb,y+px(2)},px(2),RGB(194,194,198));
        int rad=px((sliding && pressed==id)||hover==id?7:6);
        pill(dc,{thumb-rad,y-rad,thumb+rad,y+rad},rad,ink);
        label(dc,normal,value.c_str(),{bar.right+px(14),bar.top,bar.right+px(62),bar.bottom},ink);
    };
    control(slider,Density,raised?raised:readings||wrap?side+px(22):f.box.right+px(16),knob,tr(L"Density"),std::to_wstring(shownDensity()));
    if(!readings){
        int i=int(std::lower_bound(std::begin(reportMinutes),std::end(reportMinutes),minutes)-std::begin(reportMinutes));
        int ageKnob=ageSlider.left+MulDiv(i,ageSlider.right-ageSlider.left,int(std::size(reportMinutes))-1);
        auto value=minutes<60?format(L"%d min",minutes):format(L"%d h",minutes/60);
        control(ageSlider,Age,slider.right+px(58),ageKnob,tr(L"Updated within"),value);
    }
    int countX=wrap?f.box.right:readings?slider.right+px(14):ageSlider.right+px(26);
    const auto& place=!readings && location.valid()?location:prefs->place;
    SIZE sz{};SelectObject(dc,normal);
    GetTextExtentPoint32W(dc,place.name.c_str(),int(place.name.size()),&sz);
    int pin=raised?homeButton.left+px(16):std::max<int>(std::max<int>(homeButton.left+px(14),countX+px(126)),right-sz.cx-px(16));
    hoverBox(ReturnHome,homeButton);
    bool away=!readings && (location.valid() || manual.miles!=ManualMap::homeRadius);
    icon(away || hover==ReturnHome?L"\ue72c":L"\ue707",pin,center,away?ink:muted);
    if(!readings && !worldView()){
        auto range=format(manual.miles<10?L"%.1f %ls":L"%.0f %ls",manual.miles,tr(L"MI"));
        label(dc,normal,range.c_str(),{pin-px(100),top,pin-px(20),top+px(38)},muted,DT_RIGHT);
    }
    label(dc,normal,place.name.c_str(),{pin+px(14),rowTop,right,rowEnd},text,DT_RIGHT);
    if(!raised && focus!=Count && pin-countX>px(290))
        label(dc,bold,tr(readingName(focus)),{countX+px(51),top,pin-px(109),top+px(38)},text);
    if(collapsed)return;
    pages(dc);
    layerBar(dc);
    auto saved=SaveDC(dc);
    IntersectClipRect(dc,0,first,side,last);
    // While the camera is still, every enabled layer retains a hover
    // target for its source and next scheduled check.
    auto offline=[](Metric id){return id==Parks || id==Plants || id==RadioWx || id==Repeater;};
    auto paused=[&](Metric id){return focus!=Count && focus!=id;};
    auto scheduled=[&](Metric id){return id!=Roads && !readings && !paused(id) && !offline(id);};
    int tipY=-1;
    Tick tipTime=0;
    bool tipBusy=false,tipPaused=false,tipOffline=false;
    vector<wstring> tipSources;
    // These two switches fetch tiles on camera changes, so only show a
    // spinner while a worker is running. There is no timed refresh.
    const bool terrainBusy=details.contours && details.contours->active && !details.contours->ready();
    const bool waterBusy=details.streets && details.streets->active && details.streets->camera.water && details.streets->busy();
    auto status=[&](int y,bool busy,Tick deadline,const Row& row){
        Gdiplus::Graphics g(dc);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        float x=float(side-px(65)),r=5.f*dpi/96;
        Gdiplus::Pen pen(busy?Gdiplus::Color(166,164,169):Gdiplus::Color(116,114,120),
                         (busy?1.45f:1.f)*dpi/96);
        if(!openMenu && clockHover && std::abs(pointer.y-y)<=px(10)){
            tipY=y;tipTime=deadline;tipBusy=busy;
            tipPaused=!busy && (row.id==Count?deadline==~Tick(0) && focus!=Count && !belongs(row.group,focus,false):paused(row.id));
            tipOffline=!busy && !tipPaused && (row.id==Count?deadline==~Tick(0):offline(row.id));
            auto addSource=[&](wstring s){
                if(!s.empty() && std::find(tipSources.begin(),tipSources.end(),s)==tipSources.end())tipSources.push_back(s);
            };
            if(row.id==Count && row.group==EnvironmentMode){
                if(terrainBusy && row.overlay!=WaterButton)addSource(L"Mapzen Terrain");
                if(waterBusy && row.overlay!=TopoButton)addSource(L"OpenFreeMap");
            }
            for(int i=0;!row.overlay && i<ReadingEnd;++i){
                auto id=Metric(i);
                if(row.id==Count?!belongs(row.group,id,readings):id!=row.id)continue;
                if(!has(id) || (busy && !fetching[i]))continue;
                if(row.id==Count && !busy && !tipOffline && !tipPaused &&
                    (!scheduled(id) || deadlines[i]!=deadline))continue;
                if(!factBusy[i] || baseBusy[i]){
                    const auto& center=location.valid()?location:prefs->place;
                    if(id==Rail)addSource(finnishRail(center)?L"Fintraffic / digitraffic.fi":
                        northAmericanRail(center)?L"Amtraker":L"trains.csv");
                    else addSource(sources(id));
                }
                if(factBusy[i])addSource(id==Aircraft?L"ADSBdb / Wikidata":id==Marine?L"Open Waters / Wikidata":L"Wikidata");
            }
        }
        if(busy)g.DrawArc(&pen,x-r,y-r,2*r,2*r,float(GetTickCount64()%1120)*360/1120,240.f);
        else{
            g.DrawEllipse(&pen,x-r,y-r,2*r,2*r);
            g.DrawLine(&pen,x,float(y),x,y-r*.62f);
            g.DrawLine(&pen,x,float(y),x+r*.51f,y+r*.22f);
        }
    };
    for(auto row:rows){
        int y=first+row.y-offset;
        if(y+px(34)<first || y>=last)continue;
        if(!row.overlay && row.id==Count){
            int id=GroupButton+row.group;
            bool hot=hover==id || cursor==id;
            if(hot)pill(dc,{px(8),y,side-px(10),y+px(33)},px(7),over);
            icon(expanded[row.group]?L"\ue70d":L"\ue76c",px(25),y+px(17),hot?ink:muted);
            int enabled=0;
            bool pending=false;
            Tick earliest=~Tick(0);
            for(int i=0;i<ReadingEnd;++i)
                if(belongs(row.group,Metric(i),readings) && has(Metric(i))){
                    ++enabled;pending|=fetching[i];
                    if(scheduled(Metric(i)))earliest=std::min(earliest,deadlines[i]);
                }
            if(!readings && row.group==EnvironmentMode){
                if(terrainBusy || waterBusy)pending=true;
                if(enabled || pending){
                    if(!expanded[row.group])status(y+px(17),pending,earliest,row);
                }
                enabled+=int(prefs->topography)+int(prefs->waterways);
            }else if(!readings && enabled && !expanded[row.group])status(y+px(17),pending,earliest,row);
            label(dc,bold,tr(modes[row.group]),{px(44),y,side-px(76),y+px(34)},hot?ink:RGB(187,183,186));
            if(enabled)label(dc,normal,std::to_wstring(enabled).c_str(),{side-px(44),y,side-px(23),y+px(34)},muted,DT_RIGHT);
            continue;
        }
        bool active=!row.overlay && focus==row.id;
        bool enabled=row.overlay==TopoButton?prefs->topography:row.overlay==WaterButton?prefs->waterways:
            row.overlay==MilitaryButton?prefs->militaryMap:row.overlay==JammingButton?prefs->jammingMap:row.overlay==WorldButton?prefs->worldStrip:has(row.id);
        bool hot=row.overlay?(hover==row.overlay || cursor==row.overlay):
            hover==RowButton+row.id || hover==SwitchButton+row.id || cursor==RowButton+row.id;
        RECT r{px(8),y,side-px(10),y+px(30)};
        if(active||hot)pill(dc,r,px(7),active?selected:over);
        // The row focuses a feed. Only the switch can turn an enabled one off.
        r.left=px(34);r.right=side-px(57);
        if(!readings && enabled){
            bool tileBusy=row.overlay==TopoButton?terrainBusy:row.overlay==WaterButton && waterBusy;
            if(row.id==Roads?fetching[Roads]:(!row.overlay || tileBusy)){
                r.right=side-px(75);
                if(row.overlay)status(y+px(15),true,0,row);
                else status(y+px(15),fetching[row.id],deadlines[row.id],row);
            }
        }
        auto title=row.overlay==TopoButton?L"Topography":row.overlay==WaterButton?L"Waterways":
            row.overlay==MilitaryButton?L"Military only":row.overlay==JammingButton?L"GPS interference":row.overlay==WorldButton?L"World time strip":readingName(row.id);
        if(row.overlay==MilitaryButton){
            // Indented under Aircraft, with a tick box in place of a switch.
            const int bx=px(46),by=y+px(8);
            pill(dc,{bx,by,bx+px(14),by+px(14)},px(3),enabled?RGB(226,225,228):hot?RGB(104,101,108):RGB(77,75,80));
            if(enabled)label(dc,icons,L"\ue73e",{bx-px(3),by-px(2),bx+px(17),by+px(16)},RGB(40,39,42),DT_CENTER);
            else pill(dc,{bx+1,by+1,bx+px(14)-1,by+px(14)-1},px(2),active||hot?over:rail);
            r.left=bx+px(22);r.right=side-px(20);
            label(dc,normal,tr(title),r,enabled?text:muted);
            continue;
        }
        label(dc,active?bold:normal,tr(title),r,active?ink:enabled?text:muted);
        int a=side-px(49),b=side-px(21),cy=y+px(15),h=px(8),k=h-px(2);
        pill(dc,{a,cy-h,b,cy+h},h,enabled?RGB(226,225,228):hot?RGB(104,101,108):RGB(77,75,80));
        int cx=enabled?b-h:a+h;
        pill(dc,{cx-k,cy-k,cx+k,cy+k},k,enabled?RGB(40,39,42):RGB(206,204,209));
    }
    if(tipY>=0){
        wstring tip=tipBusy?prefs->tr(L"Loading"):tipPaused?prefs->tr(L"Paused"):
            tipOffline?prefs->tr(L"Local data"):estimate(*prefs,tipTime,utcSeconds());
        for(const auto& source:tipSources)tip+=L"\n"+source;
        SelectObject(dc,normal);
        constexpr UINT flags=DT_CENTER|DT_WORDBREAK|DT_NOPREFIX;
        RECT measured{0,0,side-px(47),0};
        DrawTextW(dc,tip.c_str(),-1,&measured,flags|DT_CALCRECT);
        int h=std::min<int>(measured.bottom+px(14),std::max(1,last-first));
        int y=tipY-h-px(15);
        if(y<first)y=std::min(last-h,tipY+px(15));
        RECT box{px(11),y,side-px(14),y+h};
        pill(dc,box,px(7),RGB(57,56,60));
        InflateRect(&box,-px(10),-px(7));SetTextColor(dc,ink);
        DrawTextW(dc,tip.c_str(),-1,&box,flags|DT_END_ELLIPSIS);
    }
    if(limit)pill(dc,thumb,px(2),dragging?muted:RGB(72,69,74));
    RestoreDC(dc,saved);
    footer(dc);
    pageTip(dc);
}
void MapWindow::drawStrips(HDC dc){
    if(IsRectEmpty(&stripBox))return;
    const Tick now=utcSeconds();
    RECT r{stripBox.left,stripBox.top,stripBox.right,stripBox.top+px(26)};
    struct Part {wstring title,value;COLORREF color;};
    auto row=[&](const vector<Part>& parts){
        fill(dc,r,canvas);
        fill(dc,{r.left,r.bottom-1,r.right,r.bottom},RGB(52,66,74));
        const int n=int(parts.size()),w=r.right-r.left;
        for(int i=0;i<n;++i){
            SIZE a{},b{};
            SelectObject(dc,normal);GetTextExtentPoint32W(dc,parts[i].title.c_str(),int(parts[i].title.size()),&a);
            SelectObject(dc,bold);GetTextExtentPoint32W(dc,parts[i].value.c_str(),int(parts[i].value.size()),&b);
            const int cell=w/n,gap=px(8),all=a.cx+gap+b.cx;
            const bool named=all<=cell;
            int x=r.left+w*i/n+std::max<int>(0,(cell-(named?all:int(b.cx)))/2);
            if(named){label(dc,normal,parts[i].title.c_str(),{x,r.top,x+a.cx+px(2),r.bottom},muted);x+=a.cx+gap;}
            label(dc,bold,parts[i].value.c_str(),{x,r.top,x+b.cx+px(4),r.bottom},parts[i].color);
        }
        OffsetRect(&r,0,px(26));
    };
    if(prefs->timeEnabled()){
        const auto t=prefs->displayTime(now);
        vector<Part> parts;
        if(prefs->on(LocalDate))parts.push_back({tr(L"Date"),format(L"%04d-%02d-%02d",t.wYear,t.wMonth,t.wDay),RGB(150,235,190)});
        if(prefs->on(Uptime)){
            const auto mins=GetTickCount64()/60000;
            parts.push_back({tr(L"Uptime"),mins>=1440?format(L"%llu d %llu h",mins/1440,mins/60%24):format(L"%llu h %02llu m",mins/60,mins%60),RGB(122,205,235)});
        }
        if(prefs->on(Clock))parts.push_back({prefs->zoneLabel(),clockText(t.wHour,t.wMinute,t.wSecond),ink});
        row(parts);
    }
    if(prefs->worldStrip){
        // Made once a minute, and again when the clock style changes.
        static Tick made=0;static vector<std::pair<wstring,wstring>> cities;
        const Tick due=now/60*2+Tick(bool(twelveHour));
        if(made!=due){
            made=due;cities.clear();
            Series cards;Config universal;universal.useUtc=true;
            clocks(cards,universal,now);
            const auto& found=cards.at(WorldTime).points;
            for(const wchar_t* name:{L"Los Angeles",L"New York",L"São Paulo",L"UTC",L"London",L"Tokyo",L"Sydney"}){
                if(!wcscmp(name,L"UTC")){cities.push_back({name,format(L"%02d:%02d",int(now/3600%24),int(now/60%60))});continue;}
                for(const auto& c:found)if(c.name==name)cities.push_back({name,withoutSeconds(c.subtitle)});
            }
        }
        vector<Part> parts;
        for(const auto& c:cities)parts.push_back({c.first,c.second,c.first==L"UTC"?RGB(255,176,82):ink});
        // A narrow window shows fewer cities rather than times without names.
        auto crowded=[&]{
            return std::any_of(parts.begin(),parts.end(),[&](const Part& p){
                SIZE a{},b{};
                SelectObject(dc,normal);GetTextExtentPoint32W(dc,p.title.c_str(),int(p.title.size()),&a);
                SelectObject(dc,bold);GetTextExtentPoint32W(dc,p.value.c_str(),int(p.value.size()),&b);
                return a.cx+px(8)+b.cx>int(r.right-r.left)/int(parts.size());
            });
        };
        for(const wchar_t* name:{L"São Paulo",L"Tokyo",L"Los Angeles",L"London"})
            if(crowded())parts.erase(std::remove_if(parts.begin(),parts.end(),[&](const Part& p){return p.title==name;}),parts.end());
        row(parts);
    }
}
void MapWindow::tickClock(){
    if(IsRectEmpty(&stripBox) || IsIconic(window)){KillTimer(window,ClockTimer);return;}
    // Wake just after the next second begins.
    SYSTEMTIME t{};GetSystemTime(&t);
    SetTimer(window,ClockTimer,UINT(1010-t.wMilliseconds),nullptr);
    InvalidateRect(window,&stripBox,FALSE);
}
// Above the switches: how many are on, and one button for all of them.
RECT MapWindow::allButton() const{return {side-px(94),listed+px(3),side-px(10),listed+px(31)};}
void MapWindow::layerBar(HDC dc){
    int on=0;
    for(int i=0;i<ReadingEnd;++i)if(i!=Count && i!=EndMetric && has(Metric(i)) &&
        std::any_of(std::begin(groups),std::end(groups),[&](Mode m){return belongs(m,Metric(i),readings);}))++on;
    auto box=allButton();
    const bool hot=hover==AllButton || cursor==AllButton;
    pill(dc,box,px(7),pressed==AllButton?selected:hot?RGB(62,58,61):over);
    label(dc,normal,anyOn()?L"All off":cleared.on.empty()?L"All on":L"Put back",box,hot?ink:text,DT_CENTER);
    label(dc,normal,format(L"%d on",on).c_str(),{px(18),box.top,box.left-px(6),box.bottom},muted);
}
void MapWindow::toggleAll(){
    if(anyOn()){
        cleared.on=PanelBoard::everythingOn(readings?*prefs:prefs->forMap());
        cleared.topography=prefs->topography;cleared.waterways=prefs->waterways;
        edit([map=!readings](Config& c){
            if(!map){c.setAllReadings(false);return;}
            auto list=c.forMap();list.setAllReadings(false);list.topography=list.waterways=false;c.keepMap(list);
        },true);
    }else edit([back=cleared,map=!readings](Config& c){
        Config list=map?c.forMap():Config{};
        Config& to=map?list:c;
        if(back.on.empty())to.setAllReadings(true);
        else{
            for(int id:back.on)to.setReading(Metric(id),true);
            if(map){to.topography=back.topography;to.waterways=back.waterways;}
        }
        if(map)c.keepMap(list);
    },true);
    focus=Count;manual.setSelection();
}
RECT MapWindow::infoRect() const{
    const auto& image=map.image;
    const auto& r=image.picks.inspector;
    if(readings || image.pixels.empty() || IsRectEmpty(&r))return {};
    int w=area.right-area.left,h=area.bottom-area.top;
    return {area.left+MulDiv(r.left,w,image.width),area.top+MulDiv(r.top,h,image.height),
            area.left+MulDiv(r.right,w,image.width),area.top+MulDiv(r.bottom,h,image.height)};
}
RECT MapWindow::logRect()const{
    const auto& image=map.image;
    const auto &r=image.picks.logBox.box,&plot=image.picks.plot;
    if(readings || news || image.pixels.empty() || IsRectEmpty(&r))return {};
    int w=area.right-area.left,h=area.bottom-area.top;
    return {area.left+MulDiv(plot.left+r.left,w,image.width),area.top+MulDiv(plot.top+r.top,h,image.height),
            area.left+MulDiv(plot.left+r.right,w,image.width),area.top+MulDiv(plot.top+r.bottom,h,image.height)};
}
// "plane|name|type" from the report's "What is this?" row. The plain answer
// shows at once; the model, if there is one, then words it more fully.
void MapWindow::explain(const wstring& asked){
    const size_t first=asked.find(L'|'),second=asked.find(L'|',first+1);
    if(first==wstring::npos || second==wstring::npos)return;
    const auto what=Metric(_wtoi(asked.c_str()));
    const auto name=asked.substr(first+1,second-first-1),type=asked.substr(second+1);
    manual.about=assist::plainKind(what,name,type);
    manual.aboutByAi=manual.aboutPending=false;
    if(prefs && prefs->aiEnabled && ai::installed() && !explainTask.valid()){
        auto narrow=[](const wstring& s){
            std::string out(size_t(s.size())*4+1,0);
            const int n=WideCharToMultiByte(CP_UTF8,0,s.c_str(),int(s.size()),&out[0],int(out.size()),nullptr,nullptr);
            out.resize(size_t(std::max(0,n)));return out;
        };
        try{
            explainTask=ai::askLater("You explain an aircraft, satellite or ship shown on a tracking map, to a curious reader. In at "
                "most two short plain sentences say what this kind of craft is and what it is used for. Do not state any numbers. "
                "Do not guess where it is going or why. If you do not know it, repeat the plain description.",
                "Name: "+narrow(name)+"\nType: "+narrow(type)+"\nPlain description: "+narrow(manual.about)+"\n",90);
            manual.aboutPending=true;
            SetTimer(window,ExplainTimer,200,nullptr);
        }catch(...){}
    }
    PostMessageW(host,mapEvent,RedrawMap,0);
}
void MapWindow::tickExplain(){
    if(explainTask.valid() && explainTask.wait_for(std::chrono::seconds(0))!=std::future_status::ready)return;
    KillTimer(window,ExplainTimer);
    if(!explainTask.valid())return;
    std::string reply;
    try{reply=explainTask.get();}catch(...){}
    // Picking something else since asking drops the answer.
    if(!manual.aboutPending)return;
    manual.aboutPending=false;
    const auto said=tidyReply(reply,0);
    if(!said.empty()){manual.about=said;manual.aboutByAi=true;}
    PostMessageW(host,mapEvent,RedrawMap,0);
}
void MapWindow::resizeParts(POINT p){
    if(sizing>=LogEdge && sizing<=LogCorner){
        const auto box=logRect();
        const double unit=map.image.picks.logUnit*double(area.right-area.left)/std::max(1,map.image.width);
        if(unit<=0 || IsRectEmpty(&box))return;
        if(sizing!=LogBottom)logWidth=std::clamp(int(std::lround((p.x-sizeGrab.x-box.left)/unit)),FullMapView::logLeast,FullMapView::logMost);
        if(sizing!=LogEdge)logRows=std::clamp(int(std::lround(((p.y-sizeGrab.y-box.top)/unit-27)/FullMapView::logRow)),1,int(SessionLog::limit));
        if(!redrawSoon){redrawSoon=true;SetTimer(window,2,16,nullptr);}
        return;
    }
    if(sizing==RailEdge){
        const int next=std::clamp(MulDiv(p.x-sizeGrab.x,96,dpi),190,std::min(420,MulDiv(width,96,dpi)*2/5));
        if(next==railWidth)return;
        railWidth=next;pan={};
        layout();if(news)drawWire();
        InvalidateRect(window,nullptr,FALSE);
        SetTimer(window,1,90,nullptr);
        return;
    }
    const int wide=std::clamp(MulDiv(area.right-(p.x-sizeGrab.x),96,dpi),180,560),
        tall=std::max(130,MulDiv(p.y-sizeGrab.y-infoRect().top,96,dpi));
    if(sizing!=InfoBottom)infoWidth=wide;
    // Pulled past its last row, the box goes back to fitting its content.
    if(sizing!=InfoEdge)infoHeight=tall>=map.image.picks.infoNeed?0:tall;
    if(!redrawSoon){redrawSoon=true;SetTimer(window,2,16,nullptr);}
}
void MapWindow::finishSizing(){
    if(!std::exchange(sizing,0))return;
    edit([r=railWidth,w=infoWidth,h=infoHeight,lw=logWidth,lr=logRows](Config& c){c.railWidth=r;c.infoWidth=w;c.infoHeight=h;c.logWidth=lw;c.logRows=lr;});
    PostMessageW(host,mapEvent,RefreshMap,0);
}
// Widget, screen saver and Settings, on every page.
void MapWindow::footer(HDC dc){
    for(int id:footerButtons){
        if(id==WidgetButton && prefs->widgetOff)continue;
        auto r=footerButton(id);
        bool hot=hover==id || cursor==id;
        if(hot)pill(dc,r,px(7),pressed==id?selected:over);
        int x=r.left+px(18),y=(r.top+r.bottom)/2;
        // Keep all three outlines neutral, even on hover. The background
        // shows which shortcut is active.
        constexpr auto color=RGB(224,224,224);
        if(id==SettingsButton){
            r.left+=px(35);
            label(dc,normal,tr(L"Settings"),r,color);
        }
        Gdiplus::Graphics g(dc);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        g.TranslateTransform(float(x),float(y));
        g.ScaleTransform(dpi/96.f,dpi/96.f);
        Gdiplus::Color tint(GetRValue(color),GetGValue(color),GetBValue(color));
        Gdiplus::Pen pen(tint,1.f);
        if(id==WidgetButton){
            g.DrawRectangle(&pen,-6,-6,5,7);
            g.DrawRectangle(&pen,-6,4,5,2);
            g.DrawRectangle(&pen,2,-6,4,3);
            g.DrawRectangle(&pen,2,0,4,6);
        }else if(id==SaverButton){
            g.DrawRectangle(&pen,-7,-6,14,10);
            g.DrawLine(&pen,0,4,0,7);
            g.DrawLine(&pen,-4,7,4,7);
            Gdiplus::SolidBrush brush(tint);
            Gdiplus::PointF play[]={{-1.5f,-3.8f},{2.8f,-1.f},{-1.5f,1.8f}};
            g.FillPolygon(&brush,play,3);
        }else{
            // Match the monitor's 14-unit span without relying on font metrics.
            const Gdiplus::PointF gear[]={
                {-1,-7},{1,-7},{1.5f,-5},{2.5f,-4.5f},{4,-5.5f},{5.5f,-4},{4.5f,-2.5f},{5,-1.5f},
                {7,-1},{7,1},{5,1.5f},{4.5f,2.5f},{5.5f,4},{4,5.5f},{2.5f,4.5f},{1.5f,5},
                {1,7},{-1,7},{-1.5f,5},{-2.5f,4.5f},{-4,5.5f},{-5.5f,4},{-4.5f,2.5f},{-5,1.5f},
                {-7,1},{-7,-1},{-5,-1.5f},{-4.5f,-2.5f},{-5.5f,-4},{-4,-5.5f},{-2.5f,-4.5f},{-1.5f,-5}
            };
            pen.SetLineJoin(Gdiplus::LineJoinRound);
            g.DrawPolygon(&pen,gear,int(std::size(gear)));
            g.DrawEllipse(&pen,-2.3f,-2.3f,4.6f,4.6f);
        }
    }
    int hint=cursor>=0?cursor:hover;
    if(!openMenu && (hint==WidgetButton || hint==SaverButton)){
        auto title=tr(hint==WidgetButton?L"Widget mode":L"Screensaver");
        auto r=footerButton(hint);
        SIZE size{};SelectObject(dc,normal);
        GetTextExtentPoint32W(dc,title,lstrlenW(title),&size);
        int w=std::min<int>(side-px(18),size.cx+px(20));
        int x=std::max<int>(px(8),(r.left+r.right-w)/2);
        RECT tip{x,r.top-px(35),x+w,r.top-px(6)};
        pill(dc,tip,px(7),RGB(57,56,60));
        label(dc,normal,title,tip,ink,DT_CENTER);
    }
}
// Convert to the displayed bitmap, including interim stretch during resizing.
// The details column never participates in hit testing or wheel zoom.
bool MapWindow::insidePlot(POINT p) const{
    return inInspector(p,map.image.picks.plot) && !inInspector(p,map.image.picks.inspector);
}
bool MapWindow::inInspector(POINT p,const RECT& bounds)const{
    if(readings)return false;
    const auto& image=map.image;
    if(!PtInRect(&area,p) || image.pixels.empty())return false;
    POINT local{MulDiv(p.x-area.left,image.width,area.right-area.left),
                MulDiv(p.y-area.top,image.height,area.bottom-area.top)};
    return PtInRect(&bounds,local);
}
const MapPicks::Mark* MapWindow::pick(POINT p) const{
    if(!insidePlot(p))return nullptr;
    const auto& image=map.image;
    float sx=float(image.width)/(area.right-area.left),sy=float(image.height)/(area.bottom-area.top);
    return image.picks.nearest((p.x-area.left)*sx,(p.y-area.top)*sy,px(10)*std::min(sx,sy));
}
bool MapWindow::closePopup(POINT p){
    for(const auto& [box,story]:map.image.picks.closes)if(inInspector(p,box)){
        auto closed=std::make_shared<std::set<wstring>>();
        if(manual.closed)*closed=*manual.closed;
        closed->insert(story);
        manual.closed=std::move(closed);
        PostMessageW(host,mapEvent,RedrawMap,0);
        return true;
    }
    return false;
}
RECT MapWindow::plotRect()const{
    const auto& image=map.image;
    if(image.pixels.empty())return {};
    const auto& r=image.picks.plot;
    int w=area.right-area.left,h=area.bottom-area.top;
    return {area.left+MulDiv(r.left,w,image.width),area.top+MulDiv(r.top,h,image.height),
            area.left+MulDiv(r.right,w,image.width),area.top+MulDiv(r.bottom,h,image.height)};
}
void MapWindow::moveSlider(int x){
    if(pressed==Age){
        auto index=MulDiv(std::clamp<LONG>(x-ageSlider.left,0,ageSlider.right-ageSlider.left),
                          int(std::size(reportMinutes))-1,ageSlider.right-ageSlider.left);
        if(minutes==reportMinutes[index])return;
        minutes=reportMinutes[index];
        RECT header{side,raised?0:top,width,area.top};
        InvalidateRect(window,&header,FALSE);
        SetTimer(window,2,35,nullptr);
        return;
    }
    double t=std::clamp(double(x-slider.left)/(slider.right-slider.left),0.,1.);
    double raw=10*std::pow(maxDensity/10.,t);
    int step=raw<100?5:10;
    int next=raw>=505?maxDensity:std::max(10,int(std::round(raw/step))*step);
    if(shownDensity()==next)return;
    shownDensity()=next;
    RECT header{side,raised?0:top,width,area.top};
    InvalidateRect(window,&header,FALSE);
    SetTimer(window,2,35,nullptr);
}
void MapWindow::recenter(){
    fly({},ManualMap::homeRadius);
}
// Capture the current sharp center once per gesture. Keep the scale,
// attribution and count in screen space while the geography moves.
void MapWindow::Pan::begin(const SaverImage& image){
    const auto& p=image.picks;
    const auto& plot=p.plot;
    w=plot.right-plot.left;h=plot.bottom-plot.top;
    // The preview bends the picture around a globe. The flat world map is not
    // one, so it stays as it is until the worker has drawn the next view.
    if(w<4 || h<4 || image.pixels.empty() || p.miles>WorldMap::widest)return;
    origin={L"Map",p.lat,p.lon};
    streets=p.streets;contours=p.contours;shore=p.shore;
    milesPerPixel=2*p.miles/h;
    if(!(shown>0))shown=goal=p.miles;
    outer.clear();dirty=true;
    cleanPlot(image,center,legend);
    frame.resize(center.size());
    if(p.vicinity){
        auto& v=*p.vicinity;
        outerW=v.width;outerH=v.height;outer=v.pixels;
        scale=p.miles*outerH/(h*double(v.range));
        p.drawNeighbors(outer,scale);
    }
}
// Reproject the preview continuously, using the same inverse/forward
// azimuthal transforms as the atlas. Only mesh vertices need trigonometry.
// Interpolating source coordinates keeps a pan independent of feed updates.
void MapWindow::Pan::project(){
    constexpr int cell=32,precision=4096;
    struct Point {int x,y;};
    const int nx=(w+cell-1)/cell,ny=(h+cell-1)/cell;
    vector<Point> grid(size_t(nx+1)*(ny+1));
    for(int j=0;j<=ny;j++)for(int i=0;i<=nx;i++){
        const double view=shown>0?2*shown/h:milesPerPixel;
        auto [lat,lon]=coordinatesAtOffset(destination,(i*cell-w/2)*view,(h/2-j*cell)*view);
        double d=distanceMiles(origin.lat,origin.lon,lat,lon)/milesPerPixel;
        double angle=bearingTo(origin,lat,lon)*deg;
        auto fixed=[](double v){return int(std::round(std::clamp(v,-120000.,120000.)*precision));};
        grid[j*(nx+1)+i]={fixed(w*.5+d*std::sin(angle)),fixed(h*.5-d*std::cos(angle))};
    }
    auto sample=[](const uint32_t* src,int width,int x,int y){
        auto p=src+size_t(y>>8)*width+(x>>8);
        if(p[0]==p[1] && p[0]==p[width] && p[0]==p[width+1])return p[0];
        return mixRgb(mixRgb(p[0],p[1],x&255),mixRgb(p[width],p[width+1],x&255),y&255);
    };
    auto render=[&](int j){
        auto nodes=grid.data()+size_t(j)*(nx+1);
        int last=std::min(h-1,(j+1)*cell);
        for(int y=std::max(1,j*cell);y<last;++y){
            auto row=frame.data()+size_t(y)*w;
            auto vertex=[&](int i){
                auto a=nodes[i],b=nodes[i+nx+1];
                int f=y-j*cell;
                return Point{a.x+int(int64_t(b.x-a.x)*f/cell),a.y+int(int64_t(b.y-a.y)*f/cell)};
            };
            auto start=vertex(0);
            for(int i=0;i<nx;i++){
                auto end=vertex(i+1);
                int x=start.x,y0=start.y,dx=(end.x-x)/cell,dy=(end.y-y0)/cell;
                int right=std::min(w-1,(i+1)*cell);
                for(int col=i*cell;col<right;++col,x+=dx,y0+=dy){
                    // Leave the one-pixel frame in screen coordinates.
                    if(x>=precision && y0>=precision && x<(w-2)*precision && y0<(h-2)*precision)
                        row[col]=sample(center.data(),w,x>>4,y0>>4);
                    else if(!outer.empty()){
                        int sx=int(outerW*128+(x-w*(precision/2))*(scale/16));
                        int sy=int(outerH*128+(y0-h*(precision/2))*(scale/16));
                        if(sx<0 || sy<0 || sx>=(outerW-1)*256 || sy>=(outerH-1)*256){row[col]=black?0:0x050f16;continue;}
                        row[col]=sample(outer.data(),outerW,std::clamp(sx,0,(outerW-1)*256-1),
                                                             std::clamp(sy,0,(outerH-1)*256-1));
                        // The center image already has these layers baked in.
                        // Use the same source masks beyond its edge while dragging.
                        double mx=double(x)/precision,my=double(y0)/precision;
                        if(shore.source)row[col]=shore.shoreColor(row[col],shore.sample(mx,my));
                        if(contours.source)row[col]=contours.tint(row[col],contours.sample(mx,my));
                        if(black)row[col]=blackGround(row[col]);
                        if(streets.source)if(auto ink=streets.sample(mx,my))
                            row[col]=streets.streetColor(row[col],ink);
                    }else row[col]=black?0:0x050f16;
                }
                start=end;
            }

        }
    };
    // At desktop sizes a few workers can sample independent rows while
    // the UI thread participates. Never queue more than one pointer frame.
    struct Rows {
        decltype(render)& draw;
        int count;
        std::atomic<int> next{0};
        void run(){
            for(int i=next.fetch_add(1);i<count;i=next.fetch_add(1))draw(i);
        }
    } rows{render,ny};
    auto work=w*h>=500000?CreateThreadpoolWork([](PTP_CALLBACK_INSTANCE,void* data,PTP_WORK){
        static_cast<Rows*>(data)->run();
    },&rows,nullptr):nullptr;
    const int helpers=std::clamp(int(std::thread::hardware_concurrency())-1,1,7);
    if(work)for(int i=0;i<helpers;++i)SubmitThreadpoolWork(work);
    rows.run();
    if(work){
        WaitForThreadpoolWorkCallbacks(work,FALSE);
        CloseThreadpoolWork(work);
    }
    for(auto& pixel:legend)frame[pixel.first]=pixel.second;
    outlinePlot(frame.data(),w,w,h,corner);
    dirty=false;
}
void MapWindow::Pan::present(HDC dc,const RECT& plot){
    int width=plot.right-plot.left,height=plot.bottom-plot.top;
    if(width<1 || height<1 || frame.empty())return;
    if(dirty)project();
    BITMAPINFO info{};
    auto& b=info.bmiHeader;
    b.biSize=sizeof(b);b.biWidth=w;b.biHeight=-h;b.biPlanes=1;b.biBitCount=32;
    if(w==width && h==height)
        SetDIBitsToDevice(dc,plot.left,plot.top,w,h,0,0,0,h,frame.data(),&info,DIB_RGB_COLORS);
    else StretchDIBits(dc,plot.left,plot.top,width,height,0,0,w,h,frame.data(),&info,DIB_RGB_COLORS,SRCCOPY);
}
bool MapWindow::Pan::step(bool animate){
    const auto now=GetTickCount64();
    const double seconds=std::clamp<double>(double(now-tick),1.,100.)*.001;
    tick=now;
    // Cover the same share of what is left in every millisecond, whatever
    // the frame rate, so a burst of scrolling runs into one movement.
    const double left=std::log(goal/shown);
    if(!animate || std::abs(left)<.002)shown=goal;
    else shown*=std::exp(left*(1-std::exp(-seconds/.07)));
    dirty=true;
    return shown!=goal;
}
// The camera's scale changed. Move the picture on screen right away and ask
// the worker for a sharp one at a steady pace, not only once the wheel rests.
void MapWindow::zoomMap(){
    if(map.image.pixels.empty())return;
    if(pan.center.empty()){
        pan.corner=px(8);pan.black=prefs->blackMap;
        pan.shown=0;pan.begin(map.image);
        pan.destination=location.valid()?location:prefs->place;
    }
    if(pan.center.empty()){ // No preview to stretch. Still ask for the picture.
        if(!redrawSoon){redrawSoon=true;SetTimer(window,2,22,nullptr);}
        return;
    }
    pan.goal=manual.miles;
    pan.anchored=false;pan.aim=pan.destination;
    if(!pan.zooming){pan.zooming=true;pan.tick=GetTickCount64();SetTimer(window,ZoomTimer,10,nullptr);}
    if(!redrawSoon){redrawSoon=true;SetTimer(window,2,22,nullptr);}
}
void MapWindow::zoomAt(POINT pt,double steps){
    const auto plot=plotRect();
    const auto& r=map.image.picks.plot;
    const double high=std::max<LONG>(1,plot.bottom-plot.top);
    // The place under the pointer, read from what is on screen now.
    const bool moving=!pan.center.empty() && pan.destination.valid();
    const Place from=moving?pan.destination:location.valid()?location:prefs->place;
    const auto& picks=map.image.picks;
    // Until the worker catches up with a jump, the picture is of somewhere
    // else. Measure from the camera that was asked for, not from the picture.
    const bool stale=!moving && (picks.lat!=from.lat || picks.lon!=from.lon);
    const double radius=moving && pan.shown>0?pan.shown:stale?manual.miles:picks.miles;
    const double limit=ManualMap::limit(r.right-r.left,r.bottom-r.top);
    if(worldView()){
        // Nothing is further out than the world. Scrolling in leaves it, for
        // the place under the pointer on the flat map.
        if(steps<=0 || picks.miles<=WorldMap::widest)return;
        const double miles=2*picks.miles/high;
        const double lon=WorldMap::lon+(pt.x-(plot.left+plot.right)*.5)*miles/(WorldMap::degree*WorldMap::squeeze);
        const double lat=WorldMap::lat+((plot.top+plot.bottom)*.5-pt.y)*miles/WorldMap::degree;
        Place target{L"Map",std::clamp(lat,-80.,80.),std::remainder(lon,360.)};
        fly(target,limit);
        return;
    }
    const double east=(pt.x-(plot.left+plot.right)*.5)*2/high,north=((plot.top+plot.bottom)*.5-pt.y)*2/high;
    const Place anchor=moving && pan.anchored && std::abs(east-pan.anchorEast)<1e-9 && std::abs(north-pan.anchorNorth)<1e-9
        ?pan.anchor:offsetPlace(from,east*radius,north*radius);
    const double before=manual.miles;
    manual.zoom(steps,limit);
    if(manual.miles==before)return;
    zoomMap();
    if(pan.center.empty() || radius<=0)return;
    pan.anchor=anchor;pan.anchorEast=east;pan.anchorNorth=north;pan.anchored=true;
    pan.aim=location=zoomCenter(anchor,east*pan.goal,north*pan.goal);
    pan.destination=zoomCenter(anchor,east*pan.shown,north*pan.shown);
    pan.dirty=true;
    SetTimer(window,1,600,nullptr); // Fetch for the new center once it rests.
}
void MapWindow::tickZoom(){
    if(!pan.zooming || readings || news || glide.active || pan.center.empty()){pan.zooming=false;KillTimer(window,ZoomTimer);return;}
    const bool going=pan.step(prefs->animate);
    if(pan.anchored)pan.destination=going?zoomCenter(pan.anchor,pan.anchorEast*pan.shown,pan.anchorNorth*pan.shown):pan.aim;
    if(!going){
        pan.zooming=false;KillTimer(window,ZoomTimer);
        // The sharp picture may already be here.
        const auto& next=map.image.picks;
        if(!mapPressed && next.lat==pan.aim.lat && next.lon==pan.aim.lon && std::abs(next.miles/pan.goal-1)<.001)pan={};
    }
    auto plot=plotRect();
    InvalidateRect(window,&plot,FALSE);
    UpdateWindow(window);
}
void MapWindow::panTo(POINT pt){
    if(worldView())return; // Everything is already in view.
    if(glide.active){glide={};KillTimer(window,GlideTimer);}
    dragDelta={pt.x-dragStart.x,pt.y-dragStart.y};
    if(!panning && std::abs(dragDelta.x)<px(4) && std::abs(dragDelta.y)<px(4))return;
    auto plot=plotRect();
    if(plot.bottom<=plot.top)return;
    if(!panning){
        if(pan.center.empty()){pan.corner=px(8);pan.black=prefs->blackMap;pan.begin(map.image);}
        if(pan.zooming){pan.shown=pan.goal;pan.zooming=false;KillTimer(window,ZoomTimer);}
        pan.anchored=false;
        panning=true;
    }
    const double miles=2*pan.shown/(plot.bottom-plot.top);
    pan.destination=offsetPlace(location.valid()?location:prefs->place,-dragDelta.x*miles,dragDelta.y*miles);
    pan.dirty=true;
    SetCursor(LoadCursorW(nullptr,IDC_SIZEALL));
    InvalidateRect(window,&plot,FALSE);
}
// The inverse of the map's projection: a distance and a bearing from the
// center, followed over the globe.
bool MapWindow::placeAt(POINT p,Place& out){
    const auto plot=plotRect();
    const auto& picks=map.image.picks;
    if(!PtInRect(&plot,p) || plot.bottom<=plot.top)return false;
    const double miles=2*picks.miles/(plot.bottom-plot.top);
    const double east=(p.x-(plot.left+plot.right)/2.)*miles,north=((plot.top+plot.bottom)/2.-p.y)*miles;
    constexpr double radians=3.14159265358979323846/180,earth=3958.8;
    const double d=std::hypot(east,north)/earth,a=std::atan2(east,north),lat=picks.lat*radians;
    const double to=std::asin(std::sin(lat)*std::cos(d)+std::cos(lat)*std::sin(d)*std::cos(a));
    const double lon=picks.lon*radians+std::atan2(std::sin(a)*std::sin(d)*std::cos(lat),std::cos(d)-std::sin(lat)*std::sin(to));
    out={L"",to/radians,std::remainder(lon/radians,360.)};
    return true;
}
void MapWindow::select(POINT p){
    if(closePopup(p))return;
    if(manual.measuring || manual.drawing || manual.noting){
        Place at;
        if(!placeAt(p,at))return;
        if(manual.measuring){
            if(manual.measure.size()>=(manual.radial?2u:16u))manual.measure.clear();
            manual.reaching=false;
            manual.measure.push_back(at);
        }else if(manual.noting){
            manual.shape={at};
            beginNaming(NewNote,L"",L"Note, then Return");
        }else{
            // Clicking the first corner again closes the shape.
            Place first;
            const auto plot=plotRect();
            const double reach=plot.bottom>plot.top?px(12)*2*map.image.picks.miles/(plot.bottom-plot.top):0;
            if(manual.shape.size()>=3 && distanceMiles(manual.shape[0].lat,manual.shape[0].lon,at.lat,at.lon)<=reach)finishArea();
            else if(manual.shape.size()<60)manual.shape.push_back(at);
        }
        PostMessageW(host,mapEvent,RedrawMap,0);
        return;
    }
    auto mark=pick(p);
    manual.setSelection(mark && !(manual.selected==mark->key)?mark->key:MapKey{});
    PostMessageW(host,mapEvent,RedrawMap,0);
}
void MapWindow::highlight(HDC dc) const{
    auto mark=pick(pointer);
    if(!mark || mark->key==manual.selected || !pan.center.empty() || glide.running)return;
    const auto& image=map.image;
    float sx=float(area.right-area.left)/image.width,sy=float(area.bottom-area.top)/image.height;
    int x=area.left+int(mark->x*sx+.5f),y=area.top+int(mark->y*sy+.5f);
    auto bounds=image.picks.plot;
    int left=area.left+int(bounds.left*sx),right=area.left+int(bounds.right*sx);
    int topEdge=area.top+int(bounds.top*sy),bottom=area.top+int(bounds.bottom*sy);
    int save=SaveDC(dc);
    IntersectClipRect(dc,left,topEdge,right,bottom);
    mark->highlight(dc,float(x),float(y),1.10f*dpi/96,false);
    RestoreDC(dc,save);
}
void MapWindow::paintDay(HDC dc,RECT damage){
    // File and Mode straddle the rail and the live map. Never expose either
    // layer before the translucent menu, its shadow and the highlight are ready.
    RECT shadow=dropdown,overlap{};
    InflateRect(&shadow,px(9),px(9));
    bool menu=openMenu && IntersectRect(&overlap,&damage,&shadow);
    bool chromeDirty=damage.left<area.left || damage.top<area.top ||
                     damage.right>area.right || damage.bottom>area.bottom;
    if(chromeDirty || menu){
        // GDI+ paths need a stable origin across hover and timer repaints.
        // A map-only frame needs a buffer just up to the edge of the popup.
        RECT layer=chromeDirty?damage:overlap;
        if(menu)layer.left=layer.top=0;
        int w=layer.right-layer.left,h=layer.bottom-layer.top;
        if(w<=0||h<=0)return;
        BITMAPINFO info{};
        auto& b=info.bmiHeader;b.biSize=sizeof(b);b.biWidth=w;b.biHeight=-h;b.biPlanes=1;b.biBitCount=32;
        void* bits=nullptr;
        HBITMAP buffer=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&bits,nullptr,0);
        if(buffer){
            HDC memory=CreateCompatibleDC(dc);
            auto old=SelectObject(memory,buffer);
            SetViewportOrgEx(memory,-layer.left,-layer.top,nullptr);
            chrome(memory);
            if(menu){
                paintContent(memory,layer);
                drawMenu(memory);
            }
            GdiFlush();
            // A translucent DWM sidebar on Windows 11, solid charcoal on
            // Windows 10 or when the system material is unavailable.
            auto pixels=static_cast<uint32_t*>(bits);
            for(int y=0;y<h;++y){
                int n=std::clamp<int>((y+layer.top<top?width:side)-layer.left,0,w);
                // GDI text can zero alpha. Keep menu text opaque on acrylic.
                if(menu && y>=dropdown.top && y<dropdown.bottom)n=std::max(n,std::min<int>(w,dropdown.right));
                for(int x=0;x<n;++x){
                    auto& v=pixels[y*w+x];
                    if(glass && !night && (v&0xffffff)==0x1f1b1d)v=0xdb141011;
                    else v|=0xff000000;
                }
            }
            int save=SaveDC(dc);
            if(!menu)ExcludeClipRect(dc,area.left,area.top,area.right,area.bottom);
            RECT copy=chromeDirty?damage:overlap;
            BitBlt(dc,copy.left,copy.top,copy.right-copy.left,copy.bottom-copy.top,
                   memory,copy.left,copy.top,SRCCOPY);
            SelectObject(memory,old);DeleteDC(memory);DeleteObject(buffer);
            if(menu && !chromeDirty && !EqualRect(&copy,&damage)){
                ExcludeClipRect(dc,copy.left,copy.top,copy.right,copy.bottom);
                paintContent(dc,damage);
            }
            RestoreDC(dc,save);
            if(menu)return;
        }
    }
    paintContent(dc,damage);
    if(menu)drawMenu(dc); // Low-memory fallback if the buffer couldn't be allocated.
    else drawAiTip(dc);   // Over whatever was just repainted.
}
void MapWindow::paintContent(HDC dc,RECT damage){
    RECT overlap{};
    if(IntersectRect(&overlap,&damage,&area)){
        if(news)wire->present(dc,area,prefs->animate);
        else if(readings){
            int w=0,h=0;
            if(anyOn() && board && board->dc){
                w=std::min<int>(area.right-area.left,board->width);
                h=std::min<int>(area.bottom-area.top,board->height);
                BitBlt(dc,area.left,area.top,w,h,board->dc,0,0,SRCCOPY);
            }
            fill(dc,{area.left+w,area.top,area.right,area.top+h},canvas);
            fill(dc,{area.left,area.top+h,area.right,area.bottom},canvas);
            if(!anyOn())label(dc,normal,tr(L"No readings selected"),area,muted,DT_CENTER);
        }else if(!map.image.pixels.empty()){
            // Compose the replay bar off screen, then keep the map off its spot.
            RECT bar{};
            const bool replay=manual.replayAt!=0;
            bar=replay?replayBar():satelliteBar();
            if(!IsRectEmpty(&bar)){
                const int w=bar.right-bar.left,h=bar.bottom-bar.top;
                HDC memory=w>0?CreateCompatibleDC(dc):nullptr;
                HBITMAP bits=memory?CreateCompatibleBitmap(dc,w,h):nullptr;
                if(bits){
                    auto old=SelectObject(memory,bits);
                    SetViewportOrgEx(memory,-bar.left,-bar.top,nullptr);
                    map.image.present(memory,area,GetTickCount64());
                    if(replay)drawReplay(memory);
                    else drawSatellite(memory);
                    GdiFlush();
                    BitBlt(dc,bar.left,bar.top,w,h,memory,bar.left,bar.top,SRCCOPY);
                    SelectObject(memory,old);DeleteObject(bits);
                }
                if(memory)DeleteDC(memory);
            }
            const int clip=SaveDC(dc);
            if(!IsRectEmpty(&bar))ExcludeClipRect(dc,bar.left,bar.top,bar.right,bar.bottom);
            const RECT tools=toolBox();
            if(!IsRectEmpty(&tools))ExcludeClipRect(dc,tools.left,tools.top,tools.right,tools.bottom);
            if(!pan.center.empty() || glide.running){
                auto plot=plotRect();
                // Paint the chrome only on full repaints. Pointer motion
                // damages just the plot, which is presented in one blit.
                if(damage.left<plot.left || damage.top<plot.top || damage.right>plot.right || damage.bottom>plot.bottom){
                    int saved=SaveDC(dc);
                    ExcludeClipRect(dc,plot.left,plot.top,plot.right,plot.bottom);
                    map.image.present(dc,area,GetTickCount64());
                    RestoreDC(dc,saved);
                }
                if(glide.running)glide.present(dc,plot);
                else pan.present(dc,plot);
            }else{
                map.image.present(dc,area,GetTickCount64());
                if(!openMenu)highlight(dc);
            }
            RestoreDC(dc,clip);
            drawTools(dc);
        }
        else{
            fill(dc,area,canvas);
            label(dc,normal,tr(L"Updating…"),area,muted,DT_CENTER);
        }
    }
}
RECT MapWindow::toolButton()const{
    if(readings || news || map.image.pixels.empty())return {};
    const auto plot=plotRect();
    const int size=px(36),edge=px(8);
    const int wide=plot.right-plot.left-size-2*edge,high=plot.bottom-plot.top-size-2*edge;
    if(wide<0 || high<0)return {};
    int fx=toolX>=0?toolX:prefs->toolX,fy=toolY>=0?toolY:prefs->toolY;
    int x=plot.left+edge+MulDiv(fx,wide,1000),y=plot.top+edge+MulDiv(fy,high,1000);
    // Not placed yet: just under the event history, or in the corner without it.
    if(!fx && !fy){
        const RECT history=logRect();
        if(!IsRectEmpty(&history))y=std::min<int>(history.bottom+edge,plot.top+edge+high);
    }
    return {x,y,x+size,y+size};
}
int MapWindow::toolRows()const{return prefs->drawings.empty() && prefs->notes.empty()?6:7;}
// The button, or once open the list that grows from it toward the room there is.
RECT MapWindow::toolBox()const{
    RECT box=toolButton();
    if(IsRectEmpty(&box) || !toolsOpen)return box;
    const auto plot=plotRect();
    const int wide=px(116),high=px(36)+toolRows()*px(28)+px(6);
    if(box.left+wide>plot.right)box.left=box.right-wide;else box.right=box.left+wide;
    if(box.top+high>plot.bottom)box.top=box.bottom-high;else box.bottom=box.top+high;
    return box;
}
void MapWindow::openTools(bool open){
    if(open==toolsOpen)return;
    const RECT before=toolBox();
    toolsOpen=open;toolsClicked=false;
    const RECT after=toolBox();
    InvalidateRect(window,&before,FALSE);InvalidateRect(window,&after,FALSE);
}
void MapWindow::dragTools(POINT p){
    if(!toolMoved && std::abs(p.x-toolStart.x)<px(4) && std::abs(p.y-toolStart.y)<px(4))return;
    const auto plot=plotRect();
    const int size=px(36),edge=px(8);
    const int wide=plot.right-plot.left-size-2*edge,high=plot.bottom-plot.top-size-2*edge;
    if(wide<=0 || high<=0)return;
    const RECT before=toolBox();
    toolMoved=true;toolsOpen=false;
    toolX=std::clamp(MulDiv(p.x-toolGrab.x-plot.left-edge,1000,wide),0,1000);
    toolY=std::clamp(MulDiv(p.y-toolGrab.y-plot.top-edge,1000,high),0,1000);
    const RECT after=toolButton();
    InvalidateRect(window,&before,FALSE);InvalidateRect(window,&after,FALSE);
}
void MapWindow::drawTools(HDC dc){
    const RECT box=toolBox(),button=toolButton();
    if(IsRectEmpty(&box))return;
    // The same black box as the map's info panel, or the chosen skin's colours.
    COLORREF back=RGB(0,0,0),edge=RGB(54,54,56),face=ink,under=over,accent=prefs->color;
    if(const Skin* skin=prefs->theme()){
        back=skin->colors[Skin::Dark];face=skin->colors[Skin::Paper];
        accent=skin->colors[Skin::Primary];edge=skin->colors[Skin::Signal];
    }
    auto mix=[](COLORREF a,COLORREF b,int part){
        return RGB((GetRValue(a)*(100-part)+GetRValue(b)*part)/100,(GetGValue(a)*(100-part)+GetGValue(b)*part)/100,(GetBValue(a)*(100-part)+GetBValue(b)*part)/100);
    };
    under=mix(back,face,18);
    fill(dc,box,edge);
    fill(dc,{box.left+1,box.top+1,box.right-1,box.bottom-1},back);
    const bool busy=manual.measuring || manual.drawing || manual.noting;
    // Four small squares: the closed box, and the handle to drag it by.
    const int cx=(button.left+button.right)/2,cy=(button.top+button.bottom)/2,side_=px(7),gap=px(2);
    for(int i=0;i<4;++i){
        const int x=cx+(i%2?gap:-gap-side_),y=cy+(i/2?gap:-gap-side_);
        fill(dc,{x,y,x+side_,y+side_},busy || toolsOpen?accent:face);
    }
    if(!toolsOpen)return;
    const bool finishing=manual.drawing && manual.shape.size()>=3;
    const wchar_t* names[]{L"Measure",L"Circle",finishing?L"Finish area":L"Draw area",L"Add note",L"Satellite",L"Globe wall",L"Clear"};
    const bool on[]{manual.measuring && !manual.radial,manual.measuring && manual.radial,manual.drawing,manual.noting,prefs->satelliteImage,false,false};
    const bool upward=box.top<button.top;
    for(int i=0;i<toolRows();++i){
        const int y=box.top+(upward?px(3):px(36))+i*px(28);
        const RECT row{box.left+px(4),y+px(1),box.right-px(4),y+px(27)};
        if(on[i] || hover==ToolMeasure+i)fill(dc,row,on[i]?mix(back,accent,32):under);
        label(dc,normal,names[i],{row.left+px(8),row.top,row.right,row.bottom},on[i]?accent:face);
    }
}
void MapWindow::showPanels(){
    if(board->whole)InvalidateRect(window,&area,FALSE);
    else for(RECT r:board->damage){OffsetRect(&r,area.left,area.top);IntersectRect(&r,&r,&area);InvalidateRect(window,&r,FALSE);}
    board->whole=false;board->damage.clear();
}
void MapWindow::undoPanels(){
    if(!board || prefs->panelsLocked)return;
    if(auto step=board->undo())useStep(step->on,step->density);
}
#include "map-chips.inc"
#include "map-views.inc"
#include "night-window.inc"
#include "wire-window.inc"
// Move the Readings panels one frame along and show it right away.
void MapWindow::animatePanels(){
    if(!board || !readings || IsIconic(window)){KillTimer(window,PanelTimer);return;}
    bool busy=board->step(prefs->animate);
    showPanels();
    UpdateWindow(window);
    if(!busy && board->animated())SetTimer(window,AccentTimer,30,nullptr);
    if(busy)SetTimer(window,PanelTimer,10,nullptr);
    else{
        KillTimer(window,PanelTimer);
        // Readings that arrived during the gesture were held back.
        if(board->stale && !board->held())PostMessageW(host,mapEvent,RedrawMap,0);
    }
}
void MapWindow::key(UINT k){
    if(k==VK_F11 || (k==VK_ESCAPE && full && !openMenu && !manual.replayAt && !(board && board->held()))){toggleFull();return;}
    if(news && k==VK_ESCAPE && !openMenu && wire->view==Wire::GlobeView){wire->show(Wire::NewsView);act(MapPage);return;}
    if(news && k==VK_ESCAPE && !openMenu){if(wire->clear())drawWire();return;}
    if(!readings && k==VK_ESCAPE && !openMenu && manual.measuring){chipCommand(manual.radial?ToggleCircle:ToggleMeasure);return;}
    if(!readings && !openMenu && manual.drawing && k==VK_RETURN && manual.shape.size()>=3){finishArea();return;}
    if(!readings && !openMenu && (manual.drawing || manual.noting) && k==VK_ESCAPE){
        manual.drawing=manual.noting=false;manual.shape.clear();PostMessageW(host,mapEvent,RedrawMap,0);return;
    }
    if(!readings && k==VK_ESCAPE && !openMenu && !manual.replayAt && manual.spot!=Count && manual.selected.type==Count){spotlight(Count);return;}
    if(manual.replayAt && !openMenu && !readings && (k==VK_ESCAPE || k==VK_SPACE)){
        if(k==VK_ESCAPE)startReplay(false);else playReplay(!replayRunning);
        return;
    }
    if(k==VK_ESCAPE && readings && board && board->held()){
        board->cancel();ReleaseCapture();animatePanels();
        return;
    }
    if(openMenu){
        int n=int(items.size());
        if(k==VK_ESCAPE || k==VK_F10)dismiss();
        else if(k==VK_RETURN || k==VK_SPACE)choose(choice);
        else if((k==VK_LEFT || k==VK_RIGHT) && isMenu(openMenu)){
            const int order[]{FileButton,ModeButton,ViewButton};
            int i=int(std::find(std::begin(order),std::end(order),openMenu)-order);
            popup(order[(i+(k==VK_LEFT?2:1))%3]);
        }
        else if(k==VK_UP || k==VK_DOWN){
            choice=choice<0?(k==VK_UP?n-1:0):(choice+n+(k==VK_UP?-1:1))%n;
            InvalidateRect(window,&dropdown,FALSE);
        }
        return;
    }
    if(GetKeyState(VK_CONTROL)&0x8000){
        if(k=='F' && !readings)startSearch();
        else if(k==VK_HOME && !readings)recenter();
        else if(k=='Z' && readings)undoPanels();
        else if(k=='W')act(Close);
        else if(k=='Q')PostMessageW(host,mapEvent,MapQuit,0);
        else if(k==VK_OEM_COMMA)act(SettingsButton);
        else if(k=='B')act(PanelButton);
        return;
    }
    if(k==VK_ESCAPE){
        cursor=-1;
        if(!readings && (manual.selected.type!=Count || manual.namedPin.valid())){manual.setSelection();PostMessageW(host,mapEvent,RedrawMap,0);}
        else if(!readings && manual.found)clearFound();
        else if(!readings)act(MapPage);
        return;
    }
    if(k==VK_F10){popup(FileButton);return;}
    if(!readings && (k==VK_PRIOR || k==VK_NEXT) && map.image.picks.maxScroll){
        int page=std::max(1,map.image.picks.scrollPage-28);
        scrollReport(manual.scroll+(k==VK_NEXT?page:-page));return;
    }
    if(collapsed)return;
    if(k==VK_RETURN||k==VK_SPACE){
        if(cursor>=RowButton && k==VK_SPACE)act(cursor-RowButton+SwitchButton);
        else act(cursor);
        return;
    }
    if(k!=VK_UP && k!=VK_DOWN && k!=VK_HOME && k!=VK_END && k!=VK_TAB)return;
    vector<int> stops{MapPage,OsintPage,NewsPage,WatchPage};
    if(analysisShown())stops.push_back(AnalysisPage);
    stops.push_back(ReadingsPage);
    if(!news)stops.push_back(AllButton);
    for(auto r:rows)stops.push_back(r.overlay?r.overlay:r.id==Count?GroupButton+r.group:RowButton+r.id);
    int lastReading=int(stops.size())-1;
    for(int id:footerButtons)if(id!=WidgetButton || !prefs->widgetOff)stops.push_back(id);
    int i=int(std::find(stops.begin(),stops.end(),cursor)-stops.begin());
    int count=int(stops.size());
    bool back=k==VK_UP || (k==VK_TAB && (GetKeyState(VK_SHIFT)&0x8000));
    if(k==VK_HOME)i=0;
    else if(k==VK_END)i=lastReading;
    else if(i==count)i=back?count-1:0;
    else i=(i+(back?-1:1)+count)%count;
    cursor=stops[i];
    if(cursor==MapPage || cursor==ReadingsPage || cursor==NewsPage || cursor==OsintPage || cursor==WatchPage || cursor==AnalysisPage)scroll(0);
    for(auto r:rows)if(cursor==(r.overlay?r.overlay:r.id==Count?GroupButton+r.group:RowButton+r.id)){
        if(r.y<offset)scroll(r.y-px(34));
        if(first+r.y-offset+px(31)>last)scroll(first+r.y+px(31)-last);
    }
    RECT sidebar{0,top,side,height};InvalidateRect(window,&sidebar,FALSE);
}

LRESULT CALLBACK MapWindow::procedure(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp){
    auto self=reinterpret_cast<MapWindow*>(GetWindowLongPtrW(hwnd,GWLP_USERDATA));
    if(msg==WM_NCCREATE){
        self=static_cast<MapWindow*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
        self->window=hwnd;
        SetWindowLongPtrW(hwnd,GWLP_USERDATA,LONG_PTR(self));
    }
    if(!self)return DefWindowProcW(hwnd,msg,wp,lp);
    auto result=self->message(msg,wp,lp);
    if(msg==WM_NCDESTROY)self->window=nullptr;
    return result;
}
LRESULT MapWindow::message(UINT msg,WPARAM wp,LPARAM lp){
    POINT pt{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
    switch(msg){
    case WM_CREATE:{
        if(!wire)wire=std::make_shared<Wire>();
        SetTimer(window,WireTimer,1000,nullptr);
        auto instance=GetModuleHandleW(nullptr);
        finder.edit=CreateWindowExW(0,L"EDIT",L"",WS_CHILD|ES_AUTOHSCROLL,0,0,0,0,window,HMENU(301),instance,nullptr);
        finder.list=CreateWindowExW(0,L"STATIC",L"",WS_CHILD|SS_OWNERDRAW|SS_NOTIFY,0,0,0,0,window,HMENU(302),instance,nullptr);
        for(auto child:{finder.edit,finder.list})SetWindowSubclass(child,searchControl,1,DWORD_PTR(this));
        SendMessageW(finder.edit,EM_SETLIMITTEXT,96,0);
        nameBox=CreateWindowExW(0,L"EDIT",L"",WS_CHILD|ES_AUTOHSCROLL,0,0,0,0,window,HMENU(303),instance,nullptr);
        SetWindowSubclass(nameBox,nameControl,2,DWORD_PTR(this));
        SendMessageW(nameBox,EM_SETLIMITTEXT,40,0);
        dpi=GetDpiForWindow(window);fonts();
        BOOL dark=TRUE;DwmSetWindowAttribute(window,20,&dark,sizeof(dark));
        COLORREF border=RGB(61,58,60);
        DwmSetWindowAttribute(window,34,&border,sizeof(border));
        int backdrop=3;
        glass=SUCCEEDED(DwmSetWindowAttribute(window,38,&backdrop,sizeof(backdrop)));
        return 0;
    }
    case WM_CTLCOLOREDIT:
        if(HWND(lp)==finder.edit || HWND(lp)==nameBox){
            auto dc=HDC(wp);
            SetTextColor(dc,shade(text));SetBkColor(dc,shade(fieldColor));SetDCBrushColor(dc,shade(fieldColor));
            return LRESULT(GetStockObject(DC_BRUSH));
        }
        break;
    case WM_COMMAND:
        if(HWND(lp)==finder.edit){
            if(HIWORD(wp)==EN_CHANGE)typeSearch();
            if(HIWORD(wp)==EN_KILLFOCUS)stopSearch();
            return 0;
        }
        if(HWND(lp)==nameBox){
            if(HIWORD(wp)==EN_KILLFOCUS)endNaming(false);
            return 0;
        }
        break;
    case WM_DRAWITEM:
        if(wp==302){
            auto& item=*reinterpret_cast<DRAWITEMSTRUCT*>(lp);
            auto dc=CreateCompatibleDC(item.hDC);
            auto bitmap=CreateCompatibleBitmap(item.hDC,item.rcItem.right,item.rcItem.bottom);
            auto old=SelectObject(dc,bitmap);
            paintMatches(dc,item.rcItem);
            if(night){
                SelectObject(dc,old);
                const int w=item.rcItem.right,h=item.rcItem.bottom;
                BITMAPINFO info{};auto& b=info.bmiHeader;
                b.biSize=sizeof(b);b.biWidth=w;b.biHeight=-h;b.biPlanes=1;b.biBitCount=32;
                vector<uint32_t> bits(size_t(std::max(0,w))*std::max(0,h));
                if(!bits.empty() && GetDIBits(dc,bitmap,0,h,bits.data(),&info,DIB_RGB_COLORS)){
                    night::warm(bits.data(),bits.size(),nightRed);
                    SetDIBits(dc,bitmap,0,h,bits.data(),&info,DIB_RGB_COLORS);
                }
                SelectObject(dc,bitmap);
            }
            BitBlt(item.hDC,0,0,item.rcItem.right,item.rcItem.bottom,dc,0,0,SRCCOPY);
            SelectObject(dc,old);DeleteObject(bitmap);DeleteDC(dc);
            return TRUE;
        }
        break;
    case WM_NCCALCSIZE:return 0;
    case WM_NCACTIVATE:
        // NCCALCSIZE gives us the entire frame. Let Windows track activation
        // without drawing its inactive white sizing border over our pixels.
        return DefWindowProcW(window,msg,wp,-1);
    case WM_NCPAINT:return 0;
    case WM_ACTIVATE:
        if(LOWORD(wp)==WA_INACTIVE){pointer={-1,-1};hover=-1;dismiss();}
        InvalidateRect(window,nullptr,FALSE);
        break;
    case WM_NCHITTEST:{
        if(full)return HTCLIENT;
        ScreenToClient(window,&pt);
        if(!IsZoomed(window)){
            int edge=px(5);
            bool l=pt.x<edge,r=pt.x>=width-edge,t=pt.y<edge,b=pt.y>=height-edge;
            if(t)return l?HTTOPLEFT:r?HTTOPRIGHT:HTTOP;
            if(b)return l?HTBOTTOMLEFT:r?HTBOTTOMRIGHT:HTBOTTOM;
            if(l||r)return l?HTLEFT:HTRIGHT;
        }
        return pt.y<top && hit(pt)<0?HTCAPTION:HTCLIENT;
    }
    case WM_GETMINMAXINFO:{
        auto info=reinterpret_cast<MINMAXINFO*>(lp);
        if(full)return DefWindowProcW(window,msg,wp,lp);
        info->ptMinTrackSize={px(810),px(520)};
        // A borderless popup otherwise maximizes over the shell, even if
        // its client drawing is clipped. Reserve the taskbar on any edge.
        MONITORINFO monitor{};monitor.cbSize=sizeof(monitor);
        if(GetMonitorInfoW(MonitorFromWindow(window,MONITOR_DEFAULTTONEAREST),&monitor)){
            auto& work=monitor.rcWork;
            info->ptMaxPosition={work.left-monitor.rcMonitor.left,work.top-monitor.rcMonitor.top};
            info->ptMaxSize={work.right-work.left,work.bottom-work.top};
            info->ptMinTrackSize.x=std::min(info->ptMinTrackSize.x,info->ptMaxSize.x);
            info->ptMinTrackSize.y=std::min(info->ptMinTrackSize.y,info->ptMaxSize.y);
        }
        return 0;
    }
    case WM_DPICHANGED:{
        dpi=HIWORD(wp);fonts();
        auto r=reinterpret_cast<RECT*>(lp);
        SetWindowPos(window,nullptr,r->left,r->top,r->right-r->left,r->bottom-r->top,SWP_NOZORDER|SWP_NOACTIVATE);
        return 0;
    }
    case WM_EXITSIZEMOVE:PostMessageW(host,mapEvent,SaveWindow,0);return 0;
    case WM_SIZE:
        if(wp==SIZE_MINIMIZED){details.stop(window,manual);KillTimer(window,1);pan={};map.reset();return 0;}
        width=LOWORD(lp);height=HIWORD(lp);
#ifdef __APPLE__
        if(full && !macFullScreen(window))full=false; // Left with the green button.
#endif
        layout();if(news)drawWire();
        InvalidateRect(window,nullptr,FALSE);
        SetTimer(window,1,90,nullptr);
        return 0;
    case WM_TIMER:
        if(wp==findTimer){checkSearch();return 0;}
        if(wp==expireIndex){
            if(!finder.active){
                finder.atlas.reset();finder.shipCache.clear();
                finder.cities.clear();finder.cachedCity.clear();
                if(finished(finder.cityWork))finder.cityWork={};
                if(finished(finder.building))finder.building={};
            }
            KillTimer(window,expireIndex);return 0;
        }
        if((wp==5 || wp==6) && !fetching.any() && !collapsed && !IsIconic(window)){
            RECT list{0,first,side,last};InvalidateRect(window,&list,FALSE);
        }
        if(wp==6){
            if(!details.contours || readings || IsIconic(window)){KillTimer(window,6);return 0;}
            if(details.contours->ready() && GetTickCount64()>=details.contours->start)PostMessageW(host,mapEvent,RedrawMap,0);
            return 0;
        }
        if(wp==5){
            if(!details.streets || readings || IsIconic(window)){KillTimer(window,5);return 0;}
            if(details.streets->changed(manual.streets))PostMessageW(host,mapEvent,RedrawMap,0);
            return 0;
        }
        if(wp==PanelTimer){animatePanels();return 0;}
        if(wp==AiTimer){tickAi();return 0;}
        if(wp==BrandTimer){tickBrand();return 0;}
        if(wp==AccentTimer){
            if(!readings || !board || IsIconic(window) || !board->animated()){KillTimer(window,AccentTimer);return 0;}
            board->tickAccents();showPanels();
            return 0;
        }
        if(wp==CityTimer){checkCity();return 0;}
        if(wp==GlideTimer){tickGlide();return 0;}
        if(wp==ZoomTimer){tickZoom();return 0;}
        if(wp==WireTimer){tickWire();return 0;}
        if(wp==ExplainTimer){tickExplain();return 0;}
        if(wp==ClockTimer){tickClock();return 0;}
        if(wp==StripTimer){tickStrips();return 0;}
        if(wp==ReplayTimer){tickReplay();return 0;}
        if(wp==4){
            if(readings && board && !board->gesture() && !IsIconic(window) && board->scrollTitles(GetTickCount64()))
                showPanels();
            return 0;
        }
        if(wp==3){
            if(!collapsed && !IsIconic(window)){
                // GDI+ arcs draw in the backing bitmap's coordinates. Keep
                // its origin at (0,0) even without a full map repaint.
                RECT railArea{0,0,side,last};InvalidateRect(window,&railArea,FALSE);
            }
            return 0;
        }
        if(wp==2){redrawSoon=false;KillTimer(window,2);PostMessageW(host,mapEvent,RedrawMap,0);return 0;}
        if(wp==1){KillTimer(window,1);PostMessageW(host,mapEvent,RefreshMap,0);}
        return 0;
    case WM_SYSKEYDOWN:
        if(wp=='F'||wp=='M'){popup(wp=='M'?ModeButton:FileButton);return 0;}
        break;
    case WM_KEYDOWN:key(UINT(wp));return 0;
    case WM_MOUSEWHEEL:
        if(openMenu || sliding || mapPressed)return 0;
        if(finder.active){stopSearch();return 0;}
        ScreenToClient(window,&pt);
        if(news && PtInRect(&area,pt)){
            wire->point({pt.x-area.left,pt.y-area.top});
            const bool shift=GetKeyState(VK_SHIFT)<0; // Shift turns a plain wheel sideways.
            if(wire->wheel(shift?-GET_WHEEL_DELTA_WPARAM(wp):GET_WHEEL_DELTA_WPARAM(wp),shift))drawSoon();
            return 0;
        }
        if(readings && board && PtInRect(&area,pt)){
            if(board->wheel(GET_WHEEL_DELTA_WPARAM(wp)))animatePanels();
            return 0;
        }
        if(inInspector(pt,map.image.picks.inspector)){
            int current=std::min(manual.scroll,map.image.picks.maxScroll);
            scrollReport(current-MulDiv(GET_WHEEL_DELTA_WPARAM(wp),69,WHEEL_DELTA));
            return 0;
        }
        if(insidePlot(pt)){
            const auto& r=map.image.picks.plot;
            const int turn=GET_WHEEL_DELTA_WPARAM(wp);
            const double most=ManualMap::limit(r.right-r.left,r.bottom-r.top);
            if(worldView() || (turn<0 && manual.miles>=most*.98)){
                if(turn<0 && !worldView())openView(ViewWorld);
                else if(turn>0){
                    // Back to a closer view of whatever is under the pointer.
                    auto plot=plotRect();
                    const double step=2*manual.miles/std::max<LONG>(1,plot.bottom-plot.top);
                    double lon=WorldMap::lon+(pt.x-(plot.left+plot.right)*.5)*step/(WorldMap::degree*WorldMap::squeeze);
                    double lat=WorldMap::lat-(pt.y-(plot.top+plot.bottom)*.5)*step/WorldMap::degree;
                    // Arrive with that place still under the pointer.
                    const double miles=std::min(1500.,most*.8),high=std::max<LONG>(1,plot.bottom-plot.top);
                    fly(zoomCenter({L"Map",std::clamp(lat,-75.,75.),std::remainder(lon,360.)},
                            (pt.x-(plot.left+plot.right)*.5)*2*miles/high,((plot.top+plot.bottom)*.5-pt.y)*2*miles/high),miles);
                }
                return 0;
            }
            if(glide.active){glide={};KillTimer(window,GlideTimer);}
            zoomAt(pt,GET_WHEEL_DELTA_WPARAM(wp)/double(WHEEL_DELTA));
            RECT header{side,top,width,top+px(50)};
            InvalidateRect(window,&header,FALSE);
        }else if(!collapsed && pt.x<side){
            wheel+=GET_WHEEL_DELTA_WPARAM(wp)*px(93);
            scroll(offset-wheel/WHEEL_DELTA);wheel%=WHEEL_DELTA;
        }
        return 0;
    case WM_MOUSEHWHEEL:
        if(news && wire && wire->wheel(GET_WHEEL_DELTA_WPARAM(wp),true))drawSoon();
        return 0;
    case WM_MOUSEMOVE:{
        if(toolDrag){dragTools({short(LOWORD(lp)),short(HIWORD(lp))});return 0;}
        if(readings && board && board->held()){
            pointer=pt;
            if(board->drag({pt.x-area.left,pt.y-area.top})){
                SetCursor(LoadCursorW(nullptr,PanelBoard::cursor(board->part,true)));
                // A fast mouse can starve timers, so frames are also paced here.
                if(board->elapsed()>=8)animatePanels();
                else SetTimer(window,PanelTimer,10,nullptr);
            }
            return 0;
        }
        if(sizing){resizeParts(pt);return 0;}
        if(pressed==ReportThumb){dragReport(pt.y);return 0;}
        if(mapPressed){panTo(pt);return 0;}
        if(sliding){moveSlider(pt.x);return 0;}
        if(scrubbing){scrubReplay(pt.x);return 0;}
        if(dragging){
            int span=last-first-(thumb.bottom-thumb.top);
            if(span>0)scroll(MulDiv(pt.y-first-grab,limit,span));
            return 0;
        }
        TRACKMOUSEEVENT track{sizeof(track),TME_LEAVE,window,0};TrackMouseEvent(&track);
        int id=hit(pt);
        if(manual.measuring && manual.radial && manual.measure.size()==1 && id<0){
            static ULONGLONG drawn=0;
            Place at;
            if(GetTickCount64()-drawn>=50 && placeAt(pt,at)){
                drawn=GetTickCount64();manual.reach=at;manual.reaching=true;
                PostMessageW(host,mapEvent,RedrawMap,0);
            }
        }
        openTools((id>=ToolMeasure && id<=ToolBack) && !mapPressed);
        if(auto box=toolBox();toolsOpen){
            static int lit=-1;
            const int now=id>=ToolMeasure && id<=ToolClear?id:-1;
            if(now!=lit){lit=now;InvalidateRect(window,&box,FALSE);}
        }
        if(openMenu){
            if(isMenu(id) && isMenu(openMenu) && openMenu!=id)popup(id);
            int next=id>=MenuItem?id-MenuItem:-1;
            if(choice!=next){choice=next;InvalidateRect(window,&dropdown,FALSE);}
            return 0;
        }
        auto before=pick(pointer);
        bool nearClock=!collapsed && pt.y>=first && pt.y<last && std::abs(pt.x-(side-px(65)))<=px(10);
        if(!readings && (nearClock || clockHover)){
            RECT list{0,0,side,last};InvalidateRect(window,&list,FALSE);
        }
        clockHover=nearClock;
        pointer=pt;
        auto after=pick(pointer);
        if(before!=after)InvalidateRect(window,&area,FALSE);
        if(after || id>=ReportLinkItem || id==ReportThumb || id==Density || id==Age ||
           id==ReturnHome || isChip(id) || (id>=WidgetButton && id<=SettingsButton))SetCursor(LoadCursorW(nullptr,IDC_HAND));
        if(id==RailEdge || id==InfoEdge || id==LogEdge)SetCursor(LoadCursorW(nullptr,IDC_SIZEWE));
        else if(id==LogCorner)SetCursor(LoadCursorW(nullptr,IDC_SIZENWSE));
        else if(id==InfoBottom || id==LogBottom)SetCursor(LoadCursorW(nullptr,IDC_SIZENS));
        else if(id==InfoCorner)SetCursor(LoadCursorW(nullptr,IDC_SIZENESW));
        if(hover!=id || cursor!=-1){
            if(id==Density || hover==Density || id==Age || hover==Age || id==ReturnHome || hover==ReturnHome){
                RECT controls{side,raised?0:top,width,area.top};InvalidateRect(window,&controls,FALSE);
            }
            bool caption=pt.y<top||hover<=Close||hover==ViewButton||isChip(hover);
            if(hover==ChipAI || id==ChipAI)InvalidateRect(window,nullptr,FALSE);
            hover=id;cursor=-1;
            RECT r{0,0,side,height};InvalidateRect(window,&r,FALSE);
            if(caption){RECT bar{0,0,width,top};InvalidateRect(window,&bar,FALSE);}
        }
        if(news && wire->holding()){
            // A still globe needs a draw, and so does another moment on a chart.
            const bool chart=wire->reading_chart();
            if(wire->drag({pt.x-area.left,pt.y-area.top}) && (chart || !prefs->animate))drawSoon();
            SetCursor(LoadCursorW(nullptr,chart?IDC_HAND:IDC_SIZEALL));
            return 0;
        }
        if(news){
            const bool inside=PtInRect(&area,pt);
            if(wire->point(inside?POINT{pt.x-area.left,pt.y-area.top}:POINT{-1,-1}))drawSoon();
            if(inside && wire->hot())SetCursor(LoadCursorW(nullptr,IDC_HAND));
        }
        if(readings && board){
            POINT local{pt.x-area.left,pt.y-area.top};
            bool inside=PtInRect(&area,pt);
            if(board->point(inside?local:POINT{-1,-1}))InvalidateRect(window,&area,FALSE);
            if(auto shape=inside?PanelBoard::cursor(board->part,false):nullptr)SetCursor(LoadCursorW(nullptr,shape));
        }
        return 0;
    }
    case WM_MOUSELEAVE:
        if(!toolDrag)openTools(false);
        clockHover=false;pointer={-1,-1};hover=-1;if(readings && board && !board->held())board->point({-1,-1});
        if(news && wire->point({-1,-1}))drawSoon();
        InvalidateRect(window,nullptr,FALSE);return 0;
    case WM_RBUTTONDOWN:{
        stopSearch();
        if(openMenu==ChipPlaces)if(int i=hit(pt)-MenuItem;i>=0 && i<int(prefs->places.size())){menuChip=i;popup(ChipMenu);return 0;}
        if(openMenu){dismiss();return 0;}
        int id=hit(pt);
        if(((id>GroupButton && id<GroupButton+ModeCount) || (id>=ChipFirst && id<=ChipLast)) && GetCapture()!=window){
            rightPressed=id;
            SetCapture(window);
        }
        return 0;
    }
    case WM_RBUTTONUP:{
        int id=rightPressed;
        if(id<0 && readings && board && !openMenu && PtInRect(&area,pt)){
            auto tile=board->at({pt.x-area.left,pt.y-area.top});
            if(tile && !prefs->panelsLocked){panelKey=tile->slot.key;menuAt=pt;popup(PanelMenu);}
        }
        if(id>=0){
            ReleaseCapture();
            if(id==hit(pt)){
                if(isChip(id)){menuChip=id-ChipFirst;popup(ChipMenu);}
                else PostMessageW(host,mapEvent,ToggleGroup,id-GroupButton);
            }
        }
        return 0;
    }
    case WM_LBUTTONDOWN:
        if(rightPressed>=0)return 0;
        if(!readings && !openMenu && PtInRect(&finder.box,pt)){
            if(finder.active && pt.x>=finder.box.right-px(26))SetWindowTextW(finder.edit,L"");
            else if(!finder.active && manual.found && pt.x>=finder.box.right-px(26))clearFound();
            else if(!finder.active && manual.found && pt.x>finder.box.left+px(30))showFound();
            else startSearch();
            return 0;
        }
        if(finder.active){
            stopSearch();
            if(insidePlot(pt))return 0;
        }
        if(auto button=toolButton();!openMenu && PtInRect(&button,pt)){
            toolDrag=true;toolMoved=false;toolStart=pt;toolGrab={pt.x-button.left,pt.y-button.top};
            SetCapture(window);return 0;
        }
        wirePressed=news && !openMenu && PtInRect(&area,pt);
        if(wirePressed){
            if(naming!=NotNaming)endNaming(false);
            pressed=-1;
            // A press on the globe, away from its buttons, takes hold of it.
            const POINT local{pt.x-area.left,pt.y-area.top};
            if((wire->onChart(local) || !wire->hot()) && wire->grab(local))SetCapture(window);
            return 0;
        }
        pressed=hit(pt);
        pressedLink=linkTarget(pressed,pt);
        if(naming!=NotNaming)endNaming(false);
        if(openMenu && pressed<MenuItem && !isMenu(pressed) && pressed!=ChipAdd){
            pressed=-1;dismiss();return 0;
        }
        if(pressed<0 && insidePlot(pt)){
            mapPressed=true;dragStart=pt;dragDelta={};SetCapture(window);return 0;
        }
        if(pressed==RailEdge || (pressed>=InfoEdge && pressed<=LogCorner)){
            const bool history=pressed>=LogEdge && pressed<=LogCorner;
            const auto box=history?logRect():infoRect();
            sizing=pressed;sizeGrab={pt.x-(sizing==RailEdge?side:history?box.right:box.left),pt.y-box.bottom};
            SetCapture(window);return 0;
        }
        if(pressed==Density || pressed==Age){
            sliding=true;SetCapture(window);moveSlider(pt.x);return 0;
        }
        if(pressed==ReplayTrack){scrubbing=true;playReplay(false);SetCapture(window);scrubReplay(pt.x);return 0;}
        if(readings && board && !openMenu && PtInRect(&area,pt))if(int key=board->toggleAt({pt.x-area.left,pt.y-area.top});key>=0){
            panelKey=key;chipCommand(PanelCompact);return 0;
        }
        if(readings && board && PtInRect(&area,pt) && board->press({pt.x-area.left,pt.y-area.top}))SetCapture(window);
        if(pressed>=0 && GetCapture()!=window)SetCapture(window);
        if(pressed==ReportThumb){
            const auto& image=map.image;
            const auto& grip=image.picks.scrollThumb;
            int y=MulDiv(pt.y-area.top,image.height,area.bottom-area.top);
            grab=inInspector(pt,grip)?y-grip.top:(grip.bottom-grip.top)/2;
            dragReport(pt.y);
        }
        if(pressed==ScrollThumb){
            dragging=true;grab=PtInRect(&thumb,pt)?pt.y-thumb.top:(thumb.bottom-thumb.top)/2;
            SendMessageW(window,WM_MOUSEMOVE,0,lp);
        }
        return 0;
    case WM_LBUTTONUP:{
        if(std::exchange(toolDrag,false)){
            ReleaseCapture();
            if(!toolMoved){
                const bool close=toolsOpen && toolsClicked;
                openTools(!close);toolsClicked=!close;
            }
            else edit([x=toolX,y=toolY](Config& c){c.toolX=x;c.toolY=y;},true);
            return 0;
        }
        if(std::exchange(wirePressed,false)){
            if(wire->holding()){
                const bool tap=wire->letGo();ReleaseCapture();
                if(!tap)return 0;
            }
            if(!news || !PtInRect(&area,pt))return 0;
            wstring address;
            const bool redraw=wire->press({pt.x-area.left,pt.y-area.top},address);
            if(!wire->menu.empty())wireMenu();
            if(wire->change){edit(std::move(wire->change),true);wire->change=nullptr;}
            if(redraw)drawWire();
            const int asked=std::exchange(wire->ask,int(Wire::Nothing));
            if(asked==Wire::DrawArea)startDrawing(true);
            if(asked==Wire::CloseGlobe)act(MapPage);
            if(asked==Wire::AddSearchPlace)beginNaming(NewTrend,{},L"Country or US state, then press Enter");
            if(asked==Wire::AskQuestion)beginNaming(NewQuestion,{},L"Ask about the dashboard, then Enter");
            if(asked==Wire::AskWatch)beginNaming(NewWatch,{},L"e.g. tankers near Taiwan, then Enter");
            if(asked==Wire::AskList)beginNaming(NewList,{},L"X list or RSS link, then Enter");
            if(asked==Wire::AskSettings)PostMessageW(host,mapEvent,MapAiSettings,0);
            if(asked==Wire::AskSources)PostMessageW(host,mapEvent,MapSourceSettings,0);
            if(asked==Wire::AskWords)beginNaming(NewWords,prefs->alertWords,L"Words, comma separated, then Enter");
            if(!address.empty())openReport(window,address);
            return 0;
        }
        if(sizing){resizeParts(pt);finishSizing();pressed=-1;ReleaseCapture();return 0;}
        if(sliding){
            bool age=pressed==Age;
            moveSlider(pt.x);sliding=false;ReleaseCapture();
            KillTimer(window,2);
            PostMessageW(host,mapEvent,age?ChangeAge:ChangeDensity,age?minutes:shownDensity());
            InvalidateRect(window,nullptr,FALSE);
            return 0;
        }
        if(scrubbing){scrubReplay(pt.x);scrubbing=false;pressed=-1;ReleaseCapture();return 0;}
        if(mapPressed){
            panTo(pt);
            bool moved=panning;
            mapPressed=panning=false;
            if(moved)map.take(); // The worker held its last frame for the drag.
            ReleaseCapture();
            if(!moved){select(pt);return 0;}
            if(pan.destination.valid()){
                // Commit exactly the preview center. Keep that preview until
                // its sharp replacement arrives, skipping older worker frames.
                location=pan.aim=pan.destination;
                pointer={-1,-1};
                PostMessageW(host,mapEvent,RefreshMap,0);
            }
            InvalidateRect(window,nullptr,FALSE);
            return 0;
        }
        if(readings && board && board->held()){
            board->drag({pt.x-area.left,pt.y-area.top});
            if(board->drop()){
                pressed=-1;ReleaseCapture();
                board->stale=true;
                animatePanels();
                return 0;
            }
        }
        if(pressed==ReportThumb)dragReport(pt.y);
        int id=pressed;ReleaseCapture();
        // A timed rotation between press and release must never open a
        // different article. Compare the displayed URL, not just the slot.
        if(id>=0 && id==hit(pt) && linkTarget(id,pt)==pressedLink)act(id);
        return 0;
    }
    case WM_CAPTURECHANGED:
        toolDrag=false;
        if(wire && wire->holding()){wire->letGo();wirePressed=false;}
        if(sliding || mapPressed){
            if(sliding){density=prefs->windowDensity;if(prefs->panelDensity)panelDensity=prefs->panelDensity;minutes=prefs->windowMinutes;PostMessageW(host,mapEvent,RedrawMap,0);}
            if(mapPressed)pan={};
            mapPressed=panning=sliding=false;
            InvalidateRect(window,nullptr,FALSE);
        }
        finishSizing();
        if(board && board->held() && board->drop()){board->stale=true;animatePanels();}
        pressed=rightPressed=-1;dragging=scrubbing=false;return 0;
    case WM_NCLBUTTONDOWN:stopSearch();dismiss();break;
    case widgetMapReady:
        if(readings)return 0;
        if(!wp){details.stop(window,manual);pan={};map.reset();}
        else if(panning)return 0; // The drag has its own picture. Let the worker rest until it ends.
        else if(map.take()){
            glideFrame();
            const auto& next=map.image.picks;
            const bool there=pan.destination.valid() && next.lat==pan.aim.lat && next.lon==pan.aim.lon;
            if(!mapPressed && pan.destination.valid() && (pan.anchored || there)){
                // Any frame at this place is sharper than the stretched one.
                // The last one takes over when the zoom has come to rest.
                const double target=pan.zooming?pan.goal:manual.miles;
                if(!pan.zooming && there && std::abs(next.miles/target-1)<.001)pan={};
                else if(std::abs(std::log(next.miles/pan.shown))<std::abs(std::log(pan.drawn()/pan.shown))){
                    const auto keep=pan.shown;
                    pan.center.clear();pan.begin(map.image);pan.shown=keep;
                }
            }
            const auto& r=next.plot;
            auto limit=ManualMap::limit(r.right-r.left,r.bottom-r.top);
            if(!worldView() && manual.miles>limit){
                manual.miles=limit;
                InvalidateRect(window,nullptr,FALSE);
            }else{
                mapFrame=!glide.running && !GetUpdateRect(window,nullptr,FALSE);
                if(!glide.running)InvalidateRect(window,&area,FALSE);
            }
        }
        return 0;
    case openPlaceMessage:if(!readings)openPlace(size_t(wp));return 0;
    case WM_ERASEBKGND:return 1;
    case WM_PRINTCLIENT:paint(HDC(wp),{0,0,width,height});return 0;
    case WM_PAINT:{
        HRGN spots=night?CreateRectRgn(0,0,0,0):nullptr;
        if(spots && GetUpdateRgn(window,spots,FALSE)<=NULLREGION){DeleteObject(spots);spots=nullptr;}
        PAINTSTRUCT ps{};auto dc=BeginPaint(window,&ps);
        updated=spots;
        paint(dc,ps.rcPaint);EndPaint(window,&ps);
        updated=nullptr;if(spots)DeleteObject(spots);
        return 0;
    }
    case WM_CLOSE:act(Close);return 0;
    case WM_DESTROY:
        stopSearch();finder.atlas.reset();
        naming=NotNaming;nameBox=nullptr;chips.clear();
        finder.edit=finder.list=nullptr;
        dismiss();
        for(auto f:{normal,bold,icons})if(f)DeleteObject(f);
        normal=bold=icons=nullptr;
        releaseNight();full=false;
        return 0;
    }
    return DefWindowProcW(window,msg,wp,lp);
}
}
