// Custom build: lettering made of small blocks, like the name at the top. Used
// by the breaking-event banner and the alert card. Plain GDI, no font needed.
#pragma once
#include "hud.hpp"
#include <algorithm>
#include <cmath>
#include <ctime>
#include <cwctype>

namespace hud::blocks {
// Five across and seven down, one row of bits at a time.
inline const unsigned char* glyph(wchar_t ch){
    static const unsigned char letters[26][7]{
        {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{14,17,16,16,16,17,14},{30,17,17,17,17,17,30},{31,16,16,30,16,16,31},
        {31,16,16,30,16,16,16},{14,17,16,23,17,17,15},{17,17,17,31,17,17,17},{14,4,4,4,4,4,14},{7,2,2,2,2,18,12},
        {17,18,20,24,20,18,17},{16,16,16,16,16,16,31},{17,27,21,21,17,17,17},{17,25,21,19,17,17,17},{14,17,17,17,17,17,14},
        {30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},{15,16,16,14,1,1,30},{31,4,4,4,4,4,4},
        {17,17,17,17,17,17,14},{17,17,17,17,17,10,4},{17,17,17,21,21,27,17},{17,17,10,4,10,17,17},{17,17,10,4,4,4,4},
        {31,1,2,4,8,16,31}};
    static const unsigned char digits[10][7]{
        {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},{30,1,1,14,1,1,30},{2,6,10,18,31,2,2},
        {31,16,30,1,1,17,14},{14,16,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},{14,17,17,15,1,1,14}};
    if(ch>=L'A' && ch<=L'Z')return letters[ch-L'A'];
    if(ch>=L'0' && ch<=L'9')return digits[ch-L'0'];
    return nullptr;
}
// The time on this computer's clock, on Windows and Mac alike.
inline std::tm localNow(){
    const std::time_t now=std::time(nullptr);
    const auto* t=std::localtime(&now);
    return t?*t:std::tm{};
}
inline void rect(HDC dc,int left,int top,int right,int bottom,COLORREF color){
    const RECT r{left,top,right,bottom};
    SetDCBrushColor(dc,color);FillRect(dc,&r,HBRUSH(GetStockObject(DC_BRUSH)));
}
inline int width(const wstring& s,int cell){
    int w=0;
    for(wchar_t ch:s)w+=cell*(ch==L' '?3:6);
    return w>cell?w-cell:0;
}
// The part of a line still to be deciphered, in letters of about the same width,
// so that nothing shifts. Other alphabets keep their own.
inline wstring scrambled(wstring s,size_t from,unsigned long long frame){
    for(size_t i=from;i<s.size();++i){
        const wchar_t c=s[i];
        if(c<=32 || c>126)continue;
        const wchar_t* pool=wcschr(L"il1.,:;'!|-()",c)?L"il1!|:;":wcschr(L"mwMW",c)?L"MW#%&":
            iswlower(c)?L"abcdeghknopqsuvxyz":iswdigit(c)?L"0123456789":L"ABCDEFGHKNPRSTUVXYZ";
        unsigned v=unsigned(i)*2654435761u^unsigned(frame)*2246822519u;v^=v>>15;v*=0x2c1b3c6du;v^=v>>13;
        s[i]=pool[v%wcslen(pool)];
    }
    return s;
}
// A small alert light: a lit centre and a beam turning round it, once a second.
inline void beacon(HDC dc,int cx,int cy,int cell,COLORREF color,unsigned long long ms){
    const float turn=float(ms%1000)/1000*6.2831853f;
    for(int row=-3;row<=3;++row)for(int column=-3;column<=3;++column){
        const float far_=std::sqrt(float(row*row+column*column));
        if(far_>3.4f)continue;
        // How close this block is to either end of the beam.
        float off=std::fmod(std::atan2(float(row),float(column))-turn+12.5663706f,3.1415927f);
        off=off<1.5707963f?off:3.1415927f-off;
        const bool lit=far_<1.2f || off*far_<.85f;
        const int x=cx+column*cell-cell/2,y=cy+row*cell-cell/2;
        rect(dc,x,y,x+cell-(cell>3?1:0),y+cell-(cell>3?1:0),lit?color:RGB(30,32,38));
    }
}
// Flat blocks in one colour. Returns the right edge. Below 1, "built" shows the
// word part way through being deciphered from the left.
inline int text(HDC dc,wstring s,int x,int y,int cell,COLORREF color,float built=1,unsigned long long frame=0){
    CharUpperBuffW(s.data(),DWORD(s.size()));
    const size_t done=built<1?size_t(std::max(0.f,built)*s.size()):s.size();
    const COLORREF waiting=RGB(GetRValue(color)/2,GetGValue(color)/2,GetBValue(color)/2);
    for(size_t at=0;at<s.size();++at){
        const wchar_t ch=at<done?s[at]:s[at]==L' '?L' ':wchar_t(L'A'+(unsigned(at)*7919u+unsigned(frame)*104729u)%26);
        const auto* rows=glyph(ch);
        if(!rows){x+=cell*3;continue;}
        for(int column=0;column<5;++column){
            const int left=x+column*cell;
            for(int row=0;row<7;++row)if(rows[row]&(16>>column))rect(dc,left,y+row*cell,left+cell,y+(row+1)*cell,at<done?color:waiting);
        }
        x+=cell*6;
    }
    return x-cell;
}
}
