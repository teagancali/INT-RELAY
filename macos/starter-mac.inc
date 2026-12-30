// The Dashboard a new Mac copy opens with. Four columns fill a laptop screen at
// full size; a large monitor gets the five columns shown in images/. Both hold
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
inline constexpr Spot laptop[]{
    // The first screen
    bar(4,0,0),tall(Weather,0,6),card(AirQuality,0,42),card(EventLog,0,64),bar(5+Position,0,87),
    bar(5+Latency,8,0),card(Dsn,8,6),card(CrewStations,8,28),card(Orbitals,8,50),card(FlightRestrictions,8,72),
    bar(5+DiskIO,16,0),tall(Radar,16,6),card(Aircraft,16,42),card(Satellites,16,64),bar(3,16,87),
    bar(5+Connectivity,24,0),card(LocalNews,24,6),card(WorldNews,24,28),card(ConflictNews,24,50),card(CyberNews,24,72),
    // Below it
    card(PollutionMap,0,95),card(TotalPlanes,8,95),card(Outages,16,95),card(GoogleNews,24,95),
    card(Iss,0,117),card(StarChart,8,117),card(Moon,16,117),card(Planets,24,117),
    // These need something nearby, so any gaps fall at the end.
    card(SpaceWx,0,139),card(Marine,8,139),card(Wildfires,16,139),card(Quakes,24,139),
    card(TrainsSky,0,161),bar(0,8,161),bar(2,16,161),bar(5+Vram,24,161)};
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
    return screenPoints<1900?Plan{32,std::begin(laptop),std::end(laptop)}:Plan{40,std::begin(desktop),std::end(desktop)};
}
// The laptop Dashboard scrolls and a screen saver cannot, so while nobody has
// changed it the saver shows the same panels in the shape of a whole screen.
template<typename Slots> bool wall(Slots& slots,int& columns){
    if(columns!=32 || slots.size()!=std::size(laptop))return false;
    for(size_t i=0;i<slots.size();++i)
        if(slots[i].key!=laptop[i].key || slots[i].x!=laptop[i].x || slots[i].y!=laptop[i].y || slots[i].w!=laptop[i].w)return false;
    slots.clear();columns=40;
    for(auto spot=std::begin(desktop);spot!=std::end(desktop)-3;++spot){
        typename Slots::value_type s{spot->key,spot->x,spot->y,spot->w,0,spot->unitW,spot->unitH};
        panelGrid::resize(s,s.w);slots.push_back(s);
    }
    return true;
}
