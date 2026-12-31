// Countries the National view can show. Included by map-views.inc. Each entry
// is a middle point and how far to the top edge, in miles, on a wide window.
struct Country {const wchar_t* name;double lat,lon,miles;};
constexpr Country countries[]{
    {L"United States",39.5,-98.35,850},
    {L"Afghanistan",33.9,67.7,420},{L"Albania",41.2,20.2,150},{L"Algeria",28,2.6,800},{L"Andorra",42.55,1.6,150},
    {L"Angola",-12.3,17.5,600},{L"Argentina",-38.4,-63.6,1200},{L"Armenia",40.1,45,150},{L"Australia",-25.7,134.5,1300},
    {L"Austria",47.6,14.1,170},{L"Azerbaijan",40.3,47.7,190},{L"Bahamas",24.3,-76.6,300},{L"Bahrain",26,50.55,150},
    {L"Bangladesh",23.7,90.35,250},{L"Belarus",53.7,28,260},{L"Belgium",50.6,4.6,150},{L"Belize",17.2,-88.7,150},
    {L"Benin",9.3,2.3,240},{L"Bhutan",27.5,90.4,150},{L"Bolivia",-16.7,-64.7,520},{L"Bosnia and Herzegovina",44.2,17.8,150},
    {L"Botswana",-22.2,24.7,380},{L"Brazil",-10.8,-52.9,1500},{L"Brunei",4.5,114.7,150},{L"Bulgaria",42.7,25.5,170},
    {L"Burkina Faso",12.3,-1.7,300},{L"Burundi",-3.4,29.9,150},{L"Cambodia",12.6,105,210},{L"Cameroon",5.7,12.7,500},
    {L"Canada",60,-96,1900},{L"Cape Verde",16,-24,200},{L"Central African Republic",6.6,20.9,420},{L"Chad",15.4,18.7,580},
    {L"Chile",-37,-71.5,1350},{L"China",35.5,104,1350},{L"Colombia",4,-73,600},{L"Comoros",-12,43.9,150},
    {L"Costa Rica",9.9,-84.2,150},{L"Croatia",44.6,16.4,190},{L"Cuba",21.6,-79,250},{L"Cyprus",35,33.2,150},
    {L"Czechia",49.8,15.5,170},{L"Democratic Republic of the Congo",-2.9,23.6,750},{L"Denmark",56,10.5,170},
    {L"Djibouti",11.8,42.6,150},{L"Dominican Republic",18.9,-70.4,150},{L"Ecuador",-1.6,-78.6,250},{L"Egypt",26.6,30.2,400},
    {L"El Salvador",13.7,-88.9,150},{L"Equatorial Guinea",1.7,10.3,150},{L"Eritrea",15.2,39.2,250},{L"Estonia",58.7,25.5,150},
    {L"Eswatini",-26.5,31.5,150},{L"Ethiopia",9.1,39.6,520},{L"Fiji",-17.8,178,200},{L"Finland",64.9,26.3,400},
    {L"France",46.6,2.5,360},{L"Gabon",-0.6,11.8,270},{L"Gambia",13.45,-15.4,150},{L"Georgia",42.2,43.5,160},
    {L"Germany",51.1,10.4,300},{L"Ghana",7.9,-1.2,250},{L"Greece",38.5,23.8,270},{L"Greenland",72,-41,1000},
    {L"Guatemala",15.7,-90.3,180},{L"Guinea",10.4,-10.9,250},{L"Guinea-Bissau",12,-15,150},{L"Guyana",4.9,-58.9,300},
    {L"Haiti",19,-72.7,150},{L"Honduras",14.8,-86.6,180},{L"Hong Kong",22.35,114.15,150},{L"Hungary",47.2,19.4,160},
    {L"Iceland",65,-18.6,190},{L"India",22,79,1050},{L"Indonesia",-2.3,118,1100},{L"Iran",32.5,53.7,600},
    {L"Iraq",33.2,43.7,320},{L"Ireland",53.4,-8,180},{L"Israel",31.4,35,170},{L"Italy",42,12.6,420},
    {L"Ivory Coast",7.5,-5.5,250},{L"Jamaica",18.1,-77.3,150},{L"Japan",37,137.5,700},{L"Jordan",31.3,36.8,180},
    {L"Kazakhstan",48,67,750},{L"Kenya",0.5,37.9,380},{L"Kosovo",42.6,20.9,150},{L"Kuwait",29.3,47.6,150},
    {L"Kyrgyzstan",41.5,74.6,270},{L"Laos",18.2,103.9,330},{L"Latvia",56.9,24.9,160},{L"Lebanon",33.9,35.9,150},
    {L"Lesotho",-29.6,28.2,150},{L"Liberia",6.4,-9.4,180},{L"Libya",27,17.3,650},{L"Liechtenstein",47.15,9.55,150},
    {L"Lithuania",55.3,23.9,150},{L"Luxembourg",49.8,6.1,150},{L"Madagascar",-19,46.7,520},{L"Malawi",-13.2,34.2,280},
    {L"Malaysia",4,109.5,600},{L"Maldives",3.2,73.2,300},{L"Mali",17.6,-3,620},{L"Malta",35.9,14.45,150},
    {L"Mauritania",20.3,-10.3,520},{L"Mauritius",-20.25,57.55,150},{L"Mexico",23.6,-102.5,700},{L"Moldova",47.2,28.5,150},
    {L"Monaco",43.74,7.42,150},{L"Mongolia",46.8,103.8,600},{L"Montenegro",42.8,19.3,150},{L"Morocco",31.8,-7.1,350},
    {L"Mozambique",-18.3,35.5,620},{L"Myanmar",19,96.6,650},{L"Namibia",-22.6,17.1,500},{L"Nepal",28.3,84,220},
    {L"Netherlands",52.2,5.3,150},{L"New Zealand",-41.3,173,500},{L"Nicaragua",12.9,-85,180},{L"Niger",17.4,9.4,580},
    {L"Nigeria",9.1,8.7,400},{L"North Korea",40.1,127.2,230},{L"North Macedonia",41.6,21.7,150},{L"Norway",65,14,600},
    {L"Oman",20.6,56.1,400},{L"Pakistan",30,69.4,550},{L"Palestine",31.9,35.2,150},{L"Panama",8.5,-80.1,200},
    {L"Papua New Guinea",-6.5,145.2,420},{L"Paraguay",-23.4,-58.4,320},{L"Peru",-9.2,-75,650},{L"Philippines",12.5,122.5,550},
    {L"Poland",52,19.3,260},{L"Portugal",39.6,-8,210},{L"Puerto Rico",18.2,-66.5,150},{L"Qatar",25.3,51.2,150},
    {L"Republic of the Congo",-0.7,15.2,330},{L"Romania",45.9,25,240},{L"Russia",62,96,2000},{L"Rwanda",-1.95,29.9,150},
    {L"Saudi Arabia",24,45,650},{L"Senegal",14.5,-14.5,220},{L"Serbia",44.1,20.8,180},{L"Sierra Leone",8.5,-11.8,150},
    {L"Singapore",1.35,103.82,150},{L"Slovakia",48.7,19.7,150},{L"Slovenia",46.1,14.8,150},{L"Somalia",5.2,46.2,600},
    {L"South Africa",-29,25,500},{L"South Korea",36.3,127.8,220},{L"South Sudan",7.9,30,350},{L"Spain",40,-3.7,360},
    {L"Sri Lanka",7.9,80.7,190},{L"Sudan",15.6,30.2,550},{L"Suriname",4.1,-56,220},{L"Sweden",62.5,16.7,550},
    {L"Switzerland",46.8,8.2,150},{L"Syria",35,38.5,230},{L"Taiwan",23.7,121,170},{L"Tajikistan",38.9,71,220},
    {L"Tanzania",-6.4,34.9,460},{L"Thailand",13.5,101,550},{L"Timor-Leste",-8.8,125.9,150},{L"Togo",8.6,0.8,220},
    {L"Trinidad and Tobago",10.5,-61.3,150},{L"Tunisia",34,9.5,260},{L"Turkey",39,35.3,320},{L"Turkmenistan",39,59.5,370},
    {L"Uganda",1.4,32.3,230},{L"Ukraine",48.5,31.3,400},{L"United Arab Emirates",24,54,200},{L"United Kingdom",54.5,-3,390},
    {L"Uruguay",-32.8,-56,210},{L"Uzbekistan",41.4,64.6,420},{L"Venezuela",7,-66,450},{L"Vietnam",16,106.5,600},
    {L"Western Sahara",24.3,-13,300},{L"Yemen",15.6,47.6,350},{L"Zambia",-13.5,27.8,420},{L"Zimbabwe",-19,29.9,260}};
// What people type, without regard to capitals. Null when unknown.
const Country* findCountry(const wstring& typed){
    auto lower=[](wstring s){for(auto& ch:s)ch=wchar_t(towlower(ch));return s;};
    auto want=lower(typed);
    for(auto [alias,name]:{std::pair{L"us",L"United States"},{L"usa",L"United States"},{L"america",L"United States"},
        {L"uk",L"United Kingdom"},{L"britain",L"United Kingdom"},{L"great britain",L"United Kingdom"},{L"england",L"United Kingdom"},
        {L"uae",L"United Arab Emirates"},{L"czech republic",L"Czechia"},{L"burma",L"Myanmar"},{L"holland",L"Netherlands"},
        {L"korea",L"South Korea"},{L"turkiye",L"Turkey"},{L"cote d'ivoire",L"Ivory Coast"},{L"drc",L"Democratic Republic of the Congo"},
        {L"congo",L"Republic of the Congo"},{L"swaziland",L"Eswatini"},{L"east timor",L"Timor-Leste"}})
        if(want==alias)want=lower(name);
    for(const auto& c:countries)if(lower(c.name)==want)return &c;
    return nullptr;
}
