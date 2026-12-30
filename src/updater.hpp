#pragma once
#include "hud.hpp"

// Finds, downloads and installs a newer release from this project's own
// GitHub page. Based on the updater in NORAD@home 1.29.0.
namespace hud::update {
bool available();
wstring currentVersion();
// The newer version, such as "v0.6.0", or nothing. Runs on a worker thread.
wstring newer();
// Ask, download, check and restart. With `ask` the person came from the
// notice at launch, so the version and a Later button come first.
void show(HWND window,HWND host,const Config& config,bool atLaunch=false);
void restarted(const wchar_t* args);
int finish(int exitCode);
}
