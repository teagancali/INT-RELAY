// Custom build: the watch board's counting.
#include "watch.hpp"
#include "instruments.hpp"
#include <chrono>
#include <future>
#include <set>
#include <picojson.h>

namespace hud::watch {
namespace {
using J=picojson::value;
const J& field(const J& a,const char* key){
    static const J empty;
    return a.is<picojson::object>()?a.get(key):empty;
}
const picojson::array& list(const J& a){
    static const picojson::array none;
    return a.is<picojson::array>()?a.get<picojson::array>():none;
}
constexpr int bit(WatchWhat w){return 1<<int(w);}
bool hasWord(const wstring& title,const wstring& word){
    if(word.empty())return false;
    wstring a=title,b=word;
    for(auto& c:a)c=wchar_t(towlower(c));
    for(auto& c:b)c=wchar_t(towlower(c));
    for(size_t at=a.find(b);at!=wstring::npos;at=a.find(b,at+1)){
        const bool start=!at || !iswalnum(a[at-1]);
        const bool end=at+b.size()>=a.size() || !iswalnum(a[at+b.size()]);
        if(start && end)return true;
    }
    return false;
}
}
namespace {
std::optional<Notice> waiting;
Level showing=Level::Quiet;
}
void notify(const wstring& title,const wstring& text){waiting=Notice{title,text};}
std::optional<Notice> takeNotice(){auto out=std::move(waiting);waiting.reset();return out;}
void showLevel(Level level){showing=level;}
Level shownLevel(){return showing;}
bool inside(const WatchSpot& spot,double lat,double lon,int miles){
    if(spot.box){
        const bool across=spot.west>spot.east;
        return lat>=spot.south && lat<=spot.north && (across?lon>=spot.west || lon<=spot.east:lon>=spot.west && lon<=spot.east);
    }
    return distanceMiles(spot.lat,spot.lon,lat,lon)<=miles;
}
wstring spotKey(const WatchSpot& spot){return format(L"%.3f,%.3f",spot.lat,spot.lon);}
const wchar_t* whatName(int what){
    static const wchar_t* names[]{L"military aircraft",L"tankers",L"surveillance planes",L"airlifters",L"fighters and bombers",
        L"airspace restrictions",L"heavy GPS jamming",L"countries losing internet",L"M5+ earthquakes",L"severe weather alerts",
        L"headlines with a word",L"stories 6+ outlets are on",L"new airspace restrictions"};
    static_assert(std::size(names)==size_t(WatchWhat::Count));
    return what>=0 && what<int(WatchWhat::Count)?names[what]:L"";
}
bool whatNeedsPlace(int what){
    return what!=int(WatchWhat::Internet) && what!=int(WatchWhat::Headlines) && what!=int(WatchWhat::BigStory);
}
Reading read(const Snapshot& s,int what,const WatchSpot& spot,int miles,const wstring& word){
    const auto fresh=[&](Tick at,Tick most){return at && s.utc<at+most;};
    Reading out;
    switch(WatchWhat(what)){
    case WatchWhat::Military:case WatchWhat::Tankers:case WatchWhat::Recon:case WatchWhat::Airlift:case WatchWhat::Combat:
        if(!fresh(s.militaryAt,900))return out;
        out.known=true;
        for(const auto& craft:s.military){
            if(!inside(spot,craft.lat,craft.lon,miles))continue;
            const Force role=forceRole(craft.type);
            if(what==int(WatchWhat::Military) || (what==int(WatchWhat::Tankers) && role==Force::Tanker) ||
               (what==int(WatchWhat::Recon) && role==Force::Recon) || (what==int(WatchWhat::Airlift) && role==Force::Airlift) ||
               (what==int(WatchWhat::Combat) && role==Force::Combat))++out.count;
        }
        return out;
    case WatchWhat::Airspace:
        // The FAA publishes these for United States airspace only.
        if(!fresh(s.restrictionsAt,3600))return out;
        out.known=true;
        for(const auto& p:s.restrictions)out.count+=inside(spot,p.lat,p.lon,miles);
        return out;
    case WatchWhat::NewAirspace:
        if(!fresh(s.restrictionsAt,3600))return out;
        out.known=true;
        for(const auto& p:s.restrictions)out.count+=p.since && s.utc<p.since+6*3600 && inside(spot,p.lat,p.lon,miles);
        return out;
    case WatchWhat::Jamming:
        if(!s.jamming)return out;
        out.known=true;
        for(const auto& cell:s.jamming->cells)
            if(cell.share>.10f && !cell.ring.empty() && inside(spot,cell.ring[0].first,cell.ring[0].second,miles))++out.count;
        return out;
    case WatchWhat::Internet:
        if(!fresh(s.outagesAt,24*3600))return out;
        out.known=true;out.count=int(s.outages.size());return out;
    case WatchWhat::Quakes:
        if(!fresh(s.quakesAt,3600))return out;
        out.known=true;
        for(const auto& q:s.quakes)out.count+=q.magnitude>=5 && s.utc<q.utc+86400 && inside(spot,q.lat,q.lon,miles);
        return out;
    case WatchWhat::Weather:{
        const auto found=s.weather.find(spotKey(spot));
        if(!fresh(s.weatherAt,3600) || found==s.weather.end())return out;
        out.known=true;out.count=found->second;return out;
    }
    case WatchWhat::Headlines:case WatchWhat::BigStory:{
        if(!fresh(s.headlinesAt,3600))return out;
        out.known=true;
        std::set<int> stories; // One story told by many outlets counts once.
        for(const auto& h:s.headlines){
            if(s.utc>=h.utc+6*3600)continue;
            if(what==int(WatchWhat::Headlines)?hasWord(h.title,word):h.outlets>=6)stories.insert(h.lead);
        }
        out.count=int(stories.size());return out;
    }
    default:return out;
    }
}
const wchar_t* levelName(Level level){
    return level==Level::Alert?L"ALERT":level==Level::HeadsUp?L"HEADS UP":level==Level::Quiet?L"QUIET":L"NO DATA";
}
bool State::take(const Reading& reading,int atLeast,Tick utc){
    if(!reading.known){level=Level::NoData;hits=0;quietSince=0;return false;}
    count=reading.count;
    atLeast=std::max(1,atLeast);
    const Level before=level;
    if(count>=atLeast){
        ++hits;quietSince=0;
        if(hits>=2){
            level=Level::Alert;
            if(before!=Level::Alert){since=utc;return true;}
        }else if(level!=Level::Alert)level=Level::HeadsUp;
        return false;
    }
    hits=0;
    if(level==Level::Alert){
        if(!quietSince)quietSince=utc;
        if(utc<quietSince+600)return false;
    }
    level=atLeast>=3 && count*10>=atLeast*6?Level::HeadsUp:Level::Quiet;
    return false;
}
// A running mean and spread, added to at most four times an hour so that the
// learning means days rather than a busy afternoon.
void learn(WatchBox& box,int count,Tick utc){
    if(box.sampled && utc<box.sampled+900)return;
    if(!box.since)box.since=utc;
    box.sampled=utc;
    // Old weeks fade, so that "usual" can move with the place.
    if(box.samples>=2000){box.spread*=1999./2000;box.samples=1999;}
    ++box.samples;
    const double delta=count-box.mean;
    box.mean+=delta/double(box.samples);
    box.spread+=delta*(count-box.mean);
}
bool learned(const WatchBox& box,Tick utc){return box.since && utc>=box.since+7*86400 && box.samples>=100;}
double usual(const WatchBox& box){return box.mean;}
int ceiling(const WatchBox& box){
    const double sigma=box.samples>1?std::sqrt(std::max(0.,box.spread/double(box.samples-1))):0;
    return std::max(3,int(std::ceil(box.mean+2*sigma+1)));
}
vector<WatchSpot> spots(const Config& c){
    vector<WatchSpot> out;
    auto add=[&](const wstring& name,double lat,double lon){
        WatchSpot s;s.name=name;s.lat=lat;s.lon=lon;out.push_back(std::move(s));
    };
    add(c.place.name.empty()?L"Home":c.place.name,c.place.lat,c.place.lon);
    for(const auto& saved:c.places)add(saved.place.name,saved.place.lat,saved.place.lon);
    for(const auto& shape:c.drawings)if(shape.points.size()>=3){
        WatchSpot s;s.name=shape.name;s.box=true;
        s.south=s.north=shape.points[0].first;s.west=s.east=shape.points[0].second;
        for(const auto& [lat,lon]:shape.points){
            s.south=std::min(s.south,double(lat));s.north=std::max(s.north,double(lat));
            s.west=std::min(s.west,double(lon));s.east=std::max(s.east,double(lon));
        }
        s.lat=(s.south+s.north)/2;s.lon=(s.west+s.east)/2;out.push_back(std::move(s));
    }
    add(L"Havana",23.1,-82.4);add(L"Caracas",10.5,-66.9);add(L"Taipei",25.0,121.6);add(L"Seoul",37.6,127.0);
    add(L"Tehran",35.7,51.4);add(L"Kyiv",50.4,30.5);add(L"Kaliningrad",54.7,20.5);add(L"Tel Aviv",32.1,34.8);
    add(L"Washington",38.9,-77.0);add(L"Anchorage",61.2,-149.9);
    return out;
}
unsigned wanted(const Config& c){
    unsigned out=0;
    if(c.watchSetup==1)out=c.watchSwitches;
    else if(c.watchSetup==2)for(const auto& rule:c.watchRules)out|=1u<<rule.what;
    else if(c.watchSetup==3 && !c.watchBoxes.empty())out=bit(WatchWhat::Military);
    return out;
}
vector<Notam> readRestrictions(const std::string& geojson){
    vector<Notam> out;
    J root;
    if(!picojson::parse(root,geojson).empty())return out;
    std::set<std::string> seen;
    for(const auto& feature:list(field(root,"features"))){
        const auto& key=field(field(feature,"properties"),"NOTAM_KEY");
        if(!key.is<std::string>())continue;
        const auto id=key.get<std::string>().substr(0,key.get<std::string>().find('-'));
        // The first corner of the first ring stands for the whole notice.
        const J* at=&field(field(feature,"geometry"),"coordinates");
        for(int depth=0;depth<3 && !list(*at).empty() && list(list(*at).front()).size() && !list(*at).front().get<picojson::array>().front().is<double>();++depth)
            at=&list(*at).front();
        if(list(*at).empty())continue;
        const auto& p=list(list(*at).front());
        if(p.size()<2 || !p[0].is<double>() || !p[1].is<double>() || !seen.insert(id).second)continue;
        out.push_back({p[1].get<double>(),p[0].get<double>(),id,0});
    }
    return out;
}
vector<Snapshot::Quake> readQuakes(const std::string& geojson){
    vector<Snapshot::Quake> out;
    J root;
    if(!picojson::parse(root,geojson).empty())return out;
    for(const auto& feature:list(field(root,"features"))){
        const auto& props=field(feature,"properties");
        const auto& mag=field(props,"mag");const auto& time=field(props,"time");
        const auto& p=list(field(field(feature,"geometry"),"coordinates"));
        if(!mag.is<double>() || !time.is<double>() || p.size()<2 || !p[0].is<double>() || !p[1].is<double>())continue;
        out.push_back({p[1].get<double>(),p[0].get<double>(),mag.get<double>(),Tick(time.get<double>()/1000+11644473600.)}); // Milliseconds since 1970.
    }
    return out;
}
int readWeather(const std::string& geojson){
    J root;
    if(!picojson::parse(root,geojson).empty() || !field(root,"features").is<picojson::array>())return -1;
    int count=0;
    for(const auto& feature:list(field(root,"features"))){
        const auto& severity=field(field(feature,"properties"),"severity");
        if(severity.is<std::string>() && (severity.get<std::string>()=="Severe" || severity.get<std::string>()=="Extreme"))++count;
    }
    return count;
}
void refresh(Snapshot& s,const Config& c,unsigned want){
    struct Reply {bool ok=false;vector<Notam> points;vector<Snapshot::Quake> quakes;std::map<wstring,int> weather;};
    static std::future<Reply> tfr,quake,sky;
    static Tick tfrDue=0,quakeDue=0,skyDue=0;
    static std::map<std::string,Tick> seen; // When each notice was first met.
    auto ready=[](std::future<Reply>& f){return f.valid() && f.wait_for(std::chrono::seconds(0))==std::future_status::ready;};
    auto take=[&](std::future<Reply>& f){Reply r;try{r=f.get();}catch(...){}return r;};
    if(ready(tfr))if(auto r=take(tfr);r.ok){
        const bool first=seen.empty();
        std::map<std::string,Tick> now;
        for(auto& p:r.points){
            const auto held=seen.find(p.id);
            now[p.id]=p.since=held!=seen.end()?held->second:first?0:s.utc;
        }
        seen=std::move(now);
        s.restrictions=std::move(r.points);s.restrictionsAt=s.utc;
    }
    if(ready(quake))if(auto r=take(quake);r.ok){s.quakes=std::move(r.quakes);s.quakesAt=s.utc;}
    if(ready(sky))if(auto r=take(sky);r.ok){s.weather=std::move(r.weather);s.weatherAt=s.utc;}
    if(want&bit(WatchWhat::Jamming))s.jamming=worldJamming(s.utc);
    try{
        if((want&(bit(WatchWhat::Airspace)|bit(WatchWhat::NewAirspace))) && !tfr.valid() && s.utc>=tfrDue){
            tfrDue=s.utc+900;
            tfr=std::async(std::launch::async,[]{
                unsigned retry=0;
                const auto body=downloadLookup(L"tfr.faa.gov",L"/geoserver/TFR/ows?service=WFS&version=1.1.0&request=GetFeature"
                    L"&typeName=TFR:V_TFR_LOC&outputFormat=application/json&srsname=EPSG:4326",retry);
                Reply r;r.points=readRestrictions(body);r.ok=!r.points.empty();return r;
            });
        }
        if((want&bit(WatchWhat::Quakes)) && !quake.valid() && s.utc>=quakeDue){
            quakeDue=s.utc+600;
            quake=std::async(std::launch::async,[]{
                unsigned retry=0;
                const auto body=downloadLookup(L"earthquake.usgs.gov",L"/earthquakes/feed/v1.0/summary/4.5_day.geojson",retry);
                Reply r;r.quakes=readQuakes(body);r.ok=!body.empty();return r;
            });
        }
        if((want&bit(WatchWhat::Weather)) && !sky.valid() && s.utc>=skyDue){
            skyDue=s.utc+600;
            vector<WatchSpot> places;
            if(c.watchSetup==1)places.push_back(c.watchSpot);
            else for(const auto& rule:c.watchRules)if(rule.what==int(WatchWhat::Weather) && places.size()<6)places.push_back(rule.spot);
            sky=std::async(std::launch::async,[places]{
                Reply r;
                for(const auto& p:places){
                    unsigned retry=0;
                    const int n=readWeather(downloadLookup(L"api.weather.gov",format(L"/alerts/active?point=%.3f,%.3f",p.lat,p.lon),retry));
                    if(n>=0){r.weather[spotKey(p)]=n;r.ok=true;}
                }
                return r;
            });
        }
    }catch(...){}
}
}
