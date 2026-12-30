#pragma once
#include "hud.hpp"
#include "full-map.hpp"

namespace Gdiplus { class Graphics; }

namespace hud {
constexpr UINT exitSaverMsg=WM_APP+28;

// Saved Dashboard layouts, by name.
vector<wstring> layoutNames();
vector<int> layoutReadings(const wstring& name);
// Switch exactly these readings on. An empty list changes nothing.
inline void showReadings(Config& c,const vector<int>& on){
    if(on.empty())return;
    for(int i=0;i<ReadingEnd;++i){
        auto id=Metric(i);
        if(i==Count || i==EndMetric || mapOnly(id))continue;
        bool want=std::find(on.begin(),on.end(),i)!=on.end();
        if(c.readingOn(id)!=want)c.setReading(id,want);
    }
}

// Only the final pixels and their animated accents cross threads.
struct SaverImage {
#ifdef __APPLE__
    // A Dashboard frame that differs from the last one only in these places.
    bool partial=false;
    std::vector<RECT> changed;
    unsigned long long drawn=0; // Which frame these pixels hold. Zero when unknown.
#endif
    int width=0,height=0,brightness=100;
    Metric mapType=Count;
    ReadingSet displayed;
    MapPicks picks;
    vector<uint32_t> pixels,patch;
    MotionLayer motion;
    vector<RECT> previous;
    void animate(HDC dc,const RECT& display,Tick now);
    void present(HDC dc,const RECT& display,Tick now);
};

struct SaverBoard;
// Keep layout history, cached maps and GDI handles with the renderer.
struct SaverFrame : SaverImage {
    bool widget=false;
    Tick lastStripAt=0,nextStripChange=0;
    int bandSlot=0;
    size_t mapBarStart=0,stripStart=0;
    // Atlas resolution and the number of live feeds never set the display size.
    float panelWidth=0;
    int columns=0,wingColumns=0;
    bool regularPage=false;
    vector<size_t> stripSlots;
    Metric featured=Count;
    vector<Metric> sides,bankContacts,bankMeters;
    Tick lastMoveAt=0;
    unsigned sideTurn=0;
    int rowColumns()const{return featured==Count?columns:2+2*wingColumns;}
    void chooseSides(const Layout& layout,const Config& settings,Tick utc);
    Tick changeAt=0;
    std::array<unsigned,EndMetric> lastShown{};
    unsigned sequence=0;
    MapLayer featureMap;
    FullMapView survey;
    Surface atlas;
    Panel chooseFeature(const Model& model,const Config& settings,Tick utc);
    vector<uint32_t> flat,blur,soft;
    static Grid gridFor(int width,int height);
    // The Dashboard style: real panels at their own places, on black.
    std::shared_ptr<SaverBoard> board;
    bool onBoard=false;
    int dpi=96;
    static Grid boardGrid(const Config& settings);
    bool renderBoard(const Model& model,const Config& settings,Tick utc);
    bool boardMoving() const;
    void tickBoard(); // One frame of the accents and fades.
    bool render(Model& model,const Config& settings,int w,int h,Tick utc,Tick now=GetTickCount64());
};

// Draw directly in wall coordinates. The chrome stays in the same logical
// units as a normal panel, while the plot has a larger viewport.
void drawQuasarBanks(Gdiplus::Graphics& g,SaverFrame& frame,const Model& model,const Config& config,
                     const Panel& panel,float margin,float top,float height,float unit);
void drawFeature(Gdiplus::Graphics& g,Surface& atlas,MapLayer& map,const Model& model,
                 const Config& settings,const Panel& panel);

void drawOrbitals(Gdiplus::Graphics& g,Surface& surface,const Model& model,const Config& c,
                  unsigned station,float width,float height);

class SaverRenderer;
constexpr UINT widgetMapReady=WM_APP+30;
struct WidgetMap {
    WidgetMap();
    ~WidgetMap();
    std::unique_ptr<SaverRenderer> renderer;
    SaverImage image;
    bool showing=false;
    void configure(const Config& config);
    bool submit(HWND host,const Model& model,const Config& config,const Grid& grid);
    bool submitWindow(HWND target,const Model& model,const Config& config,const RECT& area,const ManualMap& manual);
    bool take();
    void reset();
};
struct ScreenSaver {
    ScreenSaver();
    ~ScreenSaver();
    HWND window=nullptr,owner=nullptr;
    RECT display{};
    POINT mouse{};
    bool wasHidden=false,leaving=false;
    Layout desktop;
    bool liveMotion=false,ticking=false,ready=false;
    SaverImage image;
    std::unique_ptr<SaverRenderer> renderer;
    COLORREF background=0;
    // Readings of the chosen layout, looked up once before opening.
    vector<int> readings;
    void choose(const Config& config);
    Config view(const Config& config) const;
    bool open(HWND host,const RECT& work,Model& model,bool hidden,const Config& settings);
    void close(Model& model);
    void update(const Model& model,const Config& settings);
    void presentNext();
    static LRESULT CALLBACK proc(HWND w,UINT msg,WPARAM wp,LPARAM lp);
};
}
