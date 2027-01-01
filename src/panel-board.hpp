#pragma once
#include <emmintrin.h>
// Custom build: the arrangeable Readings view.
// Each panel owns a bitmap drawn at exactly the size it is shown, so text and
// lines stay sharp at any scale. panel-grid.hpp decides where panels go; this
// file draws them, animates them and handles the mouse.
#include "hud.hpp"
#include "panel-grid.hpp"
#include "starter-layout.hpp"
#include <cstdio>
#include <cstring>
#include <memory>
#include <optional>

namespace hud {
struct PanelBoard {
    enum Part {Nothing,Body,LeftEdge,RightEdge,BottomEdge,Corner};
    struct Tile {
        panelGrid::Slot slot;
        Panel panel;
        bool strip=false,sides=false; // Has numbers beside the picture to hide.
        std::unique_ptr<Surface> art;
        double x=0,y=0,cell=0; // On screen now, before scrolling.
        bool placed=false;
        double drawMs=0;
        uint64_t drawn=0,wanted=0; // Fingerprints of the content on screen and the latest one.
        bool dirty()const{return drawn!=wanted;}
        // Pixels under the moving accents, so they can be lifted off again.
        std::vector<RECT> marks;
        // A panel that changes what it shows blends into the new picture.
        std::vector<uint32_t> prior,fresh;
        double fadeStart=0,painted=0;
        bool fading()const{return !fresh.empty();}
        bool moving()const{return art && (fading() || !art->motion.tracks.empty() || art->slewing);}
    };
    // HUD units inside a panel's own bitmap.
    static constexpr int artTop=53,artHeight=176,stripTop=228,stripHeight=48,artUnits=300;

    std::vector<Tile> tiles;       // In drawing order.
    panelGrid::Slots saved,before; // The user's arrangement, and the one a drag began with.
    struct Step {
        panelGrid::Slots slots;
        int columns=0,density=0;
        std::vector<int> on;       // Readings that were switched on. Empty when not recorded.
    };
    std::vector<Step> history;     // For undo.
    struct Named {wstring name;Step step;};
    std::vector<Named> layouts;    // Saved by the user, in the order they appear.
    static constexpr size_t maxLayouts=10;
    bool locked=false;
    int columns=0,savedColumns=0,savedDensity=0,shownDensity=0;
    // In the main window a page that is only a little too tall shrinks to fit.
    bool fitPage=false;
    double fitted=0,originX=0;     // Pixels per column then, and the margin at the left.
    // The arrangement at another density. The user's own is never changed by it.
    struct View {panelGrid::Slots base,slots;int from=0,density=0,columns=0;} view;
    struct Legacy {int key;double x,y,w;};
    std::vector<Legacy> legacy;    // Layout files from the first version.

    const Model* model=nullptr;
    Config config;
    HDC dc=nullptr;
    HBITMAP bitmap=nullptr;
    HGDIOBJ old=nullptr;
    int width=0,height=0,dpi=96;
    double scroll=0,scrollTarget=0;

    int hover=-1,active=-1;
    POINT pointer{-1,-1},start{};
    Part part=Nothing;
    bool moved=false,stale=false;
    double startX=0,startY=0,startCell=0;
    panelGrid::Slot target;
    LARGE_INTEGER clock{},frequency{};
    bool running=false;
    // What the window has to show again: everything, or just these spots.
    bool whole=true;
    std::vector<RECT> damage;
    unsigned revision=1;           // Counts settings changes.
    static constexpr double frameBudget=9; // Milliseconds of drawing per frame.
    static constexpr double contentBudget=8; // The same between accent frames.

    PanelBoard(){QueryPerformanceFrequency(&frequency);load();loadLayouts();begin();}
    ~PanelBoard(){release();}
    PanelBoard(const PanelBoard&)=delete;
    PanelBoard& operator=(const PanelBoard&)=delete;

    // ---- Saved layout ----
    static wstring file(){
        auto path=settingsPath(false);
        return path.substr(0,path.find_last_of(L"\\/")+1)+L"panel-layout.txt";
    }
    static bool usable(const panelGrid::Slot& s){
        return s.x>=0 && s.y>=0 && s.y<=2000 && s.w>=1 && s.w<=400 && s.unitW>=1 && s.unitW<=8 && s.unitH>=1 && s.unitH<=22;
    }
    void load(){
        FILE* f=_wfopen(file().c_str(),L"r");
        if(!f)return;
        if(std::fscanf(f,"grid %d %d",&savedColumns,&savedDensity)==2){
            panelGrid::Slot s;
            if(savedColumns>=8 && savedColumns<=400)
                while(saved.size()<200 && std::fscanf(f,"%d %d %d %d %d %d",&s.key,&s.x,&s.y,&s.w,&s.unitW,&s.unitH)==6){
                    if(!usable(s) || panelGrid::find(saved,s.key))continue;
                    panelGrid::resize(s,s.w);
                    saved.push_back(s);
                }
            // Older versions stop reading here, which is fine.
            char word[8]{};
            if(std::fscanf(f," %7s",word)==1 && !std::strcmp(word,"compact"))
                for(int key;std::fscanf(f,"%d",&key)==1;)if(auto s=panelGrid::find(saved,key))s->compact=true;
            if(saved.empty())savedColumns=0;
        }else{
            std::rewind(f);
            Legacy item;
            while(legacy.size()<200 && std::fscanf(f,"%d %lf %lf %lf",&item.key,&item.x,&item.y,&item.w)==4)
                if(item.x>=0 && item.x<=1 && item.y>=0 && item.y<=1 && item.w>0 && item.w<=1)legacy.push_back(item);
        }
        std::fclose(f);
    }
    void save() const{
        FILE* f=_wfopen(file().c_str(),L"w");
        if(!f)return;
        if(!saved.empty())std::fprintf(f,"grid %d %d\n",savedColumns,savedDensity);
        for(const auto& s:saved)std::fprintf(f,"%d %d %d %d %d %d\n",s.key,s.x,s.y,s.w,s.unitW,s.unitH);
        if(std::any_of(saved.begin(),saved.end(),[](auto& s){return s.compact;})){
            std::fprintf(f,"compact");
            for(const auto& s:saved)if(s.compact)std::fprintf(f," %d",s.key);
            std::fprintf(f,"\n");
        }
        std::fclose(f);
    }

