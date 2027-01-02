#pragma once
#include <ctime>
#include <string>
#include <vector>
#include <map>

// Custom build: breaking events. Reads headlines, names what happened and
// where, and counts how many outlets say so. Different wording still counts,
// which grouping headlines into stories cannot do. Nothing here downloads.
namespace hud::breaking {
using std::wstring;
using std::vector;

// War is not a kind of headline. It is declared words, or several of the
// others together.
enum Kind {Strike,Launch,Closure,Leader,Blackout,War,Custom,National,Local,KindCount};
const wchar_t* kindName(int kind);
constexpr unsigned defaultKinds=(1u<<War)|(1u<<Strike)|(1u<<Launch)|(1u<<Closure)|(1u<<Leader)|(1u<<National)|(1u<<Local);

// Where the feed looks: 0 the world, 1 the country, 2 the home town.
struct Headline {wstring outlet,title,link;unsigned long long utc=0;int scope=0;};
// Emergencies at home are not tied to a theatre.
constexpr int national=100,local=101;
// What one headline reports: a bit for each kind, and the theatre, or -1.
struct Tag {unsigned kinds=0;int theatre=-1;};
Tag tag(const wstring& title,const wstring& words={});
const wchar_t* theatreName(int theatre);
int theatreCount();
// Who and where a line is about, a bit for each. Matches the odds to the posts.
unsigned long long subjects(const wstring& text);
// "CNBC World" and "CNBC" are one voice.
wstring voice(const wstring& outlet);

enum class Level {None,Watch,Alert,War};
struct Incident {
    int theatre=-1;Level level=Level::None;
    int outlets=0;                // Distinct, in the last three hours.
    int by[KindCount]{};          // The same, for each kind.
    int usual=0;                  // Outlets in an ordinary three hours of the last day.
    unsigned long long first=0,last=0;
    vector<Headline> reports;     // Newest first.
    vector<unsigned> words;       // Tells one emergency at home from another.
};
struct Options {unsigned kinds=defaultKinds;wstring words;}; // Comma separated.
// The incidents worth showing, the gravest first. Headlines may be in any order.
vector<Incident> find(const vector<Headline>& all,unsigned long long utc,const Options& options);

// Says when to speak up: the first time, and again only when it gets worse.
struct Memory {
    struct Told {Level level=Level::None;unsigned kinds=0;unsigned long long at=0,seen=0;};
    std::map<int,Told> told;
    struct Home {int theatre=0;vector<unsigned> words;unsigned long long seen=0;};
    vector<Home> home; // Emergencies already announced.
    // Returns the incidents to announce now.
    vector<const Incident*> news(const vector<Incident>& now,unsigned long long utc);
};
// One line for a pop-up.
wstring title(const Incident& incident);
wstring detail(const Incident& incident);
}
