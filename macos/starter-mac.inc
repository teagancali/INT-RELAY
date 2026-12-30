// The Dashboard a new Mac copy opens with: Teagan Cali's own, twelve panels that
// fit one laptop screen. Everything else is a click away in the menu on the left.
// Keys and units as in starter-layout.hpp, which includes this.
inline constexpr int columns=24,density=512;
inline constexpr int readings[]{Clock,Uptime,LocalDate,WorldNews,LocalNews,CyberNews,ConflictNews,
    Dsn,CrewStations,Satellites,Aircraft,Daylight,Orbitals,Iss,FlightRestrictions,Road,LaunchBar};
constexpr Spot bar(int kind,int x,int y,int w=8){return {8*(1000+2*Count+kind),x,y,w,8,6};} // 0 launches
constexpr Spot card(Metric id,int x,int y){return {id*8,x,y,6,8,22};}       // 17 rows
constexpr Spot plain(Metric id,int x,int y){return {id*8,x,y,6,5,22,true};} // Compact. 27 rows
inline constexpr Spot spots[]{
    card(WorldNews,0,0),card(LocalNews,6,0),card(CyberNews,12,0),card(ConflictNews,18,0),
    plain(Dsn,0,17),plain(CrewStations,6,17),plain(Satellites,12,17),plain(Aircraft,18,17),
    plain(Daylight,0,44),plain(Orbitals,6,44),plain(Iss,12,44),plain(FlightRestrictions,18,44),
    bar(0,0,71)}; // Only there while a launch is coming up.
