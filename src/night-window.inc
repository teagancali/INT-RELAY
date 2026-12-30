// Custom build: night mode and the full view. Included by map-window.cpp.
COLORREF MapWindow::shade(COLORREF c)const{return night?night::warmRef(c,nightRed):c;}
void MapWindow::checkNight(){
    if(!prefs)return;
    const bool on=night::on(*prefs,utcSeconds());
    if(on==night && prefs->nightRed==nightRed)return;
    night=on;nightRed=prefs->nightRed;
    if(!night)releaseNight();
    if(!window)return;
    COLORREF border=shade(RGB(61,58,60));
    DwmSetWindowAttribute(window,34,&border,sizeof(border));
    layoutChips();
    RedrawWindow(window,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN);
}
void MapWindow::releaseNight(){
    if(nightDc){SelectObject(nightDc,nightOld);DeleteDC(nightDc);}
    if(nightBitmap)DeleteObject(nightBitmap);
    nightDc=nullptr;nightBitmap=nullptr;nightPixels=nullptr;nightWidth=nightHeight=0;
}
bool MapWindow::nightBuffer(HDC like){
    if(nightDc && nightWidth==width && nightHeight==height)return true;
    releaseNight();
    if(width<=0 || height<=0)return false;
    BITMAPINFO info{};auto& b=info.bmiHeader;
    b.biSize=sizeof(b);b.biWidth=width;b.biHeight=-height;b.biPlanes=1;b.biBitCount=32;
    void* bits=nullptr;
    nightBitmap=CreateDIBSection(like,&info,DIB_RGB_COLORS,&bits,nullptr,0);
    if(!nightBitmap)return false;
    nightDc=CreateCompatibleDC(like);
    if(!nightDc){releaseNight();return false;}
    nightOld=SelectObject(nightDc,nightBitmap);
    nightPixels=static_cast<uint32_t*>(bits);nightWidth=width;nightHeight=height;
    return true;
}
// Between two frames of the map only a few marks move. Warm it a row at a
// time and send just the rows that differ from what is already on screen.
bool MapWindow::paintNightMap(HDC dc,const RECT& damage){
    const auto& image=map.image;
    const int w=area.right-area.left,h=area.bottom-area.top;
    if(readings || openMenu || manual.replayAt || !nightDc || nightWidth!=width || nightHeight!=height ||
       !EqualRect(&damage,&area) || !pan.center.empty() || glide.running || !image.motion.tracks.empty() ||
       image.width!=w || image.height!=h || image.pixels.size()!=size_t(w)*h ||
       area.left<0 || area.top<0 || area.right>width || area.bottom>height || pick(pointer))return false;
    GdiFlush();
    nightRow.resize(w);
    const size_t bytes=size_t(w)*4;
    int first=-1,quiet=0;
    auto send=[&](int end){
        if(first>=0)BitBlt(dc,area.left,area.top+first,w,end-first,nightDc,area.left,area.top+first,SRCCOPY);
        first=-1;
    };
    for(int y=0;y<h;++y){
        memcpy(nightRow.data(),image.pixels.data()+size_t(y)*w,bytes);
        night::warm(nightRow.data(),w,nightRed,0xff000000u);
        auto shown=nightPixels+size_t(area.top+y)*nightWidth+area.left;
        if(memcmp(shown,nightRow.data(),bytes)){
            memcpy(shown,nightRow.data(),bytes);
            if(first<0)first=y;
            quiet=0;
        }else if(first>=0 && ++quiet>=16)send(y-quiet+1);
    }
    send(h-(first>=0?quiet:0));
    return true;
}
// Paint as usual off screen, warm just the spots that changed, show them.
void MapWindow::paint(HDC dc,RECT damage){
    RECT all{0,0,width,height};
    const bool frame=mapFrame;mapFrame=false;
    if(night && frame && paintNightMap(dc,damage))return;
    if(!night || !IntersectRect(&damage,&damage,&all) || !nightBuffer(dc)){paintDay(dc,damage);return;}
    vector<RECT> spots;
    if(updated){
        vector<BYTE> data(GetRegionData(updated,0,nullptr));
        auto region=reinterpret_cast<RGNDATA*>(data.data());
        if(!data.empty() && GetRegionData(updated,DWORD(data.size()),region)){
            auto list=reinterpret_cast<RECT*>(region->Buffer);
            for(DWORD i=0;i<region->rdh.nCount;++i){RECT r;if(IntersectRect(&r,&list[i],&damage))spots.push_back(r);}
        }
        SelectClipRgn(nightDc,updated);
    }
    if(spots.empty()){spots.push_back(damage);SelectClipRgn(nightDc,nullptr);}
    paintDay(nightDc,damage);
    GdiFlush();
    SelectClipRgn(nightDc,nullptr);
    for(const auto& r:spots){
        for(int y=r.top;y<r.bottom;++y){
            auto row=nightPixels+size_t(y)*nightWidth+r.left;
            night::warm(row,size_t(r.right-r.left),nightRed,0xff000000u);
        }
        BitBlt(dc,r.left,r.top,r.right-r.left,r.bottom-r.top,nightDc,r.left,r.top,SRCCOPY);
    }
}
void MapWindow::toggleFull(){
    if(!window)return;
    dismiss();stopSearch();endNaming(false);
#ifdef __APPLE__
    // The Mac's own full screen, with nothing but the page in it.
    full=!full;
    if(full){wasFullScreen=macFullScreen(window);if(!wasFullScreen)macSetFullScreen(window,true);}
    else if(!wasFullScreen)macSetFullScreen(window,false);
#else
    if(!full){
        beforeFull.length=sizeof(beforeFull);
        MONITORINFO monitor{};monitor.cbSize=sizeof(monitor);
        if(!GetWindowPlacement(window,&beforeFull) || !GetMonitorInfoW(MonitorFromWindow(window,MONITOR_DEFAULTTONEAREST),&monitor))return;
        full=true;
        if(IsZoomed(window))ShowWindow(window,SW_RESTORE);
        const auto& r=monitor.rcMonitor;
        SetWindowPos(window,HWND_TOP,r.left,r.top,r.right-r.left,r.bottom-r.top,SWP_FRAMECHANGED);
    }else{
        full=false;
        SetWindowPlacement(window,&beforeFull);
    }
#endif
    layout();
    InvalidateRect(window,nullptr,FALSE);
    PostMessageW(host,mapEvent,RedrawMap,0);
}
