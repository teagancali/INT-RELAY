#include <fstream>
#include <filesystem>
#include "map-search.hpp"
#ifndef __APPLE__
#include <shlobj.h>
#include <shellapi.h>
#include <winhttp.h>
#endif
#include <mutex>
#include <picojson.h>

namespace hud {
using std::string;
using Json=picojson::value;
// These addresses arrive as data from external services. Never pass a
// custom protocol, credentials, a port or a file path to the Windows shell.
bool reportUrl(const wstring& url){
    if(url.rfind(L"https://",0)!=0 || url.size()>2048)return false;
    for(auto ch:url)if(ch<=32 || ch==127 || ch==L'\\' || ch==L'"' || iswspace(ch))return false;
    auto host=url.substr(8,url.find_first_of(L"/?#",8)-8);
    auto dot=host.rfind(L'.');
    if(!dot || dot==wstring::npos || dot+2>=host.size() || host.size()>253 || host.find(L"..")!=wstring::npos)return false;
    CharLowerBuffW(host.data(),DWORD(host.size()));
    if(host.compare(dot,wstring::npos,L".local")==0 || host.compare(dot,wstring::npos,L".localhost")==0)return false;
    for(size_t i=0;i<host.size();++i){
        auto ch=host[i];
        if(ch>=L'a' && ch<=L'z')continue;
        if(i>dot || (!(ch>=L'0' && ch<=L'9') && ch!=L'.' && ch!=L'-'))return false;
    }
    return true;
}
void openReport(HWND owner,const wstring& url){
    if(reportUrl(url))ShellExecuteW(owner,L"open",url.c_str(),nullptr,nullptr,SW_SHOWNORMAL);
}
// Keep persisted IDs independent of category order, including the old themed presets.
static constexpr int modeIds[]{0,1,15,11,6,7,2,4,14,16,17};
static_assert(std::size(modeIds)==ModeCount);
// The original window stored expansion bits by category index. Keep
// those file positions stable even when categories are merged or reordered.
static constexpr int sidebarBits[]{0,1,2,3,4,5,6,7,10,11,12};
static_assert(std::size(sidebarBits)==ModeCount);
static Mode savedMode(int id){
    switch(id){
    case 3:case 13:return AllMode;      // Retired Local and Global. Keep saved switches.
    case 5:case 8:return TrafficMode;   // Marine, Aviation
    case 9:return EnvironmentMode;      // Weather
    case 10:return SpaceMode;           // Astronomy
    case 12:return HardwareMode;        // Power
    }
    for(int i=0;i<ModeCount;i++)if(modeIds[i]==id)return Mode(i);
    return AllMode;
}
static string utf8(const wstring& s){
    int n=WideCharToMultiByte(CP_UTF8,0,s.data(),int(s.size()),nullptr,0,nullptr,nullptr);
    string buf(n,'\0');
    if(n)WideCharToMultiByte(CP_UTF8,0,s.data(),int(s.size()),buf.data(),n,nullptr,nullptr);
    return buf;
}
static wstring wide(const string& s){
    int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),int(s.size()),nullptr,0);
    wstring buf(n,0);
    if(n)MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),int(s.size()),buf.data(),n);
    return buf;
}
static double num(const Json& obj,const char* key,double fallback){
    const auto& v=obj.get(key);
    return v.is<double>() && std::isfinite(v.get<double>()) ? v.get<double>():fallback;
}
static wstring str(const Json& obj,const char* key){
    const auto& v=obj.get(key);
    return v.is<string>()?wide(v.get<string>()).substr(0,120):wstring();
}
#include "skins.inc"

