// Custom build: breaking events. The headlines follow the night of 2 January 2027.
static int testBreaking(){
    using namespace breaking;
    // A reply longer than a headline keeps its end and its lines.
    {
        const std::string long_(300,'x');
        const auto brief=ai::readBrief(ai::replyText("- "+long_+"\n- Second \xc3\xa9\n**CHANGE:** more\nWATCH: the strait\n"));
        CHECK(brief.lines.size()==2 && brief.lines[0].size()==258 && brief.lines[1]==L"Second \u00e9");
        CHECK(brief.change==L"more" && brief.watch==L"the strait");
    }
    CHECK(tag(L"US and Israel launch new strikes on Iran").kinds&(1u<<breaking::Strike));
    CHECK(tag(L"US and Israel launch new strikes on Iran").theatre==0);
    CHECK(tag(L"Iran fires missiles at Israel").kinds&(1u<<breaking::Launch));
    CHECK(tag(L"Sirens sound across Tel Aviv").kinds&(1u<<breaking::Launch));
    CHECK(tag(L"Israel closes its airspace to all flights").kinds&(1u<<breaking::Closure));
    CHECK(tag(L"Iran's Supreme Leader killed, state media says").kinds&(1u<<breaking::Leader));
    CHECK(tag(L"Internet blackout across Iran").kinds&(1u<<breaking::Blackout));
    // Other uses of the same words, and looking back.
    CHECK(!tag(L"Israel port workers strike over pay").kinds);
    CHECK(!tag(L"Israel and Hamas strike a deal").kinds);
    CHECK(!tag(L"Earthquake strikes western Iran").kinds);
    CHECK(!tag(L"How the strikes on Iran could unfold").kinds);
    CHECK(!tag(L"One year after the attack on Israel").kinds);
    CHECK(!tag(L"Russia tests a new missile").kinds);
    CHECK(tag(L"JetBlue jet lands with nose gear collapsed").theatre<0);
    CHECK(voice(L"CNBC World")==voice(L"CNBC") && voice(L"NYT Front")==voice(L"NY Times") && voice(L"Kyiv Post")!=voice(L"Kyiv Indep"));

    const unsigned long long now=13000000000ull;
    auto line=[&](const wchar_t* outlet,const wchar_t* title,unsigned long long minutes){
        return Headline{outlet,title,wstring(L"https://example.com/")+outlet+std::to_wstring(minutes),now-minutes*60};
    };
    // Every outlet words it differently, and it still adds up.
    vector<Headline> night{
        line(L"BBC",L"US and Israel launch new strikes on Iran",40),
        line(L"Al Jazeera",L"Explosions heard in Tehran as attack begins",38),
        line(L"Guardian",L"Iran fires missiles at Israel",20),
        line(L"Sky News",L"Tel Aviv sirens as Iran launches barrage",18),
        line(L"France 24",L"Israel shuts airspace",15),
        line(L"NPR",L"Blasts rock Isfahan",12),
        line(L"CNBC",L"Drones intercepted over Iraq",10),
        line(L"Fox News",L"Israel closes airspace after Iran launches missiles",8),
        line(L"NY Times",L"Airlines cancel flights as Iran missile attack widens",5),
        line(L"NYT Front",L"Iran missile attack widens",4),
    };
    auto found=breaking::find(night,now,{});
    CHECK(found.size()==1 && found[0].level==breaking::Level::War && found[0].theatre==0);
    CHECK(found[0].outlets==9 && found[0].reports.size()==10 && found[0].reports.front().utc==now-240);
    // One outlet saying it over and over is still one.
    vector<Headline> loud;
    for(int i=0;i<12;++i)loud.push_back(line(L"BBC",L"Strikes hit Tehran",i+1));
    CHECK(breaking::find(loud,now,{}).empty());
    // A place that is struck every day needs more than its ordinary day.
    vector<Headline> usual;
    const wchar_t* who[]{L"BBC",L"Guardian",L"Sky News",L"France 24",L"NPR"};
    for(int hour=3;hour<24;++hour)for(int i=0;i<4;++i)usual.push_back(line(who[i],L"Russian strikes hit Ukraine",unsigned(hour*60+i+5)));
    for(int i=0;i<5;++i)usual.push_back(line(who[i],L"Russian strikes hit Ukraine",unsigned(i+5)));
    CHECK(breaking::find(usual,now,{}).empty());
    // Far more than that does count.
    const wchar_t* more[]{L"CNBC",L"Fox News",L"NY Times",L"Yonhap",L"SCMP"};
    for(int i=0;i<5;++i)usual.push_back(line(more[i],L"Russian strikes hit Ukraine",unsigned(i+20)));
    const auto surge=breaking::find(usual,now,{});
    CHECK(surge.size()==1 && surge[0].usual==4 && surge[0].outlets==10 && surge[0].level>=breaking::Level::Alert);
    // One country striking another is war, even before anything else follows.
    vector<Headline> opening{
        line(L"Guardian",L"US and Israel launch airstrikes against Iran",150),
        line(L"Mil Times",L"US, Israel launch new airstrikes against Iran",70),
        line(L"Defense News",L"US, Israel launch new airstrikes against Iran",70),
        line(L"BBC",L"Burnham urges alternative to Iran strikes by US",90),
        line(L"NPR",L"Explosions reported in Tehran",20),
    };
    const auto begun=breaking::find(opening,now,{});
    CHECK(begun.size()==1 && begun[0].level==breaking::Level::War && begun[0].outlets==5);
    // Kinds that are off stay quiet; the person's own words speak up anywhere.
    CHECK(breaking::find(night,now,{0,{}}).empty());
    vector<Headline> own{line(L"BBC",L"Pipeline sabotage reported",5),line(L"NPR",L"Sabotage suspected at plant",6)};
    const auto mine=breaking::find(own,now,{0,L"sabotage"});
    CHECK(mine.size()==1 && mine[0].level==breaking::Level::Alert && mine[0].theatre<0);
    // Emergencies at home: five national outlets, two local ones, or one urgent order.
    auto home=[&](const wchar_t* outlet,const wchar_t* title,int scope){auto h=line(outlet,title,10);h.scope=scope;return h;};
    vector<Headline> flood{
        home(L"NPR",L"Wildfire forces evacuations outside Boulder",1),home(L"CBS News",L"Boulder wildfire evacuations grow",1),
        home(L"ABC News",L"Thousands evacuate as Boulder wildfire spreads",1),home(L"Fox News",L"Colorado wildfire near Boulder prompts evacuations",1),
        home(L"NBC News",L"Boulder wildfire: evacuations ordered",1),home(L"Politico",L"Senate passes budget after long night",1)};
    const auto fire=breaking::find(flood,now,{});
    CHECK(fire.size()==1 && fire[0].theatre==breaking::national && fire[0].level==breaking::Level::Alert && fire[0].outlets==5);
    vector<Headline> town{home(L"Local 8",L"Evacuation order for Summerlin as brush fire nears",2)};
    const auto nearby=breaking::find(town,now,{});
    CHECK(nearby.size()==1 && nearby[0].theatre==breaking::local && nearby[0].level==breaking::Level::Alert);
    CHECK(breaking::find({home(L"Local 8",L"City council approves new park",2)},now,{}).empty());
    Memory quiet;
    CHECK(quiet.news(fire,now).size()==1 && quiet.news(fire,now+600).empty() && quiet.news(nearby,now+600).size()==1);
    // Said once, and again only when it gets worse.
    Memory memory;
    auto first=breaking::find(night,now,{});
    CHECK(memory.news(first,now).size()==1);
    CHECK(memory.news(first,now+60).empty());
    first[0].by[breaking::Leader]=4;
    CHECK(memory.news(first,now+120).empty()); // Not within half an hour of the last.
    CHECK(memory.news(first,now+2000).size()==1);
    CHECK(memory.news(first,now+2000+4*3600).size()==1); // Quiet for hours, so new again.

    CHECK(xListId(L"https://x.com/i/lists/1234567890123456789?s=20")==L"1234567890123456789");
    {
        ai::Brief talk;
        talk.lines={L"No verified event was reported in these posts [1]",L"Posts contain only opinions and jokes [2]"};
        talk.change=L"Only opinions in the posts [1]";
        ai::cite(talk,{L"first",L"second"});
        CHECK(talk.lines.size()==1 && talk.lines[0].find(L'@')==wstring::npos && talk.change.empty());
    }
    {
        // A day-old headline is past the last slot of the day: it once wrote over the memory next to it.
        const unsigned long long now=2000000000ULL;
        vector<breaking::Headline> old;
        for(int n=0;n<40;++n)old.push_back({L"Outlet "+std::to_wstring(n),L"Missile strikes hit Tehran, Iran",L"https://example.com/"+std::to_wstring(n),now-24*3600-n*80,0});
        CHECK(breaking::find(old,now,{~0u,{}}).empty());
    }
    {
        ai::Brief tail;
        tail.lines={L"Explosions heard [1]"};tail.watch=L"More strikes expected; none. [1]";
        ai::cite(tail,{L"first"});
        CHECK(tail.watch==L"More strikes expected.  @first");
    }
    {
        auto brief=ai::readBrief(L"- A bridge was hit [2].\n- An invented thing.\n- Sirens heard [1, 2] [9]\nCHANGE: New strikes [1].\nWATCH: none");
        ai::cite(brief,{L"first",L"Monitor the Situation"});
        CHECK(brief.lines.size()==2 && brief.lines[0]==L"A bridge was hit.  Monitor the Situation");
        CHECK(brief.lines[1]==L"Sirens heard.  @first, Monitor the Situation");
        CHECK(brief.change==L"New strikes.  @first" && brief.watch.empty());
        auto plain=ai::readBrief(L"- No numbers at all\nWATCH: Talks on Tuesday [40]");
        ai::cite(plain,{L"first"});
        CHECK(plain.lines.size()==1 && plain.lines[0]==L"No numbers at all." && plain.watch==L"Talks on Tuesday.");
    }
    {
        auto untidy=ai::readBrief(L"- Missiles were intercepted; [1]\nWATCH: Embassy threatened; number [1].");
        ai::cite(untidy,{L"first"});
        CHECK(untidy.lines[0]==L"Missiles were intercepted.  @first" && untidy.watch==L"Embassy threatened.  @first");
    }
    {
        auto muddle=ai::readBrief(L"WATCH: Retaliation expected [1]; none stated as threatened ; WATCH: New offensive requested [1].");
        ai::cite(muddle,{L"first"});
        CHECK(muddle.watch==L"New offensive requested.  @first");
    }
    {
        wstring why;
        CHECK(sourceAddress(L" https://x.com/i/lists/1234567890123456789?s=20 ")==L"1234567890123456789");
        CHECK(sourceAddress(L"example.com/feed")==L"https://example.com/feed" && sourceAddress(L"http://example.com/rss")==L"https://example.com/rss");
        CHECK(sourceAddress(L"@somebody",&why).empty() && !why.empty() && sourceAddress(L"https://x.com/somebody").empty() && sourceAddress(L"two words").empty());
        CHECK(sourceName(L"https://www.example.com/feed")==L"example.com" && sourceName(suggestedSources[0].address)==suggestedSources[0].name);
        Config c;
        for(int i=0;i<int(maxSources);++i)CHECK(addSource(c,format(L"https://example.com/%d",i)));
        CHECK(!addSource(c,L"https://example.com/more") && addSource(c,suggestedSources[0].address) && c.sources.back().on);c.sources.pop_back();
        CHECK( addSource(c,L"https://example.com/0") && c.sources.size()==maxSources);
    }
    {
        const wstring file=L"osintwire-test.json";
        SavedPosts saved;
        saved[L"123"]={1000,{{utcSeconds(),L"a",L"kept \u201cquoted\u201d",L"https://x.com/a/status/1",L"",false},{1,L"b",L"too old",L"",L"",false}}};
        savePosts(file,saved);
        const auto back=loadPosts(file);
        CHECK(back.size()==1 && back.at(L"123").read==1000 && back.at(L"123").posts.size()==1 && back.at(L"123").posts[0].text==L"kept \u201cquoted\u201d");
        DeleteFileW(file.c_str());
        CHECK(loadPosts(file).empty());
    }
    {
        // Fifteen minutes with two added lists: X answers no more than 30 reads.
        const vector<wstring> wanted{houseList,L"111",L"222",L"https://example.com/feed"};
        std::map<wstring,Tick> due,count;Tick xDue=0,lastRead=0,gap=1000;bool extra=false;
        int reads=0;
        for(Tick t=1000;t<1900;++t){
            const auto next=pickSource(wanted,due,xDue,extra,t);
            if(next.empty())continue;
            ++count[next];
            if(next.rfind(L"https://",0)!=0){
                ++reads;xDue=t+xSpacing;extra=next!=houseList;
                if(lastRead)gap=std::min(gap,t-lastRead);
                lastRead=t;
            }
            due[next]=t+(next==houseList?xSpacing:120);
        }
        CHECK(reads<=26 && reads>=25 && gap>=xSpacing);
        CHECK(count[houseList]>=11 && count[L"111"]>=5 && count[L"222"]>=5 && count[L"https://example.com/feed"]>=7);
    }
    CHECK(xListId(L"1234567890")==L"1234567890" && xListId(L"https://x.com/somebody").empty() && xListId(L"12 monkeys").empty());
    const auto posts=readXList(R"(<html><script id="__NEXT_DATA__" type="application/json">{"props":{"pageProps":{"timeline":{"entries":[
        {"content":{"tweet":{"id_str":"111","full_text":"Explosions over Amman https://t.co/abc123","created_at":"Sat Jan 02 01:24:00 +0000 2027","user":{"screen_name":"example_one"}}}},
        {"content":{"tweet":{"id_str":"bad id","full_text":"x","created_at":"Sat Jan 02 01:24:00 +0000 2027","user":{"screen_name":"example_two"}}}}
    ]}}}}</script></html>)");
    CHECK(posts.size()==1 && posts[0].account==L"example_one" && posts[0].text==L"Explosions over Amman" &&
          posts[0].link==L"https://x.com/example_one/status/111" && posts[0].utc);
    CHECK(readXList("<html>Rate limit exceeded</html>").empty());
    CHECK(breaking::subjects(L"Iranian navy closes the Strait of Hormuz") & breaking::subjects(L"Will Iran close Hormuz?"));
    CHECK(!(breaking::subjects(L"Interceptions over Tel Aviv") & breaking::subjects(L"Will Russia take Kyiv?")));
    CHECK(!breaking::subjects(L"Bitcoin above $200,000 this year?"));
    // Pictures come from the picture server or not at all, and codes are read.
    const auto shown=readXList(R"(<script id="__NEXT_DATA__" type="application/json">{"props":{"pageProps":{"timeline":{"entries":[
        {"content":{"tweet":{"id_str":"1","full_text":"Smoke &amp; fire \ud83d\udd25","created_at":"Sat Jan 02 01:24:00 +0000 2027","user":{"screen_name":"a"},
          "extended_entities":{"media":[{"type":"video","media_url_https":"https://pbs.twimg.com/amplify_video_thumb/1/img/x.jpg"}]}}}},
        {"content":{"tweet":{"id_str":"2","full_text":"Elsewhere","created_at":"Sat Jan 02 01:24:00 +0000 2027","user":{"screen_name":"b"},
          "entities":{"media":[{"type":"photo","media_url_https":"https://example.com/x.jpg"}]}}}}
    ]}}}}</script>)");
    CHECK(shown.size()==2 && shown[0].text==L"Smoke & fire" && shown[0].video && !shown[0].media.empty() && shown[1].media.empty());
    // The settings come back as they were saved, and old files get the alerts.
    CHECK(!Config{}.mute && Config{}.alertKinds==defaultKinds && Config{}.osint && !Config{}.situation && !Config{}.postSound && Config{}.houseOn && Config{}.sources.empty());
    return 0;
}
