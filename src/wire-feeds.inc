// Custom build: requests behind the News page. Included by feeds.cpp.
// Each one reads public headlines or data and never opens an article.
WireReply fetchWire(const wstring& url){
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
        if(!stamp || stamp>utc+900 || stamp+36*3600<utc || item.title.empty() || !reportUrl(item.link) ||
           !newsLanguage::english(item.title))continue;
        out.push_back({std::min(stamp,utc),clean(item.title,220),clean(item.description,520),item.link});
    }
    return reply;
}
// What people bet on, as a measure of what they expect. Read only.
vector<WireOdds> fetchOdds(){
    using namespace reports;
    vector<WireOdds> out;
    auto root=json(downloadFeed(L"gamma-api.polymarket.com",L"/events?limit=40&active=true&closed=false&order=volume24hr&ascending=false&tag_slug=geopolitics"));
    for(auto& event:arr(root)){
        WireOdds best;best.volume=-1;
        for(auto& m:arr(at(event,"markets"))){
            if(at(m,"closed").is<bool>() && at(m,"closed").get<bool>())continue;
            // The prices are a list written as text. The first is Yes.
            auto prices=str(m,"outcomePrices");
            auto start=prices.find_first_of(L"0123456789");
            if(start==wstring::npos)continue;
            const double chance=wcstod(prices.c_str()+start,nullptr),volume=num(m,"volume24hr",0);
            if(!(chance>=.005 && chance<=.995) || volume<=best.volume)continue;
            best.volume=volume;best.chance=chance;best.choice=clean(str(m,"groupItemTitle"),60);
            best.move=std::clamp(num(m,"oneDayPriceChange",0),-1.,1.);
        }
        if(best.volume<0)continue;
        best.question=clean(str(event,"title"),140);best.volume=num(event,"volume24hr",0);
        auto slug=str(event,"slug");
        if(best.question.empty() || slug.empty() || slug.find_first_not_of(L"abcdefghijklmnopqrstuvwxyz0123456789-")!=wstring::npos)continue;
        best.link=L"https://polymarket.com/event/"+slug;
        out.push_back(std::move(best));
    }
    return out;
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
            n.name=clean(field("\"vendorProject\":")+L" "+field("\"product\":"),70);
            n.utc=instant(field("\"dateAdded\":"));
            n.link=L"https://nvd.nist.gov/vuln/detail/"+id;
            if(n.utc)n.utc+=43200;
            if(id.rfind(L"CVE-",0)==0 && id.size()<20 && n.utc && n.utc+45*86400>utc && reportUrl(n.link))out.notices.push_back(std::move(n));
            at=next;
        }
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
    auto root=json(downloadFeed(L"api.adsb.lol",L"/v2/mil"));
    for(auto& row:arr(at(root,"ac"))){
        WireCraft a;
        a.lat=num(row,"lat",999);a.lon=num(row,"lon",999);
        if(!(std::abs(a.lat)<=90 && std::abs(a.lon)<=180) || num(row,"seen_pos",0)>300)continue;
        a.type=str(row,"t");a.call=str(row,"flight");
        while(!a.call.empty() && a.call.back()==L' ')a.call.pop_back();
        if(a.call.empty())a.call=str(row,"r");
        auto height=num(row,"alt_baro",0),speed=num(row,"gs",0);
        if(height>0 && height<100000)a.feet=int(height);
        if(speed>0 && speed<3000)a.knots=int(speed);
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
