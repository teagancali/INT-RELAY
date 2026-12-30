// The first start: pick a home base, then a one-page tour. Included by
// settings.cpp. File > Quick tour opens the tour alone.
void settleHome(Config& c,const Place& home){
    c.place=home;
    c.places={{home,60}};
    const auto& r=home.region;
    c.fahrenheit=r.size()>=4 && r.compare(r.size()-4,4,L", US")==0;
    c.feeds.insert(c.feeds.begin(),cityFeed(home));
    // Begin with the full Dashboard, on a window large enough for it.
    for(int i=0;i<ReadingEnd;++i)if(i!=Count && i!=EndMetric && !mapOnly(Metric(i)))
        c.setReading(Metric(i),std::find(std::begin(starter::readings),std::end(starter::readings),i)!=std::end(starter::readings));
    c.panelLayout=starter::name;c.panelDensity=starter::density;
    c.windowMaximized=true;
#ifdef __APPLE__
    c.worldStrip=true;
#endif
}
namespace {
constexpr wchar_t welcomeClass[]=L"norad-custom.Welcome";
#ifdef __APPLE__
#define FULL_KEYS L"\u2303\u2318F"
#define THIS_COMPUTER L"Mac"
#else
#define FULL_KEYS L"F11"
#define THIS_COMPUTER L"PC"
#endif
// The tour, a page for each part of the app. Up to five entries of two lines.
struct GuidePage {const wchar_t* title;const wchar_t* lines[5][2];};
constexpr GuidePage guide[]{
    {L"The Map",{
        {L"Local, National and World",L"Three views at the top of the map. The arrow on Local keeps your saved places, so you can jump between cities."},
        {L"Click anything",L"Planes, ships, satellites, quakes, fires, launches and headlines open a report. Search finds places and things by name."},
        {L"Choose what shows",L"The menu on the left switches each layer on or off, and All off clears them. Drag its edge to make it wider or narrower."},
        {L"Boxes you can resize",L"Drag an edge or corner of the info box or the event history. The View menu hides them, and has more map styles."},
        {L"Military and replay",L"Military only, under Traffic, hides every other plane. Replay plays back the last hour the app has recorded."}}},
    {L"The Dashboard",{
        {L"Arrange it your way",L"Drag a panel to move it, and drag its edge to resize it. Panels snap together. The File menu can undo a change."},
        {L"Compact or expanded",L"The button at a panel's top right hides or shows its side numbers. The View menu does it for all of them."},
        {L"Density",L"The slider at the top shows panels larger or smaller. Slide it back and your own arrangement returns."},
        {L"Save layouts and lock them",L"+ at the top saves the arrangement under a name. Lock keeps every panel where you put it."},
        {L"Clocks along the top",L"The View menu has a strip with the date, uptime and local time, and another with the time around the world."}}},
    {L"The Newswire",{
        {L"One stream of headlines",L"More than 50 news feeds, newest first. Click a feed on the left to switch it off, or pick a topic at the top."},
        {L"Top stories and risk watch",L"What the most outlets are carrying, and which regions are filling the headlines."},
        {L"Prediction odds",L"What people are betting on conflict, politics and the economy, with seven-day charts. These are bets, not facts."},
        {L"At a glance",L"Market prices, military aircraft, shipping chokepoints, the economic calendar and official notices."},
        {L"News from home",L"Local news follows your home base in any country. Settings can add your own feeds."}}},
    {L"When you step away",{
        {L"Screen saver",L"The second button at the bottom left. It shows your Dashboard with world clocks, or a full map or the classic wall."},
        {L"Desktop widget",L"The first button at the bottom left. It keeps the readings you choose on the desktop, out of the way."},
        {L"Night mode",L"Night, at the top, dims everything. It can start by itself at sunset, or turn the screen red."},
        {L"Full view",FULL_KEYS L" fills the screen with the map, the Dashboard or the Newswire. Press it again to come back."}}},
    {L"Make it yours",{
        {L"Settings",L"The third button at the bottom left. Pick your readings, news feeds, units, language and home base."},
        {L"Skins and colors",L"Settings has eight skins for the widget and classic screens, and you can make your own."},
        {L"Updates",L"INTMON looks for a new version when it opens. Settings installs it and keeps your layouts."},
        {L"Private by design",L"No account. Your choices are saved on this " THIS_COMPUTER L", and data services only receive what they need for nearby results."},
        {L"See this again",L"Quick tour is in the File menu at the top of the window."}}}};
constexpr int pages=int(std::size(guide));
// Without the widget button the others at the bottom left move up a place.
const wchar_t* guideText(const wchar_t* line,bool widgetOff){
    constexpr const wchar_t* moved[][2]{
        {guide[3].lines[0][1],L"The first button at the bottom left. It shows your Dashboard with world clocks, or a full map or the classic wall."},
        {guide[3].lines[1][1],L"Widget mode in Settings turns it on. It keeps the readings you choose on the desktop, out of the way."},
        {guide[4].lines[0][1],L"The second button at the bottom left. Pick your readings, news feeds, units, language and home base."}};
    if(widgetOff)for(const auto& m:moved)if(m[0]==line)return m[1];
    return line;
}
struct Welcome {
    enum {Query=10,Find,Cities,Next,Back};
    HWND window=nullptr;
    Config* cfg=nullptr;
    int dpi=96;
    bool tour=false,first=true,done=false,open=false;
    int page=0;
    HFONT ui=nullptr,bold=nullptr,large=nullptr;
    HBRUSH back=nullptr,field=nullptr;
    vector<Place> found;
    std::future<Report> search;
    wstring note,asked;
    bool wide=false,again=false;
    int px(int v)const{return MulDiv(v,dpi,96);}
    HWND item(int id)const{return GetDlgItem(window,id);}
    void say(wstring s){note=std::move(s);InvalidateRect(window,nullptr,FALSE);}
    void show(){
        for(int id:{Query,Find,Cities})ShowWindow(item(id),tour?SW_HIDE:SW_SHOW);
        ShowWindow(item(Back),tour && (first || page)?SW_SHOW:SW_HIDE);
        ShowWindow(item(Next),SW_SHOW);
        SetWindowTextW(item(Next),!tour || page+1<pages?L"Next":first?L"Start":L"Done");
        EnableWindow(item(Next),tour || picked()>=0);
        SetFocus(item(tour?Next:Query));
        InvalidateRect(window,nullptr,TRUE);
    }
    int picked()const{
        int i=int(SendMessageW(item(Cities),LB_GETCURSEL,0,0));
        return i>=0 && i<int(found.size())?i:-1;
    }
    static bool postal(const wstring& s){return std::any_of(s.begin(),s.end(),[](wchar_t ch){return ch>=L'0' && ch<=L'9';});}
    wstring typed()const{wchar_t text[101]{};GetWindowTextW(item(Query),text,101);return text;}
    // Suggestions follow the typing. The button and Enter ask for everything.
    void look(bool worldwide){
        KillTimer(window,2);
        if(search.valid()){again|=worldwide;return;}
        wchar_t text[101]{};GetWindowTextW(item(Query),text,101);
        if(!wcspbrk(text,L"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789") && *text<128){
            if(worldwide)say(L"Type a city or postal code first.");
            else{found.clear();list();say(L"");}
            return;
        }
        if(!worldwide && wcslen(text)<2 && *text<128)return;
        asked=text;wide=worldwide;
        search=std::async(std::launch::async,searchPlaces,asked,cfg->language,worldwide);
        SetTimer(window,1,100,nullptr);
        say(L"Searching…");
    }
    void list(){
        SendMessageW(item(Cities),LB_RESETCONTENT,0,0);
        for(auto& p:found)SendMessageW(item(Cities),LB_ADDSTRING,0,LPARAM((p.name+p.region).c_str()));
        if(!found.empty())SendMessageW(item(Cities),LB_SETCURSEL,0,0);
        EnableWindow(item(Next),!found.empty());
    }
    void results(){
        if(!search.valid() || search.wait_for(std::chrono::seconds(0))!=std::future_status::ready)return;
        KillTimer(window,1);
        Report reply;try{reply=search.get();}catch(...){reply.error=L"Search failed. Check your internet connection.";}
        if(tour)return;
        const bool more=again;again=false;
        if(typed()!=asked || (more && !wide)){look(more);return;}
        found=std::move(reply.matches);list();
        // Typing goes on in the box. Nothing here takes the cursor away.
        if(!wide && postal(asked))say(found.empty()?L"Press Search to look this code up worldwide.":L"Not here? Press Search for every country.");
        else if(!found.empty() && postal(asked))say(L"Choose yours, then Next. Too many? Add the country to the code.");
        else if(found.empty())say(wide?reply.error:L"Nothing yet. Keep typing, or press Search to look further.");
        else say(L"Choose your city in the list, then Next.");
    }
    void next(){
        if(tour){
            if(page+1<pages){++page;show();return;}
            done=true;DestroyWindow(window);return;
        }
        if(picked()<0)return;
        tour=true;page=0;show();
    }
    void previous(){
        if(page)--page;
        else if(first)tour=false;
        show();
    }
    void build(){
        LOGFONTW font{};font.lfHeight=-px(14);font.lfWeight=FW_NORMAL;font.lfQuality=CLEARTYPE_QUALITY;
        wcscpy_s(font.lfFaceName,L"Segoe UI");
        ui=CreateFontIndirectW(&font);font.lfWeight=FW_SEMIBOLD;bold=CreateFontIndirectW(&font);
        font.lfHeight=-px(24);large=CreateFontIndirectW(&font);
        back=CreateSolidBrush(bg);field=CreateSolidBrush(panel);
        auto make=[&](const wchar_t* cls,int id,const wchar_t* s,int x,int y,int w,int h,DWORD style){
            auto c=CreateWindowExW(0,cls,s,WS_CHILD|WS_TABSTOP|style,px(x),px(y),px(w),px(h),window,HMENU(INT_PTR(id)),GetModuleHandleW(nullptr),nullptr);
            SendMessageW(c,WM_SETFONT,WPARAM(ui),FALSE);
            return c;
        };
        auto query=make(L"EDIT",Query,L"",32,178,386,30,WS_BORDER|ES_AUTOHSCROLL);
        SendMessageW(query,EM_SETLIMITTEXT,100,0);
        SendMessageW(query,EM_SETCUEBANNER,TRUE,LPARAM(L"City or postal code"));
        make(L"BUTTON",Find,L"Search",430,176,118,34,BS_OWNERDRAW);
        auto list=make(L"LISTBOX",Cities,L"",32,222,516,170,WS_VSCROLL|LBS_NOTIFY|LBS_NOINTEGRALHEIGHT|LBS_HASSTRINGS);
        SetWindowTheme(list,L"DarkMode_Explorer",nullptr);
        SendMessageW(list,LB_SETITEMHEIGHT,0,px(26));
        make(L"BUTTON",Back,L"Back",32,478,100,36,BS_OWNERDRAW);
        make(L"BUTTON",Next,L"Next",430,478,118,36,BS_OWNERDRAW);
        show();
    }
    void paintButton(const DRAWITEMSTRUCT& d){
        RECT r=d.rcItem;
        fill(d.hDC,r,bg);
        const bool off=d.itemState&ODS_DISABLED,main=d.CtlID==Next && !off;
        {
            ControlPaint paint(d.hDC);
            paint.rounded(0,0,float(r.right),float(r.bottom),float(px(6)),off?panel:main?RGB(38,112,140):d.itemState&ODS_SELECTED?RGB(46,48,52):buttonFace);
        }
        wchar_t s[60]{};GetWindowTextW(d.hwndItem,s,60);
        SetBkMode(d.hDC,TRANSPARENT);SetTextColor(d.hDC,off?RGB(110,115,124):fg);
        auto old=SelectObject(d.hDC,bold);
        DrawTextW(d.hDC,s,-1,&r,DT_SINGLELINE|DT_VCENTER|DT_CENTER);
        if(d.itemState&ODS_FOCUS && !(d.itemState&ODS_NOFOCUSRECT)){InflateRect(&r,-3,-3);DrawFocusRect(d.hDC,&r);}
        SelectObject(d.hDC,old);
    }
    void paint(HDC dc){
        RECT all{};GetClientRect(window,&all);fill(dc,all,bg);
        SetBkMode(dc,TRANSPARENT);
        auto old=SelectObject(dc,ui);
        auto text=[&](HFONT font,COLORREF color,const wstring& s,int x,int y,int w,int h){
            SelectObject(dc,font);SetTextColor(dc,color);
            RECT r{px(x),px(y),px(x+w),px(y+h)};
            DrawTextW(dc,s.c_str(),-1,&r,DT_WORDBREAK|DT_NOPREFIX);
        };
        if(!tour){
            auto icon=HICON(LoadImageW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(100),IMAGE_ICON,px(56),px(56),LR_SHARED));
            DrawIconEx(dc,px(32),px(26),icon,px(56),px(56),0,nullptr,DI_NORMAL);
            const wchar_t greeting[]=L"Welcome to INT";
            text(large,fg,greeting,104,26,444,34);
            SIZE before{};GetTextExtentPoint32W(dc,greeting,int(wcslen(greeting)),&before);
            text(large,brandCyan,L"MON",104+MulDiv(before.cx,100,std::max(1,px(100))),26,120,34);
            text(ui,muted,L"Live public data on a map, a dashboard and a newswire.",104,60,444,24);
            text(bold,fg,L"Where is your home base?",32,108,516,22);
            text(ui,muted,L"Weather, flights, ships, satellites and local news center on it. You can change it any time in Settings.",32,130,516,42);
            text(ui,fg,note,32,402,516,22);
#ifdef __APPLE__
            text(ui,muted,L"Your choice is saved on this Mac. City search by Open-Meteo and \u00a9 OpenStreetMap contributors. Data services receive your search and location.",32,428,516,42);
#else
            text(ui,muted,L"Your choice is saved on this PC. City search by Open-Meteo and \u00a9 OpenStreetMap contributors. Data services receive your search and location.",32,428,516,42);
#endif
        }else{
            const auto& shown=guide[page];
            text(large,fg,shown.title,32,24,440,34);
            text(ui,muted,std::to_wstring(page+1)+L" of "+std::to_wstring(pages),498,32,60,22);
            int y=74;
            for(const auto& line:shown.lines){
                if(!line[0])break;
                RECT mark{px(32),px(y+3),px(35),px(y+58)};fill(dc,mark,RGB(86,210,245));
                text(bold,fg,line[0],48,y,500,22);
                text(ui,muted,guideText(line[1],cfg && cfg->widgetOff),48,y+21,500,42);
                y+=78;
            }
        }
        SelectObject(dc,old);
    }
    static LRESULT CALLBACK procedure(HWND w,UINT msg,WPARAM wp,LPARAM lp){
        auto* self=reinterpret_cast<Welcome*>(GetWindowLongPtrW(w,GWLP_USERDATA));
        if(msg==WM_NCCREATE){
            self=static_cast<Welcome*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
            self->window=w;SetWindowLongPtrW(w,GWLP_USERDATA,LONG_PTR(self));
        }
        if(!self)return DefWindowProcW(w,msg,wp,lp);
        switch(msg){
        case WM_CREATE:self->build();return 0;
        case WM_TIMER:if(wp==2)self->look(false);else self->results();return 0;
        case WM_ERASEBKGND:return 1;
        case WM_CTLCOLOREDIT:case WM_CTLCOLORLISTBOX:
            SetTextColor(HDC(wp),fg);SetBkColor(HDC(wp),panel);return LRESULT(self->field);
        case WM_CTLCOLORBTN:return LRESULT(self->back);
        case WM_DRAWITEM:self->paintButton(*reinterpret_cast<DRAWITEMSTRUCT*>(lp));return TRUE;
        case WM_PAINT:{PAINTSTRUCT ps{};HDC dc=BeginPaint(w,&ps);self->paint(dc);EndPaint(w,&ps);return 0;}
        case WM_COMMAND:
            switch(LOWORD(wp)){
            case Query:
                if(HIWORD(wp)==EN_CHANGE && !self->tour){
                    // The old list no longer answers what is typed.
                    EnableWindow(self->item(Next),FALSE);SetTimer(w,2,250,nullptr);
                }
                break;
            case Find:self->look(true);break;
            case Next:self->next();break;
            case Back:self->previous();break;
            case Cities:
                if(HIWORD(wp)==LBN_SELCHANGE)EnableWindow(self->item(Next),self->picked()>=0);
                else if(HIWORD(wp)==LBN_DBLCLK)self->next();
                break;
            case IDOK:
                if(GetFocus()==self->item(Query) && !self->search.valid() && self->typed()==self->asked && !self->found.empty() &&
                   (self->wide || !postal(self->asked)))self->next();
                else if(GetFocus()==self->item(Query) || GetFocus()==self->item(Find))self->look(true);
                else if(GetFocus()==self->item(Back))self->previous();
                else self->next();
                break;
            case IDCANCEL:DestroyWindow(w);break;
            }
            return 0;
        case WM_CLOSE:DestroyWindow(w);return 0;
        case WM_DESTROY:
            for(HGDIOBJ o:{HGDIOBJ(self->ui),HGDIOBJ(self->bold),HGDIOBJ(self->large),HGDIOBJ(self->back),HGDIOBJ(self->field)})DeleteObject(o);
            self->open=false;return 0;
        case WM_NCDESTROY:self->window=nullptr;break;
        }
        return DefWindowProcW(w,msg,wp,lp);
    }
    bool run(HWND parent,Config& c,bool setup){
        if(window){SetForegroundWindow(window);return false;}
        cfg=&c;first=setup;tour=!setup;done=false;page=0;found.clear();note.clear();asked.clear();wide=again=false;
        auto instance=GetModuleHandleW(nullptr);
        WNDCLASSW wc{};
        wc.hInstance=instance;wc.lpszClassName=welcomeClass;wc.lpfnWndProc=procedure;
        wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.hIcon=LoadIconW(instance,MAKEINTRESOURCEW(100));
        RegisterClassW(&wc);
        const auto list=screens();
        if(list.empty())return false;
        auto area=list.front().work;dpi=int(list.front().dpi);
        if(parent){dpi=int(GetDpiForWindow(parent));GetWindowRect(parent,&area);}
        DWORD style=WS_CAPTION|WS_SYSMENU|WS_CLIPCHILDREN;
        RECT size{0,0,px(580),px(530)};
        AdjustWindowRectExForDpi(&size,style,FALSE,0,dpi);
        int w=size.right-size.left,h=size.bottom-size.top;
        CreateWindowExW(0,welcomeClass,L"INTMON",style,(area.left+area.right-w)/2,(area.top+area.bottom-h)/2,w,h,parent,nullptr,instance,this);
        if(!window)return false;
        BOOL dark=TRUE;DwmSetWindowAttribute(window,20,&dark,sizeof dark);
        open=true;
        SetWindowPos(window,HWND_TOP,0,0,0,0,SWP_SHOWWINDOW|SWP_NOMOVE|SWP_NOSIZE);
        SetForegroundWindow(window);
        SetFocus(item(tour?Next:Query));
        const auto home=[&]{return found.empty()?Place{}:found[size_t(std::max(0,choice))];};
        MSG msg{};
        while(open){
            const int got=GetMessageW(&msg,nullptr,0,0);
            if(got<=0){PostQuitMessage(int(msg.wParam));if(window)DestroyWindow(window);return false;}
            if(window && !tour)choice=picked();
            if(window && !tour && msg.message==WM_KEYDOWN && msg.wParam==VK_DOWN && msg.hwnd==item(Query) && !found.empty()){
                SetFocus(item(Cities));continue;
            }
            if(!IsDialogMessageW(window,&msg)){TranslateMessage(&msg);DispatchMessageW(&msg);}
        }
        if(setup && done)settleHome(c,home());
        return done;
    }
    int choice=-1;
};
Welcome welcome;
}
bool showWelcome(HWND parent,Config& c,bool setup){return welcome.run(parent,c,setup);}
