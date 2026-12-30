#pragma once
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#include <map>
#include <memory>
#include <string>
#include <tuple>

namespace hud {
// Making a font opens its file on disk and closes it again once the last copy
// is gone, so a panel that made its own for every label did that hundreds of
// times a second. Each drawing thread keeps the ones it uses.
using SavedFont=std::shared_ptr<const Gdiplus::Font>;
inline auto& savedFonts(){
    static thread_local std::map<std::tuple<std::wstring,float,int>,SavedFont> fonts;
    return fonts;
}
inline SavedFont savedFont(const wchar_t* face,float size,int style=Gdiplus::FontStyleRegular){
    auto& fonts=savedFonts();
    // Fitted text can ask for any size. Callers share ownership, so a font
    // in use survives this.
    if(fonts.size()>400)fonts.clear();
    auto& font=fonts[{face,size,style}];
    if(!font)font=std::make_shared<const Gdiplus::Font>(face,size,style,Gdiplus::UnitPixel);
    return font;
}
}
