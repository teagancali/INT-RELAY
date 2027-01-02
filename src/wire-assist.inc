// Custom build: the optional helpers that answer in a card over the page.
// Included by wire.cpp. The page finds the facts and writes every number; the
// model, when there is one, only words them. Without it the facts stand alone.
namespace {
constexpr const char* whyRules=
    "A betting market's odds moved. You are given headlines published around that time. In one plain sentence of under "
    "30 words say which of them most plausibly relates to the question. Use only the headlines. Do not state numbers or "
    "percentages. Never claim a cause: say it coincided with the news. If none is related, reply exactly: NONE";
constexpr const char* askRules=
    "You answer a question about a monitoring dashboard. Use only the readings given. Answer in at most two plain "
    "sentences. If the readings do not answer the question, say that the dashboard has nothing on it. Invent nothing.";
constexpr const char* awayRules=
    "You sum up what changed while someone was away. Use only the list given. One plain sentence of under 25 words, "
    "no numbers, no preamble. Keep hedges such as could and reportedly.";
constexpr const char* watchRules=
    "Turn the request into one line with exactly five fields separated by |: what|place|miles|at least|word. what is one "
    "of military,tankers,surveillance,airlifters,fighters,restrictions,jamming,internet,earthquakes,weather,headlines,"
    "bigstory,newairspace. place is one of the listed places, or empty. word is only for headlines. Reply with the line only.";
}
void Wire::openCard(const wstring& heading){
    card={};card.open=true;card.title=heading;
    cardTask={}; // An answer still on its way belonged to the card before.
}
void Wire::closeCard(){card={};cardTask={};}
void Wire::wordCard(const char* rules,std::string prompt,int words){
    if(!aiOn)return;
    try{cardTask=ai::askLater(rules,std::move(prompt),words);card.waiting=true;}catch(...){}
}
bool Wire::cardStep(){
    if(!cardTask.valid() || cardTask.wait_for(std::chrono::seconds(0))!=std::future_status::ready)return false;
    std::string reply;
    try{reply=cardTask.get();}catch(...){}
    card.waiting=false;
    if(card.watching){
        const auto rule=assist::readWatchReply(ai::replyText(reply),card.spots);
        if(rule)offerWatch(*rule,true);
        return true;
    }
    const auto said=tidyReply(reply,0);
    if(!said.empty() && said!=L"NONE" && said!=L"NONE.")card.said=said;
    else if(card.why && !card.lines.empty())card.said.clear();
    return true;
}
// The question on show: what was in the news when its odds jumped.
void Wire::why(const wstring& link){
    const WireOdds* o=nullptr;
    for(const auto& e:odds)if(e.link==link)o=&e;
    if(!o)return;
    openCard(L"Why did it move?");card.why=true;
    card.lines.push_back(o->question);
    const auto& line=o->line;
    const auto jump=assist::biggestJump(line.price);
    if(line.price.size()<3 || line.when.size()!=line.price.size() || std::abs(jump.change)<.03){
        card.lines.push_back(L"No sharp move on this chart: nothing of 3 points or more in one stretch.");
        return;
    }
    const Tick utc=utcSeconds(),from=line.when[size_t(jump.from)],to=line.when[size_t(jump.to)];
    card.lines.push_back(format(L"Its sharpest move: %.0f%% to %.0f%%, %ls ago.",100*line.price[size_t(jump.from)],
        100*line.price[size_t(jump.to)],ago(to,utc).c_str()));
    // Headlines from half a day before to a few hours after.
    const auto words=assist::keywords(o->question);
    const int needed=words.size()>2?2:1;
    vector<std::pair<int,int>> found; // Words shared, item.
    for(int i=0;i<int(items.size());++i){
        const auto& s=items[size_t(i)].story;
        if(s.utc+12*3600<from || s.utc>to+3*3600 || items[size_t(i)].lead!=i)continue;
        const int n=assist::shared(words,s.title);
        if(n>=needed)found.push_back({n*100+items[size_t(i)].outlets,i});
    }
    std::sort(found.rbegin(),found.rend());
    if(found.empty()){
        card.lines.push_back(L"No clear reason in the news. None of the headlines held here from that time is about it.");
        return;
    }
    std::string prompt="Question: "+narrow(o->question)+"\nHeadlines:\n";
    card.lines.push_back(L"In the news around then:");
    for(size_t n=0;n<found.size() && n<3;++n){
        const auto& item=items[size_t(found[n].second)];
        card.lines.push_back(L"\u2022 "+item.story.title+L"  ("+sources[size_t(item.source)].name+L")");
        prompt+="- "+narrow(item.story.title.substr(0,200))+"\n";
    }
    wordCard(whyRules,std::move(prompt),70);
}
// Every reading the page holds that shares a word with the question.
vector<wstring> Wire::facts(const wstring& question)const{
    const auto words=assist::keywords(question);
    const wstring q=folded(question);
    vector<wstring> out;
    auto about=[&](std::initializer_list<const wchar_t*> keys){return mentions(q,keys);};
    if(about({L"MILITARY",L"AIRCRAFT",L"PLANES",L"TANKER",L"JETS",L"FLYING"}))
        out.push_back(format(L"%u military aircraft are being tracked worldwide right now.",unsigned(craft.size())));
    if(about({L"MARKET",L"STOCK",L"OIL",L"GOLD",L"BITCOIN",L"DOW",L"NASDAQ",L"PRICE"}))
        for(const auto& quote:quotes){
            out.push_back(quote.symbol+format(L" is at %.2f, %+.1f%% today.",quote.price,quote.change));
            if(out.size()>=8)break;
        }
    if(about({L"WATCH",L"ALERT"}))for(const auto& [key,state]:watchStates)
        if(state.level==watch::Level::Alert)out.push_back(format(L"A watch is on alert, counting %d.",state.count));
    for(const auto& o:odds){
        if(out.size()>=12)break;
        if(!o.choices.empty() && assist::shared(words,o.question))
            out.push_back(L"Polymarket, "+o.question+format(L" %.0f%% ",100*o.best().chance)+o.best().name+L" (bettors' opinion).");
    }
    int told=0;
    for(size_t i=0;i<items.size() && told<6;++i)
        if(items[i].lead==int(i) && assist::shared(words,items[i].story.title)){
            out.push_back(items[i].story.title+L"  ("+sources[size_t(items[i].source)].name+L", "+
                ago(items[i].story.utc,utcSeconds())+L" ago)");
            ++told;
        }
    return out;
}
void Wire::question(const wstring& asked){
    openCard(L"Ask your dashboard");
    card.lines.push_back(L"\u201c"+asked+L"\u201d");
    const auto found=facts(asked);
    if(found.empty()){card.lines.push_back(L"Nothing on the dashboard right now is about that.");return;}
    card.lines.push_back(aiOn?L"From these readings:":L"The readings about that:");
    std::string prompt="Question: "+narrow(asked)+"\nReadings:\n";
    for(size_t i=0;i<found.size();++i){
        if(i<6)card.lines.push_back(L"\u2022 "+found[i]);
        prompt+="- "+narrow(found[i].substr(0,220))+"\n";
    }
    wordCard(askRules,std::move(prompt),110);
}
void Wire::offerWatch(const WatchRule& rule,bool byAi){
    card.watching=false;card.waiting=false;
    wstring line=L"Tell me when ";
    if(rule.what==int(WatchWhat::Headlines))line+=format(L"%d or more headlines mention \u201c",rule.atLeast)+rule.word+L"\u201d";
    else{
        line+=format(L"%d or more ",rule.atLeast)+watch::whatName(rule.what);
        if(watch::whatNeedsPlace(rule.what))
            line+=rule.spot.box?L" in "+rule.spot.name:format(L" within %d miles of ",rule.miles)+rule.spot.name;
    }
    card.lines.push_back(line+L".");
    if(byAi)card.said=L"Check that this is what you meant.";
    card.acceptName=L"ADD THIS WATCH";
    card.accept=[this,rule]{
        change=[rule](Config& k){
            if(k.watchRules.size()<12)k.watchRules.push_back(rule);
            k.watchSetup=2;
        };
        watchDue=0;watchCounted=0;closeCard();
    };
}
void Wire::watchSentence(const wstring& said,const Config& c){
    openCard(L"New watch");
    card.lines.push_back(L"\u201c"+said+L"\u201d");
    if(c.watchSetup==1 || c.watchSetup==3)card.lines.push_back(L"Adding it changes Watch to the sentences setup.");
    card.spots=watch::spots(c);
    wstring problem;
    if(const auto rule=assist::readWatch(said,card.spots,problem))offerWatch(*rule,false);
    else{
        card.lines.push_back(problem);
        if(aiOn){
            std::string prompt="Request: "+narrow(said)+"\nPlaces: ";
            for(const auto& s:card.spots)prompt+=narrow(s.name)+"; ";
            card.watching=true;
            wordCard(watchRules,std::move(prompt),60);
        }
    }
}
// Once, on coming back after an hour or more: what changed.
bool Wire::away(const Config& c){
    const Tick utc=utcSeconds();
    if(awaySince==Tick(-1))awaySince=c.wireSeen;
    if(awayShown){
        // Note the time now and then, for the next return.
        if(utc>=seenDue){
            seenDue=utc+300;
            change=[before=std::move(change),utc](Config& k){if(before)before(k);k.wireSeen=utc;};
        }
        return false;
    }
    if(!settled || (odds.empty() && GetTickCount64()-began<20000))return false;
    awayShown=true;
    if(!awaySince || utc<awaySince+3600)return false;
    const Tick gone=utc-awaySince;
    vector<wstring> lines;
    std::string prompt;
    int told=0;
    for(int i:top){
        const auto& s=items[size_t(i)].story;
        if(s.utc<=awaySince || told>=3)continue;
        ++told;
        lines.push_back(L"\u2022 "+s.title+format(L"  (%d outlets)",items[size_t(i)].outlets));
        prompt+="- "+narrow(s.title.substr(0,200))+"\n";
    }
    // The odds say how far they moved in a day, or a week; say which.
    const bool day=gone<2*86400;
    vector<std::pair<double,size_t>> swings;
    for(size_t i=0;i<odds.size();++i)if(!odds[i].choices.empty()){
        const double by=day?odds[i].best().move:odds[i].best().week;
        if(std::abs(by)>=.05)swings.push_back({std::abs(by),i});
    }
    std::sort(swings.rbegin(),swings.rend());
    for(size_t n=0;n<swings.size() && n<3;++n){
        const auto& o=odds[swings[n].second];
        const double by=day?o.best().move:o.best().week;
        lines.push_back(L"\u2022 "+o.question+L"  "+o.best().name+format(L" %.0f%%, %+.0f points in the last %ls",100*o.best().chance,100*by,day?L"day":L"week"));
        prompt+="- Betting odds moved: "+narrow(o.question)+"\n";
    }
    for(const auto& [key,state]:watchStates)if(state.level==watch::Level::Alert)
        lines.push_back(format(L"\u2022 A watch is on alert, counting %d.",state.count));
    if(lines.empty())return false;
    openCard(L"While you were away");
    const Tick count=gone<86400?gone/3600:gone/86400;
    card.lines.push_back(format(L"%llu %ls%ls since you last looked.",count,gone<86400?L"hour":L"day",count==1?L"":L"s"));
    card.lines.insert(card.lines.end(),lines.begin(),lines.end());
    wordCard(awayRules,std::move(prompt),60);
    return true;
}
// Drawn last, over everything; its buttons come first in the hit list.
void Wire::drawCard(){
    cardBox={};
    if(!card.open)return;
    const int w=std::min(px(560),width-px(32)),x=(width-w)/2,inner=w-px(32);
    auto tall=[&](HFONT font,const wstring& s){
        SelectObject(page,font);
        RECT r{0,0,inner,0};DrawTextW(page,s.c_str(),int(s.size()),&r,DT_WORDBREAK|DT_NOPREFIX|DT_CALCRECT);
        return int(r.bottom);
    };
    int h=px(46);
    for(const auto& line:card.lines)h+=tall(prose,line)+px(6);
    if(card.waiting)h+=px(24);
    if(!card.said.empty())h+=tall(body,card.said)+px(30);
    h+=px(40);
    h=std::min(h,height-px(40));
    const int y=std::max(px(20),(height-h)/2);
    cardBox={x,y,x+w,y+h};
    fill(cardBox,amber);
    fill({x+1,y+1,x+w-1,y+h-1},RGB(16,17,21));
    text(title,card.title,x+px(16),y+px(10),inner,px(28),bright);
    int at=y+px(46);
    const int foot=y+h-px(34);
    for(const auto& line:card.lines){
        if(at+px(14)>foot)break;
        at=paragraph(prose,line,x+px(16),at,inner,foot,normal)+px(6);
    }
    if(card.waiting && at+px(20)<=foot){text(mono,L"THE MODEL IS READING\u2026",x+px(16),at,inner,px(20),quiet);at+=px(24);}
    if(!card.said.empty() && at+px(30)<=foot){
        aiStarAt(x+px(16),at+px(2),px(13));
        const int top=at;
        at=paragraph(body,card.said,x+px(34),at,inner-px(18),foot-px(16),RGB(228,212,255));
        aiSpots.push_back({{x+px(16),top,x+w-px(16),at},false});
        text(small,L"AI, can be wrong",x+px(34),at+px(2),inner,px(14),quiet);
    }
    const size_t first=hits.size();
    int bx=x+px(16);
    if(card.accept)bx=button(bx,y+h-px(30),card.acceptName,true,green,[this]{const auto go=card.accept;if(go)go();})+px(10);
    button(bx,y+h-px(30),card.accept?L"CANCEL":L"CLOSE",false,quiet,[this]{closeCard();});
    // Nothing underneath answers a click on the card.
    actions.push_back([]{});
    hits.push_back({cardBox,Act,int(actions.size())-1});
    std::rotate(hits.begin(),hits.begin()+first,hits.end());
}
