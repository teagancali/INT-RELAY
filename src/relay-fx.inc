    // Custom build: decoding text, split-flap letters, the latency heartbeat,
    // the loading globe and the Voyager stars. Inside Painter. All of them
    // hold still with Fade between readings off, and in skins.

    // How far along this line's change is, from 0 to 1. While it is short of 1
    // the board draws the panel again on every frame.
    float changed(unsigned key,const wstring& now,unsigned ms,wstring* before=nullptr){
        if(!accents())return 1;
        auto& r=surface.reveals[key];
        const Tick tick=GetTickCount64();
        if(!r.seen){r.seen=true;r.text=now;return 1;} // Nothing to change from.
        if(r.text!=now){r.from=std::move(r.text);r.text=now;r.since=tick;}
        if(before)*before=r.from;
        if(!r.since || tick-r.since>=ms){r.since=0;return 1;}
        surface.slewing=true;
        return float(tick-r.since)/ms;
    }
    static unsigned shuffled(unsigned a,Tick b){
        unsigned v=a*2654435761u^unsigned(b)*2246822519u;
        v^=v>>15;v*=0x2c1b3c6du;v^=v>>13;
        return v;
    }
    // Text that has not arrived yet, in letters about as wide as the real ones
    // so nothing shifts. Other alphabets keep their own.
    static wstring scrambled(const wstring& text,size_t from,Tick frame){
        wstring out=text;
        for(size_t i=from;i<out.size();++i){
            const wchar_t c=out[i];
            if(c<=32 || c>126)continue;
            const wchar_t* pool=wcschr(L"il1.,:;'!|-()",c)?L"il1!|:;":wcschr(L"mwMW",c)?L"MW#%&":
                iswlower(c)?L"abcdeghknopqsuvxyz":iswdigit(c)?L"0123456789":L"ABCDEFGHKNPRSTUVXYZ";
            out[i]=pool[shuffled(unsigned(i),frame)%wcslen(pool)];
        }
        return out;
    }
    static size_t arrived(size_t length,float p){
        return std::min(length,size_t(std::max(0.f,(p-.22f)/.78f)*length));
    }
    // One line that resolves left to right, the part still to come in mint.
    void decodeLabel(unsigned key,const wstring& text,float x,float y,float width,float size,Color color,
                     bool right,const wchar_t* face,bool fit=false,int style=FontStyleRegular){
        const float p=changed(key,text,550);
        if(p>=1){label(text,x,y,width,size,color,right,face,fit,false,style);return;}
        const size_t done=arrived(text.size(),p);
        const wstring mixed=text.substr(0,done)+scrambled(text,done,GetTickCount64()/45).substr(done);
        const float wide=std::min(width,textWidth(text,size,face,style)),left=right?x+width-wide:x;
        const float edge=left+(done?std::min(wide,textWidth(text.substr(0,done),size,face,style)):0);
        auto part=[&](float from,float to,Color ink){
            if(to<=from)return;
            auto saved=g.Save();
            g.SetClip(RectF(from,y-size*1.5f,to-from,size*3),CombineModeIntersect);
            label(mixed,x,y,width,size,ink,right,face,fit,false,style);
            g.Restore(saved);
        };
        // Dark text sits on a coloured tag, where mint would be hard to read.
        const bool dark=int(color.GetR())+color.GetG()+color.GetB()<200;
        part(x-4,edge,color);part(edge,x+width+4,dark?color:mint);
    }
    // A wrapped headline that resolves the same way. The lines break where the
    // finished words will, so nothing jumps as it arrives.
    bool decodeParagraph(unsigned key,const wstring& s,float x,float y,float w,float h,float size,int style,Color color){
        const float p=changed(key,s,650);
        if(p>=1)return false;
        const auto held=savedFont(config.locale().font,size,style);const auto& font=*held;
        const float line=font.GetHeight(&g);
        StringFormat probe;probe.SetFormatFlags(StringFormatFlagsLineLimit);
        StringFormat one;one.SetFormatFlags(StringFormatFlagsNoWrap);one.SetTrimming(StringTrimmingEllipsisCharacter);
        const Tick frame=GetTickCount64()/45;
        const size_t done=arrived(s.size(),p);
        size_t at=0;
        for(float top=y;at<s.size() && top+line<=y+h+1;top+=line){
            while(at<s.size() && s[at]==L' ')++at; // A wrapped line starts at its first word.
            RectF used;INT fitted=0,lines=0;
            g.MeasureString(s.c_str()+at,-1,&font,RectF(x,top,w,line*1.5f),&probe,&used,&fitted,&lines);
            const bool last=top+2*line>y+h+1;
            const size_t n=last || fitted<=0?s.size()-at:size_t(fitted);
            const wstring real=s.substr(at,n);
            const size_t here=done>at?std::min(n,done-at):0;
            const wstring mixed=real.substr(0,here)+scrambled(real,here,frame).substr(here);
            RectF cut;
            if(here)g.MeasureString(real.substr(0,here).c_str(),-1,&font,PointF(x,top),&one,&cut);
            const float edge=here?std::min(w,cut.Width-size*.2f):0;
            auto part=[&](float from,float to,Color ink){
                if(to<=from)return;
                auto saved=g.Save();
                g.SetClip(RectF(from,top,to-from,line),CombineModeIntersect);
                SolidBrush brush(ink);g.DrawString(mixed.c_str(),-1,&font,RectF(x,top,w,line*1.5f),&one,&brush);
                g.Restore(saved);
            };
            part(x-2,x+edge,color);part(x+edge,x+w+2,mint);
            at+=n;
        }
        return true;
    }
    // Departure-board letters: only the ones that differ turn over, left first.
    static wstring flapped(const wstring& from,const wstring& to,float p,Tick frame){
        if(p>=1)return to;
        const size_t n=std::max(from.size(),to.size());
        wstring out;
        for(size_t i=0;i<n;++i){
            const wchar_t a=i<from.size()?from[i]:L' ',b=i<to.size()?to[i]:L' ';
            const float start=.4f*i/std::max<size_t>(1,n),end=start+.55f;
            wchar_t c=p<start?a:p>=end?b:a;
            if(a!=b && p>=start && p<end && b<=126){
                const wchar_t* pool=iswdigit(b)?L"0123456789":iswlower(b)?L"abcdefghijklmnopqrstuvwxyz":L"ABCDEFGHIJKLMNOPQRSTUVWXYZ";
                c=pool[shuffled(unsigned(i),frame)%wcslen(pool)];
            }else if(a!=b && p>=end)c=b;
            out+=c;
        }
        return out;
    }
    void flapLabel(unsigned key,const wstring& text,float x,float y,float width,float size,Color color,
                   bool right=false,const wchar_t* face=L"Bahnschrift"){
        wstring from;
        const float p=changed(key,text,900,&from);
        label(flapped(from,text,p,GetTickCount64()/70),x,y,width,size,color,right,face);
    }
    // The same letters on their own cards, each with the fold across it.
    void flapCells(unsigned key,const wstring& text,float x,float y,float width,float size,Color color,bool right){
        wstring from;
        const float p=changed(key,text,900,&from);
        const bool plain=std::all_of(text.begin(),text.end(),[](wchar_t c){return c<0x2e80;});
        if(!accents() || !plain || text.empty()){label(text,x,y,width,size,color,right,L"Consolas");return;}
        const wstring shown=flapped(from,text,p,GetTickCount64()/70);
        const size_t n=p>=1?text.size():shown.size();
        const float cell=std::min(size*.66f,width/n),left=right?x+width-cell*n:x;
        for(size_t i=0;i<n;++i){
            const float at=left+cell*i;
            box(at,y-size*.58f,cell-.7f,size*1.12f,Color(255,24,29,33));
            label(shown.substr(i,1),at-2,y,cell+3.3f,size*.92f,color,false,L"Consolas",false,true);
            box(at,y-.25f,cell-.7f,.5f,Color(235,0,0,0));
        }
    }
    // One beat for each probe, the newest at the right. A slow reply beats
    // wider and lower; a lost one is flat. Nothing is made up between probes.
    void heartbeat(const Instrument& v,float x,float y,float width,float height){
        for(int i=0;i<=3;i++)stroke(x,y+height*i/3,x+width,y+height*i/3,faded(ice,42),.6f);
        for(int i=0;i<=12;i++)stroke(x+width*i/12,y,x+width*i/12,y+height,faded(ice,34),.6f);
        const size_t shown=12,n=std::min(shown,v.probes.size());
        const float slot=width/shown,base=y+height*.68f,tall=height*.6f;
        PointF last(x+width-slot*n,base);
        for(size_t i=0;i<n;++i){
            const double ms=v.probes[v.probes.size()-n+i];
            const float left=x+width-slot*(n-i);
            const Color tone=ms<0?red:ms>100?Color(255,190,92):mint;
            vector<PointF> beat{last};
            if(ms<0){beat.emplace_back(left,base);beat.emplace_back(left+slot,base);}
            else{
                const float wide=ms>100?1.f:.7f,rise=tall*(ms>100?.62f:1.f);
                auto at=[&](float u,float up){beat.emplace_back(left+slot*(.5f+(u-.5f)*wide),base-rise*up);};
                beat.emplace_back(left,base);
                at(.14f,0);at(.24f,.14f);at(.34f,0);at(.43f,-.14f);at(.5f,1);at(.57f,-.3f);at(.64f,0);at(.78f,.22f);at(.92f,0);
                beat.emplace_back(left+slot,base);
            }
            Pen pen(faded(tone,BYTE(90+165*(i+1)/n)),1.3f);pen.SetLineJoin(LineJoinRound);
            g.DrawLines(&pen,beat.data(),int(beat.size()));
            last=beat.back();
        }
        if(!n)return;
        const double ms=v.probes.back();
        const Color tone=ms<0?red:ms>100?Color(255,190,92):mint;
        disk(last.X,last.Y,2,tone);
        ripple(last.X,last.Y,2,2.2f,faded(tone,210),1,2,7870);
    }
    // A turning dotted Earth for a reading that is still on its way.
    void loadingGlobe(const wstring& words){
        struct Dot {float lon,x,y,z;bool land;};
        static const auto dots=[]{
            const float rad=3.14159265f/180;
            auto inside=[](float lon,float lat){
                bool in=false;
                for(const auto& ring:continents())for(size_t i=0,j=ring.size()-1;i<ring.size();j=i++){
                    const float ax=ring[i].x*.1f,ay=ring[i].y*.1f,bx=ring[j].x*.1f,by=ring[j].y*.1f;
                    if((ay>lat)!=(by>lat) && lon<(bx-ax)*(lat-ay)/(by-ay)+ax)in=!in;
                }
                return in;
            };
            vector<Dot> out;
            for(int lat=-80;lat<=80;lat+=5){
                const int count=std::max(1,int(std::lround(72*cosf(lat*rad))));
                for(int k=0;k<count;++k){
                    const float lon=k*360.f/count-180;
                    out.push_back({lon,cosf(lat*rad),sinf(lat*rad),0,inside(lon,float(lat))});
                }
            }
            return out;
        }();
        const float cx=94+moreX/2,cy=78+moreY/2,radius=std::min(44+moreY*.4f,70+moreX*.3f);
        const float rad=3.14159265f/180,tilt=.38f;
        const Tick now=accents()?GetTickCount64():0;
        const float spin=float(now%12000)*.03f,scan=float(now%2000)/1000-1;
        if(accents())surface.slewing=true; // One full turn every twelve seconds.
        for(const auto& d:dots){
            const float o=(d.lon+spin)*rad,px=d.x*sinf(o),front=d.x*cosf(o);
            const float py=d.y*cosf(tilt)-front*sinf(tilt),pz=d.y*sinf(tilt)+front*cosf(tilt);
            if(pz<0)continue;
            const bool lit=accents() && std::abs(py-scan)<.07f;
            const Color ink=d.land?(lit?mint:hot):ice;
            disk(cx+px*radius,cy-py*radius,d.land?1.25f:.6f,faded(ink,BYTE(d.land?90+165*pz:25+45*pz)));
        }
        ring(cx,cy,radius+3,faded(ice,80),.7f);
        label(words,10,151+moreY,169+moreX,11.6f,ice,false,L"Bahnschrift",true,true);
    }
    // Stars streaking past Voyager on the screen saver. Each is one short
    // line that the animation layer carries outward, so it costs very little.
    void starStreaks(){
        if(!surface.idle || !accents())return;
        const float cx=94+moreX/2,cy=80+moreY/2;
        const size_t first=surface.motion.tracks.size();
        for(unsigned i=0;i<40;++i){
            const float a=(shuffled(i,3)%6283)/1000.f,from=12+float(shuffled(i,4)%34),len=3+float(shuffled(i,5)%5);
            const PointF dir(cosf(a),sinf(a));
            const size_t before=surface.motion.tracks.size();
            animatePath(MotionLayer::Ripple,i%5?faded(hot,120):faded(ice,170),.8f,
                        {{cx+dir.X*from,cy+dir.Y*from},{cx+dir.X*(from+len),cy+dir.Y*(from+len)}},
                        3+shuffled(i,6)%4,9100+i,int(shuffled(i,7)%7),{cx,cy});
            if(surface.motion.tracks.size()>before)surface.motion.tracks.back().travel={1.7f,0};
        }
        clipTracks(first);
    }
