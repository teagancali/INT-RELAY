#pragma once
#include "hud.hpp"
#include "layers.hpp"
#include <map>
#include <optional>

// Custom build: the watch board. It counts what the live sources report near a
// place and speaks up when that passes what the person asked for. It never
// guesses: a source that has gone quiet reads as no data, not as all clear.
namespace hud::watch {
struct Point {double lat=0,lon=0;};
// A restriction notice. "since" is zero for those already there at the first look.
struct Notam {double lat=0,lon=0;std::string id;Tick since=0;};
struct Craft {double lat=0,lon=0;wstring type;};
// What the sources held at one moment. A zero time means nothing has arrived.
struct Snapshot {
    Tick utc=0;
    vector<Craft> military;Tick militaryAt=0;
    vector<Notam> restrictions;Tick restrictionsAt=0;
    struct Quake {double lat=0,lon=0,magnitude=0;Tick utc=0;};
    vector<Quake> quakes;Tick quakesAt=0;
    std::map<wstring,int> weather;Tick weatherAt=0; // Severe alerts, by spot.
    std::shared_ptr<const JamDay> jamming;
    struct Headline {wstring title;Tick utc=0;int outlets=1;int lead=0;};
    vector<Headline> headlines;Tick headlinesAt=0;
    vector<wstring> outages;Tick outagesAt=0;
};
struct Reading {bool known=false;int count=0;};
bool inside(const WatchSpot& spot,double lat,double lon,int miles);
wstring spotKey(const WatchSpot& spot);
Reading read(const Snapshot& s,int what,const WatchSpot& spot,int miles,const wstring& word);
const wchar_t* whatName(int what);
bool whatNeedsPlace(int what);

enum class Level {NoData,Quiet,HeadsUp,Alert};
const wchar_t* levelName(Level level);
// Two readings in a row raise an alert; ten quiet minutes lower it.
struct State {
    Level level=Level::NoData;
    int count=0,hits=0;
    Tick quietSince=0,since=0;
    // True on the reading that first raises an alert.
    bool take(const Reading& reading,int atLeast,Tick utc);
};
// What a place usually looks like, learned from its own past.
void learn(WatchBox& box,int count,Tick utc);
bool learned(const WatchBox& box,Tick utc);
double usual(const WatchBox& box);
// The most a normal day there would reach.
int ceiling(const WatchBox& box);

// The places offered without drawing anything.
vector<WatchSpot> spots(const Config& c);

// Left by the page for the window that owns the icon.
struct Notice {wstring title,text;};
void notify(const wstring& title,const wstring& text);
std::optional<Notice> takeNotice();
void showLevel(Level level);
Level shownLevel();

// Downloads only what the rules in force ask for. Never waits.
void refresh(Snapshot& s,const Config& c,unsigned wanted);
unsigned wanted(const Config& c); // One bit per kind of thing.
// Readers, apart from the downloads so they can be tested.
vector<Notam> readRestrictions(const std::string& geojson);
vector<Snapshot::Quake> readQuakes(const std::string& geojson);
int readWeather(const std::string& geojson);
}
