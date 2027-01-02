// Custom build: US headlines for the National view of the map. Included by
// regional-feeds.inc. The feeds carry no coordinates, so a story gets a pin
// only when it names a city, a state or the federal government.
namespace nationalNews {
struct Spot {const wchar_t *key,*label;double lat,lon;};
// Longer names first, so Kansas City never lands in the middle of Kansas.
constexpr Spot cities[]{
    {L" OKLAHOMA CITY ",L"Oklahoma City",35.4676,-97.5164},{L" COLORADO SPRINGS ",L"Colorado Springs",38.8339,-104.8214},
    {L" SALT LAKE CITY ",L"Salt Lake City",40.7608,-111.8910},{L" SAN FRANCISCO ",L"San Francisco",37.7749,-122.4194},
    {L" VIRGINIA BEACH ",L"Virginia Beach",36.8529,-75.9780},{L" INDIANAPOLIS ",L"Indianapolis",39.7684,-86.1581},
    {L" JACKSONVILLE ",L"Jacksonville",30.3322,-81.6557},{L" PHILADELPHIA ",L"Philadelphia",39.9526,-75.1652},
    {L" NEW YORK CITY ",L"New York City",40.7128,-74.0060},{L" LOS ANGELES ",L"Los Angeles",34.0522,-118.2437},
    {L" ALBUQUERQUE ",L"Albuquerque",35.0844,-106.6504},{L" KANSAS CITY ",L"Kansas City",39.0997,-94.5786},
    {L" MINNEAPOLIS ",L"Minneapolis",44.9778,-93.2650},{L" NEW ORLEANS ",L"New Orleans",29.9511,-90.0715},
    {L" SAN ANTONIO ",L"San Antonio",29.4241,-98.4936},{L" SACRAMENTO ",L"Sacramento",38.5816,-121.4944},
    {L" PITTSBURGH ",L"Pittsburgh",40.4406,-79.9959},{L" FORT WORTH ",L"Fort Worth",32.7555,-97.3308},
    {L" CINCINNATI ",L"Cincinnati",39.1031,-84.5120},{L" LAS VEGAS ",L"Las Vegas",36.1699,-115.1398},
    {L" SAN DIEGO ",L"San Diego",32.7157,-117.1611},{L" ST LOUIS ",L"St. Louis",38.6270,-90.1994},
    {L" CHARLOTTE ",L"Charlotte",35.2271,-80.8431},{L" CLEVELAND ",L"Cleveland",41.4993,-81.6944},
    {L" MILWAUKEE ",L"Milwaukee",43.0389,-87.9065},{L" NASHVILLE ",L"Nashville",36.1627,-86.7816},
    {L" BALTIMORE ",L"Baltimore",39.2904,-76.6122},{L" LOUISVILLE ",L"Louisville",38.2527,-85.7585},
    {L" ANCHORAGE ",L"Anchorage",61.2181,-149.9003},{L" BROOKLYN ",L"Brooklyn",40.6782,-73.9442},
    {L" MANHATTAN ",L"Manhattan",40.7831,-73.9712},{L" HONOLULU ",L"Honolulu",21.3069,-157.8583},
    {L" SAN JOSE ",L"San Jose",37.3382,-121.8863},{L" PORTLAND ",L"Portland",45.5152,-122.6784},
    {L" COLUMBUS ",L"Columbus",39.9612,-82.9988},{L" MEMPHIS ",L"Memphis",35.1495,-90.0490},
    {L" CHICAGO ",L"Chicago",41.8781,-87.6298},{L" HOUSTON ",L"Houston",29.7604,-95.3698},
    {L" PHOENIX ",L"Phoenix",33.4484,-112.0740},{L" SEATTLE ",L"Seattle",47.6062,-122.3321},
    {L" ATLANTA ",L"Atlanta",33.7490,-84.3880},{L" DETROIT ",L"Detroit",42.3314,-83.0458},
    {L" ORLANDO ",L"Orlando",28.5383,-81.3792},{L" OAKLAND ",L"Oakland",37.8044,-122.2712},
    {L" BUFFALO ",L"Buffalo",42.8864,-78.8784},{L" UVALDE ",L"Uvalde",29.2097,-99.7862},
    {L" BOSTON ",L"Boston",42.3601,-71.0589},{L" DENVER ",L"Denver",39.7392,-104.9903},
    {L" DALLAS ",L"Dallas",32.7767,-96.7970},{L" AUSTIN ",L"Austin",30.2672,-97.7431},
    {L" TUCSON ",L"Tucson",32.2226,-110.9747},{L" EL PASO ",L"El Paso",31.7619,-106.4850},
    {L" MIAMI ",L"Miami",25.7617,-80.1918},{L" TAMPA ",L"Tampa",27.9506,-82.4572},
    {L" TULSA ",L"Tulsa",36.1540,-95.9928},{L" OMAHA ",L"Omaha",41.2565,-95.9345},
    {L" BOISE ",L"Boise",43.6150,-116.2023},{L" NYC ",L"New York City",40.7128,-74.0060},
};
constexpr Spot states[]{
    {L" WASHINGTON STATE ",L"Washington state",47.40,-120.50},{L" NORTH CAROLINA ",L"North Carolina",35.56,-79.39},
    {L" SOUTH CAROLINA ",L"South Carolina",33.92,-80.90},{L" MASSACHUSETTS ",L"Massachusetts",42.26,-71.81},
    {L" NEW HAMPSHIRE ",L"New Hampshire",43.68,-71.58},{L" NORTH DAKOTA ",L"North Dakota",47.45,-100.47},
    {L" SOUTH DAKOTA ",L"South Dakota",44.44,-100.23},{L" WEST VIRGINIA ",L"West Virginia",38.64,-80.62},
    {L" RHODE ISLAND ",L"Rhode Island",41.68,-71.56},{L" PENNSYLVANIA ",L"Pennsylvania",40.88,-77.80},
    {L" MISSISSIPPI ",L"Mississippi",32.74,-89.67},{L" CONNECTICUT ",L"Connecticut",41.62,-72.73},
    {L" NEW JERSEY ",L"New Jersey",40.19,-74.67},{L" NEW MEXICO ",L"New Mexico",34.41,-106.11},
    {L" CALIFORNIA ",L"California",37.18,-119.47},{L" LOUISIANA ",L"Louisiana",31.07,-92.00},
    {L" MINNESOTA ",L"Minnesota",46.28,-94.31},{L" TENNESSEE ",L"Tennessee",35.86,-86.35},
    {L" WISCONSIN ",L"Wisconsin",44.62,-89.99},{L" NEW YORK ",L"New York",42.95,-75.53},
    {L" ARKANSAS ",L"Arkansas",34.89,-92.44},{L" COLORADO ",L"Colorado",38.99,-105.55},
    {L" DELAWARE ",L"Delaware",38.99,-75.51},{L" ILLINOIS ",L"Illinois",40.04,-89.20},
    {L" KENTUCKY ",L"Kentucky",37.53,-85.30},{L" MARYLAND ",L"Maryland",39.05,-76.79},
    {L" MICHIGAN ",L"Michigan",44.35,-85.41},{L" MISSOURI ",L"Missouri",38.36,-92.46},
    {L" NEBRASKA ",L"Nebraska",41.54,-99.80},{L" OKLAHOMA ",L"Oklahoma",35.59,-97.49},
    {L" VIRGINIA ",L"Virginia",37.52,-78.85},{L" ALABAMA ",L"Alabama",32.79,-86.83},
    {L" ARIZONA ",L"Arizona",34.27,-111.66},{L" FLORIDA ",L"Florida",28.63,-82.45},
    {L" GEORGIA ",L"Georgia",32.64,-83.44},{L" INDIANA ",L"Indiana",39.89,-86.28},
    {L" MONTANA ",L"Montana",47.05,-109.63},{L" VERMONT ",L"Vermont",44.07,-72.67},
    {L" WYOMING ",L"Wyoming",43.00,-107.55},{L" ALASKA ",L"Alaska",64.45,-152.70},
    {L" HAWAII ",L"Hawaii",20.29,-156.37},{L" KANSAS ",L"Kansas",38.49,-98.38},
    {L" NEVADA ",L"Nevada",39.33,-116.63},{L" OREGON ",L"Oregon",43.93,-120.56},
    {L" IDAHO ",L"Idaho",44.35,-114.61},{L" MAINE ",L"Maine",45.37,-69.24},
    {L" TEXAS ",L"Texas",31.49,-99.35},{L" IOWA ",L"Iowa",42.07,-93.50},
    {L" OHIO ",L"Ohio",40.29,-82.79},{L" UTAH ",L"Utah",39.31,-111.67},
};
constexpr Spot capital{L" WASHINGTON ",L"Washington, D.C.",38.8951,-77.0364};
void drop(wstring& s,const wchar_t* phrase){
    for(size_t at;(at=s.find(phrase))!=wstring::npos;)s.replace(at,wcslen(phrase),L" ");
}
const Spot* locate(wstring head,wstring body){
    // Papers named after a city report from everywhere.
    for(auto* s:{&head,&body})for(auto paper:{L" NEW YORK TIMES ",L" NEW YORK POST ",L" WASHINGTON POST ",
        L" BOSTON GLOBE ",L" LOS ANGELES TIMES ",L" CHICAGO TRIBUNE ",L" MIAMI HERALD "})drop(*s,paper);
    auto named=[](const wstring& s,const auto& list)->const Spot*{
        for(const auto& spot:list)if(s.find(spot.key)!=wstring::npos)return &spot;
        return nullptr;
    };
    if(auto spot=named(head,cities))return spot;
    if(auto spot=named(head,states))return spot;
    if(contains(head,{L"TRUMP",L"WHITE HOUSE",L"SENATE",L"SENATORS",L"CONGRESS",L"SUPREME COURT",L"PENTAGON",L"HOUSE GOP",
        L"HOUSE REPUBLICANS",L"HOUSE DEMOCRATS",L"JUSTICE DEPARTMENT",L"DOJ",L"FBI",L"HOMELAND SECURITY",L"CAPITOL",
        L"FEDERAL RESERVE",L"WASHINGTON"}))return &capital;
    if(auto spot=named(body,cities))return spot;
    return named(body,states);
}
// For the World view. A capital stands in for its country.
constexpr Spot countries[]{
    {L" SOUTH KOREA ",L"Seoul, South Korea",37.5665,126.9780},{L" NORTH KOREA ",L"Pyongyang, North Korea",39.0392,125.7625},
    {L" SAUDI ARABIA ",L"Riyadh, Saudi Arabia",24.7136,46.6753},{L" SOUTH AFRICA ",L"Pretoria, South Africa",-25.7479,28.2293},
    {L" NEW ZEALAND ",L"Wellington, New Zealand",-41.2866,174.7756},{L" SRI LANKA ",L"Colombo, Sri Lanka",6.9271,79.8612},
    {L" HONG KONG ",L"Hong Kong",22.3193,114.1694},{L" WEST BANK ",L"Ramallah, West Bank",31.9038,35.2034},
    {L" SOUTH SUDAN ",L"Juba, South Sudan",4.8594,31.5713},{L" BURKINA FASO ",L"Ouagadougou, Burkina Faso",12.3714,-1.5197},
    {L" DR CONGO ",L"Kinshasa, DR Congo",-4.4419,15.2663},{L" GREENLAND ",L"Nuuk, Greenland",64.1814,-51.6941},
    {L" PUERTO RICO ",L"San Juan, Puerto Rico",18.4655,-66.1057},{L" COSTA RICA ",L"San José, Costa Rica",9.9281,-84.0907},
    {L" GAZA ",L"Gaza",31.5017,34.4668},{L" ISRAEL ",L"Israel",31.7683,35.2137},{L" ISRAELI ",L"Israel",31.7683,35.2137},
    {L" LEBANON ",L"Beirut, Lebanon",33.8938,35.5018},{L" IRAN ",L"Tehran, Iran",35.6892,51.3890},{L" IRANIAN ",L"Tehran, Iran",35.6892,51.3890},
    {L" IRAQ ",L"Baghdad, Iraq",33.3152,44.3661},{L" SYRIA ",L"Damascus, Syria",33.5138,36.2765},{L" SYRIAN ",L"Damascus, Syria",33.5138,36.2765},
    {L" YEMEN ",L"Sanaa, Yemen",15.3694,44.1910},{L" HOUTHI ",L"Sanaa, Yemen",15.3694,44.1910},{L" HOUTHIS ",L"Sanaa, Yemen",15.3694,44.1910},
    {L" KYIV ",L"Kyiv, Ukraine",50.4501,30.5234},{L" UKRAINE ",L"Kyiv, Ukraine",50.4501,30.5234},{L" UKRAINIAN ",L"Kyiv, Ukraine",50.4501,30.5234},
    {L" RUSSIA ",L"Moscow, Russia",55.7558,37.6173},{L" RUSSIAN ",L"Moscow, Russia",55.7558,37.6173},{L" MOSCOW ",L"Moscow, Russia",55.7558,37.6173},
    {L" TAIWAN ",L"Taipei, Taiwan",25.0330,121.5654},{L" CHINA ",L"Beijing, China",39.9042,116.4074},{L" CHINESE ",L"Beijing, China",39.9042,116.4074},
    {L" JAPAN ",L"Tokyo, Japan",35.6762,139.6503},{L" JAPANESE ",L"Tokyo, Japan",35.6762,139.6503},{L" INDIA ",L"New Delhi, India",28.6139,77.2090},
    {L" PAKISTAN ",L"Islamabad, Pakistan",33.6844,73.0479},{L" AFGHANISTAN ",L"Kabul, Afghanistan",34.5553,69.2075},
    {L" BANGLADESH ",L"Dhaka, Bangladesh",23.8103,90.4125},{L" MYANMAR ",L"Naypyidaw, Myanmar",19.7633,96.0785},{L" THAILAND ",L"Bangkok, Thailand",13.7563,100.5018},
    {L" CAMBODIA ",L"Phnom Penh, Cambodia",11.5564,104.9282},{L" VIETNAM ",L"Hanoi, Vietnam",21.0278,105.8342},{L" PHILIPPINES ",L"Manila, Philippines",14.5995,120.9842},
    {L" INDONESIA ",L"Jakarta, Indonesia",-6.2088,106.8456},{L" MALAYSIA ",L"Kuala Lumpur, Malaysia",3.1390,101.6869},{L" AUSTRALIA ",L"Canberra, Australia",-35.2809,149.1300},
    {L" AUSTRALIAN ",L"Canberra, Australia",-35.2809,149.1300},{L" SYDNEY ",L"Sydney, Australia",-33.8688,151.2093},
    {L" TURKEY ",L"Ankara, Turkey",39.9334,32.8597},{L" TURKISH ",L"Ankara, Turkey",39.9334,32.8597},{L" EGYPT ",L"Cairo, Egypt",30.0444,31.2357},
    {L" LIBYA ",L"Tripoli, Libya",32.8872,13.1913},{L" ALGERIA ",L"Algiers, Algeria",36.7538,3.0588},{L" MOROCCO ",L"Rabat, Morocco",34.0209,-6.8416},
    {L" SUDAN ",L"Khartoum, Sudan",15.5007,32.5599},{L" ETHIOPIA ",L"Addis Ababa, Ethiopia",9.0300,38.7400},{L" KENYA ",L"Nairobi, Kenya",-1.2921,36.8219},
    {L" SOMALIA ",L"Mogadishu, Somalia",2.0469,45.3182},{L" UGANDA ",L"Kampala, Uganda",0.3476,32.5825},{L" RWANDA ",L"Kigali, Rwanda",-1.9441,30.0619},
    {L" CONGO ",L"Kinshasa, DR Congo",-4.4419,15.2663},{L" NIGERIA ",L"Abuja, Nigeria",9.0765,7.3986},{L" NIGERIAN ",L"Abuja, Nigeria",9.0765,7.3986},
    {L" GHANA ",L"Accra, Ghana",5.6037,-0.1870},{L" MALI ",L"Bamako, Mali",12.6392,-8.0029},{L" SENEGAL ",L"Dakar, Senegal",14.7167,-17.4677},
    {L" ZIMBABWE ",L"Harare, Zimbabwe",-17.8252,31.0335},{L" MOZAMBIQUE ",L"Maputo, Mozambique",-25.9692,32.5732},
    {L" LONDON ",L"London, UK",51.5074,-0.1278},{L" UK ",L"London, UK",51.5074,-0.1278},{L" BRITAIN ",L"London, UK",51.5074,-0.1278},{L" BRITISH ",L"London, UK",51.5074,-0.1278},
    {L" SCOTLAND ",L"Edinburgh, Scotland",55.9533,-3.1883},{L" IRELAND ",L"Dublin, Ireland",53.3498,-6.2603},{L" PARIS ",L"Paris, France",48.8566,2.3522},
    {L" FRANCE ",L"Paris, France",48.8566,2.3522},{L" FRENCH ",L"Paris, France",48.8566,2.3522},{L" GERMANY ",L"Berlin, Germany",52.5200,13.4050},{L" GERMAN ",L"Berlin, Germany",52.5200,13.4050},
    {L" SPAIN ",L"Madrid, Spain",40.4168,-3.7038},{L" PORTUGAL ",L"Lisbon, Portugal",38.7223,-9.1393},{L" ITALY ",L"Rome, Italy",41.9028,12.4964},{L" VATICAN ",L"Vatican City",41.9029,12.4534},
    {L" GREECE ",L"Athens, Greece",37.9838,23.7275},{L" SERBIA ",L"Belgrade, Serbia",44.7866,20.4489},{L" HUNGARY ",L"Budapest, Hungary",47.4979,19.0402},
    {L" POLAND ",L"Warsaw, Poland",52.2297,21.0122},{L" ROMANIA ",L"Bucharest, Romania",44.4268,26.1025},{L" GEORGIAN ",L"Tbilisi, Georgia",41.7151,44.8271},
    {L" SWITZERLAND ",L"Bern, Switzerland",46.9480,7.4474},{L" AUSTRIA ",L"Vienna, Austria",48.2082,16.3738},{L" NETHERLANDS ",L"Amsterdam, Netherlands",52.3676,4.9041},
    {L" BELGIUM ",L"Brussels, Belgium",50.8503,4.3517},{L" NATO ",L"Brussels, Belgium",50.8503,4.3517},{L" EU ",L"Brussels, Belgium",50.8503,4.3517},
    {L" DENMARK ",L"Copenhagen, Denmark",55.6761,12.5683},{L" SWEDEN ",L"Stockholm, Sweden",59.3293,18.0686},{L" NORWAY ",L"Oslo, Norway",59.9139,10.7522},{L" FINLAND ",L"Helsinki, Finland",60.1699,24.9384},
    {L" CUBA ",L"Havana, Cuba",23.1136,-82.3666},{L" CUBAN ",L"Havana, Cuba",23.1136,-82.3666},{L" HAITI ",L"Port-au-Prince, Haiti",18.5944,-72.3074},
    {L" VENEZUELA ",L"Caracas, Venezuela",10.4806,-66.9036},{L" COLOMBIA ",L"Bogotá, Colombia",4.7110,-74.0721},{L" ECUADOR ",L"Quito, Ecuador",-0.1807,-78.4678},
    {L" PERU ",L"Lima, Peru",-12.0464,-77.0428},{L" BOLIVIA ",L"La Paz, Bolivia",-16.4897,-68.1193},{L" BRAZIL ",L"Brasília, Brazil",-15.7939,-47.8828},
    {L" ARGENTINA ",L"Buenos Aires, Argentina",-34.6037,-58.3816},{L" CHILE ",L"Santiago, Chile",-33.4489,-70.6693},{L" MEXICO ",L"Mexico City, Mexico",19.4326,-99.1332},
    {L" GUATEMALA ",L"Guatemala City, Guatemala",14.6349,-90.5069},{L" PANAMA ",L"Panama City, Panama",8.9824,-79.5199},{L" CANADA ",L"Ottawa, Canada",45.4215,-75.6972},{L" CANADIAN ",L"Ottawa, Canada",45.4215,-75.6972},
    {L" QATAR ",L"Doha, Qatar",25.2854,51.5310},{L" UAE ",L"Abu Dhabi, UAE",24.4539,54.3773},{L" JORDAN ",L"Amman, Jordan",31.9454,35.9284},{L" KASHMIR ",L"Srinagar, Kashmir",34.0837,74.7973},
};
// The country named first is usually where it happened.
const Spot* country(const wstring& head){
    // "US and Israel strike Iran" happened in Iran, not in Israel.
    for(const wchar_t* verb:{L" STRIKE ON ",L" STRIKES ON ",L" ATTACK ON ",L" ATTACKS ON ",L" STRIKE ",L" STRIKES ",L" ATTACKS ",L" BOMBS ",L" INVADES ",L" MISSILES AT "}){
        const auto at=head.find(verb);
        if(at==wstring::npos)continue;
        for(const auto& s:countries)if(head.compare(at+wcslen(verb)-1,wcslen(s.key),s.key)==0)return &s;
    }
    const Spot* spot=nullptr;size_t first=wstring::npos;
    for(const auto& s:countries)if(auto at=head.find(s.key);at<first){first=at;spot=&s;}
    return spot;
}
void append(Instrument& v,Load get,Tick utc){
    struct Outlet {const wchar_t *name,*url;};
    constexpr Outlet outlets[]{
        {L"NPR",L"https://feeds.npr.org/1003/rss.xml"},
        {L"CBS News",L"https://www.cbsnews.com/latest/rss/us"},
        {L"ABC News",L"https://abcnews.go.com/abcnews/usheadlines"},
        {L"Fox News",L"https://moxie.foxnews.com/google-publisher/us.xml"},
        {L"NBC News",L"https://feeds.nbcnews.com/nbcnews/public/news"},
    };
    std::set<wstring> seen;
    int inCapital=0;
    for(const auto& outlet:outlets)for(auto& item:localRss::parse(localRss::readFeed(get,outlet.url))){
        const auto stamp=localRss::published(item.published);
        if(!stamp || stamp>utc+300 || stamp+storyLifetime<=utc || item.title.empty() || !reportUrl(item.link) ||
           !newsLanguage::english(item.title) || v.mapExtras.size()>=maxDensity)continue;
        auto head=words(item.title);
        if(!seen.insert(head).second)continue;
        auto spot=locate(head,words(item.description));
        if(!spot || (spot==&capital && ++inCapital>8))continue;
        Contact p;p.national=p.hasPin=true;
        p.utc=stamp;p.name=item.title;p.brief=item.description;p.incidentId=item.link;
        p.subtitle=spot->label;p.lat=spot->lat;p.lon=spot->lon;
        p.sources.push_back({outlet.name,item.link});
        putTime(p,L"PUBLISHED",stamp,true);
        p.more(L"Publisher",outlet.name);
        p.more(L"Headline",p.name);
        p.more(L"Feed excerpt",p.brief);
        p.more(L"Location quality",L"Approximate · matched a place named in the story");
        v.mapExtras.push_back(std::move(p));
    }
}
}