    // The arrangement a new copy starts with.
    static Named standard(){
        const auto& spots=starter::spots;const int columns=starter::columns;
        Named item{starter::name,{{},columns,starter::density,{std::begin(starter::readings),std::end(starter::readings)}}};
        for(const auto& spot:spots){
            panelGrid::Slot s{spot.key,spot.x,spot.y,spot.w,0,spot.unitW,spot.unitH,spot.compact};
            panelGrid::resize(s,s.w);
            item.step.slots.push_back(s);
        }
        return item;
    }
    void take(const Named& item){saved=item.step.slots;savedColumns=item.step.columns;savedDensity=item.step.density;}
    // No saved layouts yet: offer Default. Nothing is written until a change.
    // Panels that were already moved stay where they are, and Default is there
    // to go back to.
    void begin(){
        if(GetFileAttributesW(layoutsFile().c_str())!=INVALID_FILE_ATTRIBUTES)return;
        const bool moved=GetFileAttributesW(file().c_str())!=INVALID_FILE_ATTRIBUTES;
        auto first=standard();
        if(!moved)take(first);
        layouts.push_back(std::move(first));
    }
    // The slider position a saved layout was made with.
    static int fileDensity(int fallback){
        FILE* f=_wfopen(file().c_str(),L"r");
        if(!f)return fallback;
        int cols=0,density=0;
        bool good=std::fscanf(f,"grid %d %d",&cols,&density)==2 && density>=10 && density<=maxDensity;
        std::fclose(f);
        return good?density:fallback;
    }
    // ---- Named layouts ----
    static wstring layoutsFile(){
        auto path=file();
        return path.substr(0,path.size()-4)+L"s-saved.txt";
    }
    void loadLayouts(){
        FILE* f=_wfopen(layoutsFile().c_str(),L"r, ccs=UTF-8");
        if(!f)return;
        wchar_t line[1024];
        while(fgetws(line,1024,f)){
            wstring row(line);
            while(!row.empty() && (row.back()==L'\n' || row.back()==L'\r'))row.pop_back();
            if(row.rfind(L"layout ",0)==0){
                if(layouts.size()>=maxLayouts)break;
                layouts.push_back({row.substr(7,40),{}});
                continue;
            }
            if(layouts.empty())continue;
            auto& s=layouts.back().step;
            if(row.rfind(L"on ",0)==0){
                const wchar_t* p=row.c_str()+3;
                wchar_t* end=nullptr;
                for(long id=wcstol(p,&end,10);end!=p && s.on.size()<size_t(ReadingEnd);id=wcstol(p,&end,10)){
                    if(id>=0 && id<ReadingEnd)s.on.push_back(int(id));
                    p=end;
                }
            }else if(row.rfind(L"compact ",0)==0){
                const wchar_t* p=row.c_str()+8;
                wchar_t* end=nullptr;
                for(long key=wcstol(p,&end,10);end!=p;key=wcstol(p,&end,10)){
                    if(auto slot=panelGrid::find(s.slots,int(key)))slot->compact=true;
                    p=end;
                }
            }else if(swscanf(row.c_str(),L"grid %d %d",&s.columns,&s.density)!=2){
                panelGrid::Slot slot;
                if(s.slots.size()<200 && swscanf(row.c_str(),L"%d %d %d %d %d %d",&slot.key,&slot.x,&slot.y,&slot.w,&slot.unitW,&slot.unitH)==6 &&
                   usable(slot) && !panelGrid::find(s.slots,slot.key)){
                    panelGrid::resize(slot,slot.w);
                    s.slots.push_back(slot);
                }
            }
        }
        std::fclose(f);
        layouts.erase(std::remove_if(layouts.begin(),layouts.end(),[](const Named& n){
            return n.name.empty() || n.step.slots.empty() || n.step.columns<8 || n.step.columns>400;}),layouts.end());
    }
    // Written beside the old file first, so a crash never loses the layouts.
    bool saveLayouts() const{
        auto path=layoutsFile(),temporary=path+L".new";
        FILE* f=_wfopen(temporary.c_str(),L"w, ccs=UTF-8");
        if(!f)return false;
        bool good=true;
        for(const auto& n:layouts){
            good&=std::fwprintf(f,L"layout %ls\ngrid %d %d\n",n.name.c_str(),n.step.columns,n.step.density)>0;
            if(!n.step.on.empty()){
                good&=std::fwprintf(f,L"on")>0;
                for(int id:n.step.on)good&=std::fwprintf(f,L" %d",id)>0;
                good&=std::fwprintf(f,L"\n")>0;
            }
            for(const auto& s:n.step.slots)
                good&=std::fwprintf(f,L"%d %d %d %d %d %d\n",s.key,s.x,s.y,s.w,s.unitW,s.unitH)>0;
            if(std::any_of(n.step.slots.begin(),n.step.slots.end(),[](auto& s){return s.compact;})){
                good&=std::fwprintf(f,L"compact")>0;
                for(const auto& s:n.step.slots)if(s.compact)good&=std::fwprintf(f,L" %d",s.key)>0;
                good&=std::fwprintf(f,L"\n")>0;
            }
        }
        good&=std::fclose(f)==0;
        return good && MoveFileExW(temporary.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING);
    }
    Named* layout(const wstring& name){
        for(auto& n:layouts)if(n.name==name)return &n;
        return nullptr;
    }
    static std::vector<int> readingsOn(const Config& c){
        std::vector<int> on;
        for(int i=0;i<ReadingEnd;++i)if(i!=Count && i!=EndMetric && !mapOnly(Metric(i)) && c.readingOn(Metric(i)))on.push_back(i);
        return on;
    }
    static std::vector<int> everythingOn(const Config& c){
        std::vector<int> on;
        for(int i=0;i<ReadingEnd;++i)if(i!=Count && i!=EndMetric && c.readingOn(Metric(i)))on.push_back(i);
        return on;
    }
    // The arrangement on screen, plus spots of panels still waiting for data.
    Step current(const Config& c) const{
        Step s{saved,columns?columns:savedColumns,columns?shownDensity:savedDensity,readingsOn(c)};
        for(const auto& slot:slots()){
            if(auto known=panelGrid::find(s.slots,slot.key))panelGrid::remember(*known,slot);
            else s.slots.push_back(slot);
        }
        return s;
    }
    // Save under a name, replacing a layout that already has it.
    bool store(wstring name,const Config& c){
        auto s=current(c);
        if(s.slots.empty() || s.columns<8)return false;
        if(auto old=layout(name))old->step=std::move(s);
        else if(layouts.size()<maxLayouts)layouts.push_back({std::move(name),std::move(s)});
        else return false;
        return saveLayouts();
    }
    // Panels glide to the chosen layout with the next submit. Undo goes back.
    void apply(const Step& s,const Config& c){
        cancel();record(&c);
        saved=s.slots;savedColumns=s.columns;savedDensity=s.density;
        scrollTarget=0;
        save();
    }
    bool differs(const Step& s) const{
        if(columns && s.columns!=columns)return true;
        for(const auto& t:tiles){
            auto it=std::find_if(s.slots.begin(),s.slots.end(),[&](const panelGrid::Slot& o){return o.key==t.slot.key;});
            if(it==s.slots.end() || it->compact!=t.slot.compact)return true;
            const auto spot=panelGrid::fit(*it,t.slot);
            if(spot.x!=t.slot.x || spot.y!=t.slot.y || spot.w!=t.slot.w)return true;
        }
        return false;
    }

    // The same arrangement and the same readings.
    bool matches(const Step& s,const Config& c) const{
        auto on=s.on;
        std::sort(on.begin(),on.end());
        if(differs(s) || (!on.empty() && on!=readingsOn(c)))return false;
        if(!tiles.empty())return true;
        // Not on screen: compare what is saved.
        return saved.size()<=s.slots.size() && std::all_of(saved.begin(),saved.end(),[&](const panelGrid::Slot& a){
            return std::any_of(s.slots.begin(),s.slots.end(),[&](const panelGrid::Slot& o){
                return o.key==a.key && o.x==a.x && o.y==a.y && o.w==a.w && o.compact==a.compact;});});
    }

    // ---- Geometry ----
    double unit() const{return fitted>0?fitted:double(width)/std::max(1,columns);}
    double row() const{return unit()/panelGrid::rowsPerColumn;}
    int visibleRows() const{return std::max(1,int(height/row()+.01));}
    double cellFor(const Tile& t,int w) const{return w*unit()*8/t.slot.unitW;}
    double contentWidth(const Tile& t,double cell) const{return cell*t.slot.unitW/8;}
    double contentHeight(const Tile& t,double cell) const{return cell*(t.strip?stripHeight:artHeight)/320;}
    double homeX(const panelGrid::Slot& s) const{return originX+s.x*unit();}
    double homeY(const Tile& t,const panelGrid::Slot& s) const{
        return s.y*row()+std::max(0.,(s.h*row()-contentHeight(t,cellFor(t,s.w)))/2);
    }
    RECT bounds(const Tile& t) const{
        int left=int(std::lround(t.x)),top=int(std::lround(t.y-scroll));
        return {left,top,left+int(std::lround(contentWidth(t,t.cell))),top+int(std::lround(contentHeight(t,t.cell)))};
    }
    panelGrid::Slots slots() const{
        panelGrid::Slots list;
        for(const auto& t:tiles)list.push_back(t.slot);
        return list;
    }
    Tile* tile(int key){
        for(auto& t:tiles)if(t.slot.key==key)return &t;
        return nullptr;
    }
    double maxScroll() const{
        double extra=panelGrid::bottom(slots())*row()-height;
        return extra<2?0:extra;
    }

