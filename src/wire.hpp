#pragma once
#include "hud.hpp"
#include "watch.hpp"
#include "breaking.hpp"
#include "alert-card.hpp"
#include "layers.hpp"
#include <array>
#include <cmath>
#include <functional>
#include <future>
#include <map>
#include <optional>
#include <set>

// Custom build: the News page. Dozens of public news feeds side by side,
// with a few panels worked out from them, military aircraft and shipping.
namespace hud {
// A translated story keeps the headline as published, and names its language.
struct WireStory {Tick utc=0;wstring title,brief,link;wstring original{},language{};};
// One line for each numbered headline in the model's reply, empty where missing.
vector<wstring> readTranslations(const std::string& reply,size_t count);
struct WireClock {wstring city,time;};
vector<WireClock> homeClocks(const Config& c,std::optional<int> offset,Tick utc);
// The home clocks and then UTC, as many as fit in `room`. A home city whose
// name is too long is called HOME, and UTC only shows once the home clocks do.
vector<WireClock> fittingClocks(const vector<WireClock>& homes,const wstring& utcTime,int room,
                                const std::function<int(const WireClock&)>& width,int gap);
struct WireReply {bool answered=false;vector<WireStory> stories;}; // A quiet feed still answers.
struct WireGate {wstring name;Tick day=0;double total=0,tankers=0,mean=0;vector<double> days;};
struct WireCraft {
    wstring call,type;double lat=0,lon=0;int feet=0,knots=0;bool backup=false;
    double heading=-1;Glyph glyph=Glyph::Generic;
};
// One trending Google search, with the news story Google shows beside it.
struct WireSearch {wstring term,traffic,headline,source,link;};
vector<WireSearch> readTrends(const std::string& xml);
vector<WireSearch> fetchTrends(wstring country);
// The country Google's trends are asked for, taken from the home base.
wstring trendCountry(const Config& c);
// The Google Trends code for a typed country or US state, or empty.
wstring trendCode(const wstring& typed);
struct WireQuote {wstring symbol;double price=0,change=0;vector<double> line;};
struct WireChoice {wstring name,token;double chance=0,move=0,week=0,volume=0,order=0;};
// A week of prices for one answer, and when each was struck.
struct OddsLine {vector<double> price;vector<Tick> when;};
struct WireOdds {
    enum Group {War=1,Politics=2,Economy=4,Tech=8,Crypto=16,Science=32,Culture=64};
    static constexpr int groupCount=7;
    wstring question,link;
    vector<WireChoice> choices; // By date for "by…?" questions, or the likeliest first.
    size_t lead=0;              // The one shown when there is room for one.
    double volume=0;            // Dollars in the last day.
    Tick closes=0;
    int groups=0;
    // Filled in by the page.
    OddsLine line;Tick changed=0;int direction=0;
    const WireChoice& best()const{return choices[lead];}
};
struct WireEvent {Tick utc=0;wstring place,name,forecast,before;bool high=false;};
// A tag names notices that are neither travel warnings nor exploited software.
struct WireNotice {Tick utc=0;bool cyber=false;int level=0;wstring name,link,tag{};};
struct WireAgenda {vector<WireEvent> events;vector<WireNotice> notices;};
vector<WireOdds> readOdds(const std::string& text,int group);
vector<WireOdds> fetchOdds(std::string (*get)(const wchar_t*,const wstring&)=nullptr);
// The order the big card takes them in: the busiest of each subject in turn.
vector<int> oddsTurns(const vector<WireOdds>& odds,const vector<int>& list,int each);
// The busiest few of each subject with their weeks, for the panel and widget.
vector<WireOdds> fetchOddsBoard(std::string (*get)(const wchar_t*,const wstring&),int each);
// A week of prices for each token.
OddsLine readOddsLine(const std::string& text);
std::map<wstring,OddsLine> fetchOddsLines(vector<wstring> tokens);
WireAgenda fetchAgenda();
// Readers for the other official sources, kept apart from the downloads.
// "Trellix" and "Trellix HX Console" read as one name.
wstring productName(const wstring& vendor,const wstring& product);
vector<WireNotice> readAirports(const std::string& xml,Tick utc);
vector<WireNotice> readStorms(const std::string& json,Tick utc);
vector<WireNotice> readOutbreaks(const std::string& json,Tick utc);
// Empty unless a country's routes fell by a tenth or more against its own week.
vector<WireNotice> readSanctions(const std::string& json);
vector<WireNotice> readCensorship(const std::string& json,const wstring& country,const wstring& code,Tick utc);
vector<WireNotice> readRoutes(const std::string& json,const wstring& country,const wstring& code,Tick utc);
wstring tidyReply(const std::string& reply,int reports);
WireReply fetchWire(const wstring& url,bool home,bool foreign=false);
vector<WireGate> fetchGates();
vector<WireCraft> fetchMilitary();
// A post from a public X list. Nothing here has been checked by anyone.
struct WirePost {Tick utc=0;wstring account,text,link;
    wstring media;      // Its photo, or a video's first frame.
    bool video=false;
};
// The list's number, from its address or the number itself. Empty otherwise.
wstring xListId(const wstring& typed);
vector<WirePost> readXList(const std::string& html);
vector<WirePost> fetchXList(wstring id);
struct SourceReply {bool answered=false;vector<WirePost> posts;}; // A quiet feed still answers.
SourceReply fetchSource(wstring address); // A list's number or a feed's address.
// X answers 30 list reads in 15 minutes. One every 35 seconds stays under that.
constexpr Tick xSpacing=35;
// The source to read now, or empty when none is due. lastExtra says the last X
// read was not the built-in list.
wstring pickSource(const vector<wstring>& wanted,const std::map<wstring,Tick>& due,Tick xDue,bool lastExtra,Tick utc);
// What was last read from each source, kept on disk for the next start.
struct SourcePosts {Tick read=0;vector<WirePost> posts;};
using SavedPosts=std::map<wstring,SourcePosts>;
void savePosts(const wstring& path,const SavedPosts& all);
SavedPosts loadPosts(const wstring& path); // Nothing older than a week.
// Automated reports from monitor-the-situation.com's public feed. Unchecked too.
vector<WirePost> fetchLiveReports();
vector<WireQuote> fetchQuotes();

// The column of a world picture that a globe facing this longitude starts
// from. Until it changes, a turning globe would draw the same pixels again.
inline int globeColumnAt(double longitude,int columns){
    const int at=int(std::floor(longitude/360*columns+.5))%columns;
    return at<0?at+columns:at;
}
struct Wire {
    enum Topic {World,Nation,Local,Conflict,Markets,Cyber,TopicCount};
    enum Pane {Everything,Reader,Top,WorldPane,NationPane,LocalPane,ConflictPane,MarketPane,CyberPane,Risk,Military,Gates,Odds,Calendar,Notices,Now,Searches,History,Posts,PaneCount};
    static const wchar_t* topicName(int topic);
    static COLORREF topicColor(int topic);
    struct Source {
        wstring name,url;
        bool home=false; // A town's own papers: any language, and a week of them.
        int topic=World;
        Tick every=300;
        bool on=true;
        wstring language{}; // Set for outlets that publish in another language.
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
        unsigned long long came=0; // When it arrived, for the headline that decodes into place.
        vector<uint32_t> words;
    };
    struct RiskRow {int score=0,day=0,recent=0,outlets=0,conflict=0;std::array<int,24> hours{};};
    vector<Source> sources;
    unsigned long long lastCame=0;
    // The OSINT desk.
    struct Picture {std::shared_ptr<const SkyPicture> picture;std::future<SkyPicture> task;bool tried=false;unsigned long long used=0;};
    std::map<wstring,Picture> pictures; // By address on the picture server.
    unsigned long long pictureClock=0;
    std::shared_ptr<const SkyPicture> picture(const wstring& media,const wchar_t* size);
    bool pictureStep();
    bool pictureGone(const wstring& media,const wchar_t* size) const;
    void drawPicture(const SkyPicture& p,const RECT& r,bool whole);
    vector<WirePost> allPosts() const;
    void osintView(const RECT& r,const Config& c);
    bool briefStep(const Config& c,bool visible);
    std::future<std::string> osintTask;
    vector<wstring> osintLines,osintSources; // Sources: who wrote each numbered post asked about.
    std::string osintAsked,osintDone;        // The posts asked about, and those last answered.
    wstring osintChange,osintWatch,jumpLink; // jumpLink: to open in the browser.
    Tick osintBriefAt=0,osintBriefDue=0;
    WirePost viewing;             // The picture open large, if it has a link.
    bool osintPaused=false;
    wstring postsTaskFor;        // The source the reading under way is of.
    SavedPosts kept;                         // The last posts from each source.
    std::map<wstring,int> misses;            // Readings in a row without an answer.
    std::set<wstring> heard;                 // Sources read since the app opened.
    wstring postsFile;bool postsLate=false;  // Where they are saved; one is behind.
    std::map<wstring,Tick> sourceDue;        // When each is read next.
    std::set<wstring> silent;                // Those that did not answer.
    Tick xDue=0;                             // X allows few reads, so lists take turns.
    bool xExtra=false;                       // The last X read was an added list.
    int osintTab=0;
    bool onTab(const WirePost& p) const;
    RECT paceRect{};             // The moving chart of how fast posts come.
    vector<Tick> paceTimes;
    void paceChart();
    void oddsRow(const RECT& box,int index,bool roomy);
    void deskOdds(const RECT& all,const vector<WirePost>& recent,const Config& c);
    RECT dotRect{};              // The beating light on the desk's odds.
    wstring deskCard;
    vector<wstring> deskTokens;  // Charts the desk wants.
    std::set<wstring> deskAsked;
    int aiHelp(int x,int y,int w,int bottom,const wchar_t* what);
    vector<WirePost> osintHeld;  // What was showing when paused.
    bool animate=true;           // As the settings have it, at the last drawing.
    // When each new post, report or alert came in, so that it deciphers into place.
    std::map<wstring,unsigned long long> appeared;
    void arrived(const wstring& key);
    float deciphered(const wstring& key) const; // 0 to 1.
    void decrypt(HFONT font,const wstring& key,const wstring& text,int x,int y,int w,int h,COLORREF ink,bool animate);
    RECT lightRect{};            // Where the turning alert light is.
    COLORREF lightColor=0;
    void light(const RECT& r,COLORREF color);
    bool spinLight();            // Turns it without drawing the page again.
    vector<Item> items; // Newest first.
    vector<int> top;    // Leading reports of the most widely covered stories.
    vector<RiskRow> risk;
    vector<WireGate> gates;
    vector<WireSearch> searches;
    wstring searchCountry; // Picked on the box; empty follows the home base.
    wstring searchesFor;
    Tick searchDue=0;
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
    RECT featureRect{};  // And the featured odds.
    bool moving() const {return tapeStrip.width>0 || crawlStrip.width>0;}
    // A headline that has just arrived is still resolving, so draw again soon.
    static constexpr unsigned long long decodeMillis=900;
    bool decoding() const;
    bool point(POINT p);
    bool wheel(int delta,bool sideways=false);
    // One frame of the featured odds. False when there is nothing to move.
    bool pulse(const Config& c);
    bool turned() const; // The featured odds are due to change.
    bool press(POINT p,wstring& open); // True to redraw. Fills open with an address.
    bool clear();
    // Risk watch narrows every box to one place; -1 shows everything.
    static bool overPlace(int place,double lat,double lon);
    static bool namesPlace(int place,const wstring& text);
    void focusPlace(int place);
    int focusedPlace()const{return region;}
    bool hot() const {return hovered>=0;}
    // A breaking event nobody has waved away yet.
    bool alarming(const Config& c)const{return urgent(c)!=nullptr;}
    // Three pages share this surface.
    enum View {NewsView,WatchView,AnalysisView,GlobeView,BreakingView,OsintView};
    int view=NewsView;
    void show(int next){if(next!=view){closeCard();view=next;hovered=-1;viewing={};scrolls.fill(0);}}
    // Left by a click for the window to carry out.
    std::function<void(Config&)> change;
    enum Ask {Nothing,DrawArea,CloseGlobe,AddSearchPlace,AskQuestion,AskWatch,AskList,AskWords,AskSettings,AskSources};
    // The card over the page, for the helpers that answer back.
    void question(const wstring& asked);
    void watchSentence(const wstring& said,const Config& c);
    bool cardOpen()const{return card.open;}
    void closeCard();
    int ask=Nothing;             // Something only the map can do.
    vector<wstring> menu;std::function<void(int)> picked; // A list to offer.
    bool signal=false;           // The icon or a pop-up needs attention.
    std::optional<Alarm> popup;  // A breaking event for the alert card.
    // Waved away, on the card or the banner, until it gets worse.
    void dismiss(int theatre,int level){dismissed[theatre]=level;}
    bool isDismissed(int theatre,int level)const{const auto it=dismissed.find(theatre);return it!=dismissed.end() && it->second>=level;}
    void showSituation(int theatre){show(BreakingView);opened=theatre;scrolls.fill(0);}
    bool jumpWanted=false;WatchSpot jump;
private:
    enum HitKind {Story,Filter,Region,Address,Market,MarketGroup,Act};
    std::vector<std::function<void()>> actions; // For the Act hits.
    std::map<wstring,wstring> summaries,explains; // By the story's first link.
    std::future<std::string> aiTask;
    wstring aiKey,explainWanted,explained;
    bool aiExplaining=false,aiOn=false,aiHere=false;
    // "Right now": the model's word on the last quarter of an hour.
    wstring brief;Tick briefAt=0,briefRetry=0;bool briefing=false;
    int briefPlace=-1; // The place the briefing on its way was asked about.
    int briefHeadlines=0,briefNotices=0;
    std::string briefText();
    void nowPane(const RECT& r);
    // What has just arrived, newest first, for the small box that shows it.
    struct Arrival {Tick utc=0;wstring source,detail;};
    vector<Arrival> arrivals;
    void note(const wstring& source,const wstring& detail);
    void historyPane(const RECT& r,const Config& c);
    // Plain explanations that show while their spot is pointed at.
    struct Tip {RECT box;vector<wstring> lines;};
    vector<Tip> tips;
    int tipAt(POINT p)const;
    void tipBox();
    int aiReports=0;
    vector<int> reports(int index)const;
    wstring storyKey(int index)const;
    std::string storyText(int index)const;
    bool think(const Config& c,bool visible);
    int paragraph(HFONT font,const wstring& s,int x,int y,int w,int bottom,COLORREF color);
    struct Card {
        bool open=false,why=false,waiting=false,watching=false;
        wstring title,said,acceptName;
        vector<wstring> lines;
        vector<WatchSpot> spots;
        std::function<void()> accept;
    } card;
    std::future<std::string> cardTask;
    RECT cardBox{},askBox{};
    Tick awaySince=Tick(-1),seenDue=0;
    bool awayShown=false;
    void openCard(const wstring& heading);
    void wordCard(const char* rules,std::string prompt,int words);
    void offerWatch(const WatchRule& rule,bool byAi);
    void why(const wstring& link);
    vector<wstring> facts(const wstring& question)const;
    bool cardStep();
    bool away(const Config& c);
    void drawCard();
    int button(int x,int y,const wstring& name,bool on,COLORREF accent,std::function<void()> act);
    void analysisView(const RECT& r,const Config& c);
    struct GlobePixel {float lat=0,lon=0,shade=0;int column=0,row=0,light=0;};
    int globeWide=0,globeHigh=0;
    int globeColumn=-1; // As last drawn.
    RECT globeArea{};
    size_t globeHits=0,globeActions=0;
    vector<GlobePixel> globe;
    int globeSide=0;
    uint32_t* bits=nullptr; // The page's own pixels.
    void globeView(const RECT& r,const Config& c);
public:
    // Turn the globe one frame without laying the rest of the page out again.
    bool spin(const Config& c); // False when nothing moved.
    // Dragging the globe, or along the odds chart. grab() is false elsewhere.
    bool grab(POINT p);
    bool drag(POINT p);
    // True when the chart was only clicked, so the click still counts.
    bool letGo(){const bool tap=scrubbing && !dragged;held=scrubbing=false;turnedAt=0;return tap;}
    bool holding()const{return held;}
    bool onChart(POINT p)const{return view==NewsView && !card.open && cardLink.empty() && pointAt(p)>=0;}
    bool reading_chart()const{return scrubbing;}
    RECT chartArea()const{return plot;}
    int pointed()const{return pointAt(cursor);} // Moment under the pointer, or -1.
    int moments()const{return plotPoints;}
    double longitude()const{return middle;}
    double tiltDegrees()const{return tilt;}
private:
    double middle=-40,tilt=22;   // What faces the screen.
    unsigned long long turnedAt=0; // When the spin last moved. Zero after a drag.
    bool held=false,scrubbing=false,dragged=false;POINT grabbed{};
    double globeTiltBuilt=-100;
public:
private:
    // Breaking events, and the X list shown beside them.
    vector<breaking::Incident> incidents;
    breaking::Memory alarm;
    Tick breakingDue=0;
    std::map<int,int> dismissed; // Theatre to the level that was waved away.
    int opened=-1;               // The theatre the breaking page shows.
    vector<WirePost> posts,feed; // From the X list, and from the live reports feed.
    std::future<SourceReply> postsTask;
    std::future<vector<WirePost>> liveTask;
    Tick liveDue=0,liveAt=0;
    wstring postsFor;Tick postsAt=0,postsDue=0;bool postsFailed=false;
    bool breakingStep(const Config& c,bool visible);
    const breaking::Incident* urgent(const Config& c)const; // For the banner.
    void breakingBanner(const breaking::Incident& i,const RECT& r);
    void breakingView(const RECT& r,const Config& c);
    // Flat blocks and thin frames, in the terminal style of the alert card.
    int blockText(const wstring& s,int x,int y,int cell,COLORREF color); // Returns the right edge.
    static int blockWidth(const wstring& s,int cell);
    void frame(const RECT& r,COLORREF color);
    void meter(const RECT& r,int value,int most,COLORREF color);
    void columns(const RECT& r,const vector<int>& values,COLORREF color);
    void postsPane(const RECT& r,const Config& c);
    watch::Snapshot snapshot;
    std::map<wstring,watch::State> watchStates;
    Tick watchDue=0,watchCounted=0,agendaAt=0;
    bool watchStep(const Config& c,bool visible);
    static wstring ruleKey(const WatchRule& rule);
    void choose(vector<wstring> names,std::function<void(int)> pick);
    void watchView(const RECT& r,const Config& c);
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
    int crawlClock=0; // How the times on the ticker were written.
    std::set<wstring> known;
    // Headlines waiting for the local model, and those it has worded in English.
    struct Waiting {wstring url;WireStory story;int tries=0;};
    vector<Waiting> waiting,translating;
    std::map<wstring,wstring> translated; // By link.
    std::future<std::string> translateTask;
    Tick translateDue=0;
    bool translateStep(const Config& c,bool visible);
    bool settled=false;ULONGLONG began=0;
    std::future<vector<WireGate>> gateTask;
    std::future<vector<WireSearch>> searchTask;
    std::future<vector<WireCraft>> craftTask;
    std::future<vector<WireQuote>> quoteTask;
    std::future<vector<WireOdds>> oddsTask;
    std::future<WireAgenda> agendaTask;
    std::future<std::map<wstring,OddsLine>> lineTask;
    std::map<wstring,OddsLine> lines;
    Tick oddsAt=0;               // When the odds on screen arrived.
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
    void chart(const RECT& r,const OddsLine& line,COLORREF color,double grow=1,double beat=0);
    void dashes(const RECT& r,const vector<std::pair<float,float>>& at,const vector<COLORREF>& shades);
    // Where the featured line was last drawn, to read it under the pointer.
    RECT plot{};int plotPoints=0;
    int pointAt(POINT p)const; // Which of its points, or -1.
    // The featured question, redrawn on its own many times a second.
    wstring featureLink;int featureAt=0,featureCount=0;
    Tick featureSlot=0;          // The turn now on screen.
    unsigned long long featureSince=0;
    void calendarPane(const RECT& r,const Config& c);
    void noticePane(const RECT& r,const Config& c);
    std::array<RECT,PaneCount> panes{};
    std::array<int,PaneCount> scrolls{},depth{};
    // Sideways: how far each box has slid, and how much its longest line overflows.
    std::array<int,PaneCount> slides{};
    mutable std::array<int,PaneCount> reach{};
    int drawing=-1,rolled=0,rolledSide=0;
    // The headline under the pointer, shown in full just below it.
    wstring cardLink;POINT cardAt{};
    void storyCard(const Config& c);
    int hovered=-1,filter=-1,region=-1;
    wstring reading;     // The link of the story in the reader.
    ULONGLONG readUntil=0;
    POINT cursor{-1,-1};
    // Text the local model wrote, so pointing at it can say so.
    struct AiSpot {RECT box;bool translated;};
    vector<AiSpot> aiSpots;
    int aiSpotAt(POINT p)const;
    void aiStarAt(int x,int y,int size)const;
    void aiTag();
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
    void riskPane(const RECT& r);
    void militaryPane(const RECT& r);
    void gatePane(const RECT& r,const Config& c);
    void searchPane(const RECT& all,const Config& c);
    void header(const RECT& r,const Config& c);
    void footer();
    bool onPlace(const wstring& text)const;
    wstring nothing(const wchar_t* what)const; // "NO … ON <PLACE>".
    void spark(const RECT& r,const vector<double>& line,COLORREF color,bool bars)const;
    void buildTape(HDC like);
    void buildCrawl(Strip& strip,HDC like,const Config& c);
    vector<int> choose(int topic)const;
};
}
