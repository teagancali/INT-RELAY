// Custom build: Polymarket in a small window of its own, to leave on the
// desktop. Drag it anywhere, pull its corner to any size, and point across the
// chart to read any moment of the week.
#pragma once
#include "hud.hpp"
#include "wire.hpp"
#include <functional>
#include <future>

namespace hud {
struct OddsWidget {
    HWND window=nullptr;
    Config* config=nullptr;
    std::function<void()> save,openApp,closed;
    ~OddsWidget(){close();}
    void open(Config& settings);
    void close();
    // For tests and screenshots: draws the card at this size.
    void render(int width,int height,unsigned long long now);
    vector<WireOdds> odds;
    size_t showing=0;
    bool paused=false,inside=false;
    POINT pointer{-1,-1};
    uint32_t* pixels=nullptr;
private:
    // Everything that holds still, kept between frames.
    vector<uint32_t> still;
    wstring stillOf;
    float tipX=-1,tipY=0;
    bool tipUp=true;
    enum class Grab {None,Move,Size,Chart};
    Grab grab=Grab::None;
    POINT from{};
    RECT start{};
    HDC dc=nullptr;
    HBITMAP bitmap=nullptr;
    int width=0,height=0;
    float scale=1;
    unsigned long long turnedAt=0,fetchDue=0;
    std::future<vector<WireOdds>> fetching;
    Tick updated=0;
    RECT closeBox{},previousBox{},nextBox{},pauseBox{},chartBox{},gripBox{};
    void surface(int w,int h);
    void present();
    void tick();
    void turn(int by);
    void menu();
    void down(POINT p);
    void move(POINT p);
    void up();
    static LRESULT CALLBACK procedure(HWND,UINT,WPARAM,LPARAM);
};
}
