#pragma once
// The separate steps of the Mac updater, so the tests can try each of them.
#include "hud.hpp"
#include <array>
#include <atomic>
#include <functional>

namespace hud::update {
using Version=std::array<unsigned,4>; // The fourth is 0 unless it is a small fix.
struct Release {
    Version version{};
    wstring notes;
    std::string digest;
    size_t size=0;
};
// All of these throw a message for the person when something is wrong.
// A release without a Mac file has size 0, or is refused when the file is needed.
Release parseRelease(const std::string& response,bool needed=true);
std::string sha256(const std::string& path);
void unpack(const std::string& folder,const Release&,const std::atomic<bool>* cancel=nullptr);
void verify(const std::string& app,const Version&);
bool replaceApp(const std::string& app,const std::string& folder,const std::function<bool()>& start);
bool launch(const std::string& app,const std::string& folder,const std::string& id,const vector<std::string>& options);
void prepare(const std::string& zip,const Release&);
}
