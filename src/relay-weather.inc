    // Custom build: the Weather panel, a live scene of the sky outside.
    void weatherPanel(const Reading& r){
        const auto& f=*model.sample.forecast;
        const auto* face=L"Bahnschrift";
        const float left=8,right=180+moreX,top=29,end=159+moreY,W=right-left;
        const bool big=moreY>30;
        const float floor=big?top+(end-top)*(moreY<60?.42f:.48f):top+84,H=floor-top,k=std::min(H/84,1.7f);
        const Tick now=model.viewUtc?model.viewUtc:utcSeconds();
        const int code=f.currentCode;
        const bool storm=code>=95,snow=(code>=71&&code<=77)||code==85||code==86,fog=code==45||code==48;
        const bool rain=!snow && code>=51;
        const float cover=code<=0?0.f:code==1?.15f:code==2?.42f:storm?1.f:rain?.92f:code==3||snow?.82f:.7f;

        polygon({{7,7},{98,7},{90,25},{7,25}},line);
        const bool dark=line.GetR()*3+line.GetG()*6+line.GetB()<850;
        label(r.title,12,16,79,11.7f,dark?Color(245,245,245):Color(23,9,2));
        label(config.place.name,98,16,82+moreX,12.6f,ice,true,L"Segoe UI",true);

        // The sky, from the sun's real height and today's cloud.
        const float sun=float(night::sunElevation(config.place,now));
        const float day=std::clamp((sun+7)/15,0.f,1.f),dusk=std::max(0.f,1-std::abs(sun-1)/9)*(1-.55f*cover);
        Color high=blend(Color(3,8,20),Color(14,62,122),day),low=blend(Color(15,30,60),Color(92,160,204),day);
        high=blend(high,blend(Color(10,14,22),Color(52,68,86),day),cover*.85f);
        low=blend(low,blend(Color(28,36,50),Color(118,134,150),day),cover*.85f);
        high=blend(high,Color(58,44,92),dusk*.55f);low=blend(low,Color(236,120,62),dusk*.8f);
        auto state=g.Save();
        g.SetClip(RectF(left,top,W,H),CombineModeIntersect);
        {
            LinearGradientBrush sky(PointF(0,top),PointF(0,floor),high,low);
            sky.SetWrapMode(WrapModeTileFlipXY);
            g.FillRectangle(&sky,left,top,W,H);
        }
        unsigned seed=977;
        auto random=[&]{seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return float(seed%1000)/1000;};
        const auto firstTrack=surface.motion.tracks.size();
        if(day<.6f && cover<.8f){
            const int stars=int(34+W*H/420);
            for(int i=0;i<stars;++i){
                const float x=left+random()*W,y=top+random()*H*.75f,q=(.3f+.55f*random())*std::min(k,1.3f);
                const BYTE a=BYTE((70+170*random()*random())*(1-day/.6f)*(1-cover*.6f));
                if(accents() && i%9==0)animatePath(MotionLayer::Pulse,Color(a,225,238,255),0,{{x,y-1.7f*q},{x+1.3f*q,y},{x,y+1.7f*q},{x-1.3f*q,y}},2+i%4,7420+i);
                else disk(x,y,q,Color(a,214,232,255));
            }
        }
        auto glow=[&](float x,float y,float radius,Color c){
            GraphicsPath area;area.AddEllipse(x-radius,y-radius,2*radius,2*radius);
            PathGradientBrush light(&area);
            Color rim(0,c.GetR(),c.GetG(),c.GetB());int n=1;
            light.SetCenterColor(c);light.SetSurroundColors(&rim,&n);
            g.FillPath(&light,&area);
        };
        const int clock=int((f.cityMinutes(now)%1440+1440)%1440);
        if(sun>-3){
            float t=.5f;
            if(f.sunrise>=0 && f.sunset>f.sunrise)t=std::clamp(float(clock-f.sunrise)/(f.sunset-f.sunrise),0.f,1.f);
            const float x=left+W*(.5f+.42f*t),y=floor-15*k-sinf(t*180*float(deg))*(H-40*k),q=9.5f*k;
            const Color gold=blend(Color(255,226,120),Color(255,150,70),dusk);
            if(cover>.8f)glow(x,y,q*3.4f,faded(gold,50));
            else glow(x,y,q*4.6f,faded(gold,BYTE(150*(1-cover*.55f))));
            if(cover<.8f){
                vector<PointF> rays;
                for(int i=0;i<32;++i){
                    const float a=i*11.25f*float(deg),reach=i%4==0?q*2.15f:i%2==0?q*1.75f:q*1.15f;
                    rays.emplace_back(x+reach*cosf(a),y+reach*sinf(a));
                }
                if(accents())animatePath(MotionLayer::Rotate,faded(gold,58),0,std::move(rays),70,7440,0,{x,y});
                else{SolidBrush b(faded(gold,58));g.FillPolygon(&b,rays.data(),int(rays.size()));}
            }
            if(cover<.8f){
                disk(x,y,q,faded(gold,BYTE(255-90*cover)));
                disk(x-q*.2f,y-q*.2f,q*.62f,Color(BYTE(130-60*cover),255,250,214));
            }
        }else if(cover<.8f){
            // Tonight's phase.
            const double age=std::fmod((double(now)-double(unixBase)-947182440.)/86400/29.530588853,1.);
            const float phase=float(age*360),x=right-26*k,y=top+22*k,q=9.5f*k;
            glow(x,y,q*3.6f,Color(BYTE(70*(1-cover*.6f)),190,212,240));
            disk(x,y,q,Color(120,30,42,62));
            vector<PointF> limb;
            const float side=phase<180?1.f:-1.f,edge=cosf(phase*float(deg));
            for(int i=-90;i<=90;i+=6)limb.emplace_back(x+side*q*cosf(i*float(deg)),y+q*sinf(i*float(deg)));
            for(int i=90;i>=-90;i-=6)limb.emplace_back(x+side*q*edge*cosf(i*float(deg)),y+q*sinf(i*float(deg)));
            SolidBrush lit(Color(BYTE(255-110*cover),236,238,226));g.FillPolygon(&lit,limb.data(),int(limb.size()));
        }
        const bool dallas=config.place.name.rfind(L"Dallas",0)==0;
        // Haze, then the city.
        {
            GraphicsPath band;band.AddRectangle(RectF(left,floor-26*k,W,26*k));
            fillPath(band,faded(low,0),faded(low,150),{0,floor-26*k},{0,floor});
        }
        const Color body=blend(Color(7,12,22),blend(Color(22,46,70),Color(40,52,64),cover),day);
        skyline(left,right,floor,30*k,body,Color(255,214,130),BYTE(230*(1-day)),dallas);

        auto cloud=[&](Painter& p,float w,Color light,Color shade,unsigned shape){
            const float h=w*.36f;
            GraphicsPath puff(FillModeWinding);
            const float bumps[3][5]={{.2f,.42f,.5f,.36f,.24f},{.26f,.34f,.52f,.44f,.2f},{.18f,.5f,.4f,.46f,.28f}};
            for(int i=0;i<5;++i){
                const float r=h*(.45f+bumps[shape%3][i]),x=w*(-.34f+.17f*i);
                puff.AddEllipse(x-r,h*.42f-r*1.15f,2*r,1.5f*r);
            }
            auto saved=p.g.Save();
            p.g.SetClip(RectF(-w,-h*3,2*w,h*3.5f));
            p.fillPath(puff,light,shade,{0,-h*.6f},{0,h*.55f});
            p.g.Restore(saved);
        };
        const Color light=blend(Color(150,74,90,114),blend(Color(225,246,250,254),Color(230,168,178,190),(rain||storm)?1.f:cover*.5f),day);
        const Color shade=blend(Color(120,30,40,58),blend(Color(150,176,200,222),Color(220,92,102,116),(rain||storm)?1.f:cover*.6f),day);
        const int clouds=code<=0?0:code==1?1:code==2?3:fog?2:5;
        const bool east=f.windFrom<=180;// An east wind carries clouds to the left.
        for(int i=0;i<clouds;++i){
            const float w=(26+17*random()+cover*13)*k,y=top+(9+random()*(cover>.6f?18:27))*k,half=w*.75f,run=W+2*half;
            if(accents()){
                PointF start(east?right+half:left-half,y);
                auto& t=sprite(start,half,w*.36f*1.2f,[&](Painter& p){cloud(p,w,light,shade,i);});
                t.travel={(east?-run:run)*deviceScale(),0};
                t.periodMs=unsigned(std::clamp(120-(f.wind<900?f.wind:10)*1.5,38.,120.)*(850+random()*500));
                t.delayMs=unsigned(t.periodMs*(float(i)/clouds+.12f*random()));
            }else{
                auto saved=g.Save();g.TranslateTransform(left+W*(i+.6f)/clouds,y);
                cloud(*this,w,light,shade,i);g.Restore(saved);
            }
        }
        if(fog)for(int i=0;i<4;++i){
            const float w=W*(.55f+.2f*random()),y=floor-(5+i*9)*k;
            auto bank=[&](Painter& p){for(int j=0;j<4;++j)p.disk(w*(-.3f+.2f*j),0,0,light);
                GraphicsPath strip;strip.AddEllipse(-w/2,-5*k,w,10*k);SolidBrush b(faded(light,70));p.g.FillPath(&b,&strip);};
            if(accents()){
                auto& t=sprite({left-w*.2f,y},w/2,5.5f*k,bank);
                t.travel={(W+w*.4f)*deviceScale(),0};t.periodMs=unsigned(40000+random()*30000);t.delayMs=unsigned(random()*t.periodMs);
            }else{auto saved=g.Save();g.TranslateTransform(left+W*.5f,y);bank(*this);g.Restore(saved);}
        }
        if(rain || snow){
            const bool heavy=storm||code==65||code==67||code==82,drizzle=code<=57;
            const int drops=snow?30:heavy?40:drizzle?18:32;
            const float slant=(east?-1:1)*std::min(16.f,float(f.wind<900?f.wind:8)*.35f)*k;
            for(int i=0;i<drops;++i){
                const float x=left+random()*(W+30*k)-15*k,y=top+4*k+random()*14*k,run=floor-y;
                if(snow){
                    const float q=(.8f+.8f*random())*k;
                    if(accents())animatePath(MotionLayer::Sweep,Color(215,240,248,255),0,{{x,y-q},{x+q,y},{x,y+q},{x-q,y}},4+i%4,7500+i,0,{},{slant*1.6f,run});
                    else disk(x,y+random()*run,q,Color(215,240,248,255));
                }else{
                    const float len=(drizzle?3.f:6.f)*k,lean=slant*len/run;
                    const Color ink(drizzle?110:155,176,212,240);
                    if(accents())animatePath(MotionLayer::Sweep,ink,.85f*std::min(k,1.3f),{{x,y},{x+lean,y+len}},drizzle?2:1,7500+i,0,{},{slant,run-len});
                    else{const float t=random();stroke(x+slant*t,y+run*t*.9f,x+slant*t+lean,y+run*t*.9f+len,ink,.85f);}
                }
            }
        }
        if(storm){
            const float x=left+W*.68f,y=top+22*k;
            vector<PointF> fork{{x,y},{x-5*k,y+15*k},{x-.5f*k,y+15*k},{x-7*k,y+35*k},{x+5*k,y+11*k},{x+.8f*k,y+11*k},{x+5*k,y}};
            const Color flash(250,255,248,190);
            if(accents()){
                const auto at=surface.motion.tracks.size();
                animatePath(MotionLayer::Ripple,flash,0,std::move(fork),4,7590,0,{x,y});
                surface.motion.tracks[at].travel={0,0};
            }else{SolidBrush b(flash);g.FillPolygon(&b,fork.data(),int(fork.size()));}
        }
        clipTracks(firstTrack);
        // The reading sits in front of everything that moves.
        const auto degrees=r.digits+L"°";
        const wstring feels=f.feels<900?format(L"Feels %d°",config.degrees(f.feels)):L"";
        const float tall=42*k,textHalf=std::min(W/2,62*k);
        auto words=[&](Painter& p){
            const float x=-textHalf+5;
            p.haloText(degrees,x,-15*k,2*textHalf,tall,Color(255,255,255),false,face);
            p.haloText(config.tr(f.sky),x+2,13*k,2*textHalf-8,13*std::min(k,1.35f),Color(255,255,255),false,face,false,FontStyleBold);
            if(!feels.empty())p.haloText(feels,x+2,25*k,2*textHalf-8,10.4f*std::min(k,1.35f),Color(222,238,248),false,face);
        };
        glide(0xffff0001u,{left+textHalf,top+39*k},{},0,textHalf,38*k,words);
        g.Restore(state);
        stroke(left,floor,right,floor,faded(line,150),.8f);

        // Four facts, each with its own small mark.
        auto speed=[&](double kmh){return config.fahrenheit?format(L"%.0f mph",kmh*.621371):format(L"%.0f km/h",kmh);};
        const auto& days=f.days;
        const int chance=days.empty()?f.rain:days.front().rain;
        const float factY=floor+(big?11.f:10.f),cell=W/3;
        if(chance>=0){
            const float x=left+5,y=factY;
            GraphicsPath drop;drop.AddBezier(x,y-4.5f,x+1.2f,y-1.8f,x+3.2f,y-.4f,x+3.f,y+1.6f);
            drop.AddBezier(x+3.f,y+1.6f,x+2.4f,y+4.6f,x-2.4f,y+4.6f,x-3.f,y+1.6f);drop.AddBezier(x-3.f,y+1.6f,x-3.2f,y-.4f,x-1.2f,y-1.8f,x,y-4.5f);
            SolidBrush water(Color(110,190,250));g.FillPath(&water,&drop);
            label(format(L"%d%%",chance),left+12,y,cell-12,11.4f,hot,false,face,true);
        }
        if(f.wind<900){
            const float x=left+cell+4,y=factY;
            auto saved=g.Save();g.TranslateTransform(x,y);
            if(f.windFrom<900)g.RotateTransform(float(f.windFrom)+180);
            polygon({{0,-5},{3.2f,4},{0,2},{-3.2f,4}},mint);
            g.Restore(saved);
            label(speed(f.wind),left+cell+12,y,cell-10,11.4f,hot,false,face,true);
        }
        if(f.humidity<900)label(format(cell>66?L"%.0f%% humidity":L"%.0f%% hum",f.humidity),left+2*cell+2,factY,cell-3,11.4f,hot,true,face,true);

        const int lowNow=config.degrees(days.empty()?f.low:days.front().low),highNow=config.degrees(days.empty()?f.high:days.front().high);
        const Color cold(96,178,255),warmth(255,168,72);
        if(!big){
            const float y=floor+25,x0=left+27,x1=right-27;
            label(format(L"%d°",lowNow),left+1,y,24,12.4f,cold,false,face);
            label(format(L"%d°",highNow),right-26,y,25,12.4f,warmth,true,face);
            LinearGradientBrush heat(PointF(x0-1,0),PointF(x1+1,0),cold,warmth);
            g.FillRectangle(&heat,x0,y-1.7f,x1-x0,3.4f);
            const float t=highNow>lowNow?std::clamp(float(config.degrees(f.temp)-lowNow)/(highNow-lowNow),0.f,1.f):.5f;
            disk(x0+(x1-x0)*t,y,4.4f,Color(8,16,24));disk(x0+(x1-x0)*t,y,3.1f,hot);
            const float step=W/3;
            for(size_t i=1;i<std::min<size_t>(4,days.size());++i){
                const auto& d=days[i];const float x=left+(i-1)*step;
                label(weekdayName(d),x+1,floor+39,24,9.8f,ice,false,face,true);
                label(format(L"%d°",config.degrees(d.high)),x+24,floor+39,step-27,10.8f,hot,true,face,true);
            }
            return;
        }
        // The next hours: a temperature curve over the chance of rain.
        const float rowsTop=floor+21,rowsEnd=end,share=f.hours.size()<4?0.f:days.size()>2?.47f:1.f,plotEnd=rowsTop+(rowsEnd-rowsTop)*share-9;
        const long long hour=f.cityMinutes(now)/60;
        size_t from=0;
        if(!f.hours.empty())from=size_t(std::clamp<long long>(hour-f.firstHour,0,(long long)f.hours.size()-1));
        const size_t n=f.hours.size()-std::min(from,f.hours.size());
        if(n>=4){
            double lo=1e9,hi=-1e9;
            for(size_t i=from;i<f.hours.size();++i){lo=std::min(lo,f.hours[i].temp);hi=std::max(hi,f.hours[i].temp);}
            const float x0=left+5,x1=right-5,y0=rowsTop+9,h=plotEnd-y0,step=(x1-x0)/(n-1);
            vector<PointF> curve;
            size_t top_=0,bottom_=0;
            for(size_t i=0;i<n;++i){
                const auto& e=f.hours[from+i];
                curve.emplace_back(x0+step*i,y0+h*float(1-(e.temp-lo)/std::max(.5,hi-lo))*.86f);
                if(e.temp>f.hours[from+top_].temp)top_=i;
                if(e.temp<f.hours[from+bottom_].temp)bottom_=i;
                if(e.rain>0)box(x0+step*i-step*.34f,plotEnd-h*e.rain/100,step*.68f,h*e.rain/100,Color(92,96,176,244));
                if(e.hour%6==0){
                    stroke(x0+step*i,y0,x0+step*i,plotEnd,faded(ice,46),.6f);
                    const wchar_t* name=e.hour==0?L"12a":e.hour==6?L"6a":e.hour==12?L"12p":L"6p";
                    if(x0+step*i>x0+9 && x0+step*i<x1-9)label(name,x0+step*i-12,plotEnd+5,24,8.8f,faded(ice,190),false,face,false,true);
                }
            }
            GraphicsPath area;area.AddCurve(curve.data(),int(curve.size()),.4f);
            area.AddLine(curve.back(),PointF(x1,plotEnd));area.AddLine(PointF(x1,plotEnd),PointF(x0,plotEnd));area.CloseFigure();
            fillPath(area,faded(warmth,100),faded(cold,16),{0,y0},{0,plotEnd});
            Pen trace(blend(warmth,hot,.35f),1.5f);trace.SetLineJoin(LineJoinRound);g.DrawCurve(&trace,curve.data(),int(curve.size()),.4f);
            stroke(x0,plotEnd,x1,plotEnd,faded(ice,90),.7f);
            auto mark=[&](size_t i,Color c){
                if(i<2)return;
                const auto p=curve[i];const float x=std::clamp(p.X-14,x0,x1-28);
                disk(p.X,p.Y,1.8f,c);
                haloText(format(L"%d°",config.degrees(f.hours[from+i].temp)),x+(i==0?6:0),p.Y-7,28,9.8f,c,p.X>x1-16);
            };
            mark(top_,warmth);mark(bottom_,cold);
            disk(curve[0].X,curve[0].Y,2.3f,hot);ripple(curve[0].X,curve[0].Y,2.6f,2.2f,faded(hot,220),1.1f,3,7600);
        }
        if(days.size()<3)return;
        const float y=plotEnd+13,rest=end-y;
        const int count=int(std::min<size_t>(days.size(),size_t(std::max(3.f,W/46))));
        const float step=W/count;
        double least=1e9,most=-1e9;
        for(int i=0;i<count;++i){least=std::min(least,days[i].low);most=std::max(most,days[i].high);}
        for(int i=0;i<count;++i){
            const auto& d=days[i];const float x=left+i*step,mid=x+step/2;
            if(i)stroke(x,y,x,end-2,faded(ice,48),.6f);
            label(i?weekdayName(d):L"TODAY",x+1,y+4,step-2,9.4f,i?ice:mint,false,face,true,true,FontStyleBold);
            weatherIcon(d.code,mid,y+4+rest*.27f+2);
            label(format(L"%d°",config.degrees(d.high)),x,end-rest*.22f,step/2-1,11.2f,warmth,true,face,true);
            label(format(L"%d°",config.degrees(d.low)),mid+2,end-rest*.22f,step/2-2,11.2f,cold,false,face,true);
            const float a=float((d.low-least)/std::max(.5,most-least)),b=float((d.high-least)/std::max(.5,most-least)),span=step-10;
            box(x+5,end-3,span,2,faded(ice,40));
            LinearGradientBrush heat(PointF(x+4,0),PointF(x+6+span,0),cold,warmth);
            g.FillRectangle(&heat,x+5+span*a,end-3,std::max(2.f,span*(b-a)),2.f);
        }
    }
    wstring weekdayName(const ForecastDay& d){
        wchar_t name[32]{};
        if(!GetDateFormatEx(config.locale().code,0,&d.date,L"ddd",name,32,nullptr))GetDateFormatEx(L"en-US",0,&d.date,L"ddd",name,32,nullptr);
        CharUpperBuffW(name,DWORD(wcslen(name)));
        return name;
    }
