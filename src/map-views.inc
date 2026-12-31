// Custom build: Local, National and World views, and the glide between them.
// Included by map-window.cpp.
#include "countries.inc"
// The country behind the National button. The United States unless picked.
const Country& chosenCountry(const Config* c){
    const auto* found=c?findCountry(c->country):nullptr;
    return found?*found:countries[0];
}
double countryMiles(const Country& c,double aspect){
    if(&c==countries)return std::max(850.,1480/aspect);
    return std::clamp(c.miles*std::max(1.,1.6/aspect),150.,WorldMap::widest);
}
double MapWindow::plotAspect() const{
    const auto r=plotRect();
    return r.bottom>r.top && r.right>r.left?double(r.right-r.left)/(r.bottom-r.top):1.6;
}
bool MapWindow::showing(int id) const{
    if(id==ViewWorld)return worldView();
    const auto& here=location.valid()?location:prefs->place;
    const auto scope=mapScope(here.lat,here.lon,manual.miles);
    if(id==ViewNational){
        const auto& picked=chosenCountry(prefs);
        if(&picked==countries)return scope==MapScope::National;
        return distanceMiles(here.lat,here.lon,picked.lat,picked.lon)<50 && manual.miles<=countryMiles(picked,plotAspect())*1.5;
    }
    return scope==MapScope::Local && distanceMiles(here.lat,here.lon,prefs->place.lat,prefs->place.lon)<100;
}
void MapWindow::spotlight(Metric id){
    // Count marks "none" and sits in the middle of the list of readings.
    if(id<0 || id>=ReadingEnd)return;
    manual.spot=manual.spot==id?Count:id;
    InvalidateRect(window,&area,FALSE);
    PostMessageW(host,mapEvent,RedrawMap,0);
}
void MapWindow::openView(int id){
    if(id==ViewWorld)fly({L"World",WorldMap::lat,WorldMap::lon},WorldMap::height(plotAspect()));
    else if(id==ViewNational)flyCountry(chosenCountry(prefs));
    else fly({},ManualMap::homeRadius);
}
void MapWindow::flyCountry(const Country& c){
    fly({c.name,c.lat,c.lon},countryMiles(c,plotAspect()));
}
void MapWindow::pickCountry(const wstring& name,bool remove){
    const auto* found=findCountry(name);
    if(!found){notice=L"No country called "+name;return;}
    const wstring picked=found==countries?wstring():wstring(found->name);
    edit([picked,remove](Config& c){
        auto& list=c.countries;
        const auto at=std::find(list.begin(),list.end(),picked);
        if(remove){
            if(at!=list.end())list.erase(at);
            c.country.clear();return;
        }
        if(!picked.empty() && at==list.end() && list.size()<20)list.push_back(picked);
        c.country=picked;
    },true);
    flyCountry(remove?countries[0]:*found);
}
// An empty place means home.
void MapWindow::fly(Place target,double miles,Place town){
    const Place center=target.valid()?target:prefs->place;
    glide={};
    if(!readings && prefs->animate && !manual.replayAt && !map.image.pixels.empty()){
        glide.from.capture(map.image);
        glide.goal={center,miles};
        glide.asked=GetTickCount64();
        glide.active=!glide.from.pixels.empty() && glide.worthwhile();
        glide.corner=px(8);
    }
    manual.setSelection();
    location=std::move(target);newsTown=std::move(town);manual.miles=miles;
    pan={};pointer={-1,-1};
    layoutChips();
    InvalidateRect(window,nullptr,FALSE);
    PostMessageW(host,mapEvent,RefreshMap,0);
}
// The picture without its fixed readouts, which go back on top afterwards.
void MapWindow::cleanPlot(const SaverImage& image,vector<uint32_t>& center,vector<std::pair<int,uint32_t>>& legend){
    const auto& p=image.picks;
    const int w=p.plot.right-p.plot.left,h=p.plot.bottom-p.plot.top;
    center.resize(size_t(w)*h);legend.clear();
    for(int y=0;y<h;++y){
        auto src=image.pixels.data()+size_t(y+p.plot.top)*image.width+p.plot.left;
        auto dst=center.data()+size_t(y)*w;
        std::copy_n(src,w,dst);
        auto lift=[&](const uint32_t* clean,int from,int to){
            for(int x=from;x<to;++x){
                if(x>0 && x<w-1 && (clean[x-from]&0xffffff)!=(src[x]&0xffffff))legend.emplace_back(y*w+x,src[x]);
                dst[x]=clean[x-from];
            }
        };
        if(y<p.band || y>=h-p.band)lift(p.underlay.data()+size_t(y<p.band?y:y-h+2*p.band)*w,0,w);
        for(const auto* fixed:{&p.logBox,&p.infoBox}){
            const auto& b=fixed->box;
            const int bw=b.right-b.left;
            if(bw<=0 || b.right>w || y<b.top || y>=b.bottom || fixed->under.size()!=size_t(bw)*(b.bottom-b.top))continue;
            auto clean=fixed->under.data()+size_t(y-b.top)*bw;
            if(y<p.band){
                // Already lifted with the band. Only the clean pixels differ.
                std::copy_n(clean,bw,dst+b.left);
            }else lift(clean,b.left,b.right);
        }
    }
}
void MapWindow::Shot::capture(const SaverImage& image){
    const auto& p=image.picks;
    w=p.plot.right-p.plot.left;h=p.plot.bottom-p.plot.top;
    pixels.clear();half.clear();quarter.clear();
    if(w<16 || h<16 || image.pixels.empty() || !(p.miles>0))return;
    camera={{L"Map",p.lat,p.lon},p.miles};
    cleanPlot(image,pixels,legend);
}
// Two smaller copies keep a shrinking picture from shimmering.
void MapWindow::Shot::shrink(){
    auto reduce=[](const vector<uint32_t>& src,int w,int h){
        const int a=w/2,b=h/2;
        vector<uint32_t> out(size_t(a)*b);
        for(int y=0;y<b;++y){
            auto r0=src.data()+size_t(y*2)*w,r1=r0+w;
            for(int x=0;x<a;++x)
                out[size_t(y)*a+x]=mixRgb(mixRgb(r0[x*2],r0[x*2+1],128),mixRgb(r1[x*2],r1[x*2+1],128),128);
        }
        return out;
    };
    if(!half.empty() || pixels.empty())return;
    half=reduce(pixels,w,h);
    quarter=reduce(half,w/2,h/2);
}
bool MapWindow::Glide::worthwhile() const{
    const bool out=goal.miles>from.camera.miles;
    const auto& inner=out?from.camera:goal;
    const auto& outer=out?goal:from.camera;
    if(outer.miles<inner.miles*1.3)return false;
    auto p=outer.place(inner.center);
    return std::abs(p.second)<outer.miles && std::abs(p.first)<outer.miles*from.w/from.h;
}
std::pair<double,double> MapWindow::Camera::place(const Place& p) const{
    if(miles>WorldMap::widest)return {WorldMap::east(p.lon),WorldMap::north(p.lat)};
    const double d=distanceMiles(center.lat,center.lon,p.lat,p.lon),a=bearingTo(center,p.lat,p.lon)*deg;
    return {d*std::sin(a),d*std::cos(a)};
}
bool MapWindow::Glide::arrived(const MapPicks& p) const{
    return p.lat==goal.center.lat && p.lon==goal.center.lon && std::abs(p.miles-goal.miles)<goal.miles*.01;
}
double MapWindow::Glide::progress() const{
    const double steps=std::abs(std::log2(goal.miles/from.camera.miles));
    return double(GetTickCount64()-started)/std::clamp(700+110*steps,800.,1600.);
}
// Both pictures show the same ground at different scales. Zoom through them
// around the one spot that stays put, and hand over from one to the other.
void MapWindow::Glide::compose(){
    const int w=to.w,h=to.h;
    frame.resize(size_t(w)*h);
    const bool out=to.camera.miles>from.camera.miles;
    auto& inner=out?from:to;
    auto& outer=out?to:from;
    inner.shrink();
    double t=std::clamp(progress(),0.,1.);
    t=t*t*t*(t*(t*6-15)+10);
    const double a=inner.camera.miles,b=outer.camera.miles;
    const double miles=a*std::pow(b/a,out?t:1-t);
    auto spot=outer.camera.place(inner.camera.center);
    const double lean=(b-miles)/(b-a);
    const double vx=spot.first*lean,vy=-spot.second*lean; // View center, in miles east and south.
    const double step=2*miles/h;
    const double steps=std::log2(miles/a),span=std::log2(b/a);
    const double fade=std::clamp((steps-span*.12)/(span*.5),0.,1.);
    const float cover=float(1-fade*fade*(3-2*fade));
    // Source pixels per screen pixel, and the source position of the first one.
    struct Map {double k,x,y;const vector<uint32_t>* src;int w,h;} in,ex;
    auto view=[&](Shot& shot,double east,double south){
        const double k=step*shot.h/(2*shot.camera.miles);
        Map m{k,shot.w*.5+(vx-east)*shot.h/(2*shot.camera.miles)-k*w*.5,
                shot.h*.5+(vy-south)*shot.h/(2*shot.camera.miles)-k*h*.5,&shot.pixels,shot.w,shot.h};
        auto smaller=[&](const vector<uint32_t>& src){m.k*=.5;m.x*=.5;m.y*=.5;m.w/=2;m.h/=2;m.src=&src;};
        if(m.k>1.6 && !shot.half.empty())smaller(shot.half);
        if(m.k>1.6 && !shot.quarter.empty())smaller(shot.quarter);
        return m;
    };
    in=view(inner,spot.first,-spot.second);
    ex=view(outer,0,0);
    const double feather=std::clamp((miles/a-1)*.5,.0001,.14);
    const uint32_t empty=black?0:0x050f16;
    auto pick=[](const Map& m,int fx,int fy){
        const int x=fx>>16,y=fy>>16;
        auto p=m.src->data()+size_t(y)*m.w+x;
        return mixRgb(mixRgb(p[0],p[1],(fx>>8)&255),mixRgb(p[m.w],p[m.w+1],(fx>>8)&255),(fy>>8)&255);
    };
    auto row=[&](int y){
        auto dst=frame.data()+size_t(y)*w;
        const double iy=in.y+in.k*y,ey=ex.y+ex.k*y;
        const bool inRow=cover>0 && iy>=0 && iy<in.h-1,exRow=ey>=0 && ey<ex.h-1;
        const double edgeY=std::min(iy,in.h-1-iy)/(in.h*feather);
        for(int x=0;x<w;++x){
            const double sx=ex.x+ex.k*x,ix=in.x+in.k*x;
            unsigned mix=0;
            if(inRow && ix>=0 && ix<in.w-1)
                mix=unsigned(256*cover*std::clamp(std::min(edgeY,std::min(ix,in.w-1-ix)/(in.w*feather)),0.,1.));
            uint32_t color=empty;
            if(mix<256 && exRow && sx>=0 && sx<ex.w-1)color=pick(ex,int(sx*65536),int(ey*65536));
            if(mix)color=mix>=256?pick(in,int(ix*65536),int(iy*65536)):mixRgb(color,pick(in,int(ix*65536),int(iy*65536)),mix);
            dst[x]=color;
        }
    };
    struct Rows {
        decltype(row)& draw;
        int count;
        std::atomic<int> next{0};
        void run(){for(int i=next.fetch_add(16);i<count;i=next.fetch_add(16))for(int y=i;y<std::min(count,i+16);++y)draw(y);}
    } rows{row,h};
    auto work=CreateThreadpoolWork([](PTP_CALLBACK_INSTANCE,void* data,PTP_WORK){static_cast<Rows*>(data)->run();},&rows,nullptr);
    const int helpers=std::clamp(int(std::thread::hardware_concurrency())-1,1,7);
    if(work)for(int i=0;i<helpers;++i)SubmitThreadpoolWork(work);
    rows.run();
    if(work){WaitForThreadpoolWorkCallbacks(work,FALSE);CloseThreadpoolWork(work);}
    for(auto& pixel:to.legend)frame[pixel.first]=pixel.second;
    outlinePlot(frame.data(),w,w,h,corner);
}
void MapWindow::Glide::present(HDC dc,const RECT& plot){
    compose();
    const int w=to.w,h=to.h;
    BITMAPINFO info{};
    auto& b=info.bmiHeader;
    b.biSize=sizeof(b);b.biWidth=w;b.biHeight=-h;b.biPlanes=1;b.biBitCount=32;
    StretchDIBits(dc,plot.left,plot.top,plot.right-plot.left,plot.bottom-plot.top,0,0,w,h,frame.data(),&info,DIB_RGB_COLORS,SRCCOPY);
}
// A new picture from the map worker, for the old camera or the new one.
void MapWindow::glideFrame(){
    if(!glide.active)return;
    if(!glide.arrived(map.image.picks)){
        if(!glide.running)glide.from.capture(map.image);
        return;
    }
    glide.to.capture(map.image);
    if(glide.to.pixels.empty() || glide.from.pixels.empty()){glide={};return;}
    if(!glide.running){
        glide.running=true;glide.black=prefs->blackMap;
        glide.started=GetTickCount64();
        SetTimer(window,GlideTimer,10,nullptr);
    }
}
void MapWindow::tickGlide(){
    const auto& here=location.valid()?location:prefs->place;
    const bool same=here.lat==glide.goal.center.lat && here.lon==glide.goal.center.lon &&
                    std::abs(manual.miles-glide.goal.miles)<glide.goal.miles*.01;
    if(!glide.active || !glide.running || readings || !same || glide.progress()>=1){KillTimer(window,GlideTimer);glide={};}
    auto plot=plotRect();
    InvalidateRect(window,&plot,FALSE);
    UpdateWindow(window);
}
