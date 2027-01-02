// Custom build: finding breaking events in headlines.
#include "breaking.hpp"
#include <algorithm>
#include <cwctype>
#include <iterator>
#include <initializer_list>
#include <set>

namespace hud::breaking {
namespace {
using Words=std::initializer_list<const wchar_t*>;
// Upper case, punctuation gone, a space at both ends, so whole words match.
wstring folded(const wstring& s){
    wstring out=L" ";
    for(wchar_t c:s){
        if(iswalnum(c))out+=wchar_t(towupper(c));
        else if(c!=L'\'' && c!=L'’' && out.back()!=L' ')out+=L' ';
    }
    if(out.back()!=L' ')out+=L' ';
    return out;
}
bool has(const wstring& s,const wchar_t* word){return s.find(L" "+wstring(word)+L" ")!=wstring::npos;}
bool any(const wstring& s,const Words& words){
    for(auto w:words)if(has(s,w))return true;
    return false;
}
struct Theatre {const wchar_t* name;Words places;};
const Theatre theatres[]{
    {L"Middle East",{L"IRAN",L"IRANIAN",L"IRANS",L"TEHRAN",L"ISFAHAN",L"HORMUZ",L"IRGC",L"ISRAEL",L"ISRAELI",L"ISRAELS",L"TEL AVIV",
        L"JERUSALEM",L"HAIFA",L"GAZA",L"HAMAS",L"WEST BANK",L"HEZBOLLAH",L"LEBANON",L"BEIRUT",L"SYRIA",L"DAMASCUS",L"IRAQ",L"BAGHDAD",
        L"ERBIL",L"JORDAN",L"AMMAN",L"UAE",L"DUBAI",L"ABU DHABI",L"EMIRATES",L"QATAR",L"DOHA",L"SAUDI",L"RIYADH",L"KUWAIT",L"BAHRAIN",
        L"OMAN",L"YEMEN",L"HOUTHI",L"HOUTHIS",L"SANAA",L"RED SEA",L"PERSIAN GULF",L"MIDDLE EAST",L"MIDEAST",L"KHAMENEI",L"NETANYAHU"}},
    {L"Ukraine and Russia",{L"UKRAINE",L"UKRAINIAN",L"KYIV",L"KHARKIV",L"ODESA",L"RUSSIA",L"RUSSIAN",L"MOSCOW",L"CRIMEA",L"DONETSK",L"KREMLIN",L"PUTIN",L"ZELENSKY",L"ZELENSKYY"}},
    {L"Taiwan and China",{L"TAIWAN",L"TAIWANESE",L"TAIPEI",L"SOUTH CHINA SEA",L"CHINA",L"CHINESE",L"BEIJING"}},
    {L"Korea",{L"NORTH KOREA",L"NORTH KOREAN",L"SOUTH KOREA",L"PYONGYANG",L"SEOUL",L"KIM JONG UN"}},
    {L"India and Pakistan",{L"PAKISTAN",L"PAKISTANI",L"INDIA",L"INDIAN",L"KASHMIR",L"ISLAMABAD",L"NEW DELHI",L"AFGHANISTAN",L"KABUL",L"TALIBAN"}},
    {L"Venezuela",{L"VENEZUELA",L"VENEZUELAN",L"CARACAS",L"MADURO"}},
    {L"Cuba",{L"CUBA",L"CUBAN",L"HAVANA"}},
    {L"Europe",{L"POLAND",L"POLISH",L"ESTONIA",L"LATVIA",L"LITHUANIA",L"FINLAND",L"ROMANIA",L"NATO",L"BALTIC"}},
    {L"Africa",{L"SUDAN",L"DARFUR",L"SOMALIA",L"MALI",L"NIGER",L"SAHEL",L"CONGO",L"ETHIOPIA",L"LIBYA"}},
    {L"United States",{L"US CAPITOL",L"WHITE HOUSE",L"PENTAGON",L"NEW YORK",L"WASHINGTON DC"}},
};
// Looks back, guesses ahead, or is about something else.
const Words secondHand{L"ANNIVERSARY",L"YEARS AGO",L"YEAR AGO",L"YEARS AFTER",L"YEAR AFTER",L"YEARS SINCE",L"YEAR SINCE",L"COULD",L"MIGHT",L"WOULD",
    L"WHAT IF",L"OPINION",L"ANALYSIS",L"EXPLAINER",L"EXPLAINED",L"TIMELINE",L"HOW",L"WHY",L"HISTORY",L"MOVIE",L"FILM",L"NOVEL",L"GAME",
    L"TRIAL",L"COURT",L"SENTENCED",L"CHARGED",L"LAWSUIT",L"MEMORIAL",L"REMEMBERS",L"REMEMBERING",L"MARKS",L"DOCUMENTARY",L"DRILL",L"DRILLS",L"EXERCISE"};
unsigned kindsOf(const wstring& s){
    unsigned out=0;
    const bool weather=any(s,{L"LIGHTNING",L"EARTHQUAKE",L"QUAKE",L"HURRICANE",L"STORM",L"TORNADO",L"TYPHOON"});
    const bool labour=any(s,{L"UNION",L"UNIONS",L"WORKERS",L"LABOR",L"LABOUR",L"WALKOUT",L"TEACHERS",L"NURSES",L"PILOTS",L"HUNGER STRIKE",L"GENERAL STRIKE",
        L"DEAL",L"DEALS",L"HEART ATTACK",L"SHARK",L"CYBER ATTACK",L"CYBERATTACK",L"PANIC ATTACK"});
    if(!weather && !labour && any(s,{L"STRIKE",L"STRIKES",L"STRUCK",L"AIRSTRIKE",L"AIRSTRIKES",L"ATTACK",L"ATTACKS",L"ATTACKED",L"BOMBS",L"BOMBED",
        L"BOMBING",L"BOMBARDMENT",L"EXPLOSION",L"EXPLOSIONS",L"BLAST",L"BLASTS",L"SHELLING",L"SHELLED",L"OFFENSIVE"}))out|=1u<<Strike;
    const bool weapon=any(s,{L"MISSILE",L"MISSILES",L"DRONE",L"DRONES",L"ROCKET",L"ROCKETS",L"BALLISTIC",L"BARRAGE"});
    const bool flying=any(s,{L"FIRE",L"FIRES",L"FIRED",L"LAUNCH",L"LAUNCHES",L"LAUNCHED",L"ATTACK",L"ATTACKS",L"STRIKE",L"STRIKES",L"HIT",L"HITS",
        L"SIRENS",L"INTERCEPT",L"INTERCEPTS",L"INTERCEPTED",L"INTERCEPTION",L"BARRAGE",L"ALERT",L"TARGET",L"TARGETS",L"TARGETED",L"DOWNED",L"SHOOTS DOWN",L"SHOT DOWN",L"INCOMING"});
    const bool paperwork=any(s,{L"TEST",L"TESTS",L"SALE",L"SALES",L"CONTRACT",L"BUDGET",L"PROGRAM",L"DEAL"});
    if((weapon && flying && !paperwork) || has(s,L"AIR RAID") || (has(s,L"SIRENS") && any(s,{L"SOUND",L"SOUNDS",L"SOUNDED",L"WAIL",L"BLARE"})))out|=1u<<Launch;
    const bool shuts=any(s,{L"CLOSE",L"CLOSES",L"CLOSED",L"CLOSURE",L"SHUT",L"SHUTS",L"HALT",L"HALTS",L"HALTED",L"SUSPEND",L"SUSPENDS",L"SUSPENDED",
        L"CANCEL",L"CANCELS",L"CANCELLED",L"CANCELED",L"GROUNDED"});
    if((shuts && any(s,{L"AIRSPACE",L"HORMUZ",L"FLIGHTS",L"AIRPORT",L"AIRPORTS",L"SHIPPING"})) || any(s,{L"BLOCKADE",L"BLOCKADES"}))out|=1u<<Closure;
    if(any(s,{L"KILLED",L"ASSASSINATED",L"ASSASSINATION",L"DEAD",L"TARGETED",L"CAPTURED"}) &&
       any(s,{L"SUPREME LEADER",L"PRESIDENT",L"PRIME MINISTER",L"DEFENSE MINISTER",L"DEFENCE MINISTER",L"FOREIGN MINISTER",L"GENERAL",L"COMMANDER",
              L"ARMY CHIEF",L"MILITARY CHIEF",L"LEADER",L"KHAMENEI",L"NETANYAHU"}))out|=1u<<Leader;
    if(any(s,{L"INTERNET",L"COMMUNICATIONS",L"PHONE"}) && any(s,{L"BLACKOUT",L"SHUTDOWN",L"OUTAGE",L"CUT OFF",L"CUTS OFF"}))out|=1u<<Blackout;
    if(any(s,{L"DECLARES WAR",L"DECLARED WAR",L"DECLARATION OF WAR",L"STATE OF WAR",L"AT WAR",L"ALL OUT WAR",L"FULL SCALE WAR",L"INVADES",L"INVADED",
              L"INVASION BEGINS",L"LAUNCHES INVASION"}))out|=1u<<War;
    return out;
}
vector<wstring> split(const wstring& words){
    vector<wstring> out;
    wstring one;
    for(wchar_t c:words+L","){
        if(c!=L','){one+=c;continue;}
        auto f=folded(one);
        if(f.size()>=4 && out.size()<12)out.push_back(f);
        one.clear();
    }
    return out;
}
constexpr unsigned long long hour=3600;
// An outlet writes "strikes begin" once. Three hours keeps it counted while the
// others catch up.
constexpr unsigned long long recent=3*hour;
// Emergencies at home, and the ones too urgent to wait for a second outlet.
const Words emergency{L"SHOOTING",L"SHOOTER",L"EVACUATION",L"EVACUATIONS",L"EVACUATE",L"EVACUATED",L"WILDFIRE",L"TORNADO",L"HURRICANE",
    L"EARTHQUAKE",L"FLASH FLOOD",L"EXPLOSION",L"EXPLOSIONS",L"BOMB THREAT",L"DERAILMENT",L"DERAILS",L"PLANE CRASH",L"STATE OF EMERGENCY",
    L"SHELTER IN PLACE",L"ASSASSINATION",L"LOCKDOWN",L"POWER OUTAGE",L"CHEMICAL LEAK"};
const Words atOnce{L"ACTIVE SHOOTER",L"EVACUATION ORDER",L"EVACUATION ORDERS",L"SHELTER IN PLACE",L"TORNADO WARNING",L"AMBER ALERT"};
vector<unsigned> significant(const wstring& s){
    static const Words plain{L"THAT",L"WITH",L"FROM",L"AFTER",L"OVER",L"INTO",L"WILL",L"HAVE",L"SAYS",L"SAID",L"THIS",L"MORE",L"NEAR",L"POLICE",L"PEOPLE",L"NEWS",L"LIVE"};
    vector<unsigned> out;
    for(size_t at=1,end;at<s.size();at=end+1){
        end=s.find(L' ',at);
        if(end-at<4 || any(L" "+s.substr(at,end-at)+L" ",plain))continue;
        unsigned h=2166136261u;
        for(size_t i=at;i<std::min(end,at+5);++i)h=(h^unsigned(s[i]))*16777619u;
        out.push_back(h);
    }
    std::sort(out.begin(),out.end());out.erase(std::unique(out.begin(),out.end()),out.end());
    return out;
}
int sharedWords(const vector<unsigned>& a,const vector<unsigned>& b){
    vector<unsigned> both;
    std::set_intersection(a.begin(),a.end(),b.begin(),b.end(),std::back_inserter(both));
    return int(both.size());
}
// National or local emergencies: headlines about the same one are gathered by
// the words they share, then outlets are counted.
void atHome(const vector<Headline>& all,unsigned long long utc,int scope,vector<Incident>& out){
    struct Group {vector<unsigned> words,all;std::set<wstring> outlets;vector<Headline> reports;bool urgent=false;};
    vector<Group> groups;
    vector<const Headline*> order;
    for(const auto& h:all)if(h.scope==scope && (utc<=h.utc || utc-h.utc<recent))order.push_back(&h);
    std::stable_sort(order.begin(),order.end(),[](const Headline* a,const Headline* b){return a->utc<b->utc;});
    for(const auto* h:order){
        const auto s=folded(h->title);
        const bool urgent=any(s,atOnce);
        if((!urgent && !any(s,emergency)) || any(s,secondHand))continue;
        const auto words=significant(s);
        Group* into=nullptr;
        for(auto& g:groups)if(sharedWords(g.words,words)>=2){into=&g;break;}
        if(!into){groups.push_back({});into=&groups.back();into->words=words;}
        vector<unsigned> joined;
        std::set_union(into->all.begin(),into->all.end(),words.begin(),words.end(),std::back_inserter(joined));
        into->all=std::move(joined);
        into->outlets.insert(voice(h->outlet));into->reports.push_back(*h);into->urgent|=urgent;
    }
    for(auto& g:groups){
        const int n=int(g.outlets.size());
        Incident i;i.theatre=scope==1?national:local;i.outlets=n;
        const int kind=scope==1?National:Local;
        i.by[kind]=n;
        if(scope==1?n>=5:(n>=2 || g.urgent))i.level=Level::Alert;
        else if(scope==1 && n>=3)i.level=Level::Watch;
        else continue;
        std::reverse(g.reports.begin(),g.reports.end());
        i.reports=std::move(g.reports);i.words=std::move(g.all);
        i.last=i.reports.front().utc;i.first=i.reports.back().utc;
        out.push_back(std::move(i));
    }
}
// Two of these in one headline about force is one country against another.
int powers(const wstring& s){
    const Words each[]{{L"US",L"U S",L"AMERICAN",L"PENTAGON"},{L"ISRAEL",L"ISRAELI"},{L"IRAN",L"IRANIAN",L"IRANS",L"TEHRAN"},
        {L"RUSSIA",L"RUSSIAN",L"MOSCOW"},{L"UKRAINE",L"UKRAINIAN",L"KYIV"},{L"CHINA",L"CHINESE",L"BEIJING"},{L"TAIWAN",L"TAIWANESE"},
        {L"NORTH KOREA",L"PYONGYANG"},{L"SOUTH KOREA",L"SEOUL"},{L"INDIA",L"INDIAN"},{L"PAKISTAN",L"PAKISTANI"},{L"VENEZUELA",L"VENEZUELAN"},
        {L"CUBA",L"CUBAN"},{L"SAUDI"},{L"NATO",L"POLAND",L"POLISH",L"ESTONIA",L"LATVIA",L"LITHUANIA"}};
    int n=0;
    for(const auto& p:each)n+=any(s,p);
    return n;
}
}
const wchar_t* kindName(int kind){
    static const wchar_t* names[]{L"Military strikes",L"Missiles and drones",L"Airspace or shipping closed",L"Leader killed or targeted",
        L"Internet blackout",L"War and major escalation",L"My words",L"National emergencies",L"Local emergencies"};
    return kind>=0 && kind<KindCount?names[kind]:L"";
}
int theatreCount(){return int(std::size(theatres));}
const wchar_t* theatreName(int t){
    return t==national?L"United States":t==local?L"Near you":t>=0 && t<theatreCount()?theatres[t].name:L"Anywhere";
}
Tag tag(const wstring& title,const wstring& words){
    Tag out;
    const auto s=folded(title);
    for(int t=0;t<theatreCount();++t)if(any(s,theatres[t].places)){out.theatre=t;break;}
    if(!any(s,secondHand))out.kinds=kindsOf(s);
    for(const auto& w:split(words))if(s.find(w)!=wstring::npos)out.kinds|=1u<<Custom;
    return out;
}
unsigned long long subjects(const wstring& text){
    static const Words each[]{{L"IRAN",L"IRANIAN",L"IRANS",L"TEHRAN",L"KHAMENEI",L"IRGC"},{L"ISRAEL",L"ISRAELI",L"ISRAELS",L"TEL AVIV",L"NETANYAHU",L"IDF"},
        {L"GAZA",L"HAMAS"},{L"HEZBOLLAH",L"LEBANON",L"BEIRUT"},{L"HORMUZ"},{L"SAUDI",L"RIYADH"},{L"IRAQ",L"BAGHDAD"},{L"YEMEN",L"HOUTHI",L"HOUTHIS"},
        {L"SYRIA",L"DAMASCUS"},{L"RUSSIA",L"RUSSIAN",L"MOSCOW",L"PUTIN",L"KREMLIN"},{L"UKRAINE",L"UKRAINIAN",L"KYIV",L"ZELENSKY",L"ZELENSKYY"},
        {L"CHINA",L"CHINESE",L"BEIJING"},{L"TAIWAN",L"TAIPEI"},{L"NORTH KOREA",L"PYONGYANG",L"KIM JONG UN"},{L"PAKISTAN",L"PAKISTANI"},{L"INDIA",L"INDIAN"},
        {L"VENEZUELA",L"MADURO"},{L"CUBA",L"CUBAN",L"HAVANA"},{L"NATO"},{L"OIL",L"CRUDE",L"OPEC"},{L"NUCLEAR",L"URANIUM"},{L"CEASEFIRE",L"CEASE FIRE"}};
    const auto s=folded(text);
    unsigned long long out=0;
    for(size_t i=0;i<std::size(each);++i)if(any(s,each[i]))out|=1ull<<i;
    return out;
}
wstring voice(const wstring& outlet){
    auto s=folded(outlet);
    const std::pair<const wchar_t*,const wchar_t*> same[]{{L" CNBC ",L"CNBC"},{L" NPR ",L"NPR"},{L" CBS ",L"CBS"},{L" BBC ",L"BBC"},
        {L" NY TIMES ",L"NYT"},{L" NYT ",L"NYT"},{L" WSJ ",L"WSJ"},{L" AL JAZEERA ",L"AL JAZEERA"},{L" KYIV ",s.find(L" POST ")!=wstring::npos?L"KYIV POST":L"KYIV INDEPENDENT"}};
    for(auto [start,name]:same)if(s.rfind(start,0)==0)return name;
    return s;
}
vector<Incident> find(const vector<Headline>& all,unsigned long long utc,const Options& options){
    struct Count {
        std::set<wstring> now,kind[KindCount],between,blocks[8];
        vector<Headline> reports;
    };
    std::map<int,Count> each;
    const bool war=options.kinds&(1u<<War);
    // War is judged from the four things that make one, asked for or not.
    const unsigned heavy=(1u<<Strike)|(1u<<Launch)|(1u<<Closure)|(1u<<Leader)|(1u<<War);
    const unsigned listen=(options.kinds&~(1u<<War))|(war?heavy:0)|(options.words.empty()?0:1u<<Custom);
    for(const auto& h:all){
        const auto t=tag(h.title,options.words);
        const unsigned kinds=t.kinds&listen;
        // Without a place it is not news of anywhere, except for the asked for words.
        if(!kinds || (t.theatre<0 && !(kinds&(1u<<Custom))))continue;
        const unsigned long long age=utc>h.utc?utc-h.utc:0;
        if(age>=25*hour)continue;
        auto& c=each[t.theatre];
        const auto who=voice(h.outlet);
        if(age<recent){
            c.now.insert(who);
            for(int k=0;k<KindCount;++k)if(kinds&(1u<<k))c.kind[k].insert(who);
            if((kinds&((1u<<Strike)|(1u<<Launch))) && powers(folded(h.title))>=2)c.between.insert(who);
        }else if(age>=2*recent && age/recent<std::size(c.blocks))c.blocks[age/recent].insert(who); // The hours between may be this same event.
        if(age<6*hour)c.reports.push_back(h);
    }
    vector<Incident> out;
    for(auto& [theatre,c]:each){
        Incident i;i.theatre=theatre;i.outlets=int(c.now.size());
        for(int k=0;k<KindCount;++k)i.by[k]=int(c.kind[k].size());
        // The usual stretch: the middle one, among those that had anything.
        vector<int> busy;
        for(const auto& b:c.blocks)if(!b.empty())busy.push_back(int(b.size()));
        std::sort(busy.begin(),busy.end());
        if(busy.size()>=3)i.usual=busy[busy.size()/2];
        const int alertAt=std::max(5,i.usual*2+2),watchAt=std::max(3,i.usual+i.usual/2+1);
        int kinds=0;
        for(int k:{Strike,Launch,Closure,Leader})kinds+=i.by[k]>=3;
        if(theatre>=0 && war && (i.by[War]>=4 || (kinds>=2 && i.outlets>=std::max(6,alertAt)) ||
                                  (int(c.between.size())>=4 && i.outlets>=alertAt)))i.level=Level::War;
        else if(i.by[Custom]>=2)i.level=Level::Alert;
        else if(theatre>=0){
            int most=0;
            for(int k=0;k<KindCount;++k)if(k!=War && (options.kinds&(1u<<k)))most=std::max(most,i.by[k]);
            if(most>=alertAt)i.level=Level::Alert;
            else if(most>=watchAt)i.level=Level::Watch;
        }
        if(i.level==Level::None)continue;
        std::sort(c.reports.begin(),c.reports.end(),[](const Headline& a,const Headline& b){return a.utc>b.utc;});
        i.reports=std::move(c.reports);
        i.last=i.reports.front().utc;i.first=i.reports.back().utc;
        out.push_back(std::move(i));
    }
    if(options.kinds&(1u<<National))atHome(all,utc,1,out);
    if(options.kinds&(1u<<Local))atHome(all,utc,2,out);
    std::stable_sort(out.begin(),out.end(),[](const Incident& a,const Incident& b){
        return a.level!=b.level?a.level>b.level:a.outlets>b.outlets;});
    return out;
}
vector<const Incident*> Memory::news(const vector<Incident>& now,unsigned long long utc){
    vector<const Incident*> out;
    for(const auto& i:now){
        if(i.level<Level::Alert)continue;
        if(i.theatre==national || i.theatre==local){
            Home* known=nullptr;
            for(auto& h:home)if(h.theatre==i.theatre && utc<h.seen+6*hour && sharedWords(h.words,i.words)>=2){known=&h;break;}
            if(known){known->seen=utc;continue;}
            home.push_back({i.theatre,i.words,utc});
            if(home.size()>40)home.erase(home.begin());
            out.push_back(&i);continue;
        }
        auto& t=told[i.theatre];
        if(t.seen && utc>t.seen+3*hour)t={}; // Long quiet: this is a new event.
        t.seen=utc;
        unsigned kinds=0;
        // A launch or a leader is worse news. Another wording of the same is not.
        for(int k:{Launch,Closure,Leader})if(i.by[k]>=3)kinds|=1u<<k;
        const bool worse=i.level>t.level;
        const bool added=(kinds&~t.kinds)!=0 && utc>=t.at+1800;
        if(worse || added){t.level=std::max(t.level,i.level);t.kinds|=kinds;t.at=utc;out.push_back(&i);}
    }
    return out;
}
wstring title(const Incident& i){
    const wchar_t* what=i.level==Level::War?L"WAR ALERT":i.level==Level::Alert?L"ALERT":L"WATCH";
    return wstring(L"INTMON ")+what+L": "+theatreName(i.theatre);
}
wstring detail(const Incident& i){
    wstring what;
    static const wchar_t* shortly[]{L"strikes",L"missiles or drones",L"closures",L"a leader targeted",L"internet blackout",L"war",L"your words",L"national emergency",L"local emergency"};
    for(int k=0;k<KindCount;++k)if(i.by[k]>=2)what+=(what.empty()?L"":L", ")+wstring(shortly[k]);
    auto out=std::to_wstring(i.outlets)+L" outlets in the last 3 hours";
    if(!what.empty())out+=L": "+what;
    if(!i.reports.empty())out+=L". "+i.reports.front().title;
    return out;
}
}
