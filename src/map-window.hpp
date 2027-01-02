#pragma once
#include "screensaver.hpp"
#include "map-search.hpp"
#include "map-details.hpp"
#include "alert-card.hpp"
#include <optional>
#include <functional>
#include <future>
#include <memory>
#include <utility>

namespace hud {
struct Country;
constexpr UINT mapEvent=WM_APP+31;
enum MapAction { RefreshMap, CloseMap, MapSettings, MapWidget, MapSaver, MapQuit, ChangeReading, ChangeMode, RedrawMap, ChangeDensity, ChangeAge, SaveWindow, ToggleGroup, TogglePriority, ToggleSounds, ToggleAll, ToggleAlerts, ToggleTopography, ToggleWaterways, ResetPanels, UndoPanels, EditConfig, RetryFeed, MapAbout, MapTour, MapAiSettings, MapOddsWidget, MapSourceSettings,
    // Handled inside the window.
    LocalActions=60, SaveLayout=LocalActions, UpdateLayout, RenameLayout, DeleteLayout, SaveView, FindCity, UpdatePlace, RenamePlace, DeletePlace,
    ToggleLock, ToggleBlack, ToggleTidy, StartReplay, ToggleNight, ToggleNightAuto, ToggleNightRed, ToggleFull, ToggleLog, ToggleInfo, ToggleClocks, ToggleWorldStrip, CompactAll, ExpandAll, TidyPanels, PanelCompact, PanelReset, PanelOff, ToggleMeasure, WatchSignal, ToggleDraw, ToggleNote, ClearDrawings, ToggleSatellite, ShowGlobe, ToggleCircle, AddCountry, RemoveCountry };

// The tray owns the configuration and feeds. This window owns only its
// navigation, transient focus and the renderer for the current view.
struct PanelBoard;
struct Wire;
struct MapWindowProbe;
struct MapWindow {
    friend struct MapWindowProbe; // For the tests.
    // The News page counts as readings, with the panel board put aside.
    std::shared_ptr<PanelBoard> board,parked;
    std::shared_ptr<Wire> wire;
    bool news=false;
    MapDetails details;
    HWND window=nullptr;
    WidgetMap map;
    wstring flightLedger;
    bool readings=false,alertFilter=false;
    static Grid fitReadings(int w,int h,int dpi,int density,const Config& source);
    Grid readingGrid() const;
    Metric focus=Count;
    ManualMap manual;
    static bool supports(Metric id);
    bool has(Metric id) const; // On in the list this page shows.
    bool anyOn() const;
    void toggleGroup(Config& config,Mode group);
    Config selection(const Config& prefs) const;
    bool open(HWND host,const Config& prefs,const RECT& work);
    bool rememberSize(Config& config) const;
    void close();
    void rememberReports(const Model& model,const Config& config,Tick utc);
    void submit(const Model& model,const Config& active);
    void refresh();
    using Deadlines=std::array<Tick,ReadingEnd>;
    void indicate(ReadingSet fetching,ReadingSet waiting,Deadlines times);
    static wstring sources(Metric id);
    static wstring estimate(const Config& c,Tick deadline,Tick utc);
private:
    struct Finder {
        HWND edit=nullptr,list=nullptr;
        RECT box{};
        bool active=false,needReports=false,wantOnline=false,failed=false;
        int index=0,first=0,visible=0,hover=-1,down=-1;
        unsigned serial=0,request=0,pendingShip=0;
        Tick typed=0,nextAir=0,nextSea=0;
        wstring query;
        search::Results live,rows,shipCache;
        Tick shipCacheUntil=0;
        Place shipOrigin;
        bool movingOnly=false;
        std::shared_ptr<search::Atlas> atlas;
        std::future<std::shared_ptr<search::Atlas>> building;
        std::future<search::Reply> online,cityWork;
        // Independent workers let a ship lookup and a city lookup finish
        // in either order. Only the current text can populate the list.
        wstring cityText,sentCity,cachedCity;
        Language sentLanguage=Language::English,cachedLanguage=Language::English;
        search::Results cities;
        Tick nextCity=0;
        bool wantCity=false,pendingEnter=false;
        bool busy()const{
            return wantCity || wantOnline || building.valid() || needReports ||
                   (online.valid() && request==serial);
        }
        Metric provider=Count;
        bool parks=false;
        Place origin;
        Language language=Language::English;
    } finder;
    search::History history;
    static LRESULT CALLBACK searchControl(HWND,UINT,WPARAM,LPARAM,UINT_PTR,DWORD_PTR);
    void startSearch();
    void clearFound();
    bool closePopup(POINT p); // True if the point was on a popup's X.
    void showFound();
    void stopSearch();
    void typeSearch();
    void checkSearch();
    void searchLayout();
    void showMatches();
    void chooseMatch(int index);
    void paintMatches(HDC dc,RECT r);
    void searchKey(UINT code);
    static constexpr UINT_PTR PanelTimer=9;
    static constexpr UINT_PTR AccentTimer=12;
    static constexpr UINT_PTR ClockTimer=17;
    static constexpr UINT_PTR AiTimer=18;
    static constexpr unsigned aiFlipTime=600;
    unsigned long long aiFlippedAt=0; // When the AI switch was last thrown.
    void tickAi();
    static constexpr UINT_PTR BrandTimer=19;
    // "What is this?" on a craft's report.
    static constexpr UINT_PTR ExplainTimer=20;
    std::future<std::string> explainTask;
    void explain(const wstring& asked);
    void tickExplain();
    unsigned long long brandShownAt=0; // The name rises into place once.
    RECT brandBox{};
    void tickBrand();
    void animatePanels();
    // Night mode paints into this buffer, warms it, then shows it.
    bool night=false,nightRed=false;
    HDC nightDc=nullptr;
    HBITMAP nightBitmap=nullptr;
    HGDIOBJ nightOld=nullptr;
    uint32_t* nightPixels=nullptr;
    int nightWidth=0,nightHeight=0;
    HRGN updated=nullptr; // The exact spots Windows asked for.
    bool nightBuffer(HDC like);
    bool mapFrame=false; // The next paint only shows a new frame of the map.
    vector<uint32_t> nightRow;
    bool paintNightMap(HDC dc,const RECT& damage);
    void releaseNight();
    void checkNight();
    COLORREF shade(COLORREF c)const;
    // Nothing but the page, over the whole screen.
    bool full=false;
    WINDOWPLACEMENT beforeFull{};
    void toggleFull();
    void showPanels();
    void drawBrand(HDC dc);
    void undoPanels();
    // Custom build: chips in the title bar. Layouts on the Readings page,
    // saved places on the Map page, with a plus for adding another.
    enum Naming {NotNaming,NewLayout,LayoutName,NewView,NewCity,PlaceName,NewArea,NewNote,NewCountry,NewTrend,NewQuestion,NewWatch,NewList,NewWords};
    struct Chip {int id;RECT box;wstring title;const wchar_t* glyph=nullptr;bool active=false,changed=false;};
    vector<Chip> chips;
    HWND nameBox=nullptr;
    Naming naming=NotNaming;
    int menuChip=-1;
    wstring notice; // Why a city was not added.
    std::future<Report> cityLookup;
    std::function<void(Config&)> pendingEdit;
    void edit(std::function<void(Config&)> change,bool refresh=false);
    void layoutChips();
    void useStep(const std::vector<int>& on,int density);
    void openLayout(size_t index);
public:
    void editSaver();
private:
    void openPlace(size_t index);
    void flyCountry(const Country& country);
    void pickCountry(const wstring& name,bool remove=false);
    static LRESULT CALLBACK nameControl(HWND,UINT,WPARAM,LPARAM,UINT_PTR,DWORD_PTR);
    void beginNaming(Naming what,const wstring& text,const wchar_t* hint);
    void endNaming(bool accept);
    void checkCity();
    void chipCommand(int command);
    void drawChips(HDC dc);
    // Replay of the last hour. The bar sits over the bottom of the map.
    double replayClock=0;
    ULONGLONG replayTick=0;
    bool replayRunning=false,scrubbing=false;
    void startReplay(bool on);
    void playReplay(bool on);
    void tickReplay();
    void scrubReplay(int x);
    void replayFrame();
    RECT replayBar() const;
    RECT satelliteBar() const;
    void drawSatellite(HDC dc);
    void drawReplay(HDC dc);
public:
    void applyEdit(Config& config){if(pendingEdit)std::exchange(pendingEdit,nullptr)(config);}
private:
    const ReadingLink* readingAt(POINT p) const;
    wstring linkTarget(int id,POINT p) const;
    struct Row { Mode group; Metric id; int y; int overlay=0; };
    vector<Row> rows;
    std::bitset<ModeCount> expanded;
    ReadingSet fetching,waiting;
    Deadlines deadlines{};
    bool clockHover=false;
    using FactKey=std::pair<Metric,wstring>;
    struct CachedFacts { RegistryFacts facts; Tick until; };
    std::map<FactKey,CachedFacts> facts;
    std::future<RegistryFacts> lookup;
    FactKey looking{};
    Tick lookupAt=0;
    ReadingSet factBusy,baseBusy;
    void updateFacts(ReadingSet& pending,ReadingSet& queued,Deadlines& times);
    bool inInspector(POINT p,const RECT& bounds)const;
    struct Pan {
        int w=0,h=0;
        vector<uint32_t> center,frame,outer;
        int outerW=0,outerH=0;
        double scale=1,milesPerPixel=0;
        // Zooming stretches the last sharp picture at once. The map worker's
        // redrawn frames replace it as they arrive.
        double shown=0,goal=0; // Miles from the center to the top edge: now, and where it is going.
        ULONGLONG tick=0;
        bool zooming=false;
        double drawn()const{return milesPerPixel*h/2;} // The scale of the picture itself.
        bool step(bool animate); // One frame closer. False once it has arrived.
        RasterView streets,contours,shore;
        int corner=8;
        vector<std::pair<int,uint32_t>> legend;
        Place origin,destination;
        // A wheel or pinch zoom holds one place still under the pointer: it,
        // and where it sits, per mile of radius. `aim` is where it will rest.
        Place anchor,aim;
        double anchorEast=0,anchorNorth=0;
        bool anchored=false;
        bool dirty=true,black=false;
        void project();
        void begin(const SaverImage& image);
        void present(HDC dc,const RECT& plot);
    } pan;
    // Local, National and World, and the glide between two of them.
    struct Camera {
        Place center;
        double miles=0;
        std::pair<double,double> place(const Place& p) const; // Miles east and north of the center.
    };
    struct Shot {
        Camera camera;
        int w=0,h=0;
        vector<uint32_t> pixels,half,quarter;
        vector<std::pair<int,uint32_t>> legend;
        void capture(const SaverImage& image);
        void shrink();
    };
    struct Glide {
        Shot from,to;
        Camera goal;
        bool active=false,running=false,black=false;
        int corner=8;
        ULONGLONG asked=0,started=0;
        vector<uint32_t> frame;
        bool worthwhile() const;
        bool arrived(const MapPicks& picks) const;
        double progress() const;
        void compose();
        void present(HDC dc,const RECT& plot);
    } glide;
    static constexpr UINT_PTR GlideTimer=13,WireTimer=14,StripTimer=15,ZoomTimer=16;
    bool redrawSoon=false;
    void zoomMap();
    // Zoom by wheel steps about the point on screen.
    void zoomAt(POINT pt,double steps);
    void tickZoom();
    bool wirePressed=false;
    void spotlight(Metric id); // Again, or Count, for everything.
    void showNews(bool on);
    void drawWire();
    // Draw on the next frame, so that a burst of pointer moves costs one draw.
    void drawSoon();
    bool wireDirty=false;
    // A small button that opens into the map tools under the pointer, and
    // that can be dragged anywhere on the map.
    void drawAiChip(HDC dc,const Chip& chip,bool hot);
    void drawAiTip(HDC dc);
    RECT toolButton()const;
    RECT toolBox()const;
    int toolRows()const;
    void openTools(bool open);
    void dragTools(POINT p);
    void drawTools(HDC dc);
    bool toolsClicked=false; // Kept open by a click, so the next click closes it.
    bool toolsOpen=false,toolDrag=false,toolMoved=false;
    POINT toolGrab{},toolStart{};
    int toolX=-1,toolY=-1;
    void tickWire();
public:
    // With the window closed to the tray: keep reading, so that alerts still
    // come. True when the icon or a pop-up needs attention.
    bool watchAway(Config& c);
    std::optional<Alarm> takeAlarm();
    void showSituation(int theatre);
    void dismissAlarm(int theatre,int level); // The card's Dismiss takes the banner with it.
    bool alarmDismissed(int theatre,int level)const; // And the banner's takes the card.
private:
    bool wasAlarming=false;
    void tickStrips();
    void pages(HDC dc);
    void pageTip(HDC dc); // What the tab under the pointer is for.
    bool analysisShown() const;
    void wireMenu();
    void startDrawing(bool area);
    bool placeAt(POINT p,Place& out);
    void finishArea();
    DrawnArea pendingArea;
    bool hadAnalysis=false;
    void wireRail(HDC dc);
    int wireRow(POINT p) const;
    static void cleanPlot(const SaverImage& image,vector<uint32_t>& center,vector<std::pair<int,uint32_t>>& legend);
    bool worldView() const {return manual.miles>WorldMap::widest;}
    double plotAspect() const;
    bool showing(int view) const;
    void openView(int view);
    void fly(Place target,double miles,Place town={});
    void glideFrame();
    void tickGlide();
    POINT pointer{-1,-1},dragStart{},dragDelta{};
    Place home,location,newsTown;
    RECT slider{},ageSlider{},homeButton{};
    int minutes=defaultReportMinutes;
    bool mapPressed=false,panning=false,sliding=false;
    int density=defaultDensity,panelDensity=defaultDensity;
    int& shownDensity(){return readings?panelDensity:density;}
    void moveSlider(int x);
    void panTo(POINT pt);
    void recenter();
    RECT plotRect() const;
    bool insidePlot(POINT point) const;
    const MapPicks::Mark* pick(POINT point) const;
    void highlight(HDC dc) const;
    void select(POINT point);
    HWND host=nullptr;
    const Config* prefs=nullptr;
    HFONT normal=nullptr,bold=nullptr,icons=nullptr;
    int dpi=96,width=0,height=0,side=0,top=0,first=0,last=0,listed=0; // The page buttons end at `listed`, where the menu starts.
    wstring pressedLink;
    int offset=0,limit=0,hover=-1,pressed=-1,cursor=-1,wheel=0;
    int rightPressed=-1;
    struct Entry { int command; wstring title,shortcut; bool checked; };
    vector<Entry> items;
    int openMenu=0,choice=-1;
    RECT dropdown{};
    bool collapsed=false,glass=false,dragging=false;
    int grab=0;
    RECT area{},thumb{},file{},mode{},view{};
    int px(int x) const {return MulDiv(x,dpi,96);}
    const wchar_t* tr(const wchar_t* key) const {return prefs->tr(key);}
    void fonts();
    void layout();
    void scroll(int y);
    void scrollReport(int y);
    void dragReport(int y);
    RECT footerButton(int id) const;
    int hit(POINT pt) const;
    void act(int id);
    void popup(int id);
    void dismiss();
    void choose(int index);
    void drawMenu(HDC dc);
    int divider() const;
    void paint(HDC dc,RECT damage);
    void paintDay(HDC dc,RECT damage);
    void paintContent(HDC dc,RECT damage);
    void chrome(HDC dc);
    void footer(HDC dc);
    void layerBar(HDC dc);
    RECT allButton() const;
    void toggleAll();
    struct {vector<int> on;bool topography=false,waterways=false;} cleared; // To put back what "All off" cleared.
    // Dragging the edge of the menu or of the box over the map.
    int railWidth=Config::defaultRail,infoWidth=Config::defaultInfo,infoHeight=0,sizing=0;
    int logWidth=Config::defaultLog,logRows=0;
    int raised=0; // Where the slider's name starts in the title bar. Zero when it has its own row.
    POINT sizeGrab{};
    RECT infoRect() const,logRect() const;
    // Thin strips over the Dashboard: date, uptime and local time, then the world.
    int stripRows() const;
    int stripsShown=0,panelKey=-1;
    POINT menuAt{};
    RECT stripBox{};
    void drawStrips(HDC dc);
    void tickClock();
    int titleLeft() const,titleRight() const; // Room for the window's own buttons.
    bool wasFullScreen=false;
    void resizeParts(POINT p);
    void finishSizing();
    void key(UINT key);
    LRESULT message(UINT msg,WPARAM wp,LPARAM lp);
    static LRESULT CALLBACK procedure(HWND,UINT,WPARAM,LPARAM);
};
}
