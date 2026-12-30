// Custom build: radar loop, lightning on it, night mode and spacecraft names.
#include "night.hpp"
static string radarTile;     // A PNG with one patch of rain.
static bool radarFlashes=true;
static string pngOf(int side,int x,int y){
    using namespace Gdiplus;
    Bitmap image(side,side,PixelFormat32bppARGB);
    {Graphics g(&image);g.Clear(Color(0,0,0,0));SolidBrush rain(Color(255,0,160,255));if(x>=0)g.FillRectangle(&rain,x-4,y-4,8,8);}
#ifdef __APPLE__
    return mac::testPng(image.pixels(),side,side);
#else
    CLSID png{0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0x00,0x00,0xf8,0x1e,0xf3,0x2e}};
    IStream* stream=nullptr;string out;
    if(FAILED(CreateStreamOnHGlobal(nullptr,TRUE,&stream)))return out;
    if(image.Save(stream,&png,nullptr)==Ok){
        STATSTG info{};stream->Stat(&info,STATFLAG_NONAME);
        out.resize(size_t(info.cbSize.QuadPart));
        LARGE_INTEGER zero{};stream->Seek(zero,STREAM_SEEK_SET,nullptr);
        ULONG got=0;stream->Read(&out[0],ULONG(out.size()),&got);out.resize(got);
    }
    stream->Release();
    return out;
