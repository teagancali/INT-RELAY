#pragma once
// The Dashboard a new copy opens with. People can change it and save their
// own; it stays in the title bar as "Default". Included by panel-board.hpp.
#include "hud.hpp"
#ifdef __APPLE__
#include "panel-grid.hpp"
#endif
namespace hud::starter {
inline constexpr wchar_t name[]=L"Default";
#ifndef __APPLE__
inline constexpr int columns=51,density=512;
inline constexpr int readings[]{Clock,Uptime,Weather,Aircraft,Satellites,LocalDate,Temperatures,Fans,Adapter,Marine,
    Quakes,Wildfires,Lightning,AirQuality,Radar,Radiation,Iss,TrainsSky,Dsn,CrewStations,Vram,DiskIO,TotalPlanes,Outages,
    Road,EventLog,FlightRestrictions,PollutionMap,Orbitals,AirEmergency,WorldNews,LocalNews,ConflictNews,CyberNews,LaunchBar};
#endif
struct Spot {int key,x,y,w,unitW,unitH;bool compact=false;};
// Keys as in PanelBoard::submit: the reading times eight, or 8000 and up for bars.
#ifdef __APPLE__
#include "starter-mac.inc"
#else
inline constexpr Spot spots[]{
    {8368,0,0,8,8,6},{8384,8,0,8,8,6},{8376,16,0,8,8,6},{8864,24,0,8,8,6},
    {Weather*8,0,6,8,5,22},{Radar*8,0,42,8,5,22},{AirQuality*8,0,78,8,8,22},{PollutionMap*8,0,100,8,8,22},{EventLog*8,0,122,8,8,22},
    {Marine*8,8,6,6,8,22},{Quakes*8,8,23,6,8,22},{Wildfires*8,8,40,6,8,22},{TrainsSky*8,8,57,6,8,22},
    {Dsn*8,14,6,12,8,22},{CrewStations*8,14,39,12,8,22},{Orbitals*8,14,72,12,8,22},{Iss*8,14,105,8,8,22},{TotalPlanes*8,22,108,8,8,22},
    {Satellites*8,26,6,12,8,22},{Aircraft*8,30,39,8,5,22},{FlightRestrictions*8,26,75,12,8,22},{Outages*8,30,108,8,8,22},
    {LocalNews*8,39,6,11,8,22},{WorldNews*8,39,37,11,8,22},{ConflictNews*8,39,68,11,8,22},{CyberNews*8,39,99,11,8,22}};
#endif
}
