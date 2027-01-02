#include <atomic>
#include "instruments.hpp"
#ifndef __APPLE__
#include <mmsystem.h>
#endif
#include <mutex>
#include <set>

namespace hud {
#include "map-alerts.inc"

// New batches displace older stories in the widget. Keep recent pins in
// memory for the map, without making additional requests or storing a log.
void retainMapStories(Instrument& next,const Instrument& previous,Tick utc){
    std::set<wstring> seen;
    auto key=[](const Contact& p)->const wstring&{
        return p.sources.empty()?p.name:p.sources.front().url;
    };
    for(auto* list:{&next.points,&next.mapExtras})for(auto& p:*list)seen.insert(key(p));
    for(auto* list:{&previous.points,&previous.mapExtras})for(auto& p:*list){
        if(next.mapExtras.size()>=512)return;
        if(p.hasPin && p.utc+storyLifetime>utc && seen.insert(key(p)).second)next.mapExtras.push_back(p);
    }
}

Channels defaultChannels(){
    Channels result;
    for(auto& ch:channels)result.set(ch.id);
    // First run and Default share one preset. Category modes still include every member.
    for(auto id:{Broadcast,Aprs,PollutionMap,Metar,HamPass,Antipode,Towers,Position,
                 Fires,Lightning,Radar,GpsWeek,Locator,Repeater,HF,Ocean,Plants,Radiation,Water,
                 Sidereal,TrainsSky,Cables,RadioWx,Stations,Rail,Parks,
                 Road,RoadCameras,Economies,Odds})result.reset(id);
    return result;
}
bool inMode(Mode mode,Metric id){
    if(mode==AllMode)return true;
    if(extra(id))return mode==groupModes[channel(id).group];
    switch(id){
    case Cpu:case Ram:case Gpu:case Disk:case SystemInfo:case Processes:case Audio:case Idle:case Battery:
        return mode==SystemMode;
    case Temperatures:case Fans:return mode==HardwareMode;
    case Rx:case Tx:case Adapter:return mode==NetworkMode;
    case Aircraft:case Marine:return mode==TrafficMode;
    case Satellites:return mode==SpaceMode;
    case Weather:case Weekly:return mode==EnvironmentMode;
    case Clock:case LocalDate:case Uptime:return mode==TimeMode;
    default:return false;
    }
}
const wchar_t* readingName(Metric id){
    if(id<Count)return names[id];
    if(extra(id))return channel(id).name;
    switch(id){
        case LaunchBar:return L"Rocket launches";
        case MusicBar:return L"Now playing";
        case GraphBar:return L"History graph";
        case MeterBar:return L"Segment meter";
        default:return L"";
    }
}
bool Config::readingOn(Metric id) const{
    switch(id){
        case LaunchBar:return launches;
        case MusicBar:return nowPlaying;
        case GraphBar:return graph;
        case MeterBar:return meter;
        default:return on(id);
    }
}
void Config::setReading(Metric id,bool value){
    if(!value)locks.reset(id);
    switch(id){
        case LaunchBar:launches=value;break;
        case MusicBar:nowPlaying=value;break;
        case GraphBar:graph=value;break;
        case MeterBar:meter=value;break;
        default:
            if(extra(id))enabled.set(id,value);
            else if(value)mask|=bit(id);
            else mask&=~bit(id);
    }
}
bool Config::mapReadingOn(Metric id) const{
    if(!mapOwn)return readingOn(id);
    if(id==LaunchBar)return mapList.launches;
    if(id==MusicBar || id==GraphBar || id==MeterBar)return false;
    return extra(id)?mapList.enabled[id]:(mapList.mask&bit(id))!=0;
}
Config Config::forMap() const{
    Config list=*this;
    if(!mapOwn)return list;
    list.mapOwn=false;
    list.mask=mapList.mask;list.enabled=mapList.enabled;list.launches=mapList.launches;
    list.nowPlaying=list.graph=list.meter=list.publicIp=false; // Never on a map.
    return list;
}
void Config::keepMap(const Config& list){
    if(mapOwn)mapList={list.mask,list.enabled,list.launches};
    else{mask=list.mask;enabled=list.enabled;launches=list.launches;}
    topography=list.topography;waterways=list.waterways;
}
bool Config::wideReading(Metric id) const{
    if(id>EndMetric || compactInstrument(id))return true;
    if(id==Adapter || barGroup(id)==Clock || barGroup(id)==Temperatures)return true;
    // A labelled drive has a free-space line which neither chart can replace.
    return id<=Idle && id!=Disk && (graph || (meter &&
        (id==Cpu || id==Gpu || id==Ram || id==Audio || id==Battery)));
}
bool Config::toggleLock(Metric id,int cells,int bars){
    if(!readingOn(id))return false;
    if(locks[id]){locks.reset(id);return true;}
    ReadingSet taken;
    bool wide=wideReading(id);
    for(int i=0;i<ReadingEnd;i++)if(locks[i] && wideReading(Metric(i))==wide)
        taken.set(barGroup(Metric(i)));
    if(!taken[barGroup(id)] && int(taken.count())>=(wide?bars:cells))return false;
    locks.set(id);return true;
}
void Config::setAllReadings(bool on){
    locks.reset();
    mask=on?(1u<<Count)-1:0;
    enabled.reset();
    if(on)for(const auto& ch:channels)enabled.set(ch.id);
    launches=nowPlaying=graph=meter=publicIp=on;
}
void Config::limitToCategory(){
    if(mode==AllMode)return;
    for(int i=0;i<Count;i++)if(!inMode(mode,Metric(i)))mask&=~bit(Metric(i));
    for(auto& ch:channels)if(!inMode(mode,ch.id))enabled.reset(ch.id);
    if(mode!=SpaceMode)launches=false;
    if(mode!=SystemMode)nowPlaying=graph=meter=false;
    if(mode!=NetworkMode)publicIp=false;
}
void Config::selectMode(Mode next){
    if(next<AllMode || next>=ModeCount)return;
    // An explicit selection resets the switches, even for the current mode.
    // Startup restores the saved active switches without selecting a mode.
    mode=next;
    if(mode==AllMode){
        const Config initial;
        locks.reset();
        mask=initial.mask;enabled=initial.enabled;
        launches=initial.launches;nowPlaying=initial.nowPlaying;
        graph=initial.graph;meter=initial.meter;publicIp=initial.publicIp;
        topography=initial.topography;waterways=initial.waterways;
        return;
    }
    setAllReadings(true);
    limitToCategory();
}
Config Config::active() const{
    // Switches are the actual selection. The category only seeds a new mode.
    Config result=*this;
    if(!on(Satellites))result.satelliteMap=false;
    if(!on(Aircraft))result.aircraftMap=false;
    if(!on(Marine))result.marineMap=false;
    if(!on(Adapter))result.publicIp=false;
    return result;
}
wstring fromBytes(string_view s){
    s=s.substr(0,320);
    wchar_t buffer[321]{};
    int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),int(s.size()),buffer,320);
    wstring v(buffer,n);
    for(auto& ch:v)if(ch<32)ch=' ';
    return v;
}
wstring remaining(Tick t,Tick utc){
    auto n=t>utc?t-utc:0;
    return n>=86400?format(L"%llud %02lluh",n/86400,n/3600%24):
                      format(L"%02llu:%02llu:%02llu",n/3600,n/60%60,n%60);
}
double bearingTo(const Place& p,double lat,double lon){
    double a=p.lat*deg,b=lat*deg,d=(lon-p.lon)*deg;
    return std::fmod(360+std::atan2(std::sin(d)*std::cos(b),std::cos(a)*std::sin(b)-
           std::sin(a)*std::cos(b)*std::cos(d))/deg,360.);
}
// Inverse of the map's azimuthal equidistant projection. A drag moves
// the center in the opposite direction to the pixels under the pointer.
std::pair<double,double> coordinatesAtOffset(const Place& origin,double east,double north){
    const double miles=std::hypot(east,north);
    if(miles<1e-9)return {origin.lat,origin.lon};
    double a=origin.lat*deg,d=miles/3958.76;
    double s=std::sin(d),z=std::cos(d),x=east/miles,y=north/miles;
    double lat=std::asin(std::clamp(std::sin(a)*z+std::cos(a)*s*y,-1.,1.))/deg;
    double lon=std::remainder(origin.lon+std::atan2(x*s,std::cos(a)*z-std::sin(a)*s*y)/deg,360.);
    return {lat,lon};
}
Place offsetPlace(const Place& origin,double east,double north){
    if(std::hypot(east,north)<1e-9)return origin;
    auto [lat,lon]=coordinatesAtOffset(origin,east,north);
    return {format(L"%.3f°%lc  %.3f°%lc",std::abs(lat),lat<0?L'S':L'N',
                   std::abs(lon),lon<0?L'W':L'E'),lat,lon};
}
Place zoomCenter(const Place& anchor,double east,double north){
    if(std::hypot(east,north)<1e-9)return anchor;
    // How far the anchor is from where it should sit, seen from `center`.
    auto miss=[&](const Place& center){
        const double d=distanceMiles(center.lat,center.lon,anchor.lat,anchor.lon),a=bearingTo(center,anchor.lat,anchor.lon)*deg;
        return std::pair{d*std::sin(a)-east,d*std::cos(a)-north};
    };
    // Newton's method from a straight step back. On a globe the way back is
    // not quite the way there turned around, far out most of all.
    Place center=offsetPlace(anchor,-east,-north);
    auto off=miss(center);
    for(int i=0;i<30 && std::hypot(off.first,off.second)>1e-4;++i){
        const double nudge=.5;
        const auto x=miss(offsetPlace(center,nudge,0)),y=miss(offsetPlace(center,0,nudge));
        const double a=(x.first-off.first)/nudge,b=(y.first-off.first)/nudge,
                     c=(x.second-off.second)/nudge,d=(y.second-off.second)/nudge,det=a*d-b*c;
        if(std::abs(det)<1e-9)break;
        const double dx=-(d*off.first-b*off.second)/det,dy=-(a*off.second-c*off.first)/det;
        bool better=false;
        for(double step=1;step>.01 && !better;step*=.5){
            const auto next=offsetPlace(center,dx*step,dy*step);
            const auto left=miss(next);
            if(std::hypot(left.first,left.second)<std::hypot(off.first,off.second)){center=next;off=left;better=true;}
        }
        if(!better)break;
    }
    // Near a pole on the widest views the anchor cannot be held; step
    // straight back rather than jump somewhere unrelated.
    if(std::hypot(off.first,off.second)>.01*std::hypot(east,north))center=offsetPlace(anchor,-east,-north);
    center.lat=std::clamp(center.lat,-85.,85.);
    return center;
}
unsigned MapArea::worldCell(double miles,double bearing)const{
    auto [lat,lon]=coordinatesAtOffset({L"",WorldMap::lat,WorldMap::lon},miles*std::sin(bearing*deg),miles*std::cos(bearing*deg));
    return cell(WorldMap::east(lon),WorldMap::north(lat));
}
void relocateReport(const Place& from,const Place& to,double& miles,double& bearing){
    double angle=bearing*deg;
    auto [lat,lon]=coordinatesAtOffset(from,miles*std::sin(angle),miles*std::cos(angle));
    miles=distanceMiles(to.lat,to.lon,lat,lon);
    bearing=bearingTo(to,lat,lon);
}

