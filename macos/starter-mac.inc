// The Dashboard a new Mac copy opens with. Three wide columns are easy to read
// on a laptop and scroll; a large monitor gets the five columns shown in images/. Both hold
// the same panels. Keys and units as in starter-layout.hpp, which includes this.
inline constexpr int density=512;
inline constexpr int readings[]{Clock,Uptime,LocalDate,Weather,Aircraft,Satellites,Temperatures,Fans,Adapter,Marine,
    Quakes,Wildfires,Lightning,AirQuality,Radar,Radiation,Iss,Moon,Planets,StarChart,SpaceWx,TrainsSky,Dsn,CrewStations,
    Vram,DiskIO,Latency,Connectivity,TotalPlanes,Outages,Road,EventLog,FlightRestrictions,PollutionMap,Orbitals,AirEmergency,
    WorldNews,LocalNews,ConflictNews,CyberNews,GoogleNews,Position,LaunchBar};
constexpr int strip(int kind){return 8*(1000+2*Count+kind);} // 0 launches, 2 temperatures, 3 network, 4 clock, 5 and up a reading
constexpr Spot bar(int kind,int x,int y){return {strip(kind),x,y,8,8,6};}
constexpr Spot tall(Metric id,int x,int y){return {id*8,x,y,8,5,22};}  // 36 rows
constexpr Spot card(Metric id,int x,int y){return {id*8,x,y,8,8,22};}  // 22 rows
constexpr Spot wide(Metric id,int x,int y){return {id*8,x,y,12,8,22};} // 33 rows
inline constexpr Spot laptop[]{
    // The first screen
    bar(4,0,0),bar(5+Latency,8,0),bar(5+Connectivity,16,0),
    tall(Weather,0,6),card(LocalNews,8,6),bar(5+DiskIO,8,28),bar(3,8,34),tall(Radar,16,6),
    wide(Dsn,0,42),wide(CrewStations,12,42),
    // Below it
    card(WorldNews,0,75),card(ConflictNews,8,75),card(CyberNews,16,75),
    wide(Orbitals,0,97),wide(Satellites,12,97),
    wide(Aircraft,0,130),wide(FlightRestrictions,12,130),
    card(AirQuality,0,163),card(EventLog,8,163),card(PollutionMap,16,163),
    card(GoogleNews,0,185),card(TotalPlanes,8,185),card(Outages,16,185),
    card(Iss,0,207),card(StarChart,8,207),card(Moon,16,207),
    card(Planets,0,229),card(SpaceWx,8,229),card(Marine,16,229),
    // These need something nearby, so any gaps fall at the end.
    card(Wildfires,0,251),card(Quakes,8,251),card(TrainsSky,16,251),
    bar(5+Position,0,273),bar(0,8,273),bar(2,16,273),bar(5+Vram,0,279)};
inline constexpr Spot desktop[]{
    bar(4,0,0),tall(Weather,0,6),card(AirQuality,0,42),card(PollutionMap,0,64),card(EventLog,0,86),
    card(Dsn,8,0),card(CrewStations,8,22),card(Orbitals,8,44),card(Iss,8,66),card(Moon,8,88),
    bar(5+Latency,16,0),tall(Radar,16,6),card(Satellites,16,42),card(StarChart,16,64),card(Outages,16,86),
    card(LocalNews,24,0),card(WorldNews,24,22),card(ConflictNews,24,44),card(CyberNews,24,66),card(GoogleNews,24,88),
    bar(5+DiskIO,32,0),card(Aircraft,32,6),card(FlightRestrictions,32,28),card(Marine,32,50),card(SpaceWx,32,72),
    bar(5+Connectivity,32,94),bar(3,32,100),bar(5+Position,32,106),
    card(Planets,0,112),card(TotalPlanes,8,112),card(Wildfires,16,112),card(Quakes,24,112),card(TrainsSky,32,112),
    bar(0,0,134),bar(2,8,134),bar(5+Vram,16,134)}; // Often empty. The screen saver leaves these three out.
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
        typename Slots::value_type s{spot->key,spot->x,spot->y,spot->w,0,spot->unitW,spot->unitH};
        panelGrid::resize(s,s.w);slots.push_back(s);
    }
    return true;
}
