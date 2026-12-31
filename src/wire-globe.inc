// Custom build: the spinning globe, for a screen on the wall. Included by wire.cpp.
// Each pixel's latitude and longitude are worked out once; a turn of the globe
// only moves along the longitude, so it costs very little to keep spinning.
// Dragging sideways turns it by hand; dragging up or down tips it, which
// works the pixels out afresh.
namespace {
constexpr double turn=3.14159265358979323846/180;

// Aircraft, jamming and notes are small pictures drawn once for each shape
// and heading and then copied, so hundreds of them cost little per frame.
struct GlobeSprites {
    int size=0;
    std::map<unsigned,vector<uint32_t>> made;
    const vector<uint32_t>& get(unsigned key,const std::function<void(Gdiplus::Graphics&,float)>& draw){
        auto& pixels=made[key];
        if(pixels.empty()){
            pixels.assign(size_t(size)*size,0);
            Gdiplus::Bitmap image(size,size,size*4,PixelFormat32bppPARGB,reinterpret_cast<BYTE*>(pixels.data()));
            Gdiplus::Graphics g(&image);
            g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            g.TranslateTransform(size*.5f,size*.5f);
            draw(g,size/22.f);
        }
        return pixels;
    }
};
// The drawn map of the whole world, one row per step of latitude, so that the
// globe can read it like the satellite picture.
std::shared_ptr<const SkyPicture> drawnWorld(size_t skin){
    static std::shared_ptr<SkyPicture> made;static size_t look=0;
    if(made && look==skin)return made;
    constexpr int tall=1536;constexpr double miles=102*WorldMap::degree; // 12 degrees north, to both poles.
    const double perDegree=tall*.5/102;
    const int wide=int(std::ceil(2*180*WorldMap::squeeze*perDegree))+2;
    MapLayer flat;
    if(!flat.prepare({L"World",WorldMap::lat,WorldMap::lon},int(miles),320,false,0,{},wide,tall,
                     false,false,false,0,skin) || flat.pixels.empty())return {};
    auto picture=std::make_shared<SkyPicture>();
    picture->width=2048;picture->height=1024;picture->pixels.resize(size_t(2048)*1024);
    for(int y=0;y<1024;++y){
        const double lat=90-(y+.5)*180/1024;
        const int row=std::clamp(int(flat.height*.5-(lat-WorldMap::lat)*perDegree),0,flat.height-1);
        for(int x=0;x<2048;++x){
            const double lon=(x+.5)*360/2048-180;
            const int column=std::clamp(int(flat.width*.5+(lon-WorldMap::lon)*WorldMap::squeeze*perDegree),0,flat.width-1);
            picture->pixels[size_t(y)*2048+x]=flat.pixels[size_t(row)*flat.width+column]|0xff000000u;
        }
    }
    made=picture;look=skin;
    return made;
}
}
bool Wire::spin(const Config& c){
    if(card.open)return false; // A card is over the globe; turning would paint across it.
    if(!page || view!=GlobeView || IsRectEmpty(&globeArea))return false;
    if(!held && c.animate && turnedAt && globeColumn>=0){
        const double ahead=middle+std::min<unsigned long long>(GetTickCount64()-turnedAt,1000)*.003;
        if(globeColumnAt(ahead,globeWide)==globeColumn)return false;
    }
    hits.resize(std::min(globeHits,hits.size()));actions.resize(std::min(globeActions,actions.size()));
    fill(globeArea,ground);
    globeView(globeArea,c);
    GdiFlush();
    return true;
}
bool Wire::grab(POINT p){
    if(onChart(p)){held=scrubbing=true;dragged=false;grabbed=p;return true;}
    if(view!=GlobeView || globeSide<=0)return false;
    const double x=p.x-(globeArea.left+globeArea.right)*.5,y=p.y-(globeArea.top+globeArea.bottom)*.5;
    if(std::hypot(x,y)>globeSide*.5)return false;
    held=true;grabbed=p;
    return true;
}
bool Wire::drag(POINT p){
    if(held && scrubbing){
        dragged=dragged || std::abs(p.x-grabbed.x)>px(3) || std::abs(p.y-grabbed.y)>px(3);
        // Past either end of the chart it reads that end.
        p.x=std::clamp<LONG>(p.x,plot.left,plot.right-1);p.y=std::clamp<LONG>(p.y,plot.top,plot.bottom-1);
        return point(p);
    }
    if(!held || globeSide<=0 || (p.x==grabbed.x && p.y==grabbed.y))return false;
    // The point under the pointer follows it at the middle of the globe.
    const double perPixel=2./globeSide/turn;
    middle=std::remainder(middle-(p.x-grabbed.x)*perPixel,360.);
    tilt=std::clamp(tilt+(p.y-grabbed.y)*perPixel,-75.,75.);
    grabbed=p;
    return true;
}
void Wire::globeView(const RECT& all,const Config& c){
    globeArea=all;globeHits=hits.size();globeActions=actions.size();
    const auto utc=utcSeconds();
    const auto picture=c.globeDrawn?drawnWorld(c.skin):worldPicture(utc);
    const auto jam=c.jammingMap?worldJamming(utc):nullptr;
    const int w=all.right-all.left,h=all.bottom-all.top,side=std::max(16,std::min(w,h)-px(16))&~1;
    const int left=all.left+(w-side)/2,top=all.top+(h-side)/2;
    // One turn in two minutes, unless someone has hold of it.
    const auto ticks=GetTickCount64();
    if(!held && c.animate && turnedAt)middle=std::remainder(middle+std::min<unsigned long long>(ticks-turnedAt,1000)*.003,360.);
    turnedAt=held?0:ticks;
    const double lean=tilt*turn,leanSin=std::sin(lean),leanCos=std::cos(lean);
    if(globeSide!=side || std::abs(globeTiltBuilt-tilt)>=.5){
        globeSide=side;globeWide=0;globeTiltBuilt=tilt;globe.assign(size_t(side)*side,{});
        for(int y=0;y<side;++y)for(int x=0;x<side;++x){
            const double u=(x+.5)*2/side-1,v=1-(y+.5)*2/side,r=u*u+v*v;
            auto& p=globe[size_t(y)*side+x];
            if(r>1)continue;
            const double z=std::sqrt(1-r);
            const double lat=std::asin(std::clamp(v*leanCos+z*leanSin,-1.,1.));
            const double lon=std::atan2(u,z*leanCos-v*leanSin);
            p={float(lat/turn),float(lon/turn),float(.25+.75*std::sqrt(z))};
            p.light=int(p.shade*256);
        }
    }
    GdiFlush();
    // Where each pixel falls in the picture, so that a frame is only look-ups.
    const bool painted=picture && picture->width>0 && picture->height>0;
    // The drawn map stands in where the satellite had no daylight.
    const auto under=painted && !c.globeDrawn?drawnWorld(c.skin):nullptr;
    const bool backed=under && under->width==picture->width && under->height==picture->height;
    if(painted && (globeWide!=picture->width || globeHigh!=picture->height)){
        globeWide=picture->width;globeHigh=picture->height;
        for(auto& p:globe)if(p.shade>0){
            double lon=p.lon;lon-=360*std::floor((lon+180)/360);
            p.column=std::clamp(int((lon+180)/360*globeWide),0,globeWide-1);
            p.row=std::clamp(int((90-p.lat)/180*globeHigh),0,globeHigh-1)*globeWide;
        }
    }
    const int shift=painted?globeColumnAt(middle,globeWide):0;
    globeColumn=painted?shift:-1;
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
                if(backed && unlit(colour))colour=under->pixels[size_t(p->row)+ix];
            }else{
                const double lon=std::remainder(p->lon+middle,360.);
                if(std::fabs(std::remainder(p->lat,30.f))<.4f || std::fabs(std::remainder(lon,30.))<.4)colour=0x2a4460;
            }
            const uint32_t light=uint32_t(p->light);
            *out=0xff000000u|((((colour&0xff00ffu)*light)>>8)&0xff00ffu)|((((colour&0x00ff00u)*light)>>8)&0x00ff00u);
        }
    }
    // Places use the tilt the pixels were built with, so icons stay on their spots.
    const double builtSin=std::sin(globeTiltBuilt*turn),builtCos=std::cos(globeTiltBuilt*turn);
    // A point on the near side, or false when it is round the back.
    auto place=[&](double lat,double lon,int& x,int& y){
        const double a=lat*turn,b=(lon-middle)*turn;
        const double u=std::cos(a)*std::sin(b),v=std::sin(a)*builtCos-std::cos(a)*std::cos(b)*builtSin;
        const double z=std::sin(a)*builtSin+std::cos(a)*std::cos(b)*builtCos;
        x=left+int((u+1)*side/2);y=top+int((1-v)*side/2);
        return z>0;
    };
    static GlobeSprites sprites;
    const int icon=px(22)&~1;
    if(sprites.size!=icon){sprites.size=icon;sprites.made.clear();}
    GdiFlush();
    auto stamp=[&](const vector<uint32_t>& art,int cx,int cy){
        const int x0=cx-icon/2,y0=cy-icon/2;
        for(int j=std::max(0,int(all.top)-y0);j<icon && y0+j<std::min(height,int(all.bottom));++j){
            if(y0+j<0)continue;
            for(int i=std::max(0,-x0);i<icon && x0+i<width;++i){
                const uint32_t src=art[size_t(j)*icon+i],alpha=src>>24;
                if(!alpha)continue;
                uint32_t& dst=bits[size_t(y0+j)*width+x0+i];
                const uint32_t keep=255-alpha;
                dst=0xff000000u|((src&0xffffffu)+
                    ((((dst&0xff00ffu)*keep)>>8)&0xff00ffu)+((((dst&0x00ff00u)*keep)>>8)&0x00ff00u));
            }
        }
    };
    using Gdiplus::Color;using Gdiplus::PointF;
    int x=0,y=0;
    if(jam){
        // Jamming: a struck-through signal, not another square.
        const auto& art=sprites.get(1,[](Gdiplus::Graphics& g,float u){
            Gdiplus::Pen halo(Color(220,20,0,0),3.6f*u),pen(Color(255,255,97,89),1.8f*u);
            for(auto p:{&halo,&pen}){
                g.DrawEllipse(p,-6*u,-6*u,12*u,12*u);g.DrawLine(p,-4.2f*u,4.2f*u,4.2f*u,-4.2f*u);
            }
        });
        for(const auto& cell:jam->cells)
            if(!cell.ring.empty() && cell.share>.10f && place(cell.ring[0].first,cell.ring[0].second,x,y))stamp(art,x,y);
    }
    for(const auto& a:craft)if(place(a.lat,a.lon,x,y)){
        const int step=a.heading>=0?int(std::lround(a.heading/10))%36:36;
        const auto glyph=a.glyph;
        stamp(sprites.get(16+unsigned(glyph)*64+step,[&](Gdiplus::Graphics& g,float u){
            if(step<36)g.RotateTransform(float(step*10));
            g.ScaleTransform(1.25f*u,1.25f*u);
            const Color dark(230,10,8,0),amberInk(255,255,196,64);
            // A dark edge first, so the shape reads on cloud and on sea.
            const auto shape=glyph==Glyph::Generic?Glyph::Jet:glyph;
            for(PointF shift:{PointF(-1,0),PointF(1,0),PointF(0,-1),PointF(0,1)}){
                auto state=g.Save();g.TranslateTransform(shift.X,shift.Y);
                geography::vehicle(g,shape,dark);g.Restore(state);
            }
            geography::vehicle(g,shape,amberInk);
        }),x,y);
    }
    for(const auto& note:c.notes)if(place(note.lat,note.lon,x,y)){
        stamp(sprites.get(2,[](Gdiplus::Graphics& g,float u){
            Gdiplus::SolidBrush ink(Color(255,96,205,255)),dark(Color(255,4,14,23));
            const PointF tail[]={{-4*u,-3*u},{4*u,-3*u},{0,3*u}};
            g.FillPolygon(&ink,tail,3);g.FillEllipse(&ink,-5*u,-9*u,10*u,10*u);
            g.FillEllipse(&dark,-2*u,-6*u,4*u,4*u);
        }),x,y);
        text(small,note.text,x+px(9),y-px(14),px(220),px(16),RGB(96,205,255));
        GdiFlush();
    }
    text(title,L"INT",all.left+px(14),all.top+px(10),px(320),px(28),bright);
    SIZE before{};SelectObject(page,title);GetTextExtentPoint32W(page,L"INT",3,&before);
    text(title,L"MON",all.left+px(14)+before.cx,all.top+px(10),px(120),px(28),brandCyan);
    GetTextExtentPoint32W(page,L"INTMON",6,&before);
    text(title,L"  ·  WORLD",all.left+px(14)+before.cx,all.top+px(10),px(220),px(28),bright);
    wstring key=format(L"AMBER PLANES: %d MILITARY AIRCRAFT REPORTING",int(craft.size()));
    if(jam)key+=L"   ·   RED BARRED CIRCLES: HEAVY GPS JAMMING "+jam->day;
    text(small,key,all.left+px(14),all.top+px(40),w-px(28),px(16),quiet);
    text(small,c.globeDrawn?wstring(L"DRAWN MAP  ·  DRAG TO TURN"):
         picture?L"PICTURE: NASA GIBS, VIIRS, "+picture->day+L"  (A DAY OLD, NOT LIVE)":wstring(L"WAITING FOR THE SATELLITE PICTURE…"),
         all.left+px(14),all.bottom-px(22),w-px(300),px(16),quiet);
    button(all.right-px(230),all.bottom-px(30),c.globeDrawn?L"SATELLITE":L"DRAWN MAP",false,quiet,[this]{
        change=[](Config& c){c.globeDrawn=!c.globeDrawn;};
        globeWide=0;
    });
    button(all.right-px(96),all.bottom-px(30),L"CLOSE",false,quiet,[this]{view=NewsView;ask=CloseGlobe;});
}