// Reuse still-fresh reports at their actual positions until the next poll.
// Gridded imagery is tied to its original center and can't be translated.
static bool relocateLayer(Metric id,Instrument& data,const Place& from,const Place& to){
    if(newsReading(id))return true; // Includes batches containing only retained map pins.
    if(id!=Alerts && data.kind!=Instrument::Map && data.kind!=Instrument::World)return false;
    for(auto* list:{&data.points,&data.mapExtras})for(auto& p:*list){
        relocateReport(from,to,p.miles,p.bearing);
        auto moveOutline=[&](auto& shape){
            using Shape=std::remove_const_t<typename std::decay_t<decltype(shape)>::element_type>;
            auto copy=std::make_shared<Shape>(*shape);
            for(auto& line:copy->outlines)for(auto& v:line){
                double d=std::hypot(v.east,v.north),b=std::atan2(v.east,v.north)/deg;
                relocateReport(from,to,d,b);
                v={float(d*std::sin(b*deg)),float(d*std::cos(b*deg))};
            }
            shape=std::move(copy);
        };
        if(p.restriction)moveOutline(p.restriction);
        if(p.park)moveOutline(p.park);
        if(p.weatherArea)moveOutline(p.weatherArea);
    }
    return true;
}
void Instrument::add(wstring key,wstring value,wstring u){
    if(!value.empty() && fields.size()<4)fields.push_back({std::move(key),std::move(value),std::move(u)});
}
void Instrument::nearby(const Place& p,Contact v,size_t limit,double radius,MapArea capacity){
    if(!limit || !(std::abs(v.lat)<=90 && std::abs(v.lon)<=180) || v.name.empty())return;
    // A closer routine report must not displace a warning from a full map.
    auto first=[](const Contact& a,const Contact& b){
        if(bool(a.cautionUntil)!=bool(b.cautionUntil))return a.cautionUntil!=0;
        return a.miles<b.miles;
    };
    v.miles=distanceMiles(p.lat,p.lon,v.lat,v.lon);
    if(!std::isfinite(v.miles) || v.miles>radius)return;
    // Keep a bounded second tier for the screensaver. Do not alter the
    // normal panel's ordering, warning priority, or selection cycle.
    auto retain=[&](Contact&& candidate){
        const size_t extraLimit=capacity>limit?capacity-limit:limit==10?30:0;
        if(!extraLimit)return;
        if(capacity.height>0 && capacity.limit){
            if(sampleCells.size()!=mapExtras.size()){
                sampleCells.clear();sampleCounts.fill(0);
                for(auto& item:mapExtras){
                    auto cell=capacity.polar(item.miles,item.bearing);
                    sampleCells.push_back(static_cast<unsigned char>(cell));++sampleCounts[cell];
                }
            }
            auto cell=capacity.polar(candidate.miles,candidate.bearing);
            if(mapExtras.size()<extraLimit){
                sampleCells.push_back(static_cast<unsigned char>(cell));++sampleCounts[cell];
                mapExtras.push_back(std::move(candidate));return;
            }
            // Evict offscreen items first, then take a slot from a more
            // crowded cell. Keep active warnings ahead of routine reports.
            unsigned victim=MapArea::outside;
            if(!sampleCounts[victim]){
                if(cell==MapArea::outside)return;
                victim=unsigned(std::max_element(sampleCounts.begin(),sampleCounts.end())-sampleCounts.begin());
                if(sampleCounts[cell]+1>=sampleCounts[victim])victim=cell;
            }
            auto hash=MapArea::shuffle(++sampleSerial);
            if(victim==cell && !candidate.cautionUntil && hash%8)return;
            for(size_t k=0;k<mapExtras.size();++k){
                size_t i=(hash+k)%mapExtras.size();
                if(sampleCells[i]!=victim || (mapExtras[i].cautionUntil && !candidate.cautionUntil))continue;
                if(cell==victim && candidate.utc<mapExtras[i].utc && !candidate.cautionUntil)return;
                --sampleCounts[victim];++sampleCounts[cell];
                sampleCells[i]=static_cast<unsigned char>(cell);mapExtras[i]=std::move(candidate);return;
            }
            return;
        }
        if(mapExtras.size()>=extraLimit && !first(candidate,mapExtras.back()))return;
        auto pos=std::upper_bound(mapExtras.begin(),mapExtras.end(),candidate,first);
        mapExtras.insert(pos,std::move(candidate));
        if(mapExtras.size()>extraLimit)mapExtras.pop_back();
    };
    v.bearing=bearingTo(p,v.lat,v.lon);
    if(points.size()==limit && !first(v,points.back())){retain(std::move(v));return;}
    auto pos=std::upper_bound(points.begin(),points.end(),v,first);
    points.insert(pos,std::move(v));
    if(points.size()>limit){retain(std::move(points.back()));points.pop_back();}
    kind=Map;
}
const wchar_t* Instrument::airCategory() const{
    if(aqi<0)return L"";
    if(aqi<=50)return L"GOOD";
    if(aqi<=100)return L"MODERATE";
    if(aqi<=150)return L"SENSITIVE GROUPS";
    if(aqi<=200)return L"UNHEALTHY";
    if(aqi<=300)return L"VERY UNHEALTHY";
    return L"HAZARDOUS";
}
size_t Instrument::pick(Tick utc,int* firstLine) const{
    if(firstLine)*firstLine=-1;
    const size_t count=links.empty()?highlightCount():links.size();
    if(!count)return 0;
    if(kind!=Map && deadline && utc<=deadline+30)return 0;
    Tick elapsed=utc>=stamp?utc-stamp:0;
    if(!points.empty() && points.front().aprs){
        // One timeline drives the marker, caption, packet text and telemetry.
        auto duration=[](const Contact& p){return p.aprs?p.aprs->duration():Tick(4);};
        Tick cycle=0;
        for(size_t i=0;i<count;++i)cycle+=duration(points[i]);
        elapsed%=cycle;
        for(size_t i=0;i<count;++i){
            const auto& pt=points[i];
            auto seconds=duration(pt);
            if(elapsed<seconds){
                if(firstLine && pt.aprs)*firstLine=pt.aprs->firstLine(elapsed);
                return i;
            }
            elapsed-=seconds;
        }
    }
    if(kind==Table && !points.empty() && !points.front().sources.empty())return size_t(elapsed/18)%count;
    return size_t(elapsed/4)%count;
}
static vector<uint8_t> wavFile(const vector<double>& mix,int rate){
    vector<uint8_t> out(44+mix.size()*2);
    auto put=[&](size_t at,uint32_t v,int bytes){for(int b=0;b<bytes;++b)out[at+b]=uint8_t(v>>(8*b));};
    memcpy(out.data(),"RIFF",4);put(4,uint32_t(out.size()-8),4);memcpy(out.data()+8,"WAVEfmt ",8);
    put(16,16,4);put(20,1,2);put(22,1,2);put(24,uint32_t(rate),4);put(28,uint32_t(rate*2),4);put(32,2,2);put(34,16,2);
    memcpy(out.data()+36,"data",4);put(40,uint32_t(mix.size()*2),4);
    for(size_t i=0;i<mix.size();++i)put(44+i*2,uint16_t(int16_t(std::max(-32767.,std::min(32767.,mix[i])))),2);
    return out;
}
// Every sound the app makes, as whole WAV files in memory.
static const vector<uint8_t>& callTone(int kind){
    // One voice for the whole app: a wire machine's keys, then dry tones.
    struct Tone {double at,hz,loud;};
    static const auto wire=[](int keys,double pace,double lead,std::initializer_list<Tone> tones,double peakAt){
        constexpr int rate=44100;
        constexpr double tau=6.283185307179586,held=.16;
        const double turn=keys?(keys-1)*pace+lead:0;
        double last=turn+keys*.01;
        for(const auto& t:tones)last=std::max(last,turn+t.at+held);
        vector<double> dry(size_t((last+.12)*rate),0);
        auto add=[&](double start,double length,auto&& voice){
            for(int i=0;i<int(length*rate);++i){
                const size_t at=size_t(start*rate)+i;
                if(at>=dry.size())break;
                const double t=double(i)/rate;
                dry[at]+=voice(t)*std::min(1.,t/.002)*std::min(1.,(length-t)/.015);
            }
        };
        uint32_t seed=7;
        for(int k=0;k<keys;++k){
            double before=0;
            add(k*pace,.03,[&](double t){
                seed=seed*1664525u+1013904223u;
                const double n=double(seed>>8)/8388608.-1,edge=n-before;before=n;
                return .5*(edge*std::exp(-420*t)+.5*std::sin(tau*2100*t)*std::exp(-300*t));
            });
        }
        for(const auto& tone:tones)add(turn+tone.at,held,[&](double t){
            const double w=tau*tone.hz*t;
            return tone.loud*(std::sin(w)+.5*std::sin(1.5*w)+.15*std::sin(3*w))/3;
        });
        vector<double> mix=dry;
        for(const auto& [delay,gain]:{std::pair<double,double>{.031,.12},{.061,.07}})
            for(size_t i=size_t(delay*rate);i<mix.size();++i)mix[i]+=gain*dry[i-size_t(delay*rate)];
        double top=0;
        for(double v:mix)top=std::max(top,std::abs(v));
        for(double& v:mix)v*=peakAt/std::max(top,1e-9);
        return wavFile(mix,rate);
    };
    static const auto heads=wire(2,.08,.1,{{0,620,1}},9000);                 // 0 a heads-up
    static const auto tick=wire(2,.07,.1,{{0,465,1}},8000);                  // 1 something on a panel
    static const auto key=wire(1,0,0,{},6000);                               // 2 the focus moved
    static const auto chime=wire(6,.08,.14,{{0,620,1},{.24,620,1}},14700);   // 3, 4 an alert
    static const auto alarm=wire(6,.08,.14,{{0,620,1},{.24,620,1},{.6,620,1},{.84,620,1}},14700); // 5 war
    static const auto dismiss=wire(1,0,.08,{{0,415,.8}},7000);               // 8
    static const auto snooze=wire(2,.08,.1,{{0,620,1},{.2,465,1}},9000);     // 9
    static const auto post=wire(3,.06,.09,{{0,620,.5}},6000);                // 10 a new post
    switch(kind){
    case 0:return heads;
    case 1:return tick;
    case 2:return key;
    case 5:return alarm;
    case 8:return dismiss;
    case 9:return snooze;
    case 10:return post;
    default:return chime;
    }
}
static std::atomic<bool> silent{false};
void muteSounds(bool mute){silent=mute;}
void sound(int kind){
    if(silent)return;
    const auto& tone=callTone(kind);
#ifdef __APPLE__
    mac::play(tone.data(),tone.size());
#else
    // A small sound never cuts off a call.
    const bool small=kind<3 || kind==10;
    PlaySoundW(reinterpret_cast<LPCWSTR>(tone.data()),nullptr,SND_MEMORY|SND_ASYNC|SND_NODEFAULT|(small?SND_NOSTOP:0));
#endif
}
#include "receipts.inc"
void Instruments::show(Model& m,Metric id,Tick tick){
    requested=id;requestedUntil=tick+30000;
    m.layout.reveal(id,tick);
    if(!compactInstrument(id)){m.layout.focus=id;m.layout.focusAt=requestedUntil;}
}
static bool hardware(Metric feed){return feed==Vram||feed==Spectrum||feed==TopApps||feed==Health||feed==Ups||feed==LocalAI||feed==Latency;}
template<class T> static bool ready(std::future<T>& f){
    return f.valid() && f.wait_for(std::chrono::seconds(0))==std::future_status::ready;
}
static Series predictFromDisk(const Place& place,const wstring& path,Tick utc){
    if(path.empty())return {};
    auto file=_wfopen(path.c_str(),L"rb");
    if(!file)return {};
    fseek(file,0,SEEK_END);auto length=ftell(file);rewind(file);
    string bytes;
    if(length>0 && length<=8*1024*1024){
        bytes.resize(length);
        if(fread(bytes.data(),1,length,file)!=size_t(length))bytes.clear();
    }
    fclose(file);
    OrbitCatalog catalog;
    PassData data;
    if(catalog.load(bytes))catalog.passes(place,utc,data);
    return std::move(data.series);
}
// A full-size map draws the other layers dimly as well. Keep their snapshots
// available for density scoring, even before the first report arrives.
bool mapSource(Metric id){
    switch(id){
        case Aircraft:case Marine:case Satellites:case CrewStations:case Orbitals:case Juno:case Planets:case Repeater:
        case Broadcast:case RadioWx:case Aprs:case Towers:case Quakes:case Fires:
        case Wildfires:case Lightning:case Radar:case Volcano:case Ocean:case Radiation:
        case Outages:case Cables:case Water:case Rail:case Road:case Stations:case Alerts:
        case Metar:case Plants:case FlightRestrictions:case Parks:case PollutionMap:
        case Roads:case RoadCameras:case Chokepoints:case AirEmergency:case Disasters:case NaturalEvents:case Economies:case WorldNews:case LocalNews:case ConflictNews:case CyberNews:case GoogleNews:case Odds:
            return true;
        default:return false;
    }
}
static bool alertSource(Metric id){
    switch(id){
        case Disasters:case AirEmergency:
        case LaunchBar:case Quakes:case SpaceWx:case Fires:case Wildfires:
        case Lightning:case Alerts:case AirQuality:case Iss:case FlightRestrictions:
        case Health:case Connectivity:case LocalAI:case Temperatures:case Disk:
            return true;
        default:return false;
    }
}