    // ---- Drawing ----
    void release(){
        if(dc){SelectObject(dc,old);DeleteDC(dc);dc=nullptr;}
        if(bitmap){DeleteObject(bitmap);bitmap=nullptr;}
        width=height=0;
    }
    double now() const{
        LARGE_INTEGER t;QueryPerformanceCounter(&t);
        return 1000.*double(t.QuadPart)/double(frequency.QuadPart);
    }
    bool inView(const Tile& t) const{const RECT r=bounds(t);return r.bottom>0 && r.top<height;}
    void paint(Tile& t,double cell){
        int size=std::clamp(int(std::lround(cell)),40,4000);
        double began=now();
        if(!t.art)t.art=std::make_unique<Surface>();
        t.art->motion.live=false;t.art->motion.panels=config.animate && !config.theme();
        t.art->idle=locked; // Only the screen saver locks its board.
        const bool blend=t.art->motion.panels && active<0 && t.art->pixels && t.art->size==size && !t.art->slewing &&
                         // A panel out of view or on the move changes at once.
                         settled() && inView(t) &&
                         (began-t.painted>1800 || t.panel.focus==Radar);
        if(blend){
            if(!t.art->motion.saved.empty())t.art->motion.restore(t.art->pixels,t.art->grid.width());
            t.prior.assign(t.art->pixels,t.art->pixels+t.art->pixelCount());
        }
        t.fresh.clear();t.painted=began;
        t.art->motion.regions.clear();t.art->motion.saved.clear();
        Grid grid{size,1,1,0};
        grid.dashboardHeight=artUnits;
        if(!t.art->resize(grid))return;
        // Past a comfortable reading size, more room means more content.
        float zoom=size/320.f/(1.25f*dpi/96),detail=1;
        if(!t.strip && zoom>=1.3f && Surface::grows(*model,t.panel))detail=std::min(zoom,2.6f);
        t.art->renderPanel(*model,config,t.panel,t.strip,detail);
        // Panels are opaque on a black background.
        auto opaque=[](uint32_t& pixel){pixel|=0xff000000u;};
        std::for_each(t.art->pixels,t.art->pixels+t.art->pixelCount(),opaque);
        for(auto& title:t.art->titles)std::for_each(title.ink.begin(),title.ink.end(),opaque);
        if(blend && t.prior.size()==t.art->pixelCount()){
            t.fresh.assign(t.art->pixels,t.art->pixels+t.art->pixelCount());
            t.fadeStart=now();
            std::copy(t.prior.begin(),t.prior.end(),t.art->pixels);
        }
        drawAccents(t);
        t.drawMs=now()-began;
    }
    // One step from the old picture to the new one.
    void fade(Tile& t) const{
        const double k=std::min(1.,(now()-t.fadeStart)/280);
        const unsigned a=unsigned(256*k*k*(3-2*k));
        size_t i=0;const size_t n=t.fresh.size();
        const __m128i zero=_mm_setzero_si128(),solid=_mm_set1_epi32(int(0xff000000u)),
            was=_mm_set1_epi16(short(256-a)),will=_mm_set1_epi16(short(a));
        for(;i+4<=n;i+=4){
            const __m128i p=_mm_loadu_si128(reinterpret_cast<const __m128i*>(&t.prior[i])),
                q=_mm_loadu_si128(reinterpret_cast<const __m128i*>(&t.fresh[i]));
            __m128i mix=q;
            if(_mm_movemask_epi8(_mm_cmpeq_epi32(p,q))!=0xffff){
                auto half=[&](__m128i x,__m128i y){
                    return _mm_srli_epi16(_mm_add_epi16(_mm_mullo_epi16(x,was),_mm_mullo_epi16(y,will)),8);
                };
                mix=_mm_or_si128(solid,_mm_packus_epi16(half(_mm_unpacklo_epi8(p,zero),_mm_unpacklo_epi8(q,zero)),
                                                       half(_mm_unpackhi_epi8(p,zero),_mm_unpackhi_epi8(q,zero))));
            }
            _mm_storeu_si128(reinterpret_cast<__m128i*>(t.art->pixels+i),mix);
        }
        for(;i<n;++i){
            const uint32_t p=t.prior[i],q=t.fresh[i];
            if(p==q){t.art->pixels[i]=q;continue;}
            t.art->pixels[i]=0xff000000u|(((p&0xff00ff)*(256-a)+(q&0xff00ff)*a)>>8&0xff00ff)|(((p&0xff00)*(256-a)+(q&0xff00)*a)>>8&0xff00);
        }
        if(k>=1){t.fresh.clear();t.prior.clear();}
    }
    // Beams, sweeps and pulses move over the finished picture. Only the few
    // pixels under them are touched, so this costs next to nothing.
    static void drawAccents(Tile& t){
        auto& m=t.art->motion;
        if(m.tracks.empty())return;
        m.paint(t.art->pixels,t.art->grid.width(),t.art->grid.height(),GetTickCount64());
        t.marks=m.regions;
    }
    bool animated() const{
        return active<0 && std::any_of(tiles.begin(),tiles.end(),[](const Tile& t){return t.moving();});
    }
    // One frame of the accents. The caller shows the damaged spots.
    void tickAccents(){
        if(gesture() || !dc)return;
        RECT all{0,0,width,height},seen;
        for(auto& t:tiles)if(t.moving()){
            RECT r=bounds(t);
            if(!IntersectRect(&seen,&r,&all) || t.art->size!=std::lround(t.cell))continue;
            if(t.art->slewing){
                paint(t,t.cell);damage.push_back(r);
                continue;
            }
            auto before=std::move(t.marks);
            t.marks.clear();
            t.art->motion.restore(t.art->pixels,t.art->grid.width());
            if(t.fading()){
                fade(t);drawAccents(t);
                damage.push_back(r);
                continue;
            }
            drawAccents(t);
            for(auto* list:{&before,&t.marks})for(RECT m:*list){
                OffsetRect(&m,r.left,r.top-crop(t));
                if(IntersectRect(&seen,&m,&r))damage.push_back(seen);
            }
        }
        // New readings are drawn a little at a time between the frames, so
        // the motion never waits for them.
        if(running)running=refresh(contentBudget);
        flush();
    }
    // Being dragged, resized or still sliding into place.
    bool gesture() const{return active>=0 || !settled();}
    // Content alone is drawn by the accent frames while there are any.
    bool sharesFrames() const{return !gesture() && animated();}
    void flush(){
        GdiFlush();
        gather();
        if(whole || maxScroll()>0 || !std::all_of(tiles.begin(),tiles.end(),[](const Tile& t){return t.art && t.art->dc && t.art->size==std::lround(t.cell);})){
            composeDamage();return;
        }
        // Away from the outlined panel each spot is a straight copy.
        RECT over{};
        if(auto t=tile(hover)){over=bounds(*t);InflateRect(&over,2,2);}
        std::vector<RECT> plain,under;RECT part;
        for(const RECT& d:damage)(IntersectRect(&part,&d,&over)?under:plain).push_back(d);
        for(auto& t:tiles){
            const RECT home=bounds(t);
            for(const RECT& d:plain)if(IntersectRect(&part,&d,&home))
                BitBlt(dc,part.left,part.top,part.right-part.left,part.bottom-part.top,t.art->dc,part.left-home.left,part.top-home.top+crop(t),SRCCOPY);
        }
        if(!under.empty()){
            damage.swap(under);composeDamage();damage.swap(under);
        }
    }
    // Neighboring spots become one when that costs little extra area.
    void gather(){
        auto area=[](const RECT& r){return double(r.right-r.left)*(r.bottom-r.top);};
        std::vector<RECT> merged;
        for(RECT r:damage){
            for(bool again=true;again;){
                again=false;
                for(size_t i=0;i<merged.size();++i){
                    RECT both;UnionRect(&both,&r,&merged[i]);
                    if(area(both)>1.25*(area(r)+area(merged[i]))+400)continue;
                    r=both;merged[i]=merged.back();merged.pop_back();again=true;break;
                }
            }
            merged.push_back(r);
        }
        damage.swap(merged);
    }
    // ---- Skipping panels that would look the same ----
    struct Digest {
        uint64_t h=1469598103934665603ull;
        void word(uint64_t v){h=(h^v)*1099511628211ull;h^=h>>29;}
        void add(double v){uint64_t n;std::memcpy(&n,&v,sizeof n);word(n);}
        void add(const wstring& s){word(s.size());for(auto c:s)word(uint64_t(c));}
        void add(const std::vector<FieldValue>& list){
            word(list.size());
            for(const auto& f:list){add(f.title);add(f.value);add(f.unit);word(f.instant);}
        }
        void add(const Contact& p){
            add(p.name);add(p.subtitle);add(p.fields);add(p.brief);
            for(double v:{p.miles,p.bearing,p.lat,p.lon,p.strength,p.course})add(v);
            for(Tick v:{p.utc,p.subtitleAt,p.cautionUntil})word(v);
            word(p.trackId);word(uint64_t(p.glyph)*4+p.responder*2+p.unmeasuredFire);
            word(p.sources.size());for(const auto& s:p.sources){add(s.title);add(s.url);}
        }
        void add(const Reading& r){
            for(auto* s:{&r.title,&r.shortName,&r.digits,&r.unit,&r.detail,&r.note,&r.sideTitle,&r.sideValue,&r.sideUnit,&r.volumeName})add(*s);
            add(r.value);
        }
    };
    // Anything not covered here counts as changing every second.
    uint64_t signature(const Tile& t) const{
        const auto& m=*model;const auto& p=t.panel;
        const Tick now=m.viewUtc;
        Digest d;
        d.word(revision);d.word(uint64_t(t.slot.key));d.word(uint64_t(std::lround(t.cell)));d.word(now/60);
        d.add(p.details);d.word(p.side.size());for(auto id:p.side)d.add(m.sample[id]);
        d.word(p.widePlot);
        const auto every=[&](Tick seconds){d.word(now/seconds);return d.h|1;};
        if(t.strip || config.theme() || p.focus==Count)return every(1);
        if(auto late=m.late.find(p.focus);late!=m.late.end()){d.word(late->second.since);d.word(late->second.retrying);}
        const Tick tick=GetTickCount64();
        if(p.focus==Aircraft){
            const auto& list=m.cardFlights();
            auto status=m.air.status(tick);
            d.add(wstring(status?status:L""));d.word(m.air.limitedUntil);d.word(m.air.stamp);d.word(m.air.index);d.word(list.size());
            for(const auto& f:list){d.word(f.address);d.add(f.miles);d.add(f.bearing);d.add(f.track);d.add(f.call);}
            return d.h|1;
        }
        if(p.focus==Marine){
            const auto& list=m.cardShips();
            auto status=m.marine.status(tick);
            d.add(wstring(status?status:L""));d.word(m.marine.stamp);d.word(m.marine.index);d.word(list.size());
            for(const auto& f:list){d.word(f.mmsi);d.add(f.miles);d.add(f.bearing);d.add(f.track);d.add(f.call);}
            return d.h|1;
        }
        if(p.focus==Satellites){
            const auto& list=m.cardSatellites();
            auto status=m.satellites.status(now);
            d.add(wstring(status?status:L""));d.word(m.satellites.index);d.word(m.satellites.sky.computed);d.word(list.size());
            return d.h|1;
        }
        if(p.focus==Weather){
            d.add(m.sample[Weather]);d.word(m.sample.weatherUnavailable);d.word(uint64_t(m.sample.weatherCode+1));
            for(const auto& day:m.sample.week){d.word(day.date.wDay);d.add(day.low);d.add(day.high);d.word(uint64_t(day.code+1));d.word(uint64_t(day.rain+1));}
            for(double v:m.history[Weather])d.add(v);
            if(m.sample.forecast)d.word(m.sample.forecast->fetched);
            return d.h|1;
        }
        if(!extra(p.focus) || !m.instruments.count(p.focus))return every(1);
        const auto& v=m.card(p.focus);
        switch(v.kind){
        case Instrument::Numeric:case Instrument::Chart:case Instrument::Map:case Instrument::World:
        case Instrument::Table:case Instrument::Mix:case Instrument::AirMap:case Instrument::Dish:case Instrument::Precipitation:break;
        // These drift by about a pixel a second and are costly to draw.
        case Instrument::StationTrack:case Instrument::Planetary:case Instrument::Lunar:case Instrument::Solar:
        case Instrument::Jovian:{
            const bool still=v.kind!=Instrument::StationTrack && v.kind!=Instrument::Planetary;
            Digest slow;slow.add(v.headline);slow.word(v.pick(now));slow.word(revision);slow.word(uint64_t(t.slot.key));slow.word(uint64_t(std::lround(t.cell)));
            slow.word(now/3);slow.word(still?v.stamp:Tick(v.stamp!=0));slow.word(v.points.size());
            return slow.h|1;
        }
        default:return every(1);
        }
        // Second-by-second countdowns, rings and packet text.
        if((v.deadline && p.focus!=FlightRestrictions) || ((p.focus==Quakes || p.focus==Lightning) && !config.animate) || p.focus==Aprs ||
           (!v.points.empty() && v.points.front().aprs))return every(1);
        d.word(uint64_t(v.kind));d.word(v.pick(now));d.word(v.stamp);d.word(v.alertUntil>now);d.word(v.warning*2+v.offline);
        for(auto* s:{&v.headline,&v.unit,&v.caption,&v.legend,&v.event})d.add(*s);
        d.add(v.fields);d.add(v.phase);d.add(v.angle);d.add(v.range);d.word(uint64_t(v.aqi+1));
        d.word(v.points.size());for(const auto& point:v.points)d.add(point);
        for(auto* list:{&v.trace,&v.second,&v.probes}){d.word(list->size());for(double x:*list)d.add(x);}
        if(!v.frames.empty()){
            d.word(v.frames.back().id);d.word(v.frameAt(now));
            d.word(v.strikes.size());d.word(v.strikesKnown);
        }
        for(const auto& link:v.links){
            for(auto* s:{&link.station,&link.dish,&link.craft,&link.band})d.add(*s);
            for(double x:{link.elevation,link.azimuth,link.rate,link.power,double(link.history.size())})d.add(x);
            d.word(link.receiving*2+link.transmitting);
        }
        if(!v.links.empty() && !config.animate)d.word(now%3);
        if(p.focus==FlightRestrictions){d.word(now/30);return d.h|1;}
        if(v.session){d.word(v.session->entries.size());d.word(v.session->bytes);d.word(v.session->first(now));}
        d.word(uint64_t(reinterpret_cast<uintptr_t>(v.airField.get())));
        return d.h|1;
    }
    // Draw what changed, a few panels per frame, so the window never stalls.
    // Returns true while more is waiting.
    // The board often scrolls here. Only panels in view, or about to be, need
    // new content. The others get one picture and then wait until they are near.
    bool closeBy(const Tile& t) const{
        const RECT r=bounds(t);
        return maxScroll()<=0 || t.slot.key==active || (r.bottom>-height/3 && r.top<height+height/3);
    }
    bool waiting(const Tile& t) const{return t.dirty() && (closeBy(t) || !t.art);}
    bool refresh(double budget){
        const double began=now();
        bool any=false;
        for(int pass=0;pass<3;++pass)for(auto& t:tiles)if(waiting(t)){
            const RECT r=bounds(t);
            if(pass!=(r.bottom>0 && r.top<height?0:closeBy(t)?1:2))continue;
            if(const double spent=now()-began;spent>=budget || (any && spent+t.drawMs>budget))return true;
            if(t.slot.key==active || t.cell!=cellFor(t,t.slot.w))continue;
            paint(t,t.cell);t.drawn=t.wanted;any=true;
            damage.push_back(r);
        }
        return false;
    }
    bool settled() const{
        if(scroll!=scrollTarget)return false;
        return std::all_of(tiles.begin(),tiles.end(),[&](const Tile& t){
            return t.x==homeX(t.slot) && t.y==homeY(t,t.slot) && t.cell==cellFor(t,t.slot.w);});
    }
    void composeDamage(){
        if(whole || damage.empty()){if(whole)compose();return;}
        HRGN region=CreateRectRgnIndirect(&damage.front());
        for(size_t i=1;i<damage.size();++i){
            HRGN more=CreateRectRgnIndirect(&damage[i]);
            CombineRgn(region,region,more,RGN_OR);DeleteObject(more);
        }
        SelectClipRgn(dc,region);
        compose();
        SelectClipRgn(dc,nullptr);DeleteObject(region);
    }
    // Origin of the visible part of the panel's bitmap.
    static int crop(const Tile& t){return t.art->grid.px(t.strip?stripTop:artTop);}
    void compose(){
        if(!dc)return;
        RECT all{0,0,width,height};
        FillRect(dc,&all,HBRUSH(GetStockObject(BLACK_BRUSH)));
        SetStretchBltMode(dc,HALFTONE);
        SetBrushOrgEx(dc,0,0,nullptr);
        if(active>=0 && moved)if(auto t=tile(active)){
            // Where the panel will land.
            double cell=cellFor(*t,target.w);
            int x=int(std::lround(homeX(target))),y=int(std::lround(homeY(*t,target)-scroll));
            RECT r{x,y,x+int(std::lround(contentWidth(*t,cell))),y+int(std::lround(contentHeight(*t,cell)))};
            SetDCBrushColor(dc,RGB(14,34,42));
            FillRect(dc,&r,HBRUSH(GetStockObject(DC_BRUSH)));
            frame(r,RGB(64,148,176));
        }
        for(auto& t:tiles){
            if(!t.art || !t.art->dc)continue;
            RECT r=bounds(t),seen;
            if(!IntersectRect(&seen,&r,&all) || !RectVisible(dc,&r))continue;
            int w=r.right-r.left,h=r.bottom-r.top,size=t.art->size;
            int sw=int(std::lround(contentWidth(t,size))),sh=int(std::lround(contentHeight(t,size)));
            if(size==std::lround(t.cell))BitBlt(dc,r.left,r.top,sw,sh,t.art->dc,0,crop(t),SRCCOPY);
            else StretchBlt(dc,r.left,r.top,w,h,t.art->dc,0,crop(t),sw,sh,SRCCOPY);
        }
        if(active<0)drawLink();
        if(auto t=newest>=0?tile(newest):nullptr)frame(bounds(*t),RGB(120,205,235));
        if(auto t=locked?nullptr:tile(active>=0?active:hover)){
            RECT r=bounds(*t);
            if(active<0)drawToggle(*t);
            frame(r,active>=0?RGB(120,205,235):RGB(84,84,84));
            grip(r,active>=0 || part>=LeftEdge);
        }
        if(double most=maxScroll();most>0){
            int track=height,length=std::max(30,int(track*height/(height+most)));
            int y=int((track-length)*scroll/most),w=std::max(3,MulDiv(4,dpi,96));
            RECT r{width-w,y,width,y+length};
            SetDCBrushColor(dc,RGB(96,96,96));
            FillRect(dc,&r,HBRUSH(GetStockObject(DC_BRUSH)));
        }
        GdiFlush();
    }
    // Shown on the panel under the pointer: hide or bring back its numbers.
    RECT toggleBox(const Tile& t) const{
        if(!t.sides || locked)return {};
        const RECT r=bounds(t);
        const int w=MulDiv(66,dpi,96),h=MulDiv(20,dpi,96),gap=MulDiv(9,dpi,96);
        if(r.right-r.left<w+4*gap)return {};
        // Over the city or the time in the title, where it hides nothing else.
        return {r.right-gap-w,r.top+gap+MulDiv(2,dpi,96),r.right-gap,r.top+gap+MulDiv(2,dpi,96)+h};
    }
    void drawToggle(const Tile& t){
        RECT box=toggleBox(t);
        if(IsRectEmpty(&box))return;
        const bool hot=PtInRect(&box,pointer);
        auto saved=SaveDC(dc);
        SetDCBrushColor(dc,hot?RGB(48,92,108):RGB(38,38,40));
        FillRect(dc,&box,HBRUSH(GetStockObject(DC_BRUSH)));
        frame(box,hot?RGB(120,205,235):RGB(96,96,98));
        HFONT face=CreateFontW(-MulDiv(12,dpi,96),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,
                               CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
        SelectObject(dc,face);SetTextColor(dc,RGB(226,226,228));SetBkMode(dc,TRANSPARENT);
        DrawTextW(dc,t.slot.compact?L"Expand":L"Compact",-1,&box,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX);
        RestoreDC(dc,saved);DeleteObject(face);
    }
    // The key of the panel whose Compact or Expand button is at this spot.
    int toggleAt(POINT p) const{
        auto t=at(p);
        if(!t || active>=0)return -1;
        const RECT box=toggleBox(*t);
        return PtInRect(&box,p)?t->slot.key:-1;
    }
    bool anySides(bool compact) const{
        return std::any_of(tiles.begin(),tiles.end(),[&](const Tile& t){return t.sides && t.slot.compact==compact;});
    }
    // Hide or show the numbers of one panel, or of all of them with key -1.
    // The picture keeps about its size. The next submit draws and moves it.
    void setCompact(int key,bool on){
        if(active>=0 || !columns)return;
        auto list=slots();
        bool any=false;
        for(auto& s:list){
            auto t=tile(s.key);
            if(!t->sides || s.compact==on || (key>=0 && s.key!=key))continue;
            s.compact=on;any=true;
            const int w=s.unitW==5?on?s.w:(s.w*8+4)/5:std::max(3,s.w*5/8);
            s.unitW=on?5:8;
            panelGrid::resize(s,std::min(w,columns));
            panelGrid::keepInside(s,columns);
        }
        if(!any)return;
        if(key<0)list=panelGrid::packed(list,columns);
        else list=panelGrid::arrange(list,*panelGrid::find(list,key),columns,visibleRows(),false);
        place(list);
    }
    void tidy(){
        if(active>=0 || !columns || tiles.empty())return;
        auto now=slots();
        const auto next=panelGrid::packed(now,columns);
        // Without gaps there is nothing to undo either.
        if(std::all_of(next.begin(),next.end(),[&](const auto& s){
            auto was=panelGrid::find(now,s.key);
            return was && was->x==s.x && was->y==s.y && was->w==s.w;
        }))return;
        place(next);
    }
    void place(const panelGrid::Slots& list){
        record();adopt();
        for(const auto& s:list){
            auto known=panelGrid::find(saved,s.key);
            if(!known)saved.push_back(s);
            else if(known->compact!=s.compact)*known=s;
            else panelGrid::remember(*known,s);
        }
        savedColumns=columns;savedDensity=shownDensity;
        save();
    }
    // A reading was just switched on. Its panel can take a while to have data.
    void arrive(Metric id){arrivals[id]=GetTickCount64()+90000;}
    bool arrived(int key){
        int kind=key/8;
        std::vector<int> ids{kind};
        if(kind>=1000){
            kind-=1000;
            ids=kind<Count?std::vector<int>{kind}:kind<2*Count?std::vector<int>{kind-Count}:kind==2*Count?std::vector<int>{LaunchBar}:
                kind==2*Count+2?std::vector<int>{Temperatures,Fans}:kind==2*Count+3?std::vector<int>{Adapter}:
                kind>=2*Count+5?std::vector<int>{kind-2*Count-5}:std::vector<int>{};
        }
        for(int id:ids)if(auto it=arrivals.find(id);it!=arrivals.end()){
            const bool good=GetTickCount64()<it->second;
            arrivals.erase(it);
            if(good)return true;
        }
        return false;
    }
    std::map<int,Tick> arrivals;
    int newest=-1;                 // Outlined for a moment after it appears.
    Tick newestUntil=0;
    void frame(const RECT& r,COLORREF color){
        SetDCBrushColor(dc,color);
        FrameRect(dc,&r,HBRUSH(GetStockObject(DC_BRUSH)));
    }
    void grip(const RECT& r,bool hot){
        auto saved=SaveDC(dc);
        SelectObject(dc,GetStockObject(DC_PEN));
        SetDCPenColor(dc,hot?RGB(120,205,235):RGB(170,170,170));
        for(int i=1;i<=3;++i){
            int d=MulDiv(5*i,dpi,96);
            MoveToEx(dc,r.right-d,r.bottom-2,nullptr);
            LineTo(dc,r.right-1,r.bottom-d-1);
        }
        RestoreDC(dc,saved);
    }

    // ---- Links ----
    const Tile* at(POINT p) const{
        for(auto it=tiles.rbegin();it!=tiles.rend();++it){
            RECT r=bounds(*it);
            if(PtInRect(&r,p))return &*it;
        }
        return nullptr;
    }
    const ReadingLink* linkAt(POINT p) const{
        auto t=at(p);
        if(!t || !t->art || partAt(*t,p)!=Body || t->art->size!=std::lround(t->cell))return nullptr;
        RECT r=bounds(*t);
        return t->art->linkAt({p.x-r.left,p.y-r.top+crop(*t)});
    }
    void drawLink(){
        auto t=at(pointer);
        auto link=linkAt(pointer);
        if(!t || !link)return;
        RECT r=bounds(*t),box=link->bounds,footer=link->footer();
        OffsetRect(&box,r.left,r.top-crop(*t));
        OffsetRect(&footer,r.left,r.top-crop(*t));
        FrameRect(dc,&box,HBRUSH(GetStockObject(WHITE_BRUSH)));
        link->drawFooter(dc,footer,PtInRect(&footer,pointer));
    }
    // Song titles scroll in place. True if anything changed.
    bool scrollTitles(Tick time){
        bool any=false;
        for(auto& t:tiles)if(t.art && !t.art->titles.empty() && t.art->scrollTitles(time)){any=true;damage.push_back(bounds(t));}
        if(any)flush();
        return any;
    }
    bool hasTitles() const{
        return std::any_of(tiles.begin(),tiles.end(),[](const Tile& t){return t.art && !t.art->titles.empty();});
    }

    // ---- Size of the page ----
    // Panels on screen, and those that are on but still waiting for data.
    bool expected(const panelGrid::Slot& s,const panelGrid::Slots& present) const{
        return std::any_of(present.begin(),present.end(),[&](auto& p){return p.key==s.key;}) || (s.key<8000 && config.readingOn(Metric(s.key/8)));
    }
    // The saved arrangement for this density. Small steps keep it as it is;
    // larger ones set the same panels in neat rows. Going back restores it.
    const panelGrid::Slots& arranged(int density,const panelGrid::Slots& present){
        auto same=[](const panelGrid::Slots& a,const panelGrid::Slots& b){
            return a.size()==b.size() && std::equal(a.begin(),a.end(),b.begin(),[](const auto& p,const auto& q){
                return p.key==q.key && p.x==q.x && p.y==q.y && p.w==q.w && p.h==q.h;});
        };
        const int own=std::max(1,savedColumns);
        const int wanted=std::clamp(int(std::lround(own*std::sqrt(double(density)/std::max(10,savedDensity?savedDensity:density)))),own/3,own*3);
        if(saved.empty() || std::abs(wanted-own)*20<=own*3){
            view.columns=savedColumns;view.slots=saved;view.base.clear();view.density=0;
            return view.slots;
        }
        panelGrid::Slots base;
        for(const auto& s:saved)if(expected(s,present))base.push_back(s);
        if(view.density==density && view.from==own && same(base,view.base))return view.slots;
        view.density=density;view.from=own;
        view.slots=panelGrid::reflow(base,wanted,view.columns);
        view.base=std::move(base);
        return view.slots;
    }
    // A wider window makes every panel wider and so taller. A sliver over the
    // bottom is taken up by drawing slightly smaller. More than that scrolls,
    // so added panels never shrink the page or leave bars at the sides.
    void fit(const panelGrid::Slots& placed,const panelGrid::Slots& present){
        fitted=originX=0;
        if(!fitPage || placed.empty())return;
        int end=panelGrid::bottom(placed);
        // Panels still waiting for data count, so the page does not jump later.
        if(!saved.empty())for(const auto& s:view.slots)if(expected(s,present))end=std::max(end,s.y+s.h);
        const double full=double(width)/std::max(1,columns),room=(height-1)*double(panelGrid::rowsPerColumn)/std::max(1,end);
        if(room>=full || room<full*.96)return;
        fitted=room;originX=(width-room*columns)/2;
    }

    // ---- New data ----
    void submit(const Model& next,const Config& active_,int areaWidth,int areaHeight,int screenDpi,int density,HDC reference){
        model=&next;
        // Finish the gesture first. Redrawing every panel mid-drag would stutter.
        if(active>=0 || (running && !settled())){stale=true;return;}
        stale=false;config=active_;dpi=screenDpi;
        const auto& grid=next.layout.grid;
        if(grid.cell<=0)return;
        bool resized=areaWidth!=width || areaHeight!=height || !dc;
        if(resized){
            release();
            dc=CreateCompatibleDC(reference);
            bitmap=CreateCompatibleBitmap(reference,areaWidth,areaHeight);
            if(!dc || !bitmap){release();return;}
            old=SelectObject(dc,bitmap);
            width=areaWidth;height=areaHeight;
        }
        const int natural=std::max(8,int(std::ceil(width*8./grid.cell-.05)));
        if(!legacy.empty())savedColumns=natural;
        const int previous=columns;
        const double before_=unit();
        columns=savedColumns?savedColumns:natural;
        shownDensity=density;

        std::vector<Tile> list;
        std::map<int,int> seen;
        auto add=[&](int kind,Panel panel,bool strip,int x,int y){
            Tile t;
            t.slot.key=kind*8+seen[kind]++;
            t.slot.x=x;t.slot.y=y;t.strip=strip;
            t.sides=!strip && !panel.widePlot && panel.sideCount();
            if(auto known=panelGrid::find(saved,t.slot.key);known && known->compact && !strip && !panel.widePlot){
                panel.side.clear();panel.details.clear();t.slot.compact=t.sides=true;
            }
            t.slot.unitW=strip || panel.widePlot || panel.sideCount()?8:5;
            t.slot.unitH=strip?6:22;
            panelGrid::resize(t.slot,t.slot.unitW);
            // Draw every panel the same way wherever it sits.
            panel.flip=false;panel.shift=0;panel.compact=true;
            panel.innerLeft=panel.innerRight=true;
            t.panel=std::move(panel);
            list.push_back(std::move(t));
        };
        const auto& layout=next.layout;
        const int bars=int(layout.strips.size());
        const int barRows=(bars+grid.columns-1)/std::max(1,grid.columns);
        for(int i=0;i<bars;++i){
            const auto& bar=layout.strips[i];
            // These numbers are saved in the layout file. Keep them stable.
            int kind=bar.launch?2*Count:bar.music?2*Count+1:bar.cooling?2*Count+2:
                     bar.network?2*Count+3:bar.timeBar?2*Count+4:bar.auxiliary!=Count?2*Count+5+bar.auxiliary:
                     bar.graph!=Count?Count+bar.graph:int(bar.meter);
            add(1000+kind,bar,true,i%grid.columns*8,i/grid.columns*6);
        }
        int across=0;
        for(int i=0;i<int(layout.panels.size());++i){
            const auto& panel=layout.panels[i];
            if(i%grid.columns==0)across=0;
            if(panel.empty() || panel.focus==Count)continue;
            add(panel.focus,panel,false,across,barRows*6+i/grid.columns*22);
            across+=list.back().slot.unitW;
        }
        // Say so while there is nothing to show yet.
        if(list.empty() && !layout.panels.empty()){
            add(Count,layout.panels.front(),false,0,0);
            panelGrid::resize(list.back().slot,list.back().slot.unitW=8);
        }
        if(!legacy.empty()){
            for(const auto& item:legacy)for(const auto& t:list)if(t.slot.key==item.key){
                auto s=t.slot;
                s.x=int(std::lround(item.x*columns));s.y=int(std::lround(item.y*height/row()));
                panelGrid::resize(s,std::max(1,int(std::lround(item.w*columns))));
                saved.push_back(s);
            }
            legacy.clear();savedDensity=density;
            if(saved.empty())savedColumns=0;
        }
        panelGrid::Slots present;
        for(const auto& t:list)present.push_back(t.slot);
        const auto& arrangement=arranged(density,present);
        columns=saved.empty() || !savedColumns?natural:view.columns;
        auto placed=panelGrid::restore(arrangement,present,columns,visibleRows());
        const int shown=newest;
        for(const auto& t:list)if(!tile(t.slot.key) && arrived(t.slot.key)){
            placed=panelGrid::reveal(std::move(placed),t.slot.key,columns,int(std::ceil(scrollTarget/row()-.01)),visibleRows());
            newest=t.slot.key;newestUntil=GetTickCount64()+2600;
        }
        const bool fresh_=newest!=shown;
        fit(placed,present);
        const bool rescaled=std::abs(unit()-before_)>1e-6;
        if(newest>=0 && GetTickCount64()>newestUntil){newest=-1;whole=true;}
        for(auto& t:list){
            t.slot=*panelGrid::find(placed,t.slot.key);
            if(auto last=tile(t.slot.key)){
                t.art=std::move(last->art);t.drawn=last->drawn;t.drawMs=last->drawMs;
                t.marks=std::move(last->marks);
                t.x=last->x;t.y=last->y;t.cell=last->cell;t.placed=last->placed && !resized && !rescaled && previous==columns;
            }
            if(!t.placed){home(t);t.placed=true;}
            // Glide only between spots; a new size appears at once.
            t.cell=cellFor(t,t.slot.w);
        }
        // Keep the drawing order, so the last panel moved stays on top.
        std::map<int,int> order;
        for(const auto& t:tiles)order.emplace(t.slot.key,int(order.size()));
        std::stable_sort(list.begin(),list.end(),[&](const Tile& a,const Tile& b){
            auto rank=[&](const Tile& t){auto it=order.find(t.slot.key);return it==order.end()?-1:it->second;};
            return rank(a)<rank(b);
        });
        if(resized || rescaled || previous!=columns || list.size()!=tiles.size())whole=true;
        for(size_t i=0;!whole && i<list.size();++i)whole=!panelGrid::find(present,tiles[i].slot.key);
        tiles=std::move(list);
        for(auto& t:tiles)t.wanted=signature(t);
        if(auto t=fresh_?tile(newest):nullptr){
            const double y=homeY(*t,t->slot),h=t->slot.h*row();
            if(y<scrollTarget || y+h>scrollTarget+height)scrollTarget=y;
            keep();
        }
        scrollTarget=std::clamp(scrollTarget,0.,maxScroll());
        scroll=std::clamp(scroll,0.,maxScroll());
        const bool more=refresh(sharesFrames()?0:frameBudget);
        if(more || !settled())wake();
        composeDamage();
    }
    // The page is closing or changing: forget the pictures, not the layout.
    void sleep(){whole=true;damage.clear();cancel();tiles.clear();running=stale=false;hover=-1;pointer={-1,-1};scroll=scrollTarget=0;}
    void home(Tile& t){t.x=homeX(t.slot);t.y=homeY(t,t.slot);t.cell=cellFor(t,t.slot.w);}

    // ---- Animation ----
    void wake(){if(!running){running=true;QueryPerformanceCounter(&clock);}}
    // Advance to the present and redraw. False once everything has settled.
    bool step(bool animate){
        if(!running || !dc)return running=false;
        LARGE_INTEGER t;QueryPerformanceCounter(&t);
        double ms=std::clamp(1000.*double(t.QuadPart-clock.QuadPart)/double(frequency.QuadPart),0.,50.);
        clock=t;
        double blend=animate?1-std::exp(-ms/55):1;
        bool busy=false;
        auto ease=[&](double& value,double goal,double close=.4){
            value+=(goal-value)*blend;
            if(std::abs(goal-value)<close)value=goal;else busy=true;
        };
        // Holding a panel at the top or bottom edge scrolls a tall layout.
        if(active>=0 && moved){
            int edge=MulDiv(28,dpi,96);
            double push=pointer.y<edge?pointer.y-edge:pointer.y>height-edge?pointer.y-(height-edge):0;
            if(push && maxScroll()>0){
                scrollTarget=std::clamp(scrollTarget+std::clamp(push/edge,-1.,1.)*ms,0.,maxScroll());
                scroll=scrollTarget;follow();busy=true;
            }
        }
        scrollTarget=std::clamp(scrollTarget,0.,maxScroll());
        // Only new content? Then leave the rest of the window alone.
        if(active<0 && settled()){
            if(animated()){composeDamage();return false;}
            bool more=refresh(frameBudget);
            composeDamage();
            return running=more;
        }
        whole=true;
        // Finish any cross-fade, so half of one never scrolls by.
        for(auto& t:tiles)if(t.fading() && t.art && t.fresh.size()==t.art->pixelCount()){
            t.art->motion.restore(t.art->pixels,t.art->grid.width());
            t.fadeStart=now()-1000;fade(t);drawAccents(t);
        }
        ease(scroll,scrollTarget);
        for(auto& item:tiles){
            if(item.slot.key!=active || !moved){
                ease(item.x,homeX(item.slot));
                ease(item.y,homeY(item,item.slot));
                ease(item.cell,cellFor(item,item.slot.w));
            }
            // Redraw at the size on screen. Slow panels wait for the end of
            // the gesture; everything is sharp again once it settles.
            bool settled=item.slot.key!=active && item.cell==cellFor(item,item.slot.w);
            if(item.art && model && item.art->size!=std::lround(item.cell) && (settled || item.drawMs<9) &&
               (item.strip || !extra(item.panel.focus) || model->instruments.count(item.panel.focus))){
                paint(item,item.cell);
                if(settled)item.drawn=item.wanted=signature(item);
            }
            busy|=waiting(item);
        }
        if(active<0)refresh(frameBudget); // Fresh as they scroll into view.
        compose();
        running=busy;
        return busy;
    }

    double elapsed() const{
        LARGE_INTEGER t;QueryPerformanceCounter(&t);
        return 1000.*double(t.QuadPart-clock.QuadPart)/double(frequency.QuadPart);
    }

    // ---- Mouse, in area coordinates ----
    Part partAt(const Tile& t,POINT p) const{
        RECT r=bounds(t);
        if(!PtInRect(&r,p))return Nothing;
        if(locked)return Body;
        int edge=MulDiv(7,dpi,96),corner=std::min<int>(MulDiv(24,dpi,96),(r.bottom-r.top)/2);
        if(p.x>=r.right-corner && p.y>=r.bottom-corner)return Corner;
        if(p.x>=r.right-edge)return RightEdge;
        if(p.x<r.left+edge)return LeftEdge;
        if(p.y>=r.bottom-edge)return BottomEdge;
        return Body;
    }
    static const wchar_t* cursor(Part part,bool moving){
        switch(part){
        case Corner:return IDC_SIZENWSE;
        case LeftEdge:case RightEdge:return IDC_SIZEWE;
        case BottomEdge:return IDC_SIZENS;
        case Body:return moving?IDC_SIZEALL:nullptr;
        default:return nullptr;
        }
    }
    bool held() const{return active>=0;}
    // Highlight the panel under the pointer. True if the picture changed.
    bool point(POINT p){
        auto oldLink=linkAt(pointer);
        pointer=p;
        auto t=p.x<0?nullptr:at(p);
        int key=t?t->slot.key:-1;
        Part over=t?partAt(*t,p):Nothing;
        auto link=linkAt(p);
        bool changed=key!=hover || over!=part || link!=oldLink || link || (t && t->sides);
        hover=key;part=over;
        // The odds chart is read by where the pointer is across its panel.
        for(auto& tile:tiles)if(tile.art){
            const RECT r=bounds(tile);
            const bool on=&tile==t && r.right>r.left;
            const float scrub=on?std::clamp(float(p.x-r.left)/(r.right-r.left),0.f,1.f):-1;
            if(scrub!=tile.art->scrub){
                const bool odds=tile.panel.focus==Odds;
                tile.art->scrub=scrub;
                if(odds){
                    changed=true;
                    // With motion off nothing else would redraw it.
                    if(!tile.art->motion.panels)paint(tile,tile.cell);
                }
            }
        }
        if(changed)compose();
        return changed;
    }
    bool press(POINT p){
        auto t=at(p);
        if(!t || !dc || locked || toggleAt(p)>=0)return false;
        active=t->slot.key;part=partAt(*t,p);moved=false;start=pointer=p;
        startX=t->x;startY=t->y-scroll;startCell=t->cell;
        before=slots();target=t->slot;
        return true;
    }
    void follow(){
        auto t=tile(active);
        if(!t)return;
        double dx=pointer.x-start.x,dy=pointer.y-start.y;
        auto next=*panelGrid::find(before,active);
        if(part==Body){
            t->x=std::clamp(startX+dx,0.,std::max(0.,width-contentWidth(*t,t->cell)));
            t->y=std::max(0.,startY+dy+scroll);
            next.x=int(std::lround((t->x-originX)/unit()));
            next.y=int(std::lround(t->y/row()));
            // Below the last panel there is nothing to line up with.
            next.y=std::min(next.y,std::max(panelGrid::bottom(before),visibleRows()));
            panelGrid::magnet(next,before,columns);
        }else{
            double w=contentWidth(*t,startCell),h=contentHeight(*t,startCell),ratio=w/std::max(1.,h);
            double grow=part==LeftEdge?-dx:part==RightEdge?dx:part==BottomEdge?dy*ratio:
                        (dx*ratio*ratio+dy*ratio)/(1+ratio*ratio);
            // Stop at the bottom of the window, unless the panel already sits there.
            double room=(height-startY)*ratio;
            double most=std::min(double(width),room>w*1.25?room:height*ratio);
            double wide=std::clamp(w+grow,std::min(panelGrid::minimumWidth(next)*unit(),w),std::max(w,most));
            t->cell=wide*8/next.unitW;
            const int edge=next.x+next.w;
            panelGrid::resize(next,std::clamp(int(std::lround(wide/unit())),1,columns));
            if(part==LeftEdge){
                next.x=std::max(0,edge-next.w);
                t->x=std::max(0.,startX+w-wide);
            }else{
                // Against the right side of the window, grow to the left instead.
                next.x=std::min(next.x,columns-next.w);
                t->x=std::min(startX,std::max(0.,width-wide));
            }
        }
        if(next.x==target.x && next.y==target.y && next.w==target.w && moved)return;
        auto list=panelGrid::arrange(before,next,columns,visibleRows(),part==Body);
        for(auto& item:tiles)if(auto s=panelGrid::find(list,item.slot.key))item.slot=*s;
        target=t->slot;
    }
    // True while a real drag is under way.
    bool drag(POINT p){
        if(active<0)return false;
        pointer=p;
        if(!moved){
            if(std::abs(p.x-start.x)<GetSystemMetrics(SM_CXDRAG) && std::abs(p.y-start.y)<GetSystemMetrics(SM_CYDRAG))return false;
            auto it=std::find_if(tiles.begin(),tiles.end(),[&](const Tile& t){return t.slot.key==active;});
            if(it==tiles.end()){active=-1;return false;}
            std::rotate(it,it+1,tiles.end());
            target.w=0; // Force the first arrangement.
            follow();moved=true;
        }else follow();
        wake();
        return true;
    }
    // Returns true after a real drag, so it is not also treated as a click.
    bool drop(){
        bool changed=moved;
        active=-1;moved=false;part=Nothing;
        if(!changed)return false;
        keep();
        wake();
        return true;
    }
    void cancel(){
        if(active<0)return;
        if(moved)for(auto& t:tiles)if(auto s=panelGrid::find(before,t.slot.key))t.slot=*s;
        active=-1;moved=false;part=Nothing;
        wake();
    }
    // A change made at another density starts from what that density shows.
    void adopt(){
        if(view.base.empty())return;
        for(auto& s:saved){
            if(auto shown=panelGrid::find(view.slots,s.key))s=*shown;
            else panelGrid::keepInside(s,columns);
        }
        view.base.clear();view.density=0;
    }
    // Save the arrangement on screen, and remember the previous one for undo.
    void record(const Config* c=nullptr){
        history.push_back({saved,savedColumns,savedDensity,c?readingsOn(*c):std::vector<int>{}});
        if(history.size()>30)history.erase(history.begin());
    }
    void keep(){
        record();adopt();
        // Panels waiting for data keep their saved spot.
        for(const auto& s:slots()){
            if(auto known=panelGrid::find(saved,s.key))panelGrid::remember(*known,s);
            else saved.push_back(s);
        }
        savedColumns=columns;savedDensity=shownDensity;
        save();
    }
    // Returns the step that was restored, for its density and readings.
    std::optional<Step> undo(){
        if(active>=0 || history.empty())return {};
        auto step=std::move(history.back());
        history.pop_back();
        saved=step.slots;savedColumns=step.columns;savedDensity=step.density;
        save();
        return step;
    }
    // Back to 100%.
    bool reset(int key){
        auto t=tile(key);
        if(!t || active>=0 || locked || t->slot.w==t->slot.unitW)return false;
        auto list=slots();
        auto s=t->slot;
        panelGrid::resize(s,s.unitW);
        auto next=panelGrid::arrange(list,s,columns,visibleRows(),false);
        for(auto& item:tiles)if(auto to=panelGrid::find(next,item.slot.key))item.slot=*to;
        keep();
        wake();
        return true;
    }
    void resetAll(){
        record();
        take(standard());scrollTarget=0;
        save();
    }
    bool wheel(int delta){
        if(maxScroll()<=0)return false;
        scrollTarget=std::clamp(scrollTarget-delta*MulDiv(90,dpi,96)/double(WHEEL_DELTA),0.,maxScroll());
        wake();
        return true;
    }
};
}
