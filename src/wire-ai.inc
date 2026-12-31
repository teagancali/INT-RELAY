// Custom build: short AI summaries on the Newswire, and the Analysis page.
// Included by wire.cpp. The app chooses and ranks the stories; the model only
// words what the feeds already said.
namespace {
std::string narrow(const wstring& s){
    const int n=WideCharToMultiByte(CP_UTF8,0,s.c_str(),int(s.size()),nullptr,0,nullptr,nullptr);
    std::string out(size_t(std::max(0,n)),'\0');
    if(n>0)WideCharToMultiByte(CP_UTF8,0,s.c_str(),int(s.size()),&out[0],n,nullptr,nullptr);
    return out;
}
constexpr const char* summaryRules=
    "You summarise news for a dashboard. Use only the facts in the text you are given. Write one plain sentence "
    "of under 25 words. Keep hedges such as could, may, reportedly and potential exactly as they are. Add nothing of "
    "your own. Do not use headings, lists or any preamble.";
constexpr const char* explainRules=
    "You explain one news story to a reader. Use only the numbered reports you are given. In at most four short plain "
    "sentences say what happened, what is confirmed and what is still unclear. End every sentence with the number of the "
    "report it came from, like [1]. Keep hedges such as could and reportedly. Add nothing of your own. No headings.";
constexpr const char* briefRules=
    "You write the 'right now' briefing of a news and monitoring dashboard. Use only the data you are given, which covers "
    "the last 15 minutes. In three or four short plain sentences say what is going on, most widely reported first. "
    "Keep hedges such as could and reportedly. Do not link separate events to each other. Mention a number only if it is "
    "in the data, and never average, total or generalise from a single item. At most 55 words. No headings, no lists, no preamble.";
constexpr Tick briefWindow=900,briefEvery=300;
}
// One plain line from a reply, with any made-up report numbers taken out.
wstring tidyReply(const std::string& reply,int reports){
    const wstring in=fromBytes(reply);
    wstring out;
    for(size_t i=0;i<in.size();++i){
        wchar_t c=in[i];
        if(c==L'*' || c==L'#' || c==L'`')continue;
        if(c==L'['){
            size_t j=i+1;int n=0;
            while(j<in.size() && iswdigit(in[j]) && j<i+5)n=n*10+(in[j++]-L'0');
            if(j<in.size() && in[j]==L']' && j>i+1 && (n<1 || n>reports)){i=j;continue;}
        }
        if(c==L'\n' || c==L'\r' || c==L'\t')c=L' ';
        if(c==L' ' && (out.empty() || out.back()==L' '))continue;
        out+=c;
    }
    while(!out.empty() && out.back()==L' ')out.pop_back();
    // A model stopped by its length limit leaves half a sentence: drop it.
    auto ends=[](wchar_t c){return c==L'.' || c==L'!' || c==L'?' || c==L']' || c==L'"' || c==0x201D;};
    if(!out.empty() && !ends(out.back())){
        size_t cut=out.size();
        while(cut>1 && !(out[cut-1]==L' ' && ends(out[cut-2])))--cut;
        if(cut>1)out.resize(cut-1);
    }
    return out;
}
// The reports of one story, one outlet each, in the order they are numbered.
vector<int> Wire::reports(int index)const{
    vector<int> out{index};
    std::set<int> named{items[size_t(index)].source};
    for(int i=0;i<int(items.size()) && out.size()<6;++i)
        if(items[size_t(i)].lead==items[size_t(index)].lead && named.insert(items[size_t(i)].source).second)out.push_back(i);
    return out;
}
wstring Wire::storyKey(int index)const{
    const int lead=items[size_t(index)].lead;
    return items[size_t(lead>=0 && lead<int(items.size())?lead:index)].story.link;
}
// Empty when there is nothing beyond a lone headline to summarise.
std::string Wire::storyText(int index)const{
    const auto list=reports(index);
    if(list.size()<2 && items[size_t(index)].story.brief.size()<100)return {};
    std::string out;
    int n=0;
    for(int i:list){
        const auto& item=items[size_t(i)];
        out+="["+std::to_string(++n)+"] "+narrow(sources[size_t(item.source)].name)+": "+narrow(item.story.title)+". "+
             narrow(item.story.brief.substr(0,320))+"\n";
    }
    return out;
}
// Everything that came in over the last quarter of an hour, from every box.
std::string Wire::briefText(){
    const Tick utc=utcSeconds(),since=utc-briefWindow;
    std::string out;
    vector<int> recent;
    std::set<int> told;
    for(int i=0;i<int(items.size());++i){
        const auto& item=items[size_t(i)];
        if((region<0 || (item.regions&(1u<<region))) && item.story.utc>=since && item.story.utc<=utc+120 && told.insert(item.lead).second)recent.push_back(i);
    }
    briefHeadlines=int(recent.size());
    std::stable_sort(recent.begin(),recent.end(),[&](int a,int b){return items[size_t(a)].outlets>items[size_t(b)].outlets;});
    if(!recent.empty())out+="NEW HEADLINES:\n";
    for(size_t n=0;n<recent.size() && n<24;++n){
        const auto& item=items[size_t(recent[n])];
        out+="- ("+narrow(topicName(item.topic))+", "+std::to_string(item.outlets)+" outlets) "+narrow(item.story.title.substr(0,200))+"\n";
    }
    std::string notices;
    briefNotices=0;
    for(const auto& n:agenda.notices)if(onPlace(n.name) && n.utc>=since && n.utc<=utc+120 && ++briefNotices<=8)notices+="- "+narrow(n.name)+"\n";
    if(briefNotices)out+="NEW OFFICIAL NOTICES:\n"+notices;
    std::string events;
    for(const auto& e:agenda.events)if(e.high && (onPlace(e.name) || (region==3 && e.place==L"CNY")) && e.utc>=since && e.utc<=utc+3600)
        events+="- "+narrow(e.place)+" "+narrow(e.name)+(e.utc>utc?" (due within the hour)":" (just released)")+"\n";
    if(!events.empty())out+="ECONOMIC CALENDAR:\n"+events;
    static const std::map<wstring,const char*> markets{{L"^GSPC","S&P 500"},{L"^DJI","Dow"},{L"^IXIC","Nasdaq"},{L"^VIX","VIX"},
        {L"CL=F","WTI crude oil"},{L"BZ=F","Brent oil"},{L"NG=F","Natural gas"},{L"GC=F","Gold"},{L"BTC","Bitcoin"}};
    std::string moves;
    for(const auto& q:quotes)if(const auto name=markets.find(q.symbol);region<0 && name!=markets.end() && std::abs(q.change)>=1.5){
        char line[80];std::snprintf(line,sizeof line,"- %s %+.1f%% today\n",name->second,q.change);moves+=line;
    }
    if(!moves.empty())out+="LARGE MARKET MOVES:\n"+moves;
    std::string bets;
    int swung=0;
    for(const auto& o:odds)if(onPlace(o.question) && o.changed && o.changed+briefWindow>utc && !o.choices.empty() && ++swung<=3)
        bets+="- "+narrow(o.question)+" Bettors now "+std::to_string(int(o.best().chance*100+.5))+"%, "+(o.direction>0?"up":"down")+"\n";
    if(!bets.empty())out+="BETTING ODDS THAT JUST MOVED (opinion, not fact):\n"+bets;
    // Snapshots say nothing on their own, so they only go along with news.
    int around=0;for(const auto& a:craft)around+=overPlace(region,a.lat,a.lon);
    if(!out.empty() && around)out+=(region<0?std::string("MILITARY AIRCRAFT CURRENTLY TRACKED WORLDWIDE: "):"MILITARY AIRCRAFT CURRENTLY TRACKED OVER "+narrow(regions[region].name)+": ")+std::to_string(around)+"\n";
    // With little to go on, a model fills the gap with other places unless told not to.
    if(region>=0 && !out.empty())out="ONE PLACE ONLY: "+narrow(regions[region].name)+". Say nothing about anywhere else or about what is missing. One short sentence is enough.\n"+out;
    return out;
}
// One question at a time, only while the page is being looked at.
vector<wstring> readTranslations(const std::string& reply,size_t count){
    vector<wstring> out(count);
    // Not fromBytes: that keeps a short label and turns line breaks into spaces.
    wstring in(reply.size(),0);
    in.resize(size_t(std::max(0,MultiByteToWideChar(CP_UTF8,0,reply.data(),int(reply.size()),&in[0],int(in.size())))));
    for(size_t at=0;at<in.size();){
        auto end=in.find(L'\n',at);
        if(end==wstring::npos)end=in.size();
        size_t i=at;
        while(i<end && (in[i]==L' ' || in[i]==L'*'))++i;
        size_t n=0,digits=0;
        while(i<end && iswdigit(in[i]) && digits<3){n=n*10+size_t(in[i++]-L'0');++digits;}
        if(digits && n>=1 && n<=count && i<end && (in[i]==L'.' || in[i]==L')')){
            auto words=in.substr(i+1,end-i-1);
            while(!words.empty() && (words.front()==L' ' || words.front()==L'*' || words.front()==L'"'))words.erase(0,1);
            while(!words.empty() && (words.back()==L' ' || words.back()==L'\r' || words.back()==L'*' || words.back()==L'"'))words.pop_back();
            if(words.size()<=300 && out[n-1].empty())out[n-1]=words;
        }
        at=end+1;
    }
    return out;
}
// A handful of headlines at a time, off the drawing thread.
bool Wire::translateStep(const Config& c,bool visible){
    const Tick utc=utcSeconds();
    bool changed=false;
    if(translateTask.valid() && translateTask.wait_for(std::chrono::seconds(0))==std::future_status::ready){
        std::string reply;
        try{reply=translateTask.get();}catch(...){}
        const auto words=readTranslations(reply,translating.size());
        if(translated.size()>3000)translated.clear();
        std::map<int,vector<WireStory>> done;
        for(size_t i=0;i<translating.size();++i){
            auto& w=translating[i];
            if(words[i].empty()){
                if(++w.tries<2)waiting.push_back(std::move(w));
                continue;
            }
            translated[w.story.link]=words[i];
            w.story.title=L"["+w.story.language+L"] "+words[i];
            for(size_t s=0;s<sources.size();++s)if(sources[s].url==w.url && sources[s].on)done[int(s)].push_back(std::move(w.story));
        }
        translating.clear();
        for(auto& [source,list]:done){merge(source,std::move(list));changed=true;}
        if(changed)digest();
        translateDue=utc+(reply.empty()?120:5);
    }
    if(!c.aiEnabled || !ai::installed()){waiting.clear();return changed;}
    if(!visible || translateTask.valid() || waiting.empty() || utc<translateDue)return changed;
    std::stable_sort(waiting.begin(),waiting.end(),[](const Waiting& a,const Waiting& b){return a.story.utc>b.story.utc;});
    if(waiting.size()>80)waiting.resize(80);
    const size_t n=std::min<size_t>(8,waiting.size());
    std::string prompt;
    for(size_t i=0;i<n;++i)prompt+=std::to_string(i+1)+". "+narrow(waiting[i].story.original)+"\n";
    translating.assign(std::make_move_iterator(waiting.begin()),std::make_move_iterator(waiting.begin()+n));
    waiting.erase(waiting.begin(),waiting.begin()+n);
    try{
        translateTask=ai::askLater("You translate news headlines into English. Reply with exactly one line for each numbered "
            "headline: the same number, a period, and the English translation. Translate faithfully, add nothing and explain nothing.",
            std::move(prompt),int(n)*40);
    }catch(...){waiting.insert(waiting.end(),translating.begin(),translating.end());translating.clear();}
    return changed;
}
bool Wire::think(const Config& c,bool visible){
    bool changed=false;
    if(aiTask.valid() && aiTask.wait_for(std::chrono::seconds(0))==std::future_status::ready){
        std::string reply;
        try{reply=aiTask.get();}catch(...){}
        if(briefing){
            briefing=false;
            const auto said=tidyReply(reply,0);
            if(briefPlace!=region){} // Asked about a place no longer picked.
            else if(said.empty())briefRetry=utcSeconds()+60;else{brief=said;briefAt=utcSeconds();scrolls[Now]=0;}
        }else (aiExplaining?explains:summaries)[aiKey]=tidyReply(reply,aiReports);
        changed=true;
    }
    if(summaries.size()>200)summaries.clear();
    if(explains.size()>60)explains.clear();
    aiHere=ai::installed();
    aiOn=c.aiEnabled && aiHere;
    if(!aiOn || !visible || aiTask.valid() || items.empty() || !settled)return changed;
    auto begin=[&](int index,bool explain){
        const auto key=storyKey(index);
        auto& held=explain?explains:summaries;
        if(held.count(key))return false;
        auto text=storyText(index);
        if(text.empty()){held[key]={};return false;}
        aiKey=key;aiExplaining=explain;aiReports=int(reports(index).size());
        try{aiTask=ai::askLater(explain?explainRules:summaryRules,std::move(text),explain?120:60);}catch(...){return false;}
        return true;
    };
    if(!explainWanted.empty()){
        const int i=find(explainWanted);
        explainWanted.clear();
        if(i>=0 && begin(i,true))return true;
    }
    const Tick utc=utcSeconds();
    if(view==NewsView && utc>=briefAt+briefEvery && utc>=briefRetry){
        auto data=briefText();
        if(data.empty()){brief.clear();briefAt=utc;return true;}
        aiKey.clear();briefing=true;briefPlace=region;
        try{aiTask=ai::askLater(briefRules,std::move(data),110);}catch(...){briefing=false;briefRetry=utc+60;}
        return true;
    }
    // Nothing needs asking for: the story on show comes first, then the others.
    if(view==NewsView && c.aiNews){
        const int shown=find(reading);
        if(shown>=0 && begin(shown,false))return true;
        for(size_t n=0;n<top.size() && n<8;++n)if(begin(top[n],false))return true;
    }
    if(view==AnalysisView){
        const int shown=find(explained);
        if(shown>=0 && begin(shown,true))return true;
        for(size_t n=0;n<top.size() && n<5;++n)if(begin(top[n],true))return true;
    }
    return changed;
}
// Wrapped text that only takes the lines it has room for.
int Wire::paragraph(HFONT font,const wstring& s,int x,int y,int w,int bottom,COLORREF color){
    SelectObject(page,font);SetTextColor(page,color);SetBkMode(page,TRANSPARENT);
    RECT box{x,y,x+w,bottom};
    if(box.bottom<=box.top || s.empty() || w<=0)return y;
    RECT one{0,0,w,0},need{0,0,w,0};
    const int line=std::max(1,DrawTextW(page,L"Ag",2,&one,DT_SINGLELINE|DT_NOPREFIX|DT_CALCRECT)),lines=int(box.bottom-box.top)/line;
    if(!lines)return y;
    box.bottom=box.top+lines*line;
    DrawTextW(page,s.c_str(),int(s.size()),&need,DT_WORDBREAK|DT_NOPREFIX|DT_CALCRECT);
    DrawTextW(page,s.c_str(),int(s.size()),&box,DT_WORDBREAK|DT_NOPREFIX|DT_END_ELLIPSIS|DT_EDITCONTROL);
    return y+std::min<int>(need.bottom-need.top,lines*line);
}
// A clickable box. Returns its right edge.
int Wire::button(int x,int y,const wstring& name,bool on,COLORREF accent,std::function<void()> act){
    SIZE size{};SelectObject(page,strong);
    GetTextExtentPoint32W(page,name.c_str(),int(name.size()),&size);
    const RECT r{x,y,x+size.cx+px(18),y+px(22)};
    const bool under=PtInRect(&r,cursor);
    fill(r,on?accent:edge);
    fill({r.left+1,r.top+1,r.right-1,r.bottom-1},on?accent:under?RGB(34,36,40):panel);
    text(strong,name,r.left,r.top,r.right-r.left,px(22),on?ground:accent,DT_CENTER);
    hits.push_back({r,Act,int(actions.size())});
    actions.push_back(std::move(act));
    return r.right;
}
void Wire::storyCard(const Config& c){
    int i=-1;
    for(const auto& hit:hits)
        if(hit.kind==Story && PtInRect(&hit.box,cursor)){i=hit.value;break;}
    if(i<0 || i>=int(items.size())){cardLink.clear();return;}
    const auto& item=items[size_t(i)];
    if(item.story.link!=cardLink){cardLink=item.story.link;cardAt=cursor;}
    const int w=std::min(px(470),width-px(16)),pad=px(12),inner=w-2*pad;
    // The model's line, or why there is none.
    const auto key=storyKey(i);
    const auto held=summaries.find(key);
    wstring said;COLORREF tone=quiet;
    if(!aiHere)said=item.story.brief;
    else if(!aiOn)said=L"AI is switched off. Flip the switch at the top for summaries.";
    else if(!c.aiNews)said=L"Story summaries are switched off in Settings.";
    else if(held==summaries.end())said=L"The model is writing a summary\u2026";
    else if(held->second.empty())said=item.story.brief.empty()?wstring(L"Only a headline so far, too little to summarise."):item.story.brief;
    else{said=held->second;tone=bright;}
    const bool written=aiOn && held!=summaries.end() && !held->second.empty();
    auto measure=[&](HFONT font,const wstring& s){
        if(s.empty())return 0;
        SelectObject(page,font);
        RECT need{0,0,inner,0};
        DrawTextW(page,s.c_str(),int(s.size()),&need,DT_WORDBREAK|DT_NOPREFIX|DT_CALCRECT);
        return int(need.bottom);
    };
    const wstring source=item.story.original.empty()?wstring{}:L"TRANSLATED BY AI. ORIGINAL ("+item.story.language+L"): "+item.story.original;
    const int head=measure(title,item.story.title),words=std::min(measure(body,said),px(180)),
        asPublished=source.empty()?0:std::min(measure(small,source),px(90))+px(8);
    const int high=pad+px(18)+head+px(8)+asPublished+(written?px(18):0)+words+pad;
    // Below the pointer, or above it near the bottom. The moving strips stay clear.
    const int least=tape.bottom+px(2),most=crawl.top-px(2);
    int y=cardAt.y+px(20);
    if(y+high>most)y=cardAt.y-px(14)-high;
    y=std::max(least,std::min(y,most-high));
    const int x=std::max(px(8),std::min<int>(cardAt.x-px(40),width-w-px(8)));
    const RECT box{x,y,x+w,y+high};
    fill(box,topicColor(item.topic));
    fill({box.left+1,box.top+1,box.right-1,box.bottom-1},RGB(24,26,30));
    int at=y+pad-px(2);
    const auto t=c.displayTime(item.story.utc);
    text(strong,upperCase(sources[size_t(item.source)].name),x+pad,at,px(150),px(16),topicColor(item.topic));
    text(mono,format(item.outlets>1?L"%02d:%02d  \u00b7  %d OUTLETS":L"%02d:%02d",t.wHour,t.wMinute,item.outlets),x+pad+px(156),at,inner-px(156),px(16),quiet);
    at+=px(20);
    at=paragraph(title,item.story.title,x+pad,at,inner,at+head,bright)+px(8);
    if(asPublished){paragraph(small,source,x+pad,at,inner,at+asPublished-px(8),amber);at+=asPublished;}
    if(written){
        aiStarAt(x+pad,at+px(2),px(12));
        text(strong,L"AI SUMMARY  \u00b7  CAN BE WRONG",x+pad+px(17),at,inner-px(17),px(16),amber);at+=px(18);
    }
    paragraph(body,said,x+pad,at,inner,box.bottom-px(4),tone);
}
void Wire::nowPane(const RECT& all){
    const Tick utc=utcSeconds();
    const bool fresh=aiOn && briefAt && utc<briefAt+briefWindow;
    const wstring note=!aiOn?L"AI IS OFF":!fresh?L"AI  \u00b7  CAN BE WRONG":
        format(L"AI  \u00b7  CAN BE WRONG  \u00b7  %ls AGO",upperCase(ago(briefAt,utc)).c_str());
    auto r=frame(Now,all,L"Right now",note,RGB(176,142,255));
    const int x=r.left+px(9),w=r.right-r.left-px(18);
    int y=r.top+px(2);
    if(!aiOn){
        paragraph(body,L"Flip the AI switch at the top to get a short summary of the last 15 minutes.",x,y,w,r.bottom,quiet);
        return;
    }
    if(!fresh){
        paragraph(body,briefRetry>utc?L"The model did not answer. It will try again in a minute.":L"The model is reading the last 15 minutes\u2026",x,y,w,r.bottom,quiet);
        return;
    }
    aiStarAt(x,y+px(1),px(12));
    text(small,format(L"LAST 15 MINUTES  \u00b7  %d HEADLINES  \u00b7  %d NOTICES",briefHeadlines,briefNotices),x+px(17),y,w-px(17),px(15),quiet);
    aiSpots.push_back({{r.left,y+px(19),r.right,r.bottom},false});
    y+=px(19);
    scrolls[Now]=std::clamp(scrolls[Now],0,depth[Now]);
    const int saved=SaveDC(page),from=y;
    IntersectClipRect(page,r.left,y,r.right,r.bottom);
    const int end=paragraph(body,brief.empty()?wstring(L"Nothing new has come in over the last 15 minutes."):brief,x,y-scrolls[Now],w,y+px(900),normal);
    depth[Now]=std::max<int>(0,end+scrolls[Now]-r.bottom);
    RestoreDC(page,saved);
    if(depth[Now]>0){
        const int high=r.bottom-from,size=std::max(px(16),high*high/(high+depth[Now]));
        const int at=from+(high-size)*std::min(scrolls[Now],depth[Now])/depth[Now];
        fill({r.right-px(3),at,r.right-px(1),at+size},faint);
    }
}
void Wire::analysisView(const RECT& all,const Config&){
    const int gap=px(6),mid=all.left+(all.right-all.left)*38/100;
    auto left=frame(Top,{all.left,all.top,mid,all.bottom},L"What matters now",L"RANKED BY THE APP, NOT THE AI",bright);
    int chosen=find(explained);
    if(chosen<0 && !top.empty())chosen=top.front();
    int y=left.top+px(4);
    for(size_t n=0;n<top.size() && n<12 && y+px(46)<left.bottom;++n){
        const int i=top[n];
        const auto& item=items[size_t(i)];
        const RECT row{left.left+px(4),y,left.right-px(4),y+px(44)};
        const bool on=chosen>=0 && storyKey(chosen)==storyKey(i);
        if(on || PtInRect(&row,cursor))fill(row,RGB(30,32,36));
        text(strong,std::to_wstring(n+1),row.left+px(6),y+px(4),px(24),px(18),amber);
        text(prose,item.story.title,row.left+px(32),y+px(3),row.right-row.left-px(38),px(20),bright);
        text(small,format(L"%d OUTLETS  ·  %ls",item.outlets,upperCase(sources[size_t(item.source)].name).c_str()),
             row.left+px(32),y+px(24),row.right-row.left-px(38),px(16),quiet);
        hits.push_back({row,Act,int(actions.size())});
        actions.push_back([this,link=item.story.link]{explained=link;});
        y+=px(46);
    }
    auto right=frame(Reader,{mid+gap,all.top,all.right,all.bottom},L"Analysis",L"AI  ·  CAN BE WRONG  ·  CHECK THE REPORTS",amber);
    const int x=right.left+px(14),w=right.right-right.left-px(28);
    y=right.top+px(10);
    if(chosen<0){text(prose,L"Waiting for headlines…",x,y,w,px(20),quiet);return;}
    const auto& item=items[size_t(chosen)];
    y=paragraph(title,item.story.title,x,y,w,y+px(60),bright)+px(12);
    const auto key=storyKey(chosen);
    const auto held=explains.find(key);
    const bool working=aiTask.valid() && aiExplaining && aiKey==key;
    if(!aiOn){
        y=paragraph(body,L"AI is switched off or not installed. Flip the AI switch at the top, or open Settings and choose AI.",x,y,w,y+px(60),normal)+px(10);
    }else if(held!=explains.end() && !held->second.empty()){
        aiStarAt(x,y+px(2),px(12));
        text(strong,L"AI EXPLAINS",x+px(17),y,w-px(17),px(16),amber);y+=px(20);
        const int from=y;
        y=paragraph(body,held->second,x,y,w,y+px(130),normal)+px(12);
        aiSpots.push_back({{x,from,x+w,y-px(12)},false});
    }else if(working || explainWanted==item.story.link){
        text(prose,L"The model is reading the reports…",x,y,w,px(20),quiet);y+=px(32);
    }else if(held!=explains.end()){
        y=paragraph(body,L"There is not enough text in these reports to explain anything. Read the headlines below.",x,y,w,y+px(60),normal)+px(10);
        button(x,y,L"TRY AGAIN",false,amber,[this,key]{explains.erase(key);});y+=px(32);
    }else{
        text(prose,L"The model will get to this story in a moment…",x,y,w,px(20),quiet);y+=px(32);
    }
    text(strong,L"THE REPORTS THEMSELVES",x,y,w,px(16),faint);y+=px(20);
    int n=0;
    for(int i:reports(chosen)){
        if(y+px(40)>right.bottom)break;
        const auto& report=items[size_t(i)];
        const RECT row{right.left+px(6),y,right.right-px(6),y+px(38)};
        if(PtInRect(&row,cursor))fill(row,RGB(30,32,36));
        text(strong,format(L"[%d]",++n),x,y+px(2),px(30),px(18),amber);
        text(prose,report.story.title,x+px(32),y+px(1),w-px(32),px(20),bright);
        text(small,upperCase(sources[size_t(report.source)].name)+L"  ·  CLICK TO OPEN",x+px(32),y+px(21),w-px(32),px(15),quiet);
        hits.push_back({row,Story,i});
        y+=px(40);
    }
}
