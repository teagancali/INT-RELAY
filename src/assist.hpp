// Custom build: the working parts of the optional AI helpers. All of it runs
// without the model; the model only puts words to what these find.
#pragma once
#include "hud.hpp"
#include <optional>

namespace hud::assist {
// The sharpest climb or fall in a run of prices, over at most `reach` steps.
struct Jump {int from=0,to=0;double change=0;};
Jump biggestJump(const vector<double>& price,int reach=4);
// The telling words of a question or headline, lower case.
vector<wstring> keywords(const wstring& text);
// How many of those words a headline shares.
int shared(const vector<wstring>& words,const wstring& headline);
// "Tell me if tankers show up near Taiwan" as a watch. Nothing comes back
// when it cannot be told what to count or where; `problem` then says which.
std::optional<WatchRule> readWatch(const wstring& said,const vector<WatchSpot>& spots,wstring& problem);
// One line of the model's answer, "what|place|miles|at least|word", checked.
std::optional<WatchRule> readWatchReply(const wstring& line,const vector<WatchSpot>& spots);
// What a selected aircraft, satellite or ship is, from its name and type.
wstring plainKind(Metric what,const wstring& name,const wstring& type);
}
