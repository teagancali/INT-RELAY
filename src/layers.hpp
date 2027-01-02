#pragma once
#include "hud.hpp"

// Custom build: worldwide map layers that are downloaded only while wanted.
namespace hud {
// One cell of yesterday's worldwide GPS picture, outlined as published.
struct JamCell {
    vector<std::pair<float,float>> ring; // Latitude, longitude.
    float share=0;                       // Aircraft reporting poor accuracy, 0 to 1.
};
struct JamDay {wstring day;vector<JamCell> cells;};
// Empty when the file is not what it should be.
JamDay readJamming(const std::string& geojson);
// The latest picture held. Asks for a new one a few times a day and never waits.
std::shared_ptr<const JamDay> worldJamming(Tick utc);

// A satellite picture in plain latitude and longitude: yesterday's, from NASA.
struct SkyPicture {
    int width=0,height=0;
    vector<uint32_t> pixels;             // 0xAARRGGBB, north row first.
    double west=0,south=0,east=0,north=0;
    wstring day;
    unsigned id=0;                       // Differs whenever the picture does.
};
// Black means the satellite saw nothing there, as over the pole in its winter.
inline bool unlit(uint32_t p){return ((p>>16)&255)<8 && ((p>>8)&255)<8 && (p&255)<8;}
// The last request for this day's picture failed and has not been repeated yet.
bool pictureFailed(const wstring& day);
// The day a picture was taken: yesterday, or "back" days before that.
wstring pictureDay(Tick utc,int back);
// The whole world.
// A JPEG into pixels, or false.
bool decodePicture(const std::string& body,SkyPicture& out);
std::shared_ptr<const SkyPicture> worldPicture(Tick utc,int back=0);
// Sharper, around a place, for a view reaching this many miles from it.
std::shared_ptr<const SkyPicture> nearPicture(Tick utc,double lat,double lon,double miles,int back=0);
}
