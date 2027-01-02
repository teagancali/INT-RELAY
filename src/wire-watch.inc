// Custom build: the Watch page and its three setups. Included by wire.cpp.
namespace {
constexpr int reaches[]{50,100,200,300,500,1000};
int nextReach(int miles){
    for(int r:reaches)if(r>miles)return r;
    return reaches[0];
}
const wchar_t* actionName(int action){
    static const wchar_t* names[]{L"change colour",L"play a sound",L"show a pop-up",L"show it on the map"};
    return names[std::clamp(action,0,int(WatchActions)-1)];
}
COLORREF levelInk(watch::Level level){
    return level==watch::Level::Alert?RGB(255,97,89):level==watch::Level::HeadsUp?RGB(255,196,64):
           level==watch::Level::Quiet?RGB(76,213,138):RGB(128,128,136);
}
// What one switch looks for in the first setup.
struct Switch {WatchWhat what;const wchar_t* name;const wchar_t* note;};
constexpr Switch switches[]{
    {WatchWhat::Military,L"Military buildup",L"aircraft from the worldwide military list"},
    {WatchWhat::NewAirspace,L"New airspace restrictions",L"FAA notices, United States only"},
    {WatchWhat::Jamming,L"GPS jamming",L"heavily affected cells, yesterday's picture"},
    {WatchWhat::Internet,L"A country losing internet",L"Cuba, Iran, Ukraine, Russia, Taiwan, Sudan, Venezuela"},
    {WatchWhat::Weather,L"Severe weather",L"National Weather Service, United States only"},
    {WatchWhat::Quakes,L"Big earthquake",L"magnitude 5 and up, last 24 hours, USGS"},
    {WatchWhat::BigStory,L"A big breaking story",L"six or more outlets in the last 6 hours, anywhere"},
};
const wchar_t* words[]{L"missile",L"strike",L"blockade",L"evacuation",L"explosion",L"earthquake",L"protest",L"cyberattack",L"sanctions",L"troops"};
}
// Counts once a minute, whether or not the page is showing.
bool Wire::watchStep(const Config& c,bool visible){
    const auto utc=utcSeconds();
    const unsigned want=watch::wanted(c);
    snapshot.utc=utc;
    if(want)watch::refresh(snapshot,c,want);
    snapshot.military.clear();
    for(const auto& a:craft)snapshot.military.push_back({a.lat,a.lon,a.type});
    snapshot.militaryAt=craftAt;
    snapshot.outages.clear();
    for(const auto& n:agenda.notices)if(n.tag==L"INTERNET")snapshot.outages.push_back(n.name);
    snapshot.outagesAt=agendaAt;
    // The icon shows a breaking event whether or not anything else is watched.
    const auto floor=urgent(c)?watch::Level::Alert:watch::Level::Quiet;
    if(!want && watch::shownLevel()!=floor){watch::showLevel(floor);signal=true;}
    if(!want || utc<watchDue)return false;
    watchDue=utc+(visible?10:60);
    // A page that was just opened must not count one reading twice.
    const bool counting=utc>=watchCounted+60;
    if(counting){
        watchCounted=utc;
        snapshot.headlines.clear();
        Tick newest=0;
        for(const auto& item:items){
            snapshot.headlines.push_back({item.story.title,item.story.utc,item.outlets,item.lead});
            newest=std::max(newest,item.seen);
        }
        snapshot.headlinesAt=items.empty()?0:utc;
    }
    auto highest=floor;
    auto judge=[&](const wstring& key,const watch::Reading& reading,int atLeast,int action,const wstring& what,const WatchSpot& spot){
        auto& state=watchStates[key];
        struct Note {watch::State& s;watch::Level& top;~Note(){top=std::max(top,s.level);}} note{state,highest};
        if(!counting){if(state.level==watch::Level::NoData && reading.known)state.count=reading.count;return;}
        const auto before=state.level;
        const bool raised=state.take(reading,atLeast,utc);
        if(action==PlaySoundTone && !raised && state.level==watch::Level::HeadsUp && before==watch::Level::Quiet)sound(0);
        if(!raised)return;
        signal=true;
        if(action==PlaySoundTone)sound(3);
        if(action==ShowPopup)watch::notify(L"INTMON: ALERT",format(L"%d %ls",state.count,what.c_str())+
                                           (spot.name.empty()?wstring():L" near "+spot.name));
        if(action==ShowOnMap && !spot.name.empty()){jump=spot;jumpWanted=true;}
    };
    if(c.watchSetup==1){
        for(const auto& s:switches){
            const int what=int(s.what);
            if(!(c.watchSwitches&(1u<<what)))continue;
            judge(format(L"a%d",what),watch::read(snapshot,what,c.watchSpot,c.watchMiles,{}),
                  s.what==WatchWhat::Military?c.watchMilitaryAt:1,c.watchAction,watch::whatName(what),
                  watch::whatNeedsPlace(what)?c.watchSpot:WatchSpot{});
        }
    }else if(c.watchSetup==2){
        for(size_t i=0;i<c.watchRules.size();++i){
            const auto& rule=c.watchRules[i];
            judge(ruleKey(rule),watch::read(snapshot,rule.what,rule.spot,rule.miles,rule.word),rule.atLeast,rule.action,
                  watch::whatName(rule.what),watch::whatNeedsPlace(rule.what)?rule.spot:WatchSpot{});
        }
    }else if(c.watchSetup==3){
        vector<WatchBox> boxes=c.watchBoxes;
        bool learnedMore=false;
        for(auto& box:boxes){
            const auto reading=watch::read(snapshot,int(WatchWhat::Military),box.spot,200,{});
            const auto key=L"c"+box.spot.name;
            if(watch::learned(box,utc))
                judge(key,reading,watch::ceiling(box)+1,c.watchAction,watch::whatName(0),box.spot);
            else{
                auto& state=watchStates[key];
                state.level=reading.known?watch::Level::Quiet:watch::Level::NoData;state.count=reading.count;
            }
            // Learn from a normal day, not from the thing being warned about.
            const bool alarmed=watchStates[key].level==watch::Level::Alert;
            highest=std::max(highest,watchStates[key].level);
            if(counting && reading.known && !alarmed){
                const auto was=box.sampled;
                watch::learn(box,reading.count,utc);
                learnedMore|=box.sampled!=was;
            }
        }
        if(learnedMore)change=[boxes](Config& config){
            // Only the learning. Places added or removed meanwhile stay that way.
            for(auto& held:config.watchBoxes)for(const auto& box:boxes)if(held.spot.name==box.spot.name)held=box;
        };
    }
    if(highest!=watch::shownLevel()){watch::showLevel(highest);signal=true;}
    return visible && view==WatchView;
}
wstring Wire::ruleKey(const WatchRule& rule){
    return format(L"b%d,%d,%d,",rule.what,rule.miles,rule.atLeast)+watch::spotKey(rule.spot)+rule.word;
}
// A list to pick from, shown by the window where the click was.
void Wire::choose(vector<wstring> names,std::function<void(int)> pick){
    menu=std::move(names);picked=std::move(pick);
}
void Wire::watchView(const RECT& all,const Config& c){
    if(c.watchSetup==0){
        const int gap=px(10),wide=(all.right-all.left-4*gap)/3;
        static constexpr struct {const wchar_t* name;const wchar_t* short_;const wchar_t* about;} cards[]{
            {L"Ready-made switches",L"Easiest",L"Pick a place and flip on what you care about: military buildup, new airspace restrictions, GPS jamming, internet loss, severe weather, earthquakes, big breaking stories."},
            {L"Fill in a sentence",L"Most control",L"Build your own rules: tell me when tankers within 300 miles of Havana reach 5, then play a sound. Up to eight rules, each with its own place and number."},
            {L"Watch a place",L"No numbers to pick",L"Choose a city or draw an area on the map. INTMON learns what a normal day there looks like, about a week, then tells you when it is busier than usual."}};
        // Narrow cards need to be taller to say the same thing.
        // Never taller than the room there is, so the button stays in sight.
        const int tall=std::min<int>(std::max(px(250),std::min<int>(px(wide<px(260)?390:250),all.bottom-all.top-px(90))),
                                     all.bottom-all.top-2*gap);
        int x=all.left+gap;
        for(int i=0;i<3;++i){
            const RECT card{x,all.top+gap,x+wide,all.top+gap+tall};
            auto r=frame(Pane(i),card,cards[i].name,L"",amber);
            text(strong,upperCase(cards[i].short_),r.left+px(14),r.top+px(12),wide-px(28),px(18),amber);
            paragraph(body,cards[i].about,r.left+px(14),r.top+px(40),wide-px(30),r.bottom-px(46),normal);
            button(r.left+px(14),r.bottom-px(34),L"USE THIS ONE",false,amber,[this,i]{
                change=[i](Config& config){
                    config.watchSetup=i+1;
                    if(config.watchSpot.name.empty())config.watchSpot=watch::spots(config).front();
                };
                watchDue=0;
            });
            x+=wide+gap;
        }
        const int under=all.top+gap+tall;
        text(prose,L"You can change your mind at any time. Watching happens while INTMON is open.",all.left+gap,under+px(12),
             all.right-all.left-2*gap,px(22),quiet);
        button(all.left+gap,under+px(44),L"OR JUST SAY WHAT TO WATCH FOR",false,amber,[this]{ask=AskWatch;});
        return;
    }
    const wchar_t* heading=c.watchSetup==1?L"Watch  ·  switches":c.watchSetup==2?L"Watch  ·  sentences":L"Watch  ·  places";
    auto r=frame(Everything,all,heading,L"CHECKED ONCE A MINUTE  ·  TWO IN A ROW RAISE AN ALERT",amber);
    const int left=r.left+px(14),right=r.right-px(14);
    button(right-px(118),r.top+px(8),L"CHANGE SETUP",false,quiet,[this]{change=[](Config& config){config.watchSetup=0;};watchStates.clear();});
    button(right-px(268),r.top+px(8),L"SAY IT IN WORDS",false,amber,[this]{ask=AskWatch;});
    int y=r.top+px(8);
    const auto places=watch::spots(c);
    auto placeMenu=[this,places](std::function<void(Config&,const WatchSpot&)> apply){
        vector<wstring> names;
        for(const auto& p:places)names.push_back(p.box?p.name+L" (your area)":p.name);
        choose(std::move(names),[this,places,apply](int i){
            const auto spot=places[size_t(i)];
            change=[apply,spot](Config& config){apply(config,spot);};
            watchDue=0;watchCounted=0;
        });
    };
    auto edit=[this](std::function<void(Config&)> apply){change=std::move(apply);watchDue=0;watchCounted=0;};
    auto label=[&](int x,const wchar_t* s){
        SIZE size{};SelectObject(page,prose);GetTextExtentPoint32W(page,s,lstrlenW(s),&size);
        text(prose,s,x,y,size.cx+px(2),px(22),normal);return x+int(size.cx)+px(8);
    };
    auto stateOf=[&](const wstring& key){
        const auto found=watchStates.find(key);
        return found==watchStates.end()?watch::State{}:found->second;
    };
    if(c.watchSetup==1){
        int x=label(left,L"Watching around");
        x=button(x,y,c.watchSpot.name,false,amber,[placeMenu]{placeMenu([](Config& config,const WatchSpot& s){config.watchSpot=s;});})+px(8);
        if(!c.watchSpot.box){
            x=label(x,L"within");
            x=button(x,y,format(L"%d miles",c.watchMiles),false,amber,[edit]{edit([](Config& k){k.watchMiles=nextReach(k.watchMiles);});})+px(8);
        }
        x=label(x+px(12),L"On an alert");
        button(x,y,actionName(c.watchAction),false,amber,[edit]{edit([](Config& k){k.watchAction=(k.watchAction+1)%WatchActions;});});
        y+=px(36);
        const int gap=px(8),columns=(right-left)>px(820)?4:2,wide=(right-left-(columns-1)*gap)/columns,tall=px(132);
        int n=0;
        for(const auto& s:switches){
            const int what=int(s.what);
            const bool on=c.watchSwitches&(1u<<what);
            const RECT card{left+(n%columns)*(wide+gap),y+(n/columns)*(tall+gap),left+(n%columns)*(wide+gap)+wide,y+(n/columns)*(tall+gap)+tall};
            ++n;
            if(card.bottom>r.bottom)break;
            const auto state=stateOf(format(L"a%d",what));
            const COLORREF ink=on?levelInk(state.level):faint;
            fill(card,on && state.level==watch::Level::Alert?ink:edge);
            fill({card.left+1,card.top+1,card.right-1,card.bottom-1},panel);
            text(strong,s.name,card.left+px(10),card.top+px(8),wide-px(20),px(18),bright);
            paragraph(small,s.note,card.left+px(10),card.top+px(28),wide-px(20),card.top+px(62),quiet);
            if(on){
                text(title,state.level==watch::Level::NoData?wstring(L"—"):std::to_wstring(state.count),card.left+px(10),card.top+px(64),px(70),px(30),ink);
                text(strong,watch::levelName(state.level),card.left+px(82),card.top+px(72),wide-px(92),px(18),ink);
            }
            int bx=button(card.left+px(10),card.bottom-px(30),on?L"ON":L"OFF",on,green,[edit,what]{
                edit([what](Config& k){k.watchSwitches^=1u<<what;});
            })+px(8);
            if(s.what==WatchWhat::Military){
                bx=button(bx,card.bottom-px(30),L"−",false,amber,[edit]{edit([](Config& k){k.watchMilitaryAt=std::max(1,k.watchMilitaryAt-1);});})+px(4);
                text(prose,format(L"alert at %d",c.watchMilitaryAt),bx,card.bottom-px(29),px(72),px(20),normal);
                button(bx+px(74),card.bottom-px(30),L"+",false,amber,[edit]{edit([](Config& k){k.watchMilitaryAt=std::min(500,k.watchMilitaryAt+1);});});
            }
        }
    }else if(c.watchSetup==2){
        y+=px(36);
        for(size_t i=0;i<c.watchRules.size() && y+px(62)<r.bottom;++i){
            const auto& rule=c.watchRules[i];
            const auto state=stateOf(ruleKey(rule));
            const RECT row{left,y-px(4),right,y+px(52)};
            fill(row,state.level==watch::Level::Alert?levelInk(state.level):edge);
            fill({row.left+1,row.top+1,row.right-1,row.bottom-1},panel);
            const int limit=int(c.watchRules.size());
            auto with=[edit,i,limit](std::function<void(WatchRule&)> apply){
                edit([i,apply](Config& k){if(i<k.watchRules.size())apply(k.watchRules[i]);});
            };
            int x=label(left+px(10),L"Tell me when");
            x=button(x,y,watch::whatName(rule.what),false,amber,[this,with]{
                vector<wstring> names;
                for(int w=0;w<int(WatchWhat::Count);++w)names.push_back(watch::whatName(w));
                choose(std::move(names),[with](int w){with([w](WatchRule& held){
                    held.what=w;
                    if(w==int(WatchWhat::Headlines) && held.word.empty())held.word=words[0];
                });});
            })+px(8);
            if(rule.what==int(WatchWhat::Headlines))
                x=button(x,y,L"“"+rule.word+L"”",false,amber,[this,with]{
                    choose(vector<wstring>(std::begin(words),std::end(words)),[with](int w){with([w](WatchRule& held){held.word=words[w];});});
                })+px(8);
            if(watch::whatNeedsPlace(rule.what)){
                if(!rule.spot.box){
                    x=label(x,L"within");
                    x=button(x,y,format(L"%d miles",rule.miles),false,amber,[with]{with([](WatchRule& held){held.miles=nextReach(held.miles);});})+px(8);
                    x=label(x,L"of");
                }else x=label(x,L"inside");
                x=button(x,y,rule.spot.name,false,amber,[placeMenu,i]{placeMenu([i](Config& k,const WatchSpot& s){
                    if(i<k.watchRules.size())k.watchRules[i].spot=s;});})+px(8);
            }
            x=label(x,L"reach");
            x=button(x,y,L"−",false,amber,[with]{with([](WatchRule& held){held.atLeast=std::max(1,held.atLeast-1);});})+px(4);
            x=label(x,std::to_wstring(rule.atLeast).c_str())-px(4);
            x=button(x,y,L"+",false,amber,[with]{with([](WatchRule& held){held.atLeast=std::min(500,held.atLeast+1);});})+px(8);
            x=label(x,L"then");
            button(x,y,actionName(rule.action),false,amber,[with]{with([](WatchRule& held){held.action=(held.action+1)%WatchActions;});});
            text(strong,(state.level==watch::Level::NoData?wstring():format(L"NOW %d  ·  ",state.count))+watch::levelName(state.level),
                 left+px(10),y+px(28),px(260),px(18),levelInk(state.level));
            button(right-px(88),y+px(26),L"REMOVE",false,quiet,[edit,i]{edit([i](Config& k){
                if(i<k.watchRules.size())k.watchRules.erase(k.watchRules.begin()+std::ptrdiff_t(i));});});
            y+=px(64);
        }
        if(c.watchRules.size()<8 && y+px(24)<r.bottom){
            const auto first=places.front();
            button(left,y,L"+ ADD A RULE",false,green,[edit,first]{edit([first](Config& k){
                if(k.watchRules.size()>=8)return;
                WatchRule rule;rule.spot=first;k.watchRules.push_back(rule);});});
        }
    }else{
        const auto utc=utcSeconds();
        int x=button(left,y,L"+ WATCH A CITY",false,green,[placeMenu]{placeMenu([](Config& k,const WatchSpot& s){
            for(const auto& held:k.watchBoxes)if(held.spot.name==s.name)return;
            if(k.watchBoxes.size()<4)k.watchBoxes.push_back({s});});})+px(8);
        x=button(x,y,L"DRAW AN AREA ON THE MAP",false,green,[this]{ask=DrawArea;})+px(12);
        x=label(x,L"On an alert");
        button(x,y,actionName(c.watchAction),false,amber,[edit]{edit([](Config& k){k.watchAction=(k.watchAction+1)%WatchActions;});});
        y+=px(36);
        const int gap=px(8),wide=(right-left-gap)/2,tall=px(150);
        for(size_t i=0;i<c.watchBoxes.size();++i){
            const auto& box=c.watchBoxes[i];
            const RECT card{left+int(i%2)*(wide+gap),y+int(i/2)*(tall+gap),left+int(i%2)*(wide+gap)+wide,y+int(i/2)*(tall+gap)+tall};
            if(card.bottom>r.bottom)break;
            const auto state=stateOf(L"c"+box.spot.name);
            const bool ready=watch::learned(box,utc);
            const COLORREF ink=levelInk(state.level);
            fill(card,state.level==watch::Level::Alert?ink:edge);
            fill({card.left+1,card.top+1,card.right-1,card.bottom-1},panel);
            text(strong,upperCase(box.spot.name)+(box.spot.box?L"  ·  YOUR AREA":L"  ·  200 MILES"),card.left+px(12),card.top+px(10),wide-px(24),px(18),bright);
            text(huge,state.level==watch::Level::NoData?wstring(L"—"):std::to_wstring(state.count),card.left+px(12),card.top+px(32),px(110),px(52),ink);
            text(prose,L"military aircraft now",card.left+px(130),card.top+px(40),wide-px(140),px(20),normal);
            const int day=box.since?int((utc-box.since)/86400)+1:1;
            text(prose,ready?format(L"Usual is about %.0f. Alerts above %d.",watch::usual(box),watch::ceiling(box)):
                             format(L"Still learning what is usual: day %d of 7.",std::min(day,7)),
                 card.left+px(130),card.top+px(62),wide-px(140),px(20),quiet);
            text(strong,state.level==watch::Level::NoData?L"NO DATA":ready?watch::levelName(state.level):L"LEARNING",
                 card.left+px(12),card.top+px(96),wide-px(24),px(18),ready?ink:quiet);
            button(card.left+px(12),card.bottom-px(30),L"REMOVE",false,quiet,[edit,i]{edit([i](Config& k){
                if(i<k.watchBoxes.size())k.watchBoxes.erase(k.watchBoxes.begin()+std::ptrdiff_t(i));});});
        }
        if(c.watchBoxes.empty())text(prose,L"Nothing watched yet. Add a city, or draw an area on the map. Up to four places.",left,y+px(8),right-left,px(22),quiet);
    }
}
