// What can be typed to add a place to Trending searches. Included by
// wire-feeds.inc. Google answers for countries and US states, not cities.
struct TrendPlace {const wchar_t *name,*code;};
constexpr TrendPlace trendPlaces[]{
    // US states come first, so "Georgia" is the state.
    {L"Alabama",L"US-AL"},{L"Alaska",L"US-AK"},{L"Arizona",L"US-AZ"},{L"Arkansas",L"US-AR"},{L"California",L"US-CA"},
    {L"Colorado",L"US-CO"},{L"Connecticut",L"US-CT"},{L"Delaware",L"US-DE"},{L"District of Columbia",L"US-DC"},{L"Florida",L"US-FL"},
    {L"Georgia",L"US-GA"},{L"Hawaii",L"US-HI"},{L"Idaho",L"US-ID"},{L"Illinois",L"US-IL"},{L"Indiana",L"US-IN"},{L"Iowa",L"US-IA"},
    {L"Kansas",L"US-KS"},{L"Kentucky",L"US-KY"},{L"Louisiana",L"US-LA"},{L"Maine",L"US-ME"},{L"Maryland",L"US-MD"},
    {L"Massachusetts",L"US-MA"},{L"Michigan",L"US-MI"},{L"Minnesota",L"US-MN"},{L"Mississippi",L"US-MS"},{L"Missouri",L"US-MO"},
    {L"Montana",L"US-MT"},{L"Nebraska",L"US-NE"},{L"Nevada",L"US-NV"},{L"New Hampshire",L"US-NH"},{L"New Jersey",L"US-NJ"},
    {L"New Mexico",L"US-NM"},{L"New York",L"US-NY"},{L"North Carolina",L"US-NC"},{L"North Dakota",L"US-ND"},{L"Ohio",L"US-OH"},
    {L"Oklahoma",L"US-OK"},{L"Oregon",L"US-OR"},{L"Pennsylvania",L"US-PA"},{L"Rhode Island",L"US-RI"},{L"South Carolina",L"US-SC"},
    {L"South Dakota",L"US-SD"},{L"Tennessee",L"US-TN"},{L"Texas",L"US-TX"},{L"Utah",L"US-UT"},{L"Vermont",L"US-VT"},
    {L"Virginia",L"US-VA"},{L"Washington",L"US-WA"},{L"West Virginia",L"US-WV"},{L"Wisconsin",L"US-WI"},{L"Wyoming",L"US-WY"},
    {L"United States",L"US"},{L"USA",L"US"},{L"United Kingdom",L"GB"},{L"UK",L"GB"},{L"Argentina",L"AR"},{L"Australia",L"AU"},
    {L"Austria",L"AT"},{L"Belgium",L"BE"},{L"Brazil",L"BR"},{L"Canada",L"CA"},{L"Chile",L"CL"},{L"Colombia",L"CO"},
    {L"Czechia",L"CZ"},{L"Denmark",L"DK"},{L"Egypt",L"EG"},{L"Finland",L"FI"},{L"France",L"FR"},{L"Germany",L"DE"},
    {L"Greece",L"GR"},{L"Hong Kong",L"HK"},{L"Hungary",L"HU"},{L"India",L"IN"},{L"Indonesia",L"ID"},{L"Ireland",L"IE"},
    {L"Israel",L"IL"},{L"Italy",L"IT"},{L"Japan",L"JP"},{L"Kenya",L"KE"},{L"Malaysia",L"MY"},{L"Mexico",L"MX"},
    {L"Netherlands",L"NL"},{L"New Zealand",L"NZ"},{L"Nigeria",L"NG"},{L"Norway",L"NO"},{L"Pakistan",L"PK"},{L"Peru",L"PE"},
    {L"Philippines",L"PH"},{L"Poland",L"PL"},{L"Portugal",L"PT"},{L"Romania",L"RO"},{L"Russia",L"RU"},{L"Saudi Arabia",L"SA"},
    {L"Singapore",L"SG"},{L"South Africa",L"ZA"},{L"South Korea",L"KR"},{L"Spain",L"ES"},{L"Sweden",L"SE"},{L"Switzerland",L"CH"},
    {L"Taiwan",L"TW"},{L"Thailand",L"TH"},{L"Turkey",L"TR"},{L"Ukraine",L"UA"},{L"United Arab Emirates",L"AE"},{L"Vietnam",L"VN"}};
wstring trendCode(const wstring& typed){
    auto lower=[](wstring s){for(auto& ch:s)ch=wchar_t(towlower(ch));return s;};
    const auto want=lower(typed);
    for(const auto& p:trendPlaces)if(lower(p.name)==want)return p.code;
    return {};
}
