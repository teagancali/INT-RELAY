// Custom build: the spinning globe, for a screen on the wall. Included by wire.cpp.
// Each pixel's latitude and longitude are worked out once; a turn of the globe
// only moves along the longitude, so it costs very little to keep spinning.
namespace {
constexpr double globeTilt=22*3.14159265358979323846/180,turn=3.14159265358979323846/180;
}
void Wire::spin(const Config& c){
    if(!page || view!=GlobeView || IsRectEmpty(&globeArea))return;
    hits.resize(std::min(globeHits,hits.size()));actions.resize(std::min(globeActions,actions.size()));
    fill(globeArea,ground);
    globeView(globeArea,c);
    GdiFlush();
}
void Wire::globeView(const RECT& all,const Config& c){
    globeArea=all;globeHits=hits.size();globeActions=actions.size();
    const auto utc=utcSeconds();
    const auto picture=worldPicture(utc);
    const auto jam=c.jammingMap?worldJamming(utc):nullptr;
    const int w=all.right-all.left,h=all.bottom-all.top,side=std::max(16,std::min(w,h)-px(16))&~1;
    const int left=all.left+(w-side)/2,top=all.top+(h-side)/2;
    if(globeSide!=side){
        globeSide=side;globeWide=0;globe.assign(size_t(side)*side,{});
        for(int y=0;y<side;++y)for(int x=0;x<side;++x){
            const double u=(x+.5)*2/side-1,v=1-(y+.5)*2/side,r=u*u+v*v;
            auto& p=globe[size_t(y)*side+x];
            if(r>1)continue;
            const double z=std::sqrt(1-r);
            const double lat=std::asin(std::clamp(v*std::cos(globeTilt)+z*std::sin(globeTilt),-1.,1.));
            const double lon=std::atan2(u,z*std::cos(globeTilt)-v*std::sin(globeTilt));
            p={float(lat/turn),float(lon/turn),float(.25+.75*std::sqrt(z))};
            p.light=int(p.shade*256);
        }
    }
    // One turn in two minutes, starting over the Atlantic.
    const double middle=std::remainder(-40+GetTickCount64()%120000*.003,360.);
    GdiFlush();
    // Where each pixel falls in the picture, so that a frame is only look-ups.
    const bool painted=picture && picture->width>0 && picture->height>0;
    if(painted && (globeWide!=picture->width || globeHigh!=picture->height)){
        globeWide=picture->width;globeHigh=picture->height;
        for(auto& p:globe)if(p.shade>0){
            double lon=p.lon;lon-=360*std::floor((lon+180)/360);
            p.column=std::clamp(int((lon+180)/360*globeWide),0,globeWide-1);
            p.row=std::clamp(int((90-p.lat)/180*globeHigh),0,globeHigh-1)*globeWide;
        }
    }
    int shift=painted?int(std::floor(middle/360*globeWide+.5)):0;
    if(painted)shift=((shift%globeWide)+globeWide)%globeWide;
    const int firstY=std::max(0,-top),lastY=std::min(side,height-top),firstX=std::max(0,-left),lastX=std::min(side,width-left);
    for(int y=firstY;y<lastY;++y){
        const GlobePixel* p=&globe[size_t(y)*side+firstX];
        uint32_t* out=bits+size_t(top+y)*width+left+firstX;
        for(int x=firstX;x<lastX;++x,++p,++out){
            if(!p->light)continue;
            uint32_t colour=0x101c2c;
            if(painted){
                int ix=p->column+shift;if(ix>=globeWide)ix-=globeWide;
                colour=picture->pixels[size_t(p->row)+ix];
            }else{
                const double lon=std::remainder(p->lon+middle,360.);
                if(std::fabs(std::remainder(p->lat,30.f))<.4f || std::fabs(std::remainder(lon,30.))<.4)colour=0x2a4460;
            }
            const uint32_t light=uint32_t(p->light);
            *out=0xff000000u|((((colour&0xff00ffu)*light)>>8)&0xff00ffu)|((((colour&0x00ff00u)*light)>>8)&0x00ff00u);
        }
    }
    // A point on the near side, or false when it is round the back.
    auto place=[&](double lat,double lon,int& x,int& y){
        const double a=lat*turn,b=(lon-middle)*turn;
        const double u=std::cos(a)*std::sin(b),v=std::sin(a)*std::cos(globeTilt)-std::cos(a)*std::cos(b)*std::sin(globeTilt);
        const double z=std::sin(a)*std::sin(globeTilt)+std::cos(a)*std::cos(b)*std::cos(globeTilt);
        x=left+int((u+1)*side/2);y=top+int((1-v)*side/2);
        return z>0;
    };
    int x=0,y=0;
    auto dot=[&](int size,COLORREF color){fill({x-size,y-size,x+size,y+size},color);};
    if(jam)for(const auto& cell:jam->cells)
        if(!cell.ring.empty() && cell.share>.10f && place(cell.ring[0].first,cell.ring[0].second,x,y))dot(px(2),RGB(255,97,89));
    for(const auto& a:craft)if(place(a.lat,a.lon,x,y))dot(px(2),RGB(255,196,64));
    for(const auto& note:c.notes)if(place(note.lat,note.lon,x,y)){
        dot(px(3),RGB(96,205,255));
        text(small,note.text,x+px(7),y-px(8),px(220),px(16),RGB(96,205,255));
    }
    text(title,L"INT RELAY  ·  WORLD",all.left+px(14),all.top+px(10),px(320),px(28),bright);
    wstring key=format(L"AMBER: %d MILITARY AIRCRAFT REPORTING",int(craft.size()));
    if(jam)key+=L"   ·   RED: HEAVY GPS JAMMING "+jam->day;
    text(small,key,all.left+px(14),all.top+px(40),w-px(28),px(16),quiet);
    text(small,picture?L"PICTURE: NASA GIBS, VIIRS, "+picture->day+L"  (A DAY OLD, NOT LIVE)":wstring(L"WAITING FOR THE SATELLITE PICTURE…"),
         all.left+px(14),all.bottom-px(22),w-px(160),px(16),quiet);
    button(all.right-px(96),all.bottom-px(30),L"CLOSE",false,quiet,[this]{view=NewsView;ask=CloseGlobe;});
}
