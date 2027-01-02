// Custom build: title bar chips. Included by map-window.cpp.
// Readings page: saved layouts, plus, lock. Map page: the views, with the
// saved places in a menu on Local.
// The app owns the settings. Hand it the change and let it save.
void MapWindow::edit(std::function<void(Config&)> change,bool refreshNow){
    if(pendingEdit)change=[first=std::move(pendingEdit),next=std::move(change)](Config& c){first(c);next(c);};
    pendingEdit=std::move(change);
    PostMessageW(host,mapEvent,EditConfig,refreshNow);
}
void MapWindow::layoutChips(){
    if(!window || !prefs)return;
    vector<Chip> next;
    HDC dc=GetDC(window);
    auto old=SelectObject(dc,normal);
    auto wide=[&](int id,const wstring& title,const wchar_t* glyph){
        SIZE size{};
        GetTextExtentPoint32W(dc,title.c_str(),int(title.size()),&size);
        int w=title.empty()?px(28):std::min<int>(size.cx,px(150))+px(glyph || id==ViewLocal || id==ViewNational?38:22);
        if(id==ChipAI)w+=px(64); // Its star and switch.
        return w;
    };
    // Night and Full view hold the far right corner on every page.
    // A window too narrow for every chip keeps just the moon for Night.
    int x=0,limit=0;
    vector<Chip> ends;
    for(const bool tight:{false,true}){
        next.clear();
        bool fits=true;
        int corner=titleRight()-px(10);
        const wchar_t* moon=tight?L"":L"Night";
        const int fullWide=wide(ChipFull,L"Full view",L"\ue740"),nightWide=wide(ChipNight,moon,L"\ue708");
        const Chip fullChip{ChipFull,{corner-fullWide,px(8),corner,top-px(8)},L"Full view",L"\ue740",false,false};
        corner-=fullWide+px(4);
        const Chip nightChip{ChipNight,{corner-nightWide,px(8),corner,top-px(8)},moon,L"\ue708",night,false};
        corner-=nightWide+px(4);
        limit=raised?raised:corner;
        x=view.right+px(8);
        auto add=[&](int id,const wstring& title,const wchar_t* glyph=nullptr,bool active=false,bool changed=false){
            const int w=wide(id,title,glyph);
            if(x+w>limit-px(8))return fits=false;
            next.push_back({id,{x,px(8),x+w,top-px(8)},title,glyph,active,changed});
            x+=w+px(4);
            return true;
        };
        // AI comes first on every page. Always there, greyed until the model is,
        // so people know it exists.
        add(ChipAI,L"AI",L"",false,ai::installed() && prefs->aiEnabled);
        x+=px(4);
        if(news){
        }else if(readings){
            if(board)for(size_t i=0;i<board->layouts.size();++i){
                const auto& item=board->layouts[i];
                bool active=item.name==prefs->panelLayout;
                if(!add(ChipFirst+int(i),item.name,nullptr,active,active && board->differs(item.step)))break;
            }
            add(ChipAdd,L"",L"\ue710");
            add(ChipLock,prefs->panelsLocked?L"Locked":L"Lock",prefs->panelsLocked?L"\ue72e":L"\ue785",prefs->panelsLocked);
        }else{
            add(ViewLocal,L"Local",nullptr,showing(ViewLocal));
            add(ViewNational,L"National",nullptr,showing(ViewNational));
            add(ViewWorld,L"World",nullptr,showing(ViewWorld));
            x+=px(4);
            add(ChipReplay,L"Replay",L"\ue81c",manual.replayAt!=0);
        }
        ends={nightChip,fullChip};
        if(fits)break;
    }
    next.insert(next.end(),ends.begin(),ends.end());
    // The logo takes the room between the two ends, as near the middle as it
    // can. A narrow window keeps the dish, or nothing.
    const int low=x+px(6),high=limit-px(10),mark=px(36),dish=mark+px(12),
        named=mark+px(10)+int(logo::wordWidth(float(px(22))))+1+px(14);
    const RECT before=brandBox;
    brandBox={};
    for(const int w:{named,dish})if(high-low>=w){
        const int left=std::clamp((width-w)/2,low,high-w);
        brandBox={left,0,left+w,top};break;
    }
    SelectObject(dc,old);ReleaseDC(window,dc);
    if(ai::installed() && prefs->aiEnabled)SetTimer(window,AiTimer,140,nullptr); // The twinkle.
    bool same=next.size()==chips.size() && EqualRect(&before,&brandBox);
    for(size_t i=0;same && i<next.size();++i)
        same=next[i].id==chips[i].id && next[i].title==chips[i].title && next[i].active==chips[i].active &&
             next[i].changed==chips[i].changed && EqualRect(&next[i].box,&chips[i].box);
    if(same)return;
    chips=std::move(next);
    RECT bar{0,0,width,top};InvalidateRect(window,&bar,FALSE);
}
// The dish and the name, in dashes, in the room the layout keeps for them.
void MapWindow::drawBrand(HDC dc){
    if(IsRectEmpty(&brandBox))return;
    const float mark=float(px(36)),high=float(px(22)),gap=float(px(10)),x=float(brandBox.left+px(4));
    const auto now=GetTickCount64();
    if(!brandShownAt)brandShownAt=now;
    const bool moving=prefs && prefs->animate;
    const float rise=moving?std::min(1.f,float(now-brandShownAt)/1400):1;
    Gdiplus::Graphics g(dc);
    logo::dish(g,x,float((brandBox.bottom-int(mark))/2),mark,moving?now:0,rise);
    if(brandBox.right-brandBox.left>px(70))
        logo::word(g,x+mark+gap,float((brandBox.bottom-int(high))/2+px(1)),high,moving?now:0,rise);
    if(moving)SetTimer(window,BrandTimer,rise<1?30:80,nullptr);
}
void MapWindow::tickBrand(){
    if(!prefs || !prefs->animate || IsIconic(window) || !IsWindowVisible(window) || IsRectEmpty(&brandBox)){
        KillTimer(window,BrandTimer);return;
    }
    InvalidateRect(window,&brandBox,FALSE);
}
// A pixel star, the name and a track of short dashes that fills when the model
// may run, in the same hand as the odds chart.
void MapWindow::drawAiChip(HDC dc,const Chip& chip,bool hot){
    const bool here=ai::installed(),on=chip.changed;
    const RECT& r=chip.box;
    const int cy=(r.top+r.bottom)/2;
    const auto now=GetTickCount64();
    const float spent=aiFlippedAt?std::min(1.f,float(now-aiFlippedAt)/float(aiFlipTime)):1.f;
    const float eased=spent<.5f?2*spent*spent:1-2*(1-spent)*(1-spent);
    const float k=on?eased:here && spent<1?1-eased:0;
    const float a=float(r.left+px(47)),b=float(r.right-px(6));
    {
        using namespace Gdiplus;
        Graphics g(dc);
        aiStar(g,float(r.left+px(4)),float(cy-px(10)),float(px(20)),here && k>.5f,on && spent>=1?now:0);
        const float pitch=float(std::max(2,px(3))),dash=float(std::max(1,px(1))),row=float(std::max(3,px(4))),high=row*4;
        const int columns=int((b-a)/pitch);
        for(int i=0;i<columns;++i)for(int j=0;j<4;++j){
            const float at=float(i)/columns;
            const bool lit=at<k,front=spent<1 && here && std::abs(at-k)<.16f;
            unsigned v=unsigned(i+(lit?int(now/150):0))*2654435761u^unsigned(j)*2246822519u;v^=v>>13;v*=0x2c1b3c6du;v>>=24;
            Color ink=lit?(v>238?Color(255,228,212,255):Color(255-j*48,185,140,255)):
                          !here?Color(90,110,113,122):Color(hot?200:140,120,124,134);
            const float jump=front?float(int((v+now/40*37)%7)-3)*.8f:0;
            SolidBrush brush(ink);g.FillRectangle(&brush,a+i*pitch,cy-high/2+j*row+jump,dash,row-std::max(1.f,row*.25f));
        }
        // The knob is a block of pixels of its own.
        const float cell=float(std::max(2,px(3))),wide=cell*3,knob=a+(b-a-wide)*k;
        SolidBrush back(Color(255,0,0,0)),face(!here?Color(255,100,103,112):k>.5f?Color(255,228,212,255):Color(255,201,204,210));
        g.FillRectangle(&back,knob-1,cy-high/2-2,wide+2,high+4);
        for(int i=0;i<3;++i)for(int j=0;j<6;++j)
            g.FillRectangle(&face,knob+i*cell,cy-cell*3+j*cell,cell-1,cell-1);
        // A spray of fine pixels as it turns.
        if(spent<1 && here){
            const float swell=std::sin(spent*3.14159f);
            for(unsigned i=0;i<70;++i){
                unsigned v=i*2654435761u;v^=v>>13;v*=0x2c1b3c6du;v^=v>>16;
                const float out=(4+float(v%1000)/1000*px(22))*swell,turn=float((v>>10)%628)/100;
                const float size=float(std::max(1,px(1)))+((v>>20)&1);
                SolidBrush speck(Color(BYTE(230*swell),(v&64)?228:185,(v&64)?212:140,255));
                g.FillRectangle(&speck,knob+wide/2+std::cos(turn)*out*1.6f,cy+std::sin(turn)*out*.6f,size,size);
            }
        }
    }
    label(dc,normal,L"AI",{r.left+px(27),r.top,r.left+px(45),r.bottom},!here?RGB(100,103,112):on||hot?ink:muted);
}
// The switch animates while it turns, and its star twinkles while it is on.
void MapWindow::tickAi(){
    const bool turning=aiFlippedAt && GetTickCount64()-aiFlippedAt<aiFlipTime+40;
    for(const auto& chip:chips)if(chip.id==ChipAI && !IsIconic(window)){
        if(!turning && !chip.changed)break;
        RECT r=chip.box;InflateRect(&r,px(20),0);InvalidateRect(window,&r,FALSE);
        SetTimer(window,AiTimer,turning?16:140,nullptr);
        return;
    }
    KillTimer(window,AiTimer);
}
// What the switch does and what it costs. Memory was measured with the model loaded.
void MapWindow::drawAiTip(HDC dc){
    if(hover!=ChipAI || openMenu || !prefs)return;
    const Chip* chip=nullptr;
    for(const auto& c:chips)if(c.id==ChipAI)chip=&c;
    if(!chip)return;
    if(!ai::installed()){
        const int w=px(300),pad=px(12);
        const int x=std::max<int>(px(8),std::min<int>(chip->box.left,width-w-px(8)));
        RECT box{x,top+px(2),x+w,top+px(84)};
        pill(dc,box,px(9),RGB(96,82,140));InflateRect(&box,-1,-1);pill(dc,box,px(8),RGB(26,24,32));
        auto old=SelectObject(dc,normal);
        label(dc,bold,L"AI is optional",{x+pad,box.top+px(8),x+w-pad,box.top+px(26)},RGB(186,160,255));
        label(dc,normal,L"It needs the free model on this computer.",{x+pad,box.top+px(30),x+w-pad,box.top+px(48)},ink);
        label(dc,normal,L"Click to set it up in Settings \u2192 AI.",{x+pad,box.top+px(52),x+w-pad,box.top+px(70)},muted);
        SelectObject(dc,old);
        return;
    }
    const double disk=ai::status().disk/(1024.*1024.*1024.);
    const std::pair<const wchar_t*,wstring> parts[]{
        {L"ON",L"Writes the story summaries, explanations and the Right now box, all on this computer. Holds about 4\u20136 GB of memory and works in bursts of a few seconds. Memory is let go 2 minutes after it last ran. Nothing runs while the window is hidden."},
        {L"OFF",L"Stops the model and frees that memory at once. Everything else keeps working."+
                (disk>0?format(L" The %.1f GB download stays on disk.",disk):wstring())}};
    const int w=px(310),pad=px(12),inner=w-2*pad;
    auto old=SelectObject(dc,normal);
    SetBkMode(dc,TRANSPARENT);
    int heights[2]{},total=pad;
    for(int i=0;i<2;++i){
        RECT need{0,0,inner,0};
        DrawTextW(dc,parts[i].second.c_str(),-1,&need,DT_WORDBREAK|DT_NOPREFIX|DT_CALCRECT);
        heights[i]=need.bottom;total+=px(20)+need.bottom+px(8);
    }
    const int x=std::max<int>(px(8),std::min<int>(chip->box.left,width-w-px(8)));
    RECT box{x,top+px(2),x+w,top+px(2)+total+px(2)};
    pill(dc,box,px(9),RGB(96,82,140));
    InflateRect(&box,-1,-1);
    pill(dc,box,px(8),RGB(26,24,32));
    int y=box.top+pad-px(2);
    for(int i=0;i<2;++i){
        const bool now=(i==0)==prefs->aiEnabled;
        label(dc,bold,(wstring(L"AI ")+parts[i].first+(now?L"  \u00b7  now":L"")).c_str(),{x+pad,y,x+w-pad,y+px(18)},now?RGB(186,160,255):muted);
        y+=px(20);
        SelectObject(dc,normal);SetTextColor(dc,now?ink:text);
        RECT body{x+pad,y,x+w-pad,y+heights[i]};
        DrawTextW(dc,parts[i].second.c_str(),-1,&body,DT_WORDBREAK|DT_NOPREFIX);
        y+=heights[i]+px(8);
    }
    SelectObject(dc,old);
}
void MapWindow::drawChips(HDC dc){
    if(naming!=NotNaming){
        RECT box{};GetWindowRect(nameBox,&box);
        MapWindowPoints(nullptr,window,reinterpret_cast<POINT*>(&box),2);
        InflateRect(&box,px(8),px(3));
        pill(dc,box,px(7),RGB(79,79,82));
        InflateRect(&box,-1,-1);
        pill(dc,box,px(7),fieldColor);
        return;
    }
    int right=0;
    for(const auto& chip:chips){
        bool hot=hover==chip.id || (openMenu==ChipMenu && chip.id==(readings?ChipFirst+menuChip:int(ViewLocal))) ||
            (chip.id==ViewLocal && (hover==ChipPlaces || openMenu==ChipPlaces)) ||
            (chip.id==ViewNational && (hover==ChipCountries || openMenu==ChipCountries));
        if(chip.active || hot)pill(dc,chip.box,px(7),pressed==chip.id?selected:chip.active?RGB(56,53,57):over);
        RECT r=chip.box;
        auto color=chip.active || hot?ink:muted;
        if(chip.id==ChipAI){drawAiChip(dc,chip,hot);right=chip.box.right;continue;}
        if(chip.glyph){
            RECT mark{r.left,r.top,r.left+px(28),r.bottom};
            label(dc,icons,chip.glyph,mark,color,DT_CENTER);
            r.left+=px(26);r.right-=px(6);
            label(dc,normal,chip.title.c_str(),r,color);
        }else{
            InflateRect(&r,-px(8),0);
            if(chip.id==ViewLocal || chip.id==ViewNational){
                label(dc,icons,L"\ue70d",{chip.box.right-px(24),chip.box.top,chip.box.right-px(4),chip.box.bottom},color,DT_CENTER);
                r.right-=px(16);
            }
            label(dc,normal,chip.title.c_str(),r,color,DT_CENTER);
        }
        // A small dot: the panels have moved since this layout was saved.
        if(chip.changed && chip.id!=ChipAI)pill(dc,{chip.box.right-px(8),chip.box.top+px(4),chip.box.right-px(3),chip.box.top+px(9)},px(3),RGB(120,205,235));
        right=chip.box.right;
    }
    if(!notice.empty() && right)
        label(dc,normal,notice.c_str(),{right+px(10),0,width-px(150),top},RGB(255,180,120));
}
// Play back recorded aircraft, ships and trains, one minute per second.
RECT MapWindow::replayBar()const{
    auto plot=plotRect();
    int w=std::min<int>(px(620),plot.right-plot.left-px(24)),x=(plot.left+plot.right-w)/2;
    return {x,plot.bottom-px(84),x+w,plot.bottom-px(40)};
}
RECT MapWindow::satelliteBar()const{
    if(readings || news || !prefs->satelliteImage || manual.replayAt)return {};
    auto plot=plotRect();
    int w=std::min<int>(px(620),plot.right-plot.left-px(24)),x=(plot.left+plot.right-w)/2;
    if(w<px(330))return {};
    return {x,plot.bottom-px(78),x+w,plot.bottom-px(44)};
}
// Which day the picture under the map is from, with a way to step back.
void MapWindow::drawSatellite(HDC dc){
    const RECT bar=satelliteBar();
    fill(dc,bar,RGB(54,54,56));
    fill(dc,{bar.left+1,bar.top+1,bar.right-1,bar.bottom-1},RGB(8,8,10));
    auto cell=[&](int left,int right,const wstring& words,COLORREF color){
        label(dc,normal,words.c_str(),{left,bar.top,right,bar.bottom},color,DT_CENTER);
    };
    const auto wanted=pictureDay(utcSeconds(),manual.skyBack),shown=map.image.picks.skyDay;
    const bool narrow=bar.right-bar.left<px(480);
    cell(bar.left,bar.left+px(40),L"◀",manual.skyBack<60?ink:muted);
    cell(bar.left+px(40),bar.right-px(146),
         shown==wanted?(narrow?shown:L"Satellite picture taken "+shown+L" · not live")
         :pictureFailed(wanted)?(narrow?L"No "+wanted:L"No picture of "+wanted+L" yet · will try again")
                      :(narrow?L"Loading "+wanted:L"Loading the picture of "+wanted+L"…"),ink);
    cell(bar.right-px(146),bar.right-px(106),L"▶",manual.skyBack>0?ink:muted);
    cell(bar.right-px(106),bar.right-px(34),L"Home",ink);
    cell(bar.right-px(34),bar.right,L"✕",ink);
}
void MapWindow::startReplay(bool on){
    if(on==(manual.replayAt!=0))return;
    const Tick now=utcSeconds();
    if(on){
        // Begin at the oldest recorded moment and roll forward.
        replayClock=double(history.replay.first(now));
        manual.replayAt=Tick(replayClock);
        playReplay(now-manual.replayAt>30);
    }else{
        KillTimer(window,ReplayTimer);
        replayRunning=scrubbing=false;manual.replayAt=0;manual.past.reset();
    }
    layoutChips();
    InvalidateRect(window,&area,FALSE);
    PostMessageW(host,mapEvent,RedrawMap,0);
}
void MapWindow::playReplay(bool on){
    if(!manual.replayAt)return;
    const Tick now=utcSeconds();
    if(on && manual.replayAt+5>=now)replayClock=double(history.replay.first(now));
    replayRunning=on;replayTick=GetTickCount64();
    if(on)SetTimer(window,ReplayTimer,33,nullptr);
    else KillTimer(window,ReplayTimer);
    auto bar=replayBar();InvalidateRect(window,&bar,FALSE);
}
void MapWindow::tickReplay(){
    if(!manual.replayAt || !replayRunning || readings || IsIconic(window)){KillTimer(window,ReplayTimer);replayRunning=false;return;}
    auto tick=GetTickCount64();
    // The whole recording plays in about a minute. A short one plays slower,
    // so it is not over before anyone has looked at it.
    const Tick now=utcSeconds();
    const double recorded=double(now-history.replay.first(now));
    replayClock+=(tick-replayTick)*.001*std::max(std::clamp(recorded/20,4.,60.),recorded/60);replayTick=tick;
    if(replayClock>=double(now)){replayClock=double(now);playReplay(false);} // Wait here. Play starts over.
    manual.replayAt=Tick(replayClock);
    PostMessageW(host,mapEvent,RedrawMap,0);
}
void MapWindow::scrubReplay(int x){
    auto bar=replayBar();
    const int left=bar.left+px(52),right=bar.right-px(196);
    const Tick now=utcSeconds(),first=history.replay.first(now);
    double f=std::clamp(double(x-left)/std::max(1,right-left),0.,1.);
    replayClock=double(first)+f*double(now-first);
    manual.replayAt=std::max<Tick>(1,Tick(replayClock));
    InvalidateRect(window,&bar,FALSE);
    PostMessageW(host,mapEvent,RedrawMap,0);
}
void MapWindow::replayFrame(){
    if(manual.replayAt)manual.past=history.replay.at(manual.replayAt);
    else manual.past.reset();
}
void MapWindow::drawReplay(HDC dc){
    auto bar=replayBar();
    pill(dc,bar,px(10),RGB(79,79,82));
    RECT inside=bar;InflateRect(&inside,-1,-1);
    pill(dc,inside,px(9),RGB(26,27,31));
    const Tick now=utcSeconds(),first=history.replay.first(now);
    label(dc,icons,replayRunning?L"\ue769":L"\ue768",{bar.left+px(6),bar.top,bar.left+px(42),bar.bottom},hover==ReplayPlay?ink:text,DT_CENTER);
    label(dc,icons,L"\ue711",{bar.right-px(38),bar.top,bar.right-px(6),bar.bottom},hover==ReplayClose?ink:muted,DT_CENTER);
    if(now<first+30){
        label(dc,normal,L"Nothing recorded yet. Replay fills up while the app runs.",{bar.left+px(52),bar.top,bar.right-px(44),bar.bottom},muted);
        return;
    }
    const int left=bar.left+px(52),right=bar.right-px(196),y=(bar.top+bar.bottom)/2;
    double f=std::clamp((double(manual.replayAt)-double(first))/double(now-first),0.,1.);
    int knob=left+int(f*(right-left)+.5),r=px(scrubbing || hover==ReplayTrack?7:6);
    pill(dc,{left,y-px(2),right,y+px(2)},px(2),RGB(72,72,75));
    if(knob>left)pill(dc,{left,y-px(2),knob,y+px(2)},px(2),RGB(120,205,235));
    pill(dc,{knob-r,y-r,knob+r,y+r},r,ink);
    unsigned ago=unsigned((now-std::min(now,manual.replayAt))/60);
    auto when=prefs->timeLabel(manual.replayAt)+(ago>=60?format(L"  ·  %u h %u min ago",ago/60,ago%60):ago?format(L"  ·  %u min ago",ago):wstring(L"  ·  now"));
    label(dc,normal,when.c_str(),{right+px(14),bar.top,bar.right-px(40),bar.bottom},ink);
}
// Go to a layout's density and readings. Panels then glide to their places.
void MapWindow::useStep(const std::vector<int>& on,int wanted){
    if(wanted>=10 && wanted<=maxDensity)panelDensity=wanted;
    edit([on,value=panelDensity](Config& c){
        c.panelDensity=value;
        showReadings(c,on);
    },true);
}
void MapWindow::openLayout(size_t index){
    if(!board || index>=board->layouts.size())return;
    auto chosen=board->layouts[index];
    board->apply(chosen.step,*prefs);
    edit([name=chosen.name](Config& c){c.panelLayout=name;});
    useStep(chosen.step.on,chosen.step.density);
}
// Settings asked to arrange the screen saver. It gets a layout of its own, so
// the Dashboard someone has built up is still there under its name.
void MapWindow::editSaver(){
    if(!window || !prefs)return;
    if(news || !readings)act(ReadingsPage);
    if(!board)board=std::make_shared<PanelBoard>();
    const wstring name=saverLayoutName;
    if(prefs->panelLayout!=name || !board->layout(name)){
        auto now=board->current(*prefs);
        if(now.slots.empty() || now.columns<8){notice=L"The Dashboard is still loading. Try again in a moment.";return;}
        auto open=board->layout(prefs->panelLayout);
        const bool kept=open && board->matches(open->step,*prefs),fresh=!board->layout(name);
        if(board->layouts.size()+!kept+fresh>PanelBoard::maxLayouts){notice=L"Delete a layout first. 10 is the most.";return;}
        if(!kept){
            wstring spare=L"My Dashboard";
            for(int i=2;board->layout(spare);++i)spare=L"My Dashboard "+std::to_wstring(i);
            board->layouts.push_back({spare,now});
        }
        if(fresh){
            auto source=board->layout(prefs->screenSaver.layout);
            auto step=source?source->step:now;
            board->layouts.push_back({name,std::move(step)});
        }
        if((!kept || fresh) && !board->saveLayouts()){notice=L"Could not save that layout";return;}
        for(size_t i=0;i<board->layouts.size();++i)if(board->layouts[i].name==name){openLayout(i);break;}
    }
    edit([name](Config& c){
        c.panelsLocked=false;
        c.screenSaver.dashboard=true;c.screenSaver.fullMap=false;c.screenSaver.layout=name;
    },true);
    notice=L"Editing the screen saver. Changes save by themselves.";
}
void MapWindow::openPlace(size_t index){
    if(index>=prefs->places.size())return;
    const auto item=prefs->places[index];
    if(item.miles>WorldMap::widest){openView(ViewWorld);return;}
    const auto& plot=map.image.picks.plot;
    fly(item.place,std::clamp(item.miles,1.,ManualMap::limit(std::max<LONG>(1,plot.right-plot.left),std::max<LONG>(1,plot.bottom-plot.top))),item.place);
}
LRESULT CALLBACK MapWindow::nameControl(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR,DWORD_PTR data){
    auto& self=*reinterpret_cast<MapWindow*>(data);
    if(msg==WM_KEYDOWN){
        if(wp==VK_RETURN || wp==VK_ESCAPE){self.endNaming(wp==VK_RETURN);return 0;}
        if(wp=='A' && (GetKeyState(VK_CONTROL)&0x8000)){SendMessageW(hwnd,EM_SETSEL,0,-1);return 0;}
    }
    if(msg==WM_CHAR && (wp==VK_RETURN || wp==VK_ESCAPE || wp==VK_TAB || wp==1))return 0;
    return DefSubclassProc(hwnd,msg,wp,lp);
}
void MapWindow::beginNaming(Naming what,const wstring& value,const wchar_t* hint){
    stopSearch();dismiss();
    naming=what;notice.clear();
    int left=view.right+px(24);
    SendMessageW(nameBox,WM_SETFONT,WPARAM(normal),FALSE);
    SendMessageW(nameBox,EM_SETLIMITTEXT,what==NewList?300:what==NewQuestion||what==NewWatch||what==NewWords?199:40,0);
    SetWindowTextW(nameBox,value.c_str());
    SendMessageW(nameBox,EM_SETCUEBANNER,TRUE,LPARAM(hint));
    SetWindowPos(nameBox,HWND_TOP,left,px(9),std::max(px(60),std::min(px(250),titleRight()-px(32)-left)),top-px(17),SWP_SHOWWINDOW);
    SendMessageW(nameBox,EM_SETSEL,0,-1);
    SetFocus(nameBox);
    RECT bar{0,0,width,top};InvalidateRect(window,&bar,FALSE);
}
void MapWindow::endNaming(bool accept){
    if(naming==NotNaming)return;
    const auto what=std::exchange(naming,NotNaming);
    wchar_t text[301]{};
    GetWindowTextW(nameBox,text,what==NewList?301:what==NewQuestion||what==NewWatch||what==NewWords?200:64);
    ShowWindow(nameBox,SW_HIDE);
    if(GetFocus()==nameBox)SetFocus(window);
    RECT bar{0,0,width,top};InvalidateRect(window,&bar,FALSE);
    wstring name(text);
    for(auto& ch:name)if(ch<32)ch=L' ';
    name.erase(0,std::min(name.find_first_not_of(L' '),name.size()));
    while(!name.empty() && name.back()==L' ')name.pop_back();
    // An area is kept even if it is not named; a note without words is nothing.
    if(what==NewArea){
        auto area=std::move(pendingArea);pendingArea={};
        if(accept && !name.empty())area.name=name.substr(0,40);
        if(area.points.size()>=3)edit([area](Config& c){if(c.drawings.size()<20)c.drawings.push_back(area);},true);
        return;
    }
    if(what==NewNote){
        if(accept && !name.empty() && !manual.shape.empty()){
            const MapNote note{float(manual.shape[0].lat),float(manual.shape[0].lon),name};
            edit([note](Config& c){if(c.notes.size()<60)c.notes.push_back(note);},true);
        }
        manual.shape.clear();manual.noting=false;
        PostMessageW(host,mapEvent,RedrawMap,0);
        return;
    }
    // No words means none are wanted any more.
    if(what==NewWords){
        if(accept){edit([words=name.substr(0,120)](Config& c){c.alertWords=words;},true);if(news)drawWire();}
        return;
    }
    if(!accept || name.empty())return;
    if(what==NewList){
        wstring why;
        const auto address=sourceAddress(name,&why);
        if(address.empty())notice=why;
        else{
            Config trial=prefs?*prefs:Config{};
            if(!addSource(trial,address))notice=L"Eight sources of your own is the most. Remove one in Settings";
            else{
                edit([address](Config& c){addSource(c,address);},true);
                notice=L"Added "+sourceName(address)+L". Manage it in Settings, Sources";
            }
        }
        if(news)drawWire();
        return;
    }
    if(what==NewCountry){pickCountry(name);layoutChips();return;}
    if(what==NewQuestion || what==NewWatch){
        if(wire){
            if(what==NewQuestion)wire->question(name);else wire->watchSentence(name,*prefs);
            if(news)drawWire();
        }
        return;
    }
    if(what==NewTrend){
        const auto code=trendCode(name);
        if(code.empty())notice=L"No country or US state called "+name;
        else if(prefs->trendPlaces.size()>=8)notice=L"Remove a place first. 8 is the most.";
        else{
            if(wire){wire->searchCountry=code;wire->searchDue=0;}
            edit([code](Config& c){
                if(std::find(c.trendPlaces.begin(),c.trendPlaces.end(),code)==c.trendPlaces.end())c.trendPlaces.push_back(code);
            },true);
        }
        layoutChips();
        if(news)drawWire();
        return;
    }
    const size_t index=size_t(std::max(0,menuChip));
    switch(what){
    case NewLayout:
        if(board && board->store(name,*prefs))edit([name](Config& c){c.panelLayout=name;},true);
        else notice=L"Could not save that layout";
        break;
    case LayoutName:
        if(board && index<board->layouts.size() && (!board->layout(name) || board->layouts[index].name==name)){
            auto before=std::exchange(board->layouts[index].name,name);
            board->saveLayouts();
            edit([before,name](Config& c){
                for(auto* used:{&c.panelLayout,&c.screenSaver.layout,&c.layout})if(*used==before)*used=name;
            },true);
        }else notice=L"That name is already used";
        break;
    case NewView:{
        SavedPlace item{location.valid()?location:prefs->place,manual.miles};
        item.place.name=name;
        if(prefs->places.size()>=12)notice=L"Remove a place first. 12 is the most.";
        else edit([item](Config& c){c.places.push_back(item);},true);
        break;
    }
    case PlaceName:
        edit([index,name](Config& c){if(index<c.places.size())c.places[index].place.name=name;},true);
        break;
    case NewCity:
        if(prefs->places.size()>=12){notice=L"Remove a place first. 12 is the most.";break;}
        if(cityLookup.valid())break;
        notice=L"Looking up "+name+L"…";
        cityLookup=std::async(std::launch::async,searchPlaces,name,prefs->language,true);
        SetTimer(window,CityTimer,60,nullptr);
        break;
    case NewArea:case NewNote:case NotNaming:break;
    }
    layoutChips();
}
void MapWindow::checkCity(){
    if(!cityLookup.valid()){KillTimer(window,CityTimer);return;}
    if(cityLookup.wait_for(std::chrono::seconds(0))!=std::future_status::ready)return;
    KillTimer(window,CityTimer);
    Report found;
    try{found=cityLookup.get();}catch(...){}
    RECT bar{0,0,width,top};InvalidateRect(window,&bar,FALSE);
    if(found.matches.empty()){notice=L"No city found with that name";return;}
    notice.clear();
    SavedPlace item{found.matches.front(),60};
    const size_t index=prefs->places.size();
    edit([item](Config& c){if(c.places.size()<12)c.places.push_back(item);},true);
    // Go there once the settings have the new place.
    if(!readings)PostMessageW(window,openPlaceMessage,index,0);
}
void MapWindow::chipCommand(int command){
    const size_t index=size_t(std::max(0,menuChip));
    notice.clear();
    switch(command){
    case ToggleLock:act(ChipLock);break;
    case ToggleBlack:edit([](Config& c){c.blackMap=!c.blackMap;},true);break;
    case ToggleInfo:edit([](Config& c){c.mapInfo=!c.mapInfo;},true);break;
    case ToggleClocks:edit([](Config& c){
            const bool on=!c.timeEnabled();
            for(auto id:{Clock,Uptime,LocalDate})c.setReading(id,on);
        },true);break;
    case ToggleWorldStrip:edit([](Config& c){c.worldStrip=!c.worldStrip;},true);break;
    case CompactAll:case ExpandAll:case TidyPanels:case PanelCompact:{
        if(!board)break;
        if(command==TidyPanels)board->tidy();
        else if(command!=PanelCompact)board->setCompact(-1,command==CompactAll);
        else if(auto t=board->tile(panelKey))board->setCompact(panelKey,!t->slot.compact);
        PostMessageW(host,mapEvent,RedrawMap,0);
        break;
    }
    case PanelReset:if(board && board->reset(panelKey))animatePanels();break;
    case PanelOff:
        if(auto t=board?board->tile(panelKey):nullptr)PostMessageW(host,mapEvent,ChangeReading,t->panel.focus);
        break;
    case ToggleLog:edit([](Config& c){c.mapLog=!c.mapLog;},true);break;
    case ToggleTidy:edit([](Config& c){c.tidyMap=!c.tidyMap;},true);break;
    case ToggleNight:
        // The button always does what it shows, even while following the sun.
        edit([on=!night](Config& c){c.nightAuto=false;c.nightMode=on;},true);break;
    case ToggleNightAuto:edit([](Config& c){c.nightAuto=!c.nightAuto;c.nightMode=false;},true);break;
    case ToggleNightRed:edit([](Config& c){c.nightRed=!c.nightRed;},true);break;
    case ToggleFull:toggleFull();return;
    case ToggleSatellite:edit([](Config& c){c.satelliteImage=!c.satelliteImage;},true);break;
    case ShowGlobe:
        wire->show(Wire::GlobeView);showNews(true);layout();drawWire();InvalidateRect(window,nullptr,FALSE);
        return;
    case ToggleDraw:startDrawing(!manual.drawing);break;
    case ToggleNote:{
        const bool on=!manual.noting;
        manual.measuring=manual.drawing=false;manual.measure.clear();manual.shape.clear();manual.noting=on;
        PostMessageW(host,mapEvent,RedrawMap,0);
        break;
    }
    case ClearDrawings:
        if(MessageBoxW(window,L"Remove every area and note from the map?",L"INTMON",MB_YESNO|MB_ICONWARNING)==IDYES)
            edit([](Config& c){c.drawings.clear();c.notes.clear();},true);
        break;
    case ToggleMeasure:case ToggleCircle:{
        // Both use the same points. Choosing the other one switches over.
        const bool circle=command==ToggleCircle;
        manual.drawing=manual.noting=false;manual.shape.clear();
        manual.measuring=!(manual.measuring && manual.radial==circle);
        manual.radial=circle && manual.measuring;manual.reaching=false;manual.measure.clear();
        PostMessageW(host,mapEvent,RedrawMap,0);
        break;
    }
    case SaveLayout:
        if(!board || board->layouts.size()>=PanelBoard::maxLayouts){notice=L"Delete a layout first. 10 is the most.";break;}
        beginNaming(NewLayout,{},L"Name this layout, then press Enter");
        return;
    case UpdateLayout:
        if(board && index<board->layouts.size()){
            auto name=board->layouts[index].name;
            if(board->store(name,*prefs))edit([name](Config& c){c.panelLayout=name;},true);
            else notice=L"Could not save that layout";
        }
        break;
    case RenameLayout:
        if(board && index<board->layouts.size())beginNaming(LayoutName,board->layouts[index].name,L"New name");
        return;
    case DeleteLayout:
        if(board && index<board->layouts.size()){
            // Asked first: a saved layout cannot be brought back.
            auto question=L"Delete the saved layout \""+board->layouts[index].name+L"\"? The panels on screen stay where they are.";
            if(MessageBoxW(window,question.c_str(),L"Delete layout",MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)!=IDYES)break;
            board->layouts.erase(board->layouts.begin()+index);
            board->saveLayouts();
            edit([](Config& c){if(c.panelLayout.empty())c.panelLayout=L"-";});
        }
        break;
    case SaveView:beginNaming(NewView,(location.valid()?location:prefs->place).name,L"Name this view, then press Enter");return;
    case FindCity:beginNaming(NewCity,{},L"City name, then press Enter");return;
    case AddCountry:beginNaming(NewCountry,{},L"Country name, then press Enter");return;
    case RemoveCountry:pickCountry(prefs->country,true);return;
    case UpdatePlace:{
        SavedPlace item{location.valid()?location:prefs->place,manual.miles};
        edit([item,index](Config& c){
            if(index>=c.places.size())return;
            auto name=c.places[index].place.name;
            c.places[index]=item;c.places[index].place.name=name;
        },true);
        break;
    }
    case RenamePlace:if(index<prefs->places.size())beginNaming(PlaceName,prefs->places[index].place.name,L"New name");return;
    case DeletePlace:edit([index](Config& c){if(index<c.places.size())c.places.erase(c.places.begin()+index);},true);break;
    }
    layoutChips();
    RECT bar{0,0,width,top};InvalidateRect(window,&bar,FALSE);
}
