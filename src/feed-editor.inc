// Custom build: the list of news feeds. Included by settings.cpp.
namespace {
constexpr wchar_t feedClass[]=L"norad-custom.Feeds";
constexpr const wchar_t* feedTopics[]{L"Local news",L"Cyber incidents",L"World headlines",L"Conflict reports"};
static_assert(std::size(feedTopics)==NewsFeed::TopicCount);
struct FeedEditor {
    enum {List=10,Name,Address,Topic,Save,Fresh,Remove,Close};
    HWND window=nullptr,app=nullptr;
    Config* cfg=nullptr;
    int dpi=96,editing=-1;
    HFONT ui=nullptr,bold=nullptr;
    HBRUSH back=nullptr,field=nullptr;
    wstring note;
    std::future<int> check;
    wstring checked;
    int px(int v) const{return MulDiv(v,dpi,96);}
    HWND item(int id) const{return GetDlgItem(window,id);}
    void changed(){SendMessageW(app,changedMsg,0,0);}
    void say(wstring s){
        note=std::move(s);
        RECT r{px(20),px(462),px(540),px(502)};InvalidateRect(window,&r,FALSE);
    }
    void fillList(int select){
        SendMessageW(item(List),LB_RESETCONTENT,0,0);
        for(auto& f:cfg->feeds)SendMessageW(item(List),LB_ADDSTRING,0,LPARAM(f.name.c_str()));
        SendMessageW(item(List),LB_SETCURSEL,select,0);
        load(select);
    }
    void load(int index){
        editing=index>=0 && index<int(cfg->feeds.size())?index:-1;
        const NewsFeed blank{};
        const auto& f=editing<0?blank:cfg->feeds[editing];
        SetWindowTextW(item(Name),f.name.c_str());
        SetWindowTextW(item(Address),f.url.c_str());
        SendMessageW(item(Topic),CB_SETCURSEL,f.topic,0);
        SetWindowTextW(item(Save),editing<0?L"Add feed":L"Save changes");
        EnableWindow(item(Remove),editing>=0);
    }
    static wstring text(HWND w){
        wchar_t s[2100]{};GetWindowTextW(w,s,2100);
        wstring v(s);
        v.erase(0,std::min(v.find_first_not_of(L" \t"),v.size()));
        while(!v.empty() && iswspace(v.back()))v.pop_back();
        return v;
    }
    void save(){
        NewsFeed f=editing>=0?cfg->feeds[editing]:NewsFeed{};
        const bool moved=editing<0 || f.topic!=NewsFeed::Local;
        f.name=text(item(Name)).substr(0,60);f.url=text(item(Address));
        f.topic=std::clamp(int(SendMessageW(item(Topic),CB_GETCURSEL,0,0)),0,NewsFeed::TopicCount-1);
        if(f.url.rfind(L"feed:",0)==0)f.url.erase(0,f.url.rfind(L"feed://",0)==0?7:5);
        if(f.url.rfind(L"http://",0)==0)f.url.replace(0,7,L"https://");
        else if(!f.url.empty() && f.url.find(L"://")==wstring::npos)f.url=L"https://"+f.url;
        if(!reportUrl(f.url)){say(L"That is not a web address. It should look like https://example.com/feed/");SetFocus(item(Address));return;}
        for(int i=0;i<int(cfg->feeds.size());++i)if(i!=editing && cfg->feeds[i].url==f.url && cfg->feeds[i].topic==f.topic){
            say(L"That feed is already in the list.");return;
        }
        if(f.name.empty()){
            f.name=f.url.substr(8,f.url.find_first_of(L"/?#",8)-8);
            if(f.name.rfind(L"www.",0)==0)f.name.erase(0,4);
        }
        if(f.topic==NewsFeed::Local && moved)f.area=cfg->place;
        // An edited feed belongs to the person who changed it.
        if(editing>=0 && (f.url!=cfg->feeds[editing].url || f.topic!=NewsFeed::Local))f.home=NewsFeed::Added;
        int index=editing;
        if(index<0){
            if(cfg->feeds.size()>=40){say(L"40 feeds is the most. Remove one first.");return;}
            f.on=true;cfg->feeds.push_back(f);index=int(cfg->feeds.size())-1;
        }else cfg->feeds[index]=f;
        fillList(index);
        changed();
        if(!check.valid()){
            checked=f.name;
            check=std::async(std::launch::async,countStories,f.url);
            SetTimer(window,1,100,nullptr);
            say(L"Saved. Checking "+f.name+L"…");
        }else say(L"Saved.");
    }
    void finish(){
        if(!check.valid() || check.wait_for(std::chrono::seconds(0))!=std::future_status::ready)return;
        KillTimer(window,1);
        int n=-1;try{n=check.get();}catch(...){}
        if(n<0)say(checked+L" is saved, but that address did not answer with a news feed. Check the address.");
        else if(!n)say(checked+L" is saved. The feed works but has no dated stories right now.");
        else say(checked+format(L" works: %d stories in the feed.",n)+(editing>=0 && cfg->feeds[editing].topic==NewsFeed::Local?
                 L" Those that name a town near "+cfg->feeds[editing].area.name+L" will show.":L""));
    }
    RECT toggleBox(const RECT& row) const{return {row.right-px(50),(row.top+row.bottom)/2-px(10),row.right-px(12),(row.top+row.bottom)/2+px(10)};}
    void paintRow(const DRAWITEMSTRUCT& d){
        if(d.itemID>=cfg->feeds.size()){fill(d.hDC,d.rcItem,panel);return;}
        const auto& f=cfg->feeds[d.itemID];
        RECT r=d.rcItem;
        fill(d.hDC,r,d.itemState&ODS_SELECTED?RGB(63,64,69):panel);
        SetBkMode(d.hDC,TRANSPARENT);
        auto old=SelectObject(d.hDC,bold);
        auto line=[&](const wstring& s,RECT box,COLORREF color,UINT flags=0){
            SetTextColor(d.hDC,color);
            DrawTextW(d.hDC,s.c_str(),-1,&box,DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|DT_NOPREFIX|flags);
        };
        int mid=(r.top+r.bottom)/2;
        line(f.name,{r.left+px(12),r.top+px(3),r.right-px(190),mid+px(1)},f.on?fg:muted);
        SelectObject(d.hDC,ui);
        line(f.url,{r.left+px(12),mid-px(1),r.right-px(190),r.bottom-px(3)},muted);
        auto topic=wstring(feedTopics[f.topic]);
        if(f.topic==NewsFeed::Local && f.area.valid())topic+=L" · "+f.area.name;
        line(topic,{r.right-px(184),r.top,r.right-px(58),r.bottom},muted,DT_RIGHT);
        RECT t=toggleBox(r);
        ControlPaint paint(d.hDC);
        float h=float(t.bottom-t.top),w=float(t.right-t.left);
        paint.rounded(float(t.left),float(t.top),w,h,h/2,f.on?RGB(86,164,120):RGB(86,90,99));
        paint.knob(f.on?t.right-h/2:t.left+h/2,t.top+h/2,h*.38f,fg);
        SelectObject(d.hDC,old);
    }
    void paintButton(const DRAWITEMSTRUCT& d){
        RECT r=d.rcItem;
        fill(d.hDC,r,bg);
        ControlPaint paint(d.hDC);
        const bool off=d.itemState&ODS_DISABLED;
        paint.rounded(0,0,float(r.right),float(r.bottom),float(px(6)),d.itemState&ODS_SELECTED?RGB(46,48,52):off?panel:buttonFace);
        wchar_t s[60]{};GetWindowTextW(d.hwndItem,s,60);
        SetBkMode(d.hDC,TRANSPARENT);SetTextColor(d.hDC,off?RGB(110,115,124):fg);
        auto old=SelectObject(d.hDC,bold);
        DrawTextW(d.hDC,s,-1,&r,DT_SINGLELINE|DT_VCENTER|DT_CENTER);
        if(d.itemState&ODS_FOCUS && !(d.itemState&ODS_NOFOCUSRECT)){InflateRect(&r,-3,-3);DrawFocusRect(d.hDC,&r);}
        SelectObject(d.hDC,old);
    }
    static LRESULT CALLBACK listProc(HWND w,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR,DWORD_PTR data){
        auto& self=*reinterpret_cast<FeedEditor*>(data);
        auto flip=[&](int i){
            if(i<0 || i>=int(self.cfg->feeds.size()))return;
            self.cfg->feeds[i].on=!self.cfg->feeds[i].on;
            InvalidateRect(w,nullptr,FALSE);self.changed();
        };
        if(msg==WM_LBUTTONDOWN || msg==WM_LBUTTONDBLCLK){
            POINT p{short(LOWORD(lp)),short(HIWORD(lp))};
            int i=LOWORD(SendMessageW(w,LB_ITEMFROMPOINT,0,lp));
            RECT row{};
            if(SendMessageW(w,LB_GETITEMRECT,i,LPARAM(&row))!=LB_ERR && PtInRect(&row,p) && p.x>=self.toggleBox(row).left-self.px(6)){flip(i);return 0;}
        }
        if(msg==WM_KEYDOWN && wp==VK_SPACE){flip(int(SendMessageW(w,LB_GETCURSEL,0,0)));return 0;}
        return DefSubclassProc(w,msg,wp,lp);
    }
    void build(){
        LOGFONTW font{};font.lfHeight=-px(14);font.lfWeight=FW_NORMAL;font.lfQuality=CLEARTYPE_QUALITY;
        wcscpy_s(font.lfFaceName,L"Segoe UI");
        ui=CreateFontIndirectW(&font);font.lfWeight=FW_SEMIBOLD;bold=CreateFontIndirectW(&font);
        back=CreateSolidBrush(bg);field=CreateSolidBrush(panel);
        auto make=[&](const wchar_t* cls,int id,const wchar_t* s,int x,int y,int w,int h,DWORD style){
            auto c=CreateWindowExW(0,cls,s,WS_CHILD|WS_VISIBLE|style,px(x),px(y),px(w),px(h),window,HMENU(INT_PTR(id)),GetModuleHandleW(nullptr),nullptr);
            SendMessageW(c,WM_SETFONT,WPARAM(ui),FALSE);
            return c;
        };
        auto list=make(L"LISTBOX",List,L"",20,50,520,264,WS_TABSTOP|WS_VSCROLL|LBS_OWNERDRAWFIXED|LBS_HASSTRINGS|LBS_NOTIFY|LBS_NOINTEGRALHEIGHT);
        SetWindowTheme(list,L"DarkMode_Explorer",nullptr);
        SendMessageW(list,LB_SETITEMHEIGHT,0,px(44));
        SetWindowSubclass(list,listProc,1,DWORD_PTR(this));
        make(L"STATIC",-1,L"Name",20,332,60,22,0);
        auto name=make(L"EDIT",Name,L"",90,328,200,28,WS_TABSTOP|WS_BORDER|ES_AUTOHSCROLL);
        make(L"STATIC",-1,L"Shows in",306,332,64,22,0);
        auto topic=make(L"COMBOBOX",Topic,L"",372,328,168,200,WS_TABSTOP|CBS_DROPDOWNLIST|CBS_HASSTRINGS);
        setupCombo(topic,px(20));
        for(auto t:feedTopics)SendMessageW(topic,CB_ADDSTRING,0,LPARAM(t));
        make(L"STATIC",-1,L"Address",20,372,64,22,0);
        auto address=make(L"EDIT",Address,L"",90,368,450,28,WS_TABSTOP|WS_BORDER|ES_AUTOHSCROLL);
        SendMessageW(name,EM_SETLIMITTEXT,60,0);SendMessageW(address,EM_SETLIMITTEXT,2000,0);
        SendMessageW(address,EM_SETCUEBANNER,TRUE,LPARAM(L"https://example.com/feed/"));
        make(L"BUTTON",Save,L"Add feed",90,412,130,34,WS_TABSTOP|BS_OWNERDRAW);
        make(L"BUTTON",Fresh,L"New feed",230,412,100,34,WS_TABSTOP|BS_OWNERDRAW);
        make(L"BUTTON",Remove,L"Remove",340,412,90,34,WS_TABSTOP|BS_OWNERDRAW);
        make(L"BUTTON",Close,L"Done",440,412,100,34,WS_TABSTOP|BS_OWNERDRAW);
        note=L"Turn a feed off with its switch. Any RSS or Atom address works.";
        fillList(-1);
    }
    static LRESULT CALLBACK procedure(HWND w,UINT msg,WPARAM wp,LPARAM lp){
        auto* self=reinterpret_cast<FeedEditor*>(GetWindowLongPtrW(w,GWLP_USERDATA));
        if(msg==WM_NCCREATE){
            self=static_cast<FeedEditor*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
            self->window=w;SetWindowLongPtrW(w,GWLP_USERDATA,LONG_PTR(self));
        }
        if(!self)return DefWindowProcW(w,msg,wp,lp);
        switch(msg){
        case WM_CREATE:self->build();return 0;
        case WM_TIMER:self->finish();return 0;
        case WM_CTLCOLOREDIT:case WM_CTLCOLORLISTBOX:
            SetTextColor(HDC(wp),fg);SetBkColor(HDC(wp),panel);return LRESULT(self->field);
        case WM_CTLCOLORSTATIC:case WM_CTLCOLORBTN:
            SetTextColor(HDC(wp),muted);SetBkColor(HDC(wp),bg);return LRESULT(self->back);
        case WM_DRAWITEM:{
            auto& d=*reinterpret_cast<DRAWITEMSTRUCT*>(lp);
            if(d.CtlID==List)self->paintRow(d);
            else if(d.CtlType==ODT_BUTTON)self->paintButton(d);
            else if(d.CtlID==Topic){
                fill(d.hDC,d.rcItem,d.itemState&ODS_SELECTED?RGB(63,64,69):panel);
                if(d.itemID<std::size(feedTopics)){
                    RECT r=d.rcItem;r.left+=self->px(8);
                    SetBkMode(d.hDC,TRANSPARENT);SetTextColor(d.hDC,fg);
                    auto old=SelectObject(d.hDC,self->ui);
                    DrawTextW(d.hDC,feedTopics[d.itemID],-1,&r,DT_SINGLELINE|DT_VCENTER);
                    SelectObject(d.hDC,old);
                }
            }
            return TRUE;
        }
        case WM_PAINT:{
            PAINTSTRUCT ps{};HDC dc=BeginPaint(w,&ps);
            RECT all{};GetClientRect(w,&all);fill(dc,all,bg);
            SetBkMode(dc,TRANSPARENT);
            auto old=SelectObject(dc,self->bold);
            SetTextColor(dc,fg);
            RECT title{self->px(20),self->px(14),self->px(540),self->px(42)};
            DrawTextW(dc,L"News feeds",-1,&title,DT_SINGLELINE|DT_VCENTER);
            SelectObject(dc,self->ui);SetTextColor(dc,muted);
            RECT r{self->px(20),self->px(462),self->px(540),self->px(502)};
            DrawTextW(dc,self->note.c_str(),-1,&r,DT_WORDBREAK|DT_NOPREFIX|DT_END_ELLIPSIS);
            SelectObject(dc,old);EndPaint(w,&ps);
            return 0;
        }
        case WM_COMMAND:
            switch(LOWORD(wp)){
            case List:if(HIWORD(wp)==LBN_SELCHANGE)self->load(int(SendMessageW(self->item(List),LB_GETCURSEL,0,0)));break;
            case Save:case IDOK:if(LOWORD(wp)==Save || GetFocus()==self->item(Address) || GetFocus()==self->item(Name))self->save();break;
            case Fresh:
                SendMessageW(self->item(List),LB_SETCURSEL,WPARAM(-1),0);self->load(-1);
                self->say(L"Fill in the address, choose where it shows, then Add feed.");SetFocus(self->item(Address));break;
            case Remove:
                if(self->editing>=0){
                    auto name=self->cfg->feeds[self->editing].name;
                    self->cfg->feeds.erase(self->cfg->feeds.begin()+self->editing);
                    int next=std::min(self->editing,int(self->cfg->feeds.size())-1);
                    self->fillList(next);self->changed();self->say(name+L" is removed.");
                }
                break;
            case Close:case IDCANCEL:DestroyWindow(w);break;
            }
            return 0;
        case WM_CLOSE:DestroyWindow(w);return 0;
        case WM_DESTROY:
            for(HGDIOBJ o:{HGDIOBJ(self->ui),HGDIOBJ(self->bold),HGDIOBJ(self->back),HGDIOBJ(self->field)})DeleteObject(o);
            return 0;
        case WM_NCDESTROY:self->window=nullptr;break;
        }
        return DefWindowProcW(w,msg,wp,lp);
    }
    void open(HWND parent,HWND target,Config* settings,int scale){
        if(window){SetForegroundWindow(window);return;}
        app=target;cfg=settings;dpi=scale;editing=-1;
        auto instance=GetModuleHandleW(nullptr);
        WNDCLASSW wc{};
        wc.hInstance=instance;wc.lpszClassName=feedClass;wc.lpfnWndProc=procedure;
        wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.hIcon=LoadIconW(instance,MAKEINTRESOURCEW(100));
        RegisterClassW(&wc);
        DWORD style=WS_CAPTION|WS_SYSMENU|WS_CLIPCHILDREN;
        RECT size{0,0,px(560),px(514)},p{};
        AdjustWindowRectExForDpi(&size,style,FALSE,0,dpi);
        GetWindowRect(parent,&p);
        int w=size.right-size.left,h=size.bottom-size.top;
        CreateWindowExW(0,feedClass,L"News feeds",style,(p.left+p.right-w)/2,(p.top+p.bottom-h)/2,w,h,parent,nullptr,instance,this);
        if(!window)return;
        BOOL dark=TRUE;DwmSetWindowAttribute(window,20,&dark,sizeof dark);
        ShowWindow(window,SW_SHOW);
    }
};
FeedEditor feedEditor;
}
HWND feedWindow(){return feedEditor.window;}
