#pragma once
#include "hud.hpp"
#include <array>
#include <functional>
#include <future>
#include <map>
#include <optional>
#include <set>

// Custom build: the News page. Dozens of public news feeds side by side,
// with a few panels worked out from them, military aircraft and shipping.
namespace hud {
struct WireStory {Tick utc=0;wstring title,brief,link;};
struct WireClock {wstring city,time;};
vector<WireClock> homeClocks(const Config& c,std::optional<int> offset,Tick utc);
struct WireReply {bool answered=false;vector<WireStory> stories;}; // A quiet feed still answers.
struct WireGate {wstring name;Tick day=0;double total=0,tankers=0,mean=0;vector<double> days;};
struct WireCraft {wstring call,type;double lat=0,lon=0;int feet=0,knots=0;};
struct WireQuote {wstring symbol;double price=0,change=0;vector<double> line;};
struct WireChoice {wstring name,token;double chance=0,move=0,week=0,volume=0,order=0;};
struct WireOdds {
    enum Group {War=1,Politics=2,Economy=4};
    wstring question,link;
    vector<WireChoice> choices; // By date for "by…?" questions, or the likeliest first.
    size_t lead=0;              // The one shown when there is room for one.
    double volume=0;            // Dollars in the last day.
    Tick closes=0;
    int groups=0;
    // Filled in by the page.
    vector<double> line;Tick changed=0;int direction=0;
    const WireChoice& best()const{return choices[lead];}
};
struct WireEvent {Tick utc=0;wstring place,name,forecast,before;bool high=false;};
struct WireNotice {Tick utc=0;bool cyber=false;int level=0;wstring name,link;};
struct WireAgenda {vector<WireEvent> events;vector<WireNotice> notices;};
vector<WireOdds> readOdds(const std::string& text,int group);
vector<WireOdds> fetchOdds();
// A week of prices for each token.
std::map<wstring,vector<double>> fetchOddsLines(vector<wstring> tokens);
WireAgenda fetchAgenda();
WireReply fetchWire(const wstring& url,bool home);
vector<WireGate> fetchGates();
vector<WireCraft> fetchMilitary();
vector<WireQuote> fetchQuotes();

struct Wire {
    enum Topic {World,Nation,Local,Conflict,Markets,Cyber,TopicCount};
    enum Pane {Everything,Reader,Top,WorldPane,NationPane,LocalPane,ConflictPane,MarketPane,CyberPane,Risk,Military,Gates,Odds,Calendar,Notices,PaneCount};
    static const wchar_t* topicName(int topic);
    static COLORREF topicColor(int topic);
    struct Source {
        wstring name,url;
        bool home=false; // A town's own papers: any language, and a week of them.
        int topic=World;
        Tick every=300;
        bool on=true;
        Tick due=0,received=0,tried=0;
        int count=0,fails=0;
        std::future<WireReply> task;
    };
    struct Item {
        WireStory story;
        Tick seen=0;
        int source=0,topic=World;
        unsigned regions=0;      // Bits, one for each place in the risk panel.
        bool conflict=false,fresh=false;
        int lead=-1,outlets=1;   // The first report of the same story, and who else has it.
        vector<uint32_t> words;
    };
    struct RiskRow {int score=0,day=0,recent=0,outlets=0,conflict=0;std::array<int,24> hours{};};
    vector<Source> sources;
    vector<Item> items; // Newest first.
    vector<int> top;    // Leading reports of the most widely covered stories.
    vector<RiskRow> risk;
    vector<WireGate> gates;
    vector<WireCraft> craft;
    vector<WireQuote> quotes;
    vector<WireOdds> odds;
    WireAgenda agenda;
    Tick craftAt=0,quotesAt=0,gatesAt=0;
    wstring latest;Tick latestAt=0;int latestCount=0;
    std::optional<int> homeOffset; // Seconds from UTC in the home city, once its weather is known.

    ~Wire();
    // Once a second. True when there is something new to draw.
    bool step(const Config& c,bool visible);
    void toggle(size_t source,const Config& c);
    wstring switchedOff() const;
    int live() const;

