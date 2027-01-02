#pragma once
// The window half of the Mac layer, as the rest of the Mac code sees it.
#include "win32-private.hpp"
#include <functional>

namespace mac {
// What the menu bar and the Dock icon ask the app to do.
enum class Command {About,Settings,Map,Quit,Close,Full,Saver,Options};
extern void (*onCommand)(Command);
extern UINT frameMessage;  // Held back while its window is covered.
bool knownSymbol(wchar_t code); // Whether the Mac has a picture for a Windows symbol.
extern bool alwaysShown;   // For test pictures: draw even behind other windows.
extern bool background;    // For tests: no Dock icon, never in front, never takes the keyboard.
void startApplication(); // once, before the first window
// The Dock icon appears with the first window or the desktop widget.
void updatePresence();
bool savePicture(HWND,const std::string& path);
std::vector<HWND> topWindows();
void script(const std::string& lines,const std::string& folder); // For the tests.
void* nativeWindow(HWND);
long runAlert(void* alert); // An NSAlert, while the app keeps drawing.
}
