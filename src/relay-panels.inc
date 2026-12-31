    // Custom build: the Deep Space Network and Weather radar panels.
    // Included inside Painter. Both lay themselves out from the room they have.
    void disk(float x,float y,float r,Color c){SolidBrush b(c);g.FillEllipse(&b,x-r,y-r,2*r,2*r);}
    bool accents() const {return surface.motion.panels && config.animate;}
    void fillPath(GraphicsPath& path,Color a,Color b,PointF from,PointF to){
        LinearGradientBrush brush(from,to,a,b);
        brush.SetWrapMode(WrapModeTileFlipXY);
        g.FillPath(&brush,&path);
    }
#include "relay-motion.inc"
#include "relay-fx.inc"
#include "relay-weather.inc"
#include "relay-news.inc"
#include "relay-traffic.inc"
    // A reflector on its mount, aimed along the horizon. Origin at the pivot.
    void antennaDish(float elevation){
        const auto body=Color(11,20,28);
        stroke(-34,36,36,36,faded(ice,190));
        for(float sign:{-1.f,1.f}){
            stroke(sign*5,2,sign*18,33,hot,1.7f);
            stroke(sign*13,33,-sign*9,15,line);
            stroke(sign*9,15,-sign*4,4,line);
            box(sign*17-6,32,12,3,hot);
        }
        stroke(-11,15,11,15,line);
        auto saved=g.Save();
        g.RotateTransform(-elevation);
        stroke(-9,0,9,0,line,5);
        g.TranslateTransform(6,0);
        GraphicsPath bowl;
        bowl.AddBezier(14.f,-31.f,-4.67f,-10.33f,-4.67f,10.33f,14.f,31.f);
        bowl.AddArc(7.f,-31.f,14.f,62.f,90.f,-180.f);
        bowl.CloseFigure();
        SolidBrush solid(body);g.FillPath(&solid,&bowl);
        fillPath(bowl,faded(line,150),faded(line,34),{-1,-31},{24,31});
        for(float t:{.33f,.66f,1.f}){
            float x=14*t*t;
            Pen hoop(t==1?hot:faded(line,150),t==1?1.5f:.8f);
            g.DrawEllipse(&hoop,x-7*t,-31*t,14*t,62*t);
        }
        for(int k=0;k<12;++k){
            float dx=7*cos(k*30*deg),dy=31*sin(k*30*deg);
            Pen rib(faded(k%3?line:hot,k%3?130:210),k%3?.7f:1.1f);
            g.DrawBezier(&rib,0.f,0.f,dx/3,dy/3,(14+2*dx)/3,2*dy/3,14+dx,dy);
        }
        for(float sign:{-1.f,1.f})stroke(14,sign*30,31,0,ice,1.1f);
        box(28,-2.5f,6,5,hot);
        g.Restore(saved);
        disk(0,0,4.8f,body);ring(0,0,4.5f,hot,1.6f);disk(0,0,1.6f,ice);
    }
    void deepSpace(const Instrument& v,size_t index){
        const auto& a=v.links[index];
        const auto* mono=L"Consolas";const auto* face=L"Bahnschrift";
        const float left=9,top=31,right=179+moreX,bottom=132+moreY,s=(bottom-top)/101;
        const float column=std::clamp((right-left)*.36f,66.f,200.f),edge=right-column-7*std::min(s,1.6f);
        const float z=.74f*s,px=left+28*s,floor=bottom-4*s,py=floor-36*z,k=std::min(s,1.7f);

        // Sky, far hills and ground. The same station always has the same view.
        unsigned seed=2166136261u;for(auto ch:a.station)seed=(seed^ch)*16777619u;
        auto random=[&]{seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return float(seed%1000)/1000;};
        const int stars=std::min(90,int(20+(edge-left)*(floor-top)/330));
        for(int i=0;i<stars;++i){
            float x=left+random()*(edge-left),y=top+random()*(floor-top-9*s),r=.35f+.55f*random();
            disk(x,y,r,faded(ice,BYTE(50+150*random()*random())));
        }
        {
            GraphicsPath hills;vector<PointF> ridge;
            for(int i=0;i<=14;++i)ridge.emplace_back(left+(edge-left)*i/14,floor-s*(2+9*random()));
            hills.AddCurve(ridge.data(),int(ridge.size()),.45f);
            hills.AddLine(ridge.back(),PointF(edge,floor));hills.AddLine(PointF(edge,floor),PointF(left,floor));
            hills.CloseFigure();
            fillPath(hills,faded(line,70),faded(line,10),{0,floor-12*s},{0,floor+1});
            Pen crest(faded(line,105),.8f);g.DrawCurve(&crest,ridge.data(),int(ridge.size()),.45f);
        }
        stroke(left,floor,edge,floor,faded(ice,120),.8f);

        // Glide to a new target. The link lights up once the dish is on it.
        float aim=float(a.elevation);
        if(accents()){
            const Tick now=GetTickCount64();
            if(surface.aim<0)surface.aim=aim;
            else{
                float dt=float(std::min<Tick>(60,now-surface.aimed));
                surface.aim+=(aim-surface.aim)*(1-std::exp(-dt/150));
            }
            surface.aimed=now;
            if(std::abs(aim-surface.aim)<.35f)surface.aim=aim;
            else{surface.slewing=true;aim=surface.aim;}
        }
        const bool locked=std::abs(aim-float(a.elevation))<3,active=a.receiving || a.transmitting;
        const float ex=cos(aim*deg),ey=-sin(aim*deg);
        // Elevation scale.
        const float arc=std::min({47*z,edge-px-4,py-top-3});
        {
            Pen scale(faded(ice,95),.75f);g.DrawArc(&scale,px-arc,py-arc,2*arc,2*arc,-90.f,90.f);
            for(int d=0;d<=90;d+=15){
                float c=cos(d*deg),q=-sin(d*deg),in=arc-(d%45?2.2f:4)*k;
                stroke(px+in*c,py+in*q,px+arc*c,py+arc*q,faded(ice,d%45?110:180),.75f);
            }
        }
        const float margin=11*k;
        float reach=1e6f;
        if(ex>.01f)reach=std::min(reach,(edge-margin-px)/ex);
        if(ey<-.01f)reach=std::min(reach,(py-top-margin)/-ey);
        const PointF craft(px+ex*reach,py+ey*reach);
        const auto tint=a.receiving?mint:hot;
        if(active && locked && reach>44*z){
            // The beam narrows from the rim to the spacecraft.
            const float nx=-ey,ny=ex,bx=px+ex*20*z,by=py+ey*20*z,w=29*z;
            GraphicsPath beam;
            PointF shape[]={{bx+nx*w,by+ny*w},craft,{bx-nx*w,by-ny*w}};
            beam.AddPolygon(shape,3);
            fillPath(beam,faded(tint,58),faded(tint,12),{bx,by},craft);
            for(int side:{0,2})stroke(shape[side].X,shape[side].Y,craft.X,craft.Y,faded(tint,46),.7f);
            stroke(px+ex*40*z,py+ey*40*z,craft.X-ex*8*k,craft.Y-ey*8*k,faded(tint,70),.8f);
            const float from=39*z,to=reach-9*k,dash=5*k;
            auto packets=[&](bool down,Color color,float shift,unsigned salt){
                const float travel=to-from-dash;
                if(travel<6)return;
                for(int i=0;i<3;++i){
                    float at=down?to:from+dash,sign=down?-1.f:1.f;
                    PointF head(px+ex*at+nx*shift,py+ey*at+ny*shift),tail(head.X-ex*dash,head.Y-ey*dash);
                    if(accents())animatePath(MotionLayer::Sweep,color,1.9f*k,{head,tail},3,salt,i,{},{ex*travel*sign,ey*travel*sign});
                    else{
                        float t=(float(model.viewUtc%3)/3+i)/3*travel*sign;
                        stroke(head.X+ex*t,head.Y+ey*t,tail.X+ex*t,tail.Y+ey*t,color,1.9f*k);
                    }
                }
            };
            const float apart=a.receiving && a.transmitting?2.4f*k:0;
            if(a.receiving)packets(true,mint,apart,7101);
            if(a.transmitting)packets(false,hot,-apart,7102);
        }
        {
            auto saved=g.Save();
            g.TranslateTransform(px,py);g.ScaleTransform(z,z);
            antennaDish(aim);
            g.Restore(saved);
        }
        if(locked){
            // The spacecraft: a body between two solar panels.
            auto saved=g.Save();
            g.TranslateTransform(craft.X,craft.Y);g.ScaleTransform(k,k);g.RotateTransform(-24);
            for(float sign:{-1.f,1.f}){
                float x=sign<0?-8.2f:3.2f;
                box(x,-1.7f,5,3.4f,faded(line,200));
                stroke(x+2.5f,-1.7f,x+2.5f,1.7f,Color(11,20,28),.6f);
                stroke(sign*1.8f,0,sign*3.2f,0,ice,.8f);
            }
            box(-1.9f,-2.3f,3.8f,4.6f,active?hot:ice);
            g.Restore(saved);
            if(active){
                vector<PointF> halo;
                for(int i=0;i<=20;++i)halo.emplace_back(craft.X+9.5f*k*cos(i*18*deg),craft.Y+9.5f*k*sin(i*18*deg));
                if(accents())animatePath(MotionLayer::Pulse,faded(tint,190),1.1f,std::move(halo),2,7103);
                else ring(craft.X,craft.Y,9.5f*k,faded(tint,150),1);
            }
        }
        label(format(L"EL %.0f°",a.elevation),left+1,top+6,46,9.6f,ice,false,mono);

        // Facts.
        const float x0=right-column,f=std::min(1+(s-1)*.42f,1.6f);
        float y=top+6;
        const auto* known=spacecraft(a.craft);
        label(format(L"%02u/%02u",unsigned(index+1),unsigned(v.links.size())),x0,y,column,10.f,ice,true,mono);
        if(!a.band.empty())label(a.band+L"-BAND",x0,y,column-32,9.6f,ice,false,face,true);
        y+=15*f;
        decodeLabel(unsigned(l.focus)*16+2,known?wstring(known->name):a.craft,x0,y,column,std::min(17*f,column*.2f),hot,false,face,true);
        y+=13*f;
        label(known?wstring(known->where):a.craft,x0,y,column,9.6f*std::min(f,1.25f),ice,false,face,true);
        y+=9*f;
        const float pill=(column-5)/2,tall=12*std::min(f,1.3f);
        auto state=[&](const wchar_t* name,float x,bool on,Color color){
            if(on)box(x,y,pill,tall,color);
            else{Pen outline(faded(ice,75),.8f);g.DrawRectangle(&outline,x,y,pill,tall);}
            label(name,x,y+tall/2+.5f,pill,9.4f*std::min(f,1.25f),on?Color(9,18,24):faded(ice,130),false,face,true,true,FontStyleBold);
        };
        state(L"RECEIVE",x0,a.receiving,mint);state(L"SEND",x0+pill+5,a.transmitting,hot);
        y+=tall+5*f;
        const double level=a.power<0?(a.power+180)/120:a.power/100;
        const int cells=std::max(12,int(column/5));
        const float meter=6*f;
        for(int i=0;i<cells;++i)box(x0+column*i/cells,y,column/cells-1.4f,meter,i<level*cells?(i>cells*.8?hot:line):faded(line,42));
        y+=meter+7*f;
        if(a.power && y<bottom-4){
            if(column>85)label(L"SIGNAL",x0,y,column*.5f,9.2f*std::min(f,1.2f),ice,false,face);
            label(a.power<0?format(L"%.0f dBm",a.power):format(L"%.1f kW",a.power),x0+column*.35f,y,column*.65f,10*std::min(f,1.2f),hot,true,mono,true);
            y+=9*f;
        }
        // Who else is on the line, by station, then the signal's history.
        vector<std::pair<wstring,vector<size_t>>> sites;
        for(size_t i=0;i<v.links.size();++i){
            auto it=std::find_if(sites.begin(),sites.end(),[&](auto& e){return e.first==v.links[i].station;});
            if(it==sites.end())it=sites.insert(sites.end(),{v.links[i].station,{}});
            it->second.push_back(i);
        }
        const float row=11.5f*std::min(f,1.25f),list=row*sites.size()+3;
        float room=bottom-y;
        const bool roster=room>=list;
        if(roster)room-=list;
        if(a.history.size()>1 && room>16){
            Instrument series;series.trace.assign(a.history.begin(),a.history.end());
            const float height=std::min(room-6,46*f);
            graph(series,x0,y,column,height);
            y+=height+6;
        }
        if(roster){
            y=std::max(y+row/2,bottom-list+row/2+1);
            for(auto& site:sites){
                bool here=site.first==a.station;
                wstring names;
                for(auto i:site.second){
                    if(names.find(v.links[i].craft)!=wstring::npos)continue;
                    if(!names.empty())names+=L" ";
                    names+=v.links[i].craft;
                }
                label(site.first,x0,y,column*.41f,8.8f*std::min(f,1.2f),here?mint:ice,false,face,true);
                label(names,x0+column*.43f,y,column*.57f,8.8f*std::min(f,1.2f),here?hot:faded(ice,190),true,mono,true);
                y+=row;
            }
        }
    }
    void bolt(float x,float y,float r,Color c){
        polygon({{x+.25f*r,y-1.1f*r},{x-.62f*r,y+.18f*r},{x-.08f*r,y+.18f*r},{x-.28f*r,y+1.1f*r},{x+.62f*r,y-.24f*r},{x+.06f*r,y-.24f*r}},c);
    }
    void rainPanel(const Instrument& v){
        const auto* mono=L"Consolas";const auto* face=L"Bahnschrift";
        const float cx=94+moreX/2,cy=78+moreY/2,radius=43+moreY/2,span=float(std::max(1.,v.range)),k=std::min(1+moreY/150,1.6f);
        const Tick now=model.viewUtc;
        auto state=g.Save();g.SetClip(RectF(8,30,172+moreX,95+moreY),CombineModeIntersect);
        auto& map=featureMap?*featureMap:surface.regionalMaps[l.focus];
        const bool loaded=backdrop(map,int(std::lround(span)),true);
        const size_t shown=v.frameAt(now);
        if(shown<v.frames.size())if(int side=v.frames[shown].side()){
            Bitmap frame(side,side,side*4,PixelFormat32bppPARGB,reinterpret_cast<BYTE*>(const_cast<uint32_t*>(v.frames[shown].data())));
            g.DrawImage(&frame,RectF(cx-2*radius,cy-2*radius,4*radius,4*radius));
        }
        for(float r:{radius/2,radius})ring(cx,cy,r-.5f,faded(ice,r==radius?120:80),.75f);
        stroke(cx,31,cx,125+moreY,faded(ice,50),.6f);stroke(8,cy,180+moreX,cy,faded(ice,50),.6f);
        // The viewer's own city always comes first.
        const auto home=config.place.name;
        const float homeWidth=textWidth(home,11.5f*k,face,FontStyleBold)+6;
        const RectF homeBox(cx+5*k,cy-7*k,homeWidth,14*k);
        vector<RectF> taken{homeBox,{8,112+moreY,58,14},{118+moreX,29,62,14}};
        if(loaded)cityLabels(map,true,nullptr,0,&taken);
        // Flashes from the last half hour, newest brightest and on top.
        unsigned near10=0,within=0;const Strike* closest=nullptr;
        vector<const Strike*> flashes;
        for(auto& f:v.strikes){
            if(f.utc+1800<=now)continue;
            if(f.miles<=span){++within;if(!closest || f.miles<closest->miles)closest=&f;}
            if(f.miles<=10)++near10;
            flashes.push_back(&f);
        }
        std::sort(flashes.begin(),flashes.end(),[](auto* a,auto* b){return a->utc<b->utc;});
        const Color fresh(255,246,150),recent(255,190,70),older(205,120,60);
        unsigned pulses=0;
        for(size_t i=0;i<flashes.size();++i){
            auto& f=*flashes[i];
            float r=radius*f.miles/span,x=cx+r*sin(f.bearing*deg),y=cy-r*cos(f.bearing*deg);
            if(x<10 || x>178+moreX || y<32 || y>123+moreY)continue;
            Tick age=now>f.utc?now-f.utc:0;
            if(age<300){
                disk(x,y,5*k,faded(fresh,30));bolt(x,y,4.4f*k,fresh);
                if(accents() && flashes.size()-i<=8 && pulses++<8){
                    vector<PointF> halo;
                    for(int j=0;j<=16;++j)halo.emplace_back(x+6*k*cos(j*22.5*deg),y+6*k*sin(j*22.5*deg));
                    animatePath(MotionLayer::Pulse,faded(fresh,210),1.1f,std::move(halo),1,7300+pulses,0);
                }
            }else if(age<900)bolt(x,y,3.5f*k,recent);
            else bolt(x,y,2.8f*k,faded(older,220));
        }
        // Drop a dark edge behind the home name so it reads over heavy rain.
        for(float dx:{-1.f,1.f})for(float dy:{-1.f,1.f})
            label(home,homeBox.X+2+dx*.8f,cy+dy*.8f,homeWidth,11.5f*k,Color(200,2,10,16),false,face,false,false,FontStyleBold);
        label(home,homeBox.X+2,cy,homeWidth,11.5f*k,hot,false,face,false,false,FontStyleBold);
        ring(cx,cy,3.6f*k,Color(200,2,10,16),2.6f);ring(cx,cy,3.6f*k,mint,1.3f);disk(cx,cy,1.4f*k,hot);
        label(L"N",10,37,10,10,ice);stroke(13,44,13,53,ice);
        polygon({{10,47},{13,42},{16,47}},ice);
        label(format(L"%.0f %ls",span,config.tr(L"MI")),129+moreX,36,49,9.5f,ice,true,mono);
        label(L"RainViewer",10,119+moreY,58,8.2f,faded(ice,170),false,face);
        // Where the loop is, oldest to newest.
        const size_t n=v.frames.size();
        if(n>1 && !v.still())for(size_t i=0;i<n;++i)box(178+moreX-float(n-i)*7,119+moreY,5,2.4f,i==shown?mint:faded(ice,85));
        if(accents()){
            vector<PointF> wedge{{cx,cy}};
            for(int i=0;i<=8;++i)wedge.emplace_back(cx+radius*sin(i*4*deg),cy-radius*cos(i*4*deg));
            animatePath(MotionLayer::Rotate,faded(mint,16),0,wedge,7,7200,0,{cx,cy});
            vector<PointF> tip{{cx,cy}};
            for(int i=5;i<=8;++i)tip.emplace_back(cx+radius*sin(i*4*deg),cy-radius*cos(i*4*deg));
            animatePath(MotionLayer::Rotate,faded(mint,22),0,std::move(tip),7,7200,0,{cx,cy});
            animatePath(MotionLayer::Rotate,faded(mint,150),1.1f,{{cx,cy},{cx+radius*sinf(32*deg),cy-radius*cosf(32*deg)}},7,7200,0,{cx,cy});
        }
        g.Restore(state);
        if(moreY)g.TranslateTransform(0,moreY);
        stroke(9,130,179+moreX,130,faded(line,165));
        label(v.headline.empty()?v.caption:v.headline,10,140,116+moreX,12.2f,hot,false,face,true);
        label(config.timeLabel(shown<v.times.size()?v.times[shown]:v.stamp),126+moreX,140,53,11.f,mint,true,mono,true);
        if(!v.strikesKnown)label(L"Lightning not available",10,154,169+moreX,10.4f,faded(ice,170),false,face,true);
        else if(!closest)label(L"No lightning in the last 30 min",10,154,169+moreX,10.4f,ice,false,face,true);
        else{
            const auto alarm=near10?red:recent;
            bolt(14,154,4.4f,alarm);
            label(format(within==1?L"%u strike":L"%u strikes",within),22,154,70+moreX/2,11,alarm,false,face,true);
            label(format(closest->miles<10?L"nearest %.1f mi":L"nearest %.0f mi",closest->miles),92+moreX/2,154,87+moreX/2,11,alarm,true,face,true);
        }
    }
