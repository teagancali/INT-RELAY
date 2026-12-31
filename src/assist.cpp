#include "assist.hpp"
#include <algorithm>
#include <cmath>
#include <cwctype>

namespace hud::assist {
namespace {
wstring lower(wstring s){for(auto& c:s)c=wchar_t(towlower(c));return s;}
// Spaces around every word, so " tanker " cannot match inside another one.
wstring plain(const wstring& s){
    wstring out=L" ";
    for(auto c:s){
        if(iswalnum(c))out+=wchar_t(towlower(c));
        else if(out.back()!=L' ')out+=L' ';
    }
    if(out.back()!=L' ')out+=L' ';
    return out;
}
bool has(const wstring& text,std::initializer_list<const wchar_t*> words){
    for(auto w:words)if(text.find(wstring(L" ")+w+L" ")!=wstring::npos)return true;
    return false;
}
struct Alias {const wchar_t* said,*spot;};
constexpr Alias aliases[]{{L"taiwan",L"Taipei"},{L"cuba",L"Havana"},{L"venezuela",L"Caracas"},{L"iran",L"Tehran"},
    {L"ukraine",L"Kyiv"},{L"korea",L"Seoul"},{L"baltic",L"Kaliningrad"},{L"dc",L"Washington"},{L"alaska",L"Anchorage"}};
const WatchSpot* findSpot(const wstring& text,const vector<WatchSpot>& spots){
    for(const auto& s:spots)if(!s.name.empty() && text.find(plain(s.name))!=wstring::npos)return &s;
    for(const auto& a:aliases)if(has(text,{a.said}))for(const auto& s:spots)if(s.name==a.spot)return &s;
    if(has(text,{L"me",L"here",L"home"}) && has(text,{L"near",L"around",L"at",L"over"}) && !spots.empty())return &spots.front();
    return nullptr;
}
bool needsPlace(int what){
    return what!=int(WatchWhat::Internet) && what!=int(WatchWhat::Headlines) && what!=int(WatchWhat::BigStory);
}
}
Jump biggestJump(const vector<double>& price,int reach){
    Jump best;
    for(int i=0;i<int(price.size());++i)
        for(int j=i+1;j<int(price.size()) && j<=i+reach;++j){
            const double d=price[size_t(j)]-price[size_t(i)];
            // The shortest span wins a tie, to pin the moment down.
            const double more=std::abs(d)-std::abs(best.change);
            if(more>1e-9 || (more>-1e-9 && j-i<best.to-best.from))best={i,j,d};
        }
    return best;
}
vector<wstring> keywords(const wstring& text){
    static const wchar_t* dull[]{L"will",L"what",L"when",L"which",L"price",L"than",L"with",L"from",L"this",L"that",L"before",L"after",
        L"above",L"below",L"between",L"there",L"their",L"have",L"does",L"january",L"february",L"march",L"april",L"june",L"july",
        L"august",L"september",L"october",L"november",L"december",L"2026",L"2027",L"2028",L"year",L"month",L"week",L"next",L"into",
        L"over",L"more",L"less",L"many",L"much",L"says",L"said",L"about",L"first",L"last",L"end",L"the",L"and",L"for",L"win",L"winner"};
    vector<wstring> out;
    const wstring all=plain(text);
    for(size_t at=1;at<all.size();){
        const size_t end=all.find(L' ',at);
        const wstring word=all.substr(at,end-at);
        at=end+1;
        if(word.size()<3 || std::all_of(word.begin(),word.end(),iswdigit))continue;
        if(std::any_of(std::begin(dull),std::end(dull),[&](const wchar_t* d){return word==d;}))continue;
        if(std::find(out.begin(),out.end(),word)==out.end())out.push_back(word);
    }
    return out;
}
int shared(const vector<wstring>& words,const wstring& headline){
    const wstring text=plain(headline);
    int n=0;
    for(const auto& w:words)if(text.find(L" "+w+L" ")!=wstring::npos || text.find(L" "+w+L"s ")!=wstring::npos)++n;
    return n;
}
std::optional<WatchRule> readWatch(const wstring& said,const vector<WatchSpot>& spots,wstring& problem){
    const wstring text=plain(said);
    WatchRule rule;rule.atLeast=1;rule.miles=300;
    int what=-1;
    // Headlines first: "news about tankers" is about the news, not the planes.
    for(const wchar_t* lead:{L" headline about ",L" headlines about ",L" headlines mention ",L" headline mentions ",L" news about ",L" news mentions ",L" mention of ",L" mentions "}){
        const size_t at=text.find(lead);
        if(at==wstring::npos)continue;
        auto rest=keywords(text.substr(at+wcslen(lead)));
        if(!rest.empty()){what=int(WatchWhat::Headlines);rule.word=rest.front();}
        break;
    }
    if(what<0){
        if(has(text,{L"tanker",L"tankers",L"refuelling",L"refueling"}))what=int(WatchWhat::Tankers);
        else if(has(text,{L"surveillance",L"spy",L"reconnaissance",L"recon",L"awacs"}))what=int(WatchWhat::Recon);
        else if(has(text,{L"airlifter",L"airlifters",L"airlift",L"cargo",L"transport"}))what=int(WatchWhat::Airlift);
        else if(has(text,{L"fighter",L"fighters",L"bomber",L"bombers",L"jets"}))what=int(WatchWhat::Combat);
        else if(has(text,{L"military",L"warplanes",L"air force"}))what=int(WatchWhat::Military);
        else if(has(text,{L"jamming",L"jammed",L"gps",L"spoofing"}))what=int(WatchWhat::Jamming);
        else if(has(text,{L"airspace",L"notam",L"notams",L"restriction",L"restrictions",L"no fly"}))what=int(WatchWhat::NewAirspace);
        else if(has(text,{L"internet",L"blackout"}))what=int(WatchWhat::Internet);
        else if(has(text,{L"earthquake",L"earthquakes",L"quake",L"quakes"}))what=int(WatchWhat::Quakes);
        else if(has(text,{L"weather",L"storm",L"storms",L"tornado",L"hurricane",L"flood"}))what=int(WatchWhat::Weather);
        else if(has(text,{L"breaking",L"big story",L"major story",L"big news"}))what=int(WatchWhat::BigStory);
    }
    if(what<0){problem=L"I could not tell what to watch for. Try tankers, fighters, GPS jamming, earthquakes, airspace or \"news about …\".";return {};}
    rule.what=what;
    // "5 or more", "at least 5", "more than 5", "within 200 miles".
    vector<wstring> words;
    for(size_t at=1;at<text.size();){const size_t end=text.find(L' ',at);words.push_back(text.substr(at,end-at));at=end+1;}
    for(size_t i=0;i<words.size();++i){
        if(words[i].empty() || words[i].size()>5 || !std::all_of(words[i].begin(),words[i].end(),iswdigit))continue;
        const int n=_wtoi(words[i].c_str());
        const wstring after=i+1<words.size()?words[i+1]:L"",before=i?words[i-1]:L"";
        if(after==L"miles" || after==L"mile" || after==L"mi")rule.miles=std::clamp(n,10,3000);
        else if(after==L"km" || after==L"kilometers" || after==L"kilometres")rule.miles=std::clamp(int(n*.621371),10,3000);
        else if(before==L"than")rule.atLeast=std::clamp(n+1,1,500);
        else if(before==L"least" || after==L"or")rule.atLeast=std::clamp(n,1,500);
    }
    if(needsPlace(what)){
        const auto spot=findSpot(text,spots);
        if(!spot){
            problem=L"I could not tell where. Places I know: ";
            for(size_t i=0;i<spots.size() && i<12;++i)problem+=(i?L", ":L"")+spots[i].name;
            problem+=L". Draw an area on the map for anywhere else.";
            return {};
        }
        rule.spot=*spot;
    }
    return rule;
}
std::optional<WatchRule> readWatchReply(const wstring& line,const vector<WatchSpot>& spots){
    vector<wstring> part{L""};
    for(auto c:line){
        if(c==L'\n' && !part.back().empty())break;
        if(c==L'|')part.push_back(L"");else if(c>=32)part.back()+=c;
    }
    if(part.size()<5)return {};
    auto trim=[](wstring s){
        while(!s.empty() && s.front()==L' ')s.erase(s.begin());
        while(!s.empty() && s.back()==L' ')s.pop_back();
        return s;
    };
    static constexpr const wchar_t* names[]{L"military",L"tankers",L"surveillance",L"airlifters",L"fighters",
        L"restrictions",L"jamming",L"internet",L"earthquakes",L"weather",L"headlines",L"bigstory",L"newairspace"};
    static_assert(std::size(names)==size_t(WatchWhat::Count));
    WatchRule rule;rule.what=-1;
    for(int i=0;i<int(std::size(names));++i)if(lower(trim(part[0]))==names[i])rule.what=i;
    if(rule.what<0)return {};
    rule.miles=std::clamp(int(wcstol(part[2].c_str(),nullptr,10)),0,3000);if(rule.miles<10)rule.miles=300;
    rule.atLeast=std::clamp(int(wcstol(part[3].c_str(),nullptr,10)),1,500);
    if(rule.what==int(WatchWhat::Headlines)){
        rule.word=trim(part[4]).substr(0,32);
        if(rule.word.empty())return {};
    }
    if(needsPlace(rule.what)){
        const auto spot=findSpot(plain(part[1]),spots);
        if(!spot)return {};
        rule.spot=*spot;
    }
    return rule;
}
wstring plainKind(Metric what,const wstring& name,const wstring& type){
    const wstring n=plain(name),t=lower(type);
    auto starts=[&](std::initializer_list<const wchar_t*> codes){
        for(auto c:codes)if(t.rfind(c,0)==0)return true;
        return false;
    };
    if(what==Aircraft){
        if(starts({L"k35",L"kc135",L"kc-135",L"kc46",L"k46",L"kc10",L"a332"}))return L"An aerial refuelling tanker: it tops up other aircraft in flight.";
        if(starts({L"c17",L"c5m",L"c130",L"c30j",L"a400"}))return L"A military transport, carrying troops, vehicles and supplies.";
        if(starts({L"e3",L"e6",L"e8",L"rc135",L"r135",L"p8",L"rq4",L"q4",L"u2"}))return L"A surveillance or command aircraft that watches and listens from high up.";
        if(starts({L"f15",L"f16",L"f18",L"f22",L"f35",L"eurf",L"b1",L"b2",L"b52"}))return L"A combat aircraft.";
        if(starts({L"h60",L"h47",L"h64",L"r44",L"r22",L"ec",L"as35",L"b06",L"b407",L"a139"}))return L"A helicopter.";
        if(starts({L"b73",L"b38m",L"b39m",L"a319",L"a320",L"a321",L"a20n",L"a21n",L"bcs"}))return L"A single-aisle airliner, the usual kind for short and medium flights.";
        if(starts({L"b74",L"b76",L"b77",L"b78",L"a33",L"a34",L"a35",L"a38"}))return L"A wide-body airliner, used on long routes.";
        if(starts({L"c1",L"c2",L"pa",L"sr2",L"da4",L"be"}))return L"A small private or training aircraft.";
        if(starts({L"glf",L"gl",L"cl",L"lj",L"e55",L"fa"}))return L"A business jet.";
        return L"An aircraft reporting its own position by radio.";
    }
    if(what==Satellites){
        if(n.find(L" starlink")==0)return L"One of SpaceX's Starlink internet satellites, in low orbit.";
        if(n.find(L" oneweb")==0 || n.find(L" kuiper")==0)return L"A satellite of a low-orbit internet network.";
        if(n.find(L" tiangong")==0 || n.find(L" css ")==0)return L"China's Tiangong space station, where astronauts live and work.";
        if(n.find(L" iss ")==0)return L"Part of the International Space Station, where astronauts live and work.";
        if(n.find(L" gps ")==0 || n.find(L" navstar")==0 || n.find(L" glonass")==0 || n.find(L" galileo")==0 || n.find(L" beidou")==0)
            return L"A navigation satellite: phones and ships work out where they are from its signal.";
        if(n.find(L" noaa")==0 || n.find(L" goes")==0 || n.find(L" meteor")==0)return L"A weather satellite.";
        return L"A satellite, tracked from its published orbit.";
    }
    if(what==Marine){
        if(t.find(L"tanker")!=wstring::npos)return L"A tanker, a ship that carries liquid cargo such as oil, fuel or gas.";
        if(t.find(L"cargo")!=wstring::npos)return L"A cargo ship, carrying goods between ports.";
        if(t.find(L"passenger")!=wstring::npos)return L"A passenger ship, such as a ferry or cruise liner.";
        if(t.find(L"fish")!=wstring::npos)return L"A fishing vessel.";
        if(t.find(L"tug")!=wstring::npos)return L"A tug, which pushes and pulls other vessels.";
        return L"A vessel broadcasting its position by radio.";
    }
    return {};
}
}