// Addresses and lists of them can be longer than a label.
static wstring longText(const Json& obj,const char* key){
    const auto& v=obj.get(key);
    return v.is<string>()?wide(v.get<string>()).substr(0,8192):wstring();
}
static Place location(const Json& obj){
    return {str(obj,"name"), num(obj,"latitude",999),num(obj,"longitude",999),str(obj,"region")};
}
// The watch board, drawn areas and notes. Anything out of range is left out.
static const picojson::array& rows(const Json& obj,const char* key){
    static const picojson::array none;
    return obj.get(key).is<picojson::array>()?obj.get(key).get<picojson::array>():none;
}
static bool onEarth(double lat,double lon){return std::abs(lat)<=90 && std::abs(lon)<=180;}
static WatchSpot loadSpot(const Json& obj){
    WatchSpot s;
    if(!obj.is<picojson::object>())return s;
    s.name=str(obj,"name");s.lat=num(obj,"lat",0);s.lon=num(obj,"lon",0);
    s.box=obj.get("box").is<bool>() && obj.get("box").get<bool>();
    s.south=num(obj,"south",0);s.west=num(obj,"west",0);s.north=num(obj,"north",0);s.east=num(obj,"east",0);
    if(!onEarth(s.lat,s.lon) || !onEarth(s.south,s.west) || !onEarth(s.north,s.east))return {};
    return s;
}
static Json saveSpot(const WatchSpot& s){
    picojson::object o;
    o["name"]=Json(utf8(s.name));o["lat"]=Json(s.lat);o["lon"]=Json(s.lon);o["box"]=Json(s.box);
    o["south"]=Json(s.south);o["west"]=Json(s.west);o["north"]=Json(s.north);o["east"]=Json(s.east);
    return Json(o);
}
static void loadWatch(const Json& obj,Config& c){
    auto whole=[](const Json& o,const char* key,int fallback,int low,int high){
        return int(std::clamp(num(o,key,fallback),double(low),double(high)));
    };
    const auto& w=obj.get("watch");
    if(w.is<picojson::object>()){
        c.watchSetup=whole(w,"setup",0,0,3);
        c.watchSpot=loadSpot(w.get("spot"));
        c.watchMiles=whole(w,"miles",300,25,3000);
        c.watchMilitaryAt=whole(w,"militaryAt",5,1,500);
        c.watchAction=whole(w,"action",0,0,WatchActions-1);
        c.watchSwitches=unsigned(whole(w,"switches",0,0,(1<<int(WatchWhat::Count))-1));
        c.watchRules.clear();
        for(const auto& r:rows(w,"rules")){
            if(!r.is<picojson::object>() || c.watchRules.size()>=8)continue;
            WatchRule rule;
            rule.what=whole(r,"what",1,0,int(WatchWhat::Count)-1);rule.miles=whole(r,"miles",300,25,3000);
            rule.atLeast=whole(r,"atLeast",5,1,500);rule.action=whole(r,"action",0,0,WatchActions-1);
            rule.word=str(r,"word").substr(0,30);rule.spot=loadSpot(r.get("spot"));
            c.watchRules.push_back(std::move(rule));
        }
        c.watchBoxes.clear();
        for(const auto& r:rows(w,"places")){
            if(!r.is<picojson::object>() || c.watchBoxes.size()>=4)continue;
            WatchBox box;box.spot=loadSpot(r.get("spot"));
            box.samples=whole(r,"samples",0,0,100000);
            box.mean=std::clamp(num(r,"mean",0),0.,100000.);box.spread=std::max(0.,num(r,"spread",0));
            box.since=Tick(std::max(0.,num(r,"since",0)));box.sampled=Tick(std::max(0.,num(r,"sampled",0)));
            if(!box.spot.name.empty())c.watchBoxes.push_back(std::move(box));
        }
    }
    c.drawings.clear();c.notes.clear();
    for(const auto& r:rows(obj,"drawings")){
        if(!r.is<picojson::object>() || c.drawings.size()>=20)continue;
        DrawnArea shape;shape.name=str(r,"name").substr(0,40);
        for(const auto& p:rows(r,"points")){
            if(!p.is<picojson::array>() || shape.points.size()>=60)break;
            const auto& xy=p.get<picojson::array>();
            if(xy.size()<2 || !xy[0].is<double>() || !xy[1].is<double>() || !onEarth(xy[0].get<double>(),xy[1].get<double>()))break;
            shape.points.push_back({float(xy[0].get<double>()),float(xy[1].get<double>())});
        }
        if(shape.points.size()>=3)c.drawings.push_back(std::move(shape));
    }
    for(const auto& r:rows(obj,"notes")){
        if(!r.is<picojson::object>() || c.notes.size()>=60)continue;
        MapNote note{float(num(r,"lat",999)),float(num(r,"lon",999)),str(r,"text").substr(0,80)};
        if(onEarth(note.lat,note.lon) && !note.text.empty())c.notes.push_back(std::move(note));
    }
}
static void saveWatch(picojson::object& obj,const Config& c){
    picojson::object w;
    w["setup"]=Json(double(c.watchSetup));w["spot"]=saveSpot(c.watchSpot);w["miles"]=Json(double(c.watchMiles));
    w["militaryAt"]=Json(double(c.watchMilitaryAt));w["action"]=Json(double(c.watchAction));
    w["switches"]=Json(double(c.watchSwitches));
    picojson::array rules,places,drawings,notes;
    for(const auto& rule:c.watchRules){
        picojson::object r;
        r["what"]=Json(double(rule.what));r["miles"]=Json(double(rule.miles));r["atLeast"]=Json(double(rule.atLeast));
        r["action"]=Json(double(rule.action));r["word"]=Json(utf8(rule.word));r["spot"]=saveSpot(rule.spot);
        rules.push_back(Json(r));
    }
    for(const auto& box:c.watchBoxes){
        picojson::object r;
        r["spot"]=saveSpot(box.spot);r["samples"]=Json(double(box.samples));r["mean"]=Json(box.mean);
        r["spread"]=Json(box.spread);r["since"]=Json(double(box.since));r["sampled"]=Json(double(box.sampled));
        places.push_back(Json(r));
    }
    for(const auto& shape:c.drawings){
        picojson::object r;picojson::array points;
        for(const auto& [lat,lon]:shape.points)points.push_back(Json(picojson::array{Json(double(lat)),Json(double(lon))}));
        r["name"]=Json(utf8(shape.name));r["points"]=Json(points);drawings.push_back(Json(r));
    }
    for(const auto& note:c.notes){
        picojson::object r;
        r["lat"]=Json(double(note.lat));r["lon"]=Json(double(note.lon));r["text"]=Json(utf8(note.text));
        notes.push_back(Json(r));
    }
    w["rules"]=Json(rules);w["places"]=Json(places);
    obj["watch"]=Json(w);obj["drawings"]=Json(drawings);obj["notes"]=Json(notes);
}
#ifndef __APPLE__
wstring settingsPath(bool fallback){
    if(fallback) {
        wchar_t folder[MAX_PATH]{};
        if(FAILED(SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA,nullptr,0,folder)))return {};
        return wstring(folder)+L"\\norad-custom.json";
    }
    wchar_t exe[32768]{};
    GetModuleFileNameW(nullptr,exe,32768);
    const wstring path(exe);
    return path.substr(0,path.find_last_of(L"\\/")+1)+L"norad-at-home.json";
}
// Copy only app data from the same directory. Never overwrite a new profile
// or touch the old files, so older portable copies remain usable.
wstring restorePreferences(const wstring& portable,const wstring& local,Config& c){
    auto legacy=[](const wstring& file){
        return file.substr(0,file.find_last_of(L"\\/")+1)+L"EvangelionHUD";
    };
    auto plain=[](const wstring& file){
        DWORD a=GetFileAttributesW(file.c_str());
        return a!=INVALID_FILE_ATTRIBUTES && !(a&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT));
    };
    if(!local.empty()){
        auto prefix=local.substr(0,local.find_last_of(L'.'));
        for(auto suffix:{L".weather.json",L".satellites.csv",L".satellites.csv.retry",L".energy.json"}){
            auto dest=prefix+suffix,old=legacy(local)+suffix;
            if(!plain(dest) && plain(old))CopyFileW(old.c_str(),dest.c_str(),TRUE);
        }
    }
    for(auto file:{portable,local})if(!file.empty() && loadConfig(file,c))return file;
    for(auto file:{portable,local})if(!file.empty()){
        auto old=legacy(file)+L".json";
        if(!plain(old) || !loadConfig(old,c))continue;
        if(CopyFileW(old.c_str(),file.c_str(),TRUE))return file;
        if(file!=local && !local.empty() && CopyFileW(old.c_str(),local.c_str(),TRUE))return local;
        return file;
    }
    c.color=c.skinPrimary();c.firstRun=true;c.splitMap();
    return portable;
}
// A reader may briefly hold the previous settings file open after a save.
// Retry only sharing conflicts and keep the last good file on disk.
static bool retryFileAccess(DWORD error,unsigned attempt){
    if(attempt>=4 || (error!=ERROR_SHARING_VIOLATION && error!=ERROR_LOCK_VIOLATION &&
                       error!=ERROR_ACCESS_DENIED))return false;
    Sleep(5u<<attempt);
    return true;
}
#endif
static bool loadObject(const wstring& path,Json& obj){
    FILE* f=_wfopen(path.c_str(),L"rb");
#ifndef __APPLE__
    for(unsigned i=0;!f && retryFileAccess(GetLastError(),i);++i)
        f=_wfopen(path.c_str(),L"rb");
#endif
    if(!f)return false;
    // Allow settings saved by v1.5.0 with ten fully populated mode selections.
    string bytes(65536,'\0');
    size_t n=fread(bytes.data(),1,bytes.size(),f);
    fclose(f);
    if(!n||n==bytes.size())return false;
    bytes.resize(n);
    return picojson::parse(obj,bytes).empty() && obj.is<picojson::object>();
}
static bool saveObject(const wstring& path,const picojson::object& obj){
    if(path.empty())return false;
    auto encoded=Json(obj).serialize(true);
#ifdef __APPLE__
    return mac::writeFile(path,encoded);
#else
    auto tmp=path+format(L".%lu.tmp",GetCurrentProcessId());
    HANDLE f=CreateFileW(tmp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(f==INVALID_HANDLE_VALUE)return false;
    DWORD written=0;
    bool ok=WriteFile(f,encoded.data(),DWORD(encoded.size()),&written,nullptr)&&written==encoded.size();
    CloseHandle(f);
    for(unsigned i=0;ok;++i){
        if(MoveFileExW(tmp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING))return true;
        if(!retryFileAccess(GetLastError(),i))break;
    }
    DeleteFileW(tmp.c_str());return false;
#endif
}

void EnergyMeter::load(const wstring& file){
    path=file;
    Json data;
    if(!loadObject(path,data))return;
    auto stamp=num(data,"date",0);
    if(!(stamp>=20000101 && stamp<=99991231))return;
    date=unsigned(stamp);
    for(unsigned i=1;i<wh.size();++i){
        auto& row=data.get(std::to_string(i));
        if(!row.is<picojson::object>())continue;
        double day=num(row,"day",0),month=num(row,"month",0);
        if(day>=0 && month>=day && month<=1e8){wh[i].day=day;wh[i].month=month;}
    }
}
void EnergyMeter::save(){
    if(path.empty() || !dirty)return;
    picojson::object data;
    data["date"]=Json(double(date));
    for(unsigned i=1;i<wh.size();++i){
        picojson::object totals;
        totals["day"]=Json(wh[i].day);totals["month"]=Json(wh[i].month);
        data[std::to_string(i)]=Json(totals);
    }
    if(saveObject(path,data))dirty=false;
}

static void loadDisplay(const Json& obj,DisplayOptions& c,int initialScale){
    auto integer=[&](const char* key,int def,int lo,int hi){
        auto val=num(obj,key,def);
        return val>=lo&&val<=hi?int(val):def;
    };
    auto flag=[&](const char* key,bool& v){if(obj.get(key).is<bool>())v=obj.get(key).get<bool>();};
    c.skin=Skin::Default;
    auto key=str(obj,"skin");
    if(!key.empty()){
        const auto& list=skins();
        if(auto old=legacySkin(key))key=list[old].key;
        for(size_t i=0;i<list.size();++i)if(list[i].key==key){c.skin=i;break;}
    }
    // Earlier settings used orange as a sentinel. Keep literal orange available
    // as a user override and follow edits to the skin when no override is set.
    c.color=integer("primaryBGR",c.skinPrimary(),0,0xffffff);
    bool useSkinPrimary=c.color==orange;
    flag("useSkinPrimary",useSkinPrimary);
    if(useSkinPrimary)c.color=c.skinPrimary();
    c.brightness=integer("brightness",100,20,100);
    c.scale=integer("scale",initialScale,75,200);
    if(std::find(std::begin(scales),std::end(scales),c.scale)==std::end(scales))c.scale=initialScale;
    auto interval=num(obj,"switchSeconds",defaultSwitchSeconds);
    auto match=std::find(std::begin(switchIntervals),std::end(switchIntervals),interval);
    c.switchSeconds=match==std::end(switchIntervals)?defaultSwitchSeconds:*match;
    c.monitor=str(obj,"monitor");
    flag("shuffle",c.shuffle);flag("animate",c.animate);
    flag("dashboard",c.dashboard);flag("clocks",c.clocks);
    c.layout=str(obj,"layout");
    c.fullMap=obj.get("fullMap").is<bool>() && obj.get("fullMap").get<bool>();
    c.mapHighlights=integer("mapHighlights",int(mapHighlightLimit),1,int(mapFeedLimit));
}

vector<NewsFeed> NewsFeed::defaults(){
    // The first start adds one local feed for the chosen city.
    return {
        {L"BBC",L"https://feeds.bbci.co.uk/news/world/rss.xml",World},
        {L"Al Jazeera",L"https://www.aljazeera.com/xml/rss/all.xml",World},
        {L"Guardian",L"https://www.theguardian.com/world/rss",World},
        {L"NY Times",L"https://rss.nytimes.com/services/xml/rss/nyt/World.xml",World},
        {L"France 24",L"https://www.france24.com/en/rss",World},
        {L"Sky News",L"https://feeds.skynews.com/feeds/rss/world.xml",World},
        {L"NPR World",L"https://feeds.npr.org/1004/rss.xml",World},
        {L"CBS World",L"https://www.cbsnews.com/latest/rss/world",World},
        {L"BBC Middle East",L"https://feeds.bbci.co.uk/news/world/middle_east/rss.xml",Conflict},
        {L"Guardian Middle East",L"https://www.theguardian.com/world/middleeast/rss",Conflict},
        {L"Guardian Ukraine",L"https://www.theguardian.com/world/ukraine/rss",Conflict},
        {L"Kyiv Independent",L"https://kyivindependent.com/news-archive/rss/",Conflict},
        {L"Defense News",L"https://www.defensenews.com/arc/outboundfeeds/rss/",Conflict},
        {L"Military Times",L"https://www.militarytimes.com/arc/outboundfeeds/rss/",Conflict},
        {L"BleepingComputer",L"https://www.bleepingcomputer.com/feed/",Cyber},
        {L"The Hacker News",L"https://feeds.feedburner.com/TheHackersNews",Cyber},
        {L"The Record",L"https://therecord.media/feed",Cyber},
        {L"SecurityWeek",L"https://www.securityweek.com/feed/",Cyber},
        {L"CyberScoop",L"https://cyberscoop.com/feed/",Cyber}
    };
}
bool loadConfig(const wstring& path, Config& c){
    Json obj;
    if(!loadObject(path,obj))return false;
    auto integer=[&](const char* key,int def,int lo,int hi){
        auto val=num(obj,key,def);
        return val>=lo&&val<=hi?int(val):def;
    };
    auto flag=[&](const char* key,bool& v){if(obj.get(key).is<bool>())v=obj.get(key).get<bool>();};
    loadDisplay(obj,c,defaultScale);
    if(obj.get("screenSaver").is<picojson::object>()){
        loadDisplay(obj.get("screenSaver"),c.screenSaver,defaultSaverScale);
    }else{
        // Import the previous monitor, brightness and timing without coupling
        // a first-time screen saver selection to the desktop skin.
        c.screenSaver=c;
        c.screenSaver.dashboard=true;c.screenSaver.layout.clear();
        c.screenSaver.scale=defaultSaverScale;
        if(c.skin!=Skin::Quasar){
            c.screenSaver.skin=Skin::Quasar;
            c.screenSaver.color=c.screenSaver.skinPrimary();
        }
    }
    c.language=languageFromCode(str(obj,"language"));
    c.mask=integer("readings",c.mask,0,(1<<Count)-1);
    // Upgrade the former default selection without expanding a custom selection.
    auto savedCount=num(obj,"readingCount",0);
    constexpr unsigned legacyDefaults=(bit(SystemInfo)-1) & ~bit(Battery);
    if(savedCount<=SystemInfo && c.mask==legacyDefaults)c.mask|=bit(SystemInfo);
    if(savedCount<=Weekly && c.on(Weather))c.mask|=bit(Weekly);
    if(savedCount<=Aircraft)c.mask|=bit(Aircraft);
    if(savedCount<=Satellites && c.on(Aircraft))c.mask|=bit(Satellites);
    if(savedCount<=LocalDate && (c.on(Clock)||c.on(Uptime)))c.mask|=bit(LocalDate);
    if(savedCount<=Temperatures && (c.on(Cpu)||c.on(Gpu)||c.on(Disk)))c.mask|=bit(Temperatures)|bit(Fans);
    if(savedCount<=Adapter && (c.on(Rx)||c.on(Tx)))c.mask|=bit(Adapter);
    if(savedCount<=Marine && c.on(Aircraft))c.mask|=bit(Marine);
    flag("publicIp",c.publicIp);
    c.corner=integer("corner",0,0,3);
    c.margin=integer("margin",20,0,120);
    c.columns=integer("columns",1,1,maxGrid);
    c.rows=integer("rows",1,1,maxGrid);
    c.windowed=true;c.windowMaximized=false;
    flag("windowed",c.windowed);flag("widgetOff",c.widgetOff);if(c.widgetOff)c.windowed=true;flag("windowMaximized",c.windowMaximized);
    c.windowDensity=integer("windowDensity",defaultDensity,10,maxDensity);
    c.panelDensity=integer("panelDensity",0,0,maxDensity);if(c.panelDensity<10)c.panelDensity=0;
    int minutes=integer("windowMinutes",defaultReportMinutes,5,maxReportMinutes);
    if(std::find(std::begin(reportMinutes),std::end(reportMinutes),minutes)!=std::end(reportMinutes))
        c.windowMinutes=minutes;
    c.windowDisplay=str(obj,"windowDisplay");
    c.windowLeft=integer("windowLeft",0,-32768,32768);
    c.windowTop=integer("windowTop",0,-32768,32768);
    flag("oddsWidget",c.oddsWidget);flag("oddsOnTop",c.oddsOnTop);
    c.oddsX=integer("oddsX",-32768,-32768,32768);c.oddsY=integer("oddsY",-32768,-32768,32768);
    c.oddsW=integer("oddsW",0,0,8000);c.oddsH=integer("oddsH",0,0,8000);
    c.widgetX=integer("widgetX",-32768,-32768,32768);c.widgetY=integer("widgetY",-32768,-32768,32768);
    c.widgetScale=integer("widgetScale",0,0,300);flag("widgetLocked",c.widgetLocked);
    c.wireSeen=Tick(std::max(0.,num(obj,"wireSeen",0)));
    auto groups=unsigned(integer("windowGroups",0,0,0x1fff));
    c.windowGroups=0;
    for(int i=0;i<ModeCount;++i)if(groups&(1u<<sidebarBits[i]))c.windowGroups|=1u<<i;
    if(groups&(1u<<8))c.windowGroups|=(1u<<NetworkMode)|(1u<<InfrastructureMode); // Global maps
    if(groups&(1u<<9))c.windowGroups|=(1u<<TrafficMode)|(1u<<EnvironmentMode); // Local maps
    c.windowWidth=integer("windowWidth",1400,810,16384);
    c.railWidth=integer("railWidth",Config::defaultRail,190,420);
    c.infoWidth=integer("infoWidth",Config::defaultInfo,180,560);
    c.infoHeight=integer("infoHeight",0,0,16384);
    c.logWidth=integer("logWidth",Config::defaultLog,220,760);
    c.logRows=integer("logRows",0,0,36);
    c.toolX=integer("toolX",0,0,1000);c.toolY=integer("toolY",0,0,1000);
    flag("mapInfo",c.mapInfo);flag("worldStrip",c.worldStrip);
    c.windowHeight=integer("windowHeight",866,520,16384);
    flag("nowPlaying",c.nowPlaying);
    flag("launches",c.launches);flag("spaceXOnly",c.spaceXOnly);flag("hideEmptyLaunches",c.hideEmptyLaunches);
    auto radius=num(obj,"launchRadius",500);
    c.launchRadius=std::find(std::begin(launchRadii),std::end(launchRadii),radius)!=std::end(launchRadii)?int(radius):500;
    flag("graph",c.graph);flag("meter",c.meter);flag("fahrenheit",c.fahrenheit);
    flag("hideStarlink",c.hideStarlink);
    flag("hideNorad",c.hideNorad);
    flag("aircraftMap",c.aircraftMap);
    flag("governmentAircraftOnly",c.governmentAircraftOnly);
    flag("satelliteMap",c.satelliteMap);
    flag("marineMap",c.marineMap);
    flag("hideStationary",c.hideStationary);
    flag("alertsOnly",c.alertsOnly);
    flag("openReadings",c.openReadings);flag("panelsLocked",c.panelsLocked);
    flag("blackMap",c.blackMap);flag("tidyMap",c.tidyMap);flag("mapLog",c.mapLog);flag("openNews",c.openNews);flag("militaryMap",c.militaryMap);flag("jammingMap",c.jammingMap);flag("globeDrawn",c.globeDrawn);flag("aiEnabled",c.aiEnabled);flag("aiNews",c.aiNews);flag("storyIndex",c.storyIndex);
    c.wireOff=longText(obj,"wireOff");
    c.alertKinds=unsigned(std::clamp(num(obj,"alertKinds",double(c.alertKinds)),0.,511.));
    flag("mute",c.mute);flag("alertSound",c.alertSound);flag("alertQuiet",c.alertQuiet);flag("osint",c.osint);flag("situation",c.situation);flag("postSound",c.postSound);
    c.alertSnooze=Tick(std::max(0.,num(obj,"alertSnooze",0)));
    c.alertWords=str(obj,"alertWords").substr(0,120);
    flag("houseOn",c.houseOn);
    c.sources.clear();
    for(const auto& item:rows(obj,"sources")){
        if(!item.is<picojson::object>() || c.sources.size()>=maxSources+std::size(suggestedSources))continue;
        const auto address=sourceAddress(str(item,"address"));
        const bool on=!item.get("on").is<bool>() || item.get("on").get<bool>();
        if(!address.empty())c.sources.push_back({address,on});
    }
    // The one list an earlier copy could hold.
    if(const auto old=sourceAddress(str(obj,"xList"));!old.empty() && c.sources.empty())addSource(c,old);
    flag("satelliteImage",c.satelliteImage);
    loadWatch(obj,c);
    flag("nightMode",c.nightMode);flag("nightAuto",c.nightAuto);flag("nightRed",c.nightRed);
    flag("checkUpdates",c.checkUpdates);c.updateAsked=str(obj,"updateAsked");
    c.panelLayout=str(obj,"panelLayout");
    c.country=str(obj,"country");
    if(obj.get("trendPlaces").is<picojson::array>()){
        c.trendPlaces.clear();
        for(const auto& item:obj.get("trendPlaces").get<picojson::array>())
            if(item.is<std::string>() && c.trendPlaces.size()<8)c.trendPlaces.push_back(fromBytes(item.get<std::string>()));
    }
    if(obj.get("countries").is<picojson::array>()){
        c.countries.clear();
        for(const auto& item:obj.get("countries").get<picojson::array>())
            if(item.is<std::string>() && c.countries.size()<20)c.countries.push_back(fromBytes(item.get<std::string>()));
    }
    if(obj.get("places").is<picojson::array>()){
        c.places.clear();
        for(const auto& item:obj.get("places").get<picojson::array>()){
            if(!item.is<picojson::object>() || c.places.size()>=12)continue;
            SavedPlace p{location(item),std::clamp(num(item,"miles",60),1.,20000.)};
            if(p.place.valid())c.places.push_back(p);
        }
    }
    if(obj.get("newsFeeds").is<picojson::array>()){
        c.feeds.clear();
        for(const auto& item:obj.get("newsFeeds").get<picojson::array>()){
            if(!item.is<picojson::object>() || c.feeds.size()>=40)continue;
            NewsFeed f;f.name=str(item,"title");f.url=longText(item,"url");
            f.topic=std::clamp(int(num(item,"topic",0)),0,NewsFeed::TopicCount-1);
            if(item.get("on").is<bool>())f.on=item.get("on").get<bool>();
            f.area=location(item);
            f.home=std::clamp(int(num(item,"home",0)),0,int(NewsFeed::Wide));
            // Earlier versions saved the home base's feed without a mark.
            if(!item.contains("home") && f.topic==NewsFeed::Local && f.name==f.area.name.substr(0,40)+L" news" &&
               f.url.rfind(L"https://news.google.com/rss/search?q=%22",0)==0)f.home=NewsFeed::Guess;
            if(!f.name.empty() && reportUrl(f.url))c.feeds.push_back(f);
        }
        // Once: named world and conflict outlets take over from the index.
        if(num(obj,"newsSet",1)<2){
            for(const auto& f:NewsFeed::defaults())
                if((f.topic==NewsFeed::World || f.topic==NewsFeed::Conflict) && c.feeds.size()<40 &&
                   std::none_of(c.feeds.begin(),c.feeds.end(),[&](const NewsFeed& o){return o.url==f.url;}))c.feeds.push_back(f);
        }
    }
    flag("topography",c.topography);flag("waterways",c.waterways);
    flag("eventPriority",c.priority);flag("instrumentTones",c.tones);
    flag("useUtc",c.useUtc);flag("clock24",c.clock24);
    const int modeId=integer("operationMode",0,0,17);
    c.mode=savedMode(modeId);
    c.radioModes=integer("radioModes",15,1,15);
    c.radioBands=integer("radioBands",7,1,7);
    if(obj.get("instruments").is<picojson::object>()){
        const auto& flags=obj.get("instruments");
        if(c.mode!=AllMode || modeId==3 || modeId==13 || !c.mask)
            for(int i=PcPower;i<=SolarPotential;++i)c.enabled.reset(i);
        // Fold cruise-only configurations into the existing Marine traffic switch.
        if(flags.get("Cruise ships").is<bool>() && flags.get("Cruise ships").get<bool>())c.setReading(Marine,true);
        // Older profiles may predate these feeds. The new Default preset should
        // only opt users in on first run or when they explicitly select it.
        for(auto id:{Quakes,Road,Lightning,Rail,Outages,Parks,Chokepoints,AirEmergency,
                     Disasters,NaturalEvents,WorldNews,LocalNews,ConflictNews,CyberNews,Odds})c.enabled.reset(id);
        // Older Traffic and Default presets gain the maps. Saved per-reading
        // flags below still take precedence over these initial values.
        bool traffic=c.mode==TrafficMode && (c.mask&(bit(Aircraft)|bit(Marine)));
        if(!traffic && !(c.mode==AllMode && c.mask)){
            c.enabled.reset(FlightRestrictions);
        }
        // Preserve older custom selections outside the two relevant presets.
        if((c.mode!=AllMode && c.mode!=SpaceMode) || (!c.mask && !c.launches && !c.meter && !c.graph && !c.nowPlaying)){
            c.enabled.reset(CrewStations);c.enabled.reset(StarChart);
        }
        // Respect a previous Clear all when upgrading from an earlier version.
        if(!c.mask && !c.graph && !c.meter && !c.launches && !c.nowPlaying){
            c.enabled.reset(Dsn);c.enabled.reset(Juno);c.enabled.reset(Wildfires);
        }
        for(auto& spec:channels){
            const auto& v=spec.id==Zulu && !flags.get("24-hour clock").is<bool>()?
                flags.get("UTC clock"):spec.id==Rail && !flags.get("Trains").is<bool>()?
                flags.get("Passenger trains"):flags.get(utf8(spec.name));
            if(v.is<bool>())c.enabled[spec.id]=v.get<bool>();
        }
        // Existing local-news users gain the personal RSS reader once.
        // A saved switch, Clear all and unrelated presets stay intact.
        if(!flags.get("Google News").is<bool>())
            c.enabled.set(GoogleNews,(c.mode==AllMode || c.mode==NewsMode) && c.on(LocalNews));
        // The former Highway traffic switch controlled both markers and roads.
        if(!flags.get("Highway incidents").is<bool>() && flags.get("Highway traffic").is<bool>())
            c.enabled.set(Road,flags.get("Highway traffic").get<bool>());
        if(!flags.get("Roads").is<bool>())c.enabled.set(Roads,c.on(Road));
        if(!flags.get("Traffic cams").is<bool>() && flags.get("Road cameras").is<bool>())
            c.enabled.set(RoadCameras,flags.get("Road cameras").get<bool>());
        // Older configurations gain Orbitals only if they followed the
        // stations already. The two choices are independent after that.
        if(!flags.get("Orbitals").is<bool>())c.enabled.set(Orbitals,c.on(CrewStations));
        // Keep custom modes and Clear all intact when an older file lacks the map.
        if(!flags.get("Air pollution map").is<bool>())
            c.enabled.set(PollutionMap,(c.mode==AllMode || c.mode==EnvironmentMode) &&
                          c.enabled[AirQuality] && (c.mask || c.mode==EnvironmentMode));
        // Move existing presets with their categories, but keep custom switches.
        if(!flags.get("PC power").is<bool>() &&
           (c.mode==NetworkMode || modeId==13 || c.mode==HardwareMode)){
            Config old;old.selectMode(c.mode);
            // Recognize the exact pre-Energy presets, including the former
            // Global group. A customized selection stays untouched.
            if(modeId==13){
                old.setAllReadings(false);
                for(auto id:{TotalQuakes,TotalPlanes,TotalSats,Cables,Water})old.setReading(id,true);
            }
            if(c.mode==NetworkMode)old.setReading(Cables,false);
            old.enabled.set(Outages,modeId==13);
            for(auto id:{PowerGrid,Renewables})old.enabled.set(id,modeId==13);
            for(auto id:{CpuWatts,GpuWatts,BatteryLife,Ups})old.enabled.set(id,c.mode==HardwareMode);
            if(c.mask==old.mask && c.enabled==old.enabled && !c.launches && !c.graph && !c.meter && !c.nowPlaying){
                if(modeId==13){
                    for(auto id:{Outages,PowerGrid,Renewables})c.setReading(id,false);
                }else c.selectMode(c.mode);
            }
        }
    }
    // v1.5.0 stored the active switches at the top level alongside extra
    // mode profiles. Ignore those profiles, but preserve the active session.
    bool explicitReadings=obj.get("modeReadings").is<picojson::object>();
    flag("explicitReadings",explicitReadings);
    if(!explicitReadings)c.limitToCategory();
    auto& locks=obj.get("lockedReadings");
    if(locks.is<picojson::object>())for(int i=0;i<ReadingEnd;i++){
        auto id=Metric(i);
        if(!c.readingOn(id))continue;
        if(mapOnly(id))continue;
        const auto& flag=id==Road && !locks.get("Highway incidents").is<bool>()?
            locks.get("Highway traffic"):id==Rail && !locks.get("Trains").is<bool>()?
            locks.get("Passenger trains"):locks.get(utf8(readingName(id)));
        if(flag.is<bool>() && flag.get<bool>())c.locks.set(id);
    }
    if(c.on(Marine) && locks.is<picojson::object>() && locks.get("Cruise ships").is<bool>() &&
       locks.get("Cruise ships").get<bool>())c.locks.set(Marine);
    // The original top-level weather location is now shared by all four
    // readings. Fall back to an older tracker location if it was missing.
    auto p=location(obj);
    for(auto key:{"aircraftLocation","launchLocation"}){
        if(p.valid())break;
        if(obj.get(key).is<picojson::object>())p=location(obj.get(key));
    }
    if(p.valid())c.place=p;
    // The map's own sources. A file from before they parted starts them as a copy.
    c.mapOwn=false;
    auto& map=obj.get("map");
    if(map.is<picojson::object>() && map.get("instruments").is<picojson::object>()){
        c.mapOwn=true;
        const auto saved=num(map,"readings",c.mask);
        c.mapList.mask=saved>=0 && saved<(1<<Count)?unsigned(saved):c.mask;
        const auto& on=map.get("instruments");
        c.mapList.enabled=c.enabled;
        for(auto& spec:channels)if(on.get(utf8(spec.name)).is<bool>())
            c.mapList.enabled[spec.id]=on.get(utf8(spec.name)).get<bool>();
        c.mapList.launches=map.get("launches").is<bool>()?map.get("launches").get<bool>():c.launches;
    }else c.splitMap();
    c.useClockStyle();
    return true;
}
static void saveDisplay(picojson::object& obj,const DisplayOptions& c){
    obj["skin"]=Json(utf8(c.theme()?c.theme()->key:L"default"));
    obj["primaryBGR"]=Json(double(c.color));
    obj["useSkinPrimary"]=Json(c.color==c.skinPrimary());
    obj["brightness"]=Json(double(c.brightness));
    obj["scale"]=Json(double(c.scale));
    obj["switchSeconds"]=Json(double(c.switchSeconds));
    obj["monitor"]=Json(utf8(c.monitor));obj["shuffle"]=Json(c.shuffle);
    obj["animate"]=Json(c.animate);obj["fullMap"]=Json(c.fullMap);
    obj["mapHighlights"]=Json(double(c.mapStopLimit()));
    obj["dashboard"]=Json(c.dashboard);obj["clocks"]=Json(c.clocks);
    obj["layout"]=Json(utf8(c.layout));
}

bool saveConfig(const wstring& path,const Config& c){
    if(path.empty())return false;
    picojson::object obj;
    saveDisplay(obj,c);
    picojson::object screenSaver;
    saveDisplay(screenSaver,c.screenSaver);
    obj["screenSaver"]=Json(screenSaver);
    obj["language"]=Json(utf8(c.locale().code));
    obj["readings"]=Json(double(c.mask));obj["readingCount"]=Json(double(Count));
    obj["corner"]=Json(double(c.corner));obj["margin"]=Json(double(c.margin));
    obj["columns"]=Json(double(c.columns));obj["rows"]=Json(double(c.rows));
    obj["windowed"]=Json(c.windowed);obj["widgetOff"]=Json(c.widgetOff);obj["windowMaximized"]=Json(c.windowMaximized);
    obj["windowDensity"]=Json(double(c.windowDensity));
    obj["panelDensity"]=Json(double(c.panelDensity));
    obj["windowMinutes"]=Json(double(c.windowMinutes));
    obj["windowDisplay"]=Json(utf8(c.windowDisplay));
    obj["oddsWidget"]=Json(c.oddsWidget);obj["oddsOnTop"]=Json(c.oddsOnTop);
    obj["oddsX"]=Json(double(c.oddsX));obj["oddsY"]=Json(double(c.oddsY));
    obj["oddsW"]=Json(double(c.oddsW));obj["oddsH"]=Json(double(c.oddsH));
    obj["widgetX"]=Json(double(c.widgetX));obj["widgetY"]=Json(double(c.widgetY));
    obj["widgetScale"]=Json(double(c.widgetScale));obj["widgetLocked"]=Json(c.widgetLocked);
    obj["wireSeen"]=Json(double(c.wireSeen));
    obj["windowLeft"]=Json(double(c.windowLeft));obj["windowTop"]=Json(double(c.windowTop));
    unsigned groups=0;
    for(int i=0;i<ModeCount;++i)if(c.windowGroups&(1u<<i))groups|=1u<<sidebarBits[i];
    obj["windowGroups"]=Json(double(groups));
    obj["railWidth"]=Json(double(c.railWidth));obj["infoWidth"]=Json(double(c.infoWidth));obj["infoHeight"]=Json(double(c.infoHeight));obj["logWidth"]=Json(double(c.logWidth));obj["logRows"]=Json(double(c.logRows));obj["toolX"]=Json(double(c.toolX));obj["toolY"]=Json(double(c.toolY));obj["mapInfo"]=Json(c.mapInfo);obj["worldStrip"]=Json(c.worldStrip);
    obj["windowWidth"]=Json(double(c.windowWidth));obj["windowHeight"]=Json(double(c.windowHeight));
    obj["nowPlaying"]=Json(c.nowPlaying);
    obj["launches"]=Json(c.launches);obj["spaceXOnly"]=Json(c.spaceXOnly);
    obj["hideEmptyLaunches"]=Json(c.hideEmptyLaunches);obj["launchRadius"]=Json(double(c.launchRadius));
    obj["graph"]=Json(c.graph);obj["meter"]=Json(c.meter);obj["fahrenheit"]=Json(c.fahrenheit);
    obj["publicIp"]=Json(c.publicIp);
    obj["name"]=Json(utf8(c.place.name));obj["latitude"]=Json(c.place.lat);obj["longitude"]=Json(c.place.lon);
    obj["region"]=Json(utf8(c.place.region));
    obj["hideStarlink"]=Json(c.hideStarlink);
    obj["hideNorad"]=Json(c.hideNorad);
    obj["aircraftMap"]=Json(c.aircraftMap);
    obj["governmentAircraftOnly"]=Json(c.governmentAircraftOnly);
    obj["satelliteMap"]=Json(c.satelliteMap);
    obj["marineMap"]=Json(c.marineMap);
    obj["hideStationary"]=Json(c.hideStationary);
    obj["alertsOnly"]=Json(c.alertsOnly);
    obj["openReadings"]=Json(c.openReadings);obj["panelsLocked"]=Json(c.panelsLocked);
    obj["blackMap"]=Json(c.blackMap);obj["tidyMap"]=Json(c.tidyMap);obj["mapLog"]=Json(c.mapLog);obj["openNews"]=Json(c.openNews);
    obj["wireOff"]=Json(utf8(c.wireOff));
    obj["alertKinds"]=Json(double(c.alertKinds));obj["mute"]=Json(c.mute);obj["alertSound"]=Json(c.alertSound);obj["alertQuiet"]=Json(c.alertQuiet);obj["osint"]=Json(c.osint);obj["situation"]=Json(c.situation);obj["postSound"]=Json(c.postSound);
    obj["alertSnooze"]=Json(double(c.alertSnooze));obj["alertWords"]=Json(utf8(c.alertWords));obj["houseOn"]=Json(c.houseOn);
    {
        picojson::array sources;
        for(const auto& source:c.sources){
            picojson::object item;item["address"]=Json(utf8(source.address));item["on"]=Json(source.on);
            sources.push_back(Json(item));
        }
        obj["sources"]=Json(sources);
    }
    obj["nightMode"]=Json(c.nightMode);obj["nightAuto"]=Json(c.nightAuto);obj["nightRed"]=Json(c.nightRed);
    obj["checkUpdates"]=Json(c.checkUpdates);obj["updateAsked"]=Json(utf8(c.updateAsked));
    obj["panelLayout"]=Json(utf8(c.panelLayout));
    auto place=[](picojson::object& item,const Place& p){
        if(!p.valid())return;
        item["name"]=Json(utf8(p.name));item["region"]=Json(utf8(p.region));
        item["latitude"]=Json(p.lat);item["longitude"]=Json(p.lon);
    };
    picojson::array places,feeds,countries;
    for(const auto& name:c.countries)countries.push_back(Json(utf8(name)));
    obj["countries"]=Json(countries);obj["country"]=Json(utf8(c.country));
    picojson::array trends;
    for(const auto& code:c.trendPlaces)trends.push_back(Json(utf8(code)));
    obj["trendPlaces"]=Json(trends);
    for(const auto& p:c.places){
        picojson::object item;place(item,p.place);item["miles"]=Json(p.miles);
        places.push_back(Json(item));
    }
    for(const auto& f:c.feeds){
        picojson::object item;place(item,f.area);
        item["title"]=Json(utf8(f.name));item["url"]=Json(utf8(f.url));
        item["topic"]=Json(double(f.topic));item["on"]=Json(f.on);item["home"]=Json(double(f.home));
        feeds.push_back(Json(item));
    }
    saveWatch(obj,c);
    obj["satelliteImage"]=Json(c.satelliteImage);
    obj["newsSet"]=Json(2.);obj["storyIndex"]=Json(c.storyIndex);obj["militaryMap"]=Json(c.militaryMap);obj["jammingMap"]=Json(c.jammingMap);obj["globeDrawn"]=Json(c.globeDrawn);obj["aiEnabled"]=Json(c.aiEnabled);obj["aiNews"]=Json(c.aiNews);
    obj["places"]=Json(places);obj["newsFeeds"]=Json(feeds);
    obj["topography"]=Json(c.topography);obj["waterways"]=Json(c.waterways);
    obj["eventPriority"]=Json(c.priority);obj["instrumentTones"]=Json(c.tones);
    obj["useUtc"]=Json(c.useUtc);obj["clock24"]=Json(c.clock24);
    obj["operationMode"]=Json(double(modeIds[c.mode]));
    obj["radioModes"]=Json(double(c.radioModes));obj["radioBands"]=Json(double(c.radioBands));
    picojson::object readings;
    for(auto& spec:channels)readings[utf8(spec.name)]=Json(bool(c.enabled[spec.id]));
    obj["instruments"]=Json(readings);
    if(c.mapOwn){
        picojson::object map,on;
        for(auto& spec:channels)on[utf8(spec.name)]=Json(bool(c.mapList.enabled[spec.id]));
        map["readings"]=Json(double(c.mapList.mask));map["launches"]=Json(c.mapList.launches);
        map["instruments"]=Json(on);obj["map"]=Json(map);
    }
    picojson::object locks;
    for(int i=0;i<ReadingEnd;i++)if(c.locks[i] && c.readingOn(Metric(i)))
        locks[utf8(readingName(Metric(i)))]=Json(true);
    obj["lockedReadings"]=Json(locks);
    obj["explicitReadings"]=Json(true);
    return saveObject(path,obj);
}

static wstring sky(int code){
    if(code==0)return L"CLEAR";
    if(code==1)return L"FAIR";
    if(code<=3)return L"CLOUDY";
    if(code<=48)return L"FOG";
    if(code<=57)return L"DRIZZLE";
    if(code<=67)return L"RAIN";
    if(code<=77||code==85||code==86)return L"SNOW";
    if(code<=82)return L"SHOWERS";
    return L"STORM";
}
static Report readPlaces(const string& body,bool citiesOnly){
    Report r;
    Json obj;
    if(picojson::parse(obj,body).empty()&&obj.is<picojson::object>()){
        const auto& hits=obj.get("results");
        if(hits.is<picojson::array>())for(const auto& hit:hits.get<picojson::array>()){
            if(!hit.is<picojson::object>())continue;
            if(citiesOnly){
                // Open-Meteo also returns peaks, dams and other landmarks.
                // Keep those in the atlas under their own symbols.
                auto code=str(hit,"feature_code");
                if(!code.empty() && code.rfind(L"PPL",0)!=0)continue;
            }
            auto p=location(hit);
            if(!p.valid())continue;
            auto area=str(hit,"admin1"),country=str(hit,"country_code");
            // Keep the actual name separate from the search result's region.
            p.region=(area.empty()||area==p.name?L"":L", "+area)+(country.empty()?L"":L", "+country);
            r.matches.push_back(std::move(p));
        }
    }
    if(r.matches.empty())r.error=L"No match. Try a city and country code.";
    return r;
}
Report parsePlaces(const string& body){return readPlaces(body,false);}

search::Reply search::decodeCities(const string& body,const wstring& query){
    if(body.empty())return {{},0,true};
    auto name=fold(query.substr(0,query.find(L',')));
    auto places=readPlaces(body,true);
    Reply reply;
    for(auto& place:places.matches){
        Result hit{std::move(place),City};
        auto key=fold(hit.place.name);
        hit.rank=key==name?0:key.rfind(name,0)==0?3:6;
        reply.results.push_back(std::move(hit));
    }
    return reply;
}

Report parseWeather(const string& body){
    Report r;
    r.error=L"Forecast unavailable";
    Json obj;
    if(!picojson::parse(obj,body).empty()||!obj.is<picojson::object>())return r;
    const auto& current=obj.get("current");
    const auto& daily=obj.get("daily");
    if(!current.is<picojson::object>()||!daily.is<picojson::object>())return r;
    auto numberAt=[&](const char* key,size_t index){
        const auto& v=daily.get(key);
        if(!v.is<picojson::array>()||index>=v.get<picojson::array>().size()||!v.get(index).is<double>())return 999.;
        double value=v.get(index).get<double>();
        return std::isfinite(value)?value:999.;
    };
    auto chance=[&](size_t i){
        double x=numberAt("precipitation_probability_max",i);
        return x>=0&&x<=100?int(std::round(x)):-1;
    };
    double temp=num(current,"temperature_2m",999), code=num(current,"weather_code",999);
    double lo=numberAt("temperature_2m_min",0),hi=numberAt("temperature_2m_max",0);
    if(std::abs(temp)>110 || std::abs(lo)>110 || std::abs(hi)>110 || hi<lo || code<0 || code>99)return r;
    r.weather.temp=temp;r.weather.low=lo;r.weather.high=hi;r.weather.rain=chance(0);
    r.weather.sky=sky(int(code));r.weather.fetched=utcSeconds();
    {
        auto& w=r.weather;
        auto within=[](double x,double low,double high){return x>=low && x<=high?x:999.;};
        w.feels=within(num(current,"apparent_temperature",999),-110,110);
        w.humidity=within(num(current,"relative_humidity_2m",999),0,100);
        w.wind=within(num(current,"wind_speed_10m",999),0,500);w.gust=within(num(current,"wind_gusts_10m",999),0,500);
        w.windFrom=within(num(current,"wind_direction_10m",999),0,360);
        w.uv=within(numberAt("uv_index_max",0),0,30);
        w.offset=int(std::clamp(num(obj,"utc_offset_seconds",0),-50400.,50400.));
        auto minutes=[&](const char* key){
            const auto& v=daily.get(key);
            if(!v.is<picojson::array>() || v.get<picojson::array>().empty() || !v.get(0).is<string>())return -1;
            int h=-1,m=-1;const auto& s=v.get(0).get<string>();
            return s.size()>=16 && sscanf(s.c_str()+11,"%2d:%2d",&h,&m)==2 && h>=0 && h<24 && m>=0 && m<60?h*60+m:-1;
        };
        w.sunrise=minutes("sunrise");w.sunset=minutes("sunset");
        const auto& hourly=obj.get("hourly");
        if(hourly.is<picojson::object>() && hourly.get("time").is<picojson::array>()){
            const auto& times=hourly.get("time").get<picojson::array>();
            auto value=[&](const char* key,size_t i){
                const auto& v=hourly.get(key);
                return v.is<picojson::array>() && i<v.get<picojson::array>().size() && v.get(i).is<double>()?v.get(i).get<double>():999.;
            };
            for(size_t i=0;i<std::min<size_t>(24,times.size());++i){
                if(!times[i].is<string>() || times[i].get<string>().size()<16)break;
                auto at=parseLaunchTime(wide(times[i].get<string>().substr(0,16))+L":00Z");
                double t=within(value("temperature_2m",i),-110,110),rain=within(value("precipitation_probability",i),0,100),sky=within(value("weather_code",i),0,99);
                if(!at || t==999)break;
                const long long hour=(long long)(at-116444736000000000ull/10000000)/3600;
                if(w.hours.empty())w.firstHour=hour;
                else if(hour!=w.firstHour+(long long)i)break;
                w.hours.push_back({int(hour%24),t,rain==999?-1:int(std::lround(rain)),sky==999?-1:int(sky)});
            }
        }
    }
    r.weather.currentCode=int(code);
    r.weather.source=body;
    const auto& dates=daily.get("time");
    if(dates.is<picojson::array>()){
        const auto& times=dates.get<picojson::array>();
        Tick previous=0;
        for(size_t i=0;i<std::min<size_t>(7,times.size());++i){
            if(!times[i].is<string>()||times[i].get<string>().size()!=10)continue;
            // Use city-local calendar dates exactly as returned, with no PC time-zone shift.
            auto stamp=parseLaunchTime(wide(times[i].get<string>())+L"T00:00:00Z");
            if(!stamp||stamp<=previous)continue;
            Tick ticks=stamp*10000000ULL;
            FILETIME ft{DWORD(ticks),DWORD(ticks>>32)};
            ForecastDay day;
            if(!FileTimeToSystemTime(&ft,&day.date))continue;
            day.low=numberAt("temperature_2m_min",i);day.high=numberAt("temperature_2m_max",i);
            if(std::abs(day.low)>110||std::abs(day.high)>110||day.low>day.high)continue;
            auto condition=numberAt("weather_code",i);
            day.code=condition>=0&&condition<=99?int(condition):-1;
            day.rain=chance(i);
            r.weather.days.push_back(day);
            previous=stamp;
        }
    }
    r.error.clear();return r;
}

void WeatherCache::accept(WeatherData result,Tick utc){
    attempted=utc;
    if(result.fetched){
        data=std::move(result);
        data.fetched=utc;
    }else if(data.fetched && utc>=data.fetched+24*hour)data={};
}

bool WeatherCache::save(const wstring& path,const Place& place) const {
    picojson::object obj;
    obj["location"]=Json(utf8(format(L"%.4f,%.4f",place.lat,place.lon)));
    obj["attempted"]=Json(double(attempted));
    obj["fetched"]=Json(double(data.fetched));
    obj["response"]=Json(data.source);
    return saveObject(path,obj);
}

bool WeatherCache::load(const wstring& path,const Place& place,Tick utc){
    Json obj;
    if(!loadObject(path,obj)||str(obj,"location")!=format(L"%.4f,%.4f",place.lat,place.lon))return false;
    auto tried=num(obj,"attempted",0),received=num(obj,"fetched",0);
    if(tried<=0 || tried>utc || utc-tried>=24*hour || received<0 || received>tried)return false;
    auto& response=obj.get("response");
    WeatherData restored;
    if(received>0 && utc-received<24*hour){
        if(!response.is<string>())return false;
        restored=parseWeather(response.get<string>()).weather;
        if(!restored.fetched)return false;
        restored.fetched=Tick(received);
    }
    data=std::move(restored);attempted=Tick(tried);
    return true;
}

// Fixed HTTPS endpoints only. Never block the tray thread or allow a redirect
// to send a location to a different service.
static string keep(const wchar_t* host,const wstring& path,string data);
static string download(const wchar_t* host,const wstring& path,bool schedule=false,unsigned* retrySeconds=nullptr,size_t cap=0,bool quick=false,[[maybe_unused]] bool follow=false){
    const bool orbit=!wcscmp(host,L"celestrak.org");
    const bool marine=!wcscmp(host,L"ais.openwaters.io");
    // Share provider backoff across concurrent workers, including search
    // and cruise lookups. No lock is held while waiting on the network.
    static std::mutex gate;
    static std::map<wstring,Tick> blocked;
    static std::array<Tick,19> vesselCalls{};
    {
        std::lock_guard<std::mutex> lock(gate);
        auto now=utcSeconds();
        if(auto until=blocked[host];until>now){
            if(retrySeconds)*retrySeconds=unsigned(until-now);
            return {};
        }
        if(marine && path.rfind(L"/v1/vessels?",0)==0){
            auto slot=std::min_element(vesselCalls.begin(),vesselCalls.end());
            if(now<*slot+60)return {};
            *slot=now;
        }
    }
    const size_t limit=cap?cap:orbit?8*1024*1024:marine?4*1024*1024:schedule?3*1024*1024:retrySeconds?1024*1024:262144;
#ifdef __APPLE__
    unsigned retry=0;
    auto data=mac::download(host,path,limit,schedule,&retry,quick,follow);
    if(retry){
        if(retrySeconds)*retrySeconds=retry;
        std::lock_guard<std::mutex> lock(gate);
        blocked[host]=std::max(blocked[host],utcSeconds()+retry);
    }
    if(!data.empty())recordReceipt(host,path,data.size());
    return data;
#else
    using Handle=std::unique_ptr<void,decltype(&WinHttpCloseHandle)>;
    Handle session(WinHttpOpen(L"INTMON/" APP_VERSION,WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,nullptr,nullptr,0),WinHttpCloseHandle);
    if(!session)return {};
    // Assembling the 100-event global schedule can take tens of seconds.
    // This call runs on the dedicated launch worker, independent of weather.
    const bool slow=cap && (!wcscmp(host,L"www.adsb.lol") || !wcscmp(host,L"ssd-api.jpl.nasa.gov") ||
                              !wcscmp(host,L"api.ioda.inetintel.cc.gatech.edu"));
    if(quick)WinHttpSetTimeouts(session.get(),1200,1300,1200,2200);
    else WinHttpSetTimeouts(session.get(),4000,4000,5000,schedule?45000:slow?35000:cap?10000:6000);
    Handle conn(WinHttpConnect(session.get(),host,INTERNET_DEFAULT_HTTPS_PORT,0),WinHttpCloseHandle);
    if(!conn)return {};
    const bool trains=!wcscmp(host,L"rata.digitraffic.fi") && path==L"/api/v2/graphql/graphql";
    Handle req(WinHttpOpenRequest(conn.get(),trains?L"POST":L"GET",path.c_str(),nullptr,nullptr,nullptr,WINHTTP_FLAG_SECURE),WinHttpCloseHandle);
    if(!req)return {};
    DWORD policy=follow?WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP:WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
    WinHttpSetOption(req.get(),WINHTTP_OPTION_REDIRECT_POLICY,&policy,sizeof(policy));
    if(schedule||retrySeconds||orbit||cap){
        DWORD compression=WINHTTP_DECOMPRESSION_FLAG_GZIP;
        WinHttpSetOption(req.get(),WINHTTP_OPTION_DECOMPRESSION,&compression,sizeof(compression));
    }
    const wchar_t* headers=trains?L"Content-Type: application/json\r\nDigitraffic-User: INTMON\r\n":nullptr;
    DWORD bytes=trains?sizeof(railQuery)-1:0;
    if(!WinHttpSendRequest(req.get(),headers,trains?DWORD(-1):0,trains?const_cast<char*>(railQuery):nullptr,bytes,bytes,0) ||
       !WinHttpReceiveResponse(req.get(),nullptr))return {};
    DWORD status=0,len=sizeof(status);
    if(!WinHttpQueryHeaders(req.get(),WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,nullptr,&status,&len,nullptr))return {};
    if(status==429 || status==503){
        DWORD delay=0;len=sizeof(delay);
        if(!WinHttpQueryHeaders(req.get(),WINHTTP_QUERY_RETRY_AFTER|WINHTTP_QUERY_FLAG_NUMBER,nullptr,&delay,&len,nullptr)){
            SYSTEMTIME date{};len=sizeof(date);
            FILETIME file{};
            if(WinHttpQueryHeaders(req.get(),WINHTTP_QUERY_RETRY_AFTER|WINHTTP_QUERY_FLAG_SYSTEMTIME,nullptr,&date,&len,nullptr)
               && SystemTimeToFileTime(&date,&file)){
                ULARGE_INTEGER ticks{};ticks.LowPart=file.dwLowDateTime;ticks.HighPart=file.dwHighDateTime;
                auto seconds=ticks.QuadPart/10000000;
                auto now=utcSeconds()+11644473600ULL;
                if(seconds>now)delay=DWORD(std::min<Tick>(seconds-now,MAXDWORD));
            }
        }
        if(status==429 || delay){
            delay=std::max<DWORD>(status==429?300:1,delay);
            if(retrySeconds)*retrySeconds=delay;
            std::lock_guard<std::mutex> lock(gate);
            blocked[host]=std::max(blocked[host],utcSeconds()+delay);
        }
    }
    if(status!=200)return {};
    string data;
    char block[4096];
    DWORD n=0;
    const auto deadline=quick?GetTickCount64()+4000:0;
    while(data.size()<limit && (!deadline || GetTickCount64()<deadline)){
        if(!WinHttpReadData(req.get(),block,sizeof(block),&n))return {};
        if(!n){
            recordReceipt(host,path,data.size());
            return data;
        }
        data.append(block,n);
    }
    return {};
#endif
}
string wikiData(const wstring& path,unsigned& retry){
    return download(L"www.wikidata.org",path,false,&retry,3*1024*1024,true);
}
string downloadLookup(const wchar_t* host,const wstring& path,unsigned& retry){
    return keep(host,path,download(host,path,false,&retry,1024*1024));
}
// TileJSON points at a versioned path. Accept only the version, keeping
// every request on the same HTTPS host.
wstring streetVersion(const string& json){
    picojson::value root;
    if(!picojson::parse(root,json).empty() || !root.is<picojson::object>())return {};
    auto& tiles=root.get("tiles");
    if(!tiles.is<picojson::array>() || tiles.get<picojson::array>().empty())return {};
    auto& first=tiles.get<picojson::array>().front();
    if(!first.is<string>())return {};
    auto& url=first.get<string>();
    string prefix="https://tiles.openfreemap.org/planet/";
    if(url.rfind(prefix,0))return {};
    auto end=url.find('/',prefix.size());
    if(end==string::npos || end==prefix.size() || end>prefix.size()+80)return {};
    auto key=url.substr(prefix.size(),end-prefix.size());
    if(key.find_first_not_of("0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ-_.")!=string::npos ||
       key.front()=='.')return {};
    return L"/planet/"+fromBytes(key)+L"/";
}
string terrainData(int z,int x,int y,unsigned& retry){
    auto path=format(L"/elevation-tiles-prod/terrarium/%d/%d/%d.png",z,x,y);
    return download(L"s3.amazonaws.com",path,false,&retry,512*1024,true);
}
string streetData(const wstring& path,unsigned& retry){
    return download(L"tiles.openfreemap.org",path,false,&retry,3*1024*1024,true);
}
thread_local bool keepDownloads=false;
thread_local unsigned long long keptAt=0;
static std::filesystem::path keptFile(const wchar_t* host,const wstring& path){
    // The name says nothing of what was asked, which can include the place.
    const auto name=std::to_wstring(std::hash<wstring>{}(wstring(host)+path));
    const auto whole=telemetryPath()+L"panels";
#ifdef __APPLE__
    return std::filesystem::path(mac::path(whole))/std::filesystem::path(mac::path(name));
#else
    return std::filesystem::path(whole)/name;
#endif
}
static string keep(const wchar_t* host,const wstring& path,string data){
    if(!keepDownloads || data.empty() || data.size()>3*1024*1024)return data;
    std::error_code error;
    const auto file=keptFile(host,path);
    std::filesystem::create_directories(file.parent_path(),error);
    auto next=file;next+=".new";
    {
        std::ofstream out(next,std::ios::binary);
        out<<utcSeconds()<<'\n';
        out.write(data.data(),std::streamsize(data.size()));
        if(!out)return data;
    }
    std::filesystem::rename(next,file,error);
    return data;
}
string lastFeed(const wchar_t* host,const wstring& path){
    std::ifstream in(keptFile(host,path),std::ios::binary);
    unsigned long long at=0;
    if(!(in>>at) || in.get()!='\n' || at+6*3600<utcSeconds())return {};
    string data{std::istreambuf_iterator<char>(in),std::istreambuf_iterator<char>()};
    if(!data.empty() && (!keptAt || at<keptAt))keptAt=at;
    return data;
}
// Some addresses carry the date, so a copy may never be asked for again.
void dropOldFeeds(){
    std::error_code error;
    const auto folder=keptFile(L"",L"").parent_path();
    const auto limit=std::filesystem::file_time_type::clock::now()-std::chrono::hours(24);
    for(std::filesystem::directory_iterator at(folder,error),end;!error && at!=end;at.increment(error))
        if(std::filesystem::last_write_time(at->path(),error)<limit)std::filesystem::remove(at->path(),error);
}
// Only for news feed addresses the user typed into Settings.
string downloadUserFeed(const wstring& host,const wstring& path){
    return keep(host.c_str(),path,download(host.c_str(),path,false,nullptr,4*1024*1024,false,true));
}
static string fetchFeed(const wchar_t* host,const wstring& path){
    // Fixed provider allowlist at call sites. Never follow externally supplied URLs.
    if(!wcscmp(host,L"news.google.com"))return download(host,path,false,nullptr,1024*1024,true);
    if(path==L"/feed/" || path==L"/news/local-news/feed/" || path==L"/local/rss2.0.xml" ||
       path==L"/news/local-news.rss")return download(host,path,false,nullptr,768*1024,true);
    const bool fire=!wcscmp(host,L"firms.modaps.eosdis.nasa.gov");
    // A page of Polymarket events with every date and name runs to megabytes.
    const bool odds=!wcscmp(host,L"gamma-api.polymarket.com");
    return download(host,path,false,nullptr,(odds?8u:(fire || !wcscmp(host,L"api.weather.gov"))?16u:4u)*1024*1024);
}
string downloadFeed(const wchar_t* host,const wstring& path){return keep(host,path,fetchFeed(host,path));}
wstring fetchAddress(bool ipv6){
    return parseAddress(download(ipv6?L"api6.ipify.org":L"api.ipify.org",L"/"),ipv6);
}
std::string fetchOrbits(){
    return download(L"celestrak.org",L"/NORAD/elements/gp.php?GROUP=active&FORMAT=csv");
}
// Higher density widens the same point request. Keep the usual small
// panel selection independent of the larger map sample.
static int flightRadius(bool regional,int density){
    if(!regional)return FlightGrid::radius;
    return FlightGrid::regionalReach(density);
}
string search::requestData(Metric type,const wstring& path,unsigned& retry){
    return download(type==Aircraft?L"api.adsb.lol":L"ais.openwaters.io",path,false,&retry,524288,true);
}
static AircraftFeed readAircraft(const string& body,bool regional,int density,const Place* origin){
    const size_t capacity=density?maxDensity:mapFeedLimit;
    Json root;
    if(!picojson::parse(root,body).empty()||!root.is<picojson::object>())return {};
    const auto& list=root.get("ac");
    if(!list.is<picojson::array>())return {};
    AircraftFeed result;
    result.ok=true;
    std::map<std::pair<int,int>,GpsCell> cells;
    for(const auto& row:list.get<picojson::array>()){
        if(!row.is<picojson::object>()||str(row,"alt_baro")==L"ground")continue;
        // The point endpoint gives distance in nautical miles and bearing
        // clockwise from true north. Track describes travel, not position.
        const double lat=num(row,"lat",999),lon=num(row,"lon",999),age=num(row,"seen_pos",-1);
        if(age<0 || age>(origin?searchLifetime:density?3600:60) || std::abs(lat)>90 || std::abs(lon)>180)continue;
        // Identifier queries give absolute coordinates without dst/dir.
        const double miles=origin?distanceMiles(origin->lat,origin->lon,lat,lon):num(row,"dst",-1)*1.150779448;
        const double bearing=origin?bearingTo(*origin,lat,lon):num(row,"dir",-1);
        if(miles<0 || (!origin && miles>flightRadius(regional,density)) || bearing<0 || bearing>360)continue;
        // Counted before any thinning for the screen.
        if(const double accuracy=num(row,"nac_p",-1);accuracy>=0){
            const int south=int(std::floor(lat/GpsCell::size)),west=int(std::floor(lon/GpsCell::size));
            auto& cell=cells[{south,west}];
            cell.lat=south*GpsCell::size;cell.lon=west*GpsCell::size;
            ++cell.total;if(accuracy<8)++cell.poor;
        }
        auto track=num(row,"track",-1);
        if(track<0||track>360)track=-1;
        auto call=str(row,"flight");
        call.erase(std::remove_if(call.begin(),call.end(),[](wchar_t ch){
            return ch<=L' '||ch>126||ch==L'@'; // @ is filler for a call sign nobody set.
        }),call.end());
        if(call.empty() && origin)call=str(row,"r");
        if(call.empty() && origin)call=str(row,"hex");
        if(call.empty())call=L"—";
        auto reading=[&](const char* key,int low,int high)->std::optional<int>{
            const auto n=num(row,key,low-1);
            if(n<low || n>high)return std::nullopt;
            return int(std::round(n));
        };
        Flight plane{call.substr(0,8),miles,bearing,track};
        auto hex=str(row,"hex");
        // readsb prefixes non-ICAO transponder addresses with '~'. Keep
        // them in their own namespace so their tracks never join ICAO fixes.
        const bool alternate=hex.size()==7 && hex.front()==L'~';
        if(alternate)hex.erase(0,1);
        if(hex.size()==6 && hex.find_first_not_of(L"0123456789abcdefABCDEF")==wstring::npos)
            plane.address=unsigned(std::wcstoul(hex.c_str(),nullptr,16))|(alternate?0x1000000u:0u);
        plane.age=unsigned(std::round(age));
        plane.altitudeFt=reading("alt_baro",-2000,120000);
        if(!plane.altitudeFt)plane.altitudeFt=reading("alt_geom",-2000,120000);
        plane.groundSpeedKt=reading("gs",0,2500);
        plane.verticalFpm=reading("baro_rate",-30000,30000);
        if(!plane.verticalFpm)plane.verticalFpm=reading("geom_rate",-30000,30000);
        int flags=reading("dbFlags",0,65535).value_or(0);
        plane.category=str(row,"category").substr(0,2);
        plane.registration=str(row,"r").substr(0,16);
        auto squawk=str(row,"squawk");
        if(squawk.size()==4)plane.squawk=squawk;
        auto signal=str(row,"emergency");
        for(auto value:{L"general",L"lifeguard",L"minfuel",L"nordo",L"unlawful",L"downed"})
            if(signal==value)plane.emergency=signal;
        plane.airspeed=reading("tas",1,2500);
        plane.selectedAltitude=reading("nav_altitude_mcp",0,65000);
        if(!plane.selectedAltitude)plane.selectedAltitude=reading("nav_altitude_fms",0,65000);
        plane.identify(str(row,"ownOp"),str(row,"desc"),str(row,"t"),(flags&1)!=0);
        // The compact flight panel ranks by role. In a busy windowed
        // query, sample across the full response before discarding rows.
        auto nearer=[](const Flight& a,const Flight& b){return a.miles<b.miles;};
        auto insert=[&](vector<Flight>& list,size_t limit,auto first){
            auto pos=std::upper_bound(list.begin(),list.end(),plane,first);
            if(pos==list.end() && list.size()>=limit)return;
            list.insert(pos,plane);
            if(list.size()>limit)list.pop_back();
        };
        if(miles<=FlightGrid::radius)insert(result.planes,FlightGrid::limit,Flight::first);
        if(density && !origin)result.mapPlanes.push_back(plane);
        else insert(result.mapPlanes,capacity,nearer);
        if(plane.government){
            if(miles<=FlightGrid::radius)insert(result.alternatePlanes,FlightGrid::limit,Flight::first);
            if(density && !origin)result.alternateMap.push_back(plane);
            else insert(result.alternateMap,capacity,nearer);
        }
    }
    for(auto* list:{&result.mapPlanes,&result.alternateMap}){
        auto& all=*list;
        if(density && !origin){
            if(all.size()>capacity){
                auto reach=flightRadius(regional,density);
                MapArea area(capacity,reach,reach);
                std::stable_sort(all.begin(),all.end(),[](const Flight& a,const Flight& b){
                    if(a.emergencyCode()!=b.emergencyCode())return a.emergencyCode();
                    if(a.age/30!=b.age/30)return a.age/30<b.age/30;
                    return MapArea::shuffle(a.address)<MapArea::shuffle(b.address);
                });
                MapArea::spread(all,[&](const Flight& f){return area.polar(f.miles,f.bearing);});
                all.resize(capacity);
            }
            std::stable_sort(all.begin(),all.end(),[](auto& a,auto& b){return a.miles<b.miles;});
        }
        if(regional && !density){
            size_t local=std::count_if(all.begin(),all.end(),[](const Flight& f){return f.miles<=FlightGrid::radius;});
            if(all.size()>std::max(local,FlightGrid::contextLimit))all.resize(std::max(local,FlightGrid::contextLimit));
        }
    }
    if(!cells.empty()){
        auto gps=std::make_shared<vector<GpsCell>>();
        gps->reserve(cells.size());
        for(const auto& entry:cells)gps->push_back(entry.second);
        result.gps=std::move(gps);
    }
    return result;
}
AircraftFeed parseAircraft(const string& body,bool regional,int density){
    return readAircraft(body,regional,density,nullptr);
}
AircraftFeed search::flightPositions(const string& body,const Place& center){
    return readAircraft(body,true,maxDensity,&center);
}
AircraftFeed fetchMapAircraft(Place center,bool regional,int density){
    if(!center.valid())return {};
    // Widen an existing request rather than making a second API call.
    double miles=flightRadius(regional,density);
    auto path=format(L"/v2/point/%.4f/%.4f/%d",center.lat,center.lon,int(std::ceil(miles/1.150779448)));
    unsigned delay=0;
    auto feed=parseAircraft(download(L"api.adsb.lol",path,false,&delay,density?4*1024*1024:0),regional,density);
    feed.retrySeconds=delay;
    return feed;
}
// One anonymous request covers every aircraft in the air, but only a hundred
// fit in a day. Start quickly, then spread what is left over the day.
static Tick skyWait(const wstring& ledger,Tick utc,bool take,bool blank){
    constexpr size_t daily=96,brisk=40;
    vector<Tick> sent;
    if(HANDLE file=CreateFileW(ledger.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);file!=INVALID_HANDLE_VALUE){
        Tick t=0;DWORD n=0;
        while(sent.size()<daily && ReadFile(file,&t,sizeof(t),&n,nullptr) && n==sizeof(t))if(t<=utc && t+86400>utc)sent.push_back(t);
        CloseHandle(file);
    }
    if(!sent.empty()){
        Tick gap=300;
        if(sent.size()>=daily)return sent.front()+86400-utc;
        if(sent.size()>=brisk)gap=std::max<Tick>(300,(sent.front()+86400-utc)/(daily-sent.size()));
        if(blank)gap=60; // Nothing to show yet, such as after a restart.
        if(sent.back()+gap>utc)return sent.back()+gap-utc;
    }
    if(!take)return 0;
    sent.push_back(utc);
    HANDLE file=CreateFileW(ledger.c_str(),GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(file==INVALID_HANDLE_VALUE)return 600; // Never ask without keeping count.
    DWORD n=0;
    const DWORD size=DWORD(sent.size()*sizeof(Tick));
    const bool ok=WriteFile(file,sent.data(),size,&n,nullptr) && n==size;
    CloseHandle(file);
    return ok?0:600;
}
AircraftFeed fetchWideAircraft(Place center,MapArea area,wstring ledger,bool military){
    struct Craft {Flight plane;double lat,lon;Tick seen;};
    static std::mutex gate;
    static vector<Craft> sky;
    static Tick taken=0;
    std::lock_guard<std::mutex> lock(gate);
    AircraftFeed result;result.wide=true;
    if(!center.valid() || ledger.empty())return result;
    auto utc=utcSeconds();
    unsigned retry=0;
    if(!skyWait(ledger,utc,true,sky.empty())){
        Json root;
        auto body=download(L"opensky-network.org",L"/api/states/all",false,&retry,6*1024*1024);
        if(!body.empty() && picojson::parse(root,body).empty() && root.is<picojson::object>() && root.get("states").is<picojson::array>()){
            vector<Craft> next;
            for(const auto& item:root.get("states").get<picojson::array>()){
                if(!item.is<picojson::array>())continue;
                const auto& row=item.get<picojson::array>();
                if(row.size()<15)continue;
                auto number=[&](size_t i,double none){return row[i].is<double>()?row[i].get<double>():none;};
                auto text=[&](size_t i){
                    wstring s;
                    if(row[i].is<string>())for(char ch:row[i].get<string>())if(ch>' ' && ch<127)s+=wchar_t(ch);
                    return s;
                };
                // The feed counts from 1970, this program from 1601.
                const double seen=number(3,-11644473600.)+11644473600.,lon=number(5,999),lat=number(6,999);
                if(!(std::abs(lat)<=90 && std::abs(lon)<=180) || seen<=0 || seen+300<utc ||
                   !row[8].is<bool>() || row[8].get<bool>())continue;
                auto call=text(1);
                call.erase(std::remove(call.begin(),call.end(),L'@'),call.end()); // Filler
                Flight plane{call.empty()?wstring(L"—"):call.substr(0,8),0,0,number(10,-1)};
                if(plane.track<0 || plane.track>360)plane.track=-1;
                auto hex=text(0);
                if(hex.size()==6 && hex.find_first_not_of(L"0123456789abcdefABCDEF")==wstring::npos)
                    plane.address=unsigned(std::wcstoul(hex.c_str(),nullptr,16));
                double feet=number(7,number(13,-9999))*3.28084,knots=number(9,-1)*1.943844,climb=number(11,-9999)*196.8504;
                if(feet>-2000 && feet<120000)plane.altitudeFt=int(std::round(feet));
                if(knots>=0 && knots<2500)plane.groundSpeedKt=int(std::round(knots));
                if(std::abs(climb)<30000)plane.verticalFpm=int(std::round(climb));
                auto squawk=text(14);
                if(squawk.size()==4)plane.squawk=squawk;
                // The block of addresses set aside for the US military.
                plane.identify({},{},{},plane.address>=0xADF7C8 && plane.address<=0xAFFFFF);
                next.push_back({std::move(plane),lat,lon,std::min(utc,Tick(seen))});
            }
            if(!next.empty()){sky=std::move(next);taken=utcSeconds();}
        }
    }
    utc=utcSeconds();
    result.retrySeconds=retry;
    result.nextSeconds=unsigned(std::clamp<Tick>(skyWait(ledger,utc,false,sky.empty()),20,3600));
    // Volunteers keep a list of military aircraft from every country, with
    // their types. It is small, so it can be read far more often.
    static string force;
    static Tick forceAt=0;
    if(military && forceAt+55<utc){
        auto body=download(L"api.adsb.lol",L"/v2/mil",false,nullptr,4*1024*1024);
        forceAt=utc;
        if(!body.empty())force=std::move(body);
    }
    if(military)result.nextSeconds=std::min(result.nextSeconds,60u);
    std::set<unsigned> listed;
    if(!force.empty()){
        for(auto& plane:readAircraft(force,true,maxDensity,&center).mapPlanes){
            plane.age+=unsigned(utc-forceAt);
            if(plane.age>1200 || area.polar(plane.miles,plane.bearing)==MapArea::outside)continue;
            plane.government=true;listed.insert(plane.address);
            result.alternateMap.push_back(std::move(plane));
        }
    }
    if((sky.empty() || taken+1800<utc) && listed.empty())return result;
    if(taken+1800>=utc)for(const auto& craft:sky){
        auto plane=craft.plane;
        plane.miles=distanceMiles(center.lat,center.lon,craft.lat,craft.lon);
        plane.bearing=bearingTo(center,craft.lat,craft.lon);
        plane.age=unsigned(utc-std::min(utc,craft.seen));
        if(area.polar(plane.miles,plane.bearing)==MapArea::outside)continue;
        if(plane.government && !listed.count(plane.address))result.alternateMap.push_back(plane);
        result.mapPlanes.push_back(std::move(plane));
    }
    for(auto* list:{&result.mapPlanes,&result.alternateMap}){
        if(list->size()<=area.limit)continue;
        std::stable_sort(list->begin(),list->end(),[](const Flight& a,const Flight& b){
            if(a.emergencyCode()!=b.emergencyCode())return a.emergencyCode();
            return MapArea::shuffle(a.address)<MapArea::shuffle(b.address);
        });
        MapArea::spread(*list,[&](const Flight& f){return area.polar(f.miles,f.bearing);});
        list->resize(area.limit);
    }
    result.ok=true;
    return result;
}
static MarineFeed readMarine(const string& body,const Place& center,Tick utc,const vector<unsigned>* cruise,size_t capacity=mapFeedLimit,int radius=MarineGrid::radius,bool searchOnly=false){
    Json root;
    if(!center.valid() || !picojson::parse(root,body).empty() || !root.is<picojson::object>() ||
       str(root,"type")!=L"FeatureCollection" || !root.get("features").is<picojson::array>())return {};
    MarineFeed result;
    result.ok=true;
    auto& records=root.get("features").get<picojson::array>();
    bool broad=capacity==maxDensity && records.size()>capacity && !searchOnly && !cruise;
    std::map<unsigned,Vessel> fleet;
    for(const auto& feature:records){
        if(!feature.is<picojson::object>())continue;
        const auto& props=feature.get("properties");
        const auto& geom=feature.get("geometry");
        if(!props.is<picojson::object>() || str(props,"kind")!=L"vessel" ||
           !geom.is<picojson::object>() || str(geom,"type")!=L"Point" ||
           !geom.get("coordinates").is<picojson::array>())continue;
        const auto& xy=geom.get("coordinates").get<picojson::array>();
        if(xy.size()<2 || !xy[0].is<double>() || !xy[1].is<double>())continue;
        double lon=xy[0].get<double>(),lat=xy[1].get<double>();
        if(!(std::abs(lat)<=90 && std::abs(lon)<=180))continue;
        auto id=num(props,"mmsi",0);
        if(id<1 || id>999999999 || std::floor(id)!=id)continue;
        auto seen=parseLaunchTime(str(props,"seen"));
        // Only an explicit search may return a dated last position. Keep
        // the regular moving layers and cruise survey on their live policy.
        if(!seen || seen>utc+60 || seen+(searchOnly?searchLifetime:marineLifetime)<utc)continue;
        Vessel ship;
        auto source=str(props,"source");
        if(source!=L"aishub"){
            if(!searchOnly)continue;
            if(source.rfind(L"station:",0)==0 && source.size()>8)ship.source=ShipSource::Volunteer;
            else if(source==L"kystverket")ship.source=ShipSource::Kystverket;
            else if(source==L"barentswatch")ship.source=ShipSource::BarentsWatch;
            else if(source==L"digitraffic")ship.source=ShipSource::Digitraffic;
            else continue;
        }
        ship.mmsi=unsigned(id);ship.seen=seen;
        ship.miles=distanceMiles(center.lat,center.lon,lat,lon);
        if(cruise){
            if(std::find(cruise->begin(),cruise->end(),ship.mmsi)==cruise->end())continue;
        }else if(ship.miles>radius)continue;
        constexpr double rad=3.14159265358979323846/180;
        double phi=center.lat*rad,d=(lon-center.lon)*rad,t=lat*rad;
        ship.bearing=std::atan2(std::sin(d)*std::cos(t),
              std::cos(phi)*std::sin(t)-std::sin(phi)*std::cos(t)*std::cos(d))/rad;
        if(ship.bearing<0)ship.bearing+=360;
        for(auto key:{"name","callsign"}){
            ship.call=str(props,key).substr(0,40);
            for(auto& ch:ship.call)if(ch<32)ch=L' ';
            auto first=ship.call.find_first_not_of(L" @");
            if(first!=wstring::npos){
                ship.call=ship.call.substr(first,ship.call.find_last_not_of(L" @")-first+1);
                break;
            }
            ship.call.clear();
        }
        if(ship.call.empty())ship.call=format(L"%09u",ship.mmsi);
        auto speed=num(props,"sog",-1),course=num(props,"cog",-1),heading=num(props,"heading",-1);
        if(speed>=0 && speed<102.3)ship.speed=speed;
        if(course>=0 && course<360)ship.track=course;
        if(heading>=0 && heading<360)ship.heading=heading;
        auto length=num(props,"length",0),type=num(props,"type",0),nav=num(props,"nav_status",-1);
        if(length>=1 && length<=1022)ship.length=int(std::round(length));
        if(type>=1 && type<=99 && std::floor(type)==type)ship.type=int(type);
        auto clean=[&](const char* key,size_t limit){
            auto value=str(props,key).substr(0,limit);
            for(auto& ch:value)if(ch<32)ch=L' ';
            auto first=value.find_first_not_of(L" @");
            return first==wstring::npos?wstring{}:value.substr(first,value.find_last_not_of(L" @")-first+1);
        };
        ship.destination=clean("destination",40);ship.eta=clean("eta",16);
        ship.flag=clean("flag",3);ship.callsign=clean("callsign",12);
        auto beam=num(props,"beam",0),draft=num(props,"draught",0),imo=num(props,"imo",0);
        if(beam>0 && beam<=126)ship.beam=int(std::round(beam));
        if(draft>0 && draft<25.5)ship.draught=draft;
        if(imo>=1000000 && imo<=9999999 && std::floor(imo)==imo)ship.imo=unsigned(imo);
        if(nav>=0 && nav<15 && std::floor(nav)==nav)ship.nav=int(nav);
        ship.stationary=nav==1 || nav==5 || nav==6 || (ship.speed>=0 && ship.speed<1);
        if(cruise && (ship.type<60 || ship.type>69))continue;
        if(broad){
            auto& latest=fleet[ship.mmsi];
            if(latest.seen<ship.seen)latest=std::move(ship);
        }else result.include(ship,capacity);
    }
    if(broad){
        MapArea area(capacity,radius,radius);
        vector<const Vessel*> ships;
        for(auto& entry:fleet)ships.push_back(&entry.second);
        std::stable_sort(ships.begin(),ships.end(),[](auto a,auto b){
            if(a->seen/300!=b->seen/300)return a->seen>b->seen;
            return MapArea::shuffle(a->mmsi)<MapArea::shuffle(b->mmsi);
        });
        auto sample=[&](vector<Vessel>& list,vector<Vessel>& nearby){
            auto order=ships;
            MapArea::spread(order,[&](auto s){return area.polar(s->miles,s->bearing);});
            order.resize(std::min(order.size(),capacity));
            auto nearer=[](auto a,auto b){return a->miles<b->miles;};
            std::sort(order.begin(),order.end(),nearer);
            for(auto s:order)list.push_back(*s);
            auto count=std::min(ships.size(),MarineGrid::limit);
            std::partial_sort(ships.begin(),ships.begin()+count,ships.end(),nearer);
            for(size_t i=0;i<count;++i)nearby.push_back(*ships[i]);
        };
        sample(result.mapShips,result.nearest);
        ships.erase(std::remove_if(ships.begin(),ships.end(),[](auto s){return s->stationary || s->speed<1;}),ships.end());
        sample(result.mapMoving,result.moving);
    }
    return result;
}
MarineFeed search::vesselPositions(const string& body,const Place& center,Tick utc){
    return readMarine(body,center,utc,nullptr,50,12438,true);
}
MarineFeed parseMarine(const string& body,const Place& center,Tick utc,size_t capacity){
    return readMarine(body,center,utc,nullptr,capacity);
}
MarineFeed parseCruiseReports(const string& body,const Place& center,Tick utc,const vector<unsigned>& ids){
    return readMarine(body,center,utc,&ids);
}
MarineFeed fetchMapMarine(Place center,size_t capacity,int radius){
    MarineFeed all;
    for(const auto& path:marineQueries(center,radius)){
        unsigned retry=0;
        auto body=download(L"ais.openwaters.io",path,false,&retry);
        if(body.empty()){MarineFeed failed;failed.retrySeconds=retry;return failed;}
        auto part=readMarine(body,center,utcSeconds(),nullptr,capacity,radius);
        if(!part.ok)return {};
        if(!all.ok)all=std::move(part);
        else{
            for(auto& ship:part.mapShips)all.include(ship,capacity);
            for(auto& ship:part.mapMoving)all.include(ship,capacity);
        }
    }
    return all;
}
LaunchFeed parseLaunches(const string& body){
    Json root;
    if(!picojson::parse(root,body).empty()||!root.is<picojson::object>())return {};
    auto& list=root.get("results");
    if(!list.is<picojson::array>())return {};
    LaunchFeed result;
    auto text=[](const Json& obj,const char* key){return obj.is<picojson::object>()?str(obj,key):wstring();};
    for(const auto& row:list.get<picojson::array>()){
        if(!row.is<picojson::object>())continue;
        Launch event;
        event.utc=parseLaunchTime(str(row,"net"));
        auto& pad=row.get("pad");
        if(!event.utc||!pad.is<picojson::object>())continue;
        event.lat=num(pad,"latitude",999);event.lon=num(pad,"longitude",999);
        if(std::abs(event.lat)>90||std::abs(event.lon)>180)continue;
        event.site=text(pad.get("location"),"name");
        if(event.site.empty())event.site=str(pad,"name");
        if(event.site.empty())continue;
        event.site=event.site.substr(0,event.site.find(L','));
        event.status=text(row.get("status"),"abbrev");
        event.precision=text(row.get("net_precision"),"abbrev");
        if(event.status!=L"Go"&&event.status!=L"TBC"&&event.status!=L"TBD"&&event.status!=L"Hold")continue;
        if(event.precision!=L"MIN"&&event.precision!=L"SEC"&&event.precision!=L"HR"&&
           event.precision!=L"DAY"&&event.precision!=L"AM"&&event.precision!=L"PM")continue;
        auto& provider=row.get("launch_service_provider");
        event.provider=text(provider,"name");
        if(event.provider.size()>15 && !text(provider,"abbrev").empty())event.provider=text(provider,"abbrev");
        auto& rocket=row.get("rocket");
        if(rocket.is<picojson::object>())event.vehicle=text(rocket.get("configuration"),"name");
        event.mission=text(row.get("mission"),"name");
        auto name=str(row,"name");
        auto separator=name.find(L" | ");
        if(event.vehicle.empty())event.vehicle=name.substr(0,separator);
        if(event.mission.empty() && separator!=wstring::npos)event.mission=name.substr(separator+3);
        result.items.push_back(std::move(event));
    }
    std::stable_sort(result.items.begin(),result.items.end(),[](const Launch& a,const Launch& b){return a.utc<b.utc;});
    result.ok=true;
    return result;
}
LaunchFeed fetchLaunches(bool development){
    // One anonymous global schedule page. No user location is sent to LL2.
    auto host=development?L"lldev.thespacedevs.com":L"ll.thespacedevs.com";
    return parseLaunches(download(host,L"/2.3.0/launches/upcoming/?mode=normal&format=json&limit=100&ordering=net&hide_recent_previous=true",true));
}
static wstring placePath(const wstring& city,Language language,unsigned count){
    wstring url=L"/v1/search?count="+std::to_wstring(count)+L"&language="+locales[size_t(language)].code+L"&name=";
    for(unsigned char ch:utf8(city)){
        if((ch>='a'&&ch<='z')||(ch>='A'&&ch<='Z')||(ch>='0'&&ch<='9')||ch=='-')url+=wchar_t(ch);
        else url+=format(L"%%%02X",unsigned(ch));
    }
    return url;
}
static Report israeliPlaces(const wstring& code,Language language);
search::Reply search::cities(const wstring& query,Language language){
    if(query.empty())return {};
    if(const auto code=israeliPostcode(query);!code.empty()){
        search::Reply found;
        for(const auto& place:israeliPlaces(code,language).matches)found.results.push_back({place,search::City});
        return found;
    }
    unsigned retry=0;
    auto body=download(L"geocoding-api.open-meteo.com",placePath(query,language,40),false,&retry,262144,true);
    auto reply=decodeCities(body,query);
    reply.retry=retry;
    return reply;
}
static wstring encoded(const wstring& s);
wstring israeliPostcode(const wstring& text){
    auto code=text.substr(0,text.find(L','));
    auto rest=code.size()<text.size()?search::fold(text.substr(code.size()+1)):wstring();
    rest.erase(std::remove(rest.begin(),rest.end(),L' '),rest.end());
    code.erase(std::remove(code.begin(),code.end(),L' '),code.end());
    if(code.size()!=7 || code.find_first_not_of(L"0123456789")!=wstring::npos || code[0]==L'0')return {};
    return rest.empty() || rest==L"IL" || rest==L"ISRAEL"?code:wstring{};
}
wstring readPostcodeTown(const string& body){
    Json root;
    if(!picojson::parse(root,body).empty() || !root.is<picojson::object>())return {};
    const auto& result=root.get("result");
    if(!result.is<picojson::object>() || !result.get("records").is<picojson::array>())return {};
    std::map<wstring,int> towns;
    wstring best;int most=0;
    for(const auto& record:result.get("records").get<picojson::array>()){
        if(!record.is<picojson::object>())continue;
        const auto town=str(record,"\xd7\xa9\xd7\x9d \xd7\xa2\xd7\x99\xd7\xa8"); // "City name".
        if(!town.empty() && ++towns[town]>most){most=towns[town];best=town;}
    }
    return best;
}
static Report foreignPlaces(const wstring& city,const wchar_t* typed,Language language);
// Israel Post has no open lookup. The government's company registry, on
// data.gov.il, gives the town that registered addresses with a postcode are in.
static Report israeliPlaces(const wstring& code,Language language){
    const auto body=download(L"data.gov.il",L"/api/3/action/datastore_search?resource_id=f004176c-b85f-4542-8901-7b3176f9a054"
        L"&limit=100&fields="+encoded(L"שם עיר")+L"&filters="+encoded(L"{\"מיקוד\":"+code+L"}"),false,nullptr,0,true);
    if(body.empty())return {{},{},L"Search failed. Check your internet connection."};
    auto town=readPostcodeTown(body);
    Report report;
    if(!town.empty()){
        // "Tel Aviv - Jaffa" and the like are listed under their first name.
        town=town.substr(0,town.find(L" - "));
        report=foreignPlaces(town,L"he",language);
        if(report.matches.empty() && town.find(L'-')!=wstring::npos)report=foreignPlaces(town.substr(0,town.find(L'-')),L"he",language);
    }
    if(report.matches.empty())report.error=L"No town found for that postcode. Type the town instead.";
    else report.matches.resize(1);
    return report;
}
static wstring encoded(const wstring& s){
    wstring out;
    for(unsigned char ch:utf8(s)){
        if((ch>='a'&&ch<='z')||(ch>='A'&&ch<='Z')||(ch>='0'&&ch<='9')||ch=='-')out+=wchar_t(ch);
        else out+=format(L"%%%02X",unsigned(ch));
    }
    return out;
}
// OpenStreetMap's own search. It knows postal codes everywhere and places too
// small for the city list.
Report parseWorldwide(const string& body,bool postal){
    Report r;
    Json root;
    if(!picojson::parse(root,body).empty() || !root.is<picojson::array>())return r;
    std::set<wstring> seen;
    for(const auto& hit:root.get<picojson::array>()){
        if(!hit.is<picojson::object>())continue;
        const auto kind=str(hit,"addresstype"),group=str(hit,"category");
        // A number can also be a house or a shop.
        if(postal?kind!=L"postcode":group!=L"place" && group!=L"boundary")continue;
        if(!postal && (kind==L"country" || kind==L"state" || kind==L"continent" || kind==L"ocean"))continue;
        const auto& a=hit.get("address");
        if(!a.is<picojson::object>())continue;
        Place p;
        p.lat=wcstod(str(hit,"lat").c_str(),nullptr);p.lon=wcstod(str(hit,"lon").c_str(),nullptr);
        if(!postal)p.name=str(hit,"name");
        for(auto key:{"city","town","village","municipality","hamlet","suburb","county","state"})
            if(p.name.empty())p.name=str(a,key);
        auto country=str(a,"country_code");
        CharUpperBuffW(country.data(),DWORD(country.size()));
        if(p.name.rfind(L"City of ",0)==0)p.name.erase(0,8);
        if(p.name.empty() || country.size()!=2 || str(hit,"lat").empty() || !p.valid())continue;
        const auto area=str(a,"state").empty()?str(a,"county"):str(a,"state");
        p.region=(area.empty() || area==p.name?L"":L", "+area)+L", "+country;
        if(seen.insert(p.name+p.region).second)r.matches.push_back(std::move(p));
    }
    return r;
}
// The city list finds a name only in the language it is written in.
static const wchar_t* script(const wstring& s){
    for(auto ch:s){
        if(ch>=0x370 && ch<0x400)return L"el";
        if(ch>=0x400 && ch<0x530)return L"ru";
        if(ch>=0x590 && ch<0x600)return L"he";
        if(ch>=0x600 && ch<0x780)return L"ar";
        if(ch>=0x900 && ch<0x980)return L"hi";
        if(ch>=0xe00 && ch<0xe80)return L"th";
        if(ch>=0x3040 && ch<0x3100)return L"ja";
        if(ch>=0x4e00 && ch<0xa000)return L"zh";
        if(ch>=0xac00 && ch<0xd7b0)return L"ko";
    }
    return nullptr;
}
static Report foreignPlaces(const wstring& city,const wchar_t* typed,Language language){
    Report r;
    Json obj;
    auto body=download(L"geocoding-api.open-meteo.com",wstring(L"/v1/search?count=5&language=")+typed+L"&name="+encoded(city),false,nullptr,0,true);
    if(!picojson::parse(obj,body).empty() || !obj.is<picojson::object>() || !obj.get("results").is<picojson::array>())return r;
    for(const auto& hit:obj.get("results").get<picojson::array>()){
        if(!hit.is<picojson::object>() || str(hit,"feature_code").rfind(L"PPL",0)!=0)continue;
        // The rest of the app, its map and its feeds use the name in the chosen language.
        auto same=download(L"geocoding-api.open-meteo.com",format(L"/v1/get?id=%.0f&language=",num(hit,"id",0))+locales[size_t(language)].code,false,nullptr,0,true);
        auto one=readPlaces("{\"results\":["+same+"]}",true);
        if(!one.matches.empty())r.matches.push_back(one.matches.front());
    }
    return r;
}
Report searchPlaces(wstring city,Language language,bool worldwide){
    const auto from=city.find_first_not_of(L' ');
    if(from==wstring::npos)return {{},{},L"No match. Try a city and country code."};
    city=city.substr(from,city.find_last_not_of(L' ')-from+1);
    if(const auto code=israeliPostcode(city);!code.empty())return israeliPlaces(code,language);
    const bool postal=std::any_of(city.begin(),city.end(),[](wchar_t ch){return ch>=L'0' && ch<=L'9';});
    // "Springfield IL" needs its comma.
    auto asked=postal?wstring():search::cityQuery(city);
    if(asked.empty())asked=city;
    auto body=download(L"geocoding-api.open-meteo.com",placePath(asked,language,20),false,nullptr,0,true);
    Report report;
    if(!body.empty()){
        report=readPlaces(body,true);
        if(const auto typed=script(city);typed && report.matches.empty())report=foreignPlaces(city,typed,language);
        if(report.matches.empty())report=parsePlaces(body);
        if(!postal){
            // Best guess first while a name is half typed: it starts that way, then size.
            std::map<std::pair<double,double>,double> people;
            Json obj;
            if(picojson::parse(obj,body).empty() && obj.is<picojson::object>() && obj.get("results").is<picojson::array>())
                for(const auto& hit:obj.get("results").get<picojson::array>())
                    if(hit.is<picojson::object>())people[{num(hit,"latitude",999),num(hit,"longitude",999)}]=num(hit,"population",0);
            const auto key=search::fold(asked.substr(0,asked.find(L',')));
            auto score=[&](const Place& p){
                const auto name=search::fold(p.name);
                return (people[{p.lat,p.lon}]+1)*(name==key?20:name.rfind(key,0)==0?1:.0001);
            };
            std::stable_sort(report.matches.begin(),report.matches.end(),[&](const Place& a,const Place& b){return score(a)>score(b);});
        }
    }
    if(worldwide && (postal || report.matches.empty())){
        auto more=download(L"nominatim.openstreetmap.org",wstring(L"/search?format=jsonv2&addressdetails=1&limit=40&accept-language=")+
                           locales[size_t(language)].code+L"&q="+encoded(city),false,nullptr,0,true);
        auto wide=parseWorldwide(more,postal);
        if(!wide.matches.empty()){
            for(auto& p:report.matches)
                if(std::none_of(wide.matches.begin(),wide.matches.end(),[&](const Place& o){return o.name==p.name && o.region==p.region;}))wide.matches.push_back(p);
            report=std::move(wide);
        }
        if(body.empty() && more.empty())return {{},{},L"Search failed. Check your internet connection."};
    }else if(body.empty())return {{},{},L"Search failed. Check your internet connection."};
    if(report.matches.size()>25)report.matches.resize(25);
    if(report.matches.empty())report.error=postal?L"No match. Add the country, or type the town.":L"No match. Try a city and country code.";
    return report;
}
HomeNames homeNames(const Place& home,const wstring& language){
    auto body=download(L"geocoding-api.open-meteo.com",L"/v1/search?count=20&language="+language+L"&name="+encoded(home.name),false,nullptr,0,true);
    Json obj;
    HomeNames out;
    double nearest=6;
    if(!picojson::parse(obj,body).empty() || !obj.is<picojson::object>() || !obj.get("results").is<picojson::array>())return out;
    for(const auto& hit:obj.get("results").get<picojson::array>()){
        if(!hit.is<picojson::object>())continue;
        const auto miles=distanceMiles(home.lat,home.lon,num(hit,"latitude",999),num(hit,"longitude",999));
        if(!(miles<nearest))continue;
        nearest=miles;
        out={str(hit,"name"),str(hit,"admin2"),str(hit,"admin1"),str(hit,"country")};
    }
    return out;
}
Report forecast(Place p){
    wstring path=format(L"/v1/forecast?latitude=%.4f&longitude=%.4f",p.lat,p.lon);
    path+=L"&current=temperature_2m,weather_code,apparent_temperature,relative_humidity_2m,wind_speed_10m,wind_direction_10m,wind_gusts_10m"
          L"&hourly=temperature_2m,precipitation_probability,weather_code&forecast_hours=24"
          L"&daily=weather_code,temperature_2m_min,temperature_2m_max,precipitation_probability_max,sunrise,sunset,uv_index_max&timezone=auto&forecast_days=7";
    return parseWeather(download(L"api.open-meteo.com",path));
}
void applyWeather(Sample& out,const WeatherData& data,const Config& c,Tick utc){
    auto& r=out[Weather];
    r={};out.week.clear();out.cachedWeek=false;out.weatherCode=-1;out.forecast.reset();
    if(!c.wantsWeather() || !data.fetched || utc<data.fetched)return;
    const auto age=utc-data.fetched;
    if(c.on(Weekly) && age<24*WeatherCache::hour){
        out.week=data.days;
        out.cachedWeek=age>=WeatherCache::hour;
    }
    if(!c.on(Weather)||age>=2*WeatherCache::hour)return;
    r.title=L"WEATHER";r.shortName=L"WX";
    out.weatherCode=data.currentCode;
    {
        auto copy=std::make_shared<WeatherData>(data);
        copy->source.clear();out.forecast=std::move(copy);
    }
    r.value=c.degrees(data.temp);r.digits=std::to_wstring(int(r.value));
    r.unit=c.temperatureUnit();
    r.detail=data.sky;
    if(age>=WeatherCache::hour)r.detail=format(c.tr(L"OLD %llum"),age/60);
    r.note=format(L"%d° / %d°",c.degrees(data.low),c.degrees(data.high));
    if(data.rain>=0)r.note+=format(L"   %d%%",data.rain);
}
}