void Instruments::plan(Model& m,const Config& c,Tick tick,bool hidden,const ReadingSet* wall){
    auto& layout=m.layout;
    bool full=wall && c.fullMap;
    demand.reset();
    for(int i=0;i<ReadingEnd;++i){
        auto id=Metric(i);
        if(id==Count || id==EndMetric || id==Roads || !c.readingOn(id))continue;
        if(alertSource(id) || (id==Aircraft && c.priority && !layout.held && !hidden)){demand.set(i);continue;}
        if(hidden)continue;
        bool visible=wall?wall->test(i):layout.shows(id) ||
            (id==Adapter && m.showNetwork) || (id==m.auxiliary && layout.strips.empty());
        if(visible || (full && mapSource(id)) || requested==id || layout.preview==id ||
           (!full && c.locks[i]))demand.set(i);
    }
    if(hidden)return;
    if(!full && !layout.held && layout.nextBar!=Count && tick+5000>=layout.stripAt && c.readingOn(layout.nextBar))
        demand.set(layout.nextBar);
    if(full || layout.held || layout.preview!=Count)return;
    int capacity=std::max(1,layout.grid.capacity());
    if(capacity==1 && layout.focus!=Count && c.locks[layout.focus])return;
    if(capacity>1 && int(layout.panels.size())>=capacity &&
       std::all_of(layout.panels.begin(),layout.panels.end(),[&](auto& p){return c.locks[p.focus];}))return;
    // Reserve the upcoming slot in the actual layout queue. Cold feeds
    // cannot otherwise enter the rotation because only ready cards draw.
    int filled=capacity==1?int(layout.focus!=Count):int(layout.panels.size());
    int slots=std::clamp(capacity-filled,0,2);
    if(layout.focusAt<=tick+5000)slots=std::max(slots,1);
    if(!slots)return;
    auto eligible=[&](Metric id){
        if(id==Count || mapOnly(id) || !c.on(id) || c.wideReading(id) || layout.shows(id))return false;
        if(extra(id)){
            if(m.instruments.count(id))return true;
            // A pending fetch already owns this slot. Do not discard the
            // candidate just because its next allowed request is in the future.
            for(auto& task:tasks)if(task.work.valid() && task.feed==channel(id).feed)return true;
            return !hardware(channel(id).feed)?due[channel(id).feed]<=now:id==Ups;
        }
        return id==Aircraft || id==Marine || id==Satellites || id==Weather || id==Weekly ||
               (id==SystemInfo?!m.sample.info.rows.empty():!m.sample[id].digits.empty());
    };
    auto& queue=layout.queue;
    while(!queue.empty() && !eligible(queue.back()))queue.pop_back();
    if(queue.empty()){
        for(int i=0;i<EndMetric;i++)if(eligible(Metric(i)))queue.push_back(Metric(i));
        std::shuffle(queue.begin(),queue.end(),layout.rng);
    }
    for(auto it=queue.rbegin();it!=queue.rend() && slots;it++)if(eligible(*it)){
        demand.set(*it);--slots;
    }
}

