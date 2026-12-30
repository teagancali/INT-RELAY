#pragma once
// Custom build: layout rules for the Readings panels, without any drawing.
// A column is 40 HUD units and a row is 8. Every panel starts on a line of
// this grid, so edges always meet and no two panels can overlap.
#include <algorithm>
#include <cstdlib>
#include <vector>

namespace hud::panelGrid {
constexpr int columnUnits=40,rowsPerColumn=5;
struct Slot {
    int key=0;
    int x=0,y=0,w=8,h=22;
    int unitW=8,unitH=22; // Size at 100%.
    bool compact=false;   // Without the column of numbers on its left.
};
using Slots=std::vector<Slot>;

inline int heightFor(const Slot& s,int w){return (s.unitH*w+s.unitW-1)/s.unitW;}
inline void resize(Slot& s,int w){s.w=w;s.h=heightFor(s,w);}
inline int minimumWidth(const Slot& s){return std::max(3,(s.unitW*5+7)/8);}
inline bool hits(const Slot& a,const Slot& b){
    return a.x<b.x+b.w && b.x<a.x+a.w && a.y<b.y+b.h && b.y<a.y+a.h;
}
inline const Slot* blocker(const Slots& placed,const Slot& s){
    for(const auto& other:placed)if(other.key!=s.key && hits(other,s))return &other;
    return nullptr;
}
inline Slot* find(Slots& list,int key){
    for(auto& s:list)if(s.key==key)return &s;
    return nullptr;
}
inline int bottom(const Slots& list){
    int end=0;
    for(const auto& s:list)end=std::max(end,s.y+s.h);
    return end;
}
// Straight down until clear.
inline void sink(Slot& s,const Slots& placed){
    while(auto other=blocker(placed,s))s.y=other->y+other->h;
}
// Straight up until something is in the way.
inline void rise(Slot& s,const Slots& placed){
    while(s.y>0){
        --s.y;
        if(blocker(placed,s)){++s.y;return;}
    }
}
// The closest gap in the first `rows` rows.
inline bool nearest(Slot& s,const Slots& placed,int columns,int rows){
    if(!blocker(placed,s) && s.x>=0 && s.x+s.w<=columns && s.y>=0 && s.y+s.h<=rows)return true;
    Slot best=s,spot=s;
    long long least=-1;
    for(spot.y=0;spot.y+s.h<=rows;++spot.y)for(spot.x=0;spot.x+s.w<=columns;++spot.x){
        long long dx=(spot.x-s.x)*rowsPerColumn,dy=spot.y-s.y,distance=dx*dx+dy*dy;
        if((least>=0 && distance>=least) || blocker(placed,spot))continue;
        least=distance;best=spot;
    }
    if(least<0)return false;
    s=best;
    return true;
}
inline void readingOrder(Slots& list){
    std::stable_sort(list.begin(),list.end(),[](const Slot& a,const Slot& b){return a.y!=b.y?a.y<b.y:a.x<b.x;});
}
inline void keepInside(Slot& s,int columns){
    if(s.w>columns)resize(s,columns);
    s.x=std::clamp(s.x,0,columns-s.w);
    s.y=std::max(0,s.y);
}

// Line the panel being dragged up with a neighbor's edge when it is close.
inline void magnet(Slot& s,const Slots& others,int columns){
    int bestX=2,bestY=5,x=s.x,y=s.y;
    auto tryX=[&](int at){if(int d=std::abs(at-s.x);d<bestX){bestX=d;x=at;}};
    auto tryY=[&](int at){if(int d=std::abs(at-s.y);d<bestY){bestY=d;y=at;}};
    tryX(0);tryX(columns-s.w);tryY(0);
    for(const auto& o:others){
        if(o.key==s.key)continue;
        tryX(o.x);tryX(o.x+o.w);tryX(o.x-s.w);tryX(o.x+o.w-s.w);
        if(o.x<s.x+s.w && s.x<o.x+o.w){tryY(o.y);tryY(o.y+o.h);tryY(o.y-s.h);}
        else tryY(o.y);
    }
    s.x=x;s.y=y;
    keepInside(s,columns);
}

// Where everything goes while `active` is moved or resized. This depends only
// on the arrangement when the drag began and the current target, so passing
// over a panel and backing off always restores it.
inline Slots arrange(const Slots& before,Slot active,int columns,int rows,bool moving){
    keepInside(active,columns);
    Slots others;
    Slot origin=active;
    for(const auto& s:before){
        if(s.key==active.key)origin=s;
        else others.push_back(s);
    }
    if(moving){
        // Dropping on a panel that fits the vacated spot trades places.
        Slot* swap=nullptr;
        int most=0;
        for(auto& o:others){
            int w=std::min(o.x+o.w,active.x+active.w)-std::max(o.x,active.x);
            int h=std::min(o.y+o.h,active.y+active.h)-std::max(o.y,active.y);
            if(w<=0 || h<=0 || 2*w*h<=std::min(o.w*o.h,active.w*active.h))continue;
            if(o.w>origin.w || o.h>origin.h || w*h<=most)continue;
            most=w*h;swap=&o;
        }
        if(swap){
            Slot target=active;
            target.x=swap->x;target.y=swap->y;
            keepInside(target,columns);
            Slot moved=*swap;
            moved.x=origin.x;moved.y=origin.y;
            if(!hits(moved,target)){active=target;*swap=moved;}
        }
    }
    readingOrder(others);
    Slots placed{active};
    const int middle=2*active.y+active.h;
    for(auto s:others){
        if(hits(s,active) && 2*s.y+s.h<middle && active.y>=s.h){
            Slot above=s;
            above.y=active.y-s.h;
            if(!blocker(placed,above))s=above;
        }
        sink(s,placed);
        rise(s,placed);
        placed.push_back(s);
    }
    // Let the active panel settle too, then close what it left behind.
    rise(placed.front(),placed);
    readingOrder(placed);
    Slots settled;
    for(auto s:placed){
        // Everything above is final; panels still to come are below or beside.
        rise(s,settled);
        if(blocker(settled,s))sink(s,settled);
        settled.push_back(s);
    }
    // Pushed past the bottom of the window? Use a gap elsewhere if there is one.
    for(size_t i=0;i<settled.size();++i){
        auto s=settled[i];
        if(s.key==active.key || s.y+s.h<=rows)continue;
        if(nearest(s,settled,columns,rows))settled[i]=s;
    }
    return settled;
}

// Close every gap, keeping the panels roughly in reading order.
inline Slots packed(Slots list,int columns){
    readingOrder(list);
    Slots placed;
    for(auto s:list){
        keepInside(s,columns);
        const int end=bottom(placed);
        bool done=false;
        for(s.y=0;!done && s.y<=end;++s.y)for(s.x=0;s.x+s.w<=columns;++s.x)
            if(!blocker(placed,s)){placed.push_back(s);done=true;break;}
    }
    return placed;
}
// The same panels at another size of page: wider pages show them smaller. A
// width near the wanted one is chosen so the rows come out full.
inline Slots reflow(const Slots& list,int wanted,int& columns){
    int widest=1;
    long long area=0;
    for(const auto& s:list){widest=std::max(widest,s.w);area+=(long long)(s.w)*s.h;}
    wanted=std::max(wanted,widest);
    Slots best;
    double most=-1;
    const int reach=std::max(2,wanted/5);
    for(int n=std::max(widest,wanted-reach);n<=wanted+reach;++n){
        auto next=packed(list,n);
        const double score=double(area)/(double(n)*std::max(1,bottom(next)))-.004*std::abs(n-wanted);
        if(score>most){most=score;best=std::move(next);columns=n;}
    }
    return best;
}
// Bring a panel that was just switched on into the part of the page in view:
// the nearest gap there, or the top of it with the others moving down.
inline Slots reveal(Slots list,int key,int columns,int top,int rows){
    auto item=find(list,key);
    if(!item || (item->y>=top && item->y+item->h<=top+rows))return list;
    Slot s=*item;
    Slots others;
    for(auto o:list)if(o.key!=key){o.y-=top;others.push_back(o);}
    s.y=0;
    if(nearest(s,others,columns,rows)){s.y+=top;*item=s;return list;}
    s=*item;s.y=top;keepInside(s,columns);
    Slots placed{s};
    readingOrder(list);
    // What starts above the view and reaches into it stays; the new panel goes below that.
    for(const auto& o:list)if(o.key!=key && o.y<top){sink(s,{o});}
    placed.front()=s;
    for(auto o:list)if(o.key!=key){if(o.y>=top)sink(o,placed);placed.push_back(o);}
    return placed;
}

// Where a saved panel goes now. The column of numbers on its left is only
// there while it has data. Without it the picture stays where it was, and
// rounding down keeps the panel inside its saved spot.
inline Slot fit(const Slot& saved,Slot s){
    const int w=saved.unitW==s.unitW?saved.w:std::max(1,saved.w*s.unitW/saved.unitW);
    s.x=std::max(0,saved.x+saved.w-w);s.y=saved.y;
    resize(s,w);
    return s;
}
// Save where a panel is now. While its numbers are missing, keep the full
// size on file and only follow a move.
inline void remember(Slot& saved,const Slot& s){
    const auto shown=fit(saved,s);
    if(saved.unitW==s.unitW || shown.w!=s.w){saved=s;return;}
    saved.x=std::max(0,saved.x+s.x-shown.x);saved.y=s.y;
}

// Fit a saved arrangement to the panels that exist now. Saved panels keep
// their place; new ones take the nearest gap, inside the window if possible.
inline Slots restore(const Slots& saved,Slots present,int columns,int rows){
    Slots known,fresh,placed;
    for(auto s:present){
        const Slot* old=nullptr;
        for(const auto& item:saved)if(item.key==s.key)old=&item;
        if(!old){fresh.push_back(s);continue;}
        s=fit(*old,s);
        keepInside(s,columns);
        known.push_back(s);
    }
    readingOrder(known);
    for(auto s:known){sink(s,placed);placed.push_back(s);}
    readingOrder(fresh);
    for(auto s:fresh){
        keepInside(s,columns);
        if(!nearest(s,placed,columns,rows)){
            s.y=std::max(s.y,0);
            sink(s,placed);
        }
        placed.push_back(s);
    }
    return placed;
}
}
