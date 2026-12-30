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
    if(HDC dc=GetDC(window)){
        wire->render(dc,area.right-area.left,area.bottom-area.top,dpi,*prefs);
        ReleaseDC(window,dc);
    }
    InvalidateRect(window,&area,FALSE);
    if(prefs->animate && wire->moving())SetTimer(window,StripTimer,30,nullptr);
    else KillTimer(window,StripTimer);
}
// Feeds keep coming in on the other pages too, only less often, so that the
// page is already full when it opens.
void MapWindow::tickWire(){
    if(!wire || !prefs)return;
    const bool visible=news && !IsIconic(window);
    const auto count=wire->sources.size();
    const bool changed=wire->step(*prefs,visible);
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
    for(RECT r:{wire->tape,wire->crawl}){OffsetRect(&r,area.left,area.top);InvalidateRect(window,&r,FALSE);}
}
void MapWindow::pages(HDC dc){
    auto page=[&](int id,int y,const wchar_t* glyph,const wchar_t* name,bool active){
        RECT r{px(8),y,side-px(10),y+px(34)};
        if(active || hover==id || cursor==id)pill(dc,r,px(8),active?selected:over);
        label(dc,icons,glyph,{px(14),y+px(4),px(40),y+px(30)},active?ink:text,DT_CENTER);
        r.left=px(46);r.right-=px(10);
        label(dc,active?bold:normal,name,r,active?ink:text);
    };
    page(MapPage,listed-px(108),L"\ue774",tr(L"Map"),!readings && focus==Count);
    page(ReadingsPage,listed-px(72),L"\ue9d2",tr(L"Dashboard"),readings && !news);
    page(NewsPage,listed-px(36),L"\ue12a",L"Newswire",news);
}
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
