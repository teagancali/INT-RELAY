#pragma once
#include "version.h"
#ifdef __APPLE__
#include "macos-platform.hpp"
#else
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define _WIN32_WINNT 0x0A00
#include <atomic>
#include <winsock2.h>
#include <windows.h>
#endif
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <bitset>
#include <map>
#include <deque>
#include <memory>
#include <optional>
#include <random>
#include <string>
#include <vector>

namespace hud {
using std::wstring;
using std::vector;
using Tick = ULONGLONG;

template<typename... Args> wstring format(const wchar_t* pattern, Args... args) {
    wchar_t buf[256]{};
    swprintf(buf, 256, pattern, args...);
    return buf;
}

// How every clock on screen reads. Set from the settings; UTC stays 24-hour.
inline std::atomic<bool> twelveHour{true};
inline wstring clockText(int hour,int minute,int second=-1){
    if(!twelveHour)return second<0?format(L"%02d:%02d",hour,minute):format(L"%02d:%02d:%02d",hour,minute,second);
    const int h=hour%12?hour%12:12;
    const wchar_t* half=hour<12?L"AM":L"PM";
    return second<0?format(L"%d:%02d %ls",h,minute,half):format(L"%d:%02d:%02d %ls",h,minute,second,half);
}
// "HH:MM:SS" or "h:MM:SS PM" without the seconds.
inline wstring withoutSeconds(wstring time){
    const auto colon=time.rfind(L':');
    if(colon!=wstring::npos)time.erase(colon,3);
    return time;
}

enum Metric { Cpu, Ram, Disk, Rx, Tx, Gpu, Battery, Processes, Audio, Idle, Clock, Uptime, Weather, SystemInfo, Weekly, Aircraft, Satellites, LocalDate, Temperatures, Fans, Adapter, Marine, Count,
    Repeater, Broadcast, RadioWx, HF, Aprs, Towers, HamPass, SpaceWx, Quakes, Fires, Wildfires, Lightning, AirQuality, Radar, Volcano, Ocean, Tides, Alerts, Radiation, Iss, Moon, Sun, Planets, Asteroids, Meteors, TrainsSky, Daylight, Reentry, Voyager, Dsn, Juno, CrewStations, StarChart, Vram, GpuWatts, CpuWatts, DiskIO, Health, Latency, Connectivity, TopApps, Spectrum, BatteryLife, LocalAI, Ups, TotalQuakes, TotalPlanes, TotalSats, Outages, Cables, PowerGrid, Renewables, Water, Rail, Road, Snow, Pressure, Stations, Metar, Zulu, Julian, GpsWeek, Sidereal, Locator, Declination, Position, Antipode, WorldTime, EventLog, PcPower, EnergyUse, GenerationMix, GridCapacity, GridForecast, Plants, SolarPotential, FlightRestrictions, Parks, PollutionMap, Orbitals,
    RoadCameras,Chokepoints,AirEmergency,Disasters,NaturalEvents,Economies,WorldNews,LocalNews,ConflictNews,CyberNews,Roads,GoogleNews,Odds, EndMetric,
    // Non-sensor rows in Readings. Keep outside the sampled metric arrays.
    LaunchBar, MusicBar, MeterBar, GraphBar, ReadingEnd };
constexpr unsigned bit(Metric m) { return m<Count?1u << m:0; }
// Map-only switches never occupy a widget card or a rotation lock.
constexpr bool mapOnly(Metric id){return id==RoadCameras || id==Roads;}
constexpr bool extra(Metric id){return id>Count && id<EndMetric;}
// Default followed by the Readings categories in their display order.
enum Mode {AllMode,SystemMode,HardwareMode,NetworkMode,TrafficMode,RadioMode,SpaceMode,
    EnvironmentMode,TimeMode,InfrastructureMode,NewsMode,ModeCount};
inline constexpr const wchar_t* modes[]{L"Default",L"System",L"Hardware",L"Network",L"Traffic",
    L"Radio",L"Space",L"Environment",L"Time and place",L"Infrastructure",L"News"};
static_assert(std::size(modes)==ModeCount);
enum Group {RadioGroup,SpaceGroup,EarthGroup,HardwareGroup,TimeGroup,InfrastructureGroup,NetworkGroup,TrafficGroup,NewsGroup,GroupCount};
inline constexpr Mode groupModes[]{RadioMode,SpaceMode,EnvironmentMode,HardwareMode,TimeMode,InfrastructureMode,NetworkMode,TrafficMode,NewsMode};
static_assert(std::size(groupModes)==GroupCount);
struct Channel {Metric id;const wchar_t* name; Metric feed; Group group;const wchar_t* source;unsigned seconds;};
inline constexpr Channel channels[]{
    {Repeater,L"HAM repeaters",Repeater,RadioGroup,L"HearHam + CSV",86400},
    {Broadcast,L"AM / FM radio",Broadcast,RadioGroup,L"FCC / HIFLD USA",86400},
    {RadioWx,L"Weather radio",RadioWx,RadioGroup,L"NOAA NWR USA",86400},
    {HF,L"HF propagation",HF,RadioGroup,L"N0NBH • HamQSL",1800},
    {Aprs,L"APRS traffic",Aprs,RadioGroup,L"APRS World / IS / CSV",300},
    {Towers,L"Cell towers",Towers,RadioGroup,L"HIFLD USA",86400},
    {HamPass,L"Amateur passes",Iss,RadioGroup,L"CelesTrak / AMSAT",1800},
    {SpaceWx,L"Solar activity",SpaceWx,SpaceGroup,L"NOAA SWPC",900},
    {Quakes,L"Earthquakes",Quakes,EarthGroup,L"USGS • 24H",300},
    {Fires,L"Fire hotspots",Fires,EarthGroup,L"NASA FIRMS",3600},
    {Wildfires,L"Active fires",Wildfires,EarthGroup,L"NIFC • WFIGS",1800},
    {Lightning,L"Lightning",Lightning,EarthGroup,L"WxAlerts • GLM",300},
    {AirQuality,L"Air quality",AirQuality,EarthGroup,L"CAMS / Open-Meteo",3600},
    {Radar,L"Weather radar",Radar,EarthGroup,L"RainViewer",300},
    {Volcano,L"Volcanoes",Volcano,EarthGroup,L"USGS HANS",3600},
    {Ocean,L"Ocean buoys",Ocean,EarthGroup,L"NOAA NDBC",3600},
    {Tides,L"Tides",Tides,EarthGroup,L"NOAA CO-OPS",21600},
    {Alerts,L"Weather alerts",Alerts,EarthGroup,L"NWS USA",600},
    {Radiation,L"Radiation",Radiation,EarthGroup,L"BfS Germany / CSV",3600},
    {Iss,L"ISS visibility",Iss,SpaceGroup,L"CelesTrak / SGP4",1800},
    {Moon,L"Moon",Moon,SpaceGroup,L"Astronomy Engine",300},
    {Sun,L"Sun",Moon,SpaceGroup,L"Astronomy Engine",300},
    {Planets,L"Planets",Moon,SpaceGroup,L"Astronomy Engine",300},
    {Asteroids,L"Asteroids",Asteroids,SpaceGroup,L"NASA JPL CAD",21600},
    {Meteors,L"Meteor showers",Moon,SpaceGroup,L"IMO • estimate",300},
    {TrainsSky,L"Starlink trains",Iss,SpaceGroup,L"CelesTrak / SGP4",1800},
    {Daylight,L"Day and night",Moon,SpaceGroup,L"Natural Earth",300},
    {Reentry,L"Reentries",Reentry,SpaceGroup,L"SIS / CSV",21600},
    {Voyager,L"Voyager",Voyager,SpaceGroup,L"NASA JPL Horizons",86400},
    {Dsn,L"Deep Space Network",Dsn,SpaceGroup,L"NASA / JPL",300},
    {Juno,L"Juno dashboard",Juno,SpaceGroup,L"NASA / JPL",86400},
    {CrewStations,L"Space stations",CrewStations,SpaceGroup,L"CelesTrak / SGP4",1},
    {StarChart,L"Star chart",StarChart,SpaceGroup,L"Astronomy Engine / D3-Celestial",60},
#ifdef __APPLE__
    {Vram,L"GPU memory",Vram,HardwareGroup,L"Mac",2},
#else
    {Vram,L"GPU memory",Vram,HardwareGroup,L"Windows / NVML",2},
#endif
    {GpuWatts,L"GPU power",Vram,InfrastructureGroup,L"NVML / WMI",2},
    {CpuWatts,L"CPU power",Vram,InfrastructureGroup,L"Hardware Monitor",2},
#ifdef __APPLE__
    {DiskIO,L"Disk activity",Vram,HardwareGroup,L"macOS",2},
#else
    {DiskIO,L"Disk activity",Vram,HardwareGroup,L"Windows PDH",2},
#endif
#ifdef __APPLE__
    {Health,L"Drive health",Health,HardwareGroup,L"macOS",3600},
#else
    {Health,L"Drive health",Health,HardwareGroup,L"Windows storage",3600},
#endif
    {Latency,L"Network latency",Latency,HardwareGroup,L"ICMP • 1.1.1.1",15},
#ifdef __APPLE__
    {Connectivity,L"Connectivity",Vram,HardwareGroup,L"macOS",2},
#else
    {Connectivity,L"Connectivity",Vram,HardwareGroup,L"Windows NLM",2},
#endif
#ifdef __APPLE__
    {TopApps,L"Top processes",TopApps,HardwareGroup,L"macOS",5},
#else
    {TopApps,L"Top processes",TopApps,HardwareGroup,L"Windows",5},
#endif
    {Spectrum,L"Audio spectrum",Spectrum,HardwareGroup,L"WASAPI • FFT",1},
#ifdef __APPLE__
    {BatteryLife,L"Battery health",Health,InfrastructureGroup,L"macOS",3600},
#else
    {BatteryLife,L"Battery health",Health,InfrastructureGroup,L"Windows battery",3600},
#endif
    {LocalAI,L"Local inference",LocalAI,HardwareGroup,L"Ollama / ComfyUI",10},
    {Ups,L"UPS telemetry",Ups,InfrastructureGroup,L"NUT / Windows",60},
    {TotalQuakes,L"Quake count",Quakes,EarthGroup,L"USGS • 24H",300},
    {TotalPlanes,L"World flights",TotalPlanes,TrafficGroup,L"adsb.lol",900},
    {TotalSats,L"Above horizon",Iss,SpaceGroup,L"CelesTrak",1800},
    {Outages,L"Internet outages",Outages,NetworkGroup,L"IODA",1800},
    {Cables,L"Subsea cables",Cables,NetworkGroup,L"TeleGeography",86400},
    {PowerGrid,L"Grid load",PowerGrid,InfrastructureGroup,L"California ISO",900},
    {Renewables,L"Renewables",PowerGrid,InfrastructureGroup,L"California ISO",900},
    {Water,L"Reservoirs",Water,InfrastructureGroup,L"California DWR",21600},
    {Rail,L"Trains",Rail,TrafficGroup,L"Amtraker / Fintraffic",300},
    {Road,L"Highway incidents",Road,TrafficGroup,L"CHP / DriveBC",600},
    {Snow,L"Snowpack",Snow,EarthGroup,L"Open-Meteo",3600},
    {Pressure,L"Air pressure",Snow,EarthGroup,L"Open-Meteo",3600},
    {Stations,L"Weather stations",Metar,EarthGroup,L"NOAA AWC",1800},
    {Metar,L"Airport weather",Metar,EarthGroup,L"NOAA METAR",1800},
#ifdef __APPLE__
    {Zulu,L"24-hour clock",Zulu,TimeGroup,L"macOS",1},
#else
    {Zulu,L"24-hour clock",Zulu,TimeGroup,L"Windows",1},
#endif
    {Julian,L"Julian date",Zulu,TimeGroup,L"UTC",1},
    {GpsWeek,L"GPS week",Zulu,TimeGroup,L"GPS",1},
    {Sidereal,L"Sidereal time",Zulu,TimeGroup,L"LST",1},
    {Locator,L"Grid locator",Zulu,TimeGroup,L"Maidenhead",1},
    {Declination,L"Magnetic north",Zulu,TimeGroup,L"WMM 2025",1},
    {Position,L"Coordinates",Zulu,TimeGroup,L"WGS84",1},
    {Antipode,L"Antipode",Zulu,TimeGroup,L"Great circle",1},
#ifdef __APPLE__
    {WorldTime,L"World clocks",Zulu,TimeGroup,L"Time zones",1},
#else
    {WorldTime,L"World clocks",Zulu,TimeGroup,L"Windows zones",1},
#endif
    {EventLog,L"Event history",EventLog,TimeGroup,L"HUD",1},
#ifdef __APPLE__
    {PcPower,L"Mac power",Vram,InfrastructureGroup,L"Mac sensors",2},
#else
    {PcPower,L"PC power",Vram,InfrastructureGroup,L"PC sensors",2},
#endif
    {EnergyUse,L"Energy consumption",Vram,InfrastructureGroup,L"Sampled power",2},
    {GenerationMix,L"Generation mix",PowerGrid,InfrastructureGroup,L"California ISO",900},
    {GridCapacity,L"Grid capacity",PowerGrid,InfrastructureGroup,L"California ISO",900},
    {GridForecast,L"Grid forecast",PowerGrid,InfrastructureGroup,L"California ISO",900},
    {Plants,L"Power plants",Plants,InfrastructureGroup,L"WRI 2021",86400},
    {SolarPotential,L"Solar potential",Snow,InfrastructureGroup,L"Open-Meteo",3600},
    {FlightRestrictions,L"Flight restrictions",FlightRestrictions,TrafficGroup,L"FAA TFR",300},
    {Parks,L"Parks",Parks,EarthGroup,L"OpenStreetMap",86400},
    {PollutionMap,L"Air pollution map",PollutionMap,EarthGroup,L"CAMS / Open-Meteo",3600},
    {Orbitals,L"Orbitals",CrewStations,SpaceGroup,L"CelesTrak / SGP4",1},
    {RoadCameras,L"Traffic cams",RoadCameras,TrafficGroup,L"Caltrans",3600},
    {Chokepoints,L"Maritime chokepoints",Chokepoints,TrafficGroup,L"IMF PortWatch",86400},
    {AirEmergency,L"Aircraft emergencies",AirEmergency,TrafficGroup,L"adsb.lol",300},
    {Disasters,L"Global disasters",Disasters,EarthGroup,L"GDACS",900},
    {NaturalEvents,L"Natural events",NaturalEvents,EarthGroup,L"NASA EONET",1800},
    {Economies,L"National economies",Economies,InfrastructureGroup,L"World Bank",86400},
    {WorldNews,L"World headlines",WorldNews,NewsGroup,L"News RSS",600},
    {LocalNews,L"Local news",LocalNews,NewsGroup,L"Local RSS",600},
    {ConflictNews,L"Conflict reports",ConflictNews,NewsGroup,L"News RSS",600},
    {CyberNews,L"Cyber incidents",CyberNews,NewsGroup,L"Security RSS",900},
    {Roads,L"Roads",Roads,TrafficGroup,L"Natural Earth / OpenFreeMap",86400},
    {GoogleNews,L"Google News",GoogleNews,NewsGroup,L"Google News RSS",600},
    {Odds,L"Prediction odds",Odds,InfrastructureGroup,L"Polymarket",300},
};
static_assert(std::size(channels)==EndMetric-Count-1);
constexpr const Channel& channel(Metric id){return channels[int(id)-Count-1];}
using Channels=std::bitset<EndMetric>;
using ReadingSet=std::bitset<ReadingEnd>;
constexpr bool compactInstrument(Metric id){
    switch(id){
        case Antipode:case Position:case Locator:case Julian:case Sidereal:case GpsWeek:
        case Vram:case CpuWatts:case GpuWatts:case DiskIO:case Latency:case Connectivity:return true;
        default:return false;
    }
}
constexpr Metric barGroup(Metric id){
    if(id==LocalDate || id==Uptime)return Clock;
    if(id==Fans)return Temperatures;
    return id;
}
const wchar_t* readingName(Metric id);
Channels defaultChannels();
bool inMode(Mode mode,Metric id);
constexpr unsigned defaults = (1u<<Count)-1;
constexpr COLORREF orange = RGB(255,135,28);
constexpr int scales[]{75,90,100,110,125,130,150,175,200};
constexpr int defaultScale=125; // 400 logical pixels for the desktop widget.
constexpr int defaultSaverScale=150; // 480 pixels for each screen saver panel.
constexpr int maxGrid=10;
constexpr int originalSwitchSeconds=4; // Average of the original 3–5 second grid timer.
constexpr int switchIntervals[]{originalSwitchSeconds,5,10,15,20,30,45,60,120,300};
constexpr int defaultSwitchSeconds=20;
constexpr int launchRadii[]{100,250,500,750,1000,2000};
constexpr const wchar_t* names[Count]{
    L"CPU load", L"Memory", L"Local drives", L"Download", L"Upload", L"GPU load",
#ifdef __APPLE__
    L"Battery", L"Processes", L"Volume", L"Idle time", L"Local clock", L"Uptime", L"Weather", L"System info", L"Weekly forecast", L"Flight grid", L"Satellite grid", L"Date", L"Temperatures", L"Fan speeds", L"Network adapter", L"Marine traffic"
#else
    L"Battery", L"Processes", L"Volume", L"Idle time", L"Local clock", L"Uptime", L"Weather", L"System info", L"Weekly forecast", L"Flight grid", L"Satellite grid", L"Date", L"PC temperatures", L"Fan speeds", L"Network adapter", L"Marine traffic"
#endif
};
constexpr const wchar_t* corners[]{L"Top left",L"Top right",L"Bottom left",L"Bottom right"};

enum class Language { English, Japanese, Korean, Chinese, Spanish, German, French };
struct Locale { const wchar_t *code, *name, *font; };
inline constexpr Locale locales[]{
    {L"en",L"English",L"Segoe UI"}, {L"ja",L"日本語",L"Yu Gothic UI"},
    {L"ko",L"한국어",L"Malgun Gothic"}, {L"zh",L"简体中文",L"Microsoft YaHei UI"},
    {L"es",L"Español",L"Segoe UI"}, {L"de",L"Deutsch",L"Segoe UI"}, {L"fr",L"Français",L"Segoe UI"}
};
Language languageFromCode(const wstring& code);

struct Place {
    wstring name;
    double lat=0, lon=0;
    wstring region{};
    bool valid() const {
        return !name.empty() && std::abs(lat)<=90 && std::abs(lon)<=180;
    }
};
// Screen saver colors use the frame buffer's 0xRRGGBB order.
struct SaverStyle {
    struct Text {wstring font;float size;uint32_t color;};
    Text clock{L"seven-segment",1,0xf42922},utc{L"seven-segment",1,0xff342b},
         labels{L"Bahnschrift",1,0xff6f5f};
    uint32_t background=0;
    COLORREF backdrop() const {return RGB(background>>16,background>>8,background);}
};

// Skin indices are local to this run. Only the stable filename is persisted.
struct Skin {
    static constexpr size_t Default=0,Evangelion=1,Polar=2,Techtronic=3,FrutigerAero=4,Amp=5,Jet=6,Quasar=7;
    enum Ink {Primary,Paper,Guide,Signal,Dark,InkCount};
    enum Face {Title,Display,Body,Digits,Serif,FaceCount};
    enum Arrangement {Stack,Track,Vector,Orbit,Levels,Plate,Forecast};
    // Each orientation may use a different arrangement without a new timer.
    std::array<std::array<Arrangement,2>,EndMetric> layouts{};
    enum Layer {PanelArt,SideArt,BarArt,ReadoutArt,PlotArt,LayerCount};
    struct Mark {
        enum Shape {Line,Polygon,Ellipse,Rectangle} shape=Line;
        vector<float> points;
        Ink ink=Primary;
        float stroke=1,opacity=1;
        enum Motion {Still,Sweep,Pulse,Blink} motion=Still;
        int period=6,offset=0;
        bool alternate=false;
    };
    struct Field {
        float x,y,width,size;
        Face font;
        Ink ink;
        int align;
    };
    struct Cell {
        Field caption{},value{},suffix{};
        vector<Mark> art;
        float dialX=0,dialY=0,radius=0;
    };
    struct Block {
        vector<Mark> art;
        // Match by the English field key, even when the visible label is localized.
        vector<std::pair<wstring,Cell>> cells;
    };
    std::map<Metric,Block> blocks;
    bool tacticalMap=false,terminal=false,aero=false,amp=false,scope=false,quasar=false;
    SaverStyle screensaver;
    wstring key=L"default",name=L"Default";
    COLORREF colors[InkCount]={orange,RGB(255,231,164),RGB(110,242,186),RGB(181,220,255),RGB(23,9,2)};
    wstring fonts[FaceCount]={L"Arial Narrow",L"Impact",L"Bahnschrift",L"Consolas",L"Times New Roman"};
    vector<Mark> art[LayerCount];
    Field title{8,14,100,16,Title,Primary,0},number{8,83,120,82,Display,Paper,1},
          unit{132,103,47,22,Title,Primary,2},caption{3,6,85,11,Title,Primary,0},
          value{2,24,63,22,Digits,Paper,0},suffix{65,26,26,11,Digits,Guide,2};
};
const vector<Skin>& skins();
bool parseSkin(const std::string& json,Skin& skin);

// Compact panels keep their original limit. Only the full map is adjustable.
constexpr size_t mapHighlightLimit=8, mapFeedLimit=64;
constexpr int maxDensity=512, defaultDensity=maxDensity;
inline constexpr int homeMapMiles=25, detailMapMiles=30;
// The second half of the name, in the cyan of the icon's radio waves. Night
// colors keep it darker than the first half.
inline constexpr COLORREF brandCyan=RGB(86,210,245);
// Town names show on a close map, and over Israel from much further out, since
// the whole country fits inside a view that elsewhere would be a region.
inline bool namesTowns(double lat,double lon,double miles){
    return miles<=detailMapMiles || (miles<=150 && lat>29.3 && lat<33.5 && lon>34.1 && lon<36);
}
inline constexpr int defaultReportMinutes=24*60,maxReportMinutes=72*60;
inline constexpr int reportMinutes[]{5,15,30,60,180,360,720,defaultReportMinutes,48*60,maxReportMinutes};
constexpr Tick mapLifetime=60ull*maxReportMinutes;
constexpr Tick searchLifetime=48*3600,marineLifetime=3600;
constexpr bool trackedVehicle(Metric id){return id==Marine || id==Aircraft || id==Rail;}
constexpr bool datedReport(Metric id){
    // Only observation times. A launch, restriction or timetable can
    // contain a future date. Catalog and orbital layers are independent.
    return trackedVehicle(id) || id==Quakes || id==Lightning || id==Fires || id==Wildfires ||
           id==Stations || id==Metar || id==Ocean || id==Radiation || id==Outages || id==Road;
}
// Screen-space buckets on the same azimuthal projection as the map.
// The final bucket is outside the visible rectangle.
// Custom build: the World view is a flat map with a fixed center, so the whole
// planet fits. Closer views keep the round-distance map around their center.
struct WorldMap {
    static constexpr double widest=2000; // Where the round map ends, in miles from center to top.
    static constexpr double degree=69.0933,squeeze=.70710678; // Miles. True to scale at 45 degrees.
    static constexpr double lat=12,lon=0;
    static constexpr double east(double longitude){return (longitude-lon)*degree*squeeze;}
    static constexpr double north(double latitude){return (latitude-lat)*degree;}
    static double height(double aspect){return std::clamp(180*degree*squeeze/std::max(.1,aspect),widest+300,6218.);}
};
// What a view is about, which decides whose headlines lead on it.
enum class MapScope {Local,National,World};
inline bool inUnitedStates(double lat,double lon){
    return (lat>24.4 && lat<49.4 && lon>-125 && lon<-66.9) || (lat>51 && lat<71.5 && lon>-170 && lon<-141) ||
           (lat>18.8 && lat<22.4 && lon>-160.5 && lon<-154.7);
}
inline MapScope mapScope(double lat,double lon,double miles){
    if(miles<=300)return MapScope::Local;
    return miles<=WorldMap::widest && inUnitedStates(lat,lon)?MapScope::National:MapScope::World;
}
struct MapArea {
    static constexpr unsigned columns=11,rows=9,outside=columns*rows;
    size_t limit;
    double width,height;
    bool world=false;
    unsigned worldCell(double miles,double bearing)const;
    MapArea(size_t n=0,double w=0,double h=0):limit(n),width(w),height(h){}
    operator size_t()const{return limit;}
    unsigned cell(double x,double y)const{
        if(!(width>0 && height>0 && std::abs(x)<=width && std::abs(y)<=height))return outside;
        auto col=std::min(columns-1,unsigned((1+x/width)*columns*.5));
        auto row=std::min(rows-1,unsigned((1+y/height)*rows*.5));
        return row*columns+col;
    }
    unsigned polar(double miles,double bearing)const{
        if(world)return worldCell(miles,bearing);
        double a=bearing*0.017453292519943295;
        return cell(miles*std::sin(a),miles*std::cos(a));
    }
    // Vary ties between sessions, never between frames.
    static unsigned shuffle(unsigned x){
        x^=GetCurrentProcessId();x^=x>>16;x*=0x7feb352du;
        x^=x>>15;x*=0x846ca68bu;return x^(x>>16);
    }
    // Input is in priority order. One per occupied cell before seconds,
    // with spare capacity going back to the areas that still have data.
    template<class T,class Cell> static void spread(vector<T>& sorted,Cell cellOf){
        std::array<unsigned,outside+1> counts{};
        vector<std::pair<uint64_t,T>> rounds;
        rounds.reserve(sorted.size());
        for(auto& item:sorted){
            auto cell=cellOf(item);
            uint64_t round=cell==outside?unsigned(sorted.size()):counts[cell]++;
            rounds.emplace_back((round<<32)|shuffle(cell),std::move(item));
        }
        std::stable_sort(rounds.begin(),rounds.end(),[](auto& a,auto& b){return a.first<b.first;});
        for(size_t i=0;i<sorted.size();++i)sorted[i]=std::move(rounds[i].second);
    }
};

// Custom build: what the watch board looks for, and what people draw on the map.
enum class WatchWhat {Military,Tankers,Recon,Airlift,Combat,Airspace,Jamming,Internet,Quakes,Weather,Headlines,BigStory,NewAirspace,Count};
enum WatchAction {ColourOnly,PlaySoundTone,ShowPopup,ShowOnMap,WatchActions};
struct WatchSpot {
    wstring name;
    double lat=0,lon=0;
    bool box=false; // A drawn area rather than a distance from a point.
    double south=0,west=0,north=0,east=0;
};
struct WatchRule {int what=int(WatchWhat::Tankers),miles=300,atLeast=5,action=ColourOnly;wstring word;WatchSpot spot;};
struct WatchBox {WatchSpot spot;long samples=0;double mean=0,spread=0;Tick since=0,sampled=0;};
struct DrawnArea {wstring name;vector<std::pair<float,float>> points;}; // Latitude, longitude.
struct MapNote {float lat=0,lon=0;wstring text;};

// Custom build: what the OSINTwire reads. One public X list comes with the app;
// the number leads to whoever keeps the list.
inline constexpr const wchar_t* houseList=L"2009217441419939863";
struct PostSource {wstring address;bool on=true;}; // A list's number, or a feed's https address.
inline constexpr size_t maxSources=8; // Of one's own, beside these.
// Reporting on defence and open sources, each a switch that starts off.
struct SuggestedSource {const wchar_t* name;const wchar_t* address;};
inline constexpr SuggestedSource suggestedSources[]{
    {L"The War Zone",L"https://www.twz.com/feed"},
    {L"USNI News",L"https://news.usni.org/feed"},
    {L"Breaking Defense",L"https://breakingdefense.com/feed/"},
    {L"Naval News",L"https://www.navalnews.com/feed/"},
    {L"The Aviationist",L"https://theaviationist.com/feed/"},
    {L"Bellingcat.com",L"https://www.bellingcat.com/feed/"},
    {L"War Department",L"https://www.war.gov/DesktopModules/ArticleCS/RSS.ashx?ContentType=1&Site=945&max=20"},
    {L"State Dept. Travel",L"https://travel.state.gov/_res/rss/TAsTWs.xml"},
};
inline bool suggestedSource(const wstring& address){
    for(const auto& s:suggestedSources)if(address==s.address)return true;
    return false;
}
// The address for what was typed or pasted; empty, and why, for anything else.
wstring sourceAddress(const wstring& typed,wstring* why=nullptr);
wstring sourceName(const wstring& address);
// Adds one, or turns it back on. False when there is no room.
bool addSource(struct Config& c,const wstring& address);

// Custom build: news feeds and map places the user can edit.
struct NewsFeed {
    enum Topic {Local,Cyber,World,Conflict,TopicCount};
    wstring name,url;
    int topic=Local;
    bool on=true;
    Place area{}; // Where a local feed applies.
    // Feeds the app chose for the home base. They follow it when it moves.
    enum Kind {Added,Guess,Town,Wide};
    int home=Added;
    static vector<NewsFeed> defaults();
};
std::string downloadUserFeed(const wstring& host,const wstring& path);
// What a place, its district, region and country are called in one language.
struct HomeNames {wstring name,district,region,country;};
HomeNames homeNames(const Place& home,const wstring& language);
NewsFeed cityFeed(const Place& home);
// Local news for any town. Empty when the services did not answer.
vector<NewsFeed> homeFeeds(Place home);
// Dated stories at an address, or -1 when it cannot be read as a feed.
int countStories(const wstring& url);
struct SavedPlace {Place place;double miles=60;};

struct DisplayOptions {
    size_t skin=Skin::Default;
    const Skin* theme() const {return skin && skin<skins().size()?&skins()[skin]:nullptr;}
    const Skin& selectedSkin() const {
        const auto& list=skins();
        return list[skin<list.size()?skin:Skin::Default];
    }
    const SaverStyle& saverStyle() const {return selectedSkin().screensaver;}
    COLORREF skinPrimary() const {return selectedSkin().colors[Skin::Primary];}
    COLORREF color=orange;
    int brightness=100,scale=defaultScale,switchSeconds=defaultSwitchSeconds;
    bool shuffle=false,animate=true,fullMap=false;
    // The screen saver as the Dashboard, on a layout of its own if one is
    // named. The widget uses the name only for which readings it shows.
    bool dashboard=false,clocks=true;
    wstring layout;
    wstring monitor;
    int mapHighlights=int(mapHighlightLimit);
    size_t mapStopLimit() const {return size_t(std::clamp(mapHighlights,1,int(mapFeedLimit)));}
};

struct Config : DisplayOptions {
    // The widget keeps the native Default renderer. Use Quasar on the wall.
    DisplayOptions screenSaver=[]{
        DisplayOptions style;
        style.scale=defaultSaverScale;
        style.skin=Skin::Quasar;
        style.color=style.skinPrimary();
        style.dashboard=true;
        return style;
    }();
    // Share readings and location. Only presentation changes on entering the saver.
    Config saverView() const {
        auto view=active();
        static_cast<DisplayOptions&>(view)=screenSaver;
        return view;
    }
    unsigned mask=defaults;
    Channels enabled=defaultChannels();
    ReadingSet locks;
    bool readingOn(Metric id) const;
    void setReading(Metric id,bool value);
    // The map keeps a list of sources of its own, apart from the Dashboard's.
    struct Sources {unsigned mask=0;Channels enabled;bool launches=false;} mapList;
    bool mapOwn=false; // Until then the map follows the Dashboard.
    bool clock24=false;
    void useClockStyle() const {twelveHour=!clock24 && !useUtc;}
    void splitMap(){if(!mapOwn){mapList={mask,enabled,launches};mapOwn=true;}}
    Config forMap() const; // A copy that reads as the map does.
    bool mapReadingOn(Metric id) const;
    void keepMap(const Config& list); // Store a changed copy as the map's.
    bool wideReading(Metric id) const;
    bool toggleLock(Metric id,int cells,int bars);
    bool graph=true,meter=true,launches=true,nowPlaying=true,publicIp=false;
    Language language=Language::English;
    const Locale& locale() const {return locales[size_t(language)];}
    const wchar_t* tr(const wchar_t* key) const;
    wstring tr(const wstring& key) const {return tr(key.c_str());}
    Mode mode=AllMode;
    void selectMode(Mode next);
    void limitToCategory();
    bool tones=false,priority=true,useUtc=false,alertsOnly=false;
    SYSTEMTIME displayTime(Tick utc) const;
    wstring timeLabel(Tick utc,bool date=false) const;
    const wchar_t* zoneLabel() const {return useUtc?L"UTC":tr(L"LOCAL");}
    unsigned radioModes=15,radioBands=7;
    Config active() const;
    bool anyReading() const {return mask || enabled.any() || launches || nowPlaying || graph || meter;}
    void setAllReadings(bool on);
    int corner=0,margin=20,columns=1,rows=1;
    bool fahrenheit=true;
    bool windowed=true,windowMaximized=false;
    int windowWidth=1400,windowHeight=866; // Device-independent pixels, excluding maximization.
    static constexpr int defaultRail=240,defaultInfo=236;
    int railWidth=defaultRail; // The menu on the left.
    int infoWidth=defaultInfo,infoHeight=0; // The box over the map. Zero grows with its content.
    static constexpr int defaultLog=352;
    int logWidth=defaultLog,logRows=0; // The event history over the map. Zero rows follows the window.
    bool mapInfo=true;
    bool worldStrip=false; // The world's clocks along the top of the Dashboard.
    int windowDensity=defaultDensity;
    int panelDensity=0; // The Readings page. Zero until it was first used.
    bool topography=true,waterways=true; // Window map layers, independent of widget readings.
    int windowMinutes=defaultReportMinutes;
    Tick reportAge()const{return 60ull*std::clamp(windowMinutes,5,maxReportMinutes);}
    // Offsets are relative to the saved monitor's usable area, in DIPs.
    wstring windowDisplay;
    int windowLeft=0,windowTop=0;
    unsigned windowGroups=0;
    // Custom build options.
    bool openReadings=false,panelsLocked=false,blackMap=false,tidyMap=false,mapLog=true;
    bool militaryMap=false; // The Map page shows only military and government aircraft.
    bool jammingMap=false;  // Shade the map where aircraft report poor navigation.
    bool globeDrawn=false;  // The spinning globe shows the drawn map, not the satellite picture.
    int watchSetup=0;       // 0 not chosen, 1 switches, 2 sentences, 3 places.
    WatchSpot watchSpot;    // Where the switches look.
    int watchMiles=300,watchMilitaryAt=5,watchAction=ColourOnly;
    unsigned watchSwitches=0;
    vector<WatchRule> watchRules;
    vector<WatchBox> watchBoxes;
    vector<DrawnArea> drawings;
    vector<MapNote> notes;
    bool satelliteImage=false; // Yesterday's picture under the map.
    int toolX=0,toolY=0; // Where the map toolbox sits, in thousandths of the room for it.
    bool aiEnabled=true,aiNews=true; // Use the AI model if installed, and summarise news with it.
    bool storyIndex=false; // The FairGazette index beside the named outlets.
    bool openNews=false; // The News page was the last one open.
    wstring wireOff; // Its feeds that are switched off, one address on each line.
    bool nightMode=false,nightAuto=false,nightRed=false;
    bool widgetOff=false; // No way into the widget but the switch in Settings.
    // The Polymarket widget: whether it is out, and where it was left.
    bool oddsWidget=false,oddsOnTop=false;
    int oddsX=-32768,oddsY=-32768,oddsW=0,oddsH=0;
    // The desktop widget, once dragged: its place (-32768 keeps to the
    // corner), a tile size of its own (0 follows Settings), and the lock that
    // lets clicks pass through it.
    int widgetX=-32768,widgetY=-32768,widgetScale=0;
    bool widgetLocked=false;
    // Breaking events. One bit for each kind in breaking.hpp; on from the start.
    unsigned alertKinds=(1u<<0)|(1u<<1)|(1u<<2)|(1u<<3)|(1u<<5)|(1u<<7)|(1u<<8);
    bool mute=false;                       // No sound at all, whatever else is set.
    bool alertSound=true,alertQuiet=false; // Quiet: no sound or pop-up from 10 PM to 7 AM.
    Tick alertSnooze=0;
    wstring alertWords;  // The person's own words, comma separated.
    bool osint=true;     // The OSINT wire beside the news: unchecked early reports.
    bool situation=false; // Monitor the Situation's automated reports, beside the list.
    bool postSound=false; // A small sound as each new OSINTwire post comes in.
    bool houseOn=true;   // The built-in list.
    vector<PostSource> sources; // Added by whoever uses the app.
    Tick wireSeen=0; // When the Newswire was last looked at.
    bool checkUpdates=true; // Look for a newer release when the app opens.
    wstring updateAsked; // The version already offered at launch. Settings still has it.
    wstring panelLayout; // Name of the layout last opened.
    vector<SavedPlace> places;
    vector<wstring> countries; // Added to the National button's menu.
    wstring country;           // Its pick. Empty means the United States.
    vector<wstring> trendPlaces; // Added to Trending searches, as Google codes.
    bool firstRun=false; // No settings file yet. The welcome screen asks for a home base.
    vector<NewsFeed> feeds=NewsFeed::defaults();
    bool keepOld=false; // Copies for the Readings page keep a late feed on screen.
    // Only copies sent to the interactive map and its feed workers use these flags.
    bool browsingMap=false,mapPanned=false;
    double windowRadius=homeMapMiles; // Current search area, independent of the saved location.
    MapScope mapScope()const{return browsingMap?hud::mapScope(place.lat,place.lon,windowRadius):MapScope::Local;}
    bool worldMap()const{return browsingMap && windowRadius>WorldMap::widest;}
    MapArea extraCapacity()const{
        if(!browsingMap)return {};
        MapArea area(maxDensity,windowRadius*windowAspect,windowRadius);
        area.world=worldMap();
        return area;
    }
    double windowAspect=1;
    // Only the public place chosen in Search, never an arbitrary map label.
    Place newsTown;
    unsigned newsSweep=0; // Transient pass across the map. Never saved.
    bool sparseNews=true; // Whether other enabled news feeds need help filling this view.
    // Requery regional lightning only when crossing a coverage tier.
    int lightningRange() const {
        if(!browsingMap)return 75;
        double corner=windowRadius*std::hypot(1.,windowAspect);
        return corner<=150?150:corner<=600?600:corner<=2400?2400:6500;
    }
    bool spaceXOnly=false, hideEmptyLaunches=true;
    int launchRadius=500;
    Place place{L"Tokyo",35.6895,139.6917,L", JP"}; // Never shown: a new copy asks for a home base first.
    bool hideStarlink=true,hideNorad=false;
    bool aircraftMap=true,satelliteMap=true,governmentAircraftOnly=false;
    bool marineMap=true,hideStationary=false;
    bool timeEnabled() const {return on(LocalDate)||on(Clock)||on(Uptime);}
    bool on(Metric m) const { return extra(m)?enabled[m]:(mask & bit(m))!=0; }
    bool wantsWeather() const { return on(Weather)||on(Weekly); }
    int degrees(double x) const {return int(std::round(fahrenheit?x*1.8+32:x));}
    const wchar_t* temperatureUnit() const {return fahrenheit?L"°F":L"°C";}
};
wstring settingsPath(bool fallback);
wstring restorePreferences(const wstring& portable,const wstring& local,Config& c);
bool loadConfig(const wstring& path, Config& c);
bool saveConfig(const wstring& path, const Config& c);

struct ForecastDay {
    SYSTEMTIME date{}; // Calendar date at the selected city, independent of the PC time zone.
    double low=0,high=0;
    int code=-1,rain=-1;
};
struct ForecastHour {int hour=0;double temp=0;int rain=-1,code=-1;};
struct WeatherData {
    // Unknown values stay at 999. Times are minutes of the city's own day.
    double feels=999,wind=999,windFrom=999,gust=999,humidity=999,uv=999;
    int sunrise=-1,sunset=-1,offset=0;
    long long firstHour=0; // City time of the first entry below, in hours since 1970.
    vector<ForecastHour> hours{};
    long long cityMinutes(Tick utc)const{return ((long long)(utc-116444736000000000ull/10000000)+offset)/60;}
    double temp=0, low=0, high=0;
    int rain=-1;
    wstring sky;
    Tick fetched=0; // UTC seconds, so cache ages survive a reboot.
    vector<ForecastDay> days{};
    std::string source{};
    int currentCode=-1;
};
struct WeatherCache {
    static constexpr Tick hour=3600;
    Tick attempted=0;
    WeatherData data;
    bool due(Tick utc) const {return !attempted || utc>=attempted+hour;}
    bool failed() const {return attempted>data.fetched;}
    void accept(WeatherData result,Tick utc);
    bool save(const wstring& path,const Place& place) const;
    bool load(const wstring& path,const Place& place,Tick utc);
};
struct Report {
    vector<Place> matches;
    WeatherData weather;
    wstring error;
};
// Typing asks the city list alone. The worldwide lookup also knows full postal
// codes and hamlets, but its rules allow it only for a finished question.
Report searchPlaces(wstring city,Language language=Language::English,bool worldwide=false);
Report parseWorldwide(const std::string& body,bool postal);
// The seven digits of an Israeli postcode, or empty for anything else.
wstring israeliPostcode(const wstring& text);
// The town most registry addresses with one postcode are in, in Hebrew.
wstring readPostcodeTown(const std::string& body);
Report forecast(Place place);
Report parsePlaces(const std::string& body);
Report parseWeather(const std::string& body);

// Highlight a small set, keeping the rest of the reports as map context.
enum class AirPriority {Routine,Government,FireService,Fire};
// Traffic symbols use the reported aircraft category or AIS ship type.
enum class Glyph : uint8_t { Generic, Prop, Twin, Jet, Airliner, Rotor, Glider, Fighter,
    Cargo, Tanker, Yacht, Sail, Fishing, Tug, Ferry, Cruise, Patrol, Train };
// What a military airframe is built for. Worked out from the reported type
// code, never from a callsign or where it is flying.
// The role names here and on the Newswire are listed in this order.
enum class Force : unsigned char { None, Tanker, Recon, Airlift, Rotor, Combat, Trainer, Other, Count };
Force forceRole(const wstring& typeCode);
const wchar_t* forceName(Force force);
struct Flight {
    wstring call;
    double miles=0,bearing=0,track=-1;
    std::optional<int> altitudeFt{},groundSpeedKt{},verticalFpm{};
    unsigned address=0,age=0;
    AirPriority priority=AirPriority::Routine;
    wstring role{},airframe{},typeCode{};
    bool government=false;
    Force force=Force::None; // Set for military aircraft only.
    Glyph glyph=Glyph::Generic;
    wstring registration{},squawk{},category{};
    std::optional<int> airspeed{},selectedAltitude{};
    wstring emergency{};
    bool emergencyCode()const{return squawk==L"7500" || squawk==L"7600" || squawk==L"7700";}
    void classify();
    bool emergencyService() const;
    void identify(wstring owner,wstring model,wstring code,bool military);
    wstring description(const Config& c,bool compact=false) const;
    static bool first(const Flight& a,const Flight& b){
        return a.priority!=b.priority?a.priority>b.priority:a.miles<b.miles;
    }
};
// Half a degree of the globe, and how many aircraft there reported how well
// their navigation was working. Poor reports together suggest interference.
struct GpsCell {
    float lat=0,lon=0; // South-west corner.
    int total=0,poor=0;
    static constexpr float size=.5f;
    // The share used by GPSJAM. One poor report alone never counts.
    double share()const{return total>0?std::max(0,poor-1)/double(total):0;}
    bool enough()const{return total>=5;}
};
struct AircraftFeed {
    vector<Flight> planes;
    bool ok=false;
    unsigned retrySeconds=0;
    vector<Flight> mapPlanes{};
    bool wide=false; // From the worldwide feed, refreshed every few minutes.
    unsigned nextSeconds=0;
    std::shared_ptr<const vector<GpsCell>> gps{};
    // Keep a bounded second selection from the same response. Switching
    // filters never needs a new download or discards the unfiltered view.
    vector<Flight> alternatePlanes{},alternateMap{};
    void swapFilter(){planes.swap(alternatePlanes);mapPlanes.swap(alternateMap);}
};
AircraftFeed parseAircraft(const std::string& body,bool regional=false,int density=0);
AircraftFeed fetchMapAircraft(Place center,bool regional,int density);
AircraftFeed fetchWideAircraft(Place center,MapArea area,wstring ledger,bool military=false);
// Reserve an anonymous ADS-B request, or record a provider cooldown.
// Returns the number of seconds to wait (zero means reserved).
Tick flightAllowance(const wstring& ledger,Tick utc,unsigned retrySeconds=0);
struct FlightGrid {
    static constexpr Tick interval=300000,highlight=3000,burst=10000;
    static constexpr Tick windowPoll=20000,areaPoll=5000,boardPoll=210000; // boardPoll: at most 412 of the day's 480 requests.
    static constexpr int radius=25,regionalRadius=75;
    static constexpr int regionalReach(int density){
        // Preserve the slider's range even when the startup density changes.
        constexpr int baseDensity=40;
        return std::clamp(regionalRadius+(density-baseDensity)/2,regionalRadius,250);
    }
    static constexpr size_t limit=mapHighlightLimit,contextLimit=20;
    Place center;
    AircraftFeed feed;
    bool governmentOnly=false;
    void refill(size_t start);
    Tick stamp=0;
    Tick refreshAt=0,blockedUntil=0,rotateAt=0;
    Tick limitedUntil=0; // UTC. The app's own request limit is holding the next check.
    size_t index=0;
    vector<size_t> upcoming;
    std::minstd_rand rng{static_cast<unsigned>(GetTickCount64())};
    bool matches(const Place& p)const{return center.lat==p.lat && center.lon==p.lon;}
    void select(const Place& p,bool government=false);
    bool due(Tick now,bool visible,bool featured=false) const;
    void accept(AircraftFeed result,const Place& request,Tick now);
    void advance(Tick now,bool entering);
    const wchar_t* status(Tick now) const;
    // The status in the user's language, with the time flights return.
    wstring caption(const Config& c,Tick now) const;
    // Short waits only smooth out bursts, so they do not count as the limit.
    void hold(Tick waitSeconds,Tick utc){limitedUntil=waitSeconds>60?utc+waitSeconds:0;}
};

enum class ShipSource : uint8_t { Aishub, Volunteer, Kystverket, BarentsWatch, Digitraffic };
const wchar_t* shipCredit(ShipSource source);
struct Vessel {
    unsigned mmsi=0;
    wstring call;
    double miles=0,bearing=0,track=-1,speed=-1,heading=-1;
    int length=0,type=0;
    bool stationary=false;
    Tick seen=0;
    int beam=0,nav=-1;
    double draught=0;
    unsigned imo=0;
    wstring destination{},eta{},flag{},callsign{};
    bool globalReport=false;
    ShipSource source=ShipSource::Aishub;
    Glyph glyph() const;
    const wchar_t* category() const;
    bool emergencyService() const;
};
struct MarineFeed {
    vector<Vessel> nearest,moving;
    bool ok=false;
    unsigned retrySeconds=0;
    vector<Vessel> mapShips{},mapMoving{};
    // Worldwide reports beyond the nearest set, available for a wider viewport.
    vector<Vessel> distantLiners{};
    void include(const Vessel& ship,size_t capacity=mapFeedLimit);
};
struct MarineGrid {
    static constexpr int radius=50;
    static constexpr size_t limit=mapHighlightLimit;
    static constexpr Tick interval=300000,highlight=4000,mapInterval=60000;
    static constexpr Tick windowPoll=15000,areaPoll=6000;
    Place center;
    MarineFeed feed;
    bool hideStationary=false;
    Tick stamp=0;
    Tick refreshAt=0,blockedUntil=0,rotateAt=0;
    size_t index=0;
    const vector<Vessel>& ships() const {return hideStationary?feed.moving:feed.nearest;}
    void select(const Place& p,bool movingOnly);
    bool due(Tick now,bool visible,bool fullMap=false) const;
    void accept(MarineFeed result,const Place& request,Tick now);
    void advance(Tick now,bool entering);
    const wchar_t* status(Tick now) const;
};
int marineRadius(const Place& center,double miles);
vector<wstring> marineQueries(const Place& center,int radius=MarineGrid::radius);
MarineFeed parseMarine(const std::string& body,const Place& center,Tick utc,size_t capacity=mapFeedLimit);
MarineFeed fetchMapMarine(Place center,size_t capacity,int radius=MarineGrid::radius);

struct Satellite {
    wstring name;
    unsigned id=0;
    double miles=0,bearing=0,elevation=0;
    // Short look-ahead for the map, in miles on its north-up ground plane.
    struct Offset {double east=0,north=0;};
    static constexpr Tick horizon=6;
    std::optional<Offset> ahead{};
    // World view: the point underneath, wherever it is, and the height above it.
    double over=0,altitude=0;
    const wchar_t* purpose() const;
    double groundMiles() const;
};
struct CrewOrbits;
struct SatelliteSky {
    Place center;
    vector<Satellite> objects;
    Tick computed=0;
    bool cached=false,hideStarlink=false,hideNorad=false;
    std::shared_ptr<const CrewOrbits> crew{};
    vector<Satellite> mapObjects{};
};
struct SatelliteGrid {
    SatelliteSky sky;
    Tick nextAt=0,rotateAt=0; // UTC seconds for positions, monotonic milliseconds for highlighting.
    size_t index=0;
    void select(const Place& p,bool hideStarlink=false,bool hideNorad=false);
    void accept(SatelliteSky result,Tick now);
    void advance(Tick now);
    const wchar_t* status(Tick utc) const;
};
std::string fetchOrbits();
class OrbitCatalog {
    struct Impl;
    std::unique_ptr<Impl> impl;
public:
    static constexpr Tick interval=6*3600, expiry=3*86400;
    size_t markerLimit=mapFeedLimit;
    MapArea markerArea;
    explicit OrbitCatalog(std::string (*fetch)()=fetchOrbits);
    ~OrbitCatalog();
    size_t load(const std::string& csv);
    SatelliteSky predict(const Place& place,Tick utc,bool hideStarlink=false,bool hideNorad=false);
    void passes(const Place&,Tick,struct PassData&);
    SatelliteSky poll(const Place& place,const wstring& cachePath,bool hideStarlink=false,bool hideNorad=false);
};

// Absolute schedule times use UTC seconds since the Windows FILETIME epoch.
struct Launch {
    Tick utc=0;
    double lat=0,lon=0;
    wstring provider,vehicle,mission,site,status,precision;
    bool imminent(Tick now) const;
};
struct LaunchFeed {
    vector<Launch> items;
    bool ok=false;
};
struct LaunchStrip {
    wstring key,provider,description,site,when,countdown,status;
    bool urgent=false;
    bool visible() const {return !key.empty();}
};
Tick utcSeconds();
Tick parseLaunchTime(const wstring& s);
double distanceMiles(double lat1,double lon1,double lat2,double lon2);
LaunchFeed parseLaunches(const std::string& body);
LaunchFeed fetchLaunches(bool development=false);
struct LaunchTracker {
    static constexpr Tick hour=3600000;
    LaunchFeed feed;
    Tick received=0,refreshAt=0,rotateAt=0;
    enum class Band { Launch, Graph, Music, Cooling, Network, Time };
    Band band=Band::Launch;
    bool failed=false,hadMusic=false;
    size_t index=0,nearby=0;
    void accept(LaunchFeed result,Tick now);
    bool stale(Tick now) const {return failed || (feed.ok && now-received>=hour);}
    LaunchStrip display(const Config& c,Tick now,Tick utc,bool graph,bool held,bool music=false,bool cooling=false,bool network=false,bool time=false);
};

struct Song {
    wstring title,artist;
    double position=-1,duration=-1;
    float peak=-1;
    bool available()const{return !title.empty();}
};
class MediaReader {
    struct Impl;
    std::unique_ptr<Impl> impl;
public:
    MediaReader();
    ~MediaReader();
    Song poll(Tick now);
};
wstring playbackTime(double seconds);

struct Reading {
    wstring title, shortName;
    double value=0; // History keeps native units even when display units change.
    wstring digits, unit, detail, note;
    wstring sideTitle, sideValue, sideUnit, volumeName;
    bool percent=false;
    bool unnamedDrive=false;
    double capacityGiB=0;
    bool lowSpace() const {return !volumeName.empty() && value>95.0;}
};
struct SystemSummary {
    static constexpr int visible=5;
    struct Row {wstring key,value;};
    wstring architecture;
    vector<Row> rows;
};
SystemSummary querySystemSummary(const wstring& monitor);
wstring compactDeviceName(wstring name);
struct Sensor {
    enum Unit { Celsius, RPM, Percent };
    wstring label;
    int value=0;
    Unit unit=Celsius;
    int warningC=0;
    bool highTemp() const {return unit==Celsius && warningC>0 && value>=warningC;}
    static constexpr int cpuWarning=90;
    static int gpuWarning(int reported=0);
    static int driveWarning(int warning,int over,bool solidState);
    int displayValue(const Config& c) const {return unit==Celsius?c.degrees(value):value;}
    const wchar_t* displayUnit(const Config& c) const {
        return unit==Celsius?c.temperatureUnit():unit==RPM?L"RPM":L"%";
    }
};
struct Cooling {
    vector<Sensor> temps,fans;
    bool available() const {return !temps.empty() || !fans.empty();}
    void filter(unsigned mask);
    vector<Sensor> visible(size_t step) const;
};
// Read-only OS/driver telemetry. This object lives on the sampling thread.
struct CoolingReader {
    struct Impl;
    std::unique_ptr<Impl> impl;
    CoolingReader();
    ~CoolingReader();
    Cooling poll(unsigned mask,Tick now);
};
struct AdapterInfo {
    wstring name,localIp,speed,publicIp;
    Tick id=0;
    bool available() const {return !localIp.empty();}
};
AdapterInfo activeAdapter();
wstring parseAddress(const std::string& body,bool ipv6);
wstring fetchAddress(bool ipv6);
struct PublicAddress {
    Tick id=0,due=0;
    wstring local,address;
    bool select(const AdapterInfo& adapter,Tick now);
    void accept(wstring value,Tick now);
};
// Keep instants in UTC until display so timezone changes also apply to cached readings.
struct FieldValue {
    wstring title,value,unit;
    Tick instant=0;
    bool withDate=false;
    wstring text(const Config& c) const {return instant?c.timeLabel(instant,withDate):c.tr(value);}
};
struct DsnLink {
    wstring station,dish,craft,band;
    double elevation=0,azimuth=0,rate=0,power=0;
    bool receiving=false,transmitting=false;
    vector<double> history;
};
struct Spacecraft {const wchar_t *code,*name,*where;};
const Spacecraft* spacecraft(const wstring& code);
struct MapShape {
    struct Point { float east,north; }; // Miles from the current map center.
    vector<vector<Point>> outlines;
};
struct FlightArea;
struct AprsReport;
constexpr bool newsReading(Metric id){return (id>=WorldNews && id<=CyberNews) || id==GoogleNews;}
constexpr bool areaNews(Metric id){return id==LocalNews || id==GoogleNews;}
struct ReportLink {wstring title,url;};
bool reportUrl(const wstring& url);
void openReport(HWND owner,const wstring& url);
struct Contact {
    wstring name,subtitle;
    Force force=Force::None;
    vector<FieldValue> fields;
    double miles=0,bearing=0,lat=0,lon=0,strength=0;
    Tick utc=0,subtitleAt=0,cautionUntil=0;
    Tick checkedAt=0; // Receipt time for regional caches. Never a reported time.
    bool withDate=false;
    std::shared_ptr<const FlightArea> restriction{};
    std::shared_ptr<const MapShape> park{},weatherArea{};
    std::shared_ptr<const AprsReport> aprs{};
    // Feed identity and reported speed for the full map. A negative speed
    // is unknown and zero indicates a stationary report.
    unsigned trackId=0;
    double speedKt=-1;
    wstring incidentId{};
    AirPriority airPriority=AirPriority::Routine;
    bool responder=false,unmeasuredFire=false;
    bool alertSignal=false;
    // A story can be readable without a reliable map location.
    bool hasPin=false;
    wstring brief{};
    vector<ReportLink> sources{};
    Glyph glyph=Glyph::Generic;
    double course=-1;
    vector<FieldValue> extraFields{};
    ShipSource shipSource=ShipSource::Aishub;
    bool national=false; // A story from a national outlet, for the National view of the map.
    bool localOnly=false; // Never use imported telemetry as an online lookup key.
    void more(wstring key,wstring value,wstring unit={}){
        if(!value.empty() && extraFields.size()<20)
            extraFields.push_back({std::move(key),std::move(value),std::move(unit)});
    }
    wstring description(const Config& c) const {return subtitleAt?c.timeLabel(subtitleAt,withDate):c.tr(subtitle);}
};
// Observation, publication and expiry are different clocks. Only the
// first two belong to the map age filter. Leave undated catalogs alone.
inline Tick reportedAt(Metric id,const Contact& p){
    if(id==Alerts){
        for(const auto& f:p.fields)if(f.title==L"ISSUED")return f.instant;
        return 0;
    }
    return datedReport(id) || newsReading(id) || id==Disasters || id==NaturalEvents ||
           id==Aprs || id==AirEmergency || id==Volcano || id==Chokepoints || id==FlightRestrictions ? p.utc:0;
}
void shipDetails(Contact& point,const Vessel& vessel);
struct JovianView;
struct StationView;
struct StarView;
// Regular north-up grid in the same azimuthal equidistant projection as
// the coastline atlas. Each model sample covers tens of miles.
struct AirField {
    static constexpr int cols=11,rows=7,count=cols*rows,spacing=28,span=(cols-1)*spacing;
    std::array<int,count> values{};
    int peak=0;
    float sample(float east,float north) const;
};
// Optional full-map data. Snapshots are immutable across the sampler and
// screen saver threads. Ring coordinates are east/north miles from the city.
struct RegionalLayers {
    struct Point {float east,north;};
    struct Boundary {Tick observed=0;vector<vector<Point>> rings;};
    using Boundaries=std::map<wstring,Boundary>;
    std::shared_ptr<const Boundaries> fires;
    std::shared_ptr<const AirField> clouds;
    Tick firesAt=0,cloudsAt=0;
};
// Only small summaries cross the renderer boundary. An unchanged log can
// be shared by the tray window, the widget and the screen saver.
struct SessionLog {
    struct Entry {
        wstring source,detail;
        Tick utc=0,eventAt=0;
        uint64_t bytes=0;
    };
    static constexpr size_t limit=36,visible=9;
    vector<Entry> entries;
    uint64_t bytes=0,responses=0;
    size_t first(Tick utc) const {
        if(entries.size()<=visible || utc<=entries.front().utc)return 0;
        // Stay on the latest entries for twelve seconds after any arrival.
        // During quiet periods advance through older rows without wrapping
        // from the oldest to the newest in the middle of the display.
        const auto step=((utc-entries.front().utc)/4)%(entries.size()-visible+3);
        return step>2?size_t(step-2):0;
    }
};
// A decoded radar picture, 256 or 512 pixels square. Copies share the pixels.
struct RadarFrame {
    std::shared_ptr<const vector<uint32_t>> image;
    unsigned id=0; // Differs whenever the picture does.
    bool blank=true; // No rain anywhere in it.
    RadarFrame()=default;
    RadarFrame(vector<uint32_t>&& pixels){keep(std::move(pixels));}
    RadarFrame(size_t count,uint32_t value){keep(vector<uint32_t>(count,value));}
    void keep(vector<uint32_t>&& pixels);
    void assign(size_t count,uint32_t value){keep(vector<uint32_t>(count,value));}
    void clear(){image.reset();id=0;blank=true;}
    size_t size()const{return image?image->size():0;}
    bool empty()const{return !size();}
    const uint32_t* data()const{return image?image->data():nullptr;}
    int side()const{return size()==512*512?512:size()==256*256?256:0;}
};
struct Strike {float miles,bearing;Tick utc;}; // Lightning near the viewer.
struct Instrument {
    enum Kind {Numeric,Chart,Map,Planetary,Lunar,Solar,World,Table,Equalizer,Precipitation,Dish,Jovian,StationTrack,StarDome,Mix,AirMap,Bets} kind=Numeric;
    // Polymarket questions with a week of prices each, for the odds panel.
    std::shared_ptr<const vector<struct WireOdds>> bets;
    wstring headline,unit,caption,legend;
    vector<FieldValue> fields;
    vector<Contact> points,mapExtras;
    // Bounded sampling state for large catalogs and event streams.
    vector<unsigned char> sampleCells;
    std::array<unsigned short,MapArea::outside+1> sampleCounts{};
    unsigned sampleSerial=0;
    // In-flight only. A national alert without a polygon may still
    // confirm a point seen earlier while browsing another area.
    std::shared_ptr<const vector<wstring>> unlocatedAlerts;
    vector<DsnLink> links;
    std::shared_ptr<const AirField> airField;
    std::shared_ptr<JovianView> jovian;
    std::shared_ptr<StationView> station;
    std::shared_ptr<StarView> sky;
    std::shared_ptr<const SessionLog> session;
    bool showZone=false;
    vector<double> trace,second;
    vector<double> probes; // Latency, one for each ping; a negative one was lost.
    vector<RadarFrame> frames;
    // The loop rests on the newest picture before it starts over.
    bool still()const{return std::all_of(frames.begin(),frames.end(),[](const RadarFrame& f){return f.blank;});}
    size_t frameAt(Tick utc)const{
        const size_t n=frames.size();
        return n<2?0:still()?n-1:std::min<size_t>(n-1,size_t((utc>=stamp?utc-stamp:0)%(n+2)));
    }
    vector<Strike> strikes;
    bool strikesKnown=false; // The lightning source answered.
    vector<vector<POINT>> paths;
    vector<Tick> times;
    double phase=0,angle=0,range=0;
    Tick stamp=0,deadline=0,alertUntil=0;
    wstring event;
    bool warning=false,offline=false;
    int aqi=-1;
    const wchar_t* airCategory() const;
    bool caution(Tick utc) const {
        return warning || (!points.empty() && links.empty() && points[pick(utc)].cautionUntil>utc);
    }
    void add(wstring key,wstring value,wstring unit=L"");
    void nearby(const Place& p,Contact entry,size_t limit=10,double range=100,MapArea capacity=0);
    size_t highlightCount() const {
        return kind==Map || kind==World?std::min(points.size(),mapHighlightLimit):points.size();
    }
    size_t pick(Tick utc,int* firstLine=nullptr) const;
    bool empty() const {return !session && headline.empty() && points.empty() && mapExtras.empty() && links.empty() && fields.empty() && frames.empty();}
};
using Series=std::map<Metric,Instrument>;
struct Sample : std::array<Reading,Count> {
    vector<Metric> extraViews;
    AdapterInfo adapter;
    Cooling cooling;
    Song song;
    vector<Reading> drives;
    SystemSummary info;
    vector<ForecastDay> week;
    std::shared_ptr<const WeatherData> forecast; // For the Weather panel.
    bool cachedWeek=false,weatherUnavailable=false;
    int weatherCode=-1;
};
void traffic(Reading& r,double bytes,bool down);
struct Sampler {
    struct Impl;
    std::unique_ptr<Impl> impl;
    Sampler();
    ~Sampler();
    Sample poll(unsigned mask,const wstring& monitor={},bool displayChanged=false,bool nowPlaying=false);
};
void applyWeather(Sample& out,const WeatherData& data,const Config& c,Tick utc);

struct Screen {wstring id; RECT work; UINT dpi; bool primary;};
struct Model;
struct Grid {
    int cell=0,columns=1,rows=1,corner=0;
    int width() const {return cell*columns;}
    // A column can put each strip before, between or after the instruments.
    // Entries stay sorted, so moving one strip only displaces its neighbor.
    struct Stacks {
        int strips=0;
        std::array<std::array<uint8_t,maxGrid>,maxGrid> before{};
    } stacks{};
    // Rows and lanes describe the configured capacity. Pack just the live content
    // into the top of a reusable bitmap and present that portion of it.
    int usedRows=-1,usedBars=-1;
    bool lowerOnly=false;
    void pack(const Model& model,const Config& active);
    // The Readings window has a fixed vertical budget in 320-unit cells.
    // Reclaim unused instrument rows for bars before rotating any of them.
    int dashboardHeight=0;
    bool dashboard() const {return dashboardHeight>0;}
    int lanes() const {
        if(dashboard())return std::max(0,(dashboardHeight-8-176*bodyRows())/50);
        return rows==1?2:std::max(rows-1,(4+columns-1)/columns);
    }
    int bodyRows() const {return usedRows<0?rows:usedRows;}
    int stripRows(int col=0) const {
        if(usedBars<0)return lanes();
        return (usedBars+columns-1-(stacks.strips?col:0))/columns;
    }
    int beforeLane(int lane,int col) const {
        if(dashboard())return 0;
        if(stacks.strips)return stacks.before[col][lane];
        // A partially filled lane belongs at the edge, never between two
        // rows that must stay aligned across column boundaries.
        int full=usedBars<0?lanes():usedBars/columns;
        return lane>=full?bodyRows():((lane+1)*bodyRows()+(full+1)/2)/(full+1);
    }
    bool topStrip(int col) const {
        return stripRows(col)>0 && (stacks.strips?beforeLane(0,col)==0:!lowerOnly);
    }
    int laneTop(int lane,int col=0) const {
        if(rows==1 && !dashboard())return !lane && topStrip(col)?0:bodyTop(0,col)+bodyRows()*176;
        return 8+176*beforeLane(lane,col)+50*lane;
    }
    int laneBottom(int lane,int col=0) const {
        return laneTop(lane,col)+(rows==1 && !dashboard()?(!lane && topStrip(col)?53:46):50);
    }
    int bodyTop(int row,int col=0) const {
        if(dashboard())return 8+50*stripRows()+176*row;
        if(rows==1)return topStrip(col)?53:8;
        int y=8+row*176;
        for(int i=0;i<stripRows(col) && beforeLane(i,col)<=row;++i)y+=50;
        return y;
    }
    int columnEnd(int col) const {
        if(rows==1 && !dashboard())return bodyTop(0,col)+176*bodyRows()+(stripRows(col)>int(topStrip(col))?46:0);
        return 8+176*bodyRows()+50*stripRows(col);
    }
    int contentBottom() const {
        int bottom=columnEnd(0);
        if(rows==1 && stacks.strips)for(int col=1;col<columns;++col)bottom=std::max(bottom,columnEnd(col));
        return bottom;
    }
    int px(int logical) const {return MulDiv(logical,cell,320);}
    int visibleHeight() const {return px(contentBottom());}
    int height() const {return px(dashboard()?dashboardHeight:rows==1?275:8+176*rows+50*lanes());}
    int capacity() const {return columns*rows;}
    POINT origin(int index) const {
        int x=index%columns,y=index/columns;
        if(corner&1)x=columns-1-x;
        int top=bodyTop((corner&2)?bodyRows()-1-y:y,x);
        // The lone lower strip is drawn relative to the original body origin.
        if(lowerOnly && !bodyRows())top-=176;
        return {cell*x,px(top-53)};
    }
};
Grid fitGrid(const Screen& screen,const Config& config);

struct Panel {
    Metric focus=Count, meter=Count, graph=Count;
    vector<Metric> side;
    using Detail=FieldValue;
    Metric auxiliary=Count;
    vector<Detail> details;
    int sideCount() const {return int(side.size()+details.size());}
    bool flip=false, bands=false, launch=false, music=false, cooling=false, network=false, timeBar=false;
    bool innerLeft=false,innerRight=false;
    // Share one gutter at each seam. Only the small readout's rule and
    // alignment grow. Glyphs and the large instrument retain their size.
    static constexpr float gap=13, instrument=188, margin=14;
    float left() const {return innerLeft?gap/2:margin;}
    float right() const {return 320-(innerRight?gap/2:margin);}
    float shift=0;
    bool compact=false,widePlot=false;
    float mainLeft() const {return shift+(widePlot?left():!sideCount()?(compact?left():66):flip?left():right()-instrument);}
    float sideLeft() const {return shift+(flip?left()+instrument+gap:left());}
    float sideWidth() const {return right()-left()-instrument-gap;}
    float split() const {return flip?sideLeft()-gap/2:mainLeft()-gap/2;}
    bool empty() const {return focus==Count && meter==Count && graph==Count && side.empty() && !launch && !music && !cooling && !network && !timeBar && auxiliary==Count;}
};
struct Layout : Panel {
    vector<Metric> queue;
    Metric preview=Count;
    Tick previewUntil=0;
    void reveal(Metric id,Tick now){preview=id;previewUntil=now+30000;}
    bool held=false,manuallyPlaced=false;
    Grid grid;
    vector<Panel> panels, strips; // Empty at 1 × 1.
    // The assigned readings and the positions they occupy have separate clocks.
    vector<Metric> sources;
    vector<vector<Metric>> companions;
    vector<int> order,stripOrder;
    std::array<bool,maxGrid*maxGrid> reversed{};
    size_t cycleSlot=0;
    bool preferGraph=false;
    bool overflow=false;
    unsigned overflowStep=0;
    // A stable order lets the prefetch pass predict the next replacement.
    unsigned rotationSeed=static_cast<unsigned>(GetTickCount64());
    void mixWaiting(vector<Panel>& bars,size_t visible)const;
    Metric nextBar=Count;
    Tick stripAt=0,stackAt=0,sideAt=0,quietUntil=0;
    void arrangeStacks(bool shuffle);
    bool moveStrip();
    bool swapCompanions();
    bool shows(Metric id) const;
    Tick moveAt=0, focusAt=0, graphAt=0, meterAt=0;
    int intervalSeconds=0;
    Tick delay(int seconds) const {return Tick(seconds)*1000*intervalSeconds/originalSwitchSeconds;}
    int lastMove=-1;
    std::mt19937 rng{static_cast<unsigned>(GetTickCount64())};
    int random(int n) {return std::uniform_int_distribution<int>(0,n-1)(rng);}
    Metric choose(const vector<Metric>& pool,Metric old);
    void settle(Tick now);
    bool update(const Config& c,const Sample& sample,Tick now,bool next=false);
};
struct AlertCards {
    vector<Flight> planes;
    vector<Vessel> ships;
    vector<Satellite> sky;
    Series instruments;
};

struct Model {
    std::shared_ptr<const AlertCards> filtered;
    void prepareCards(const Config& c);
    const vector<Flight>& cardFlights() const {return filtered?filtered->planes:air.feed.planes;}
    const vector<Vessel>& cardShips() const {return filtered?filtered->ships:marine.ships();}
    const vector<Satellite>& cardSatellites() const {return filtered?filtered->sky:satellites.sky.objects;}
    const Instrument& card(Metric id) const {
        if(filtered){
            auto it=filtered->instruments.find(id);
            if(it!=filtered->instruments.end())return it->second;
        }
        return instruments.at(id);
    }
    Sample sample;
    Series instruments;
    // Feeds whose last good answer is out of date, with its time.
    struct Late {Tick since=0;bool retrying=false;};
    std::map<Metric,Late> late;
    RegionalLayers layers;
    std::shared_ptr<const SessionLog> session; // What has arrived, for the map.
    Tick viewUtc=0;
    Metric auxiliary=Count;
    LaunchStrip strip;
    vector<Launch> mapLaunches;
    bool showSong=false,showCooling=false,showNetwork=false,showTime=false;
    size_t coolingStep=0;
    Tick coolingAt=0;
    Tick songSince=0;
    std::deque<float> levels;
    FlightGrid air;
    SatelliteGrid satellites;
    MarineGrid marine;
    Tick driveAt=0;
    static constexpr Tick driveInterval=5000;
    wstring driveId;
    std::array<std::deque<double>,Count> history;
    Layout layout;
    size_t firstRow=0;
    Tick nextRowAt=0;
    bool customBars(const Config& c) const;
    void chooseBars(const Config& c,Channels& used);
    void showSystemInfo(Tick now);
    void showAircraft(Tick now);
    void showMarine(Tick now);
    void showSatellites(Tick now);
    void shuffleOnce(const Config& c);
    void arrange(const Config& c,Tick now=GetTickCount64());
    void details(Panel& panel,const Config& c) const;
    bool spanPlot(const Panel& panel,const Config& c) const;
    void readingDetails(Panel& panel,const Config& c,Tick now) const;
    bool update(const Config& c,Sample input,Tick now,bool record=true,bool next=false);
};
// Only two small projected patches are cached. The atlas itself stays in
// the executable's read-only resource section, paged in by Windows.
struct MapLayer {
    struct City {float x,y;unsigned rank;wstring name;};
    struct Landmark {float x,y;int priority;wstring name;};
    vector<City> cities,regions,physical;
    vector<Landmark> summits,lookouts,airports;
    vector<uint32_t> pixels;
    int width=0,height=0,range=0;
    double lat=0,lon=0;
    bool outlines=false,scope=false;
    // The tile cache key includes the reading's context as well as transport.
    enum {RailLines=1, Highways=2, Shipping=4, HideRoads=8,
                     PanelMap=16, AirportSites=32, FireSites=64, Terrain=128, CitiesOnly=256, FineShore=512};
    static unsigned panelLayers(Metric reading);
    unsigned transport=0;
    int spare=0; // Added half height the picture was drawn for.
    size_t palette=Skin::Default;
    static unsigned layers(const Config& c){
        return (c.on(Rail)?RailLines:0) | (c.on(Roads)?Highways:HideRoads) |
               (c.on(Marine)?Shipping:0);
    }
    std::shared_ptr<const AirField> airField;
    bool prepare(const Place& place,int miles,int cell,bool satellite,int extraWidth=0,
                 std::shared_ptr<const AirField> air={},int viewW=0,int viewH=0,bool globe=false,bool wire=false,bool pixelMap=false,unsigned networks=0,size_t skin=Skin::Default,int extraHeight=-1);
};
// Small animated accents live above the sampled image. Coordinates are
// physical pixels in the desktop DIB or in the unprojected screensaver wall.
struct MotionLayer {
    struct Point {float x=0,y=0;};
    // Ripple grows from its pivot and fades. Sprite is a small picture that
    // glides. Tether is a line from a fixed point to a gliding one.
    enum Kind {Sweep,Pulse,Blink,Rotate,Chase,Ripple,Sprite,Tether};
    struct Track {
        Kind kind;
        vector<Point> path;
        Point pivot,travel;
        uint32_t color;
        float stroke;
        unsigned periodMs,delayMs;
        int steps=0;
        float phase(Tick now) const {return float((now+delayMs)%periodMs)/periodMs;}
        void map(float sx,float sy,float dx,float dy);
        // Gliders: where they are at `born`, how fast they go in pixels per
        // second, for how long, and the correction eased away after an update.
        std::shared_ptr<const vector<uint32_t>> art;
        std::shared_ptr<const vector<POINT>> spans; // First and last inked pixel of each row.
        int width=0,height=0;
        Point at,velocity,error;
        Tick born=0;
        float limit=0;
        RECT clip{};
        Point position(Tick now) const {
            const float t=now>born?float(now-born)/1000:0,go=std::min(t,limit),e=std::exp(-t/.45f);
            return {at.x+velocity.x*go+error.x*e,at.y+velocity.y*go+error.y*e};
        }
    };
    bool live=false;
    bool panels=false; // Accents of the Readings panels, which the board animates.
    unsigned candidates=0;
    vector<Track> tracks;
    void clear(){candidates=0;tracks.clear();}
    // Restore in reverse order so overlapping accents cannot leave trails or
    // contaminate a subsequent frame comparison, row slide or crossfade.
    vector<RECT> regions;
    vector<uint32_t> saved;
    void paint(uint32_t* pixels,int width,int height,Tick now,int wallBrightness=-1);
    void restore(uint32_t* pixels,int width);
};
// A snapshot of the report actually drawn. The feed may advance while a
// user is hovering or holding down the mouse button.
struct ReadingLink {
    RECT bounds{};
    ReportLink source;
    RECT footer() const;
    void drawFooter(HDC dc,RECT area,bool hot) const;
};
struct FullMapView;
struct Surface {
    bool collectLinks=false;
    vector<ReadingLink> readingLinks;
    const ReadingLink* linkAt(POINT point) const;
    MotionLayer motion;
    // The Deep Space antenna gliding to its next target.
    std::map<unsigned,MotionLayer::Track> glides,nextGlides; // Last flight path of each marker.
    float aim=-1;
    Tick aimed=0;
    bool slewing=false;
    float scrub=-1; // How far across the panel the pointer is, or -1 when away.
    int heldQuestion=-1; // The odds question kept up while it is pointed at.
    // The last words shown in places that animate when they change.
    struct Reveal {wstring text,from;Tick since=0;bool seen=false;};
    std::map<unsigned,Reveal> reveals;
    bool idle=false; // Drawn for the screen saver.
    MapLayer airMap,satMap,seaMap;
    std::map<Metric,MapLayer> regionalMaps;
    std::shared_ptr<FullMapView> orbitalPanel;
    struct Part { unsigned delayMs; RECT area; bool moving=false; };
    // Keep lightweight identities, independent of live values and artwork.
    struct Slot {
        int kind=-1;
        int y=0;
        float x=0;
        bool moving=false;
        void record(int next,float left=0,int top=0){
            moving=kind>=0 && (kind!=next || x!=left || y!=top);
            kind=next;x=left;y=top;
        }
    };
    vector<Slot> instruments,bands;
    struct Marquee {
        RECT area;
        int stride;
        vector<uint32_t> ink;
    };
    vector<Marquee> titles;
    Tick scrollStart=0,scrollOffset=0;
    bool scrollTitles(Tick now,uint32_t* output=nullptr);
    Grid grid;
    size_t pixelCount() const {return size_t(grid.width())*grid.height();}
    int size=0; // Physical pixels per cell.
    HDC dc=nullptr;
    HBITMAP bitmap=nullptr;
    HGDIOBJ old=nullptr;
    uint32_t* pixels=nullptr;
    vector<unsigned> blur;
    Surface()=default;
    Surface(const Surface&)=delete;
    Surface& operator=(const Surface&)=delete;
    ~Surface();
    bool resize(Grid next);
    bool resize(int cell){return resize(Grid{cell});}
    void render(const Model& m,const Config& c,uint32_t* output=nullptr,bool desktopShadow=true,
                const Channels* visiblePanels=nullptr,Metric omitStrip=Count,bool stripRow=false);
    // Custom build: one instrument or strip, at this surface's own scale.
    void renderPanel(const Model& m,const Config& c,const Panel& panel,bool strip,float detail=1);
    // Panels which use extra room for more content instead of larger type.
    static bool grows(const Model& m,const Panel& panel);
    vector<Part> changes(const Layout& layout,const vector<uint32_t>& frame) const;
    void reveal(const Part& part,const vector<uint32_t>& frame);
    void scrollRows(const Layout& layout,const vector<uint32_t>& before,const vector<uint32_t>& after,double progress);
};
RECT anchor(RECT work,int width,int height,int corner,int margin);
inline RECT anchor(RECT work,int size,int corner,int margin){return anchor(work,size,size,corner,margin);}
vector<Screen> screens();

constexpr UINT creditsMsg=WM_APP+27,changedMsg=WM_APP+20, searchMsg=WM_APP+21, previewMsg=WM_APP+24, shuffleMsg=WM_APP+25, testSaverMsg=WM_APP+26, editSaverMsg=WM_APP+32, updateMsg=WM_APP+34;
// The layout that Settings makes for the screen saver. Changes to it on the
// Dashboard are kept as they happen.
inline constexpr wchar_t saverLayoutName[]=L"Screen saver";
struct PlaceSearch {
    wstring query,notice;
    vector<Place> results;
    bool searching=false;
};
struct StartupShortcut {
    wstring path,executable;
    static StartupShortcut currentUser();
    bool upgradeLegacyLink(const StartupShortcut& previous,const wchar_t* label=L"Evangelion HUD") const;
    bool enabled() const;
    bool setEnabled(bool enable) const;
};
HWND feedWindow(); // The news feed list, while it is open.
// Asks for a home base (setup) and shows the tour. False when closed early.
bool showWelcome(HWND parent,Config& c,bool setup);
void settleHome(Config& c,const Place& home);
struct Settings {
    HWND owner=nullptr, window=nullptr;
    Config* cfg=nullptr;
    StartupShortcut startup;
    bool runAtStartup=false;
    wstring newVersion; // Found at launch, for the Update buttons.
    bool panelOnly=false; // Opened from Windows, without the map window.
    wstring status,launchStatus,aircraftStatus,satelliteStatus,marineStatus;
    SYSTEMTIME forecastTime{};
    PlaceSearch lookup;
    enum Page {GeneralPage, ReadingsPage, WidgetPage, SaverPage, AiPage, SourcesPage, AboutPage, PageCount};
    DisplayOptions& display() const {
        return tab==SaverPage?cfg->screenSaver:static_cast<DisplayOptions&>(*cfg);
    }
    int tab=GeneralPage,dpi=96,aiShown=-1;
    HWND readingList=nullptr;
    vector<int> categoryOffsets;
    int readingScroll=0,activeCategory=0,wheelDelta=0;
    void scrollReadings(int position);
    wstring sourceNote; // What became of the last source added.
    void buildReadings(int top,int bottom);
    bool lockLimit=false;
    std::array<wstring,EndMetric> reports;
    HFONT ui=nullptr, heading=nullptr;
    HBRUSH background=nullptr, input=nullptr;
    vector<Screen> displays;
    void build();
    void action(int id,int code);
    void paintItem(const DRAWITEMSTRUCT& item);
    bool checked(int id) const;
    void sync();
    void updateReports(const std::array<wstring,EndMetric>& values,bool changed){
        if(!window || !readingList)return;
        for(auto& spec:channels)if(reports[spec.id]!=values[spec.id]){
            reports[spec.id]=values[spec.id];
            changed=true;
        }
        if(changed)sync();
    }
    int px(int x) const {return MulDiv(x,dpi,96);}
    void open(HWND parent,Config& settings,bool show=true,HWND dialogOwner=nullptr);
    void about(HWND parent,Config& settings);
    void ai(HWND parent,Config& settings); // Opens at the AI section.
    void sources(HWND parent,Config& settings); // Opens at the OSINTwire's sources.
    void updateStatus(wstring text);
    void found(Report result,bool worldwide=true);
};
} // namespace hud