#endif
}
static string recordedFeed(const wchar_t* host,const wstring& path);
static string radarFeed(const wchar_t* host,const wstring& path){
    if(!wcscmp(host,L"tilecache.rainviewer.com"))return path.find(L"/512/6/")!=wstring::npos?radarTile:"";
    if(!wcscmp(host,L"api.wxalerts.org") && !radarFlashes)throw std::runtime_error("offline");
    return recordedFeed(host,path);
}
static int testRelay(const Config& c,Tick time){
    radarTile=pngOf(512,356,256); // 100 pixels east of the center.
    auto views=getViews(Radar,c,time,radarFeed);
    CHECK(views.count(Radar));
    auto v=views.at(Radar);
    CHECK(v.frames.size()==1 && v.frames[0].side()==512 && !v.frames[0].blank && !v.still());
    CHECK(v.headline.rfind(L"Rain ",0)==0 && v.headline.substr(v.headline.size()-4)==L"mi E");
    CHECK(v.strikesKnown && v.strikes.size()==1 && v.strikes[0].miles<3);
    // Without lightning the rain still shows, and nothing claims a clear sky.
    radarFlashes=false;
    v=getViews(Radar,c,time,radarFeed).at(Radar);
    CHECK(!v.strikesKnown && v.strikes.empty() && v.frames.size()==1);
    radarFlashes=true;
    // GOES does not see Europe, so the panel does not ask.
    Config paris=c;paris.place={L"Paris",48.86,2.35};
    CHECK(!getViews(Radar,paris,time,radarFeed).at(Radar).strikesKnown);
    radarTile=pngOf(512,-1,0);
    v=getViews(Radar,c,time,radarFeed).at(Radar);
    CHECK(v.still() && v.headline.rfind(L"No rain",0)==0);
    radarTile=pngOf(256,128,128);
    CHECK(getViews(Radar,c,time,radarFeed).empty());
    // The loop plays in order and rests on the newest frame.
    Instrument loop;loop.stamp=time;
    for(int i=0;i<4;++i)loop.frames.emplace_back(65536,0xff00ff00);
    CHECK(loop.frameAt(time)==0 && loop.frameAt(time+3)==3 && loop.frameAt(time+5)==3 && loop.frameAt(time+6)==0);
    CHECK(loop.frames[0].id!=loop.frames[1].id);

    // Dallas on 2026-12-29: sunset 23:28 UTC, sunrise 13:29 UTC.
    Place dallas{L"Dallas",32.7767,-96.7970};
    const Tick day=unixBase+1798502400; // 00:00 UTC
    CHECK(night::sunElevation(dallas,day+18*3600+30*60)>30);
    CHECK(night::sunElevation(dallas,day+6*3600+30*60)<-60);
    Config n;n.place=dallas;n.nightAuto=true;
    CHECK(!night::on(n,day+23*3600+20*60) && night::on(n,day+23*3600+36*60));
    CHECK(night::on(n,day+13*3600+20*60) && !night::on(n,day+13*3600+38*60));
    n.nightAuto=false;CHECK(!night::on(n,day));
    n.nightMode=true;CHECK(night::on(n,day+18*3600));
    for(bool red:{false,true}){
        CHECK(night::warm(0xff000000u,red)==0xff000000u);
        for(uint32_t p:{0xffffffffu,0xff70c0ffu,0xff00ff00u,0xffff3030u,0xff0000ffu}){
            auto w=night::warm(p,red);
            CHECK((w>>24)==255 && ((w>>16)&255)>((w>>8)&255) && ((w>>8)&255)>=(w&255));
        }
    }
    // The fast loop gives exactly the colors of the plain one.
    for(bool red:{false,true}){
        vector<uint32_t> many;uint32_t x=1;
        for(int i=0;i<100003;++i){x^=x<<13;x^=x>>17;x^=x<<5;many.push_back(x);}
        auto fast=many;night::warm(fast.data(),fast.size(),red);
        for(size_t i=0;i<many.size();++i)if(fast[i]!=night::warm(many[i],red))CHECK(!"night colors differ");
    }
    CHECK((night::warm(0xffffffffu,true)&0xffff)<(night::warm(0xffffffffu,false)&0xffff));
    // The forecast behind the Weather panel. Missing parts stay unknown.
    {
        auto w=parseWeather(R"({"utc_offset_seconds":-21600,"current":{"temperature_2m":13.3,"weather_code":3,"apparent_temperature":9.6,
            "relative_humidity_2m":29,"wind_speed_10m":6.8,"wind_direction_10m":177},
            "hourly":{"time":["2026-12-29T23:00","2026-12-30T00:00","2026-12-30T01:00"],"temperature_2m":[5.8,5.9,5.6],
            "precipitation_probability":[0,null,40],"weather_code":[3,3,61]},
            "daily":{"time":["2026-12-29"],"temperature_2m_max":[15.6],"temperature_2m_min":[0.1],"weather_code":[3],
            "precipitation_probability_max":[0],"sunrise":["2026-12-29T07:28"],"sunset":["2026-12-29T17:29"],"uv_index_max":[3.65]}})").weather;
        CHECK(w.fetched && w.feels==9.6 && w.humidity==29 && w.windFrom==177 && w.gust==999 && w.uv==3.65);
        CHECK(w.sunrise==448 && w.sunset==1049 && w.hours.size()==3);
        CHECK(w.hours[0].hour==23 && w.hours[1].hour==0 && w.hours[1].rain==-1 && w.hours[2].rain==40);
        // 05:30 UTC on the 30th is 23:30 on the 29th in Dallas.
        CHECK(w.cityMinutes(day+29*3600+1800)/60==w.firstHour);
        auto plain=parseWeather(R"({"current":{"temperature_2m":1,"weather_code":0},"daily":{"temperature_2m_min":[0],"temperature_2m_max":[2],"precipitation_probability_max":[5]}})").weather;
        CHECK(plain.fetched && plain.hours.empty() && plain.feels==999 && plain.sunrise==-1);
    }
    // Gliding pictures: steady speed, an eased correction, a stop, and a clean restore.
    {
        MotionLayer::Track t;t.at={50,40};t.velocity={10,0};t.error={-20,0};t.born=1000;t.limit=3;
        CHECK(std::abs(t.position(1000).x-30)<.01 && t.position(2000).x>55 && t.position(2000).x<60);
        CHECK(std::abs(t.position(20000).x-80)<.01);
        t.kind=MotionLayer::Sprite;t.periodMs=t.delayMs=0;t.width=t.height=6;t.stroke=0;t.color=0;
        t.art=std::make_shared<vector<uint32_t>>(36,0xffffffffu);t.clip={0,0,100,38};
        MotionLayer m;m.tracks.push_back(t);
        const vector<uint32_t> before(100*80,0xff102030u);
        for(Tick now:{Tick(1000),Tick(1500),Tick(2300),Tick(90000)}){
            auto pixels=before;m.paint(pixels.data(),100,80,now);
            size_t changed=0;
            for(size_t i=0;i<pixels.size();++i)if(pixels[i]!=before[i]){++changed;CHECK(i/100<38);}
            CHECK(changed>=6);
            m.restore(pixels.data(),100);CHECK(pixels==before);
        }
        m.tracks[0].at={-400,900};auto pixels=before;m.paint(pixels.data(),100,80,90000);CHECK(pixels==before);
    }
    CHECK(86400000/FlightGrid::boardPoll<480);
    {
        // The daily limit gets its own message with the time flights return.
        Config c;FlightGrid air;const Tick tick=GetTickCount64(),utc=utcSeconds();
        air.select(c.place);
        CHECK(air.caption(c,tick)==L"Checking air traffic…");
        air.hold(19,utc);CHECK(air.caption(c,tick)==L"Checking air traffic…");
        air.hold(7200,utc);
        CHECK(air.caption(c,tick)==L"Flight limit reached. Back at "+c.timeLabel(utc+7200));
        air.accept({{{L"SAMPLE",6.4,51,58,12475,318,1152}},true},c.place,tick);
        CHECK(!air.status(tick) && air.caption(c,tick).empty());
        CHECK(air.caption(c,tick+FlightGrid::interval).find(L"Flight limit reached")==0);
        air.hold(0,utc);CHECK(air.caption(c,tick+FlightGrid::interval)==L"Checking air traffic…");
    }
    CHECK(spacecraft(L"VGR1") && wstring(spacecraft(L"VGR1")->name)==L"Voyager 1" && !spacecraft(L"XYZ"));
    return 0;
}