// Only point queries travel. Raster overlays and point-specific warnings
// stay anchored to the actual viewer. Global feeds already cover the plot.
static double sampleReach(Metric id){
    switch(id){
    case Aprs:return 500;
    case Metar:case Stations:return 220;
    case RoadCameras:return 175;
    case Broadcast:case Towers:return 80;
    case Road:return 90;
    case Water:return 140;
    default:return 0;
    }
}
void mergeMapSamples(Instrument& next,const Instrument& previous,Metric id,const Config& c,Tick utc){
    const auto area=c.extraCapacity();
    Tick lifetime=id==Aprs?900:id==Metar?10800:id==Road?1200:3600;
    vector<Contact> pool;
    std::map<wstring,size_t> index;
    auto include=[&](const Contact& p,Tick checked){
        Tick received=p.checkedAt?p.checkedAt:checked;
        if(received+lifetime<=utc || ((id==Aprs || id==Metar) && p.utc+lifetime<=utc))return;
        wstring key=p.name;
        if(id!=Aprs && id!=Metar && id!=Stations)key+=format(L"/%.5f,%.5f",p.lat,p.lon);
        auto [it,added]=index.emplace(key,pool.size());
        if(!added && pool[it->second].utc>=p.utc)return;
        if(added)pool.emplace_back();
        auto& entry=pool[it->second];entry=p;entry.checkedAt=received;
        if(id==Road && !entry.utc)entry.utc=received;
    };
    for(auto* list:{&next.points,&next.mapExtras})for(auto& p:*list)include(p,utc);
    for(auto* list:{&previous.points,&previous.mapExtras})for(auto& p:*list)include(p,previous.stamp);
    if(pool.size()>maxDensity){
        std::stable_sort(pool.begin(),pool.end(),[](auto& a,auto& b){
            if(a.alertSignal!=b.alertSignal)return a.alertSignal;
            return a.utc>b.utc;
        });
        MapArea::spread(pool,[&](const Contact& p){return area.polar(p.miles,p.bearing);});
        pool.resize(maxDensity);
    }
    std::stable_sort(pool.begin(),pool.end(),[](auto& a,auto& b){return a.miles<b.miles;});
    next.points.clear();next.mapExtras.clear();next.sampleCells.clear();next.sampleCounts.fill(0);
    for(auto& p:pool)(next.points.size()<10?next.points:next.mapExtras).push_back(std::move(p));
}

// Interactive map cadence. Leave slower catalogs and outside-the-map
// readings on their usual schedules. All times here are seconds.
static unsigned mapPoll(Metric id){
    if(newsReading(id) && id!=GoogleNews)return 300;
    switch(id){
    case Quakes:case Aprs:case Lightning:case Rail:case Alerts:return 60;
    case Road:return 120;
    case Metar:case Wildfires:return 300;
    case Radar:return 600;
    default:return channel(id).seconds;
    }
}

// Reconsider feeds affected by a move or a new switch. Track failed
// attempts too, so toggling cannot bypass a provider cooldown.
bool Instruments::network(Metric feed){
    return !hardware(feed) && feed!=Zulu && feed!=EventLog && feed!=Parks && feed!=CrewStations && feed!=AirEmergency &&
           feed!=Moon && feed!=StarChart && feed!=Repeater && feed!=RadioWx && feed!=Plants && feed!=Iss;
}
// The Readings page shows the last good answer, marked as old, while its
// provider cannot be reached. A valid empty answer still clears a panel.
bool Instruments::keepLate(const Config& c,Metric id,Tick utc) const{
    Metric feed=channel(id).feed;
    if(!c.keepOld || !network(feed) || !received[id] || utc>=received[id]+86400)return false;
    return failedRequests[feed] || due[feed]<=utc || std::any_of(tasks.begin(),tasks.end(),[&](const Task& t){
        return t.feed==feed && t.work.valid();});
}
void Instruments::markLate(Model& m,const Config& c,Tick utc){
    m.late.clear();
    if(!c.keepOld)return;
    for(const auto& spec:channels){
        auto it=m.instruments.find(spec.id);
        if(!c.on(spec.id) || it==m.instruments.end() || it->second.offline || !network(spec.feed))continue;
        Tick since=received[spec.id];
        if(!since || !failedRequests[spec.feed] || utc<since+std::max<Tick>(600,spec.seconds*2))continue;
        bool busy=std::any_of(tasks.begin(),tasks.end(),[&](const Task& t){return t.feed==spec.feed && t.work.valid();});
        m.late[spec.id]={since,busy || manualChecks[spec.feed]};
    }
}
void Instruments::retry(Metric id){
    if(!extra(id))return;
    due[channel(id).feed]=0;manualChecks.set(channel(id).feed);
}
void Instruments::park(const Series& views){
    if(!place.valid())return;
    auto& p=parked[wasBrowsing];
    p.place=place;p.filter=filters;p.range=shownRange;p.views=views;
    p.due=due;p.expires=expires;p.received=received;p.coverage=newsCoverage;p.notices=notices;
}
void Instruments::unpark(Series& views,const Config& c,Tick utc){
    auto p=std::move(parked[c.browsingMap]);
    parked[c.browsingMap]={};
    if(!p.place.valid() || p.place.lat!=place.lat || p.place.lon!=place.lon || p.filter!=filters ||
       (c.browsingMap && std::abs(p.range-c.windowRadius)>.5))return;
    for(auto& [id,v]:p.views){
        if(v.offline || v.empty() || utc>=p.expires[id])continue;
        auto now=views.find(id);
        if(now!=views.end() && (areaNews(id)?!now->second.points.empty():!now->second.empty()))continue;
        const auto feed=channel(id).feed;
        due[feed]=p.due[feed];
        expires[id]=p.expires[id];received[id]=p.received[id];notices[id]=std::move(p.notices[id]);
        if(areaNews(id))newsCoverage[id]=p.coverage[id];
        views[id]=std::move(v);
    }
}
void Instruments::refreshMapFeeds(const Config& c,Tick utc,bool moved){
    ReadingSet enabled;
    if(moved || !c.browsingMap)waitingForArea.reset();
    if(c.browsingMap)for(const auto& spec:channels){
        if(spec.id==Roads || !mapSource(spec.id) || !c.on(spec.id))continue;
        Metric feed=spec.feed;
        if(enabled[feed])continue;
        enabled.set(feed);
        const bool switched=wasBrowsing && !mapFeeds[feed];
        const bool wider=(sweeps.count(feed) && !sweeps.at(feed).matches(c)) ||
                         (feed==Lightning && c.lightningRange()>lightningCoverage) ||
                         (areaNews(feed) && localNewsMiles(c)!=newsCoverage[feed]);
        bool busy=std::any_of(tasks.begin(),tasks.end(),[&](auto& t){
            return t.work.valid() && t.feed==feed;
        });
        // A click takes priority over periodic work, even when both slots
        // are occupied. A running request for this area already counts.
        if(switched && !busy)manualChecks.set(feed);
        if(!lastRequest[feed] || (!moved && !wider && mapFeeds[feed]))continue;
        // A pan only needs to reproject global feeds, never refetch them.
        if(feed==WorldNews || feed==CyberNews || feed==ConflictNews || feed==Disasters ||
           feed==NaturalEvents || feed==Chokepoints || feed==Economies || feed==AirEmergency){
            manualChecks.reset(feed);continue;
        }
        bool newArea=wider || requestCenters[feed]!=std::make_pair(c.place.lat,c.place.lon);
        if(newArea)waitingForArea.set(feed);
        Tick age=std::min<Tick>(mapPoll(feed),60);
        switch(feed){
        case Parks:case Plants:case RadioWx:case Repeater:age=0;break; // Bundled catalogs.
        case LocalNews:case GoogleNews:case RoadCameras:case Aprs:case Rail:case Road:
        case Towers:case Broadcast:case Water:case Wildfires:case Lightning:
            // Allow a few quick moves, then refill one area request every
            // 15 seconds. A pan while busy supersedes the queued position.
            age=newArea || switched?2:15;break;
        case Alerts:age=30;break;
        case Fires:case Cables:case PollutionMap:age=900;break;
        default:break;
        }
        Tick earliest=lastRequest[feed]+age;
        if(age && areaBudget[feed]>30)earliest=std::max(earliest,areaBudget[feed]-30);
        if(failedRequests[feed] && !newArea)earliest=std::max(earliest,due[feed]);
        if(newArea || manualChecks[feed] || utc>=earliest)
            due[feed]=due[feed]?std::min(due[feed],earliest):earliest;
    }
    manualChecks&=enabled;
    waitingForArea&=enabled;
    mapFeeds=enabled;
    wasBrowsing=c.browsingMap;
}

