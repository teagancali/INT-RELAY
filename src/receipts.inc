// Included by instruments.cpp. Only constant labels, byte counts and the
// arrival time cross the worker boundary. Never store a URL or response.
namespace {
struct FeedLabel {const wchar_t *host,*match,*provider,*topic;};
constexpr FeedLabel feeds[]{
    {L"www.japantimes.co.jp",L"/feed/",L"The Japan Times",L"Local news"},
    {L"www.tokyoreporter.com",L"/feed/",L"Tokyo Reporter",L"Local news"},
    {L"news.google.com",L"/rss/search",L"Google News RSS",L"Google News"},
    {L"www.fox4news.com",L"/rss/",L"FOX 4",L"Local news"},
    {L"www.wfaa.com",L"/feeds/",L"WFAA",L"Local news"},
    {L"www.nbcdfw.com",L"/news/",L"NBC 5",L"Local news"},
    {L"www.cbsnews.com",L"/texas/",L"CBS News Texas",L"Local news"},
    {L"dallasexpress.com",L"/feed/",L"Dallas Express",L"Local news"},
    {L"www.bleepingcomputer.com",L"/feed/",L"BleepingComputer",L"Cyber incidents"},
    {L"feeds.feedburner.com",L"/TheHackersNews",L"The Hacker News",L"Cyber incidents"},
    {L"therecord.media",L"/feed",L"The Record",L"Cyber incidents"},
    {L"www.securityweek.com",L"/feed/",L"SecurityWeek",L"Cyber incidents"},
    {L"cyberscoop.com",L"/feed/",L"CyberScoop",L"Cyber incidents"},
    {L"abc7ny.com",L"/feed/",L"ABC7 NY",L"Local news"},
    {L"pix11.com",L"/news/",L"PIX11",L"Local news"},
    {L"abc7.com",L"/feed/",L"ABC7",L"Local news"},
    {L"abc30.com",L"/feed/",L"ABC30",L"Local news"},
    {L"www.mariposagazette.com",L"/feed/",L"Mariposa Gazette",L"Local news"},
    {L"sierranewsonline.com",L"/feed/",L"Sierra News Online",L"Local news"},
    {L"ktla.com",L"/news/",L"KTLA",L"Local news"},
    {L"www.latimes.com",L"/local/",L"LA Times",L"Local news"},
    {L"fox5sandiego.com",L"/news/",L"FOX 5",L"Local news"},
    {L"www.10news.com",L"/news/",L"10News",L"Local news"},
    {L"api.fairgazette.com",L"within",L"FairGazette",L"Local news"},
    {L"api.fairgazette.com",L"conflict",L"FairGazette",L"Conflict reports"},
    {L"api.fairgazette.com",L"cybersecurity",L"FairGazette",L"Cyber incidents"},
    {L"api.fairgazette.com",L"",L"FairGazette",L"World headlines"},
    {L"www.gdacs.org",L"",L"GDACS",L"Global disasters"},
    {L"api.worldbank.org",L"",L"World Bank",L"National economies"},
    {L"services9.arcgis.com",L"hokepoints",L"IMF PortWatch",L"Maritime chokepoints"},
    {L"eonet.gsfc.nasa.gov",L"",L"NASA EONET",L"Natural events"},
    {L"cwwp2.dot.ca.gov",L"",L"Caltrans",L"Traffic cams"},
    {L"api.open511.gov.bc.ca",L"",L"DriveBC",L"Highway incidents"},
    {L"api.adsbdb.com",L"",L"ADSBdb",L"Aircraft details"},
    {L"www.wikidata.org",L"",L"Wikidata",L"Map"},
    {L"ais.openwaters.io",L"/v1/vessels/",L"Open Waters",L"Ship details"},
    {L"api.adsb.lol",L"",L"adsb.lol",L"Flight grid"},
    {L"gamma-api.polymarket.com",L"",L"Polymarket",L"Prediction odds"},
    {L"nfs.faireconomy.media",L"",L"Forex Factory",L"Economic calendar"},
    {L"travel.state.gov",L"",L"State Dept",L"Travel warnings"},
    {L"nasstatus.faa.gov",L"",L"FAA",L"Airport delays"},
    {L"www.nhc.noaa.gov",L"",L"NHC",L"Tropical storms"},
    {L"www.who.int",L"",L"WHO",L"Disease outbreaks"},
    {L"stat.ripe.net",L"",L"RIPEstat",L"Internet routes"},
    {L"www.federalregister.gov",L"",L"Federal Register",L"OFAC sanctions actions"},
    {L"api.ooni.io",L"",L"OONI",L"Censorship tests"},
    {L"www.cisa.gov",L"",L"CISA",L"Exploited flaws"},
    {L"query1.finance.yahoo.com",L"",L"Yahoo",L"Market prices"},
    {L"api.exchange.coinbase.com",L"",L"Coinbase",L"Crypto prices"},
    {L"api.adsb.lol",L"/v2/mil",L"adsb.lol",L"Military flights"},
    {L"opendata.adsb.fi",L"",L"adsb.fi",L"Military flights"},
    {L"opensky-network.org",L"",L"OpenSky",L"World flights"},
    {L"feeds.npr.org",L"",L"NPR",L"National headlines"},
    {L"www.cbsnews.com",L"/latest/rss/us",L"CBS News",L"National headlines"},
    {L"abcnews.go.com",L"",L"ABC News",L"National headlines"},
    {L"moxie.foxnews.com",L"",L"Fox News",L"National headlines"},
    {L"feeds.nbcnews.com",L"",L"NBC News",L"National headlines"},
    {L"www.adsb.lol",L"",L"adsb.lol",L"World flights"},
    {L"gibs.earthdata.nasa.gov",L"",L"NASA GIBS",L"Satellite picture"},
    {L"frontierawatch.com",L"",L"FrontieraWatch",L"World GPS interference"},
    {L"ais.openwaters.io",L"",L"OpenWaters",L"Marine traffic"},
    {L"celestrak.org",L"",L"CelesTrak",L"Satellites"},
    {L"ll.thespacedevs.com",L"",L"Space Devs",L"Rocket launches"},
    {L"lldev.thespacedevs.com",L"",L"Space Devs",L"Rocket launches"},
    {L"api.ipify.org",L"",L"ipify",L"Public IP"},
    {L"api6.ipify.org",L"",L"ipify",L"Public IP"},
    {L"api.open-meteo.com",L"cloud_cover",L"Open-Meteo",L"Cloud cover"},
    {L"api.open-meteo.com",L"pressure_msl",L"Open-Meteo",L"Air pressure"},
    {L"api.open-meteo.com",L"",L"Open-Meteo",L"Weather"},
    {L"air-quality-api.open-meteo.com",L"pm2_5",L"Open-Meteo",L"Air quality"},
    {L"air-quality-api.open-meteo.com",L"",L"Open-Meteo",L"Air pollution map"},
    {L"geocoding-api.open-meteo.com",L"",L"Open-Meteo",L"Location"},
    {L"data.gov.il",L"",L"data.gov.il",L"Location"},
    {L"nominatim.openstreetmap.org",L"",L"OpenStreetMap",L"Location"},
    {L"earthquake.usgs.gov",L"",L"USGS",L"Earthquakes"},
    {L"volcanoes.usgs.gov",L"",L"USGS",L"Volcanoes"},
    {L"www.hamqsl.com",L"",L"HamQSL",L"HF propagation"},
    {L"api.aprs.world",L"",L"APRS World",L"APRS traffic"},
    {L"APRS-IS",L"",L"APRS-IS",L"APRS traffic"},
    {L"services.swpc.noaa.gov",L"",L"NOAA SWPC",L"Solar activity"},
    {L"aviationweather.gov",L"/metar",L"NOAA AWC",L"Airport weather"},
    {L"aviationweather.gov",L"",L"NOAA AWC",L"Weather stations"},
    {L"services.arcgis.com",L"",L"CA DWR",L"Reservoirs"},
    {L"services1.arcgis.com",L"CellularTowers",L"HIFLD",L"Cell towers"},
    {L"services1.arcgis.com",L"",L"HIFLD",L"AM / FM radio"},
    {L"services3.arcgis.com",L"Perimeters",L"NIFC",L"Fire boundaries"},
    {L"services3.arcgis.com",L"",L"NIFC",L"Active fires"},
    {L"firms.modaps.eosdis.nasa.gov",L"",L"NASA FIRMS",L"Fire hotspots"},
    {L"api.wxalerts.org",L"",L"WxAlerts",L"Lightning"},
    {L"api.wildfiredata.dev",L"",L"Wildfire",L"Smoke"},
    {L"api.rainviewer.com",L"",L"RainViewer",L"Weather radar"},
    {L"tilecache.rainviewer.com",L"",L"RainViewer",L"Weather radar"},
    {L"www.ndbc.noaa.gov",L"",L"NOAA NDBC",L"Ocean buoys"},
    {L"api.tidesandcurrents.noaa.gov",L"",L"NOAA CO-OPS",L"Tides"},
    {L"api.weather.gov",L"",L"NWS",L"Weather alerts"},
    {L"www.imis.bfs.de",L"",L"BfS",L"Radiation"},
    {L"ssd-api.jpl.nasa.gov",L"",L"NASA JPL",L"Asteroids"},
    {L"ssd.jpl.nasa.gov",L"VECTORS",L"NASA JPL",L"Juno"},
    {L"ssd.jpl.nasa.gov",L"",L"NASA JPL",L"Voyager"},
    {L"naif.jpl.nasa.gov",L"",L"NASA NAIF",L"Juno"},
    {L"eyes.nasa.gov",L"",L"NASA JPL",L"Deep Space Network"},
    {L"sicto.si",L"",L"SIS",L"Reentries"},
    {L"api.ioda.inetintel.cc.gatech.edu",L"",L"IODA",L"Internet outages"},
    {L"www.submarinecablemap.com",L"",L"TeleGeog.",L"Subsea cables"},
    {L"www.caiso.com",L"fuelsource",L"CAISO",L"Generation mix"},
    {L"www.caiso.com",L"stats.txt",L"CAISO",L"Grid capacity"},
    {L"www.caiso.com",L"",L"CAISO",L"Grid load"},
    {L"api-v3.amtraker.com",L"",L"Amtraker",L"Trains"},
    {L"rata.digitraffic.fi",L"",L"Fintraffic",L"Trains"},
    {L"media.chp.ca.gov",L"",L"CHP",L"Highway incidents"},
    {L"tfr.faa.gov",L"",L"FAA",L"Flight restrictions"},
    {L"local",L"/api/ps",L"Ollama",L"Local inference"},
    {L"local",L"/prompt",L"ComfyUI",L"Local inference"},
    {L"local",L"/metrics",L"llama.cpp",L"Local inference"},
    {L"NUT",L"",L"NUT",L"UPS telemetry"},
};
struct Receipt {const FeedLabel* feed; Tick utc; size_t bytes;};
struct Inbox {
    std::array<Receipt,SessionLog::limit> items;
    uint64_t count=0,bytes=0;
};
std::mutex inboxMutex;
Inbox inbox;
}
void recordReceipt(std::wstring_view host,std::wstring_view path,size_t bytes){
    if(!bytes)return;
    for(auto& feed:feeds){
        if(host!=feed.host || (*feed.match && path.find(feed.match)==path.npos))continue;
        std::lock_guard lock(inboxMutex);
        inbox.items[inbox.count++%inbox.items.size()]={&feed,utcSeconds(),bytes};
        inbox.bytes+=bytes;
        return;
    }
}
void Instruments::note(wstring title,wstring text,Tick utc,Tick eventAt){
    auto& rows=events.entries;
    if(rows.size()==SessionLog::limit)rows.pop_back();
    rows.insert(rows.begin(),{std::move(title),std::move(text),utc,eventAt,0});
    logChanged=true;
}
void Instruments::collectReceipts(){
    Inbox batch;
    {
        std::lock_guard lock(inboxMutex);
        if(!inbox.count)return;
        batch=inbox;
        inbox.count=inbox.bytes=0;
    }
    events.responses+=batch.count;
    events.bytes+=batch.bytes;
    auto& rows=events.entries;
    auto start=batch.count>batch.items.size()?batch.count-batch.items.size():0;
    for(auto i=start;i<batch.count;++i){
        auto& receipt=batch.items[i%batch.items.size()];
        auto& feed=*receipt.feed;
        // A mosaic of radar tiles or a set of FAA schedules is one update.
        // Combine its receipts even if another worker finished between them.
        auto bytes=receipt.bytes;
        for(auto it=rows.begin();it!=rows.end();++it){
            if(receipt.utc>it->utc+5)break;
            if(it->bytes && it->utc<=receipt.utc && it->source==feed.provider && it->detail==feed.topic){
                bytes+=it->bytes;
                rows.erase(it);
                break;
            }
        }
        note(feed.provider,feed.topic,receipt.utc);
        rows.front().bytes=bytes;
    }
}
