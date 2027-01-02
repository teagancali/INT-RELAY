// Custom build: requests behind the News page. Included by feeds.cpp.
// Each one reads public headlines or data and never opens an article.
WireReply fetchWire(const wstring& url,bool home,bool foreign){
    using namespace reports;
    WireReply reply;
    auto& out=reply.stories;
    const auto utc=utcSeconds();
    auto list=localRss::parse(localRss::readFeed(downloadFeed,url));
    reply.answered=!list.empty();
    for(auto& item:list){
        auto stamp=localRss::published(item.published);
        // Some feeds leave the seconds or the weekday out.
        if(!stamp){
            int day=0,year=0,h=0,m=0;wchar_t month[4]{};
            auto at=item.published.find(L',');
            auto text=item.published.c_str()+(at==wstring::npos?0:at+1);
            if(swscanf(text,L"%d %3ls %d %d:%d",&day,month,&year,&h,&m)==5){
                auto i=std::wstring_view(L"JanFebMarAprMayJunJulAugSepOctNovDec").find(month);
                if(i!=std::wstring_view::npos && i%3==0 && year>2000 && year<2200)
                    stamp=iso(format(L"%04d-%02d-%02dT%02d:%02d:00Z",year,int(i/3)+1,day,h,m));
            }
        }
        // Some feeds still give plain addresses. A story opens over the safe one.
        if(foreign && item.link.rfind(L"http://",0)==0)item.link.insert(4,L"s");
        if(!stamp || stamp>utc+900 || stamp+(home?7*86400:36*3600)<utc || item.title.empty() || !reportUrl(item.link) ||
           (!home && !foreign && !newsLanguage::english(item.title)))continue;
        out.push_back({std::min(stamp,utc),clean(item.title,220),clean(item.description,520),item.link});
    }
    return reply;
}
wstring xListId(const wstring& typed){
    auto at=typed.find(L"/lists/");
    size_t from=at==wstring::npos?0:at+7,end=from;
    while(end<typed.size() && iswdigit(typed[end]))++end;
    const bool whole=at!=wstring::npos || end==typed.size();
    return whole && end-from>=5 && end-from<=24?typed.substr(from,end-from):wstring();
}
// The page X serves for embedding a list, which needs no key. It is not a
// documented service, so anything unexpected reads as no posts.
vector<WirePost> readXList(const std::string& html){
    using namespace reports;
    vector<WirePost> out;
    const std::string open="<script id=\"__NEXT_DATA__\" type=\"application/json\">";
    const auto from=html.find(open);
    const auto end=from==std::string::npos?from:html.find("</script>",from);
    if(end==std::string::npos)return out;
    const auto root=json(html.substr(from+open.size(),end-from-open.size()));
    for(auto& entry:arr(at(at(at(at(root,"props"),"pageProps"),"timeline"),"entries"))){
        const auto& tweet=at(at(entry,"content"),"tweet");
        WirePost post;
        post.account=str(at(tweet,"user"),"screen_name");
        post.text=reportText(tweet,"full_text");
        if(post.text.empty())post.text=reportText(tweet,"text");
        const auto id=str(tweet,"id_str");
        // "Sat Jan 02 01:20:00 +0000 2027"
        wchar_t day[4]{},month[4]{};int date=0,h=0,m=0,s=0,year=0;
        if(swscanf(str(tweet,"created_at").c_str(),L"%3ls %3ls %d %d:%d:%d +0000 %d",day,month,&date,&h,&m,&s,&year)!=7)continue;
        const auto number=std::wstring_view(L"JanFebMarAprMayJunJulAugSepOctNovDec").find(month);
        if(number==std::wstring_view::npos || number%3)continue;
        post.utc=iso(format(L"%04d-%02d-%02dT%02d:%02d:%02dZ",year,int(number/3)+1,date,h,m,s));
        if(!post.utc || id.empty() || id.find_first_not_of(L"0123456789")!=wstring::npos || post.account.empty() ||
           post.account.find_first_not_of(L"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_")!=wstring::npos)continue;
        post.link=L"https://x.com/"+post.account+L"/status/"+id;
        const auto* shown=&arr(at(at(tweet,"extended_entities"),"media"));
        if(shown->empty())shown=&arr(at(at(tweet,"entities"),"media"));
        if(!shown->empty()){
            post.media=str(shown->front(),"media_url_https");
            if(post.media.compare(0,22,L"https://pbs.twimg.com/"))post.media.clear();
            const auto kind=str(shown->front(),"type");
            post.video=kind==L"video" || kind==L"animated_gif";
        }
        // The short links at the end say nothing.
        for(auto link=post.text.find(L"https://t.co/");link!=wstring::npos;link=post.text.find(L"https://t.co/")){
            auto stop=link;while(stop<post.text.size() && post.text[stop]>32)++stop;
            post.text.erase(link,stop-link);
        }
        for(const auto& [code,mark]:{std::pair<const wchar_t*,const wchar_t*>{L"&lt;",L"<"},{L"&gt;",L">"},{L"&quot;",L"\""},{L"&#39;",L"'"},{L"&amp;",L"&"}})
            for(auto at=post.text.find(code);at!=wstring::npos;at=post.text.find(code,at+1))post.text.replace(at,wcslen(code),mark);
        // The fonts here have no emoji, and would draw an empty box for each.
        for(size_t at=0;at<post.text.size();){
            const auto c=uint32_t(post.text[at]);
            const size_t n=c>=0xD83C && c<=0xD83E && at+1<post.text.size()?2:(c>=0x1F000 && c<=0x1FAFF) || c==0xFE0F || c==0x200D?1:0;
            if(n)post.text.erase(at,n);else ++at;
        }
        post.text=clean(post.text,300);
        while(!post.text.empty() && post.text.back()<=L' ')post.text.pop_back();
        if(!post.text.empty())out.push_back(std::move(post));
    }
    std::stable_sort(out.begin(),out.end(),[](const WirePost& a,const WirePost& b){return a.utc>b.utc;});
    if(out.size()>80)out.resize(80);
    return out;
}
vector<WirePost> fetchXList(wstring id){
    if(xListId(id)!=id || id.empty())return {};
    const auto path=L"/srv/timeline-list/list-id/"+id;
    // The same page is served from a second address. Each try counts against
    // X's limit, so a failure moves the next reading there instead of asking twice.
    static std::atomic<unsigned> second{0};
    auto out=readXList(downloadFeed(second%2?L"syndication.x.com":L"syndication.twitter.com",path));
    if(out.empty())++second;
    return out;
}
wstring pickSource(const vector<wstring>& wanted,const std::map<wstring,Tick>& due,Tick xDue,bool lastExtra,Tick utc){
    const wstring* best=nullptr;const wstring* house=nullptr;Tick longest=0;
    for(const auto& a:wanted){
        const auto at=due.find(a);
        const Tick when=at==due.end()?0:at->second;
        const bool x=a.rfind(L"https://",0)!=0;
        if(when>utc || (x && utc<xDue))continue;
        if(a==houseList){house=&a;continue;}
        if(!best || when<longest){best=&a;longest=when;}
    }
    // The built-in list goes first, but never shuts the others out.
    if(house && (!best || lastExtra || best->rfind(L"https://",0)==0))return *house;
    return best?*best:wstring();
}
namespace {
std::string savedBytes(const wstring& s){
    std::string out(size_t(WideCharToMultiByte(CP_UTF8,0,s.data(),int(s.size()),nullptr,0,nullptr,nullptr)),'\0');
    if(!out.empty())WideCharToMultiByte(CP_UTF8,0,s.data(),int(s.size()),out.data(),int(out.size()),nullptr,nullptr);
    return out;
}
wstring savedWords(const std::string& s){
    wstring out(size_t(MultiByteToWideChar(CP_UTF8,0,s.data(),int(s.size()),nullptr,0)),L'\0');
    if(!out.empty())MultiByteToWideChar(CP_UTF8,0,s.data(),int(s.size()),out.data(),int(out.size()));
    return out;
}
}
void savePosts(const wstring& path,const SavedPosts& all){
    picojson::object root;
    for(const auto& [address,source]:all){
        picojson::array posts;
        for(const auto& p:source.posts){
            picojson::object item;
            item["utc"]=picojson::value(double(p.utc));item["account"]=picojson::value(savedBytes(p.account));
            item["text"]=picojson::value(savedBytes(p.text));item["link"]=picojson::value(savedBytes(p.link));
            item["media"]=picojson::value(savedBytes(p.media));item["video"]=picojson::value(p.video);
            posts.push_back(picojson::value(item));
        }
        picojson::object entry;
        entry["read"]=picojson::value(double(source.read));entry["posts"]=picojson::value(posts);
        root[savedBytes(address)]=picojson::value(entry);
    }
    const auto bytes=picojson::value(root).serialize();
    // Written beside it first, so a crash never leaves half a file.
    const auto next=path+L".new";
    FILE* f=_wfopen(next.c_str(),L"wb");
    if(!f)return;
    const bool whole=fwrite(bytes.data(),1,bytes.size(),f)==bytes.size();
    if(fclose(f)==0 && whole)MoveFileExW(next.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING);
    else DeleteFileW(next.c_str());
}
SavedPosts loadPosts(const wstring& path){
    SavedPosts all;
    FILE* f=_wfopen(path.c_str(),L"rb");
    if(!f)return all;
    std::string bytes(4*1024*1024,'\0');
    bytes.resize(fread(bytes.data(),1,bytes.size(),f));
    fclose(f);
    picojson::value root;
    if(!picojson::parse(root,bytes).empty() || !root.is<picojson::object>())return all;
    const auto utc=utcSeconds();
    const auto number=[](const picojson::value& v,const char* key){
        return v.get(key).is<double>()?Tick(std::clamp(v.get(key).get<double>(),0.,1e11)):Tick(0);};
    const auto words=[](const picojson::value& v,const char* key){
        return v.get(key).is<std::string>()?savedWords(v.get(key).get<std::string>()):wstring();};
    for(const auto& [address,entry]:root.get<picojson::object>()){
        if(!entry.is<picojson::object>() || !entry.get("posts").is<picojson::array>())continue;
        SourcePosts source;source.read=number(entry,"read");
        for(const auto& item:entry.get("posts").get<picojson::array>()){
            if(!item.is<picojson::object>() || source.posts.size()>=200)continue;
            WirePost p{number(item,"utc"),words(item,"account"),words(item,"text"),words(item,"link"),words(item,"media"),
                       item.get("video").is<bool>() && item.get("video").get<bool>()};
            if(p.utc+7*86400>utc && !p.text.empty())source.posts.push_back(std::move(p));
        }
        if(!source.posts.empty())all[savedWords(address)]=std::move(source);
    }
    return all;
}
wstring sourceAddress(const wstring& typed,wstring* why){
    auto say=[&](const wchar_t* words){if(why)*why=words;return wstring();};
    wstring s=typed;
    s.erase(0,std::min(s.find_first_not_of(L" \t\r\n"),s.size()));
    while(!s.empty() && s.back()<=L' ')s.pop_back();
    if(s.empty() || s.size()>300)return say(L"Paste an X list link or an RSS feed address");
    const bool digits=s.find_first_not_of(L"0123456789")==wstring::npos;
    if(digits || s.find(L"/lists/")!=wstring::npos){
        const auto id=xListId(s);
        return id.empty()?say(L"That is not a link to a list"):id;
    }
    if(s.rfind(L"feed://",0)==0)s.replace(0,7,L"https://");
    else if(s.rfind(L"http://",0)==0)s.replace(0,7,L"https://");
    else if(s.find(L"://")==wstring::npos && s.find(L'.')!=wstring::npos && s.find(L' ')==wstring::npos)s=L"https://"+s;
    wstring host=s.size()>8?s.substr(8,s.find_first_of(L"/?#",8)-8):wstring();
    for(auto& c:host)c=wchar_t(towlower(c));
    if(host.rfind(L"www.",0)==0)host.erase(0,4);
    // X shows only old posts for one account, without a paid key.
    if(s[0]==L'@' || host==L"x.com" || host==L"twitter.com")
        return say(L"X only gives old posts for one account. Add it to a list and paste the list");
    if(s.rfind(L"https://",0)!=0 || s.find(L' ')!=wstring::npos || !reportUrl(s))
        return say(L"Paste an X list link or an RSS feed address");
    return s;
}
wstring sourceName(const wstring& address){
    for(const auto& s:suggestedSources)if(address==s.address)return s.name;
    if(address.rfind(L"https://",0)!=0)
        return L"X list "+(address.size()>6?L"\u2026"+address.substr(address.size()-6):address);
    auto host=address.substr(8,address.find_first_of(L"/?#",8)-8);
    if(host.rfind(L"www.",0)==0)host.erase(0,4);
    return host;
}
bool addSource(Config& c,const wstring& address){
    if(address==houseList){c.houseOn=true;return true;}
    for(auto& source:c.sources)if(source.address==address){source.on=true;return true;}
    if(!suggestedSource(address) && size_t(std::count_if(c.sources.begin(),c.sources.end(),
        [](const PostSource& s){return !suggestedSource(s.address);}))>=maxSources)return false;
    c.sources.push_back({address,true});
    return true;
}
SourceReply fetchSource(wstring address){
    SourceReply reply;
    auto& out=reply.posts;
    if(address.rfind(L"https://",0)!=0){out=fetchXList(address);reply.answered=!out.empty();return reply;}
    const auto name=sourceName(address);
    // The feed was chosen by name, so nothing is held back for its language.
    // A week of it: some of these write a few times a week.
    auto read=fetchWire(address,true,true);
    reply.answered=read.answered;
    for(auto& story:read.stories)
        out.push_back({story.utc,name,std::move(story.title),std::move(story.link)});
    std::stable_sort(out.begin(),out.end(),[](const WirePost& a,const WirePost& b){return a.utc>b.utc;});
    if(out.size()>40)out.resize(40);
    return reply;
}
vector<WirePost> fetchLiveReports(){
    vector<WirePost> out;
    for(auto& story:fetchWire(L"https://monitor-the-situation.com/api/headlines.xml",false).stories)
        out.push_back({story.utc,L"Monitor the Situation",std::move(story.title),std::move(story.link)});
    std::stable_sort(out.begin(),out.end(),[](const WirePost& a,const WirePost& b){return a.utc>b.utc;});
    if(out.size()>80)out.resize(80);
    return out;
}
// What people bet on, as a measure of what they expect. Read only.
vector<WireOdds> readOdds(const string& text,int group){
    using namespace reports;
    vector<WireOdds> out;
    auto root=json(text);
    for(auto& event:arr(root)){
        WireOdds o;o.groups=group;
        for(auto& m:arr(at(event,"markets"))){
            if(at(m,"closed").is<bool>() && at(m,"closed").get<bool>())continue;
            // The prices are a list written as text. The first is Yes.
            auto prices=str(m,"outcomePrices");
            auto start=prices.find_first_of(L"0123456789");
            if(start==wstring::npos)continue;
            WireChoice c;
            c.chance=wcstod(prices.c_str()+start,nullptr);
            // With hardly any offers the price is only the middle of a wide gap.
            if(!(c.chance>=.005 && c.chance<=.995) || num(m,"spread",0)>.15)continue;
            c.name=clean(str(m,"groupItemTitle"),60);
            c.move=std::clamp(num(m,"oneDayPriceChange",0),-1.,1.);
            c.week=std::clamp(num(m,"oneWeekPriceChange",0),-1.,1.);
            c.volume=num(m,"volume24hr",0);
            c.order=wcstod(str(m,"groupItemThreshold").c_str(),nullptr);
            auto tokens=str(m,"clobTokenIds");
            auto from=tokens.find_first_of(L"0123456789");
            if(from!=wstring::npos)c.token=tokens.substr(from,tokens.find_first_not_of(L"0123456789",from)-from);
            o.choices.push_back(std::move(c));
        }
        if(o.choices.empty())continue;
        o.question=clean(str(event,"title"),140);o.volume=num(event,"volume24hr",0);
        o.closes=iso(str(event,"endDate"));
        auto slug=str(event,"slug");
        if(o.question.empty() || slug.empty() || slug.find_first_not_of(L"abcdefghijklmnopqrstuvwxyz0123456789-")!=wstring::npos)continue;
        o.link=L"https://polymarket.com/event/"+slug;
        const bool dates=o.question.find(L"...?")!=wstring::npos || o.question.find(L"…?")!=wstring::npos;
        std::stable_sort(o.choices.begin(),o.choices.end(),[&](const WireChoice& a,const WireChoice& b){return dates?a.order<b.order:a.chance>b.chance;});
        if(dates)for(size_t i=1;i<o.choices.size();++i)if(o.choices[i].volume>o.best().volume)o.lead=i;
        out.push_back(std::move(o));
    }
    return out;
}
vector<WireOdds> fetchOdds(string (*get)(const wchar_t*,const wstring&)){
    if(!get)get=downloadFeed;
    vector<WireOdds> out;
    const std::pair<const wchar_t*,int> tags[]{{L"geopolitics",WireOdds::War},{L"politics",WireOdds::Politics},{L"economy",WireOdds::Economy},
        {L"tech",WireOdds::Tech},{L"crypto",WireOdds::Crypto},{L"science",WireOdds::Science},{L"pop-culture",WireOdds::Culture}};
    for(auto [tag,group]:tags){
        const auto path=wstring(L"/events?limit=20&active=true&closed=false&order=volume24hr&ascending=false&tag_slug=")+tag;
        // One subject failing leaves the others.
        try{
            for(auto& o:readOdds(get(L"gamma-api.polymarket.com",path),group)){
                auto same=std::find_if(out.begin(),out.end(),[&](const WireOdds& x){return x.link==o.link;});
                if(same==out.end())out.push_back(std::move(o));else same->groups|=group;
            }
        }catch(...){}
    }
    std::stable_sort(out.begin(),out.end(),[](const WireOdds& a,const WireOdds& b){return a.volume>b.volume;});
    return out;
}
vector<int> oddsTurns(const vector<WireOdds>& odds,const vector<int>& list,int each){
    vector<int> out;
    std::set<int> used;
    // A settled question has nothing left to show.
    auto open=[&](int i){const double c=odds[i].best().chance;return c>=.03 && c<=.97;};
    for(int round=0;round<each;++round)for(int g=0;g<WireOdds::groupCount;++g)
        for(int i:list)if((odds[i].groups&(1<<g)) && open(i) && used.insert(i).second){out.push_back(i);break;}
    return out;
}
vector<WireOdds> fetchOddsBoard(string (*get)(const wchar_t*,const wstring&),int each){
    if(!get)get=downloadFeed;
    const auto all=fetchOdds(get);
    vector<int> list;for(int i=0;i<int(all.size());++i)list.push_back(i);
    vector<WireOdds> out;
    for(int i:oddsTurns(all,list,each)){
        auto o=all[size_t(i)];
        const auto token=o.best().token;
        // One chart failing leaves the question without it.
        if(!token.empty())try{
            o.line=readOddsLine(get(L"data-api.polymarket.com",L"/v2/prices-history?interval=1w&bucket_seconds=7200&token_id="+token));
        }catch(...){}
        out.push_back(std::move(o));
    }
    return out;
}
OddsLine readOddsLine(const string& text){
    using namespace reports;
    OddsLine out;
    auto root=json(text);
    for(auto& p:arr(at(root,"data"))){
        const double v=num(p,"price",-1),t=num(p,"timestamp",0);
        if(v>=0 && v<=1 && t>0){out.price.push_back(v);out.when.push_back(Tick(t)+11644473600ull);}
    }
    // Should the service send finer steps than asked for, thin them out.
    if(out.price.size()>200){
        OddsLine few;
        for(int i=0;i<168;++i){
            const size_t from=size_t(i)*(out.price.size()-1)/167;
            few.price.push_back(out.price[from]);few.when.push_back(out.when[from]);
        }
        out=std::move(few);
    }
    return out;
}
std::map<wstring,OddsLine> fetchOddsLines(vector<wstring> tokens){
    std::map<wstring,OddsLine> out;
    for(const auto& token:tokens){
        // One chart that cannot be had must not cost the others theirs.
        try{
            auto line=readOddsLine(downloadFeed(L"data-api.polymarket.com",L"/v2/prices-history?interval=1w&bucket_seconds=7200&token_id="+token));
            if(line.price.size()>2)out[token]=std::move(line);
        }catch(...){}
    }
    return out;
}
#include "trend-places.inc"
wstring trendCountry(const Config& c){
    // Searched places carry their country as the last two letters: ", Tel Aviv, IL".
    const auto& r=c.place.region;
    if(r.size()>=4 && r[r.size()-4]==L',' && iswupper(r[r.size()-2]) && iswupper(r[r.size()-1]))return r.substr(r.size()-2);
    return L"US";
}
vector<WireSearch> readTrends(const std::string& xml){
    using namespace reports;
    vector<WireSearch> out;
    auto plain=[](wstring s){
        for(size_t at=s.find(L'&');at!=wstring::npos;at=s.find(L'&',at+1)){
            const auto end=s.find(L';',at);
            if(end==wstring::npos || end-at>10)continue;
            const auto name=s.substr(at+1,end-at-1);
            wchar_t ch=name==L"amp"?L'&':name==L"lt"?L'<':name==L"gt"?L'>':name==L"quot"?L'"':name==L"apos"?L'\'':0;
            if(!ch && name.size()>1 && name[0]==L'#'){
                const long code=name[1]==L'x'?wcstol(name.c_str()+2,nullptr,16):wcstol(name.c_str()+1,nullptr,10);
                if(code>31 && code<0xD800)ch=wchar_t(code);
            }
            if(ch)s.replace(at,end-at+1,1,ch);
        }
        return s;
    };
    auto field=[&](const std::string& block,const char* tag){
        const auto open="<"+std::string(tag)+">",close="</"+std::string(tag)+">";
        const auto a=block.find(open);
        if(a==std::string::npos)return wstring{};
        const auto b=block.find(close,a+open.size());
        if(b==std::string::npos || b-a>4096)return wstring{};
        // Not fromBytes: headlines in other alphabets run past its short limit.
        const auto from=a+open.size();
        wstring wide(b-from,0);
        wide.resize(size_t(std::max(0,MultiByteToWideChar(CP_UTF8,0,block.data()+from,int(b-from),&wide[0],int(wide.size())))));
        return plain(wide);
    };
    for(size_t at=xml.find("<item>");at!=std::string::npos && out.size()<25;at=xml.find("<item>",at+6)){
        const auto end=xml.find("</item>",at);
        if(end==std::string::npos)break;
        const auto block=xml.substr(at,end-at);
        const auto term=field(block,"title");
        if(term.empty())continue;
        auto link=field(block,"ht:news_item_url");
        if(!reportUrl(link))link.clear();
        out.push_back({clean(term,80),clean(field(block,"ht:approx_traffic"),12),
                       clean(field(block,"ht:news_item_title"),160),clean(field(block,"ht:news_item_source"),40),link});
    }
    return out;
}
vector<WireSearch> fetchTrends(wstring country){
    if(country.size()!=2 || !iswupper(country[0]) || !iswupper(country[1]))return {};
    return readTrends(downloadFeed(L"trends.google.com",L"/trending/rss?geo="+country));
}
wstring productName(const wstring& vendor,const wstring& product){
    const bool repeated=!vendor.empty() && product.compare(0,vendor.size(),vendor)==0 &&
        (product.size()==vendor.size() || product[vendor.size()]==L' ');
    return repeated?product:vendor+L" "+product;
}
vector<WireNotice> readAirports(const std::string& xml,Tick utc){
    using namespace reports;
    vector<WireNotice> out;
    auto field=[&](size_t from,size_t to,const char* tag){
        const auto open="<"+string(tag)+">",close="</"+string(tag)+">";
        auto a=xml.find(open,from);
        if(a==string::npos || a>=to)return wstring{};
        a+=open.size();
        auto b=xml.find(close,a);
        return b==string::npos || b>to?wstring{}:fromBytes(xml.substr(a,b-a));
    };
    // Delay programs and ground stops. Airspace flow programs name no airport, and
    // the "closures" list is mostly partial restrictions, so both are left out.
    for(auto [tag,what]:{std::pair{"Program",L"ground stop"},{"Ground_Delay",L"ground delay"}}){
        const auto open="<"+string(tag)+">",close="</"+string(tag)+">";
        for(size_t at=xml.find(open);at!=string::npos && out.size()<3;at=xml.find(open,at+open.size())){
            const auto end=xml.find(close,at);
            if(end==string::npos)break;
            const auto airport=field(at,end,"ARPT"),reason=field(at,end,"Reason"),average=field(at,end,"Avg");
            if(airport.size()<3 || airport.size()>4)continue;
            auto name=airport+L" "+what;
            if(!average.empty())name+=L", "+average+L" average";
            else if(!reason.empty())name+=L" · "+reason;
            out.push_back({utc,false,0,clean(name,110),L"https://nasstatus.faa.gov/",L"AIRPORT"});
        }
    }
    return out;
}
vector<WireNotice> readStorms(const std::string& body,Tick utc){
    using namespace reports;
    vector<WireNotice> out;
    const auto root=json(body);
    for(auto& storm:arr(at(root,"activeStorms"))){
        const auto name=str(storm,"name");
        if(name.empty())continue;
        const auto stamp=instant(str(storm,"lastUpdate"));
        auto line=str(storm,"classification")+L" "+name;
        if(auto wind=str(storm,"intensity");!wind.empty())line+=L" · "+wind+L" kt";
        out.push_back({stamp?stamp:utc,false,0,clean(line,90),L"https://www.nhc.noaa.gov/",L"STORM"});
    }
    return out;
}
vector<WireNotice> readOutbreaks(const std::string& body,Tick utc){
    using namespace reports;
    vector<WireNotice> out;
    const auto root=json(body);
    for(auto& item:arr(at(root,"value"))){
        const auto name=str(item,"Title"),path=str(item,"ItemDefaultUrl");
        const auto stamp=instant(str(item,"PublicationDate"));
        if(name.empty() || path.size()<2 || path[0]!=L'/' || !stamp || stamp+45*86400<utc || stamp>utc+86400)continue;
        out.push_back({stamp,false,0,clean(name,110),L"https://www.who.int/emergencies/disease-outbreak-news/item"+path,L"OUTBREAK"});
    }
    return out;
}
vector<WireNotice> readRoutes(const std::string& body,const wstring& country,const wstring& code,Tick utc){
    using namespace reports;
    const auto root=json(body);
    vector<double> days;
    for(auto& day:arr(at(at(root,"data"),"stats"))){
        const auto routes=num(day,"v4_prefixes_ris",-1);
        if(routes>=0)days.push_back(routes);
    }
    if(days.size()<5)return {};
    const double now=days.back();
    days.pop_back();
    std::nth_element(days.begin(),days.begin()+days.size()/2,days.end());
    const double usual=days[days.size()/2];
    if(usual<20 || now>usual*.9)return {};
    return {{utc,false,0,format(L"%ls internet routes down %.0f%% on the week",country.c_str(),100*(1-now/usual)),
        L"https://stat.ripe.net/"+code,L"INTERNET"}};
}
// New OFAC actions, as the Federal Register prints them.
vector<WireNotice> readSanctions(const std::string& body){
    using namespace reports;
    const auto root=json(body);
    vector<WireNotice> out;
    for(auto& row:arr(at(root,"results"))){
        const auto day=str(row,"publication_date"),title=clean(str(row,"title"),140),link=str(row,"html_url");
        const auto when=instant(day+L"T12:00:00Z");
        if(!when || title.empty() || link.rfind(L"https://www.federalregister.gov/",0)!=0)continue;
        out.push_back({when,false,0,L"Treasury: "+title,link,L"SANCTIONS"});
        if(out.size()==5)break;
    }
    return out;
}
// OONI volunteers test which websites a country's networks block. "Confirmed"
// means a known block page was seen; anything merely odd is not counted.
vector<WireNotice> readCensorship(const std::string& body,const wstring& country,const wstring& code,Tick utc){
    using namespace reports;
    const auto root=json(body);
    double tests=0,blocked=0;
    for(auto& row:arr(at(root,"result"))){
        tests+=std::max(0.,num(row,"measurement_count",0));
        blocked+=std::max(0.,num(row,"confirmed_count",0));
    }
    if(tests<500 || blocked>tests || blocked<tests*.02)return {};
    return {{utc,false,0,format(L"%ls: %.0f%% of website tests confirmed blocked this week",country.c_str(),100*blocked/tests),
        L"https://explorer.ooni.org/country/"+code,L"CENSORSHIP"}};
}
WireAgenda fetchAgenda(){
    using namespace reports;
    WireAgenda out;
    const auto utc=utcSeconds();
    const auto week=json(downloadFeed(L"nfs.faireconomy.media",L"/ff_calendar_thisweek.json"));
    for(auto& e:arr(week)){
        auto impact=str(e,"impact"),place=str(e,"country");
        const bool high=impact==L"High";
        if(!high && !(place==L"USD" && impact==L"Medium"))continue;
        WireEvent event{instant(str(e,"date")),place,clean(str(e,"title"),90),clean(str(e,"forecast"),16),clean(str(e,"previous"),16),high};
        if(event.utc && !event.name.empty())out.events.push_back(std::move(event));
    }
    std::stable_sort(out.events.begin(),out.events.end(),[](auto& a,auto& b){return a.utc<b.utc;});
    // Both lists below are long. Only the newest entries matter, so look for
    // them in the text instead of building everything in memory.
    auto between=[](const string& s,size_t from,size_t to,const char* a,const char* b){
        auto start=s.find(a,from);
        if(start==string::npos || start>=to)return wstring{};
        start+=strlen(a);
        auto end=s.find(b,start);
        return end==string::npos || end>to?wstring{}:fromBytes(s.substr(start,end-start));
    };
    {
        const auto body=downloadFeed(L"travel.state.gov",L"/_res/rss/TAsTWs.xml");
        for(size_t at=body.find("<item>");at!=string::npos;){
            const auto next=body.find("<item>",at+6),end=next==string::npos?body.size():next;
            WireNotice n;
            auto name=between(body,at,end,"<title>","</title>");
            auto level=name.find(L"Level ");
            if(level!=wstring::npos && level+6<name.size())n.level=name[level+6]-L'0';
            auto day=between(body,at,end,"<pubDate>","</pubDate>");
            while(!day.empty() && iswspace(day.back()))day.pop_back();
            n.utc=localRss::published(day.size()<20?day+L" 12:00:00 GMT":day);
            n.link=between(body,at,end,"<link>","</link>");
            auto cut=name.find(L" - Level");
            n.name=clean(cut==wstring::npos?name:name.substr(0,cut),60);
            if(n.level>=1 && n.level<=4 && n.utc && n.utc+45*86400>utc && n.utc<utc+86400 && reportUrl(n.link))out.notices.push_back(std::move(n));
            at=next;
        }
    }
    {
        const auto body=downloadFeed(L"www.cisa.gov",L"/sites/default/files/feeds/known_exploited_vulnerabilities.json");
        int kept=0;
        for(size_t at=body.find("\"cveID\"");at!=string::npos && kept<16;++kept){
            const auto next=body.find("\"cveID\"",at+7),end=next==string::npos?body.size():next;
            WireNotice n;n.cyber=true;
            auto field=[&](const char* key){
                auto k=body.find(key,at);
                return k==string::npos || k>=end?wstring{}:between(body,k+strlen(key),end,"\"","\"");
            };
            auto id=field("\"cveID\":");
            n.name=clean(productName(field("\"vendorProject\":"),field("\"product\":")),70);
            n.utc=instant(field("\"dateAdded\":"));
            n.link=L"https://nvd.nist.gov/vuln/detail/"+id;
            if(n.utc)n.utc+=43200;
            if(id.rfind(L"CVE-",0)==0 && id.size()<20 && n.utc && n.utc+45*86400>utc && reportUrl(n.link))out.notices.push_back(std::move(n));
            at=next;
        }
    }
    auto add=[&](vector<WireNotice> more){
        for(auto& n:more)if(reportUrl(n.link))out.notices.push_back(std::move(n));
    };
    add(readAirports(downloadFeed(L"nasstatus.faa.gov",L"/api/airport-status-information"),utc));
    add(readStorms(downloadFeed(L"www.nhc.noaa.gov",L"/CurrentStorms.json"),utc));
    add(readOutbreaks(downloadFeed(L"www.who.int",
        L"/api/news/diseaseoutbreaknews?$orderby=PublicationDate%20desc&$top=8&$select=Title,PublicationDate,ItemDefaultUrl"),utc));
    // Ten days of daily counts is a few kilobytes. Without a start it is megabytes.
    for(auto [code,country]:{std::pair{L"cu",L"Cuba"},{L"ir",L"Iran"},{L"ua",L"Ukraine"},{L"ru",L"Russia"},
            {L"tw",L"Taiwan"},{L"sd",L"Sudan"},{L"ve",L"Venezuela"}})
        add(readRoutes(downloadFeed(L"stat.ripe.net",format(L"/data/country-resource-stats/data.json?resource=%ls&resolution=1d&starttime=%llu",
            code,(unsigned long long)(utc-11644473600ull-864000))),country,code,utc));
    add(readSanctions(downloadFeed(L"www.federalregister.gov",
        L"/api/v1/documents.json?conditions%5Bagencies%5D%5B%5D=foreign-assets-control-office&order=newest&per_page=5"
        L"&fields%5B%5D=title&fields%5B%5D=publication_date&fields%5B%5D=html_url")));
    {
        const time_t end=time_t(utc-11644473600ull),start=end-7*86400;
        auto date=[](time_t t){
            std::tm day{};
#ifdef __APPLE__
            gmtime_r(&t,&day);
#else
            gmtime_s(&day,&t);
#endif
            return format(L"%04d-%02d-%02d",day.tm_year+1900,day.tm_mon+1,day.tm_mday);
        };
        for(auto [code,country]:{std::pair{L"IR",L"Iran"},{L"CN",L"China"},{L"RU",L"Russia"},{L"CU",L"Cuba"},
                {L"VE",L"Venezuela"},{L"SD",L"Sudan"}})
            add(readCensorship(downloadFeed(L"api.ooni.io",format(L"/api/v1/aggregation?probe_cc=%ls&test_name=web_connectivity&since=%ls&until=%ls&axis_x=probe_cc",
                code,date(start).c_str(),date(end).c_str())),country,code,utc));
    }
    std::stable_sort(out.notices.begin(),out.notices.end(),[](auto& a,auto& b){return a.utc>b.utc;});
    return out;
}
vector<WireGate> fetchGates(){
    using namespace reports;
    const auto host=L"services9.arcgis.com";
    const wstring base=L"/weJ1QsnbMYJlCHdG/arcgis/rest/services/Daily_Chokepoints_Data/FeatureServer/0/query"
        L"?where=1%3D1&outFields=date,portid,portname,n_total,n_tanker&orderByFields=date%20DESC&resultRecordCount=868&returnGeometry=false&f=json";
    auto root=json(downloadFeed(host,base));
    std::map<wstring,WireGate> found;
    const auto utc=utcSeconds();
    for(auto& row:arr(at(root,"features"))){
        auto& r=at(row,"attributes");
        auto stamp=instant(str(r,"date"));
        if(!stamp){
            // The service has also sent milliseconds since 1970.
            auto ms=num(r,"date",0);
            if(ms>0)stamp=Tick(ms/1000+11644473600.);
        }
        auto total=num(r,"n_total",-1);
        if(!stamp || stamp>utc || !(total>=0))continue;
        auto& gate=found[str(r,"portid")];
        if(gate.name.empty()){
            gate.name=str(r,"portname");gate.day=stamp;gate.total=total;gate.tankers=std::max(0.,num(r,"n_tanker",0));
        }
        gate.days.push_back(total);
    }
    vector<WireGate> out;
    for(auto& [id,gate]:found){
        if(gate.name.empty() || gate.days.size()<2)continue;
        double sum=0;int n=0;
        for(size_t i=1;i<gate.days.size() && i<=7;++i){sum+=gate.days[i];++n;}
        gate.mean=sum/n;
        std::reverse(gate.days.begin(),gate.days.end());
        out.push_back(std::move(gate));
    }
    return out;
}
vector<WireCraft> fetchMilitary(){
    using namespace reports;
    vector<WireCraft> out;
    // adsb.lol allows so many requests a day. Past that, adsb.fi answers the same way.
    std::string reply;bool backup=false;
    try{reply=downloadFeed(L"api.adsb.lol",L"/v2/mil");auto first=json(reply);if(arr(at(first,"ac")).empty())reply.clear();}
    catch(...){reply.clear();}
    if(reply.empty()){reply=downloadFeed(L"opendata.adsb.fi",L"/api/v2/mil");backup=true;}
    auto root=json(reply);
    for(auto& row:arr(at(root,"ac"))){
        WireCraft a;
        a.lat=num(row,"lat",999);a.lon=num(row,"lon",999);
        if(!(std::abs(a.lat)<=90 && std::abs(a.lon)<=180) || num(row,"seen_pos",0)>300)continue;
        a.type=str(row,"t");a.call=str(row,"flight");
        a.call.erase(std::remove(a.call.begin(),a.call.end(),L'@'),a.call.end()); // Filler
        while(!a.call.empty() && a.call.back()==L' ')a.call.pop_back();
        if(a.call.empty())a.call=str(row,"r");
        auto height=num(row,"alt_baro",0),speed=num(row,"gs",0);
        if(height>0 && height<100000)a.feet=int(height);
        if(speed>0 && speed<3000)a.knots=int(speed);
        a.backup=backup;
        a.heading=num(row,"track",-1);
        Flight kind;kind.typeCode=a.type;kind.category=str(row,"category");kind.classify();
        a.glyph=kind.glyph;
        out.push_back(std::move(a));
    }
    return out;
}
vector<WireQuote> fetchQuotes(){
    using namespace reports;
    vector<WireQuote> out;
    auto root=json(downloadFeed(L"query1.finance.yahoo.com",
        L"/v7/finance/spark?symbols=%5EGSPC,%5EDJI,%5EIXIC,%5EVIX,%5ETNX,CL%3DF,BZ%3DF,NG%3DF,GC%3DF,DX-Y.NYB,LMT,RTX,NOC,GD&range=1d&interval=30m"));
    for(auto& row:arr(at(at(root,"spark"),"result"))){
        auto& reply=nth(at(row,"response"),0);
        auto& meta=at(reply,"meta");
        WireQuote q;q.symbol=str(row,"symbol");
        q.price=num(meta,"regularMarketPrice",0);
        auto before=num(meta,"chartPreviousClose",0);
        if(!(q.price>0) || !(before>0))continue;
        q.change=100*(q.price/before-1);
        for(auto& v:arr(at(nth(at(at(reply,"indicators"),"quote"),0),"close")))if(val(v)>0)q.line.push_back(val(v));
        out.push_back(std::move(q));
    }
    for(auto [symbol,path]:{std::pair{L"BTC",L"/products/BTC-USD/stats"},{L"ETH",L"/products/ETH-USD/stats"},{L"SOL",L"/products/SOL-USD/stats"}}){
        auto stats=json(downloadFeed(L"api.exchange.coinbase.com",path));
        auto read=[&](const char* key){return std::wcstod(str(stats,key).c_str(),nullptr);};
        WireQuote q;q.symbol=symbol;q.price=read("last");
        const double open=read("open");
        if(q.price>0 && open>0){q.change=100*(q.price/open-1);out.push_back(std::move(q));}
    }
    return out;
}