ReadingSet Instruments::waitingOnMap(const Config& c)const{
    ReadingSet waiting;
    for(auto& spec:channels){
        auto feed=spec.feed;
        if(feed==Roads || feed==CrewStations || feed==AirEmergency || !mapSource(spec.id) || !c.on(spec.id))continue;
        // Ordinary time between successful polls is idle, not a pending load.
        if(manualChecks[feed] || waitingForArea[feed] || failedRequests[feed] || !lastRequest[feed] || now>=due[feed])
            waiting.set(spec.id);
    }
    return waiting;
}

void Instruments::update(Model& m,const Config& c,Settings& s,Tick tick,const wstring& path,
                         bool hidden,const ReadingSet* wall){
    const auto utc=utcSeconds();
    auto& views=m.instruments;
    bool changed=false;
    if(!now)note(L"HUD",L"ONLINE",utc);
    now=utc;
    collectReceipts();
    if(useUtc!=c.useUtc){
        useUtc=c.useUtc;clockAt=0;
        for(auto& [id,v]:views)if(!v.offline && v.stamp)
            notices[id]=c.timeLabel(v.stamp==1?utc:v.stamp)+L"  "+channel(id).source;
    }
    // Keep previous pins in memory, but never show a different city's
    // shortlist after changing location or leaving the interactive map.
    auto resetLocalNews=[&](Metric id){
        if(auto it=views.find(id);it!=views.end()){
            Instrument prior;prior.kind=Instrument::Table;prior.caption=channel(id).source;
            retainMapStories(prior,it->second,utc);
            prior.headline=L"Updating…";it->second=std::move(prior);
        }
        due[id]=0;notices[id].clear();
    };
    const bool switched=c.browsingMap!=wasBrowsing;
    if(switched)park(views);
    const bool moved=place.valid() && (place.lat!=c.place.lat || place.lon!=c.place.lon);
    const unsigned filter=c.radioModes+32*c.radioBands+unsigned(c.fahrenheit)*512;
    if(c.place.lat!=place.lat || c.place.lon!=place.lon || !place.valid()){
        // Keep the provider deadlines while exploring. Only local catalogs
        // can be reread immediately. A deliberate Settings edit starts fresh.
        const bool pan=c.browsingMap && (c.mapPanned || panned) && place.valid() && filters==filter;
        auto before=place;
        ++revision;place=c.place;filters=filter;
        m.layers={};
        if(!pan)nextClouds=nextBoundaries=0;
        for(auto& spec:channels)if(spec.id!=Dsn && spec.id!=Juno){
            auto id=spec.id;
            if(newsReading(id) && !areaNews(id))continue;
            if(areaNews(id) && !pan){resetLocalNews(id);continue;}
            if(pan){
                if(id==Repeater || id==RadioWx || id==Plants || id==Parks)due[spec.feed]=0;
                auto old=views.find(id);
                if(old!=views.end() && !relocateLayer(id,old->second,before,place))views.erase(old);
                if(due[spec.feed]>utc && notices[id].empty())notices[id]=c.tr(L"Updating…");
                continue;
            }
            views.erase(id);due[id]=expires[id]=0;notices[id].clear();
        }
        clockAt=0;
        note(L"LOCATION",place.name,utc);
    }else if(filters!=filter){
        ++revision;
        for(auto id:{Repeater,Ocean,Snow,Metar,Stations}){
            if(id!=Repeater && (filters^filter)<512)continue;
            views.erase(id);due[channel(id).feed]=0;
        }
        filters=filter;
    }
    if(c.browsingMap!=wasBrowsing){
        // A widget must never inherit a remote sector as its local feed.
        sweeps.clear();
        for(auto& spec:channels)if(sampleReach(spec.id) || spec.id==Repeater ||
            spec.id==RadioWx || spec.id==Plants || spec.id==FlightRestrictions){
            views.erase(spec.id);expires[spec.id]=0;
            due[spec.feed]=lastRequest[spec.feed]?std::min(due[spec.feed],lastRequest[spec.feed]+15):0;
        }
        // A widget cannot borrow a wider viewport's local results.
        for(auto id:{LocalNews,GoogleNews})if(localNewsMiles(c)!=newsCoverage[id])resetLocalNews(id);
        if(!c.browsingMap)views.erase(RoadCameras);
        unpark(views,c,utc);
    }
    shownRange=c.windowRadius;
    // A change to the news feeds in Settings shows at once.
    wstring feedNow;
    for(const auto& f:c.feeds)if(f.on)feedNow+=f.name+L"|"+f.url+format(L"|%d|%.3f,%.3f\n",f.topic,f.area.lat,f.area.lon);
    if(feedNow!=feedList){
        if(!feedList.empty())for(auto id:{LocalNews,WorldNews,CyberNews,ConflictNews}){
            views.erase(id);due[id]=0;notices[id]=c.tr(L"Updating…");
        }
        feedList=feedNow;
    }
    panned=c.mapPanned;
    refreshMapFeeds(c,utc,moved);
    if(tick>=requestedUntil || !c.on(requested))requested=Count;
    for(auto& spec:channels)if(c.on(spec.id) && notices[spec.id].empty() && !views.count(spec.id) &&
            !(c.browsingMap && lastRequest[spec.feed] && mapSource(spec.id)))
        due[spec.feed]=0;
    auto publish=[&](Series result,Metric feed){
        // A mode change may hide a feed while it is downloading. Cache the
        // completed snapshot for its next turn without firing hidden alerts.
        for(auto& spec:channels)if(spec.feed==feed && (c.on(spec.id) || feed!=Zulu)){
            Metric id=spec.id;
            auto found=result.find(id);
            if(found!=result.end() && found->second.offline){
                notices[id]=c.tr(found->second.headline);
                if(newsReading(id) && views.count(id) && utc<expires[id])continue;
                if(c.keepOld && network(feed) && received[id] && utc<received[id]+86400 && views.count(id))continue;
                if(!c.browsingMap || !mapSource(id) || !views.count(id) || utc>=expires[id])views.erase(id);
                continue;
            }
            if(id==Alerts && found!=result.end() && found->second.unlocatedAlerts){
                // Moving the point query can omit an active zone advisory.
                // Keep its last known anchor only while NWS confirms the ID.
                auto& v=found->second;
                auto ids=std::move(v.unlocatedAlerts);
                if(auto prev=views.find(Alerts);prev!=views.end()){
                    for(auto* list:{&prev->second.points,&prev->second.mapExtras})for(auto& p:*list){
                        if(v.mapExtras.size()>=maxDensity || p.utc<=utc || p.incidentId.empty() ||
                           !std::binary_search(ids->begin(),ids->end(),p.incidentId))continue;
                        auto& copy=v.mapExtras.emplace_back(p);
                        for(auto& f:copy.extraFields)if(f.title==L"Map marker")f.value=L"Previously checked point";
                    }
                }
            }
            bool sampled=c.browsingMap && sampleReach(id)>0 && localNewsMiles(c)>sampleReach(id);
            if(found==result.end() || found->second.empty()){
                if(sampled && views.count(id) && !views[id].offline && utc<expires[id])continue;
                notices[id]=c.tr(id==Iss?L"No visible pass":id==TrainsSky?L"No group pass":L"No reports");
                // No pass to show can last for days. The panel says so
                // instead of leaving a hole in the Dashboard.
                if(id==Iss && !c.browsingMap){
                    auto& card=views[id];card={};
                    card.offline=true;card.headline=notices[id];card.caption=spec.source;card.legend=L"\u2014";
                    continue;
                }
                if(!views.count(id) || views[id].offline || id==Alerts || id==Lightning || id==Wildfires || id==Dsn || id==FlightRestrictions || id==Aprs || id==Parks || id==RoadCameras || id==AirEmergency)views.erase(id);
                continue;
            }
            auto& v=found->second;
            if(!v.stamp)v.stamp=utc;
            if(sampled && views.count(id) && !views[id].offline)
                mergeMapSamples(v,views[id],id,c,utc);
            if(c.on(id) && !v.event.empty() && v.event!=seen[id]){
                seen[id]=v.event;note(spec.name,v.event,utc);
                if(c.priority && v.alertUntil>=utc && tick>=priorityAt && !m.layout.held && !extra(requested)){
                    m.layout.focus=id;m.layout.focusAt=tick+22000;priorityAt=tick+60000;
                    if(c.tones)sound(1);
                }
            }else if(v.event.empty())seen[id].clear();
            if(newsReading(id)){
                auto previous=views.find(id);
                if(previous!=views.end())retainMapStories(v,previous->second,utc);
            }
            if(id==Dsn){
                auto previous=views.find(id);
                if(previous!=views.end())appendDsnHistory(v,previous->second);
            }
            if(id==Juno && v.jovian){
                if(v.jovian->orbit.empty()){
                    due[Juno]=utc+3600;
                    if(views.count(Juno) && views.at(Juno).jovian && views.at(Juno).jovian->tracked)continue;
                }
                if(v.jovian->perijoves.empty() && views.count(id) && views.at(id).jovian)
                    v.jovian->perijoves=views.at(id).jovian->perijoves;
            }
            expires[id]=newsReading(id)?utc+storyLifetime:
                ((id==Dsn || id==PollutionMap)?v.stamp:utc)+std::max<unsigned>(8,spec.seconds*2);
            notices[id]=c.timeLabel(v.stamp==1?utc:v.stamp)+L"  "+spec.source;
            received[id]=utc;
            views[id]=std::move(v);
        }
    };
    for(auto& task:tasks)if(ready(task.work)){
        Series result;
        try{result=task.work.get();}catch(...){}
        // An answer for the map's wide area must not replace the local list.
        if(areaNews(task.feed) && !c.browsingMap && (newsCoverage[task.feed]!=50 || task.browsing)){due[task.feed]=0;continue;}
        if(task.browsing!=c.browsingMap && (sampleReach(task.feed) || task.feed==Repeater ||
           task.feed==RadioWx || task.feed==Plants || task.feed==FlightRestrictions)){
            due[task.feed]=0;continue;
        }
        if(task.feed==RoadCameras && !c.browsingMap){due[RoadCameras]=0;continue;}
        if(task.revision==revision || task.feed==Dsn || task.feed==Juno){
            if(!areaNews(task.feed) || newsCoverage[task.feed]==localNewsMiles(c))waitingForArea.reset(task.feed);
            auto item=result.find(task.feed);
            failedRequests.set(task.feed,item!=result.end() && item->second.offline);
            // Try a failed source again soon, then less often. The normal
            // interval of a slow feed could leave a gap of hours.
            if(!failedRequests[task.feed])failures[task.feed]=0;
            else if(c.keepOld){
                due[task.feed]=std::min(due[task.feed],utc+std::min<Tick>(900,Tick(60)<<std::min<int>(4,failures[task.feed])));
                if(failures[task.feed]<250)++failures[task.feed];
            }
            publish(std::move(result),task.feed);
        }else if(c.browsingMap && task.origin.valid() &&
                 (task.origin.lat!=place.lat || task.origin.lon!=place.lon)){
            // An earlier request may finish after the drag.
            for(auto it=result.begin();it!=result.end();){
                if(!relocateLayer(it->first,it->second,task.origin,place))it=result.erase(it);
                else ++it;
            }
            if(!result.empty())publish(std::move(result),task.feed);
        }else due[task.feed]=0;
    }
    if(c.on(AirEmergency)){
        const auto& grid=m.air;
        const auto& air=grid.feed;
        Series result;
        if(air.ok && grid.stamp+120>utc && grid.matches(c.place)){
            for(auto& f:air.mapPlanes.empty()?air.planes:air.mapPlanes){
                if(!f.emergencyCode() || f.age>90 || f.age+utc>grid.stamp+120 ||
                   (c.governmentAircraftOnly && !f.government))continue;
                Contact p;p.name=f.call;p.subtitle=f.description(c,false);p.miles=f.miles;p.bearing=f.bearing;
                p.utc=grid.stamp-f.age;p.cautionUntil=p.utc+120;
                p.fields.push_back({L"SQUAWK",f.squawk,L""});
                if(f.altitudeFt)p.fields.push_back({L"ALTITUDE",std::to_wstring(*f.altitudeFt),L"FT"});
                auto& v=result[AirEmergency];v.kind=Instrument::Map;v.stamp=grid.stamp;
                v.event=f.call+L" / "+f.squawk;v.alertUntil=p.cautionUntil;v.range=std::max(v.range,f.miles*1.1);
                v.points.push_back(std::move(p));
            }
        }
        publish(std::move(result),AirEmergency);
    }else views.erase(AirEmergency);
    // Parks are local. Do not queue them behind slow network requests.
    if(c.on(Parks) && c.place.valid() && (utc>=due[Parks] || parkLanguage!=c.language ||
        nearParkRange!=c.windowRadius || parkWindow!=c.browsingMap)){
        nearParkRange=c.windowRadius;parkLanguage=c.language;parkWindow=c.browsingMap;
        due[Parks]=utc+channel(Parks).seconds;
        lastRequest[Parks]=utc;requestCenters[Parks]={place.lat,place.lon};
        waitingForArea.reset(Parks);manualChecks.reset(Parks);
        publish(getViews(Parks,c,utc),Parks);
    }
    plan(m,c,tick,hidden,wall);
    if(c.on(Juno) && demand[Juno]){
        auto& v=views[Juno];
        if(!v.jovian || v.stamp>utc || utc>=v.stamp+60 || v.jovian->lat!=c.place.lat || v.jovian->lon!=c.place.lon)
            projectJuno(v,c.place,utc);
        if(v.jovian && !v.jovian->tracked)notices[Juno]=c.tr(L"Moons only");
    }
    if(ready(pcTask)){
        Series results;
        try{results=pcTask.get();}catch(...){}
        for(auto& spec:channels)if(hardware(spec.feed) && c.on(spec.id)){
            auto it=results.find(spec.id);
            if(it==results.end())continue;
            if(it->second.empty()){
                notices[spec.id]=c.tr(L"No sensor");
                views.erase(spec.id);
                continue;
            }
            Series hit;hit.emplace(spec.id,std::move(it->second));
            // Update each sensor independently, including those sharing a sampler.
            auto& v=hit.at(spec.id);
            v.stamp=utc;
            if(v.event.empty() && spec.id==LocalAI)seen[spec.id].clear();
            if(!v.event.empty() && seen[spec.id]!=v.event){
                note(spec.name,v.event,utc);seen[spec.id]=v.event;
                if(c.priority && v.alertUntil>utc && !m.layout.held && !extra(requested)){
                    m.layout.focus=spec.id;m.layout.focusAt=tick+15000;
                }
            }
            expires[spec.id]=utc+std::max(12u,spec.seconds*2);
            notices[spec.id]=c.timeLabel(utc)+L"  "+spec.source;
            views[spec.id]=std::move(v);
        }
    }
    if(utc!=clockAt){
        clockAt=utc;
        Series time;
        if(std::any_of(std::begin(channels),std::end(channels),[&](auto& ch){return ch.feed==Zulu && c.on(ch.id);})){
            clocks(time,c,utc);
            publish(std::move(time),Zulu);
        }
        bool any=false;
        for(auto& spec:channels)if(hardware(spec.feed) && c.on(spec.id))any=true;
        if(any && !pcTask.valid()){
            const bool fft=m.layout.shows(Spectrum)||requested==Spectrum||
                (m.layout.panels.empty()?m.auxiliary==Spectrum && !m.strip.visible()&&!m.showSong&&!m.showCooling&&!m.showNetwork:
                 std::any_of(m.layout.strips.begin(),m.layout.strips.end(),[](auto& p){return p.auxiliary==Spectrum;}));
            auto selected=fft?Spectrum:m.layout.focus;
            pcTask=std::async(std::launch::async,[this,c,utc,selected,wanted=demand]{
                return reader.read(c,utc,selected,&wanted);
            });
        }
    }
    // Both station readings share the downloaded catalog and selected
    // module. Orbitals adds a globe, not another network fetch.
    Instrument station;
    for(auto id:{CrewStations,Orbitals}){
        if(!c.on(id) || (views.count(id) && views.at(id).stamp==utc))continue;
        if(!station.station)station=followStation(m.satellites.sky,utc);
        if(station.station){
            views[id]=station;
            expires[id]=utc+2;
            notices[id]=c.timeLabel(utc)+L"  "+channel(id).source;
        }else{
            views.erase(id);
            notices[id]=c.tr(!m.satellites.sky.computed && !m.satellites.nextAt?
                             L"Updating orbits…":L"Orbits unavailable");
        }
    }
    if(!m.session || logChanged)m.session=std::make_shared<const SessionLog>(events);
    if(c.on(EventLog)){
        auto& log=views[EventLog];
        if(logChanged || !log.session){
            log.kind=Instrument::Table;
            log.session=m.session;
            log.stamp=events.entries.front().utc;
        }
    }
    logChanged=false;
    for(auto it=views.begin();it!=views.end();){
        auto id=it->first;auto& v=it->second;
        // Modes only change visibility. Retain fresh samples across mode changes
        // to avoid polling a provider again when switching back.
        // Bridge the short interval between expiry and a replacement.
        // Hard age limits and valid empty responses still take precedence.
        bool refreshing=c.browsingMap && mapSource(id) && c.on(id) && expires[id] &&
            utc>=expires[id] && utc<expires[id]+30 && std::any_of(tasks.begin(),tasks.end(),
                [&](const auto& task){return task.feed==channel(id).feed && task.work.valid();});
        if((v.offline && id!=requested && id!=Iss && !c.locks[id]) || (expires[id] && utc>=expires[id] && !v.offline && !refreshing && !keepLate(c,id,utc))){
            it=views.erase(it);continue;
        }
        if(v.alertUntil && utc>v.alertUntil)v.warning=false;
        if(id==FlightRestrictions && !v.offline && v.deadline && utc>=v.deadline){
            updateRestrictions(v,utc);
            if(v.points.empty()){notices[id]=c.tr(L"No reports");it=views.erase(it);continue;}
        }
        if(newsReading(id) && !v.offline){
            for(auto* list:{&v.points,&v.mapExtras})
                list->erase(std::remove_if(list->begin(),list->end(),
                    [&](const auto& p){return p.utc+storyLifetime<=utc;}),list->end());
            if(v.points.empty())v.headline=L"No recent reports";
        }
        if(id==Alerts || id==Lightning || id==Aprs){
            auto expired=[&](const auto& pt){
                return (id==Alerts?pt.utc:pt.utc+(id==Aprs?900:1800))<=utc;
            };
            for(auto* list:{&v.points,&v.mapExtras})
                list->erase(std::remove_if(list->begin(),list->end(),expired),list->end());
            if(id==Alerts && !c.browsingMap)v.mapExtras.clear();
            if(v.points.empty() && v.mapExtras.empty() && !v.offline){it=views.erase(it);continue;}
        }
        if(v.deadline && utc>=v.deadline && (id==Iss||id==TrainsSky||id==HamPass||id==Asteroids||id==Meteors||id==Tides||id==Reentry)){
            while(!v.points.empty() && v.points.front().utc<=utc)v.points.erase(v.points.begin());
            v.deadline=v.points.empty()?0:v.points.front().utc;
            if(!v.deadline){if(id==Iss||id==TrainsSky||id==HamPass)due[Iss]=0;it=views.erase(it);continue;}
        }
        ++it;
    }
    markLate(m,c,utc);
    if(auto it=views.find(Iss);c.on(Iss) && it!=views.end()){
        auto t=it->second.deadline;
        if(t>utc && t-utc<=300 && seen[Iss]!=std::to_wstring(t)){
            seen[Iss]=std::to_wstring(t);note(L"ISS",L"",utc,t);
            if(c.priority && !m.layout.held && !extra(requested) && tick>=priorityAt){
                m.layout.focus=Iss;m.layout.focusAt=tick+20000;priorityAt=tick+60000;
                if(c.tones)sound(1);
            }
        }
    }
    if(ready(layerTask)){
        try{
            auto result=layerTask.get();
            if(layerRevision==revision)m.layers=std::move(result);
        }catch(...){}
    }
    // The screen saver borrows the second network slot. A desktop radar
    // card alone never requests the regional cloud grid or incident polygons.
    if(wall && c.fullMap && !hidden && !layerTask.valid() && !tasks[1].work.valid() && c.place.valid()){
        bool clouds=c.on(Radar) && !c.alertsOnly && utc>=nextClouds;
        vector<wstring> ids;
        auto fires=views.find(Wildfires);
        if(c.on(Wildfires) && utc>=nextBoundaries && fires!=views.end() && !fires->second.offline){
            for(auto* list:{&fires->second.points,&fires->second.mapExtras})
                for(auto& pt:*list)if(!pt.incidentId.empty())ids.push_back(pt.incidentId);
        }
        if(clouds || !ids.empty()){
            if(clouds)nextClouds=utc+3600;
            if(!ids.empty())nextBoundaries=utc+1800;
            loadingLayers.reset();
            loadingLayers.set(Radar,clouds);
            loadingLayers.set(Wildfires,!ids.empty());
            layerRevision=revision;
            layerTask=std::async(std::launch::async,[data=m.layers,p=c.place,utc,clouds,ids=std::move(ids)]{
                return fetchLayers(data,p,utc,clouds,ids);
            });
        }
    }
    // Draw what was here last time while the first requests are on their way.
    if(!restored && !c.browsingMap && c.place.valid()){
        restored=true;
        vector<Metric> wanted;
        for(auto& spec:channels)
            if(c.on(spec.id) && network(spec.feed) && spec.feed==spec.id && spec.id!=Alerts && spec.id!=Lightning &&
               spec.id!=AirEmergency && spec.id!=RoadCameras)wanted.push_back(spec.id);
        kept=std::async(std::launch::async,[wanted=std::move(wanted),c,utc]{
            dropOldFeeds();
            Series out;
            for(auto id:wanted){
                keptAt=0;
                try{
                    auto found=getViews(id,c,utc,lastFeed);
                    if(keptAt)for(auto& [key,view]:found)if(!view.offline && !view.empty()){
                        view.stamp=keptAt;out[key]=std::move(view);
                    }
                }catch(...){}
            }
            return out;
        });
    }
    if(ready(kept)){
        Series found;
        try{found=kept.get();}catch(...){}
        for(auto& [id,view]:found){
            // A fresh answer may already be here.
            if(c.browsingMap || !c.on(id) || received[id] || (views.count(id) && !views.at(id).offline))continue;
            received[id]=view.stamp;expires[id]=utc+120;
            notices[id]=c.timeLabel(view.stamp)+L"  "+channel(id).source;
            views[id]=std::move(view);
        }
    }
    // Two bounded workers, and spares for first requests. Always serve a manual selection before a background refresh.
    for(auto& task:tasks)if(!task.work.valid()){
        if(&task==&tasks[1] && layerTask.valid())continue;
        const bool spare=&task>&tasks[1];
        Metric target=Count;int best=-1;
        for(auto& spec:channels){
            Metric feed=spec.feed;
            if(!c.on(spec.id) || hardware(feed)||feed==Zulu||feed==EventLog||feed==Parks||feed==CrewStations||feed==AirEmergency||
               feed==Roads||(feed==RoadCameras && !c.browsingMap)||utc<due[feed])continue;
            if(feed==Iss && !m.satellites.sky.computed)continue;
            // Shared sources are requested once if any enabled consumer needs
            // them. Local calculations and bundled data incur no network calls.
            if(!demand[spec.id] && feed!=Moon && feed!=StarChart && feed!=Repeater &&
               feed!=RadioWx && feed!=Plants && feed!=Iss)continue;
            if((spare && due[feed]) ||
               std::any_of(tasks.begin(),tasks.end(),[&](const Task& t){return t.work.valid() && t.feed==feed;}))continue;
            bool firstLocal=c.browsingMap && areaNews(feed) && (!lastRequest[feed] || waitingForArea[feed]);
            int rank=manualChecks[feed]?13:spec.id==requested?12:firstLocal?11:waitingForArea[feed]?10:alertSource(spec.id)?9:
                     m.layout.shows(spec.id)?8:demand[spec.id]?7:feed==Moon?6:!due[feed]?4:1;
            if(rank>best){best=rank;target=feed;}
        }
        if(!extra(target))break;
        auto usesJpl=[](Metric id){return id==Voyager || id==Asteroids || id==Juno;};
        if(usesJpl(target)){
            // JPL permits one query at a time per client.
            bool busy=false;
            for(auto& other:tasks)if(other.work.valid() && usesJpl(other.feed))busy=true;
            if(busy)break;
        }
        auto interval=c.browsingMap?mapPoll(target):channel(target).seconds;
        manualChecks.reset(target);
        if(target==Lightning)lightningCoverage=c.lightningRange();
        unsigned sweep=0;
        if(areaNews(target)){
            int span=localNewsMiles(c);
            if(newsCoverage[target]!=span || requestCenters[target]!=std::make_pair(place.lat,place.lon))
                newsSweeps[target]=0;
            newsCoverage[target]=span;
            if(c.browsingMap && (span>300 || target==GoogleNews)){
                sweep=newsSweeps[target]++;
                interval=span<=300?150:target==LocalNews?60:90;
            }
        }
        if(c.browsingMap && sampleReach(target) && localNewsMiles(c)>sampleReach(target))
            interval=std::min(interval,target==Metar?120u:300u);
        if(c.browsingMap)areaBudget[target]=std::max(utc,areaBudget[target])+15;
        lastRequest[target]=utc;
        requestCenters[target]={place.lat,place.lon};
        due[target]=utc+interval;
        for(auto& ch:channels)if(ch.feed==target && c.on(ch.id))notices[ch.id]=c.tr(L"Updating…");
        task.feed=target;task.revision=revision;task.origin=c.place;task.browsing=c.browsingMap;
        auto request=c;
        if(c.browsingMap && (target==Repeater || target==RadioWx || target==Plants))
            sweeps[target].next(c,target,12450); // Remember the local catalog footprint for zoom changes.
        if(c.browsingMap && sampleReach(target)>0){
            bool privateRadio=target==Aprs &&
#ifdef __APPLE__
                (std::filesystem::exists(mac::path(telemetryPath()+L"aprs-call.txt")) ||
                 std::filesystem::exists(mac::path(telemetryPath()+L"aprs.csv")));
#else
                (GetFileAttributesW((telemetryPath()+L"aprs-call.txt").c_str())!=INVALID_FILE_ATTRIBUTES ||
                 GetFileAttributesW((telemetryPath()+L"aprs.csv").c_str())!=INVALID_FILE_ATTRIBUTES);
#endif
            if(!privateRadio)request.place=sweeps[target].next(c,target,sampleReach(target));
        }
        request.newsSweep=sweep;
        if(target==GoogleNews && c.browsingMap){
            std::set<wstring> current;
            for(auto& [id,v]:views)if(newsReading(id) && c.on(id)){
                for(auto* list:{&v.points,&v.mapExtras})for(auto& story:*list){
                    if(!story.hasPin || story.utc+c.reportAge()<utc)continue;
                    double d=distanceMiles(place.lat,place.lon,story.lat,story.lon);
                    double b=bearingTo(place,story.lat,story.lon)*deg;
                    if(std::abs(d*std::sin(b))<=c.windowRadius*c.windowAspect &&
                       std::abs(d*std::cos(b))<=c.windowRadius)current.insert(story.name);
                }
            }
            request.sparseNews=current.size()<newsGoal;
        }
        task.work=std::async(std::launch::async,[target,home=c.place,c=std::move(request),utc,path]{
            // Warnings and live positions are never shown from an old copy.
            struct Keeping {
                Keeping(bool on){keepDownloads=on;}
                ~Keeping(){keepDownloads=false;}
            } keeping(target!=Alerts && target!=Lightning && target!=AirEmergency);
            if(target==Iss)return predictFromDisk(c.place,path,utc);
            if(target==StarChart)return Series{{StarChart,starChart(c.place,utc)}};
            if(target==Moon){Series out;ephemeris(out,c.place,utc);return out;}
            if(target==Repeater||target==RadioWx)return stationViews(target,c,utc);
            auto result=getViews(target,c,utc);
            if(c.place.lat!=home.lat || c.place.lon!=home.lon)
                for(auto& [id,view]:result)relocateLayer(id,view,c.place,home);
            return result;
        });
    }
    for(const auto& spec:channels){
        auto id=spec.id;
        // Latency is a network probe on a rotating strip. Reserve
        // its slot before the first measurement so it can be prefetched.
        if(mapOnly(id))continue;
        if((id!=requested && !c.locks[id] && id!=Latency) || !c.on(id) ||
           (views.count(id) && !views.at(id).offline))continue;
        auto& card=views[id];
        card.offline=true;card.headline=notices[id].empty()?c.tr(L"Updating…"):notices[id];
        card.caption=channel(id).source;card.legend=L"—";
    }
    s.updateReports(notices,changed);
}
void Instruments::transitions(Model& m,const Config& c,Tick tick){
    auto utc=m.viewUtc;
    bool hot=false;
    for(auto& t:m.sample.cooling.temps)hot|=t.highTemp();
    if(hot && !heat){note(L"THERMAL",L"HIGH",utc);if(c.tones)sound(1);}
    heat=hot;
    if(m.strip.urgent && launch!=m.strip.key){launch=m.strip.key;note(L"LAUNCH",m.strip.provider,utc);if(c.tones)sound(1);}
    bool playing=m.sample.song.available();
    if(playing && !music){note(L"AUDIO",L"PLAYING",utc);soundAt=tick+9000;}
    music=playing;
    if(c.priority && !m.layout.held){
        if(!m.strip.urgent && m.layout.panels.empty() && (hot || (playing && tick<soundAt))){
            m.strip={};m.showNetwork=m.showTime=false;m.showCooling=hot;m.showSong=!hot;
        }
        if(c.on(Aircraft) && !m.air.status(tick) && !m.air.feed.planes.empty()){
            auto& list=m.air.feed.planes;
            auto nearest=std::min_element(list.begin(),list.end(),[](auto& a,auto& b){return a.miles<b.miles;});
            auto& first=*nearest;
            if(first.miles<=1.0 && first.call!=flight){
                flight=first.call;note(L"OVERHEAD",first.call,utc);
                if(tick>=priorityAt && !extra(requested)){
                    priorityAt=tick+90000;m.showAircraft(tick);
                    if(list.front().priority==AirPriority::Routine)m.air.index=size_t(nearest-list.begin());
                    m.arrange(c,tick);
                }
            }
        }
    }
    if(last!=m.layout.focus && last!=Count && c.tones)sound(2);
    last=m.layout.focus;
}
} // namespace hud
