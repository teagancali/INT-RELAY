    // Custom build: pictures that glide between updates. Inside Painter.
    static Color blend(Color a,Color b,float t){
        t=std::clamp(t,0.f,1.f);
        auto mix=[&](int x,int y){return BYTE(x+(y-x)*t);};
        return Color(mix(a.GetA(),b.GetA()),mix(a.GetR(),b.GetR()),mix(a.GetG(),b.GetG()),mix(a.GetB(),b.GetB()));
    }
    float deviceScale(){
        PointF axes[]={{0,0},{1,0}};
        g.TransformPoints(CoordinateSpaceDevice,CoordinateSpaceWorld,axes,2);
        return std::hypot(axes[1].X-axes[0].X,axes[1].Y-axes[0].Y);
    }
    RECT deviceClip(){
        RectF r;g.GetClipBounds(&r);
        PointF p[]={{r.X,r.Y},{r.GetRight(),r.GetBottom()}};
        g.TransformPoints(CoordinateSpaceDevice,CoordinateSpaceWorld,p,2);
        auto whole=[](float v){return LONG(std::lround(std::clamp(v,-20000.f,20000.f)));};
        return {whole(p[0].X),whole(p[0].Y),whole(p[1].X),whole(p[1].Y)};
    }
    // Keeps the accents added since `from` inside the current clip area.
    void clipTracks(size_t from){
        const auto r=deviceClip();
        for(size_t i=from;i<surface.motion.tracks.size();++i)surface.motion.tracks[i].clip=r;
    }
    template<class Draw>
    MotionLayer::Track& sprite(PointF at,float halfWidth,float halfHeight,Draw&& draw){
        const float s=deviceScale();
        const int w=int(std::ceil(2*halfWidth*s))+2,h=int(std::ceil(2*halfHeight*s))+2;
        auto art=std::make_shared<vector<uint32_t>>(size_t(w)*h);
        {
            Bitmap picture(w,h,w*4,PixelFormat32bppPARGB,reinterpret_cast<BYTE*>(art->data()));
            Graphics canvas(&picture);
            canvas.SetPageUnit(UnitPixel);
            canvas.SetSmoothingMode(SmoothingModeAntiAlias);
            canvas.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
            canvas.TranslateTransform(w*.5f,h*.5f);canvas.ScaleTransform(s,s);
            Painter p(canvas,surface,model,config,l);
            p.hot=hot;p.line=line;
            draw(p);
        }
        auto spans=std::make_shared<vector<POINT>>(size_t(h),POINT{INT_MAX,-1});
        for(int y=0;y<h;++y)for(int x=0;x<w;++x)if((*art)[size_t(y)*w+x]){auto& s=(*spans)[y];s.x=std::min<LONG>(s.x,x);s.y=x;}
        PointF where=at;
        g.TransformPoints(CoordinateSpaceDevice,CoordinateSpaceWorld,&where,1);
        auto& t=surface.motion.tracks.emplace_back();
        t.kind=MotionLayer::Sprite;t.color=0;t.stroke=0;t.periodMs=t.delayMs=0;
        t.art=std::move(art);t.spans=std::move(spans);t.width=w;t.height=h;t.at={where.X,where.Y};
        t.born=GetTickCount64();t.clip=deviceClip();
        return t;
    }
    // A marker that keeps moving at its reported speed (units a second) and
    // eases over to a newly reported position. Plain drawing when still.
    template<class Draw>
    void glide(unsigned id,PointF at,PointF velocity,float seconds,float halfWidth,float halfHeight,Draw&& draw){
        if(!accents()){
            auto saved=g.Save();
            g.TranslateTransform(at.X,at.Y);draw(*this);
            g.Restore(saved);
            return;
        }
        const float s=deviceScale();
        auto& t=sprite(at,halfWidth,halfHeight,std::forward<Draw>(draw));
        t.velocity={velocity.X*s,velocity.Y*s};t.limit=seconds;
        if(auto old=surface.glides.find(id);old!=surface.glides.end()){
            auto was=old->second.position(t.born);
            t.error={was.x-t.at.x,was.y-t.at.y};
            if(std::hypot(t.error.x,t.error.y)>80*s)t.error={};
        }
        auto& memory=surface.nextGlides[id];
        memory=t;memory.art.reset();memory.spans.reset();
    }
    // A line from a fixed point to one of the markers above.
    void tether(unsigned id,PointF from,PointF to,Color color,float width){
        auto it=surface.nextGlides.find(id);
        if(!accents() || it==surface.nextGlides.end()){stroke(from.X,from.Y,to.X,to.Y,color,width);return;}
        const auto first=surface.motion.tracks.size();
        animatePath(MotionLayer::Tether,color,width,{from,to},1,1);
        auto& t=surface.motion.tracks[first];
        t.at=it->second.at;t.velocity=it->second.velocity;t.error=it->second.error;
        t.born=it->second.born;t.limit=it->second.limit;
        clipTracks(first);
    }
    void ripple(float x,float y,float r,float growth,Color color,float width,unsigned seconds,unsigned salt,int offset=0){
        if(!accents()){ring(x,y,r*(1+growth*.4f),faded(color,BYTE(color.GetA()*.5f)),width);return;}
        vector<PointF> circle;
        for(int i=0;i<=28;++i)circle.emplace_back(x+r*cosf(i*float(360/28.*deg)),y+r*sinf(i*float(360/28.*deg)));
        const auto first=surface.motion.tracks.size();
        animatePath(MotionLayer::Ripple,color,width,std::move(circle),seconds,salt,offset,{x,y});
        surface.motion.tracks[first].travel={growth,0};
        clipTracks(first);
    }
    // The turning beam shared by the maps.
    void beam(float cx,float cy,float radius,Color color,unsigned seconds,unsigned salt){
        if(!accents())return;
        const auto first=surface.motion.tracks.size();
        auto fan=[&](int from,BYTE alpha){
            vector<PointF> wedge{{cx,cy}};
            for(int i=from;i<=8;++i)wedge.emplace_back(cx+radius*sinf(i*4*float(deg)),cy-radius*cosf(i*4*float(deg)));
            animatePath(MotionLayer::Rotate,faded(color,alpha),0,std::move(wedge),seconds,salt,0,{cx,cy});
        };
        fan(0,22);
        animatePath(MotionLayer::Rotate,faded(color,130),1.f,{{cx,cy},{cx+radius*sinf(32*float(deg)),cy-radius*cosf(32*float(deg))}},seconds,salt,0,{cx,cy});
        clipTracks(first);
    }
    // Range rings with a compass bezel.
    void bezel(float cx,float cy,float radius){
        ring(cx,cy,radius/2,faded(ice,70),.7f);ring(cx,cy,radius,faded(ice,135),.85f);
        for(int i=0;i<72;++i){
            const float a=i*5*float(deg),in=radius-(i%18==0?6.f:i%6==0?4.f:2.f);
            stroke(cx+in*sinf(a),cy-in*cosf(a),cx+radius*sinf(a),cy-radius*cosf(a),faded(ice,i%18==0?210:i%6==0?150:85),i%18==0?1.1f:.7f);
        }
        stroke(cx-5,cy,cx+5,cy,faded(mint,190),.8f);stroke(cx,cy-5,cx,cy+5,faded(mint,190),.8f);
        disk(cx,cy,1.7f,mint);
    }
    void haloText(const wstring& text,float x,float y,float width,float size,Color color,bool right=false,
                  const wchar_t* face=L"Bahnschrift",bool fit=false,int style=FontStyleRegular){
        const Color dark(150,2,8,14);
        for(auto d:{PointF(-.8f,0),PointF(.8f,.3f),PointF(0,1)})label(text,x+d.X,y+d.Y,width,size,dark,right,face,fit,false,style);
        label(text,x,y,width,size,color,right,face,fit,false,style);
    }
    // Buildings along the bottom of a scene. A city always gets the same ones.
    float skyline(float left,float right,float floor,float height,Color body,Color window,BYTE lit,bool tower=false){
        unsigned seed=2166136261u;for(auto ch:config.place.name)seed=(seed^ch)*16777619u;
        auto random=[&]{seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return float(seed%1000)/1000;};
        const float mid=left+(right-left)*(.52f+.2f*random()),unit=height/26;
        float x=left,peak=mid;float tallest=0;
        while(x<right){
            const float w=std::min(right-x,unit*(5+7*random())),near_=1-std::min(1.f,std::abs(x-mid)/((right-left)*.42f));
            const float h=height*(.16f+.2f*random()+.62f*near_*near_*(.55f+.45f*random()));
            box(x,floor-h,w+.3f,h,body);
            if(random()>.7f && w>unit*6)box(x+w*.35f,floor-h-unit*2,w*.3f,unit*2,body);
            if(lit)for(float wy=floor-h+unit*1.6f;wy<floor-unit*1.5f;wy+=unit*2.3f)
                for(float wx=x+unit*1.1f;wx<x+w-unit*1.3f;wx+=unit*1.9f)
                    if(random()>.52f)box(wx,wy,unit*.85f,unit*1.05f,faded(window,BYTE(lit*(.45f+.55f*random()))));
            if(h>tallest){tallest=h;peak=x+w/2;}
            x+=w+(random()>.75f?unit*.8f:0);
        }
        if(tower){
            // Reunion Tower's lit globe on its shafts.
            const float tx=left+(right-left)*.36f,top=floor-height*.72f,r=unit*3.1f;
            for(float d:{-1.1f,0.f,1.1f})stroke(tx+d*unit,floor,tx+d*unit,top,body,unit*.8f);
            disk(tx,top,r,body);
            for(int i=0;i<18;++i){
                float a=i*2.4f,q=r*std::sqrt((i+.5f)/18);
                disk(tx+q*cosf(a),top+q*sinf(a),unit*.32f,faded(window,std::max<BYTE>(lit,90)));
            }
        }
        const auto beacon=PointF(peak,floor-tallest-unit*3);
        stroke(peak,floor-tallest,peak,beacon.Y,body,unit*.6f);
        if(lit){
            vector<PointF> lamp;
            for(int i=0;i<8;++i)lamp.emplace_back(beacon.X+unit*.9f*cosf(i*45*float(deg)),beacon.Y+unit*.9f*sinf(i*45*float(deg)));
            if(accents())animatePath(MotionLayer::Pulse,Color(230,255,70,60),0,std::move(lamp),2,7400);
            else disk(beacon.X,beacon.Y,unit*.9f,Color(230,255,70,60));
        }
        return tallest;
    }
