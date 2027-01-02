// Custom build: the card that slides in at the corner of the screen when
// something breaks. Its own window, so it shows with INTMON closed to the tray.
#pragma once
#include "hud.hpp"
#include <functional>

namespace hud {
struct Alarm {
    int level=2;        // 2 an alert, 3 war.
    wstring word,place; // "WAR ALERT", "Middle East".
    wstring detail;     // How many outlets, and of what.
    wstring headline;
    int theatre=-1,outlets=0;
    wstring time;       // On the clock, when it was raised.
};
struct AlertCard {
    HWND window=nullptr;
    std::function<void(int theatre)> openApp;
    std::function<void()> snooze,dismiss;
    std::function<bool()> stale; // Snoozed or dismissed somewhere else.
    ~AlertCard(){close();}
    void show(const Alarm& alarm,bool animate=true);
    void close();
    // Draws the card as it looks this many milliseconds after arriving. For
    // tests and screenshots too.
    void render(int width,int height,unsigned long long elapsed);
    Alarm alarm;
    uint32_t* pixels=nullptr;
private:
    HDC dc=nullptr;
    HBITMAP bitmap=nullptr;
    int width=0,height=0;
    float scale=1;
    bool moving=true,hovered=false;
    unsigned long long born=0,ticked=0,shown=0,leaving=0; // "shown" stops while pointed at.
    POINT place{};
    RECT openBox{},snoozeBox{},closeBox{};
    void surface(int w,int h);
    void tick();
    void click(POINT p);
    static LRESULT CALLBACK procedure(HWND,UINT,WPARAM,LPARAM);
};
}
