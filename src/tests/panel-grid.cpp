// Layout rules for the Readings panels. Build and run:
//   g++ -std=c++17 -O2 -static src/tests/panel-grid.cpp -o build/panel-grid.exe
#include "../panel-grid.hpp"
#include <cstdio>
#include <random>
using namespace hud::panelGrid;

static int failures=0;
#define CHECK(x) do{if(!(x)){++failures;std::printf("FAILED line %d: %s\n",__LINE__,#x);}}while(0)

static bool valid(const Slots& list,int columns){
    for(size_t i=0;i<list.size();++i){
        const auto& s=list[i];
        if(s.x<0 || s.y<0 || s.x+s.w>columns)return false;
        for(size_t j=0;j<i;++j)if(hits(s,list[j]))return false;
    }
    return true;
}
static Slot at(const Slots& list,int key){for(auto& s:list)if(s.key==key)return s;return {};}
static bool same(const Slots& a,const Slots& b){
    for(auto& s:a){auto o=at(b,s.key);if(o.x!=s.x || o.y!=s.y || o.w!=s.w)return false;}
    return a.size()==b.size();
}
static Slots sample(int columns,int count){
    Slots list;
    int x=0,row=6;
    for(int i=0;i<columns/8;++i){Slot s;s.key=100+i;s.x=i*8;s.unitH=s.h=6;list.push_back(s);}
    for(int i=0;i<count;++i){
        Slot s;s.key=i;
        if(i%4==0)s.w=s.unitW=5;
        if(x+s.w>columns){x=0;row+=22;}
        s.x=x;s.y=row;x+=s.w;list.push_back(s);
    }
    return list;
}
int main(){
    const int columns=50,rows=136;
    auto start=sample(columns,20);
    CHECK(valid(start,columns));

    // Holding a panel still changes nothing.
    CHECK(same(start,arrange(start,at(start,1),columns,rows,true)));
    CHECK(same(start,arrange(start,at(start,1),columns,rows,false)));

    // Same-size neighbors trade places, and nobody else moves.
    auto a=at(start,1),b=at(start,2);
    auto target=a;target.x=b.x-1;
    auto swapped=arrange(start,target,columns,rows,true);
    CHECK(at(swapped,1).x==b.x && at(swapped,1).y==b.y);
    CHECK(at(swapped,2).x==a.x && at(swapped,2).y==a.y);
    int changed=0;
    for(auto& s:start){auto o=at(swapped,s.key);changed+=o.x!=s.x || o.y!=s.y;}
    CHECK(changed==2);

    // Growing pushes neighbors away, keeps the corner fixed, and undoes itself.
    auto big=a;resize(big,16);
    auto grown=arrange(start,big,columns,rows,false);
    CHECK(valid(grown,columns));
    CHECK(at(grown,1).x==a.x && at(grown,1).y==a.y && at(grown,1).w==16);
    CHECK(bottom(grown)<=rows);
    CHECK(same(start,arrange(start,a,columns,rows,false)));

    // Saving and restoring is exact; a missing panel leaves its gap.
    CHECK(same(grown,restore(grown,grown,columns,rows)));
    Slots fewer;
    for(auto& s:grown)if(s.key!=7)fewer.push_back(s);
    auto partial=restore(grown,fewer,columns,rows);
    CHECK(same(fewer,partial));
    CHECK(same(grown,restore(grown,start,columns,rows)));

    // Random drags and resizes never overlap, lose or misplace a panel.
    std::mt19937 random(7);
    auto pick=[&](int n){return int(random()%unsigned(n));};
    for(int round=0;round<300;++round){
        int wide=30+pick(40);
        auto list=restore({},sample(wide,8+pick(24)),wide,rows);
        CHECK(valid(list,wide));
        for(int step=0;step<25;++step){
            auto s=list[pick(int(list.size()))];
            bool moving=pick(2);
            if(moving){s.x=pick(wide);s.y=pick(140);magnet(s,list,wide);}
            else{resize(s,std::clamp(minimumWidth(s)+pick(24),1,wide-s.x));}
            auto next=arrange(list,s,wide,rows,moving);
            CHECK(next.size()==list.size());
            CHECK(valid(next,wide));
            if(!moving)CHECK(at(next,s.key).w==s.w && at(next,s.key).x==s.x);
            list=next;
        }
        CHECK(same(list,restore(list,list,wide,rows)));
    }
    std::printf(failures?"%d failures\n":"Panel grid tests passed\n",failures);
    return failures?1:0;
}
