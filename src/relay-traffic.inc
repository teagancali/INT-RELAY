    // Custom build: Air Traffic, Marine Traffic and Satellites. Inside Painter.
    static Color altitudeColor(const std::optional<int>& feet){
        if(!feet)return Color(196,214,226);
        const Color stops[]={{255,150,70},{255,218,110},{140,240,170},{110,212,255},{176,170,255}};
        const float at[]={0,5000,14000,27000,41000};
        const float h=std::clamp(float(*feet),0.f,41000.f);
        for(int i=1;i<5;++i)if(h<=at[i])return blend(stops[i-1],stops[i],(h-at[i-1])/(at[i]-at[i-1]));
        return stops[4];
    }
    static wstring thousands(int v){
        auto text=std::to_wstring(std::abs(v));
        for(int i=int(text.size())-3;i>0;i-=3)text.insert(size_t(i),L",");
        return v<0?L"-"+text:text;
    }
    void mapTitle(const wchar_t* name,float chip){
        polygon({{7,7},{chip,7},{chip-8,25},{7,25}},line);
        const bool dark=line.GetR()*3+line.GetG()*6+line.GetB()<850;
        label(config.tr(name),11,16,chip-20,11.5f,dark?Color(245,245,245):Color(23,9,2),false,L"Bahnschrift",true);
        label(config.place.name,chip,16,180+moreX-chip,12.6f,ice,true,L"Segoe UI",true);
    }
    void corners(){
        // Lock-on brackets.
        for(float sx:{-1.f,1.f})for(float sy:{-1.f,1.f}){
            stroke(sx*9.5f,sy*9.5f,sx*5,sy*9.5f,hot,1.2f);stroke(sx*9.5f,sy*9.5f,sx*9.5f,sy*5,hot,1.2f);
        }
    }
    template<class GridType,class Target>
    void trafficScope(const GridType& grid,const vector<Target>& contacts){
        constexpr bool marine=std::is_same_v<Target,Vessel>;
        const auto* mono=L"Consolas";const auto* face=L"Bahnschrift";
        mapTitle(marine?L"MARINE TRAFFIC":L"AIR TRAFFIC",marine?109.f:91.f);
        const float cx=94+moreX/2,cy=78+moreY/2,extent=43+moreY/2;
        const auto status=grid.status(GetTickCount64());
        int range=GridType::radius;
        if(!status && !contacts.empty()){
            double farthest=0;
            for(auto& c:contacts)farthest=std::max(farthest,c.miles);
            if constexpr(marine)if(farthest>range)range=std::min(12438,int(std::ceil(farthest/25.))*25);
            for(int r:{2,5,10,15,20,25,35})if(r<range && farthest<=r){range=r;break;}
        }
        auto clip=g.Save();
        g.SetClip(RectF(8,30,172+moreX,95+moreY),CombineModeIntersect);
        auto& map=featureMap?*featureMap:marine?surface.seaMap:surface.airMap;
        const bool mapped=(marine?config.marineMap:config.aircraftMap) && backdrop(map,range,true);
        bezel(cx,cy,extent);
        label(L"N",10,37,10,10,ice);polygon({{10,47},{13,42},{16,47}},ice);stroke(13,44,13,53,ice);
        label(format(L"%d %ls",range,config.tr(L"MI")),132+moreX,36,46,10,ice,true,mono,true);

        // Where everything is right now, by its last report, speed and heading.
        const size_t n=contacts.size(),selected=n?grid.index%n:0;
        const float perMile=extent/range;
        vector<PointF> points(n),speed(n);
        vector<float> ahead(n,0.f);
        const float elapsed=model.viewUtc>grid.stamp?float(model.viewUtc-grid.stamp):0,most=marine?300.f:240.f;
        for(size_t i=0;i<n;++i){
            const auto& c=contacts[i];
            const float r=float(c.miles)*perMile,a=float(c.bearing*deg);
            points[i]={cx+r*sinf(a),cy-r*cosf(a)};
            double knots=0,age=elapsed;
            if constexpr(marine)knots=c.stationary?0:std::max(0.,c.speed);
            else{knots=c.groundSpeedKt.value_or(0);age+=std::min(c.age,30u);}
            if(accents() && c.track>=0 && knots>0){
                const float v=float(knots*1.150779448/3600)*perMile;
                speed[i]={v*sinf(float(c.track*deg)),-v*cosf(float(c.track*deg))};
                float until=most;
                // Do not fly an aircraft on final approach past its runway.
                if constexpr(!marine)if(c.altitudeFt && *c.altitudeFt<4000 && c.verticalFpm.value_or(0)<-200)
                    until=std::min(most,60.f**c.altitudeFt/-*c.verticalFpm);
                const float t=std::min(float(age),until);
                ahead[i]=until-t;
                points[i].X+=speed[i].X*t;points[i].Y+=speed[i].Y*t;
            }
        }
        const vector<RectF> legend{{8,66+moreY*.5f,38,58+moreY*.5f}};
        if(mapped)cityLabels(map,true,points.data(),n,!marine && moreY>45?&legend:nullptr);
        if(!status && marine)beam(cx,cy,extent,mint,11,7801);
        auto color=[&](const Target& c){
            if(c.emergencyService())return red;
            if constexpr(marine)return c.stationary?blend(ice,Color(90,120,140),.45f):Color(120,232,206);
            else return altitudeColor(c.altitudeFt);
        };
        auto marker=[&](size_t i){
            const auto& c=contacts[i];
            const bool active=i==selected;
            const Color tint=color(c);
            float nearest=1e6f;
            for(size_t j=0;j<n;++j)if(i!=j)nearest=std::min(nearest,std::hypot(points[i].X-points[j].X,points[i].Y-points[j].Y));
            double direction=c.track;
            if constexpr(marine)if(c.heading>=0 && (c.stationary || direction<0))direction=c.heading;
            const auto glyph=[&](){if constexpr(marine)return c.glyph();else return c.glyph;}();
            const float pace=std::hypot(speed[i].X,speed[i].Y);
            const bool named=!active && moreX>55 && nearest>24;
            const bool flip=points[i].X>cx+(172+moreX)*.18f;
            unsigned id;
            if constexpr(marine)id=c.mmsi;else id=c.address;
            if(!id)id=unsigned(i+1);
            const float wide=active?70.f:named?46.f:15.f,tall=active?27.f:15.f;
            glide(id,points[i],speed[i],ahead[i],wide,tall,[&](Painter& p){
                auto saved=p.g.Save();
                if(active){p.disk(0,0,8.5f,Color(170,6,14,22));p.corners();}
                if(direction>=0){
                    p.g.RotateTransform(float(direction));
                    // Behind: a fading wake. Ahead: where it will be in a minute.
                    const float lead=std::clamp(pace*60,0.f,active?22.f:9.f);
                    if(lead>2)p.stroke(0,-7,0,-7-lead,faded(tint,active?210:130),active?1.1f:.8f);
                    if(pace>0)for(int k=0;k<4;++k)p.stroke(0,7+k*1.9f,0,8.3f+k*1.9f,faded(tint,BYTE(170-k*42)),1.5f-k*.2f);
                    p.g.ScaleTransform(active?1.f:.82f,active?1.f:.82f);
                    if(!geography::vehicle(p.g,glyph,tint)){
                        if(marine)p.polygon({{0,-6.5f},{3,-2},{2.7f,5},{-2.7f,5},{-3,-2}},tint);
                        else p.polygon({{0,-6.3f},{1,-5},{1,-2.1f},{5.6f,.8f},{5.6f,2},{1,1},{.7f,4},{2.4f,5.1f},{2.4f,6},{0,5.5f},
                                        {-2.4f,6},{-2.4f,5.1f},{-.7f,4},{-1,1},{-5.6f,2},{-5.6f,.8f},{-1,-2.1f},{-1,-5}},tint);
                    }
                }else p.disk(0,0,2.8f,tint);
                p.g.Restore(saved);
                if(!active && !named)return;
                if(named){
                    p.haloText(c.call,flip?-46.f:9.f,-6,37,7.8f,faded(tint,220),flip,mono);
                    return;
                }
                // The controller's data block.
                wstring second;
                if constexpr(marine)second=c.speed>=0?format(L"%.1f kt",c.speed):L"";
                else{
                    if(c.altitudeFt)second=thousands(*c.altitudeFt);
                    if(c.verticalFpm && std::abs(*c.verticalFpm)>=300)second+=*c.verticalFpm>0?L"↑":L"↓";
                    if(c.groundSpeedKt)second+=format(L" %d",*c.groundSpeedKt);
                }
                const float w=std::min(56.f,std::max(p.textWidth(c.call,9.8f,mono,FontStyleBold),p.textWidth(second,8.8f,mono))+6);
                const float x=flip?-12-w:12,h=second.empty()?12.f:21.f;
                p.stroke(flip?-8.f:8.f,-8,x+(flip?w:0),-13,faded(tint,200),.8f);
                p.box(x,-25,w,h,Color(222,5,13,20));p.box(flip?x+w-1.5f:x,-25,1.5f,h,tint);
                p.label(c.call,x+4,-18.6f,w-6,9.8f,hot,false,mono,true,false,FontStyleBold);
                p.label(second,x+4,-9,w-6,8.8f,tint,false,mono,true);
            });
        };
        if(!status && n){
            for(size_t i=0;i<n;++i)if(i!=selected)marker(i);
            marker(selected);
            label(config.timeLabel(grid.stamp),118+moreX,119+moreY,60,10,mint,true,mono);
            if constexpr(!marine)if(moreY>45){
                // What the colors mean.
                const float x=11,h=std::min(46.f,moreY*.5f),y=118+moreY-h;
                for(int i=0;i<16;++i)box(x,y+h*i/16,3,h/16+.4f,altitudeColor(int(41000*(1-i/15.f))));
                haloText(L"41k ft",x+6,y+3,34,8,ice);haloText(L"0",x+6,y+h-3,20,8,ice);
            }
        }
        g.Restore(clip);
        stroke(8,129+moreY,180+moreX,129+moreY,faded(line,185));
        if(status || !n){
            wstring note=config.tr(status?status:(config.alertsOnly?L"No matching alerts":marine?L"No recent vessels":L"No aircraft reported"));
            if constexpr(!marine)if(status)note=grid.caption(config,GetTickCount64());
            label(note,10,moreY+140,168+moreX,11.7f,ice,false,L"Segoe UI",true);
            if constexpr(marine)label(L"Data: AISHub contributors",9,154+moreY,170+moreX,9.7f,ice,false,face,true);
            return;
        }
        const auto& c=contacts[selected];
        const Color tint=color(c);
        label(c.call,10,139+moreY,72+moreX*.4f,13.4f,hot,false,mono,true,false,FontStyleBold);
        if constexpr(marine){
            label(format(L"%.1f %ls",c.miles,config.tr(L"MI")),121+moreX,139+moreY,58,12,ice,true,mono,true);
            label(format(L"%u of %u",unsigned(selected+1),unsigned(n)),84+moreX*.45f,139+moreY,50,9.8f,mint,false,face);
            label(L"Data: AISHub contributors",10,153+moreY,119+moreX,9.7f,ice,false,face,true);
            label(L"aishub.net",130+moreX,153+moreY,49,9.5f,ice,true,face,true);
        }else{
            label(c.description(config,true),84+moreX*.42f,139+moreY,95+moreX*.58f,10.6f,c.emergencyService()?red:ice,true,face,true);
            wstring height=c.altitudeFt?thousands(*c.altitudeFt)+L" ft":L"altitude —";
            if(c.verticalFpm && std::abs(*c.verticalFpm)>=300)height+=*c.verticalFpm>0?L" ↑":L" ↓";
            const float cell=(170+moreX)/3;
            label(height,10,153+moreY,cell+6,11.2f,tint,false,face,true);
            if(c.groundSpeedKt)label(format(L"%.0f mph",*c.groundSpeedKt*1.150779448),10+cell+8,153+moreY,cell-10,11.2f,hot,false,face,true);
            label(format(L"%.1f %ls",c.miles,L"mi away"),10+2*cell,153+moreY,cell-1,11.2f,ice,true,face,true);
        }
    }
    void satelliteScope(){
        const auto& grid=model.satellites;
        const auto& objects=model.cardSatellites();
        const auto* mono=L"Consolas";const auto* face=L"Bahnschrift";
        mapTitle(L"SATELLITES",91);
        const float cx=94+moreX/2,cy=78+moreY/2,extent=43+moreY/2;
        auto status=grid.status(utcSeconds());
        if(!status && objects.empty())status=L"No matching alerts";
        int range=500,span=90;
        if(!status){
            double farthest=0,lowest=0;
            for(const auto& s:objects){farthest=std::max(farthest,s.groundMiles());lowest=std::max(lowest,90-s.elevation);}
            for(int r:{25,50,100,150,200,300,400,500,750,1000,1500,2000,3000,4000,5000,6250})if(farthest<=r){range=r;break;}
            for(int angle:{15,30,45,60,90})if(lowest<=angle){span=angle;break;}
        }
        auto clip=g.Save();
        g.SetClip(RectF(8,30,172+moreX,95+moreY),CombineModeIntersect);
        auto& map=featureMap?*featureMap:surface.satMap;
        const bool mapped=config.satelliteMap && backdrop(map,range,true);
        if(!mapped){
            unsigned seed=31337;
            auto random=[&]{seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return float(seed%1000)/1000;};
            for(int i=0,stars=int(50+moreX*.4f);i<stars;++i)disk(9+random()*(170+moreX),31+random()*(93+moreY),.3f+.5f*random(),faded(ice,BYTE(40+130*random()*random())));
        }
        bezel(cx,cy,extent);
        label(L"N",10,37,10,10,ice);polygon({{10,47},{13,42},{16,47}},ice);stroke(13,44,13,53,ice);
        label(mapped?format(L"%d %ls",range,config.tr(L"MI")):format(L"≥%d°",90-span),130+moreX,36,48,10,ice,true,mono,true);
        if(status){
            if(mapped)cityLabels(map,true);
            g.Restore(clip);
            stroke(8,129+moreY,180+moreX,129+moreY,faded(line,185));
            label(config.tr(status),10,146+moreY,168+moreX,11.7f,ice,false,L"Segoe UI",true);
            return;
        }
        const size_t n=objects.size(),active=grid.index%n;
        const float elapsed=std::min(8.f,model.viewUtc>grid.sky.computed?float(model.viewUtc-grid.sky.computed):0.f);
        vector<PointF> points(n),speed(n);
        for(size_t i=0;i<n;++i){
            const auto& s=objects[i];
            const float a=float(s.bearing*deg),r=float(mapped?s.groundMiles()/range:(90-s.elevation)/span)*extent;
            points[i]={cx+r*sinf(a),cy-r*cosf(a)};
            if(mapped && s.ahead && accents()){
                const float m=extent/range,d=float(s.groundMiles())*m,h=float(Satellite::horizon);
                speed[i]={(float(s.ahead->east)*m-d*sinf(a))/h,(-float(s.ahead->north)*m+d*cosf(a))/h};
                points[i].X+=speed[i].X*elapsed;points[i].Y+=speed[i].Y*elapsed;
            }
        }
        if(mapped)cityLabels(map,true,points.data(),n);
        ripple(cx,cy,extent*.12f,7,faded(mint,120),1,5,7810);
        auto id=[&](size_t i){return objects[i].id?objects[i].id:unsigned(i+1);};
        auto marker=[&](size_t i){
            const bool chosen=i==active;
            const auto& s=objects[i];
            float nearest=1e6f;
            for(size_t j=0;j<n;++j)if(j!=i)nearest=std::min(nearest,std::hypot(points[i].X-points[j].X,points[i].Y-points[j].Y));
            const Color tint=chosen?mint:ice;
            const bool flip=points[i].X>cx+(172+moreX)*.12f,named=chosen || (moreX>55 && nearest>40);
            const float wide=named?86.f:34.f,pace=std::hypot(speed[i].X,speed[i].Y);
            glide(id(i),points[i],speed[i],8,wide,pace>0?34.f:14.f,[&](Painter& p){
                if(pace>0){
                    // A streak behind each one shows which way it is crossing.
                    const float reach=std::clamp(pace*38,10.f,32.f)/pace,ex=-speed[i].X*reach,ey=-speed[i].Y*reach;
                    LinearGradientBrush fade(PointF(0,0),PointF(ex*1.02f,ey*1.02f),faded(tint,190),faded(tint,0));
                    Pen tail(&fade,1.8f);p.g.DrawLine(&tail,0.f,0.f,ex,ey);
                }
                auto saved=p.g.Save();
                if(chosen){p.disk(0,0,8.5f,Color(170,6,14,22));p.corners();}
                float heading=-32;
                if(speed[i].X || speed[i].Y)heading=atan2f(speed[i].Y,speed[i].X)/float(deg)+90;
                p.g.RotateTransform(heading);
                if(!chosen)p.g.ScaleTransform(.86f,.86f);
                p.stroke(-4,0,4,0,tint);
                for(float x:{-7.f,2.6f}){p.box(x,-2,4.4f,4,faded(Color(94,160,255),230));p.stroke(x+2.2f,-2,x+2.2f,2,Color(8,18,34),.6f);}
                p.box(-1.7f,-2.6f,3.4f,5.2f,chosen?hot:tint);
                p.disk(0,3.4f,1,tint);
                p.g.Restore(saved);
                if(!named)return;
                auto name=s.name.substr(0,s.name.find(L" [DTC]"));
                p.haloText(name,flip?-86.f:12.f,-7,74,chosen?9.4f:7.8f,chosen?hot:faded(ice,210),flip,mono,true);
            });
        };
        for(size_t i=0;i<n;++i)if(i!=active)marker(i);
        marker(active);
        tether(id(active),{cx,cy},points[active],faded(mint,130),.9f);
        if(grid.sky.cached)label(config.tr(L"CACHED"),9,119+moreY,40,9.5f,mint,false,mono,true);
        label(format(L"%u of %u",unsigned(active+1),unsigned(n)),133+moreX,119+moreY,45,10,mint,true,face);
        g.Restore(clip);
        stroke(8,129+moreY,180+moreX,129+moreY,faded(line,185));
        // Name, purpose, and how high above the horizon to look.
        const auto& s=objects[active];
        const float gx=151+moreX,gy=157+moreY,q=22,a=float(std::clamp(s.elevation,0.,90.)*deg);
        Pen arc(faded(ice,110),.8f);g.DrawArc(&arc,gx-q,gy-q,2*q,2*q,-90.f,90.f);
        stroke(gx,gy,gx+q+2,gy,faded(ice,110),.8f);
        for(int d=0;d<=90;d+=15)stroke(gx+(q-3)*cosf(d*float(deg)),gy-(q-3)*sinf(d*float(deg)),gx+q*cosf(d*float(deg)),gy-q*sinf(d*float(deg)),faded(ice,150),.7f);
        stroke(gx,gy,gx+q*cosf(a),gy-q*sinf(a),mint,1.5f);disk(gx+q*cosf(a),gy-q*sinf(a),2,mint);
        const float text=gx-14;
        label(s.name.substr(0,s.name.find(L" [DTC]")),10,139+moreY,text-12,13,hot,false,mono,true,false,FontStyleBold);
        const auto type=s.purpose();
        label(type?config.tr(type):format(s.id<100000?L"NORAD %u":L"#%u",s.id),10,153+moreY,(text-10)*.5f,10.6f,ice,false,face,true);
        label(format(L"%.0f mi · %.0f° up",s.miles,s.elevation),10+(text-10)*.5f,153+moreY,(text-10)*.5f,10.6f,mint,true,face,true);
    }
