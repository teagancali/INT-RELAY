// Custom build: the News page inside the window. Included by map-window.cpp.
void MapWindow::showNews(bool on){
    if(news==on || !wire)return;
    if(on){
        const bool wasReadings=readings;
        details.stop(window,manual);
        startReplay(false);endNaming(false);
        focus=Count;
        map.reset();pan={};
        if(board)board->sleep();
        for(auto id:{UINT_PTR(4),PanelTimer,AccentTimer})KillTimer(window,id);
        // Everything for the panels asks for a board. Put it aside.
        parked=std::move(board);board.reset();
        news=readings=true;
        if(!wasReadings)indicate({},{},{});
        offset=0;hover=-1;layout();
        tickWire();drawWire();
        PostMessageW(host,mapEvent,SaveWindow,0);
        InvalidateRect(window,nullptr,FALSE);
        PostMessageW(host,mapEvent,RefreshMap,0);
        return;
    }
    news=false;
    KillTimer(window,StripTimer);
    board=std::move(parked);parked.reset();
    wire->point({-1,-1});
    offset=0;hover=-1;layout();
    PostMessageW(host,mapEvent,SaveWindow,0);
}
void MapWindow::drawWire(){
    if(!news || !window || IsIconic(window))return;
    wireDirty=false;
    if(HDC dc=GetDC(window)){
        wire->render(dc,area.right-area.left,area.bottom-area.top,dpi,*prefs);
        ReleaseDC(window,dc);
    }
    InvalidateRect(window,&area,FALSE);
    if(prefs->animate && (wire->moving() || wire->decoding() || wire->view==Wire::GlobeView || !IsRectEmpty(&wire->lightRect) || !IsRectEmpty(&wire->paceRect)))SetTimer(window,StripTimer,16,nullptr);
    else KillTimer(window,StripTimer);
}
void MapWindow::drawSoon(){
    if(wireDirty || !news || !window)return;
    wireDirty=true;
    SetTimer(window,StripTimer,16,nullptr);
}
bool MapWindow::watchAway(Config& c){
    if(!wire)wire=std::make_shared<Wire>();
    wire->step(c,false);
    if(wire->change){wire->change(c);wire->change=nullptr;}
    wire->jumpWanted=false; // There is no map to turn.
    return std::exchange(wire->signal,false);
}
std::optional<Alarm> MapWindow::takeAlarm(){
    return wire?std::exchange(wire->popup,std::nullopt):std::optional<Alarm>{};
}
bool MapWindow::alarmDismissed(int theatre,int level)const{return wire && wire->isDismissed(theatre,level);}
void MapWindow::dismissAlarm(int theatre,int level){
    if(!wire)return;
    wire->dismiss(theatre,level);
    if(window)InvalidateRect(window,nullptr,FALSE);
}
void MapWindow::showSituation(int theatre){
    if(!window || !wire)return;
    act(NewsPage);
    wire->showSituation(theatre);
    drawWire();InvalidateRect(window,nullptr,FALSE);
}
// Feeds keep coming in on the other pages too, only less often, so that the
// page is already full when it opens.
void MapWindow::tickWire(){
    if(!wire || !prefs)return;
    // The Analysis button comes and goes with the model.
    if(const bool now=analysisShown();now!=hadAnalysis){
        hadAnalysis=now;
        layoutChips(); // The AI switch comes and goes with the model too.
        RECT r{0,0,side,first};InvalidateRect(window,&r,FALSE);
    }
    const bool visible=news && !IsIconic(window);
    const auto count=wire->sources.size();
    const bool changed=wire->step(*prefs,visible);
    if(wire->change){edit(std::move(wire->change),false);wire->change=nullptr;}
    if(std::exchange(wire->signal,false))PostMessageW(host,mapEvent,WatchSignal,0);
    // A red mark beside Newswire, seen from the map and the Dashboard too.
    if(const bool now=wire->alarming(*prefs);now!=wasAlarming){
        wasAlarming=now;
        RECT r{0,0,side,height};InvalidateRect(window,&r,FALSE);
    }
    if(std::exchange(wire->jumpWanted,false)){
        const auto spot=wire->jump;
        act(MapPage);
        const Place to{spot.name,spot.lat,spot.lon};
        fly(to,200,to);
        return;
    }
    if(!visible)return;
    if(count!=wire->sources.size())layout();
    if(changed && !collapsed){RECT r{0,first,side,last};InvalidateRect(window,&r,FALSE);}
    // The ages on the page only need a look every few seconds.
    if(changed || utcSeconds()%5==0){drawWire();return;}
    if(HDC dc=GetDC(window)){
        wire->render(dc,area.right-area.left,area.bottom-area.top,dpi,*prefs,false);
        ReleaseDC(window,dc);
    }
    for(RECT r:{wire->head(),wire->foot()}){OffsetRect(&r,area.left,area.top);InvalidateRect(window,&r,FALSE);}
}
void MapWindow::tickStrips(){
    if(!news || IsIconic(window)){KillTimer(window,StripTimer);return;}
    if(wireDirty || (prefs->animate && wire->turned())){drawWire();return;}
    // New headlines resolve over about a second.
    static ULONGLONG resolved=0;
    static bool resolving=false;
    const bool now=prefs->animate && (wire->view==Wire::NewsView || wire->view==Wire::BreakingView || wire->view==Wire::OsintView) && wire->decoding();
    // One more drawing after the last letter, to leave the words finished.
    if((now && GetTickCount64()-resolved>=50) || (resolving && !now)){
        resolved=GetTickCount64();resolving=now;drawWire();return;
    }
    // The globe is looked at sixty times a second and drawn when it has moved.
    static ULONGLONG turned=0;
    if(wire->view==Wire::GlobeView && GetTickCount64()-turned>=15){
        turned=GetTickCount64();
        if(wire->spin(*prefs)){InvalidateRect(window,&area,FALSE);return;}
    }
    // The alert light turns.
    static ULONGLONG spun=0;
    if(prefs->animate && GetTickCount64()-spun>=60 && wire->spinLight()){
        spun=GetTickCount64();
        for(RECT r:{wire->lightRect,wire->paceRect,wire->dotRect}){if(IsRectEmpty(&r))continue;OffsetRect(&r,area.left,area.top);InvalidateRect(window,&r,FALSE);}
    }
    // The featured odds move about twenty-five times a second.
    static ULONGLONG beaten=0;
    if(prefs->animate && GetTickCount64()-beaten>=40 && wire->pulse(*prefs)){
        beaten=GetTickCount64();
        RECT r=wire->featureRect;OffsetRect(&r,area.left,area.top);InvalidateRect(window,&r,FALSE);
    }
    for(RECT r:{wire->tape,wire->crawl}){OffsetRect(&r,area.left,area.top);InvalidateRect(window,&r,FALSE);}
}
// The list a watch setting offers, where the click was.
void MapWindow::wireMenu(){
    const auto names=std::move(wire->menu);wire->menu.clear();
    const auto pick=std::move(wire->picked);
    HMENU list=CreatePopupMenu();
    if(!list)return;
    for(size_t i=0;i<names.size();++i)AppendMenuW(list,MF_STRING,UINT_PTR(i+1),names[i].c_str());
    POINT at{};GetCursorPos(&at);
    const int chosen=TrackPopupMenu(list,TPM_RETURNCMD,at.x,at.y,0,window,nullptr);
    DestroyMenu(list);
    if(chosen>0 && size_t(chosen)<=names.size() && pick)pick(chosen-1);
}
void MapWindow::pages(HDC dc){
    auto page=[&](int id,int y,const wchar_t* glyph,const wchar_t* name,bool active){
        RECT r{px(8),y,side-px(10),y+px(34)};
        if(active || hover==id || cursor==id)pill(dc,r,px(8),active?selected:over);
        label(dc,icons,glyph,{px(14),y+px(4),px(40),y+px(30)},active?ink:text,DT_CENTER);
        r.left=px(46);r.right-=px(10);
        label(dc,active?bold:normal,name,r,active?ink:text);
    };
    page(MapPage,listed-px(180),L"\ue774",tr(L"Map"),!readings && focus==Count);
    page(ReadingsPage,listed-px(36),L"\ue9d2",tr(L"Dashboard"),readings && !news);
    page(NewsPage,listed-px(144),L"\ue12a",L"Newswire",news && (wire->view==Wire::NewsView || wire->view==Wire::BreakingView));
    page(OsintPage,listed-px(108),L"\ue701",L"OSINTwire",news && wire->view==Wire::OsintView);
    if(wasAlarming)pill(dc,{side-px(28),listed-px(131),side-px(18),listed-px(121)},px(5),RGB(255,88,69));
    // Watch and Analysis share a row. Analysis needs the AI model.
    const bool both=analysisShown();
    auto half=[&](int id,int left,int right,const wchar_t* name,bool active){
        RECT r{left,listed-px(72),right,listed-px(38)};
        if(active || hover==id || cursor==id)pill(dc,r,px(8),active?selected:over);
        label(dc,active?bold:normal,name,r,active?ink:text,DT_CENTER);
    };
    half(WatchPage,px(8),both?side/2-px(2):side-px(10),L"Watch",news && wire->view==Wire::WatchView);
    if(both)half(AnalysisPage,side/2+px(2),side-px(10),L"Analysis",news && wire->view==Wire::AnalysisView);
}
// A card under the tabs that says what the one pointed at is for. Also shown
// for the one reached with the keyboard.
void MapWindow::pageTip(HDC dc){
    const int at=hover>=0?hover:cursor;
    const std::pair<int,std::pair<const wchar_t*,const wchar_t*>> tips[]{
        {MapPage,{L"Map",L"The live world map: aircraft, ships, satellites, earthquakes, weather, fires and more. Switch each on from the list."}},
        {ReadingsPage,{L"Dashboard",L"The readings you choose, side by side as panels, each from its own named source."}},
        {NewsPage,{L"Newswire",L"Headlines from many outlets as they arrive: top stories, world, national and local news, markets, cyber, risk and betting odds. Alerts when something big breaks."}},
        {OsintPage,{L"OSINTwire",L"OSINT means open-source intelligence: early reports from accounts that post before the news outlets confirm. Photos and video, how fast posts are coming, related odds and an AI analysis.\n\nUnverified. Treat these as leads, not facts."}},
        {WatchPage,{L"Watch",L"Rules of your own. Say what to watch for, such as tankers near Taiwan, and be told when it happens."}},
        {AnalysisPage,{L"Analysis",L"The local AI model reads the headlines and writes about them. It runs on this computer and can be wrong."}}};
    for(const auto& [id,words]:tips){
        if(at!=id)continue;
        RECT need{px(20),0,side-px(22),0};
        SelectObject(dc,normal);
        DrawTextW(dc,words.second,-1,&need,DT_WORDBREAK|DT_NOPREFIX|DT_CALCRECT);
        const int from=listed+px(4),to=std::min<int>(from+need.bottom+px(46),height-px(8));
        pill(dc,{px(8),from,side-px(10),to},px(10),RGB(255,174,66));
        pill(dc,{px(9),from+1,side-px(11),to-1},px(9),RGB(22,23,27));
        label(dc,bold,words.first,{px(20),from+px(8),side-px(22),from+px(30)},RGB(255,174,66));
        RECT body{px(20),from+px(34),side-px(22),to-px(8)};
        SelectObject(dc,normal);SetTextColor(dc,ink);SetBkMode(dc,TRANSPARENT);
        DrawTextW(dc,words.second,-1,&body,DT_WORDBREAK|DT_NOPREFIX);
    }
}
bool MapWindow::analysisShown() const{return prefs && ai::installed();}
int MapWindow::wireRow(POINT p) const{
    if(p.x<0 || p.x>=side || p.y<first || p.y>=last)return -1;
    int y=first-offset,topic=-1;
    for(size_t i=0;i<wire->sources.size();++i){
        const auto& s=wire->sources[i];
        if(s.topic!=topic){topic=s.topic;y+=px(32);}
        if(p.y>=y && p.y<y+px(26))return WireRow+int(i);
        y+=px(26);
    }
    return -1;
}
// Every feed with a light: green when it answered, amber while it is being
// read for the first time, red when it did not answer, gray when it is off.
void MapWindow::wireRail(HDC dc){
    if(wire->view!=Wire::NewsView)return; // The feed list belongs to the Newswire.
    auto saved=SaveDC(dc);
    IntersectClipRect(dc,0,first,side,last);
    const auto now=utcSeconds();
    int y=first-offset,topic=-1;
    for(size_t i=0;i<wire->sources.size();++i){
        const auto& s=wire->sources[i];
        if(s.topic!=topic){
            topic=s.topic;
            label(dc,bold,Wire::topicName(topic),{px(16),y+px(4),side-px(12),y+px(32)},Wire::topicColor(topic));
            y+=px(32);
        }
        if(y+px(26)>first && y<last){
            const int id=WireRow+int(i);
            if(hover==id)pill(dc,{px(8),y,side-px(10),y+px(26)},px(6),over);
            const COLORREF light=!s.on?RGB(70,72,76):s.fails?RGB(255,88,69):s.received?RGB(86,214,122):RGB(255,184,64);
            pill(dc,{px(20),y+px(10),px(26),y+px(16)},px(3),light);
            label(dc,normal,s.name.c_str(),{px(36),y,side-px(66),y+px(26)},s.on?text:RGB(105,107,112));
            wstring state;
            if(!s.on)state=L"off";
            else if(s.fails && !s.received)state=L"no reply";
            else if(s.received){
                const Tick age=now>s.received?now-s.received:0;
                state=age<60?L"now":format(L"%llum",age/60);
            }
            label(dc,normal,state.c_str(),{side-px(72),y,side-px(20),y+px(26)},muted,DT_RIGHT);
        }
        y+=px(26);
    }
    RestoreDC(dc,saved);
    if(limit)pill(dc,thumb,px(2),RGB(94,91,96));
}
// Also reached from the Watch page, which is why it can leave the Newswire.
void MapWindow::startDrawing(bool on){
    if(on && (news || readings))act(MapPage);
    manual.measuring=manual.noting=false;manual.measure.clear();manual.shape.clear();
    manual.drawing=on;
    PostMessageW(host,mapEvent,RedrawMap,0);
}
void MapWindow::finishArea(){
    pendingArea={};
    for(const auto& p:manual.shape)pendingArea.points.push_back({float(p.lat),float(p.lon)});
    int n=1;
    auto taken=[&](const wstring& name){
        return std::any_of(prefs->drawings.begin(),prefs->drawings.end(),[&](const auto& a){return a.name==name;});
    };
    while(taken(format(L"Area %d",n)))++n;
    pendingArea.name=format(L"Area %d",n);
    manual.shape.clear();manual.drawing=false;
    beginNaming(NewArea,pendingArea.name,L"Name this area");
}
