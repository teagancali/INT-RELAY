// Custom build: breaking events on the Newswire, and the X list beside them.
// Included by wire.cpp.
namespace {
bool quietNow(const Config& c){
    if(!c.alertQuiet)return false;
    const auto t=blocks::localNow();
    return t.tm_hour>=22 || t.tm_hour<7;
}
COLORREF levelColor(breaking::Level level){
    return level==breaking::Level::War?red:level==breaking::Level::Alert?RGB(255,124,92):amber;
}
const wchar_t* levelWord(breaking::Level level){
    return level==breaking::Level::War?L"WAR ALERT":level==breaking::Level::Alert?L"ALERT":L"WATCH";
}
vector<wstring> sourcesOn(const Config& c){
    vector<wstring> out;
    if(!c.osint)return out;
    if(c.houseOn && *houseList)out.push_back(houseList);
    for(const auto& source:c.sources)if(source.on)out.push_back(source.address);
    return out;
}
COLORREF dimmed(COLORREF c,int percent){return RGB(GetRValue(c)*percent/100,GetGValue(c)*percent/100,GetBValue(c)*percent/100);}

}
int Wire::blockWidth(const wstring& s,int cell){return blocks::width(upperCase(s),cell);}
int Wire::blockText(const wstring& s,int x,int y,int cell,COLORREF color){return blocks::text(page,s,x,y,cell,color);}
void Wire::arrived(const wstring& key){
    if(appeared.size()>3000)appeared.clear();
    const auto now=GetTickCount64();
    if(appeared.emplace(key,now).second)lastCame=now;
}
float Wire::deciphered(const wstring& key) const{
    const auto found=appeared.find(key);
    return found==appeared.end()?1.f:std::min(1.f,float(GetTickCount64()-found->second)/decodeMillis);
}
// One line, the part still to be read in green.
void Wire::decrypt(HFONT font,const wstring& key,const wstring& words,int x,int y,int w,int h,COLORREF ink,bool animate){
    const float p=animate?deciphered(key):1.f;
    if(p>=1){text(font,words,x,y,w,h,ink);return;}
    const size_t done=size_t(words.size()*p);
    const auto mixed=blocks::scrambled(words,done,GetTickCount64()/45);
    text(font,mixed,x,y,w,h,green);
    SIZE part{};SelectObject(page,font);GetTextExtentPoint32W(page,words.c_str(),int(done),&part);
    const int saved=SaveDC(page);
    IntersectClipRect(page,x,y,x+std::min<int>(w,part.cx),y+h);
    text(font,mixed,x,y,w,h,ink);
    RestoreDC(page,saved);
}
void Wire::light(const RECT& r,COLORREF color){
    lightRect=r;lightColor=color;
    blocks::beacon(page,(r.left+r.right)/2,(r.top+r.bottom)/2,std::max(2,int(r.right-r.left)/7),color,GetTickCount64());
}
bool Wire::spinLight(){
    if(!page || card.open || (IsRectEmpty(&lightRect) && IsRectEmpty(&paceRect)))return false;
    if(!IsRectEmpty(&lightRect))light(lightRect,lightColor);
    if(!IsRectEmpty(&paceRect)){drawing=-1;paceChart();}
    if(!IsRectEmpty(&dotRect))fill(dotRect,GetTickCount64()/600%2?green:RGB(30,92,58));
    GdiFlush();
    return true;
}
// A thin frame, like a terminal window's.
void Wire::frame(const RECT& r,COLORREF color){
    fill({r.left,r.top,r.right,r.top+1},color);fill({r.left,r.bottom-1,r.right,r.bottom},color);
    fill({r.left,r.top,r.left+1,r.bottom},color);fill({r.right-1,r.top,r.right,r.bottom},color);
}
// A row of squares, lit up to the value.
void Wire::meter(const RECT& r,int value,int most,COLORREF color){
    const int pitch=px(10),wide=px(8),count=std::max(1,int(r.right-r.left)/pitch);
    const int lit=value<=0?0:std::max(1,std::min(count,value*count/std::max(1,most)));
    for(int i=0;i<count;++i){
        const int x=r.left+i*pitch;
        fill({x,r.top,x+wide,r.bottom},i<lit?color:RGB(27,29,34));
    }
}
// Flat columns.
void Wire::columns(const RECT& r,const vector<int>& values,COLORREF color){
    if(values.empty())return;
    const int n=int(values.size()),wide=r.right-r.left,high=r.bottom-r.top;
    int most=1;for(int v:values)most=std::max(most,v);
    for(int i=0;i<n;++i){
        const int x=r.left+i*wide/n,next=r.left+(i+1)*wide/n;
        const int dash=std::max(2,next-x-px(2));
        fill({x,r.bottom-std::max(values[i]*high/most,px(2)),x+dash,r.bottom},values[i]?color:RGB(27,29,34));
    }
}
bool Wire::breakingStep(const Config& c,bool visible){
    const auto utc=utcSeconds();
    bool changed=false;
    const auto wanted=sourcesOn(c);
    wstring key;
    for(const auto& a:wanted)key+=a+L"\n";
    // Something newer than everything already there; the first load is not news.
    const auto newer=[](const vector<WirePost>& next,const vector<WirePost>& had){return !had.empty() && next.front().utc>had.front().utc;};
    const auto isWanted=[&](const wstring& a){return std::find(wanted.begin(),wanted.end(),a)!=wanted.end();};
    const auto gather=[&]{
        posts.clear();
        for(const auto& a:wanted)if(const auto at=kept.find(a);at!=kept.end())posts.insert(posts.end(),at->second.posts.begin(),at->second.posts.end());
        std::stable_sort(posts.begin(),posts.end(),[](const WirePost& a,const WirePost& b){return a.utc>b.utc;});
        if(posts.size()>200)posts.resize(200);
        postsFailed=posts.empty() && !wanted.empty() && std::all_of(wanted.begin(),wanted.end(),[&](const auto& a){return silent.count(a)>0;});
        postsLate=std::any_of(wanted.begin(),wanted.end(),[&](const auto& a){return silent.count(a)>0;});
        postsAt=0;
        for(const auto& a:wanted)if(const auto at=kept.find(a);at!=kept.end())postsAt=std::max(postsAt,at->second.read);
    };
    if(postsFile.empty()){
        // What was there last time shows at once, and counts as read then.
        postsFile=settingsPath(true);
        postsFile=postsFile.substr(0,postsFile.find_last_of(L"\\/")+1)+L"osintwire.json";
        kept=loadPosts(postsFile);
        for(const auto& [address,source]:kept){
            if(source.read<=utc && source.read+60>utc){
                sourceDue[address]=source.read+(address.rfind(L"https://",0)!=0?xSpacing:120);
            }
            for(const auto& p:source.posts)arrived(p.link);
        }
        // Closing and opening again must not spend X's limit any faster.
        if(FILE* f=_wfopen((postsFile+L".read").c_str(),L"rb")){
            char text[32]{};
            const auto got=fread(text,1,sizeof(text)-1,f);fclose(f);
            const Tick last=got?Tick(std::strtoll(text,nullptr,10)):0;
            if(last>0 && last<=utc)xDue=last+xSpacing;
        }
        postsFor=L"?";
    }
    if(postsFor!=key){
        postsFor=key;
        // A source that was removed takes its posts with it. One switched off keeps them.
        for(auto it=kept.begin();it!=kept.end();){
            const bool known=it->first==houseList || std::any_of(c.sources.begin(),c.sources.end(),[&](const auto& s){return s.address==it->first;});
            it=known?std::next(it):kept.erase(it);
        }
        gather();
        osintLines.clear();osintHeld.clear();osintPaused=false;changed=true;
    }
    bool fresh=false;
    if(ready(postsTask)){
        SourceReply reply;
        try{reply=postsTask.get();}catch(...){}
        auto& next=reply.posts;
        const auto& from=postsTaskFor;
        const bool x=from.rfind(L"https://",0)!=0,failed=!reply.answered;
        if(isWanted(from)){
            // A refusal keeps what was already there.
            if(!failed){
                // The first reading after opening is not news.
                if(!heard.insert(from).second && !next.empty())fresh|=newer(next,kept[from].posts);
                for(const auto& n:next)arrived(n.link);
                kept[from]={utc,std::move(next)};silent.erase(from);misses[from]=0;
                savePosts(postsFile,kept);
                sourceDue[from]=utc+(x?(from==houseList?xSpacing:120):120);
            }else{
                // One lost reading is retried at once, then less and less often.
                const int n=std::min(++misses[from],4);
                if(n>1)silent.insert(from);
                sourceDue[from]=utc+std::min((x?unsigned(xSpacing):60u)<<(n-1),x?300u:600u);
            }
            gather();
            if(!failed)note(L"OSINTWIRE",format(L"%d posts",int(posts.size())));
            changed=true;
        }
    }
    // With the sound on the posts are read even with the page out of sight.
    const bool listening=visible || c.postSound;
    if(listening && !postsTask.valid()){
        const auto next=pickSource(wanted,sourceDue,xDue,xExtra,utc);
        if(!next.empty()){
            if(next.rfind(L"https://",0)!=0){
                xDue=utc+xSpacing;xExtra=next!=houseList;
                if(FILE* f=_wfopen((postsFile+L".read").c_str(),L"wb")){
                    const auto text=std::to_string(utc);
                    fwrite(text.data(),1,text.size(),f);fclose(f);
                }
            }
            sourceDue[next]=utc+600;
            try{postsTaskFor=next;postsTask=std::async(std::launch::async,fetchSource,next);}catch(...){}
        }
    }
    if(!(c.osint && c.situation) && (!feed.empty() || liveDue)){feed.clear();liveAt=liveDue=0;changed=true;}
    if(ready(liveTask)){
        vector<WirePost> next;
        try{next=liveTask.get();}catch(...){}
        if(c.osint && c.situation && !next.empty()){fresh|=newer(next,feed);for(const auto& n:next)arrived(n.link);feed=std::move(next);liveAt=utc;}
        if(c.osint && c.situation){liveDue=utc+60;changed=true;}
    }
    if(listening && c.osint && c.situation && !liveTask.valid() && utc>=liveDue){
        liveDue=utc+600;
        try{liveTask=std::async(std::launch::async,fetchLiveReports);}catch(...){}
    }
    if(fresh && c.postSound && !quietNow(c))sound(10);
    if(utc<breakingDue)return changed;
    breakingDue=utc+15;
    vector<breaking::Headline> all;
    if(c.alertKinds || !c.alertWords.empty()){
        all.reserve(items.size());
        for(const auto& item:items)all.push_back({sources[item.source].name,item.story.title,item.story.link,item.story.utc,
                                                 item.topic==Nation?1:item.topic==Local?2:0});
    }
    const bool had=!incidents.empty();
    incidents=breaking::find(all,utc,{c.alertKinds,c.alertWords});
    changed|=had || !incidents.empty();
    for(auto it=dismissed.begin();it!=dismissed.end();){
        const bool still=std::any_of(incidents.begin(),incidents.end(),[&](const auto& i){return i.theatre==it->first;});
        it=still?std::next(it):dismissed.erase(it);
    }
    if(!settled)return changed; // Half the feeds in is not a picture yet.
    const auto news=alarm.news(incidents,utc);
    if(news.empty() || utc<c.alertSnooze)return changed;
    signal=true;
    if(quietNow(c))return changed;
    const auto& first=*news.front();
    popup=Alarm{int(first.level),levelWord(first.level),breaking::theatreName(first.theatre),breaking::detail(first),
                first.reports.empty()?wstring():first.reports.front().title,first.theatre,first.outlets};
    // The card shows the headline on its own line.
    if(const auto cut=popup->detail.find(L". ");cut!=wstring::npos)popup->detail.resize(cut);
    // Its squares already say how many.
    if(const auto cut=popup->detail.find(L": ");cut!=wstring::npos)popup->detail.erase(0,cut+2);
    if(c.alertSound)sound(first.level==breaking::Level::War?5:first.theatre==breaking::national?6:
                        first.theatre==breaking::local?7:4);
    return changed;
}
const breaking::Incident* Wire::urgent(const Config& c)const{
    if(utcSeconds()<c.alertSnooze)return nullptr;
    for(const auto& i:incidents){
        if(i.level<breaking::Level::Alert)continue;
        const auto gone=dismissed.find(i.theatre);
        if(gone==dismissed.end() || int(i.level)>gone->second)return &i;
    }
    return nullptr;
}
void Wire::breakingBanner(const breaking::Incident& i,const RECT& r){
    const COLORREF color=levelColor(i.level),ground=RGB(8,9,11);
    fill(r,ground);frame(r,color);
    fill({r.left,r.top,r.right,r.top+px(22)},color);
    const wstring head=format(L"INTMON // %ls // %ls",levelWord(i.level),upperCase(breaking::theatreName(i.theatre)).c_str()),
                  said=L"> "+(i.reports.empty()?breaking::detail(i):i.reports.front().title),key=L"banner "+said;
    arrived(key);
    decrypt(strong,key,head,r.left+px(12),r.top+px(3),r.right-r.left-px(24),px(16),ground,animate);
    const bool stacked=r.bottom-r.top>px(80);
    const int x=r.left+px(12),right=r.right-px(stacked?58:362);
    decrypt(prose,key,said,x,r.top+px(28),right-x,px(19),bright,animate);
    decrypt(mono,key,breaking::detail(i).substr(0,breaking::detail(i).find(L". ")),x,r.top+px(48),right-x,px(16),quiet,animate);
    light({r.right-px(44),r.top+px(28),r.right-px(9),r.top+px(63)},color);
    const int theatre=i.theatre,level=int(i.level),y=r.top+px(stacked?69:34);
    int bx=button(stacked?x:right+px(8),y,L"OPEN",true,color,[this,theatre]{opened=theatre;show(BreakingView);})+px(8);
    bx=button(bx,y,L"SNOOZE 1H",false,bright,[this]{
        change=[until=utcSeconds()+3600](Config& k){if(k.alertSound)sound(9);k.alertSnooze=until;};
    })+px(8);
    button(bx,y,L"DISMISS",false,bright,[this,theatre,level]{dismissed[theatre]=level;sound(8);});
}
void Wire::postsPane(const RECT& all,const Config& c){
    const auto utc=utcSeconds();
    const bool wanted=c.osint;
    // Both sources in one list, newest first.
    vector<const WirePost*> list;
    for(const auto& p:posts)list.push_back(&p);
    for(const auto& p:feed)list.push_back(&p);
    std::stable_sort(list.begin(),list.end(),[](const WirePost* a,const WirePost* b){return a->utc>b->utc;});
    const Tick at=std::max(postsAt,liveAt);
    auto r=frame(Posts,all,L"OSINTWIRE",!wanted?wstring():postsFailed || postsLate?wstring(L"PART OF IT IS NOT ANSWERING"):
                 list.empty()?wstring(L"READING…"):L"UNVERIFIED  ·  "+upperCase(ago(at,utc))+L" AGO",amber);
    const int x=r.left+px(9),w=r.right-r.left-px(18);
    if(wanted && r.bottom-r.top>px(80)){
        button(x,r.top+px(3),L"OPEN OSINTWIRE",false,amber,[this]{show(OsintView);});
        r.top+=px(29);
    }
    if(!wanted){
        const int y=paragraph(prose,L"Early reports from open sources, beside the news. None of it is checked by INTMON, counted as a news outlet, or able to raise an alert.",x,r.top+px(6),w,r.bottom,normal)+px(8);
        if(y+px(22)<=r.bottom)button(x,y,L"TURN IT ON",false,green,[this]{change=[](Config& k){k.osint=true;};});
        return;
    }
    if(list.empty()){
        text(mono,postsFailed?L"NOT ANSWERING. TRYING AGAIN SOON.":L"WAITING FOR THE FIRST POSTS…",x,r.top,w,px(26),faint);
        return;
    }
    depth[Posts]=std::max(0,int(list.size())-1);
    scrolls[Posts]=std::clamp(scrolls[Posts],0,depth[Posts]);
    const int saved=SaveDC(page);
    IntersectClipRect(page,r.left,r.top,r.right,r.bottom);
    int y=r.top;
    for(size_t i=size_t(scrolls[Posts]);i<list.size() && y+px(34)<=r.bottom;++i){
        const auto& p=*list[i];
        const auto t=c.displayTime(p.utc);
        const bool young=utc<p.utc+900;
        fill({r.left+px(2),y+px(5),r.left+px(6),y+px(9)},young?amber:faint);
        text(mono,clockText(t.wHour,t.wMinute),x,y,px(58),px(16),young?green:quiet);
        // An X name has no spaces; the reports feed is named in full.
        text(small,(p.account.find_first_of(L" .")==wstring::npos?L"@"+p.account:p.account)+(p.media.empty()?L"":p.video?L"  ▶ VIDEO":L"  ▣ PHOTO"),x+px(62),y,w-px(62),px(16),ice);
        const float read=animate?deciphered(p.link):1.f;
        const int end=paragraph(prose,read<1?blocks::scrambled(p.text,size_t(p.text.size()*read),GetTickCount64()/45):p.text,
                                x,y+px(17),w,std::min<int>(r.bottom,y+px(17)+px(52)),read<1?green:normal);
        RECT line{r.left,y,r.right,std::max(end,y+px(34))};
        hits.push_back({line,Address,int(addresses.size())});addresses.push_back(p.link);
        y=line.bottom+px(4);
        fill({x,y-px(2),r.right-px(9),y-px(1)},edge);
    }
    RestoreDC(page,saved);
}
void Wire::breakingView(const RECT& all,const Config& c){
    const int gap=px(6);
    const bool narrow=MulDiv(all.right-all.left,96,scale)<760;
    const int split=narrow?all.right:all.left+(all.right-all.left)*60/100;
    const breaking::Incident* shown=nullptr;
    for(const auto& i:incidents)if(!shown || i.theatre==opened)shown=&i;
    const auto utc=utcSeconds();
    // The alert switches take the height they need, with the posts or the story
    // above them giving it up. What still does not fit is reached by scrolling.
    const int pitch=px(25),rows=15+int(c.alertSnooze>utcSeconds());
    const int need=px(34)+rows*pitch+(c.alertWords.empty()?0:px(18));
    const int middle=all.top+(all.bottom-all.top)*55/100;
    const int alertsTop=std::max<int>(all.top+px(150),std::min<int>(narrow?all.bottom:middle+gap/2,all.bottom-need));
    const RECT left{all.left+gap,all.top,split-gap/2,narrow?alertsTop-gap:all.bottom};
    auto r=frame(Everything,left,shown?L"Situation  ·  "+wstring(breaking::theatreName(shown->theatre)):wstring(L"Situation"),
                 L"FROM NEWS OUTLETS, LAST 6 HOURS",shown?levelColor(shown->level):green);
    const int x=r.left+px(10),w=r.right-r.left-px(20);
    int y=r.top+px(6);
    button(r.right-px(150),y,L"BACK TO NEWSWIRE",false,quiet,[this]{show(NewsView);});
    if(!shown){
        paragraph(body,c.alertKinds || !c.alertWords.empty()?
            L"Nothing is breaking right now. INTMON reads the headlines as they arrive and speaks up when several outlets report strikes, launches, closures or a leader targeted.":
            L"Alerts are off. Turn one on to be told when something breaks.",x,y+px(34),w,r.bottom,normal);
    }else{
        int tab=x;
        for(const auto& i:incidents){
            if(tab+px(200)>r.right-px(150))break;
            const int theatre=i.theatre;
            tab=button(tab,y,upperCase(breaking::theatreName(theatre)),theatre==shown->theatre,levelColor(i.level),[this,theatre]{
                opened=theatre;scrolls[Everything]=0;})+px(6);
        }
        y+=px(34);
        const COLORREF color=levelColor(shown->level);
        const bool roomy=w>=px(420) && r.bottom-y>=px(360);
        {
            const RECT head{x,y,x+w,y+px(84)};
            fill(head,RGB(8,9,11));frame(head,edge);
            fill({head.left,head.top,head.right,head.top+px(22)},color);
            text(strong,format(L"INTMON // %ls",levelWord(shown->level)),head.left+px(12),head.top+px(3),w-px(24),px(16),RGB(8,9,11));
            text(strong,format(L"%d OUTLETS / 3H",shown->outlets),head.left+px(12),head.top+px(3),w-px(24),px(16),RGB(8,9,11),DT_RIGHT);
            const wstring place=breaking::theatreName(shown->theatre);
            int cell=px(5);
            while(cell>2 && blockWidth(place,cell)>w-px(84))--cell;
            const wstring key=L"situation "+place;
            arrived(key);
            blocks::text(page,upperCase(place),head.left+px(14),head.top+px(36),cell,color,animate?deciphered(key):1.f,GetTickCount64()/45);
            light({head.right-px(52),head.top+px(35),head.right-px(10),head.top+px(77)},color);
            y=head.bottom+px(10);
        }
        // How many outlets have each kind of thing, out of all of them.
        for(int k=0;k<breaking::KindCount;++k){
            if(!shown->by[k])continue;
            text(prose,breaking::kindName(k),x,y,px(190),px(18),normal);
            meter({x+px(196),y+px(3),x+w-px(34),y+px(15)},shown->by[k],std::max(12,shown->outlets),color);
            text(strong,std::to_wstring(shown->by[k]),x+w-px(30),y,px(30),px(18),bright,DT_RIGHT);
            y+=px(20);
        }
        if(shown->usual){
            text(small,format(L"An ordinary three hours here in the last day: about %d outlets.",shown->usual),x,y,w,px(16),quiet);
            y+=px(18);
        }
        if(roomy){
            // Reports in each ten minutes of the last six hours.
            vector<int> bars(36);
            for(const auto& h:shown->reports){
                const Tick age=utc>h.utc?utc-h.utc:0;
                if(age<6*3600)++bars[35-size_t(age/600)];
            }
            text(strong,L"REPORTS EVERY TEN MINUTES",x,y+px(4),w,px(16),amber);
            columns({x,y+px(24),x+w,y+px(72)},bars,color);
            fill({x,y+px(73),x+w,y+px(74)},edge);
            text(small,L"6 HOURS AGO",x,y+px(76),px(100),px(14),faint);
            text(small,L"NOW",x+w-px(60),y+px(76),px(60),px(14),faint,DT_RIGHT);
            y+=px(96);
        }
        // What people are betting on about the same part of the world.
        int bets=0;
        for(const auto& o:odds){
            if(bets>=3 || y+px(20)>r.bottom)break;
            if(breaking::tag(o.question).theatre!=shown->theatre)continue;
            if(!bets++){text(strong,L"ODDS ON THIS",x,y,w,px(18),amber);y+=px(18);}
            RECT line{r.left,y,r.right,y+px(18)};
            text(prose,o.question,x,y,w-px(60),px(18),normal);
            text(strong,format(L"%.0f%%",o.best().chance*100),r.right-px(62),y,px(52),px(18),bright,DT_RIGHT);
            hits.push_back({line,Address,int(addresses.size())});addresses.push_back(o.link);
            y+=px(18);
        }
        y+=px(6);
        const auto& list=shown->reports;
        depth[Everything]=std::max(0,int(list.size())-1);
        scrolls[Everything]=std::clamp(scrolls[Everything],0,depth[Everything]);
        for(size_t n=size_t(scrolls[Everything]);n<list.size() && y+px(20)<=r.bottom;++n){
            const auto& h=list[n];
            const auto t=c.displayTime(h.utc);
            RECT line{r.left,y,r.right,y+px(20)};
            if(PtInRect(&line,cursor))fill(line,RGB(34,36,40));
            // A square for each report on a dotted line down the side.
            for(int dot=y;dot<y+px(20);dot+=px(4))fill({r.left+px(4),dot,r.left+px(5),dot+px(2)},edge);
            fill({r.left+px(2),y+px(7),r.left+px(7),y+px(12)},utc<h.utc+900?levelColor(shown->level):quiet);
            const int stamp=twelveHour?px(60):px(40);
            text(mono,clockText(t.wHour,t.wMinute),x,y,stamp,px(20),utc<h.utc+900?green:quiet);
            text(mono,upperCase(h.outlet),x+stamp+px(4),y,px(96),px(20),ice);
            decrypt(prose,h.link,h.title,x+stamp+px(104),y,w-stamp-px(104),px(20),bright,animate);
            hits.push_back({line,Story,find(h.link)});
            if(hits.back().value<0)hits.pop_back();
            y+=px(20);
        }
    }
    if(!narrow)postsPane({split+gap/2,all.top,all.right-gap,alertsTop-gap},c);
    auto s=frame(Calendar,{narrow?all.left+gap:split+gap/2,alertsTop,all.right-gap,all.bottom},L"Alerts",L"TELL ME ABOUT",red);
    const int sx=s.left+px(10),sr=s.right-px(10);
    int sy=s.top+px(4);
    depth[Calendar]=std::max<int>(0,rows-std::max<int>(1,(s.bottom-sy)/pitch));
    scrolls[Calendar]=std::clamp(scrolls[Calendar],0,depth[Calendar]);
    int passed=scrolls[Calendar];
    auto row=[&](const wstring& name,const wstring& state,bool on,std::function<void(Config&)> apply){
        if(passed>0){--passed;return;}
        if(sy+px(22)>s.bottom)return;
        text(prose,name,sx,sy,sr-sx-px(76),px(22),on?bright:normal);
        button(sr-px(70),sy,state,on,on?green:quiet,[this,apply]{change=apply;breakingDue=0;});
        sy+=pitch;
    };
    for(int kind:{breaking::War,breaking::Strike,breaking::Launch,breaking::Closure,breaking::Leader,breaking::Blackout,breaking::National,breaking::Local}){
        const bool on=c.alertKinds&(1u<<kind);
        row(breaking::kindName(kind),on?L"ON":L"OFF",on,[kind](Config& k){k.alertKinds^=1u<<kind;});
    }
    row(L"OSINTwire (unverified)",c.osint?L"ON":L"OFF",c.osint,[](Config& k){k.osint=!k.osint;});
    row(L"Monitor the Situation reports",c.situation?L"ON":L"OFF",c.situation,[](Config& k){k.situation=!k.situation;});
    row(L"Sound for new posts",c.postSound?L"ON":L"OFF",c.postSound,[](Config& k){k.postSound=!k.postSound;if(k.postSound)sound(10);});
    row(L"Mute all sound",c.mute?L"ON":L"OFF",c.mute,[](Config& k){k.mute=!k.mute;muteSounds(k.mute);});
    row(L"Play a sound",c.alertSound?L"ON":L"OFF",c.alertSound,[](Config& k){k.alertSound=!k.alertSound;});
    row(L"Quiet 10 PM to 7 AM",c.alertQuiet?L"ON":L"OFF",c.alertQuiet,[](Config& k){k.alertQuiet=!k.alertQuiet;});
    if(c.alertSnooze>utc)row(format(L"Snoozed for %llu more min",(c.alertSnooze-utc+59)/60),L"WAKE",true,[](Config& k){k.alertSnooze=0;});
    if(sy+px(22)<=s.bottom){
        int bx=button(sx,sy,c.alertWords.empty()?wstring(L"+ MY WORDS"):wstring(L"CHANGE MY WORDS"),false,amber,[this]{ask=AskWords;})+px(8);
        // A list of one's own takes the place of the built-in one; Remove goes back.
        {
            bx=button(bx,sy,L"+ ADD SOURCE",false,amber,[this]{ask=AskList;})+px(8);
        }
        sy+=px(26);
    }
    if(!c.alertWords.empty() && sy+px(18)<=s.bottom)text(small,L"My words: "+c.alertWords,sx,sy,sr-sx,px(18),quiet);
}