    // Between full drawings only the clocks and the bottom line change.
    void render(HDC like,int w,int h,int dpi,const Config& c,bool full=true);
    RECT head() const {return {0,0,width,tape.top};}
    RECT foot() const {return {0,crawl.bottom,width,height};}
    void present(HDC to,const RECT& area,bool moving);
    RECT tape{},crawl{}; // The two moving strips, in page coordinates.
    bool moving() const {return tapeStrip.width>0 || crawlStrip.width>0;}
    bool point(POINT p);
    bool wheel(int delta);
    bool press(POINT p,wstring& open); // True to redraw. Fills open with an address.
    bool clear();
    bool hot() const {return hovered>=0;}
private:
    enum HitKind {Story,Filter,Region,Address,Market,MarketGroup};
    struct Hit {RECT box;HitKind kind;int value;};
    struct Strip {
        HDC dc=nullptr;HBITMAP bitmap=nullptr;HGDIOBJ old=nullptr;
        int width=0,height=0;
        double at=0;
        struct Link {int left,right;wstring url;};
        vector<Link> links;
        void release();
        bool make(HDC like,int w,int h);
        void steal(Strip& other);
    } tapeStrip,crawlStrip,crawlNext; // The next lap follows the current one.
    ULONGLONG lastFrame=0;
    bool crawlSettled=false;
    std::set<wstring> known;
    bool settled=false;ULONGLONG began=0;
    std::future<vector<WireGate>> gateTask;
    std::future<vector<WireCraft>> craftTask;
    std::future<vector<WireQuote>> quoteTask;
    std::future<vector<WireOdds>> oddsTask;
    std::future<WireAgenda> agendaTask;
    std::future<std::map<wstring,vector<double>>> lineTask;
    std::map<wstring,vector<double>> lines;
    Tick oddsDue=0,agendaDue=0,lineDue=0;
    int oddsGroup=0;             // 0 for all.
    wstring market;Tick marketUntil=0; // The question under the pointer.
    Tick gateDue=0,craftDue=0,quoteDue=0;
    wstring signature;
    vector<Hit> hits;
    vector<wstring> addresses; // For the hits that open a page of their own.
    void oddsPane(const RECT& r,const Config& c);
    void oddsCard(const RECT& r,const WireOdds& o,int at,int count,const Config& c);
    void mergeOdds(vector<WireOdds> next);
    void chart(const RECT& r,const vector<double>& line,COLORREF color)const;
    void calendarPane(const RECT& r,const Config& c);
    void noticePane(const RECT& r,const Config& c);
    std::array<RECT,PaneCount> panes{};
    std::array<int,PaneCount> scrolls{},depth{};
    int hovered=-1,filter=-1,region=-1;
    wstring reading;     // The link of the story in the reader.
    ULONGLONG readUntil=0;
    POINT cursor{-1,-1};
    HDC page=nullptr;HBITMAP bitmap=nullptr;HGDIOBJ old=nullptr;
    int width=0,height=0,scale=0;
    HFONT mono=nullptr,strong=nullptr,prose=nullptr,small=nullptr,title=nullptr,body=nullptr,huge=nullptr;
    int px(int v)const{return MulDiv(v,scale,96);}
    void reconcile(const Config& c);
    void merge(int source,vector<WireStory> stories);
    void digest();
    void fonts(int dpi);
    void release();
    int find(const wstring& link)const;
    void text(HFONT font,const wstring& s,int x,int y,int w,int h,COLORREF color,UINT align=DT_LEFT)const;
    void fill(const RECT& r,COLORREF color)const;
    RECT frame(Pane id,const RECT& r,const wstring& name,const wstring& note,COLORREF accent);
    void stories(Pane id,const RECT& r,const vector<int>& list,bool tags,const Config& c);
    void reader(const RECT& r,const Config& c);
    void riskPane(const RECT& r);
    void militaryPane(const RECT& r);
    void gatePane(const RECT& r,const Config& c);
    void header(const RECT& r,const Config& c);
    void footer();
    void spark(const RECT& r,const vector<double>& line,COLORREF color,bool bars)const;
    void buildTape(HDC like);
    void buildCrawl(Strip& strip,HDC like,const Config& c);
    vector<int> choose(int topic)const;
};
}
