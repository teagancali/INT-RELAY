// News for the chosen home base, anywhere in the world. Included by feeds.cpp.
// Google News has an edition for most countries. Ask the one that covers the
// town, in the language spoken there, and step out to the district, region and
// country only while the town itself has too little.
namespace homeNews {
using namespace reports;
struct Edition {const wchar_t *country,*language,*edition,*name;};
// Several rows for one country are its languages, the most used first.
constexpr Edition editions[]{
    {L"DE",L"de",L"de",L"German"},{L"AT",L"de",L"de",L"German"},{L"CH",L"de",L"de",L"German"},{L"CH",L"fr",L"fr",L"French"},
    {L"LI",L"de",L"de",L"German"},{L"FR",L"fr",L"fr",L"French"},{L"BE",L"nl",L"nl",L"Dutch"},{L"BE",L"fr",L"fr",L"French"},
    {L"LU",L"fr",L"fr",L"French"},{L"MC",L"fr",L"fr",L"French"},{L"NL",L"nl",L"nl",L"Dutch"},{L"IT",L"it",L"it",L"Italian"},{L"SM",L"it",L"it",L"Italian"},
    {L"ES",L"es",L"es",L"Spanish"},{L"PT",L"pt-PT",L"pt-150",L"Portuguese"},{L"BR",L"pt-BR",L"pt-419",L"Portuguese"},
    {L"AR",L"es-419",L"es-419",L"Spanish"},{L"BO",L"es-419",L"es-419",L"Spanish"},{L"CL",L"es-419",L"es-419",L"Spanish"},
    {L"CO",L"es-419",L"es-419",L"Spanish"},{L"CR",L"es-419",L"es-419",L"Spanish"},{L"CU",L"es-419",L"es-419",L"Spanish"},
    {L"DO",L"es-419",L"es-419",L"Spanish"},{L"EC",L"es-419",L"es-419",L"Spanish"},{L"SV",L"es-419",L"es-419",L"Spanish"},
    {L"GT",L"es-419",L"es-419",L"Spanish"},{L"HN",L"es-419",L"es-419",L"Spanish"},{L"MX",L"es-419",L"es-419",L"Spanish"},
    {L"NI",L"es-419",L"es-419",L"Spanish"},{L"PA",L"es-419",L"es-419",L"Spanish"},{L"PY",L"es-419",L"es-419",L"Spanish"},
    {L"PE",L"es-419",L"es-419",L"Spanish"},{L"PR",L"es-419",L"es-419",L"Spanish"},{L"UY",L"es-419",L"es-419",L"Spanish"},
    {L"VE",L"es-419",L"es-419",L"Spanish"},{L"JP",L"ja",L"ja",L"Japanese"},{L"KR",L"ko",L"ko",L"Korean"},
    {L"CN",L"zh-CN",L"zh-Hans",L"Chinese"},{L"TW",L"zh-TW",L"zh-Hant",L"Chinese"},{L"HK",L"zh-HK",L"zh-Hant",L"Chinese"},
    {L"SE",L"sv",L"sv",L"Swedish"},{L"NO",L"no",L"no",L"Norwegian"},{L"DK",L"da",L"da",L"Danish"},{L"GL",L"da",L"da",L"Danish"},
    {L"FO",L"da",L"da",L"Danish"},{L"FI",L"fi",L"fi",L"Finnish"},{L"IS",L"is",L"is",L"Icelandic"},{L"PL",L"pl",L"pl",L"Polish"},
    {L"CZ",L"cs",L"cs",L"Czech"},{L"SK",L"sk",L"sk",L"Slovak"},{L"HU",L"hu",L"hu",L"Hungarian"},{L"RO",L"ro",L"ro",L"Romanian"},
    {L"MD",L"ro",L"ro",L"Romanian"},{L"BG",L"bg",L"bg",L"Bulgarian"},{L"GR",L"el",L"el",L"Greek"},{L"CY",L"el",L"el",L"Greek"},
    {L"TR",L"tr",L"tr",L"Turkish"},{L"RU",L"ru",L"ru",L"Russian"},{L"BY",L"ru",L"ru",L"Russian"},{L"KZ",L"ru",L"ru",L"Russian"},
    {L"KG",L"ru",L"ru",L"Russian"},{L"UA",L"uk",L"uk",L"Ukrainian"},{L"RS",L"sr",L"sr",L"Serbian"},{L"ME",L"sr",L"sr",L"Serbian"},
    {L"HR",L"hr",L"hr",L"Croatian"},{L"BA",L"hr",L"hr",L"Croatian"},{L"SI",L"sl",L"sl",L"Slovenian"},{L"LT",L"lt",L"lt",L"Lithuanian"},
    {L"LV",L"lv",L"lv",L"Latvian"},{L"EE",L"et",L"et",L"Estonian"},{L"IL",L"he",L"he",L"Hebrew"},
    {L"EG",L"ar",L"ar",L"Arabic"},{L"SA",L"ar",L"ar",L"Arabic"},{L"AE",L"ar",L"ar",L"Arabic"},{L"LB",L"ar",L"ar",L"Arabic"},
    {L"JO",L"ar",L"ar",L"Arabic"},{L"IQ",L"ar",L"ar",L"Arabic"},{L"KW",L"ar",L"ar",L"Arabic"},{L"QA",L"ar",L"ar",L"Arabic"},
    {L"BH",L"ar",L"ar",L"Arabic"},{L"OM",L"ar",L"ar",L"Arabic"},{L"YE",L"ar",L"ar",L"Arabic"},{L"SY",L"ar",L"ar",L"Arabic"},
    {L"PS",L"ar",L"ar",L"Arabic"},{L"LY",L"ar",L"ar",L"Arabic"},{L"SD",L"ar",L"ar",L"Arabic"},
    {L"MA",L"fr",L"fr",L"French"},{L"MA",L"ar",L"ar",L"Arabic"},{L"DZ",L"fr",L"fr",L"French"},{L"DZ",L"ar",L"ar",L"Arabic"},
    {L"TN",L"fr",L"fr",L"French"},{L"TN",L"ar",L"ar",L"Arabic"},{L"SN",L"fr",L"fr",L"French"},{L"CI",L"fr",L"fr",L"French"},
    {L"ML",L"fr",L"fr",L"French"},{L"BF",L"fr",L"fr",L"French"},{L"NE",L"fr",L"fr",L"French"},{L"TG",L"fr",L"fr",L"French"},
    {L"BJ",L"fr",L"fr",L"French"},{L"GN",L"fr",L"fr",L"French"},{L"CM",L"fr",L"fr",L"French"},{L"GA",L"fr",L"fr",L"French"},
    {L"CG",L"fr",L"fr",L"French"},{L"CD",L"fr",L"fr",L"French"},{L"TD",L"fr",L"fr",L"French"},{L"CF",L"fr",L"fr",L"French"},
    {L"MG",L"fr",L"fr",L"French"},{L"DJ",L"fr",L"fr",L"French"},{L"HT",L"fr",L"fr",L"French"},{L"GP",L"fr",L"fr",L"French"},
    {L"MQ",L"fr",L"fr",L"French"},{L"GF",L"fr",L"fr",L"French"},{L"RE",L"fr",L"fr",L"French"},{L"NC",L"fr",L"fr",L"French"},
    {L"PF",L"fr",L"fr",L"French"},{L"AO",L"pt-PT",L"pt-150",L"Portuguese"},{L"MZ",L"pt-PT",L"pt-150",L"Portuguese"},
    {L"CV",L"pt-PT",L"pt-150",L"Portuguese"},{L"TH",L"th",L"th",L"Thai"},{L"VN",L"vi",L"vi",L"Vietnamese"},
    {L"ID",L"id",L"id",L"Indonesian"},{L"MY",L"ms",L"ms",L"Malay"},{L"BD",L"bn",L"bn",L"Bengali"}};
constexpr int enough=12; // Stories in a week before looking further out.
wstring country(const Place& p){
    const auto& r=p.region;
    return r.size()>=4 && r[r.size()-4]==L',' && r[r.size()-3]==L' '?r.substr(r.size()-2):wstring();
}
bool english(const wstring& code){
    return contains(L" US GB CA AU NZ IN IE SG MY PH PK NG KE ZA IL GH UG BW ZW TZ NA ET LK FJ ",{code.c_str()});
}
wstring phrase(const wstring& s){return L"\""+s+L"\"";}
wstring address(const wstring& terms,int days,const wstring& language,const wstring& place,const wstring& edition){
    return L"https://news.google.com/rss/search?q="+cityNews::escape(terms+L" when:"+std::to_wstring(days)+L"d")+
           L"&hl="+language+L"&gl="+place+L"&ceid="+place+L"%3A"+edition;
}
// Headlines leave off the "city" or "town" that ends a formal name.
wstring spoken(wstring s){
    if(s.size()>=3 && s.front()>=0x2e80 && wcschr(L"市町村区區縣县鎮镇乡鄉시군구읍면",s.back()))s.pop_back();
    return s;
}
NewsFeed first(const Place& home){
    const auto code=country(home);
    const bool own=english(code);
    auto state=home.region.substr(std::min(home.region.size(),size_t(2)));
    state=state.substr(0,state.find(L','));
    auto terms=phrase(home.name)+(state.size()>2?L" "+phrase(state):L"")+L" -obituary";
    return {home.name.substr(0,40)+L" news",address(terms,7,L"en-"+(own?code:wstring(L"US")),own?code:L"US",L"en"),NewsFeed::Local,true,home,NewsFeed::Guess};
}
vector<NewsFeed> find(const Place& home,int (*count)(const wstring&),HomeNames (*names)(const Place&,const wstring&)){
    vector<NewsFeed> out;
    const auto code=country(home);
    const bool own=english(code);
    auto plain=names(home,L"en");
    // A hamlet may be missing from the list of names. Its region is known.
    if(plain.region.empty() && home.region.size()>6)plain.region=home.region.substr(2,home.region.size()-6);
    // The list leaves out the names of territories.
    if(plain.country.empty())for(auto [key,name]:{std::pair{L"GL",L"Greenland"},{L"FO",L"Faroe Islands"},{L"PR",L"Puerto Rico"},{L"HK",L"Hong Kong"},
        {L"MO",L"Macau"},{L"GP",L"Guadeloupe"},{L"MQ",L"Martinique"},{L"GF",L"French Guiana"},{L"RE",L"Réunion"},{L"NC",L"New Caledonia"},
        {L"PF",L"French Polynesia"},{L"GU",L"Guam"},{L"VI",L"Virgin Islands"},{L"BM",L"Bermuda"},{L"KY",L"Cayman Islands"},{L"GI",L"Gibraltar"},
        {L"JE",L"Jersey"},{L"GG",L"Guernsey"},{L"IM",L"Isle of Man"}})if(code==key)plain.country=name;
    int total=0;
    bool answered=false;
    auto add=[&](const wstring& title,const wstring& terms,const wstring& language,const wstring& place,const wstring& edition,int kind,int least){
        auto week=address(terms,7,language,place,edition);
        const int n=count(week);
        if(n<0)return false;
        answered=true;
        if(n<least)return false;
        for(auto& f:out)if(f.url==week)return true;
        total+=n;
        // A busy town fills the list in two days. Its older stories only push out new ones.
        out.push_back({title,n>=80?address(terms,2,language,place,edition):week,NewsFeed::Local,true,home,kind});
        return true;
    };
    vector<const Edition*> local;
    vector<HomeNames> spelled;
    for(auto& e:editions)if(code==e.country && local.size()<2){
        local.push_back(&e);
        // The place names use plain language codes.
        spelled.push_back(names(home,wstring(e.language).substr(0,2)==L"no"?L"no":wstring(e.language).substr(0,2)));
    }
    auto label=[](const wstring& name,const Edition* e){return name.substr(0,32)+L" news"+(e?wstring(L" (")+e->name+L")":L"");};
    const wstring area=!plain.region.empty()?plain.region:plain.country;
    {
        const wstring english=L"en-"+(own?code:wstring(L"US")),place=own?code:L"US";
        wstring around;
        for(auto& s:{plain.district,plain.region,plain.country})if(!s.empty() && s!=home.name)around+=(around.empty()?L"":L" OR ")+phrase(s);
        // Many towns share a name, so ask for the area as well.
        add(label(home.name,nullptr),phrase(home.name)+(around.empty()?L"":L" ("+around+L")")+L" -obituary",english,place,L"en",NewsFeed::Town,1);
    }
    for(size_t i=0;i<local.size();++i){
        auto& e=*local[i];auto& s=spelled[i];
        const auto name=spoken(s.name.empty()?home.name:s.name);
        wstring around;
        for(auto& a:{s.district,s.region})if(!a.empty() && a!=s.name)around+=(around.empty()?L"":L" OR ")+phrase(spoken(a));
        const wstring where=e.country;
        // Papers may use either name, such as München and Munich.
        const auto both=name==home.name?phrase(name):L"("+phrase(name)+L" OR "+phrase(home.name)+L")";
        // Short names in Latin letters are often ordinary words too.
        const bool distinct=name.size()>=6 || (name.size()>=2 && name.front()>=0x370);
        if(!around.empty() && add(label(home.name,&e),both+L" ("+around+L")",e.language,where,e.edition,NewsFeed::Town,distinct?enough:1))continue;
        if(distinct || around.empty())add(label(home.name,&e),both,e.language,where,e.edition,NewsFeed::Town,1);
    }
    // Too quiet: the district, then the region, then the country.
    for(int step=0;step<3 && total<enough;++step){
        auto pick=[&](const HomeNames& n){return step==0?n.district:step==1?n.region:n.country;};
        const auto title=pick(plain);
        if(title.empty() || title==home.name)continue;
        if(!local.empty() && !pick(spelled[0]).empty())
            add(label(title,local[0]),phrase(spoken(pick(spelled[0]))),local[0]->language,local[0]->country,local[0]->edition,NewsFeed::Wide,1);
        if(total<enough){
            auto terms=phrase(title);
            if(step==0 && !area.empty() && area!=title)terms+=L" "+phrase(area);
            add(label(title,nullptr),terms+L" -obituary",L"en-"+(own?code:wstring(L"US")),own?code:L"US",L"en",NewsFeed::Wide,1);
        }
    }
    if(!answered)out.clear();
    return out;
}
}
NewsFeed cityFeed(const Place& home){return homeNews::first(home);}
vector<NewsFeed> homeFeeds(Place home){return homeNews::find(home,countStories,homeNames);}
