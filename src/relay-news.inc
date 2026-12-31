    // Custom build: the news panels. Each feed has its own color and backdrop.
    Color newsColor() const {
        switch(l.focus){
        case LocalNews:return Color(255,190,92);
        case ConflictNews:return Color(255,106,84);
        case CyberNews:return Color(112,240,170);
        case GoogleNews:return Color(170,168,255);
        default:return Color(112,206,255);
        }
    }
    wstring newsAge(const Contact& p) const {
        if(!p.utc)return {};
        const Tick now=model.viewUtc,age=now>p.utc?now-p.utc:0;
        if(age<90)return L"just now";
        if(age<5400)return format(L"%llu min ago",(age+30)/60);
        if(age<36*3600)return format(L"%llu hr ago",(age+1800)/3600);
        return format(L"%llu days ago",(age+43200)/86400);
    }
    void newsBackdrop(const Contact& p,Color accent,float top,float bottom){
        const float left=2,right=186+moreX,w=right-left,h=bottom-top;
        auto state=g.Save();g.SetClip(RectF(left,top,w,h),CombineModeIntersect);
        {
            LinearGradientBrush wash(PointF(left-1,top),PointF(right,bottom),faded(accent,34),faded(accent,0));
            wash.SetWrapMode(WrapModeTileFlipXY);
            g.FillRectangle(&wash,left,top,w,h);
        }
        if(l.focus==LocalNews || l.focus==GoogleNews)
            skyline(left,right,bottom,std::min(h*.42f,52.f),faded(accent,20),accent,34,config.place.name.rfind(L"Dallas",0)==0);
        else if(l.focus==CyberNews){
            // Traces of a circuit board, with signals running along them.
            unsigned seed=4711;
            auto random=[&]{seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return float(seed%1000)/1000;};
            const auto first=surface.motion.tracks.size();
            for(int i=0;i<9;++i){
                const float y=top+h*(i+.5f)/9,x=left+w*(.25f+.5f*random()),drop=(random()>.5f?1:-1)*h/11;
                const PointF run[]={{left,y},{x,y},{x+std::abs(drop),y+drop},{right,y+drop}};
                Pen pen(faded(accent,30),.8f);g.DrawLines(&pen,run,4);
                ring(x,y,1.8f,faded(accent,54),.8f);
                if(accents() && i%2==0)animatePath(MotionLayer::Sweep,faded(accent,120),1.2f,{{left,y},{left+9,y}},3+i%3,7700+i,0,{},{x-left-10,0});
            }
            clipTracks(first);
        }else{
            const float scale=std::max(w/360,h/150),cx=(left+right)/2,cy=top+h*.56f;
            auto project=[&](double lat,double lon){return PointF(cx+float(lon)*scale,cy-float(lat)*scale);};
            SolidBrush land(faded(accent,22));Pen coast(faded(accent,44),.6f);
            vector<PointF> shape;
            for(auto& path:continents()){
                shape.clear();
                for(auto& pt:path)shape.push_back(project(pt.y*.1,pt.x*.1));
                if(shape.size()>2)g.FillPolygon(&land,shape.data(),int(shape.size()));
                if(shape.size()>1)g.DrawLines(&coast,shape.data(),int(shape.size()));
            }
            if(p.hasPin){
                auto at=project(p.lat,p.lon);
                disk(at.X,at.Y,2.2f,faded(accent,210));
                ripple(at.X,at.Y,3,3.6f,faded(accent,210),1.2f,3,7720);
            }
        }
        g.Restore(state);
    }
    float paragraph(const wstring& s,float x,float y,float w,float h,float size,int style,Color color,bool draw=true){
        const auto held=savedFont(config.locale().font,size,style);const auto& font=*held;StringFormat fmt;
        fmt.SetFormatFlags(StringFormatFlagsLineLimit);fmt.SetTrimming(StringTrimmingEllipsisWord);
        RectF used;INT fitted=0,lines=0;
        g.MeasureString(s.c_str(),-1,&font,RectF(x,y,w,h),&fmt,&used,&fitted,&lines);
        if(draw){SolidBrush brush(color);g.DrawString(s.c_str(),-1,&font,RectF(x,y,w,h),&fmt,&brush);}
        return fitted<int(s.size())?h+1:used.Height;
    }
    // Which story is up, and how long until the next one.
    void newsProgress(const Instrument& v,size_t index,float x,float y,float w,Color accent){
        const size_t n=v.points.size();
        const bool each=n<=30 && w/n>=4;
        const float cell=each?w/n:w,gap=each?1.6f:0;
        if(each)for(size_t i=0;i<n;++i)box(x+cell*i,y,cell-gap,2.2f,faded(accent,i<index?150:52));
        else{box(x,y,w,2.2f,faded(accent,52));}
        const Tick turn=v.kind==Instrument::Table && !v.points.front().sources.empty()?18:4;
        const float done=float((model.viewUtc>=v.stamp?model.viewUtc-v.stamp:0)%turn)/turn;
        const float a=each?x+cell*index:x,span=each?cell-gap:w;
        if(!accents()){box(a,y,span*done,2.2f,accent);return;}
        const auto first=surface.motion.tracks.size();
        animatePath(MotionLayer::Tether,accent,2.2f,{{a,y+1.1f},{a+span*done,y+1.1f}},1,1);
        auto& t=surface.motion.tracks[first];
        t.at=t.path.back();t.born=GetTickCount64();t.velocity={span*deviceScale()/turn,0};t.limit=turn*(1-done);
    }
    void newsStory(const Instrument& v,size_t index){
        const float w=170+moreX,x=11;
        auto& p=v.points[index];
        const auto* face=config.locale().font;
        const Color accent=p.cautionUntil>model.viewUtc?red:newsColor();
        newsBackdrop(p,accent,28,136+moreY);
        box(2,30,3,104+moreY,accent);
        if(accents())animatePath(MotionLayer::Sweep,Color(235,255,255,255),2,{{3.5f,30},{3.5f,46}},5,7730,0,{},{0,88+moreY});
        // Place or topic, as a tag, and the story's age.
        const auto age=newsAge(p);
        const float ageWidth=textWidth(age,10,L"Bahnschrift")+4;
        const auto place=p.subtitle.empty()?v.caption:p.subtitle;
        if(!place.empty()){
            const float tag=std::min(textWidth(place,9.6f,face,FontStyleBold)+9,w-ageWidth-8);
            box(x,32,tag,12.5f,faded(accent,235));
            decodeLabel(unsigned(l.focus)*16,place,x+4,38.6f,tag-7,9.6f,Color(8,14,20),false,face,true,FontStyleBold);
        }
        label(age,x,38.6f,w-3,10,p.utc+1800>model.viewUtc?mint:ice,true,L"Bahnschrift");
        // The largest headline that fits, then as much of the summary as there is room for.
        const float room=88+moreY,most=p.brief.empty()?room:room*.68f;
        float size=std::min(17.f+moreY*.04f,20.f);
        while(size>11.6f && paragraph(p.name,x-2,47,w,most,size,FontStyleBold,hot,false)>most)size-=.6f;
        const bool arriving=decodeParagraph(unsigned(l.focus)*16+1,p.name,x-2,47,w,most,size,FontStyleBold,hot);
        const float used=std::min(most,paragraph(p.name,x-2,47,w,most,size,FontStyleBold,hot,!arriving));
        if(!p.brief.empty() && room-used>14)paragraph(p.brief,x-2,49+used,w,room-used-3,10.4f,FontStyleRegular,Color(196,214,226));
        newsProgress(v,index,x,139+moreY,w-3,accent);
        label(p.sources.empty()?v.caption:p.sources.front().title,x,151+moreY,w-48,10.4f,accent,false,face,true);
        label(format(L"%u of %u",unsigned(index+1),unsigned(v.points.size())),x,151+moreY,w-3,10,ice,true,L"Bahnschrift");
    }
    void newsList(const Instrument& v,size_t index){
        const float w=170+moreX,x=11,top=29,bottom=135+moreY;
        const size_t rows=std::max<size_t>(1,size_t((bottom-top)/50)),n=v.points.size();
        const float step=(bottom-top)/rows;
        const size_t first=index/rows*rows;
        const auto* face=config.locale().font;
        newsBackdrop(v.points[index],newsColor(),top-1,bottom+1);
        for(size_t i=first;i<std::min(n,first+rows);++i){
            const auto& p=v.points[i];
            const bool active=i==index;
            const float y=top+(i-first)*step;
            const Color accent=p.cautionUntil>model.viewUtc?red:newsColor();
            if(active){
                LinearGradientBrush wash(PointF(1,0),PointF(188+moreX,0),faded(accent,64),faded(accent,6));
                g.FillRectangle(&wash,2.f,y+1,184+moreX,step-2);
                box(2,y+1,3,step-2,accent);
                if(accents())animatePath(MotionLayer::Sweep,Color(235,255,255,255),2,{{3.5f,y+1},{3.5f,y+12}},4,7740,0,{},{0,step-14});
            }
            if(i!=first && !active && i!=index+1)stroke(x,y,x+w-3,y,faded(accent,52),.6f);
            const auto age=newsAge(p);
            const bool fresh=p.utc && p.utc+1800>model.viewUtc;
            const float ageWidth=textWidth(age,9.6f,L"Bahnschrift")+(fresh?11:4);
            auto place=p.subtitle;
            if(!p.sources.empty())place+=(place.empty()?L"":L" · ")+p.sources.front().title;
            label(place,x,y+10,w-ageWidth-6,9.8f,accent,false,face,true,false,FontStyleBold);
            label(age,x,y+10,w-3,9.6f,fresh?mint:ice,true,L"Bahnschrift");
            if(fresh){
                const float dx=x+w-ageWidth+2;
                disk(dx,y+10,2,mint);
                if(active)ripple(dx,y+10,2.2f,1.8f,faded(mint,220),1,2,7741);
            }
            const float room=step-19;
            float size=active?13.8f:12.4f;
            while(size>10.8f && paragraph(p.name,x-2,y+17,w,room,size,FontStyleBold,hot,false)>room)size-=.5f;
            const float used=paragraph(p.name,x-2,y+17,w,room,size,FontStyleBold,active?hot:blend(hot,ice,.28f));
            if(!p.brief.empty() && room-used>13)paragraph(p.brief,x-2,y+17+used,w,room-used,9.8f,FontStyleRegular,Color(active?230:170,190,208,220));
            recordLink(l.focus,&p,0,y,188+moreX,step);
        }
        newsProgress(v,index,x,139+moreY,w-3,newsColor());
        label(v.caption,x,151+moreY,w-80,10.2f,newsColor(),false,face,true);
        label(format(L"%u of %u",unsigned(index+1),unsigned(n)),x,151+moreY,w-3,10,ice,true,L"Bahnschrift");
    }
