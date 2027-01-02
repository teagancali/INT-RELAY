// Custom build: worldwide map layers.
#include "layers.hpp"
#include "instruments.hpp"
#include <chrono>
#include <future>
#include <picojson.h>
#ifdef __APPLE__
#include "../macos/macos-platform.hpp"
#else
#include <objidl.h>
#include <gdiplus.h>
#include <shlwapi.h>
#endif

namespace hud {
namespace {
using J=picojson::value;
const J& field(const J& a,const char* key){
    static const J empty;
    return a.is<picojson::object>()?a.get(key):empty;
}
}
// FrontieraWatch's file of cells where more than 2% of aircraft reported low
// navigation accuracy. Made from adsb.lol under the Open Database License.
JamDay readJamming(const std::string& geojson){
    JamDay out;
    J root;
    if(!picojson::parse(root,geojson).empty())return out;
    const auto& day=field(root,"day");const auto& features=field(root,"features");
    if(!day.is<std::string>() || !features.is<picojson::array>())return out;
    out.day=fromBytes(day.get<std::string>().substr(0,10));
    for(const auto& feature:features.get<picojson::array>()){
        if(out.cells.size()>=6000)break;
        const auto& share=field(field(feature,"properties"),"share_pct");
        const auto& rings=field(field(feature,"geometry"),"coordinates");
        if(!share.is<double>() || !rings.is<picojson::array>() || rings.get<picojson::array>().empty())continue;
        const auto& ring=rings.get<picojson::array>().front();
        if(!ring.is<picojson::array>())continue;
        JamCell cell;cell.share=float(share.get<double>()/100);
        for(const auto& point:ring.get<picojson::array>()){
            if(cell.ring.size()>=12 || !point.is<picojson::array>())break;
            const auto& p=point.get<picojson::array>();
            if(p.size()<2 || !p[0].is<double>() || !p[1].is<double>())break;
            const double lon=p[0].get<double>(),lat=p[1].get<double>();
            if(!(lat>=-90 && lat<=90 && lon>=-180 && lon<=180))break;
            cell.ring.push_back({float(lat),float(lon)});
        }
        if(cell.ring.size()>=3 && cell.share>0 && cell.share<=1)out.cells.push_back(std::move(cell));
    }
    return out;
}
std::shared_ptr<const JamDay> worldJamming(Tick utc){
    static std::shared_ptr<const JamDay> held;
    static std::future<JamDay> task;
    static Tick due=0;
    if(task.valid() && task.wait_for(std::chrono::seconds(0))==std::future_status::ready){
        JamDay next;
        try{next=task.get();}catch(...){}
        // Keep the old picture, with its own date, when a request fails.
        const bool good=!next.day.empty();
        if(good)held=std::make_shared<const JamDay>(std::move(next));
        due=utc+(good?6*3600:1800);
    }
    if(!task.valid() && utc>=due){
        due=utc+1800;
        try{
            task=std::async(std::launch::async,[]{
                unsigned retry=0;
                return readJamming(downloadLookup(L"frontierawatch.com",L"/downloads/adsb/adsb-jamming-world-hot.geojson",retry));
            });
        }catch(...){}
    }
    return held;
}
bool decodePicture(const std::string& body,SkyPicture& out){
    if(body.size()<4 || (unsigned char)body[0]!=0xFF || (unsigned char)body[1]!=0xD8)return false; // A JPEG or nothing.
#ifdef __APPLE__
    out.pixels=mac::picture(body,out.width,out.height);
#else
    auto* stream=SHCreateMemStream(reinterpret_cast<const BYTE*>(body.data()),UINT(body.size()));
    if(!stream)return false;
    {
        Gdiplus::Bitmap bmp(stream);
        const int w=int(bmp.GetWidth()),h=int(bmp.GetHeight());
        Gdiplus::Rect area(0,0,w,h);
        Gdiplus::BitmapData data{};
        if(w>0 && h>0 && w<=4096 && h<=4096 && bmp.LockBits(&area,Gdiplus::ImageLockModeRead,PixelFormat32bppARGB,&data)==Gdiplus::Ok){
            out.width=w;out.height=h;out.pixels.resize(size_t(w)*h);
            for(int y=0;y<h;++y)memcpy(out.pixels.data()+size_t(w)*y,static_cast<BYTE*>(data.Scan0)+y*data.Stride,size_t(w)*4);
            bmp.UnlockBits(&data);
        }
    }
    stream->Release();
#endif
    return !out.pixels.empty();
}
namespace {
// One picture and the request that will replace it.
struct Held {
    std::shared_ptr<const SkyPicture> picture;
    std::future<SkyPicture> task;
    wstring wanted,asked,wantedDay;
    Tick retry=0;
};
wstring failedDay;
std::shared_ptr<const SkyPicture> follow(Held& held,Tick utc,int back,double west,double south,double east,double north,int width,int height){
    if(held.task.valid() && held.task.wait_for(std::chrono::seconds(0))==std::future_status::ready){
        SkyPicture next;
        try{next=held.task.get();}catch(...){}
        static unsigned count=0;
        if(!next.pixels.empty()){
            next.id=++count;held.picture=std::make_shared<const SkyPicture>(std::move(next));held.asked=held.wanted;
            failedDay.clear();
        }else{held.retry=utc+120;failedDay=held.wantedDay;}
    }
    const auto date=pictureDay(utc,back);
    const auto path=format(L"/wms/epsg4326/best/wms.cgi?SERVICE=WMS&REQUEST=GetMap&VERSION=1.1.1"
        L"&LAYERS=VIIRS_NOAA20_CorrectedReflectance_TrueColor&STYLES=&SRS=EPSG:4326&FORMAT=image/jpeg"
        L"&BBOX=%.3f,%.3f,%.3f,%.3f&WIDTH=%d&HEIGHT=%d&TIME=%ls",west,south,east,north,width,height,date.c_str());
    // Wait before asking again for the same picture, never for another day or place.
    if(!held.task.valid() && path!=held.asked && (utc>=held.retry || path!=held.wanted)){
        held.wanted=path;held.wantedDay=date;held.retry=utc+20;
        if(failedDay==date)failedDay.clear();
        try{
            held.task=std::async(std::launch::async,[=]{
                unsigned retry=0;
                SkyPicture out;
                out.west=west;out.south=south;out.east=east;out.north=north;out.day=date;
                if(!decodePicture(downloadLookup(L"gibs.earthdata.nasa.gov",path,retry),out))out.pixels.clear();
                return out;
            });
        }catch(...){}
    }
    return held.picture;
}
}
bool pictureFailed(const wstring& day){return !failedDay.empty() && day==failedDay;}
wstring pictureDay(Tick utc,int back){
    // Yesterday at the latest, because today's passes are still arriving.
    const time_t then=time_t(utc-11644473600ull-86400ull*(1+std::max(back,0)));
    std::tm day{};
#ifdef __APPLE__
    gmtime_r(&then,&day);
#else
    gmtime_s(&day,&then);
#endif
    return format(L"%04d-%02d-%02d",day.tm_year+1900,day.tm_mon+1,day.tm_mday);
}
std::shared_ptr<const SkyPicture> worldPicture(Tick utc,int back){
    static Held world;
    return follow(world,utc,back,-180,-90,180,90,2048,1024);
}
std::shared_ptr<const SkyPicture> nearPicture(Tick utc,double lat,double lon,double miles,int back){
    static Held local;
    // Sizes step by half again, and the centre snaps to a grid, so that moving
    // the map a little does not ask for a new picture.
    // The smallest is about as fine as the camera sees.
    double half=.5;
    while(half<miles/69.*1.8 && half<64)half*=1.5;
    const double cosine=std::max(.25,std::cos(lat*3.14159265358979323846/180));
    const double step=half/3,y=std::round(lat/step)*step,x=std::round(lon/step)*step;
    const double wide=half*1.4/cosine;
    if(half>40 || x-wide<-180 || x+wide>180)return worldPicture(utc,back);
    const double south=std::max(-90.,y-half),north=std::min(90.,y+half);
    const int width=1280,height=std::clamp(int(width*(north-south)/(2*wide)),256,1280);
    return follow(local,utc,back,x-wide,south,x+wide,north,width,height);
}
}
