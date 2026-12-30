// The Dashboard a new Mac copy opens with. Three wide columns are easy to read
// on a laptop and scroll; a large monitor gets the five columns shown in images/. Both hold
// the same panels. Keys and units as in starter-layout.hpp, which includes this.
inline constexpr int density=512;
inline constexpr int readings[]{Clock,Uptime,LocalDate,Weather,Aircraft,Satellites,Temperatures,Fans,Adapter,Marine,
    Quakes,Wildfires,Lightning,AirQuality,Radar,Radiation,Iss,Moon,Daylight,Planets,StarChart,SpaceWx,TrainsSky,Dsn,CrewStations,
    Vram,DiskIO,Latency,Connectivity,TotalPlanes,Outages,Road,EventLog,FlightRestrictions,PollutionMap,Orbitals,AirEmergency,
    WorldNews,LocalNews,ConflictNews,CyberNews,GoogleNews,Position,LaunchBar};
constexpr int strip(int kind){return 8*(1000+2*Count+kind);} // 0 launches, 2 temperatures, 3 network, 5 and up a reading
constexpr Spot bar(int kind,int x,int y,int w=8){return {strip(kind),x,y,w,8,6};}
constexpr Spot tall(Metric id,int x,int y){return {id*8,x,y,8,5,22};}  // 36 rows
constexpr Spot card(Metric id,int x,int y,int w=8){return {id*8,x,y,w,8,22};}  // 22 rows
constexpr Spot plain(Metric id,int x,int y,int w=8){return {id*8,x,y,w,5,22,true};} // Compact. 36 rows, 27 when 6 wide, 22 when 5
inline constexpr Spot laptop[]{
    // Teagan Cali's own Dashboard
    plain(Dsn,0,0),plain(CrewStations,8,0),plain(Satellites,16,0),
    card(LocalNews,0,36),card(WorldNews,8,36),card(ConflictNews,16,36),
    plain(Orbitals,0,58,6),plain(Aircraft,6,58,6),plain(TotalPlanes,12,58,6),plain(FlightRestrictions,18,58,6),
    card(CyberNews,0,85,9),plain(Iss,9,85,5),plain(Daylight,14,85,5),plain(TrainsSky,19,85,5),
    // The rest of what the map shows
    tall(Weather,0,110),tall(Radar,8,110),card(GoogleNews,16,110),bar(5+Latency,16,132),bar(5+Connectivity,16,138),
    plain(AirQuality,0,146,5),plain(Outages,5,146,5),card(PollutionMap,10,146,7),card(EventLog,17,146,7),
    plain(StarChart,0,168,6),plain(Moon,6,168,6),plain(Planets,12,168,6),plain(SpaceWx,18,168,6),
    // These need something nearby, so any gaps fall at the end.
    bar(5+DiskIO,0,195,6),bar(3,0,200,6),bar(5+Position,0,205,6),bar(0,0,210,6),bar(2,0,215,6),bar(5+Vram,0,220,6),
    plain(Marine,6,195,6),plain(Wildfires,12,195,6),plain(Quakes,18,195,6)};
inline constexpr Spot desktop[]{
    plain(Dsn,0,0),plain(CrewStations,8,0),plain(Satellites,16,0),plain(Orbitals,24,0),plain(Aircraft,32,0),
    card(LocalNews,0,36),card(WorldNews,8,36),card(ConflictNews,16,36),card(CyberNews,24,36),card(GoogleNews,32,36),
    plain(TotalPlanes,0,58,5),plain(FlightRestrictions,5,58,5),plain(Iss,10,58,5),plain(Daylight,15,58,5),
    plain(StarChart,20,58,5),plain(Moon,25,58,5),plain(Planets,30,58,5),plain(TrainsSky,35,58,5),
    tall(Weather,0,80),tall(Radar,8,80),plain(AirQuality,16,80),card(PollutionMap,24,80),card(EventLog,24,102),plain(Outages,32,80),
    plain(SpaceWx,0,116,6),plain(Marine,6,116,6),plain(Wildfires,12,116,6),plain(Quakes,18,116,6),
    bar(5+Latency,32,116),bar(5+Connectivity,32,122),bar(5+DiskIO,32,128),bar(3,24,124),bar(5+Position,24,130),
    bar(0,24,136),bar(2,0,143),bar(5+Vram,8,143)}; // Often empty. The screen saver leaves these three out.
struct Plan {int columns;const Spot* first;const Spot* last;const Spot* begin()const{return first;}const Spot* end()const{return last;}};
inline Plan plan(int screenPoints){
    return screenPoints<1900?Plan{24,std::begin(laptop),std::end(laptop)}:Plan{40,std::begin(desktop),std::end(desktop)};
}
// The laptop Dashboard scrolls and a screen saver cannot, so while nobody has
// changed it the saver shows the same panels in the shape of a whole screen.
template<typename Slots> bool wall(Slots& slots,int& columns){
    if(columns!=24 || slots.size()!=std::size(laptop))return false;
    for(size_t i=0;i<slots.size();++i)
        if(slots[i].key!=laptop[i].key || slots[i].x!=laptop[i].x || slots[i].y!=laptop[i].y || slots[i].w!=laptop[i].w)return false;
    slots.clear();columns=40;
    for(auto spot=std::begin(desktop);spot!=std::end(desktop)-3;++spot){
        typename Slots::value_type s{spot->key,spot->x,spot->y,spot->w,0,spot->unitW,spot->unitH,spot->compact};
        panelGrid::resize(s,s.w);slots.push_back(s);
    }
    return true;
}
