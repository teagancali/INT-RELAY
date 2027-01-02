#include "ai.hpp"
#include "instruments.hpp"
#include "wire.hpp"
#include <utility>
#include "blocks.hpp"
#include "assist.hpp"
#include "screensaver.hpp"
#include <algorithm>
#include <cmath>
#include <map>
#include <unordered_map>
#include <objidl.h>
#include <gdiplus.h>
#include "ai-star.hpp"
#include "map-symbols.hpp"

// Custom build: the News page. Everything is drawn with GDI into one bitmap,
// at most once a second. The two moving strips are drawn once and then slid.
namespace hud {
namespace {
constexpr COLORREF ground=RGB(0,0,0),panel=RGB(6,7,8),bar=RGB(20,21,23),edge=RGB(44,45,48),
    bright=RGB(236,238,240),normal=RGB(196,199,203),quiet=RGB(122,126,132),faint=RGB(72,75,80),
    amber=RGB(255,176,64),red=RGB(255,88,69),green=RGB(86,214,122),ice=RGB(120,200,232);
struct Feed {const wchar_t *name,*url;Wire::Topic topic;int every;};
constexpr Feed feeds[]{
    {L"BBC",L"https://feeds.bbci.co.uk/news/world/rss.xml",Wire::World,120},
    {L"Al Jazeera",L"https://www.aljazeera.com/xml/rss/all.xml",Wire::World,120},
    {L"Guardian",L"https://www.theguardian.com/world/rss",Wire::World,180},
    {L"NY Times",L"https://rss.nytimes.com/services/xml/rss/nyt/World.xml",Wire::World,180},
    {L"Wash Post",L"https://feeds.washingtonpost.com/rss/world",Wire::World,240},
    {L"WSJ World",L"https://feeds.content.dowjones.io/public/rss/RSSWorldNews",Wire::World,240},
    {L"France 24",L"https://www.france24.com/en/rss",Wire::World,180},
    {L"Sky News",L"https://feeds.skynews.com/feeds/rss/world.xml",Wire::World,180},
    {L"NPR World",L"https://feeds.npr.org/1004/rss.xml",Wire::World,240},
    {L"CBS World",L"https://www.cbsnews.com/latest/rss/world",Wire::World,240},
    {L"Yonhap",L"https://en.yna.co.kr/RSS/news.xml",Wire::World,180},
    {L"SCMP",L"https://www.scmp.com/rss/91/feed",Wire::World,240},
    {L"NPR",L"https://feeds.npr.org/1003/rss.xml",Wire::Nation,180},
    {L"CBS News",L"https://www.cbsnews.com/latest/rss/us",Wire::Nation,180},
    {L"ABC News",L"https://abcnews.go.com/abcnews/usheadlines",Wire::Nation,180},
    {L"Fox News",L"https://moxie.foxnews.com/google-publisher/us.xml",Wire::Nation,180},
    {L"NBC News",L"https://feeds.nbcnews.com/nbcnews/public/news",Wire::Nation,180},
    {L"NYT Front",L"https://rss.nytimes.com/services/xml/rss/nyt/HomePage.xml",Wire::Nation,180},
    {L"The Hill",L"https://thehill.com/news/feed/",Wire::Nation,180},
    {L"Politico",L"https://rss.politico.com/politics-news.xml",Wire::Nation,240},
    {L"Pentagon",L"https://www.war.gov/DesktopModules/ArticleCS/RSS.ashx?max=10&ContentType=1&Site=945",Wire::Conflict,600},
    {L"Defense News",L"https://www.defensenews.com/arc/outboundfeeds/rss/",Wire::Conflict,300},
    {L"US Defense",L"https://www.defense.gov/DesktopModules/ArticleCS/RSS.ashx?ContentType=1&Site=945&max=20",Wire::Conflict,900},
    {L"United Nations",L"https://press.un.org/en/rss.xml",Wire::World,900},
    {L"Mil Times",L"https://www.militarytimes.com/arc/outboundfeeds/rss/",Wire::Conflict,300},
    {L"Breaking Def",L"https://breakingdefense.com/feed/",Wire::Conflict,300},
    {L"The War Zone",L"https://www.twz.com/feed",Wire::Conflict,600},
    {L"USNI News",L"https://news.usni.org/feed",Wire::Conflict,900},
    {L"Naval News",L"https://www.navalnews.com/feed/",Wire::Conflict,600},
    {L"Kyiv Indep",L"https://kyivindependent.com/news-archive/rss/",Wire::Conflict,180},
    {L"Kyiv Post",L"https://www.kyivpost.com/feed",Wire::Conflict,240},
    {L"MarketWatch",L"https://feeds.content.dowjones.io/public/rss/mw_topstories",Wire::Markets,180},
    {L"CNBC",L"https://www.cnbc.com/id/100003114/device/rss/rss.html",Wire::Markets,120},
    {L"CNBC World",L"https://www.cnbc.com/id/100727362/device/rss/rss.html",Wire::Markets,240},
    {L"CNBC Econ",L"https://www.cnbc.com/id/20910258/device/rss/rss.html",Wire::Markets,240},
    {L"CNBC Tech",L"https://www.cnbc.com/id/19854910/device/rss/rss.html",Wire::Markets,240},
    {L"Fed Reserve",L"https://www.federalreserve.gov/feeds/press_all.xml",Wire::Markets,900},
    {L"OilPrice",L"https://oilprice.com/rss/main",Wire::Markets,300},
    {L"gCaptain",L"https://gcaptain.com/feed/",Wire::Markets,600},
    {L"BleepingComp",L"https://www.bleepingcomputer.com/feed/",Wire::Cyber,300},
    {L"Hacker News",L"https://feeds.feedburner.com/TheHackersNews",Wire::Cyber,300},
    {L"The Record",L"https://therecord.media/feed",Wire::Cyber,300},
    {L"Krebs",L"https://krebsonsecurity.com/feed/",Wire::Cyber,900},
    {L"Ars Technica",L"https://feeds.arstechnica.com/arstechnica/index",Wire::Cyber,300},
    {L"The Verge",L"https://www.theverge.com/rss/index.xml",Wire::Cyber,300},
    {L"SpaceNews",L"https://spacenews.com/feed/",Wire::Cyber,600},
    {L"NASA",L"https://www.nasa.gov/feed/",Wire::Cyber,900},
};
struct Region {const wchar_t* name;std::initializer_list<const wchar_t*> keys;};
const Region regions[]{
    {L"IRAN / HORMUZ",{L"IRAN",L"IRANIAN",L"IRANIANS",L"TEHRAN",L"HORMUZ",L"IRGC"}},
    {L"GAZA / LEBANON",{L"ISRAEL",L"ISRAELI",L"GAZA",L"HAMAS",L"WEST BANK",L"NETANYAHU",L"HEZBOLLAH",L"LEBANON",L"BEIRUT"}},
    {L"UKRAINE / RUSSIA",{L"UKRAINE",L"UKRAINIAN",L"KYIV",L"RUSSIA",L"RUSSIAN",L"MOSCOW",L"PUTIN",L"KREMLIN",L"ZELENSKY",L"ZELENSKYY"}},
    {L"TAIWAN / CHINA",{L"TAIWAN",L"TAIWANESE",L"TAIPEI",L"SOUTH CHINA SEA",L"CHINA",L"CHINESE",L"BEIJING"}},
    {L"KOREAN PENINSULA",{L"NORTH KOREA",L"NORTH KOREAN",L"N KOREA",L"N KOREAN",L"PYONGYANG",L"KIM JONG UN"}},
    {L"RED SEA / YEMEN",{L"YEMEN",L"YEMENI",L"HOUTHI",L"HOUTHIS",L"RED SEA",L"BAB EL MANDEB"}},
    {L"SYRIA / IRAQ",{L"SYRIA",L"SYRIAN",L"DAMASCUS",L"IRAQ",L"IRAQI",L"BAGHDAD"}},
    {L"PAKISTAN / AFGHANISTAN",{L"PAKISTAN",L"PAKISTANI",L"KASHMIR",L"ISLAMABAD",L"AFGHANISTAN",L"AFGHAN",L"KABUL",L"TALIBAN"}},
    {L"CUBA",{L"CUBA",L"CUBAN",L"CUBANS",L"HAVANA"}},
    {L"VENEZUELA",{L"VENEZUELA",L"VENEZUELAN",L"CARACAS",L"MADURO"}},
    {L"SUDAN / SAHEL / SOMALIA",{L"SUDAN",L"SUDANESE",L"DARFUR",L"MALI",L"NIGER",L"SAHEL",L"SOMALIA",L"SOMALI",L"AL SHABAAB"}},
    {L"MEXICO / CARTELS",{L"CARTEL",L"CARTELS",L"SINALOA",L"MEXICO",L"MEXICAN"}},
};
// Roughly where each of those is, for what has a position instead of words.
struct Box {double south,north,west,east;};
constexpr Box regionBoxes[]{
    {24,40,44,64},{29,34.7,33,37},{44,70,22,60},{18,45,105,125},{33,43,124,131},{11,30,32,50},
    {29,38,35.5,48.5},{23,38,60,78},{19,24,-85,-74},{.5,13,-73.5,-59},{-2,23,-12,52},{14.5,33,-118,-86}};
static_assert(std::size(regionBoxes)==std::size(regions));
// Public RSS feeds in other languages. They are read only while the local model
// is there to put their headlines into English.
struct Foreign {const wchar_t* name;const wchar_t* url;const wchar_t* language;};
constexpr Foreign foreignFeeds[]{
    {L"Le Monde",L"https://www.lemonde.fr/rss/une.xml",L"FR"},
    {L"Tagesschau",L"https://www.tagesschau.de/index~rss2.xml",L"DE"},
    {L"El País",L"https://feeds.elpais.com/mrss-s/pages/ep/site/elpais.com/portada",L"ES"},
    {L"ANSA",L"https://www.ansa.it/sito/ansait_rss.xml",L"IT"},
    {L"NHK",L"https://www3.nhk.or.jp/rss/news/cat0.xml",L"JA"},
    {L"BBC Arabic",L"https://feeds.bbci.co.uk/arabic/rss.xml",L"AR"},
    {L"Al Jazeera AR",L"https://www.aljazeera.net/aljazeerarss/a7c186be-1baa-4bd4-9d80-a84db769f779/73d0e1b4-532f-45ef-b135-bfdff8b8cab9",L"AR"},
    {L"BBC Persian",L"https://feeds.bbci.co.uk/persian/rss.xml",L"FA"},
    {L"Meduza",L"https://meduza.io/rss/all",L"RU"},
    {L"Ukr. Pravda",L"https://www.pravda.com.ua/rss/",L"UK"}};
const std::initializer_list<const wchar_t*> fighting{
    L"STRIKES",L"AIRSTRIKE",L"AIRSTRIKES",L"ATTACK",L"ATTACKS",L"ATTACKED",L"MISSILE",L"MISSILES",L"DRONE",L"DRONES",L"WAR",L"KILLED",
    L"KILLS",L"TROOPS",L"MILITARY",L"BOMB",L"BOMBING",L"BOMBED",L"INVASION",L"SANCTIONS",L"BLOCKADE",L"NUCLEAR",L"WARSHIP",L"WARSHIPS",
    L"STRIKE",L"BLAST",L"BLASTS",L"SIRENS",L"INTERCEPT",L"INTERCEPTS",L"INTERCEPTED",L"ROCKETS",L"AIRSPACE",L"CEASEFIRE",L"SHELLING",L"HOSTAGE",L"HOSTAGES",L"COUP",L"EXPLOSION",L"EXPLOSIONS",L"NAVY",L"CLASHES",L"OFFENSIVE",L"MILITANTS"};
wstring folded(wstring s){
    CharUpperBuffW(s.data(),DWORD(s.size()));
    for(auto& ch:s)if(!iswalnum(ch))ch=L' ';
    s.erase(std::unique(s.begin(),s.end(),[](auto a,auto b){return a==L' ' && b==L' ';}),s.end());
    return L" "+s+L" ";
}
bool mentions(const wstring& s,const std::initializer_list<const wchar_t*>& keys){
    for(auto key:keys){
        const size_t n=wcslen(key);
        for(size_t at=s.find(key);at!=wstring::npos;at=s.find(key,at+1))
            if(at && s[at-1]==L' ' && at+n<s.size() && s[at+n]==L' ')return true;
    }
    return false;
}
// The words that carry a headline, as sorted hashes.
vector<uint32_t> gist(const wstring& s){
    static const std::set<wstring> plain{L"THAT",L"WITH",L"FROM",L"AFTER",L"OVER",L"INTO",L"WILL",L"HAVE",L"SAYS",L"SAID",L"THIS",L"WHAT",
        L"WHEN",L"THEY",L"THEIR",L"ABOUT",L"MORE",L"THAN",L"AMID",L"BEEN",L"WERE",L"COULD",L"WOULD",L"NEWS",L"LIVE",L"UPDATES",L"YEAR",L"YEARS",L"WHILE",L"WHERE"};
    vector<uint32_t> out;
    size_t at=0;
    while(at<s.size()){
        auto end=s.find(L' ',at);
        if(end==wstring::npos)end=s.size();
        if(end-at>=4 || (end-at==3 && iswdigit(s[at]))){
            auto word=s.substr(at,end-at);
            if(!plain.count(word)){
                if(word.size()>5)word.resize(5); // Strike, strikes and striking meet here.
                uint32_t h=2166136261u;
                for(auto ch:word)h=(h^ch)*16777619u;
                out.push_back(h);
            }
        }
        at=end+1;
    }
    std::sort(out.begin(),out.end());out.erase(std::unique(out.begin(),out.end()),out.end());
    return out;
}
template<class T> bool ready(std::future<T>& f){
    return f.valid() && f.wait_for(std::chrono::seconds(0))==std::future_status::ready;
}
wstring upperCase(wstring s){CharUpperBuffW(s.data(),DWORD(s.size()));return s;}
wstring grouped(double v,int decimals){
    auto s=format(L"%.*f",decimals,v);
    auto dot=s.find(L'.');
    if(dot==wstring::npos)dot=s.size();
    for(int i=int(dot)-3;i>(s[0]==L'-'?1:0);i-=3)s.insert(size_t(i),L",");
    return s;
}
wstring ago(Tick then,Tick now){
    const Tick d=now>then?now-then:0;
    return d<60?format(L"%llus",d):d<3600?format(L"%llum",d/60):d<172800?format(L"%lluh",d/3600):format(L"%llud",d/86400);
}
// After this computer's own clock, the first ones that fit are shown, from west
// to east. Los Angeles comes first in line for room.
struct Zone {const wchar_t *city,*key;int east;};
constexpr Zone zones[]{{L"LOS ANGELES",L"Pacific Standard Time",0},{L"NEW YORK",L"Eastern Standard Time",1},{L"LONDON",L"GMT Standard Time",2},
    {L"SYDNEY",L"AUS Eastern Standard Time",5},{L"TOKYO",L"Tokyo Standard Time",4},{L"TAIPEI",L"Taipei Standard Time",3}};
wstring clockIn(const wchar_t* key){
    static std::map<wstring,DYNAMIC_TIME_ZONE_INFORMATION> cache;
    if(cache.empty()){
        DYNAMIC_TIME_ZONE_INFORMATION info{};
        for(DWORD i=0;EnumDynamicTimeZoneInformation(i,&info)==ERROR_SUCCESS;++i)cache[info.TimeZoneKeyName]=info;
    }
    auto it=cache.find(key);
    if(it==cache.end())return L"--:--";
    SYSTEMTIME utc{},local{};GetSystemTime(&utc);
    if(!SystemTimeToTzSpecificLocalTimeEx(&it->second,&utc,&local))return L"--:--";
    return clockText(local.wHour,local.wMinute);
}
enum Role {Tanker,Recon,Transport,Helicopter,Fighter,Trainer,Other,RoleCount};
const wchar_t* roleNames[]{L"TANKER",L"RECON / COMMAND",L"TRANSPORT",L"HELICOPTER",L"FIGHTER / BOMBER",L"TRAINER",L"OTHER"};
// The same lists color the map, so both always agree.
Role roleOf(const wstring& type){return Role(int(forceRole(type))-1);}
constexpr const wchar_t* places[]{L"N AM",L"EUR",L"MIDEAST",L"ASIA",L"ELSE"};
int placeOf(double lat,double lon){
    if(lat>14 && lon>-170 && lon<-50)return 0;
    if(lat>=12 && lat<=42 && lon>=33 && lon<=63)return 2;
    if(lat>34 && lon>-25 && lon<45)return 1;
    if((lon>63 || lon<-150) && lat>-50)return 3;
    return 4;
}
}

const wchar_t* Wire::topicName(int t){
    constexpr const wchar_t* names[]{L"World",L"United States",L"Local",L"Conflict & defense",L"Markets & energy",L"Cyber, tech & space"};
    return t>=0 && t<TopicCount?names[t]:L"All";
}
COLORREF Wire::topicColor(int t){
    constexpr COLORREF colors[]{RGB(120,200,232),RGB(132,170,255),RGB(240,208,110),RGB(255,118,92),RGB(110,214,150),RGB(200,150,245)};
    return t>=0 && t<TopicCount?colors[t]:normal;
}
Wire::~Wire(){
    release();tapeStrip.release();crawlStrip.release();crawlNext.release();
    for(auto f:{mono,strong,prose,small,title,body,huge})if(f)DeleteObject(f);
}
void Wire::Strip::release(){
    if(dc){SelectObject(dc,old);DeleteDC(dc);dc=nullptr;}
    if(bitmap){DeleteObject(bitmap);bitmap=nullptr;}
    width=height=0;links.clear();
}
void Wire::Strip::steal(Strip& other){
    release();
    std::swap(dc,other.dc);std::swap(bitmap,other.bitmap);std::swap(old,other.old);
    std::swap(width,other.width);std::swap(height,other.height);links.swap(other.links);
}
bool Wire::Strip::make(HDC like,int w,int h){
    release();
    BITMAPINFO info{};auto& b=info.bmiHeader;
    b.biSize=sizeof(b);b.biWidth=w;b.biHeight=-h;b.biPlanes=1;b.biBitCount=32;
    void* bits=nullptr;
    bitmap=CreateDIBSection(like,&info,DIB_RGB_COLORS,&bits,nullptr,0);
    if(!bitmap)return false;
    dc=CreateCompatibleDC(like);old=SelectObject(dc,bitmap);
    width=w;height=h;at=0;
    return true;
}
void Wire::release(){
    if(page){SelectObject(page,old);DeleteDC(page);page=nullptr;}
    if(bitmap){DeleteObject(bitmap);bitmap=nullptr;}
    width=height=0;
}
// The built-in list, then whatever Settings adds. Local feeds count only
// when they cover the chosen city.
void Wire::reconcile(const Config& c){
    wstring now=c.wireOff+format(L"|%.3f,%.3f",c.place.lat,c.place.lon);
    for(const auto& f:c.feeds)if(f.on)now+=L"|"+f.url;
    const bool translate=c.aiEnabled && ai::installed();
    if(translate)now+=L"|translate";
    if(!sources.empty() && now==signature)return;
    signature=now;
    struct Want {wstring name,url;int topic;int every;bool home=false;wstring language{};};
    vector<Want> want;
    std::set<wstring> have;
    for(const auto& f:feeds){want.push_back({f.name,f.url,f.topic,f.every});have.insert(f.url);}
    for(const auto& f:c.feeds){
        if(!f.on || !reportUrl(f.url) || !have.insert(f.url).second)continue;
        if(f.topic==NewsFeed::Local && (!f.area.valid() || distanceMiles(f.area.lat,f.area.lon,c.place.lat,c.place.lon)>120))continue;
        const int topic=f.topic==NewsFeed::Local?Local:f.topic==NewsFeed::Cyber?Cyber:f.topic==NewsFeed::Conflict?Conflict:World;
        // The same outlet is often already in the list at another address.
        bool same=false;
        for(const auto& w:want)same|=upperCase(w.name)==upperCase(f.name) && w.topic==topic;
        if(!same)want.push_back({f.name,f.url,topic,240,f.home!=NewsFeed::Added});
    }
    if(translate)for(const auto& f:foreignFeeds)if(have.insert(f.url).second)want.push_back({f.name,f.url,World,600,false,f.language});
    std::stable_sort(want.begin(),want.end(),[](const Want& a,const Want& b){return a.topic<b.topic;});
    auto before=std::move(sources);
    sources.clear();
    vector<int> moved(before.size(),-1);
    for(const auto& w:want){
        Source next;next.name=w.name;next.url=w.url;next.topic=w.topic;next.home=w.home;next.language=w.language;next.every=Tick(w.every);
        for(size_t i=0;i<before.size();++i)if(before[i].url==w.url){
            moved[i]=int(sources.size());
            next.due=before[i].due;next.received=before[i].received;next.tried=before[i].tried;
            next.count=before[i].count;next.fails=before[i].fails;next.task=std::move(before[i].task);
        }
        next.on=c.wireOff.find(L"\n"+w.url+L"\n")==wstring::npos;
        sources.push_back(std::move(next));
    }
    vector<Item> kept;
    for(auto& item:items){
        const int to=item.source<int(moved.size())?moved[item.source]:-1;
        if(to<0 || !sources[to].on){known.erase(item.story.link);continue;}
        item.source=to;kept.push_back(std::move(item));
    }
    items=std::move(kept);
    for(auto& s:sources)if(!s.on)s.due=0;
    digest();
}
wstring Wire::switchedOff() const{
    wstring s;
    for(const auto& f:sources)if(!f.on)s+=(s.empty()?L"\n":L"")+f.url+L"\n";
    return s;
}
void Wire::toggle(size_t i,const Config&){
    if(i<sources.size())sources[i].on=!sources[i].on;
}
int Wire::live() const{
    int n=0;
    for(const auto& s:sources)n+=s.on && s.received && !s.fails;
    return n;
}
void Wire::merge(int source,vector<WireStory> list){
    const auto utc=utcSeconds();
    auto& s=sources[source];
    s.count=int(list.size());
    int added=0;
    for(auto& story:list){
        if(!known.insert(story.link).second)continue;
        Item item;
        item.source=source;item.topic=s.topic;item.seen=utc;item.fresh=settled;
        if(settled){item.came=lastCame=GetTickCount64();arrived(story.link);}
        auto all=folded(story.title+L" "+story.brief);
        for(size_t r=0;r<std::size(regions);++r)if(mentions(all,regions[r].keys))item.regions|=1u<<r;
        item.conflict=mentions(all,fighting);
        item.words=gist(folded(story.title));
        item.story=std::move(story);
        items.push_back(std::move(item));++added;
    }
    if(added && settled){latest=s.name;latestAt=utc;latestCount=added;}
    if(added){
        // Named by the newest of them.
        const Item* newest=nullptr;
        for(auto it=items.end()-added;it!=items.end();++it)if(!newest || it->story.utc>newest->story.utc)newest=&*it;
        note(s.name,added==1?newest->story.title:format(L"%d new · ",added)+newest->story.title);
    }
}
bool Wire::decoding() const{return lastCame && GetTickCount64()-lastCame<decodeMillis;}
void Wire::note(const wstring& source,const wstring& detail){
    arrivals.insert(arrivals.begin(),{utcSeconds(),source,detail});
    if(arrivals.size()>40)arrivals.pop_back();
}
void Wire::historyPane(const RECT& all,const Config& c){
    auto r=frame(History,all,L"Event history",L"NEWEST FIRST",green);
    const auto utc=utcSeconds();
    const int row=px(15),x=r.left+px(9),w=r.right-r.left-px(18);
    if(arrivals.empty()){text(mono,L"WAITING FOR THE FIRST UPDATE…",x,r.top,w,row,faint);return;}
    int y=r.top;
    for(const auto& a:arrivals){
        if(y+row>r.bottom)break;
        const bool fresh=a.utc+6>utc;
        if(fresh)fill({r.left,y,r.left+px(3),y+row},green);
        const auto t=c.displayTime(a.utc);
        text(small,twelveHour?clockText(t.wHour,t.wMinute):clockText(t.wHour,t.wMinute,t.wSecond),x,y,px(62),row,fresh?green:quiet);
        text(small,a.source,x+px(68),y,px(76),row,fresh?bright:normal);
        text(small,a.detail,x+px(150),y,w-px(150),row,fresh?bright:quiet);
        y+=row;
    }
}
// Sort, group reports of the same story and work out the risk panel.
void Wire::digest(){
    const auto utc=utcSeconds();
    items.erase(std::remove_if(items.begin(),items.end(),[&](const Item& i){
        const bool gone=i.story.utc+36*3600<utc;
        if(gone)known.erase(i.story.link);
        return gone;
    }),items.end());
    std::stable_sort(items.begin(),items.end(),[](const Item& a,const Item& b){return a.story.utc>b.story.utc;});
    while(items.size()>2000){known.erase(items.back().story.link);items.pop_back();}
    // Oldest first. Each story joins the closest earlier lead or starts its own.
    std::unordered_map<uint32_t,vector<int>> index;
    vector<std::set<wstring>> outlets(items.size());
    for(int i=int(items.size())-1;i>=0;--i){
        auto& item=items[i];
        item.lead=i;item.outlets=1;
        std::unordered_map<int,int> shared;
        for(auto w:item.words)if(auto it=index.find(w);it!=index.end())for(int lead:it->second)++shared[lead];
        int best=-1;double strength=0;
        for(auto [lead,n]:shared){
            const auto& other=items[lead];
            const double least=double(std::min(item.words.size(),other.words.size()));
            if(n<3 || least<3)continue;
            const double value=n/least;
            if((value>=.6 || (n>=4 && value>=.5)) && value>strength){strength=value;best=lead;}
        }
        if(best>=0)item.lead=best;
        else for(auto w:item.words)index[w].push_back(i);
        outlets[item.lead].insert(sources[item.source].name);
    }
    for(auto& item:items)item.outlets=int(outlets[item.lead].size());
    vector<std::pair<double,int>> ranked;
    std::map<int,int> newest;
    for(int i=0;i<int(items.size());++i)newest.emplace(items[i].lead,i);
    for(auto [lead,first]:newest){
        const int n=items[lead].outlets;
        if(n<2)continue;
        const double hours=double(utc-std::min(utc,items[first].story.utc))/3600;
        ranked.push_back({n*std::exp(-hours/9)*(items[first].conflict?1.5:1.),first});
    }
    std::sort(ranked.rbegin(),ranked.rend());
    top.clear();
    for(size_t i=0;i<ranked.size() && i<40;++i)top.push_back(ranked[i].second);

    risk.assign(std::size(regions),{});
    const int on=std::max(1,live());
    for(size_t r=0;r<std::size(regions);++r){
        auto& row=risk[r];
        std::map<int,int> each;
        int heavy=0;
        for(const auto& item:items){
            if(!(item.regions&(1u<<r)))continue;
            const Tick age=utc-std::min(utc,item.story.utc);
            if(age>=86400)continue;
            // One outlet that covers a single war all day must not set the score.
            if(++each[item.source]>8)continue;
            ++row.day;row.recent+=age<6*3600;heavy+=item.conflict;
            ++row.hours[23-int(age/3600)];
        }
        row.outlets=int(each.size());
        if(!row.day)continue;
        row.conflict=100*heavy/row.day;
        const double level=std::min(1.,std::sqrt(row.day/60.)),share=heavy/double(row.day),
            rise=std::clamp(row.recent*4./std::max(8,row.day)-.5,0.,1.),breadth=std::min(1.,row.outlets/(on*.5));
        row.score=int(std::round(100*(.35*level+.30*share+.15*rise+.20*breadth)*std::min(1.,row.day/4.)));
    }
}
bool Wire::step(const Config& c,bool visible){
    const auto utc=utcSeconds();
    if(!began)began=GetTickCount64();
    const auto before=sources.size();
    reconcile(c);
    bool changed=before!=sources.size(),arrived=false;
    int running=0;
    for(size_t i=0;i<sources.size();++i){
        auto& s=sources[i];
        if(ready(s.task)){
            WireReply reply;
            try{reply=s.task.get();}catch(...){}
            // While alerts are on, news keeps coming with the page closed.
            const bool core=c.alertKinds && (s.topic==World || s.topic==Nation || s.topic==Conflict || s.topic==Local);
            const Tick pace=visible?s.every:std::max<Tick>(core?180:900,s.every);
            if(!reply.answered){
                ++s.fails;s.due=utc+std::min<Tick>(1800,60ull<<std::min(5,s.fails));
            }else{
                s.fails=0;s.received=utc;s.due=utc+pace+(i*7)%23;
                if(s.on && s.language.empty()){merge(int(i),std::move(reply.stories));arrived=true;}
                else if(s.on){
                    // Ready ones go straight in. The newest few others wait for the model.
                    vector<WireStory> ready_;
                    std::sort(reply.stories.begin(),reply.stories.end(),[](const WireStory& a,const WireStory& b){return a.utc>b.utc;});
                    int asked=0;
                    for(auto& story:reply.stories){
                        if(known.count(story.link))continue;
                        story.original=story.title;story.language=s.language;story.brief.clear();
                        if(const auto held=translated.find(story.link);held!=translated.end()){
                            story.title=L"["+s.language+L"] "+held->second;ready_.push_back(std::move(story));continue;
                        }
                        if(asked>=8 || story.utc+12*3600<utc)continue;
                        ++asked;
                        const auto same=[&](const Waiting& w){return w.story.link==story.link;};
                        if(std::none_of(waiting.begin(),waiting.end(),same) && std::none_of(translating.begin(),translating.end(),same))
                            waiting.push_back({s.url,std::move(story)});
                    }
                    if(!ready_.empty()){merge(int(i),std::move(ready_));arrived=true;}
                }
            }
            changed=true;
        }
        // Coming back to the page brings a slow background timer forward.
        if(visible && s.received && s.due>s.received+s.every+30)s.due=s.received+s.every;
        running+=s.task.valid();
    }
    for(auto& s:sources){
        if(running>=8)break;
        if(!s.on || s.task.valid() || s.due>utc)continue;
        s.tried=utc;s.due=utc+600;++running;
        try{s.task=std::async(std::launch::async,fetchWire,s.url,s.home,!s.language.empty());}catch(...){break;}
    }
    if(!settled){
        bool waiting=false;
        for(const auto& s:sources)waiting|=s.on && !s.received && !s.fails;
        if(!waiting || GetTickCount64()-began>40000)settled=true;
    }
    if(ready(gateTask)){
        try{auto next=gateTask.get();if(!next.empty()){gates=std::move(next);gatesAt=utc;note(L"PORTWATCH",L"Shipping chokepoints updated");}}catch(...){}
        gateDue=utc+(gates.empty()?600:6*3600);changed=true;
    }
    if(ready(searchTask)){
        try{
            auto next=searchTask.get();
            // Another country may have been picked while this one was on its way.
            if(!next.empty() && searchesFor==(searchCountry.empty()?trendCountry(c):searchCountry)){searches=std::move(next);note(L"GOOGLE TRENDS",L"Trending searches updated");}
        }catch(...){}
        searchDue=utc+(searches.empty()?120:900);changed=true;
    }
    if(ready(craftTask)){
        try{auto next=craftTask.get();if(!next.empty()){craft=std::move(next);craftAt=utc;note(L"ADS-B",format(L"%d military aircraft",int(craft.size())));}}catch(...){}
        craftDue=utc+300;changed=true;
    }
    if(ready(quoteTask)){
        try{auto next=quoteTask.get();if(!next.empty()){quotes=std::move(next);quotesAt=utc;tapeStrip.links.clear();note(L"MARKETS",L"Prices updated");}}catch(...){}
        quoteDue=utc+180;changed=true;
    }
    if(ready(oddsTask)){
        try{auto next=oddsTask.get();if(!next.empty()){
            mergeOdds(std::move(next));oddsAt=utc;
            const auto moved=std::count_if(odds.begin(),odds.end(),[&](const WireOdds& o){return o.changed==utc;});
            note(L"POLYMARKET",moved?format(L"%d odds moved",int(moved)):format(L"%d questions checked",int(odds.size())));
        }}catch(...){}
        oddsDue=utc+(view==OsintView?30:120);changed=true;
    }
    if(ready(lineTask)){
        try{for(auto& [token,line]:lineTask.get())lines[token]=std::move(line);}catch(...){}
        for(auto& o:odds)if(auto it=lines.find(o.best().token);it!=lines.end())o.line=it->second;
        lineDue=utc+600;changed=true;
    }
    if(ready(agendaTask)){
        bool ok=false;
        try{
            // Keep the last good half when only one of the services answers.
            auto next=agendaTask.get();
            ok=!next.events.empty() && !next.notices.empty();
            if(!next.events.empty())agenda.events=std::move(next.events);
            if(!next.notices.empty()){agenda.notices=std::move(next.notices);agendaAt=utc;note(L"NOTICES",L"Official notices updated");}
        }catch(...){}
        agendaDue=utc+(ok?6*3600:3600);changed=true;
    }
    // The watch board needs two of these even while the page is closed.
    unsigned watching=watch::wanted(c);
    if(view==GlobeView)watching|=1u<<int(WatchWhat::Military);
    constexpr unsigned aircraft=(1u<<int(WatchWhat::Military))|(1u<<int(WatchWhat::Tankers))|(1u<<int(WatchWhat::Recon))|
                                (1u<<int(WatchWhat::Airlift))|(1u<<int(WatchWhat::Combat));
    if(!visible){
        try{
            if((watching&aircraft) && !craftTask.valid() && utc>=craftDue){craftDue=utc+300;craftTask=std::async(std::launch::async,fetchMilitary);}
            if((watching&(1u<<int(WatchWhat::Internet))) && !agendaTask.valid() && utc>=agendaDue){agendaDue=utc+3600;agendaTask=std::async(std::launch::async,fetchAgenda);}
        }catch(...){}
    }
    if(visible){
        try{
            if(!oddsTask.valid() && utc>=oddsDue){oddsDue=utc+120;oddsTask=std::async(std::launch::async,fetchOdds,nullptr);}
            if(!lineTask.valid() && utc>=lineDue && !odds.empty()){
                // Every question the big card can turn to has a chart.
                vector<int> all(odds.size());
                for(size_t i=0;i<all.size();++i)all[i]=int(i);
                vector<wstring> want;
                for(int i:oddsTurns(odds,all,6))if(!odds[i].best().token.empty())want.push_back(odds[i].best().token);
                // And the ones the desk is showing.
                for(const auto& token:deskTokens)if(std::find(want.begin(),want.end(),token)==want.end())want.push_back(token);
                lineDue=utc+600;lineTask=std::async(std::launch::async,fetchOddsLines,std::move(want));
            }
            if(!agendaTask.valid() && utc>=agendaDue){agendaDue=utc+3600;agendaTask=std::async(std::launch::async,fetchAgenda);}
            if(!gateTask.valid() && utc>=gateDue){gateDue=utc+600;gateTask=std::async(std::launch::async,fetchGates);}
            const auto country=searchCountry.empty()?trendCountry(c):searchCountry;
            if(!searchTask.valid() && view==NewsView && (utc>=searchDue || country!=searchesFor)){
                if(country!=searchesFor){searches.clear();searchesFor=country;scrolls[Searches]=0;}
                searchDue=utc+900;searchTask=std::async(std::launch::async,fetchTrends,country);
            }
            if(!craftTask.valid() && utc>=craftDue){craftDue=utc+300;craftTask=std::async(std::launch::async,fetchMilitary);}
            if(!quoteTask.valid() && utc>=quoteDue){quoteDue=utc+180;quoteTask=std::async(std::launch::async,fetchQuotes);}
        }catch(...){}
    }
    if(arrived)digest();
    changed|=translateStep(c,visible);
    changed|=think(c,visible);
    changed|=breakingStep(c,visible);
    changed|=pictureStep();
    changed|=briefStep(c,visible);
    changed|=watchStep(c,visible);
    changed|=cardStep();
    if(visible)changed|=away(c);
    return changed;
}
int Wire::find(const wstring& link)const{
    for(size_t i=0;i<items.size();++i)if(items[i].story.link==link)return int(i);
    return -1;
}
// One line for each story, the newest report of it.
vector<int> Wire::choose(int topic)const{
    vector<int> out;
    std::set<int> leads;
    for(int i=0;i<int(items.size()) && out.size()<120;++i)
        if(items[i].topic==topic && leads.insert(items[i].lead).second)out.push_back(i);
    return out;
}

#include "wire-ai.inc"
#include "wire-watch.inc"
#include "wire-breaking.inc"
#include "wire-osint.inc"
#include "wire-assist.inc"
#include "wire-globe.inc"
// ---------------------------------------------------------------- drawing
void Wire::fonts(int dpi){
    if(scale==dpi && mono)return;
    scale=dpi;
    for(auto f:{mono,strong,prose,small,title,body,huge})if(f)DeleteObject(f);
    auto make=[&](int size,int weight,const wchar_t* face){
        return CreateFontW(-px(size),0,0,0,weight,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,face);
    };
    mono=make(12,FW_NORMAL,L"Consolas");strong=make(12,FW_BOLD,L"Consolas");small=make(11,FW_NORMAL,L"Consolas");
    prose=make(14,FW_NORMAL,L"Bahnschrift SemiCondensed");
    title=make(22,FW_SEMIBOLD,L"Bahnschrift SemiCondensed");body=make(14,FW_NORMAL,L"Segoe UI");huge=make(44,FW_SEMIBOLD,L"Bahnschrift SemiCondensed");
}
void Wire::fill(const RECT& r,COLORREF color)const{
    SetDCBrushColor(page,color);FillRect(page,&r,HBRUSH(GetStockObject(DC_BRUSH)));
}
void Wire::text(HFONT font,const wstring& s,int x,int y,int w,int h,COLORREF color,UINT align)const{
    if(w<=0 || s.empty())return;
    // Hundreds of lines a drawing. Measure once instead of using DrawText.
    SelectObject(page,font);SetTextColor(page,color);SetBkMode(page,TRANSPARENT);
    TEXTMETRICW metrics{};GetTextMetricsW(page,&metrics);
    const int top=y+(h-int(metrics.tmHeight))/2;
    int fit=0;SIZE size{};
    GetTextExtentExPointW(page,s.c_str(),int(s.size()),w,&fit,nullptr,&size);
    // A line cut short can be slid along to read the rest of it.
    if(fit<int(s.size()) && drawing>=0){
        SIZE whole{};GetTextExtentPoint32W(page,s.c_str(),int(s.size()),&whole);
        const int over=std::max(0,int(whole.cx)-w);
        reach[drawing]=std::max(reach[drawing],over);
        const int by=std::min(slides[drawing],over);
        if(by>0){
            int skip=0;SIZE passed{};
            GetTextExtentExPointW(page,s.c_str(),int(s.size()),by,&skip,nullptr,&passed);
            const int held=drawing;const_cast<Wire*>(this)->drawing=-1;
            // One more at the far end, so that the last letter shows.
            text(font,s.substr(size_t(std::min<int>(skip+(by>=over?1:0),int(s.size())-1))),x,y,w,h,color,align);
            const_cast<Wire*>(this)->drawing=held;
            return;
        }
    }
    if(fit>=int(s.size())){
        const int left=align==DT_RIGHT?x+w-size.cx:align==DT_CENTER?x+(w-size.cx)/2:x;
        ExtTextOutW(page,left,top,0,nullptr,s.c_str(),UINT(s.size()),nullptr);
        return;
    }
    SIZE dots{};GetTextExtentPoint32W(page,L"…",1,&dots);
    if(dots.cx>=w)return;
    GetTextExtentExPointW(page,s.c_str(),int(s.size()),w-dots.cx,&fit,nullptr,&size);
    while(fit>0 && s[size_t(fit)-1]==L' ')--fit;
    auto cut=s.substr(0,size_t(fit))+L"…";
    ExtTextOutW(page,x,top,0,nullptr,cut.c_str(),UINT(cut.size()),nullptr);
}
RECT Wire::frame(Pane id,const RECT& r,const wstring& name,const wstring& note,COLORREF accent){
    panes[id]=r;
    drawing=-1;reach[id]=0;
    fill(r,edge);
    fill({r.left+1,r.top+1,r.right-1,r.bottom-1},panel);
    const int h=px(21);
    fill({r.left+1,r.top+1,r.right-1,r.top+h},bar);
    fill({r.left+1,r.top+1,r.left+px(4),r.top+h},accent);
    text(strong,upperCase(name),r.left+px(11),r.top+1,r.right-r.left-px(20),h-1,accent);
    SIZE size{};SelectObject(page,strong);
    auto up=upperCase(name);
    GetTextExtentPoint32W(page,up.c_str(),int(up.size()),&size);
    text(small,note,r.left+px(22)+size.cx,r.top+1,r.right-r.left-size.cx-px(30),h-1,quiet,DT_RIGHT);
    drawing=id;
    return {r.left+1,r.top+h+px(2),r.right-1,r.bottom-px(2)};
}
void Wire::stories(Pane id,const RECT& r,const vector<int>& list,bool tags,const Config& c){
    const int row=px(19),shown=std::max<int>(0,(r.bottom-r.top)/row);
    // Top stories carry their AI summary underneath, so each takes more room.
    const bool told=id==Top && aiOn && c.aiNews;
    depth[id]=std::max(0,int(list.size())-(told?std::max<int>(1,(r.bottom-r.top)/(row*2)):shown));
    scrolls[id]=std::clamp(scrolls[id],0,depth[id]);
    const auto utc=utcSeconds();
    if(list.empty()){
        text(mono,region>=0?nothing(L"HEADLINES"):wstring(settled?L"NOTHING IN THE LAST 36 HOURS":L"WAITING FOR THE FIRST HEADLINES…"),r.left+px(11),r.top,r.right-r.left-px(20),px(26),faint);
        return;
    }
    const auto today=c.displayTime(utc).wDay;
    int y=r.top;
    for(int n=0;y+row<=r.bottom && n+scrolls[id]<int(list.size());++n){
        const int i=list[n+scrolls[id]];
        const auto& item=items[i];
        const auto& s=sources[item.source];
        const std::wstring* summary=nullptr;
        if(told)if(const auto held=summaries.find(storyKey(i));held!=summaries.end() && !held->second.empty())summary=&held->second;
        const bool under=summary && y+row*2<=r.bottom;
        RECT line{r.left,y,r.right,y+row*(under?2:1)};
        y=line.bottom;
        const bool isNew=item.fresh && item.seen+20>utc;
        const bool hover=PtInRect(&line,cursor);
        if(hover)fill(line,RGB(34,36,40));
        else if(isNew)fill(line,RGB(58,40,10));
        if(isNew)fill({line.left,line.top,line.left+px(3),line.bottom},amber);
        const Tick age=utc-std::min(utc,item.story.utc);
        auto t=c.displayTime(item.story.utc);
        int x=line.left+px(9);
        const int stamp=twelveHour?px(58):px(38);
        text(mono,t.wDay==today?clockText(t.wHour,t.wMinute):format(L"%02d/%02d",t.wMonth,t.wDay),x,line.top,stamp,row,
             age<900?green:age<3600?RGB(150,190,160):quiet);
        x+=stamp+px(4);
        const int tag=tags?px(104):px(100);
        text(mono,upperCase(s.name),x,line.top,tag-px(6),row,topicColor(item.topic));
        x+=tag;
        int right=line.right-px(8);
        if(item.outlets>1){
            text(strong,format(L"%d",item.outlets),right-px(20),line.top,px(20),row,item.outlets>=5?red:item.outlets>=3?amber:quiet,DT_RIGHT);
            right-=px(26);
        }
        const COLORREF ink=isNew||hover?bright:age<7200?RGB(222,224,227):age<28800?normal:RGB(150,153,158);
        const auto since=item.came?GetTickCount64()-item.came:decodeMillis;
        if(c.animate && since<decodeMillis){
            // It resolves from the left, the rest still in green.
            const auto& title=item.story.title;
            const size_t done=std::min(title.size(),size_t(title.size()*since/decodeMillis));
            const auto mixed=blocks::scrambled(title,done,GetTickCount64()/45);
            text(prose,mixed,x,line.top,right-x,row,green);
            SIZE part{};SelectObject(page,prose);GetTextExtentPoint32W(page,title.c_str(),int(done),&part);
            const int saved=SaveDC(page);
            IntersectClipRect(page,x,line.top,std::min<int>(right,x+part.cx),line.bottom);
            fill({x,line.top,right,line.top+row},RGB(58,40,10));
            text(prose,mixed,x,line.top,right-x,row,ink);
            RestoreDC(page,saved);
        }else text(prose,item.story.title,x,line.top,right-x,row,ink);
        // Only what shows inside the list can be pointed at.
        auto spot=[&](RECT box,bool translated){if(IntersectRect(&box,&box,&r))aiSpots.push_back({box,translated});};
        if(!item.story.original.empty())spot({x,line.top,right,line.top+row},true);
        if(under){
            aiStarAt(line.left+px(51),line.top+row+(row-px(2)-px(11))/2,px(11));
            text(small,*summary,line.left+px(66),line.top+row,line.right-line.left-px(74),row-px(2),RGB(201,164,110));
            spot({line.left+px(51),line.top+row,line.right-px(8),line.top+2*row-px(2)},false);
        }
        hits.push_back({line,Story,i});
    }
    if(depth[id]>0){
        const int h=r.bottom-r.top,size=std::max(px(16),h*shown/int(list.size())),y=r.top+(h-size)*scrolls[id]/depth[id];
        fill({r.right-px(3),y,r.right-px(1),y+size},faint);
    }
}
void Wire::spark(const RECT& r,const vector<double>& line,COLORREF color,bool bars)const{
    if(line.size()<2)return;
    auto [lo,hi]=std::minmax_element(line.begin(),line.end());
    const double low=bars?0:*lo,span=std::max(1e-9,*hi-low);
    const int w=r.right-r.left,h=r.bottom-r.top,n=int(line.size());
    if(bars){
        for(int i=0;i<n;++i){
            const int v=int(std::round((line[i]-low)/span*h));
            if(v>0)fill({r.left+i*w/n,r.bottom-v,std::max<LONG>(r.left+i*w/n+1,r.left+(i+1)*w/n-1),r.bottom},color);
        }
        return;
    }
    HPEN pen=CreatePen(PS_SOLID,1,color);auto was=SelectObject(page,pen);
    for(int i=0;i<n;++i){
        const int x=r.left+i*(w-1)/(n-1),y=r.bottom-1-int((line[i]-low)/span*(h-1));
        if(i)LineTo(page,x,y);else MoveToEx(page,x,y,nullptr);
    }
    SelectObject(page,was);DeleteObject(pen);
}
void Wire::riskPane(const RECT& all){
    auto r=frame(Risk,all,L"Risk watch",L"24 H OF HEADLINES",red);
    vector<int> order;
    for(int i=0;i<int(risk.size());++i)order.push_back(i);
    std::stable_sort(order.begin(),order.end(),[&](int a,int b){return risk[a].score>risk[b].score;});
    const int w=r.right-r.left,x=r.left+px(9),foot=px(18);
    // In a narrow column the names matter more than the small charts.
    const bool charts=w>=px(400);
    const int name=w-px(charts?280:202);
    text(small,L"PLACE",x,r.top,name,px(16),faint);
    text(small,L"RISK",x+name,r.top,px(84),px(16),faint);
    text(small,L"24H",x+name+px(88),r.top,px(32),px(16),faint,DT_RIGHT);
    text(small,L"6H",x+name+px(122),r.top,px(30),px(16),faint,DT_RIGHT);
    text(small,L"CONF",x+name+px(154),r.top,px(36),px(16),faint,DT_RIGHT);
    // What each column means, for whoever points at its name.
    auto column=[&](int left,int wide,vector<wstring> lines){tips.push_back({{left,r.top,left+wide,r.top+px(16)},std::move(lines)});};
    column(x+name,px(84),{L"0 to 100, worked out from the headlines:",L"how many 35%, about fighting 30%,",L"rising now 15%, how many outlets 20%.",L"Red 70 and up, orange 45 and up."});
    column(x+name+px(92),px(28),{L"Headlines naming the place in the",L"last 24 hours, at most 8 an outlet."});
    column(x+name+px(124),px(28),{L"The same, in the last 6 hours.",L"A red arrow means it is rising."});
    column(x+name+px(156),px(34),{L"The share of those headlines that",L"use words about fighting."});
    int y=r.top+px(17);
    const int rows=std::max(1,int(order.size())),step=std::clamp<int>((r.bottom-foot-y)/rows,px(17),px(25));
    depth[Risk]=std::max<int>(0,int(order.size())-std::max<int>(0,(r.bottom-foot-y)/step));
    scrolls[Risk]=std::clamp(scrolls[Risk],0,depth[Risk]);
    for(size_t n=size_t(scrolls[Risk]);n<order.size();++n){
        const int i=order[n];
        if(y+step>r.bottom-foot)break;
        const auto& v=risk[i];
        RECT line{r.left,y,r.right,y+step};
        if(region==i)fill(line,RGB(60,24,18));
        else if(PtInRect(&line,cursor))fill(line,RGB(34,36,40));
        const COLORREF color=v.score>=70?red:v.score>=45?amber:v.score>=25?RGB(226,210,140):quiet;
        text(prose,regions[i].name,x,y,name-px(6),step,v.day?normal:faint);
        const int left=x+name,mid=y+step/2;
        fill({left,mid-px(3),left+px(54),mid+px(3)},RGB(30,31,34));
        fill({left,mid-px(3),left+px(54)*v.score/100,mid+px(3)},color);
        text(strong,std::to_wstring(v.score),left+px(56),y,px(26),step,color,DT_RIGHT);
        text(mono,std::to_wstring(v.day),left+px(88),y,px(32),step,normal,DT_RIGHT);
        const bool up=v.recent*4>v.day*5/4 && v.recent>1;
        text(mono,format(up?L"▲%d":L"%d",v.recent),left+px(122),y,px(30),step,up?red:normal,DT_RIGHT);
        text(mono,format(L"%d%%",v.conflict),left+px(154),y,px(36),step,normal,DT_RIGHT);
        if(charts)
        spark({left+px(198),y+px(3),r.right-px(8),y+step-px(3)},vector<double>(v.hours.begin(),v.hours.end()),color,true);
        hits.push_back({line,Region,i});
        tips.push_back({line,v.day?vector<wstring>{wstring(regions[i].name)+format(L": risk %d of 100",v.score),
            format(L"%d headlines in 24 hours, %d in the last 6",v.day,v.recent),
            format(L"%d%% of them are about fighting",v.conflict),format(L"%d outlets reporting",v.outlets),
            L"Click to show only this place. Not a forecast."}
            :vector<wstring>{wstring(regions[i].name),L"No headlines in the last 24 hours."}});
        y+=step;
    }
    text(small,L"VOLUME, CONFLICT WORDS, RISE AND NUMBER OF OUTLETS. NOT A FORECAST.",x,r.bottom-foot,w-px(16),foot,faint);
}
void Wire::militaryPane(const RECT& all){
    int here=0;for(const auto& a:craft)here+=overPlace(region,a.lat,a.lon);
    auto r=frame(Military,all,L"Military aircraft",craft.empty()?L"":format(L"%d UP%ls  ·  %ls AGO%ls",here,region>=0?L" THERE":L"",upperCase(ago(craftAt,utcSeconds())).c_str(),craft.front().backup?L"  ·  ADSB.FI":L""),ice);
    const int x=r.left+px(9),w=r.right-r.left-px(18);
    if(craft.empty()){text(mono,settled?L"NO ANSWER FROM ADSB.LOL OR ADSB.FI  ·  TRYING AGAIN":L"WAITING FOR ADSB.LOL…",x,r.top,w,px(24),faint);return;}
    int table[RoleCount][5]{};
    struct Pick {int rank;const WireCraft* a;Role role;int place;};
    vector<Pick> picks;
    if(!here){text(mono,nothing(L"MILITARY AIRCRAFT REPORTING"),x,r.top,w,px(24),faint);return;}
    for(const auto& a:craft){
        if(!overPlace(region,a.lat,a.lon))continue;
        const auto role=roleOf(a.type);const int place=placeOf(a.lat,a.lon);
        ++table[role][place];
        // Tankers, recon and bombers first, and those away from home.
        int rank=role==Recon?40:role==Fighter?30:role==Tanker?25:role==Transport?8:0;
        if(rank && place)rank+=20;
        if(a.type.rfind(L"B52",0)==0 || a.type==L"B1" || a.type==L"B2" || a.type==L"U2" || a.type==L"Q4")rank+=60;
        if(rank)picks.push_back({rank,&a,role,place});
    }
    // Keep room for the names in a narrow column.
    const int row=px(17),cell=std::clamp((w-px(118))/6,px(38),px(56)),name=w-6*cell+px(8);
    int y=r.top;
    for(int p=0;p<5;++p)text(small,places[p],x+name+p*cell,y,cell-px(4),row,faint,DT_RIGHT);
    text(small,L"ALL",x+w-cell+px(8),y,cell-px(8),row,faint,DT_RIGHT);
    y+=row;
    for(int k=0;k<RoleCount && y+row<=r.bottom;++k){
        int sum=0;
        text(mono,roleNames[k],x,y,name,row,normal);
        for(int p=0;p<5;++p){
            sum+=table[k][p];
            text(mono,table[k][p]?std::to_wstring(table[k][p]):L"·",x+name+p*cell,y,cell-px(4),row,table[k][p]?(p==2 && k<=Recon?amber:bright):faint,DT_RIGHT);
        }
        text(strong,std::to_wstring(sum),x+w-cell+px(8),y,cell-px(8),row,ice,DT_RIGHT);
        y+=row;
    }
    if(y+px(4)<r.bottom)y+=px(4);
    fill({r.left,y,r.right,y+1},edge);y+=px(3);
    std::stable_sort(picks.begin(),picks.end(),[](const Pick& a,const Pick& b){return a.rank>b.rank;});
    depth[Military]=std::max<int>(0,int(picks.size())-std::max<int>(0,(r.bottom-y)/row));
    scrolls[Military]=std::clamp(scrolls[Military],0,depth[Military]);
    for(size_t i=size_t(scrolls[Military]);i<picks.size() && y+row<=r.bottom;++i,y+=row){
        const auto& p=picks[i];
        text(strong,p.a->call.empty()?wstring(L"—"):p.a->call,x,y,px(76),row,bright);
        text(mono,p.a->type,x+px(80),y,px(44),row,ice);
        text(mono,roleNames[p.role],x+px(128),y,w-px(330),row,normal);
        text(mono,places[p.place],x+w-px(196),y,px(62),row,p.place==2?amber:quiet);
        text(mono,p.a->feet?grouped(p.a->feet,0)+L" FT":L"—",x+w-px(134),y,px(72),row,normal,DT_RIGHT);
        text(mono,p.a->knots?format(L"%d KT",p.a->knots):L"—",x+w-px(58),y,px(58),row,normal,DT_RIGHT);
    }
}
// Keep the charts, and remember which odds just moved.
void Wire::mergeOdds(vector<WireOdds> next){
    const auto utc=utcSeconds();
    for(auto& o:next){
        if(auto it=lines.find(o.best().token);it!=lines.end())o.line=it->second;
        for(const auto& was:odds)if(was.link==o.link && was.best().token==o.best().token){
            const double by=o.best().chance-was.best().chance;
            if(std::abs(by)>=.0045){o.changed=utc;o.direction=by>0?1:-1;}
            else{o.changed=was.changed;o.direction=was.direction;}
        }
    }
    odds=std::move(next);
}
namespace {
wstring percent(double v){return v<.01?wstring(L"<1%"):v>.99?wstring(L">99%"):format(L"%.0f%%",v*100);}
wstring points(double v){const int n=int(std::round(v*100));return n?format(n>0?L"▲%d":L"▼%d",std::abs(n)):wstring(L"·");}
COLORREF moved(double v){const int n=int(std::round(v*100));return n>0?green:n<0?red:faint;}
wstring dollars(double v){return v>=1e6?format(L"$%.1fM",v/1e6):v>=1e3?format(L"$%.0fK",v/1e3):format(L"$%.0f",v);}
wstring ago(Tick seconds){
    if(seconds<3600)return L"NOW";
    const int hours=int((seconds+1800)/3600);
    if(hours<48)return format(L"%d H AGO",hours);
    const int halves=int(std::round(hours/12.));
    return format(halves%2?L"%d½ DAYS AGO":L"%d DAYS AGO",halves/2);
}
}
// The fill under a line: rows of short upright dashes, fading downward.
// Written straight into the page, as thousands of small fills would be slow.
void Wire::dashes(const RECT& r,const vector<std::pair<float,float>>& at,const vector<COLORREF>& shades){
    if(!bits || at.size()<2)return;
    GdiFlush();
    const int step=std::max(2,px(4)),wide=std::max(1,px(2)),row=std::max(3,px(7)),tall=std::max(2,px(5));
    const float deep=std::max(1.f,float(r.bottom-r.top)*.6f);
    size_t k=0;
    for(int x=r.left,column=0;x<=int(at.back().first);x+=step,++column){
        while(k+2<at.size() && at[k+1].first<x)++k;
        const float span=at[k+1].first-at[k].first;
        const float part=span>0?std::clamp((x-at[k].first)/span,0.f,1.f):0;
        const int top=int(at[k].second+(at[k+1].second-at[k].second)*part)+1;
        const COLORREF c=shades[std::min(shades.size()-1,k+(part>.5f?1:0))];
        for(int y=r.bottom-row,line=0;y+tall>top;y-=row,++line){
            const int from=std::max(y,top);
            float strength=std::max(.13f,.85f-(from-top)/deep);
            // A few dashes stand out, always the same ones.
            unsigned v=unsigned(column)*2654435761u^unsigned(line)*2246822519u;v^=v>>13;v*=0x2c1b3c6du;
            if((v>>24)<14)strength=std::min(1.f,strength*1.7f);
            const unsigned a=unsigned(strength*256);
            for(int py=std::max(0,from);py<std::min({y+tall,int(r.bottom),height});++py)
                for(int px_=std::max(0,x);px_<std::min({x+wide,int(r.right),width});++px_){
                    uint32_t& p=bits[size_t(py)*width+px_];
                    const unsigned R=(((p>>16)&255)*(256-a)+GetRValue(c)*a)>>8;
                    const unsigned G=(((p>>8)&255)*(256-a)+GetGValue(c)*a)>>8;
                    const unsigned B=((p&255)*(256-a)+GetBValue(c)*a)>>8;
                    p=(p&0xff000000u)|R<<16|G<<8|B;
                }
        }
    }
}
// A filled line with its own scale, for the last seven days.
int Wire::pointAt(POINT p)const{
    if(plotPoints<2 || !PtInRect(&plot,p))return -1;
    const int w=plot.right-plot.left-px(4);
    return std::clamp(int(std::round(double(p.x-plot.left)*(plotPoints-1)/w)),0,plotPoints-1);
}
void Wire::chart(const RECT& r,const OddsLine& week,COLORREF color,double grow,double beat){
    const auto& line=week.price;
    auto [lo,hi]=std::minmax_element(line.begin(),line.end());
    double low=std::max(0.,std::floor((*lo-.01)*20)/20),high=std::min(1.,std::ceil((*hi+.01)*20)/20);
    const int side=px(34),w=r.right-r.left-side,h=r.bottom-r.top,n=int(line.size());
    if(w<px(40) || h<px(24))return;
    for(int i=0;i<=2;++i){
        const int y=r.top+(h-1)*i/2;
        fill({r.left,y,r.left+w,y+1},RGB(28,30,33));
        text(small,format(L"%.0f%%",100*(high-(high-low)*i/2)),r.left+w,std::clamp<int>(y-px(7),r.top-px(2),r.bottom-px(12)),side,px(14),faint,DT_RIGHT);
    }
    plot={r.left,r.top,r.left+w,r.bottom};plotPoints=n;
    for(int i=1;i<7;++i)fill({r.left+w*i/7,r.top,r.left+w*i/7+1,r.bottom},RGB(18,20,22));
    vector<Gdiplus::PointF> at;
    for(int i=0;i<n;++i)at.push_back({float(r.left+double(w-px(4))*i/(n-1)),float(r.top+(h-1)*(high-line[i])/(high-low))});
    // Only as much of the line as has been drawn in so far.
    const int upTo=std::clamp(int(std::ceil(grow*(n-1)))+1,2,n);
    at.resize(size_t(upTo));
    Gdiplus::Graphics g(page);g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    // Green where it rose over the half day around a moment, red where it
    // fell. A flat stretch keeps the colour it had.
    const int reach=std::max(1,n/28);
    vector<COLORREF> shades(size_t(n),color);
    for(int i=0;i<n;++i){
        const double by=line[std::min(n-1,i+reach)]-line[std::max(0,i-reach)];
        if(std::abs(by)>=.005)shades[i]=by>0?green:red;
        else if(i)shades[i]=shades[i-1];
    }
    vector<std::pair<float,float>> under;for(const auto& v:at)under.emplace_back(v.X,v.Y);
    dashes(r,under,shades);
    auto ink=[](COLORREF c,BYTE alpha=255){return Gdiplus::Color(alpha,GetRValue(c),GetGValue(c),GetBValue(c));};
    for(int from=0;from<upTo-1;){
        int to=from+1;
        while(to<upTo-1 && shades[to]==shades[from])++to;
        Gdiplus::Pen part(ink(shades[from]),float(px(2)));part.SetLineJoin(Gdiplus::LineJoinRound);
        g.DrawLines(&part,at.data()+from,to-from+1);
        from=to;
    }
    const COLORREF tip=shades[size_t(upTo-1)];
    Gdiplus::SolidBrush halo(ink(tip,70)),dot(ink(tip));
    const float a=float(px(6)),b=float(px(3));
    const float wave=a+float(beat)*px(9);
    Gdiplus::Pen ring(ink(tip,BYTE(150*(1-beat))),float(px(1)));
    if(beat>0)g.DrawEllipse(&ring,at.back().X-wave,at.back().Y-wave,2*wave,2*wave);
    g.FillEllipse(&halo,at.back().X-a,at.back().Y-a,2*a,2*a);g.FillEllipse(&dot,at.back().X-b,at.back().Y-b,2*b,2*b);
    if(grow<1)return;
    // The highest and lowest of the week, named where they happened.
    const auto ends=std::minmax_element(line.begin(),line.end());
    if(*ends.second>*ends.first && w>=px(150) && h>=px(60)){
        auto mark=[&](const wchar_t* name,int i,bool above,const RECT* avoid){
            const int x=int(at[i].X),y=int(at[i].Y),dot=px(3);
            const wstring label=name+percent(line[i]);
            SIZE size{};SelectObject(page,small);GetTextExtentPoint32W(page,label.c_str(),int(label.size()),&size);
            const int wide=size.cx+px(2),tall=px(13);
            int left=std::clamp<int>(x-wide/2,r.left,r.left+w-wide),top=y-tall-px(4);
            if(!above){
                top=y+px(4);
                // No room underneath: beside the point instead.
                if(top+tall>r.bottom){top=y-tall/2;left=x+px(8)+wide>r.left+w?x-px(8)-wide:x+px(8);}
            }
            RECT box{left,top,left+wide,top+tall},both{};
            Gdiplus::Pen edge(Gdiplus::Color(236,238,240),float(px(1)));
            Gdiplus::SolidBrush hole(Gdiplus::Color(11,12,14));
            g.FillEllipse(&hole,at[i].X-dot,at[i].Y-dot,float(2*dot),float(2*dot));
            g.DrawEllipse(&edge,at[i].X-dot,at[i].Y-dot,float(2*dot),float(2*dot));
            g.Flush();
            if(!avoid || !IntersectRect(&both,&box,avoid)){
                fill(box,RGB(11,12,14)); // Legible over the dashes.
                text(small,label,left,top,wide,tall,bright,DT_CENTER);
            }
            return box;
        };
        const RECT high=mark(L"HIGH ",int(ends.second-line.begin()),true,nullptr);
        mark(L"LOW ",int(ends.first-line.begin()),false,&high);
    }
    // And whichever moment the pointer is on.
    const int over=pointAt(cursor);
    if(over<0 || week.when.size()!=line.size())return;
    const int x=int(at[over].X),y=int(at[over].Y);
    fill({x,r.top,x+px(1),r.bottom},quiet);
    Gdiplus::SolidBrush mid(Gdiplus::Color(236,238,240));
    g.FillEllipse(&mid,at[over].X-b,at[over].Y-b,2*b,2*b);
    Gdiplus::Pen pen(ink(shades[size_t(over)]),float(px(2)));
    g.DrawEllipse(&pen,at[over].X-b,at[over].Y-b,2*b,2*b);
    g.Flush();
    const int wide=px(96),tall=px(34);
    const int left=x+px(10)+wide>r.left+w?x-px(10)-wide:x+px(10);
    const int top=std::clamp<int>(y+px(8),r.top,std::max<int>(r.top,r.bottom-tall));
    fill({left,top,left+wide,top+tall},faint);
    fill({left+px(1),top+px(1),left+wide-px(1),top+tall-px(1)},RGB(22,23,26));
    const auto utc=utcSeconds();
    text(strong,percent(line[over]),left+px(7),top+px(3),wide-px(10),px(15),bright);
    text(small,ago(utc>week.when[over]?utc-week.when[over]:0),left+px(7),top+px(18),wide-px(10),px(13),quiet);
}
// The featured question changes every ten seconds. The turn and the bar that
// counts it down read this one clock, so neither runs ahead of the other.
static constexpr Tick featureTurn=10000;
static Tick clockMillis(){
    FILETIME ft{};
    GetSystemTimeAsFileTime(&ft);
    return Tick(((unsigned long long)ft.dwHighDateTime<<32|ft.dwLowDateTime)/10000);
}
// One question in full: its chance, a week of prices and every date or name.
// One question: its week, its chance, how it moved today and the money on it.
void Wire::oddsRow(const RECT& box,int index,bool roomy){
    const auto& o=odds[size_t(index)];const auto& best=o.best();
    const auto utc=utcSeconds();
    const int x=box.left+px(9),w=box.right-box.left-px(20),y=box.top,row=box.bottom-box.top;
    const int line=px(68),bar=roomy?px(56):0,number=px(44),move=px(40),money=px(52);
    const int right=x+w-number-move-bar-line-px(12)-(roomy?money:0);
    const bool over=PtInRect(&box,cursor),flash=o.changed && o.changed+20>utc;
    if(over)fill(box,RGB(34,36,40));
    else if(flash)fill(box,o.direction>0?RGB(12,44,26):RGB(56,20,16));
    if(flash)fill({box.left,box.top,box.left+px(3),box.bottom},o.direction>0?green:red);
    text(prose,best.name.empty()?o.question:o.question+L"  "+best.name,x,y,right-x-px(10),row,over||flash?bright:normal);
    int at=right;
    const double trend=o.line.price.size()>2?best.chance-o.line.price.front():0;
    if(o.line.price.size()>2)spark({at,y+px(4),at+line,y+row-px(4)},o.line.price,std::abs(trend)<.005?quiet:trend>0?green:red,false);
    at+=line+px(12);
    if(bar){
        fill({at,y+px(10),at+bar,y+px(15)},RGB(34,36,40));
        fill({at,y+px(10),at+std::max<int>(1,int(bar*best.chance)),y+px(15)},amber);
    }
    text(strong,percent(best.chance),at+bar,y,number,row,bright,DT_RIGHT);
    text(mono,points(best.move),at+bar+number,y,move,row,moved(best.move),DT_RIGHT);
    if(roomy)text(mono,dollars(o.volume),at+bar+number+move,y,money,row,quiet,DT_RIGHT);
    hits.push_back({box,Market,index});
}
void Wire::oddsCard(const RECT& r,const WireOdds& o,int at,int count,const Config& c){
    const auto& best=o.best();
    const int x=r.left+px(12),w=r.right-r.left-px(24);
    const double trend=o.line.price.size()>2?best.chance-o.line.price.front():best.week;
    const COLORREF color=std::abs(trend)<.005?amber:trend>0?green:red;
    fill(r,RGB(11,12,14));
    const int number=px(132);
    SelectObject(page,title);SetTextColor(page,bright);SetBkMode(page,TRANSPARENT);
    RECT box{x,r.top+px(8),x+w-number-px(10),r.top+px(62)};
    DrawTextW(page,o.question.c_str(),int(o.question.size()),&box,DT_WORDBREAK|DT_NOPREFIX|DT_END_ELLIPSIS|DT_EDITCONTROL);
    // A short card keeps the chart's own labels clear of the words above it.
    const int top=r.top+px(r.bottom-r.top<px(200) || w<px(360)?88:74),foot=r.bottom-px(24);
    // Every date or name sits under the chart, two across where there is room.
    // The chart keeps the full width, and gets the height first.
    const bool several=o.choices.size()>1;
    const int step=px(17),across=w>=px(360)?2:1,choices=int(o.choices.size());
    const int rows=several?std::clamp(int(foot-top-px(96))/step,0,std::min(across==2?3:4,(choices+across-1)/across)):0;
    const int bottom=foot-rows*step-(rows?px(4):0);
    const auto now=GetTickCount64();
    const double grow=c.animate?std::min(1.,double(now-featureSince)/900):1,eased=1-(1-grow)*(1-grow);
    if(o.line.price.size()>2){
        auto line=o.line;line.price.push_back(best.chance);line.when.push_back(utcSeconds());
        chart({x,top,x+w,bottom-px(14)},line,color,eased,c.animate && grow>=1?double(now%1600)/1600:0);
        // A new question has less than a week behind it.
        const auto utc=utcSeconds(),first=o.line.when.empty()?utc:o.line.when.front();
        text(small,utc-first>=13*86400/2 || utc<=first?wstring(L"7 DAYS AGO"):ago(utc-first),x,bottom-px(13),px(90),px(12),faint);
        text(small,L"NOW",x+w-px(80),bottom-px(13),px(46),px(12),faint,DT_RIGHT);
    }
    else text(mono,lineTask.valid() || !lineDue?L"LOADING THE CHART…":L"NO CHART FOR THIS ONE",x,top,w,bottom-top,faint,DT_CENTER);
    // The big number. While the pointer is on the chart, it reads that moment.
    const int over=o.line.price.size()>2?pointAt(cursor):-1;
    const bool past=over>=0 && size_t(over)<o.line.price.size() && size_t(over)<o.line.when.size();
    text(huge,percent(past?o.line.price[over]:best.chance),x+w-number,r.top+px(4),number,px(46),bright,DT_RIGHT);
    const auto utcNow=utcSeconds();
    const wstring under=past?ago(utcNow>o.line.when[over]?utcNow-o.line.when[over]:0)
                       :best.name.empty()?wstring(L"CHANCE OF YES"):upperCase(best.name);
    text(strong,under,x+w-number-px(40),r.top+px(50),number+px(40),px(16),past?quiet:amber,DT_RIGHT);
    if(rows){
        // Around the leading choice when they cannot all be shown.
        const int shown=rows*across;
        const int first=std::clamp(int(o.lead)-shown/2,0,std::max(0,choices-shown));
        const int gap=px(16),col=(w-gap*(across-1))/across;
        for(int i=0;i<shown && first+i<choices;++i){
            const auto& choice=o.choices[size_t(first+i)];
            const bool lead=first+i==int(o.lead);
            const int lx=x+(i/rows)*(col+gap),y=bottom+px(4)+(i%rows)*step;
            const int name=col-px(80);
            text(prose,choice.name,lx,y,name-px(6),step,lead?bright:normal);
            text(strong,percent(choice.chance),lx+name,y,px(42),step,lead?bright:normal,DT_RIGHT);
            text(mono,points(choice.move),lx+name+px(42),y,px(38),step,moved(choice.move),DT_RIGHT);
        }
    }
    int fx=x;
    auto stat=[&](const wchar_t* name,const wstring& value,COLORREF shade){
        SIZE a{},b{};
        SelectObject(page,small);GetTextExtentPoint32W(page,name,lstrlenW(name),&a);
        SelectObject(page,strong);GetTextExtentPoint32W(page,value.c_str(),int(value.size()),&b);
        if(fx+a.cx+b.cx+px(6)>x+w-px(80))return;
        text(small,name,fx,foot,a.cx+2,px(20),quiet);text(strong,value,fx+a.cx+px(6),foot,b.cx+2,px(20),shade);
        fx+=a.cx+b.cx+px(24);
    };
    stat(L"24 H",points(best.move),moved(best.move));
    stat(L"7 DAYS",points(trend),moved(trend));
    stat(L"BET TODAY",dollars(o.volume),bright);
    if(o.closes){auto t=c.displayTime(o.closes);stat(L"CLOSES",format(L"%02d/%02d/%d",t.wMonth,t.wDay,t.wYear),bright);}
    // Which one of how many this is.
    if(at>=0)text(small,format(L"%d / %d",at+1,count),x+w-px(64),foot,px(64),px(20),quiet,DT_RIGHT);
    // How long before the next question takes its turn.
    fill({r.left,r.bottom-px(2),r.right,r.bottom},RGB(34,36,40));
    if(at<0)return; // Held on a question picked from the list.
    // Stay full, not start over, until the next question is on screen.
    const Tick clock=clockMillis();
    const Tick spent=clock/featureTurn==featureSlot?clock%featureTurn:featureTurn;
    const int turn=int(spent*(r.right-r.left)/featureTurn);
    if(!PtInRect(&r,cursor))fill({r.left,r.bottom-px(2),r.left+turn,r.bottom},amber);
}
bool Wire::turned() const{
    return view==NewsView && !IsRectEmpty(&featureRect) && featureAt>=0 && clockMillis()/featureTurn!=featureSlot;
}
bool Wire::pulse(const Config& c){
    if(!page || card.open || view!=NewsView || IsRectEmpty(&featureRect) || !cardLink.empty())return false;
    for(const auto& o:odds)if(o.link==featureLink){
        drawing=-1;
        oddsCard(featureRect,o,featureAt,featureCount,c);
        GdiFlush();
        return true;
    }
    return false;
}
void Wire::oddsPane(const RECT& all,const Config& c){
    auto r=frame(Odds,all,L"Prediction odds",L"WHAT PEOPLE BET ON POLYMARKET. NOT FACTS.",amber);
    if(odds.empty()){text(mono,settled?L"NO ANSWER FROM POLYMARKET YET":L"WAITING FOR POLYMARKET…",r.left+px(9),r.top,r.right-r.left-px(18),px(24),faint);return;}
    const auto utc=utcSeconds();
    // One tab for each subject, on as many lines as they need.
    constexpr std::pair<const wchar_t*,int> tabs[]{{L"ALL",0},{L"CONFLICT",WireOdds::War},{L"POLITICS",WireOdds::Politics},{L"ECONOMY",WireOdds::Economy},
        {L"TECH",WireOdds::Tech},{L"CRYPTO",WireOdds::Crypto},{L"SCIENCE",WireOdds::Science},{L"CULTURE",WireOdds::Culture}};
    int x=r.left+px(6);
    const int tabHeight=px(20);
    for(auto [name,group]:tabs){
        SIZE size{};SelectObject(page,strong);GetTextExtentPoint32W(page,name,lstrlenW(name),&size);
        if(x>r.left+px(6) && x+size.cx+px(16)>r.right){x=r.left+px(6);r.top+=tabHeight+px(2);}
        RECT tab{x,r.top,x+size.cx+px(16),r.top+tabHeight};
        const bool on=oddsGroup==group;
        if(on)fill(tab,amber);else if(PtInRect(&tab,cursor))fill(tab,RGB(34,36,40));
        text(on?strong:mono,name,tab.left,tab.top,tab.right-tab.left,tabHeight,on?ground:amber,DT_CENTER);
        hits.push_back({tab,MarketGroup,group});
        x=tab.right+px(4);
    }
    // How old these numbers are, and the question about them: beside the last
    // tabs where there is room, so that the chart keeps its height.
    const wchar_t* asking=L"WHY DID IT MOVE?";
    SIZE ask{},when{};
    SelectObject(page,strong);GetTextExtentPoint32W(page,asking,lstrlenW(asking),&ask);
    SelectObject(page,small);GetTextExtentPoint32W(page,L"NOT UPDATING 00:00",18,&when);
    const bool beside=x+px(8)+ask.cx+px(16)+px(10)+when.cx+px(9)<=r.right;
    if(!beside){x=r.left+px(9);r.top+=tabHeight+px(4);}
    else x+=px(8);
    // It asks about the question on the big card, so it goes where the card does.
    if(r.bottom-(r.top+tabHeight+px(6))>=px(160))button(x,r.top,asking,false,amber,[this]{why(featureLink);});
    if(oddsAt){
        const auto t=c.displayTime(oddsAt);
        const bool stale=utc>oddsAt+360;
        const int left=x+ask.cx+px(16)+px(10);
        text(small,stale?L"NOT UPDATING "+clockText(t.wHour,t.wMinute):L"UPDATED "+clockText(t.wHour,t.wMinute,t.wSecond),
             left,r.top,r.right-px(9)-left,tabHeight,stale?red:quiet,DT_RIGHT);
    }
    r.top+=tabHeight+px(6);
    vector<int> list;
    for(int i=0;i<int(odds.size());++i){
        if(oddsGroup && !(odds[i].groups&oddsGroup))continue;
        wstring words=odds[i].question;
        for(const auto& choice:odds[i].choices)words+=L" "+choice.name;
        if(onPlace(words))list.push_back(i);
    }
    if(list.empty()){text(mono,region>=0?nothing(L"PREDICTION ODDS"):wstring(L"NOTHING OPEN IN THIS GROUP"),r.left+px(9),r.top,r.right-r.left-px(18),px(24),faint);return;}
    // The big card takes turns through the busiest questions, or shows the
    // one under the pointer.
    const int room=r.bottom-r.top;
    if(room>=px(160)){
        vector<int> lively=oddsTurns(odds,list,6);
        if(lively.empty())lively.assign(list.begin(),list.begin()+std::min<int>(8,int(list.size())));
        const int count=int(lively.size());
        featureSlot=clockMillis()/featureTurn;
        int at=int(featureSlot%Tick(count));
        int show=lively[at];
        if(!market.empty() && marketUntil>utc)for(size_t i=0;i<list.size();++i)if(odds[list[i]].link==market){show=list[i];at=-1;}
        // A short panel gives the card most of itself: the chart comes first.
        int tall=std::clamp<int>(room*(room<px(300)?80:74)/100,px(160),px(520));
        if(room-tall<px(50))tall=room;
        RECT card{r.left+px(4),r.top,r.right-px(4),r.top+tall};
        // It holds still under the pointer.
        if(PtInRect(&card,cursor))for(int i:list)if(odds[i].link==featureLink){
            show=i;
            const auto in=std::find(lively.begin(),lively.end(),i);
            at=in==lively.end()?-1:int(in-lively.begin());
        }
        if(featureLink!=odds[show].link){featureLink=odds[show].link;featureSince=GetTickCount64();}
        featureRect=card;featureAt=at;featureCount=count;
        oddsCard(card,odds[show],at,count,c);
        addresses.push_back(odds[show].link);hits.push_back({card,Address,int(addresses.size())-1});
        r.top=card.bottom+px(6);
    }
    const int row=px(25),shown=std::max<int>(0,(r.bottom-r.top)/row);
    depth[Odds]=std::max<int>(0,int(list.size())-shown);
    scrolls[Odds]=std::clamp(scrolls[Odds],0,depth[Odds]);
    const bool roomy=r.right-r.left>=px(500);
    int y=r.top;
    for(size_t i=size_t(scrolls[Odds]);i<list.size() && y+row<=r.bottom;++i,y+=row){
        oddsRow({r.left,y,r.right,y+row},list[i],roomy);
    }
    if(depth[Odds]>0 && shown){
        const int h=r.bottom-r.top,size=std::max(px(16),h*shown/int(list.size())),sy=r.top+(h-size)*scrolls[Odds]/depth[Odds];
        fill({r.right-px(3),sy,r.right-px(1),sy+size},faint);
    }
}
void Wire::calendarPane(const RECT& all,const Config& c){
    auto r=frame(Calendar,all,L"Economic calendar",L"THIS WEEK",topicColor(Markets));
    const int x=r.left+px(9),w=r.right-r.left-px(18),row=px(18);
    const auto utc=utcSeconds();
    vector<const WireEvent*> list;
    for(const auto& e:agenda.events)
        if(e.utc+3600>utc && (onPlace(e.name) || (region==3 && e.place==L"CNY")))list.push_back(&e);
    if(list.empty()){text(mono,agenda.events.empty()?wstring(L"WAITING FOR THE CALENDAR…"):region>=0?nothing(L"CALENDAR ENTRIES"):wstring(L"NOTHING MORE THIS WEEK"),x,r.top,w,px(24),faint);return;}
    depth[Calendar]=std::max<int>(0,int(list.size())-std::max<int>(0,(r.bottom-r.top)/row));
    scrolls[Calendar]=std::clamp(scrolls[Calendar],0,depth[Calendar]);
    const wchar_t* days[]{L"SUN",L"MON",L"TUE",L"WED",L"THU",L"FRI",L"SAT"};
    int y=r.top;
    for(size_t i=size_t(scrolls[Calendar]);i<list.size() && y+row<=r.bottom;++i,y+=row){
        const auto& e=*list[i];
        auto t=c.displayTime(e.utc);
        const bool soon=e.utc<utc+3600;
        const int wide=twelveHour?px(92):px(72);
        text(mono,wstring(days[t.wDayOfWeek%7])+L" "+clockText(t.wHour,t.wMinute),x,y,wide,row,soon?amber:quiet);
        text(strong,e.place,x+wide+px(4),y,px(30),row,e.high?red:normal);
        const int side=e.forecast.empty()?0:px(56);
        text(prose,e.name,x+wide+px(36),y,w-wide-px(36)-side,row,e.high?bright:normal);
        if(side)text(mono,e.forecast,x+w-side,y,side,row,quiet,DT_RIGHT);
    }
}
void Wire::noticePane(const RECT& all,const Config& c){
    auto r=frame(Notices,all,L"Official notices",L"AGENCIES, RIPE, OFAC, OONI",ice);
    const int x=r.left+px(9),w=r.right-r.left-px(18),row=px(18);
    vector<WireNotice> list;
    for(const auto& n:agenda.notices)if(onPlace(n.name))list.push_back(n);
    if(list.empty()){text(mono,agenda.notices.empty()?wstring(L"WAITING FOR THE AGENCIES…"):nothing(L"OFFICIAL NOTICES"),x,r.top,w,px(24),faint);return;}
    depth[Notices]=std::max<int>(0,int(list.size())-std::max<int>(0,(r.bottom-r.top)/row));
    scrolls[Notices]=std::clamp(scrolls[Notices],0,depth[Notices]);
    int y=r.top;
    for(size_t i=size_t(scrolls[Notices]);i<list.size() && y+row<=r.bottom;++i,y+=row){
        const auto& n=list[i];
        RECT line{r.left,y,r.right,y+row};
        const bool over=PtInRect(&line,cursor);
        if(over)fill(line,RGB(34,36,40));
        auto t=c.displayTime(n.utc);
        const COLORREF color=n.tag==L"INTERNET" || n.tag==L"STORM" || n.tag==L"CENSORSHIP"?amber:!n.tag.empty()?ice:n.cyber?topicColor(Cyber):n.level>=4?red:n.level==3?amber:n.level==2?RGB(232,214,130):quiet;
        text(mono,format(L"%02d/%02d",t.wMonth,t.wDay),x,y,px(38),row,quiet);
        text(strong,!n.tag.empty()?n.tag:n.cyber?wstring(L"EXPLOITED"):format(L"TRAVEL %d",n.level),x+px(42),y,px(86),row,color);
        text(prose,n.name,x+px(130),y,w-px(130),row,over?bright:normal);
        addresses.push_back(n.link);hits.push_back({line,Address,int(addresses.size())-1});
    }
}
void Wire::searchPane(const RECT& all,const Config& c){
    const auto country=searchCountry.empty()?trendCountry(c):searchCountry;
    auto r=frame(Searches,all,L"Trending searches",L"GOOGLE TRENDS",bright);
    const int x=r.left+px(9),w=r.right-r.left-px(18),row=px(18);
    // Home and the United States, then whatever was added with the plus.
    vector<wstring> places{trendCountry(c)};
    auto offer=[&](const wstring& code){if(std::find(places.begin(),places.end(),code)==places.end())places.push_back(code);};
    offer(L"US");
    const size_t fixed=places.size();
    for(const auto& code:c.trendPlaces)offer(code);
    int at=x;
    auto tab=[&](const wstring& words,bool on,std::function<void()> act){
        const int wide=words.size()>2?px(52):px(34);
        if(at+wide>x+w)return;
        const RECT box{at,r.top,at+wide,r.top+row};
        if(on)fill(box,bright);
        else if(PtInRect(&box,cursor))fill(box,RGB(34,36,40));
        text(on?strong:mono,words,box.left,box.top,wide,row,on?ground:normal,DT_CENTER);
        actions.push_back(std::move(act));
        hits.push_back({box,Act,int(actions.size())-1});
        at+=wide+px(4);
    };
    for(const auto& code:places)tab(code,code==country,[this,code]{searchCountry=code;searchDue=0;scrolls[Searches]=0;});
    tab(L"+",false,[this]{ask=AddSearchPlace;});
    // The minus takes away the added place being shown.
    if(std::find(places.begin()+std::ptrdiff_t(fixed),places.end(),country)!=places.end())tab(L"−",false,[this,country]{
        searchCountry.clear();searchDue=0;scrolls[Searches]=0;
        change=[country](Config& next){auto& list=next.trendPlaces;list.erase(std::remove(list.begin(),list.end(),country),list.end());};
    });
    r.top+=row+px(3);
    vector<const WireSearch*> list;
    if(searchesFor==country)for(const auto& s:searches)if(onPlace(s.term+L" "+s.headline))list.push_back(&s);
    if(list.empty()){
        const bool loaded=searchesFor==country && !searches.empty();
        text(mono,loaded && region>=0?nothing(L"TRENDING SEARCHES"):wstring(L"WAITING FOR GOOGLE TRENDS…"),x,r.top,w,px(24),faint);
        return;
    }
    depth[Searches]=std::max<int>(0,int(list.size())-std::max<int>(0,(r.bottom-r.top)/row));
    scrolls[Searches]=std::clamp(scrolls[Searches],0,depth[Searches]);
    int y=r.top;
    for(size_t i=size_t(scrolls[Searches]);i<list.size() && y+row<=r.bottom;++i,y+=row){
        const auto& s=*list[i];
        const RECT line{r.left,y,r.right,y+row};
        const bool over=PtInRect(&line,cursor);
        if(over)fill(line,RGB(34,36,40));
        const int term=std::min(w*45/100,px(190));
        text(strong,s.term,x,y,term,row,over?bright:normal);
        text(mono,s.traffic,x+term+px(4),y,px(56),row,amber,DT_RIGHT);
        text(prose,s.headline,x+term+px(68),y,w-term-px(68),row,quiet);
        if(!s.link.empty()){addresses.push_back(s.link);hits.push_back({line,Address,int(addresses.size())-1});}
    }
}
void Wire::gatePane(const RECT& all,const Config& c){
    Tick day=0;for(const auto& g:gates)day=std::max(day,g.day);
    wstring note;
    if(day){auto t=c.displayTime(day+43200);note=format(L"SHIPS A DAY  ·  THROUGH %02d/%02d",t.wMonth,t.wDay);}
    auto r=frame(Gates,all,L"Shipping chokepoints",note,green);
    const int x=r.left+px(9),w=r.right-r.left-px(18);
    if(gates.empty()){text(mono,L"WAITING FOR IMF PORTWATCH…",x,r.top,w,px(24),faint);return;}
    constexpr const wchar_t* first[]{L"HORMUZ",L"MANDEB",L"SUEZ",L"PANAMA",L"MALACCA",L"TAIWAN",L"BOSPORUS",L"GIBRALTAR",L"DOVER",L"ORESUND",L"GOOD HOPE",L"KOREA",L"LUZON",L"YUCATAN",L"WINDWARD"};
    vector<std::pair<int,const WireGate*>> order;
    for(const auto& g:gates){
        auto name=upperCase(g.name);int at=99;
        for(int i=0;i<int(std::size(first));++i)if(name.find(first[i])!=wstring::npos)at=std::min(at,i);
        // The Suez Canal is the other end of the Red Sea, and the Korea Strait is Korea's.
        if(onPlace(g.name) || (region==5 && name.find(L"SUEZ")!=wstring::npos) || (region==4 && name.find(L"KOREA")!=wstring::npos))
            order.push_back({at,&g});
    }
    if(order.empty()){text(mono,nothing(L"SHIPPING CHOKEPOINTS"),x,r.top,w,px(24),faint);return;}
    std::stable_sort(order.begin(),order.end(),[](auto& a,auto& b){return a.first<b.first;});
    const bool charts=w>=px(400);
    const int name=w-px(charts?250:158);
    text(small,L"PASSAGE",x,r.top,name,px(16),faint);
    text(small,L"SHIPS",x+name,r.top,px(44),px(16),faint,DT_RIGHT);
    text(small,L"TANKERS",x+name+px(48),r.top,px(54),px(16),faint,DT_RIGHT);
    text(small,L"VS 7D",x+name+px(104),r.top,px(50),px(16),faint,DT_RIGHT);
    int y=r.top+px(17);
    const int row=px(18);
    depth[Gates]=std::max<int>(0,int(order.size())-std::max<int>(0,(r.bottom-y)/row));
    scrolls[Gates]=std::clamp(scrolls[Gates],0,depth[Gates]);
    for(size_t i=size_t(scrolls[Gates]);i<order.size() && y+row<=r.bottom;++i,y+=row){
        const auto& g=*order[i].second;
        const double change=g.mean>0?100*(g.total/g.mean-1):0;
        const COLORREF color=g.mean<5?quiet:change<=-25?red:change<=-10?amber:change>=10?green:normal;
        text(prose,upperCase(g.name),x,y,name-px(6),row,normal);
        text(strong,format(L"%.0f",g.total),x+name,y,px(44),row,bright,DT_RIGHT);
        text(mono,format(L"%.0f",g.tankers),x+name+px(48),y,px(54),row,normal,DT_RIGHT);
        text(mono,format(L"%+.0f%%",change),x+name+px(104),y,px(50),row,color,DT_RIGHT);
        if(charts)
        spark({x+name+px(164),y+px(3),r.right-px(9),y+row-px(3)},g.days,color,true);
    }
}
// This computer's clock carries the city's name only while both show the same
// time. The headlines use this computer's time, so it always comes first.
vector<WireClock> homeClocks(const Config& c,std::optional<int> offset,Tick utc){
    const auto t=c.displayTime(utc);
    const auto here=clockText(t.wHour,t.wMinute,t.wSecond);
    if(c.useUtc)return {{L"UTC",here}};
    if(!offset)return {{L"LOCAL",here}};
    const int there=int(((long long)(utc)+*offset)%86400/60);
    if(there==t.wHour*60+t.wMinute)return {{upperCase(c.place.name),here}};
    return {{L"LOCAL",here},{upperCase(c.place.name),clockText(there/60,there%60)}};
}
vector<WireClock> fittingClocks(const vector<WireClock>& homes,const wstring& utcTime,int room,
                                const std::function<int(const WireClock&)>& width,int gap){
    vector<WireClock> out;
    bool all=true;
    auto add=[&](const WireClock& clock){
        const int w=width(clock);
        if(w>room)return false;
        room-=w+gap;out.push_back(clock);return true;
    };
    for(const auto& home:homes)
        if(!add(home) && !(home.city!=L"LOCAL" && home.city!=L"UTC" && add({L"HOME",home.time})))all=false;
    if(all && !(homes.size()==1 && homes.front().city==L"UTC"))add({L"UTC",utcTime});
    return out;
}
void Wire::header(const RECT& r,const Config& c){
    const auto utc=utcSeconds();
    const int h=r.bottom-r.top;
    int on=0,hour=0;
    for(const auto& s:sources)on+=s.on;
    for(const auto& i:items)hour+=i.story.utc+3600>utc;
    const int feedsLive=live();
    int x=r.left+px(2);
    fill({x,r.top+px(6),x+px(4),r.bottom-px(6)},amber);
    // The OSINT desk is a page of its own, and says so.
    const bool desk=view==OsintView;
    text(title,desk?L"OSINTWIRE":view==WatchView?L"WATCH":view==AnalysisView?L"ANALYSIS":L"NEWSWIRE",x+px(12),r.top,px(desk?170:140),h,bright);
    x+=px(desk?180:150);
    // Drawn here, and made clickable by the full drawing.
    askBox={x,r.top+px(6),x+px(52),r.bottom-px(6)};
    fill(askBox,amber);
    fill({askBox.left+1,askBox.top+1,askBox.right-1,askBox.bottom-1},PtInRect(&askBox,cursor)?RGB(34,36,40):ground);
    text(strong,L"ASK",askBox.left,askBox.top,askBox.right-askBox.left,askBox.bottom-askBox.top,amber,DT_CENTER);
    x+=px(66);
    auto width=[&](const WireClock& clock){
        SIZE a{},b{};
        SelectObject(page,small);GetTextExtentPoint32W(page,clock.city.c_str(),int(clock.city.size()),&a);
        SelectObject(page,strong);GetTextExtentPoint32W(page,clock.time.c_str(),int(clock.time.size()),&b);
        return int(a.cx+b.cx)+px(8);
    };
    const auto homes=homeClocks(c,homeOffset,utc);
    // The counts give way to the home clocks on a narrow window.
    int homeRoom=0;
    for(const auto& home:homes)homeRoom+=width(home)+px(13);
    homeRoom+=width({zones[0].city,clockText(12,0)})+px(13);
    auto stat=[&](const wstring& value,const wchar_t* name,COLORREF color){
        SIZE a{},b{};
        SelectObject(page,strong);GetTextExtentPoint32W(page,value.c_str(),int(value.size()),&a);
        SelectObject(page,small);GetTextExtentPoint32W(page,name,lstrlenW(name),&b);
        if(x+a.cx+b.cx+px(18)+homeRoom>r.right)return;
        text(strong,value,x,r.top,a.cx+2,h,color);
        text(small,name,x+a.cx+px(6),r.top,b.cx+2,h,quiet);
        x+=a.cx+b.cx+px(18);
    };
    stat(format(L"%d/%d",feedsLive,on),L"FEEDS LIVE",feedsLive*4>=on*3?green:amber);
    stat(grouped(double(items.size()),0),L"HEADLINES IN 36 H",bright);
    stat(std::to_wstring(hour),L"THIS HOUR",bright);
    // Clocks, from the right, as many as fit.
    int right=r.right-px(2);
    auto clock=[&](const wstring& city,const wstring& time,COLORREF color){
        SIZE a{},b{};
        SelectObject(page,small);GetTextExtentPoint32W(page,city.c_str(),int(city.size()),&a);
        SelectObject(page,strong);GetTextExtentPoint32W(page,time.c_str(),int(time.size()),&b);
        const int w=a.cx+b.cx+px(8);
        if(right-w<x)return;
        text(small,city,right-w,r.top,a.cx+2,h,quiet);
        text(strong,time,right-b.cx,r.top,b.cx+2,h,color);
        right-=w+px(13);
    };
    SYSTEMTIME z{};GetSystemTime(&z);
    // Read from the left: this computer, the other cities, then UTC.
    auto line=fittingClocks(homes,format(L"%02d:%02d",z.wHour,z.wMinute),right-x,width,px(13));
    int room=right-x;
    for(const auto& one:line)room-=width(one)+px(13);
    vector<const Zone*> shown;
    for(const auto& zone:zones){
        if(std::any_of(homes.begin(),homes.end(),[&](const WireClock& home){return home.city==zone.city;}))continue; // Already there.
        const int w=width({zone.city,clockText(12,0)});
        if(w>room)break;
        room-=w+px(13);shown.push_back(&zone);
    }
    std::sort(shown.begin(),shown.end(),[](auto a,auto b){return a->east<b->east;});
    auto after=line.end();
    if(!line.empty() && line.back().city==L"UTC" && !c.useUtc)--after;
    vector<WireClock> others;
    for(auto zone:shown)others.push_back({zone->city,clockIn(zone->key)});
    line.insert(after,others.begin(),others.end());
    for(size_t i=line.size();i-->0;)clock(line[i].city,line[i].time,i?bright:amber);
}
void Wire::buildTape(HDC like){
    static const std::map<wstring,std::pair<const wchar_t*,int>> known{
        {L"^GSPC",{L"S&P 500",2}},{L"^DJI",{L"DOW",0}},{L"^IXIC",{L"NASDAQ",0}},{L"^VIX",{L"VIX",2}},{L"^TNX",{L"US 10Y %",2}},
        {L"CL=F",{L"WTI CRUDE",2}},{L"BZ=F",{L"BRENT",2}},{L"NG=F",{L"NAT GAS",2}},{L"GC=F",{L"GOLD",0}},{L"DX-Y.NYB",{L"US DOLLAR",2}},
        {L"LMT",{L"LOCKHEED",2}},{L"RTX",{L"RTX",2}},{L"NOC",{L"NORTHROP",2}},{L"GD",{L"GEN DYNAMICS",2}},
        {L"BTC",{L"BITCOIN",0}},{L"ETH",{L"ETHEREUM",0}},{L"SOL",{L"SOLANA",2}}};
    static const wchar_t* order[]{L"^GSPC",L"^DJI",L"^IXIC",L"^VIX",L"^TNX",L"CL=F",L"BZ=F",L"NG=F",L"GC=F",L"DX-Y.NYB",L"BTC",L"ETH",L"SOL",L"LMT",L"RTX",L"NOC",L"GD"};
    const double at=tapeStrip.at;
    const int h=tape.bottom-tape.top,cell=px(236);
    vector<const WireQuote*> list;
    for(auto s:order)for(const auto& q:quotes)if(q.symbol==s)list.push_back(&q);
    if(list.empty() || !tapeStrip.make(like,cell*int(list.size()),h)){tapeStrip.release();return;}
    tapeStrip.at=std::fmod(at,double(tapeStrip.width));
    const auto screen=page;page=tapeStrip.dc;
    fill({0,0,tapeStrip.width,h},ground);
    for(size_t i=0;i<list.size();++i){
        const auto& q=*list[i];
        auto [name,digits]=known.at(q.symbol);
        const int x=int(i)*cell;
        const COLORREF color=q.change>=.005?green:q.change<=-.005?red:normal;
        text(small,name,x+px(10),0,px(82),h,quiet);
        text(strong,grouped(q.price,digits),x+px(88),0,px(62),h,bright,DT_RIGHT);
        text(mono,format(L"%+.2f%%",q.change),x+px(152),0,px(54),h,color,DT_RIGHT);
        if(q.line.size()>2)spark({x+px(211),px(6),x+px(231),h-px(6)},q.line,color,false);
        fill({x+cell-1,px(6),x+cell,h-px(6)},edge);
    }
    page=screen;
    tapeStrip.links.push_back({0,0,{}}); // Marks this drawing as current.
}
void Wire::buildCrawl(Strip& strip,HDC like,const Config& c){
    vector<int> list;
    std::set<int> leads;
    auto here=[&](int i){return region<0 || (items[i].regions&(1u<<region));};
    for(int i:top){if(list.size()>=12)break;if(here(i) && leads.insert(items[i].lead).second)list.push_back(i);}
    for(int i=0;i<int(items.size()) && list.size()<30;++i)if(here(i) && leads.insert(items[i].lead).second)list.push_back(i);
    if(list.empty()){strip.release();return;}
    const int h=crawl.bottom-crawl.top;
    struct Part {wstring time,source,words;int a,b,w;};
    vector<Part> parts;
    int total=0;
    HDC probe=CreateCompatibleDC(like);
    auto measure=[&](HFONT font,const wstring& s){
        SIZE z{};SelectObject(probe,font);GetTextExtentPoint32W(probe,s.c_str(),int(s.size()),&z);return int(z.cx);
    };
    for(int i:list){
        auto t=c.displayTime(items[i].story.utc);
        Part p{clockText(t.wHour,t.wMinute),upperCase(sources[items[i].source].name),items[i].story.title,0,0,0};
        p.a=measure(mono,p.time)+px(8);p.b=measure(strong,p.source)+px(10);p.w=p.a+p.b+measure(prose,p.words)+px(44);
        total+=p.w;parts.push_back(std::move(p));
    }
    SelectObject(probe,GetStockObject(SYSTEM_FONT));DeleteDC(probe);
    if(!strip.make(like,total,h)){strip.release();return;}
    const auto screen=page;page=strip.dc;
    fill({0,0,total,h},RGB(16,12,5));
    int x=0;
    for(size_t n=0;n<parts.size();++n){
        const auto& p=parts[n];const auto& item=items[list[n]];
        text(mono,p.time,x+px(16),0,p.a,h,quiet);
        text(strong,p.source,x+px(16)+p.a,0,p.b,h,topicColor(item.topic));
        text(prose,p.words,x+px(16)+p.a+p.b,0,p.w-p.a-p.b-px(20),h,item.outlets>=4?RGB(255,206,130):RGB(255,184,92));
        fill({x+p.w-px(8),h/2-px(2),x+p.w-px(4),h/2+px(2)},faint);
        strip.links.push_back({x,x+p.w,item.story.link});
        x+=p.w;
    }
    page=screen;
}
void Wire::footer(){
    // What the page is made of, and proof that it is still arriving.
    const auto utc=utcSeconds();
    const int w=width,foot=height-px(18);
    fill({0,foot,w,height},ground);
    int busy=0,on=0;for(const auto& s:sources){busy+=s.task.valid();on+=s.on;}
    const bool good=on && live()*2>on;
    fill({px(4),foot+px(6),px(10),foot+px(12)},good?green:settled?red:amber);
    wstring state=!settled?format(L"CONNECTING TO %d FEEDS",on):good?L"RECEIVING":L"NO CONNECTION";
    if(latestAt)state+=format(L"  ·  LATEST %ls +%d, %ls AGO",upperCase(latest).c_str(),latestCount,upperCase(ago(latestAt,utc)).c_str());
    if(busy)state+=format(L"  ·  CHECKING %d",busy);
    text(small,state,px(18),foot,w/2-px(28),px(18),normal);
    text(small,L"PRICES YAHOO FINANCE (DELAYED), COINBASE  ·  ODDS POLYMARKET  ·  SEARCHES GOOGLE TRENDS  ·  CALENDAR FOREX FACTORY  ·  AIRCRAFT ADSB.LOL  ·  SHIPPING IMF PORTWATCH",w/2,foot,w/2-px(4),px(18),faint,DT_RIGHT);
}
void Wire::render(HDC like,int w,int h,int dpi,const Config& c,bool full){
    if(w<64 || h<64)return;
    if(!full && page && width==w && height==h && scale==dpi){
        fill({0,0,w,px(32)},ground);
        header({0,0,w,px(32)},c);footer();GdiFlush();
        return;
    }
    if(scale!=dpi){tapeStrip.release();crawlStrip.release();crawlNext.release();}
    fonts(dpi);
    if(!page || width!=w || height!=h){
        release();
        BITMAPINFO info{};auto& b=info.bmiHeader;
        b.biSize=sizeof(b);b.biWidth=w;b.biHeight=-h;b.biPlanes=1;b.biBitCount=32;
        void* raw=nullptr;
        bitmap=CreateDIBSection(like,&info,DIB_RGB_COLORS,&raw,nullptr,0);
        if(!bitmap)return;
        bits=static_cast<uint32_t*>(raw);
        page=CreateCompatibleDC(like);old=SelectObject(page,bitmap);
        width=w;height=h;
    }
    animate=c.animate;
    hits.clear();addresses.clear();actions.clear();lightRect={};paceRect={};dotRect={};panes.fill({});aiSpots.clear();tips.clear();cardBox={};
    fill({0,0,w,h},ground);
    const int gap=px(6);
    header({0,0,w,px(32)},c);
    actions.push_back([this]{ask=AskQuestion;});
    hits.push_back({askBox,Act,int(actions.size())-1});
    tape={0,px(34),w,px(58)};crawl={0,h-px(48),w,h-px(20)};
    if(!tapeStrip.width || tapeStrip.links.empty())buildTape(like);
    const int clock=int(twelveHour)*2+int(c.useUtc);
    if(!crawlStrip.width || clock!=crawlClock || (settled && !crawlSettled)){
        buildCrawl(crawlStrip,like,c);crawlNext.release();crawlSettled=settled;crawlClock=clock;
    }
    // Draw the next lap late, so that it carries the newest headlines.
    if(crawlStrip.width && !crawlNext.width && crawlStrip.at+w*2>crawlStrip.width)buildCrawl(crawlNext,like,c);

    const int y1=crawl.top-gap;
    // Everything, with one tab for each subject.
    vector<int> all;
    for(int i=0;i<int(items.size()) && all.size()<400;++i)
        if((filter<0 || items[i].topic==filter) && (region<0 || (items[i].regions&(1u<<region))))all.push_back(i);
    // While one place is picked, say so across the page, with the way out.
    int y0=tape.bottom+gap;
    if(region>=0 && view==NewsView){
        const RECT banner{gap,y0,w-gap,y0+px(24)};
        fill(banner,PtInRect(&banner,cursor)?RGB(96,36,28):RGB(60,24,18));
        text(strong,wstring(L"SHOWING ONLY ")+regions[region].name,banner.left+px(10),y0,(w-px(20))/2,px(24),bright);
        text(strong,L"SHOW EVERYTHING  ✕   (ESC)",banner.right-px(230),y0,px(220),px(24),amber,DT_RIGHT);
        hits.push_back({banner,Region,region});
        y0=banner.bottom+gap;
    }
    // Something big enough to say on the page itself.
    if(view==NewsView || view==OsintView)if(const auto* event=urgent(c)){
        // In a narrow window the buttons go under the headline, not beside it.
        const int tall=MulDiv(w,96,scale)<700?px(96):px(70);
        breakingBanner(*event,{gap,y0,w-gap,y0+tall});
        y0+=tall+gap;
    }
    const int H=y1-y0;
    auto everything=[&](const RECT& r){
        auto inside=frame(Everything,r,region>=0?wstring(L"Live wire  ·  ")+regions[region].name:L"Live wire",
                          format(aiOn?L"%d SHOWN":L"%d SHOWN  ·  OTHER LANGUAGES NEED THE AI MODEL",int(all.size())),amber);
        constexpr const wchar_t* tabs[]{L"ALL",L"WORLD",L"US",L"LOCAL",L"CONFLICT",L"MARKETS",L"CYBER"};
        int x=inside.left+px(6);
        const int tabHeight=px(20);
        for(int i=-1;i<TopicCount;++i){
            SIZE size{};SelectObject(page,strong);
            GetTextExtentPoint32W(page,tabs[i+1],lstrlenW(tabs[i+1]),&size);
            RECT tab{x,inside.top,x+size.cx+px(16),inside.top+tabHeight};
            if(tab.right>inside.right)break;
            const bool on=filter==i;
            const auto color=i<0?amber:topicColor(i);
            if(on)fill(tab,color);
            else if(PtInRect(&tab,cursor))fill(tab,RGB(34,36,40));
            text(on?strong:mono,tabs[i+1],tab.left,tab.top,tab.right-tab.left,tabHeight,on?ground:color,DT_CENTER);
            hits.push_back({tab,Filter,i});
            x=tab.right+px(4);
        }
        // The way to the alerts and the X list, at the end of the tabs.
        // Always there: when nothing is breaking this is the only way to the alerts.
        auto wide=[&](const wchar_t* name){
            SIZE size{};SelectObject(page,strong);GetTextExtentPoint32W(page,name,lstrlenW(name),&size);
            return int(size.cx)+px(18);
        };
        const wchar_t* label=x+wide(L"ALERTS & OSINT")<=inside.right-px(4)?L"ALERTS & OSINT":L"ALERTS";
        // With no room after the tabs it sits in the title bar, which every size has.
        const bool beside=x+wide(label)<=inside.right-px(4);
        button(beside?inside.right-wide(label)-px(4):r.left+px(11)+wide(L"LIVE WIRE"),beside?inside.top:r.top+px(1),
               label,false,red,[this]{opened=-1;show(BreakingView);});
        inside.top+=tabHeight+px(4);
        stories(Everything,inside,all,true,c);
    };
    auto subject=[&](Pane id,int topic,const RECT& r){
        auto list=choose(topic);
        if(region>=0)list.erase(std::remove_if(list.begin(),list.end(),
            [&](int i){return !(items[size_t(i)].regions&(1u<<region));}),list.end());
        auto name=topic==Local?wstring(L"Local  ·  ")+c.place.name:wstring(topicName(topic));
        auto inside=frame(id,r,name,std::to_wstring(list.size()),topicColor(topic));
        stories(id,inside,list,false,c);
    };
    auto leading=[&](const RECT& r){
        auto inside=frame(Top,r,L"Top stories",L"RANKED BY HOW MANY OUTLETS HAVE IT",bright);
        auto list=top;
        if(region>=0)list.erase(std::remove_if(list.begin(),list.end(),
            [&](int i){return !(items[size_t(i)].regions&(1u<<region));}),list.end());
        stories(Top,inside,list,false,c);
    };
    auto column=[&](int x,int wide,std::initializer_list<std::pair<int,std::function<void(const RECT&)>>> parts){
        int sum=0;for(auto& p:parts)sum+=p.first;
        int y=y0,used=0;
        const int room=H-gap*(int(parts.size())-1);
        size_t n=0;
        for(auto& p:parts){
            used+=p.first;
            const int bottom=++n==parts.size()?y1:y0+room*used/sum+gap*int(n-1);
            p.second({x,y,x+wide,bottom});
            y=bottom+gap;
        }
    };
    auto worldPart=[&](const RECT& r){subject(WorldPane,World,r);};
    auto nation=[&](const RECT& r){subject(NationPane,Nation,r);};
    auto local=[&](const RECT& r){subject(LocalPane,Local,r);};
    auto conflict=[&](const RECT& r){subject(ConflictPane,Conflict,r);};
    auto market=[&](const RECT& r){subject(MarketPane,Markets,r);};
    auto cyber=[&](const RECT& r){subject(CyberPane,Cyber,r);};
    auto risks=[&](const RECT& r){riskPane(r);};
    auto military=[&](const RECT& r){militaryPane(r);};
    auto passages=[&](const RECT& r){gatePane(r,c);};
    auto bets=[&](const RECT& r){oddsPane(r,c);};
    auto official=[&](const RECT& r){noticePane(r,c);};
    auto trends=[&](const RECT& r){searchPane(r,c);};
    auto now=[&](const RECT& r){nowPane(r);};
    auto arrived=[&](const RECT& r){historyPane(r,c);};
    auto list=[&](const RECT& r){postsPane(r,c);};
    const int wide=MulDiv(w,96,scale);
    featureRect={};plot={};plotPoints=0;
    // The odds keep room for their chart, whatever shares the column.
    auto chart=[&](int weight,int others){
        // Less for it in a short window, so the headlines above still show.
        const int need=std::min(px(360),H*(H<px(760)?55:70)/100);
        return H>need?std::max(weight,(others*need+H-need-1)/(H-need)):weight;
    };
    // Nothing of a page may spill under the ticker in a short window.
    const int unclipped=SaveDC(page);
    IntersectClipRect(page,0,y0,w,y1);
    if(view==GlobeView)globeView({0,y0,w,y1},c);
    else if(view==WatchView)watchView({0,y0,w,y1},c);
    else if(view==AnalysisView)analysisView({0,y0,w,y1},c);
    else if(view==BreakingView)breakingView({0,y0,w,y1},c);
    else if(view==OsintView)osintView({0,y0,w,y1},c);
    else if(wide>=1750){
        const int a=(w-3*gap)*29/100,b=(w-3*gap)*245/1000,d=w-3*gap-a-2*b;
        // The calendar and the notices share the last row.
        auto pair=[&](const RECT& r){
            const int middle=r.left+(r.right-r.left)*47/100;
            calendarPane({r.left,r.top,middle-gap/2,r.bottom},c);
            noticePane({middle+gap-gap/2,r.top,r.right,r.bottom},c);
        };
        if(aiHere)column(0,a,{{19,everything},{20,now},{chart(51,49),bets},{10,pair}});
        else column(0,a,{{22,everything},{chart(68,32),bets},{10,pair}});
        column(a+gap,b,{{34,leading},{33,worldPart},{33,nation}});
        column(a+b+2*gap,b,{{27,conflict},{23,market},{17,cyber},{17,local},{16,trends}});
        if(!c.osint)column(a+2*b+3*gap,d,{{29,risks},{33,military},{24,passages},{14,arrived}});
        else column(a+2*b+3*gap,d,{{38,list},{25,risks},{21,military},{16,passages}});
    }else if(wide>=1050){
        const int a=(w-2*gap)*42/100,b=(w-2*gap)*30/100,d=w-2*gap-a-b;
        if(!aiHere)column(0,a,{{24,everything},{chart(76,24),bets}});
        else if(H<px(760))column(0,a,{{23,everything},{19,now},{chart(58,42),bets}});
        else column(0,a,{{21,everything},{22,now},{chart(57,43),bets}});
        column(a+gap,b,{{26,leading},{21,worldPart},{19,nation},{17,local},{17,trends}});
        if(!c.osint)column(a+b+2*gap,d,{{25,risks},{26,military},{18,passages},{18,official},{13,arrived}});
        else column(a+b+2*gap,d,{{36,list},{24,risks},{22,military},{18,official}});
    }else if(wide<650){
        // Two columns would be too narrow for a headline or a table.
        // In a short window two readable panels beat four squashed ones.
        if(H<px(600))column(0,w,{{55,everything},{45,c.osint?std::function<void(const RECT&)>(list):std::function<void(const RECT&)>(leading)}});
        else if(!c.osint)column(0,w,{{26,everything},{19,leading},{chart(43,57),bets},{12,trends}});
        else column(0,w,{{24,everything},{22,list},{17,leading},{chart(37,63),bets}});
    }else{
        const int a=(w-gap)*52/100;
        if(aiHere && H>=px(600))column(0,a,{{21,everything},{22,now},{chart(57,43),bets}});
        else column(0,a,{{32,everything},{chart(68,32),bets}});
        if(!c.osint)column(a+gap,w-gap-a,{{30,leading},{26,risks},{17,military},{14,trends},{13,arrived}});
        else column(a+gap,w-gap-a,{{32,list},{26,leading},{25,risks},{17,military}});
    }
    RestoreDC(page,unclipped);
    drawing=-1;
    if(view==NewsView)storyCard(c);else cardLink.clear();
    footer();
    drawCard();
    aiTag();
    tipBox();
    GdiFlush();
}
void Wire::present(HDC to,const RECT& area,bool moves){
    if(!page)return;
    const int w=std::min<int>(area.right-area.left,width),h=std::min<int>(area.bottom-area.top,height);
    const auto now=GetTickCount64();
    const double passed=lastFrame && now-lastFrame<250?double(now-lastFrame)/1000:0;
    lastFrame=now;
    BitBlt(to,area.left,area.top,w,tape.top,page,0,0,SRCCOPY);
    BitBlt(to,area.left,area.top+tape.bottom,w,crawl.top-tape.bottom,page,0,tape.bottom,SRCCOPY);
    BitBlt(to,area.left,area.top+crawl.bottom,w,h-crawl.bottom,page,0,crawl.bottom,SRCCOPY);
    auto slide=[&](Strip& s,const RECT& r,double speed){
        if(!s.width){
            RECT empty{area.left,area.top+r.top,area.left+w,area.top+r.bottom};
            SetDCBrushColor(to,ground);FillRect(to,&empty,HBRUSH(GetStockObject(DC_BRUSH)));
            return;
        }
        // Rest under the pointer so a headline can be clicked.
        if(moves && !PtInRect(&r,cursor))s.at+=passed*speed*scale/96;
        Strip* next=&s==&crawlStrip && crawlNext.width?&crawlNext:&s;
        if(s.at>=s.width){
            s.at-=s.width;
            if(next!=&s){s.steal(crawlNext);next=&s;}
        }
        int x=-int(s.at);
        for(auto part=&s;x<w;part=next){
            const int from=std::max(0,x),skip=from-x,n=std::min(part->width-skip,w-from);
            if(n>0)BitBlt(to,area.left+from,area.top+r.top,n,part->height,part->dc,skip,0,SRCCOPY);
            x+=part->width;
        }
    };
    slide(tapeStrip,tape,38);
    slide(crawlStrip,crawl,62);
}
int Wire::aiSpotAt(POINT p)const{
    for(size_t i=0;i<aiSpots.size();++i)if(PtInRect(&aiSpots[i].box,p))return int(i);
    return -1;
}
void Wire::aiStarAt(int x,int y,int size)const{
    GdiFlush();
    Gdiplus::Graphics g(page);
    // The list may be clipped; keep the star inside it too.
    RECT clip{};
    if(GetClipBox(page,&clip))g.SetClip(Gdiplus::RectF(float(clip.left),float(clip.top),float(clip.right-clip.left),float(clip.bottom-clip.top)));
    aiStar(g,float(x),float(y),float(size),true);
}
int Wire::tipAt(POINT p)const{
    for(size_t i=0;i<tips.size();++i)if(PtInRect(&tips[i].box,p))return int(i);
    return -1;
}
void Wire::tipBox(){
    const int at=tipAt(cursor);
    if(at<0 || card.open)return;
    const auto& lines=tips[size_t(at)].lines;
    SelectObject(page,small);
    int wide=0;
    for(const auto& l:lines){SIZE size{};GetTextExtentPoint32W(page,l.c_str(),int(l.size()),&size);wide=std::max<int>(wide,size.cx);}
    const int row=px(15),w=wide+px(20),h=row*int(lines.size())+px(10);
    const int x=std::clamp(int(cursor.x)-w/2,px(4),std::max(px(4),width-w-px(4)));
    const int y=cursor.y+px(18)+h<height?cursor.y+px(18):cursor.y-h-px(8);
    fill({x,y,x+w,y+h},RGB(90,94,104));
    fill({x+1,y+1,x+w-1,y+h-1},RGB(22,23,26));
    for(size_t i=0;i<lines.size();++i)text(small,lines[i],x+px(10),y+px(5)+row*int(i),wide+px(2),row,i?normal:bright);
}
// A little note beside whatever the model wrote, while it is pointed at.
void Wire::aiTag(){
    const int at=aiSpotAt(cursor);
    if(at<0)return;
    const RECT spot=aiSpots[size_t(at)].box;
    const wchar_t* said=aiSpots[size_t(at)].translated?L"Translated by AI. Can be wrong.":L"Written by AI. Can be wrong.";
    SelectObject(page,small);
    SIZE size{};GetTextExtentPoint32W(page,said,int(wcslen(said)),&size);
    const int w=size.cx+px(32),h=px(20);
    const int x=std::clamp(int(cursor.x)-w/2,px(4),std::max(px(4),width-w-px(4)));
    const int y=spot.top-h-px(2)>0?spot.top-h-px(2):spot.bottom+px(2);
    fill({x,y,x+w,y+h},RGB(132,96,230));
    fill({x+1,y+1,x+w-1,y+h-1},RGB(26,24,32));
    aiStarAt(x+px(6),y+(h-px(13))/2,px(13));
    text(small,said,x+px(24),y,w-px(28),h,RGB(228,212,255));
}
bool Wire::point(POINT p){
    const int before=pointAt(cursor),spot=aiSpotAt(cursor),tip=tipAt(cursor);
    cursor=p;
    const bool read=pointAt(cursor)!=before || aiSpotAt(cursor)!=spot || tipAt(cursor)!=tip; // Another moment on the chart, or AI text.
    int next=-1;
    for(size_t i=0;i<hits.size();++i)if(PtInRect(&hits[i].box,p)){next=int(i);break;}
    if(PtInRect(&crawl,p) && crawlStrip.width)next=int(hits.size());
    if(next==hovered)return read;
    hovered=next;
    if(next>=0 && next<int(hits.size()) && hits[next].kind==Story && hits[next].value<int(items.size()))
        reading=items[hits[next].value].story.link;
    if(next>=0 && next<int(hits.size()) && hits[next].kind==Market && hits[next].value<int(odds.size())){
        market=odds[hits[next].value].link;marketUntil=utcSeconds()+20;
    }
    return true;
}
bool Wire::wheel(int delta,bool sideways){
    for(int i=0;i<PaneCount;++i)if(PtInRect(&panes[i],cursor)){
        if(sideways){
            const int next=std::clamp(slides[i]+delta*px(60)/WHEEL_DELTA,0,reach[i]);
            if(next==slides[i])return false;
            slides[i]=next;return true;
        }
        const bool pixels=i==Now;
        int& rest=pixels?rolledSide:rolled;
        rest+=delta*(pixels?px(60):3);
        const int by=rest/WHEEL_DELTA;rest%=WHEEL_DELTA;
        const int next=std::clamp(scrolls[i]-by,0,depth[i]);
        if(next==scrolls[i])return false;
        scrolls[i]=next;return true;
    }
    return false;
}
bool Wire::press(POINT p,wstring& open){
    if(PtInRect(&crawl,p) && crawlStrip.width){
        int x=int(crawlStrip.at)+p.x;
        auto strip=&crawlStrip;
        if(x>=strip->width){
            x-=strip->width;
            if(crawlNext.width)strip=&crawlNext;
            x%=strip->width;
        }
        for(const auto& l:strip->links)if(x>=l.left && x<l.right)open=l.url;
        return false;
    }
    for(const auto& hit:hits)if(PtInRect(&hit.box,p)){
        if(hit.kind==Story){if(hit.value<int(items.size()))open=items[hit.value].story.link;return false;}
        if(hit.kind==Address){if(hit.value<int(addresses.size()))open=addresses[hit.value];return false;}
        if(hit.kind==Act){
            if(hit.value<int(actions.size())){const auto act=actions[size_t(hit.value)];act();}
            if(!jumpLink.empty()){open=std::exchange(jumpLink,{});return false;}
            return true;
        }
        if(hit.kind==Market){if(hit.value<int(odds.size()))open=odds[hit.value].link;return false;}
        if(hit.kind==MarketGroup){oddsGroup=hit.value;market.clear();scrolls[Odds]=0;return true;}
        if(hit.kind==Filter)filter=hit.value;
        else focusPlace(region==hit.value?-1:hit.value);
        scrolls[Everything]=0;
        return true;
    }
    return false;
}
bool Wire::clear(){
    if(card.open){closeCard();return true;}
    if(!viewing.link.empty()){viewing={};return true;}
    if(view==BreakingView || view==OsintView){show(NewsView);return true;}
    if(filter<0 && region<0)return false;
    focusPlace(-1);filter=-1;scrolls.fill(0);
    return true;
}
void Wire::focusPlace(int place){
    const int next=place>=0 && place<int(std::size(regions))?place:-1;
    if(next!=region){ // The ticker and the briefing were about somewhere else.
        crawlStrip.release();crawlNext.release();
        brief.clear();briefAt=briefRetry=0;
    }
    region=next;
    scrolls.fill(0);
}
bool Wire::overPlace(int place,double lat,double lon){
    if(place<0 || place>=int(std::size(regionBoxes)))return true;
    const auto& b=regionBoxes[place];
    return lat>=b.south && lat<=b.north && lon>=b.west && lon<=b.east;
}
bool Wire::namesPlace(int place,const wstring& text){
    if(place<0 || place>=int(std::size(regions)))return true;
    return mentions(folded(text),regions[place].keys);
}
bool Wire::onPlace(const wstring& text)const{return namesPlace(region,text);}
wstring Wire::nothing(const wchar_t* what)const{
    return wstring(L"NO ")+what+L" ON "+regions[region].name+L" RIGHT NOW";
}
}
