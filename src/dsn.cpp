#include "instruments.hpp"
#include <atomic>
#ifdef __APPLE__
#include "xml.hpp"
#else
#include <shlwapi.h>
#include <xmllite.h>
#endif

namespace hud {
namespace {
#ifndef __APPLE__
struct Release {
    void operator()(IUnknown* p) const {p->Release();}
};
#endif
wstring value(IXmlReader* reader){
    const wchar_t* s=nullptr;
    UINT n=0;
    return reader->GetValue(&s,&n)==S_OK && n && n<=128?wstring(s,n):wstring();
}
double number(const wstring& s){
    wchar_t* end=nullptr;
    double n=wcstod(s.c_str(),&end);
    return !s.empty() && !*end && std::isfinite(n)?n:NAN;
}
}
Instrument readDsn(const string& xml,Tick utc){
    if(xml.empty() || xml.size()>256*1024)return {};
#ifdef __APPLE__
    auto reader=std::make_unique<IXmlReader>(xml,8);
    auto raw=reader.get();
#else
    std::unique_ptr<IStream,Release> input(SHCreateMemStream(
        reinterpret_cast<const BYTE*>(xml.data()),UINT(xml.size())));
    IXmlReader* raw=nullptr;
    if(!input || FAILED(CreateXmlReader(__uuidof(IXmlReader),reinterpret_cast<void**>(&raw),nullptr)))return {};
    std::unique_ptr<IXmlReader,Release> reader(raw);
    if(FAILED(reader->SetProperty(XmlReaderProperty_DtdProcessing,DtdProcessing_Prohibit)) ||
       FAILED(reader->SetProperty(XmlReaderProperty_MaxElementDepth,8)) ||
       FAILED(reader->SetInput(input.get())))return {};
#endif
    auto attribute=[&](const wchar_t* key){
        if(reader->MoveToAttributeByName(key,nullptr)!=S_OK)return wstring();
        auto text=value(raw);
        reader->MoveToElement();
        return text;
    };
    Instrument card;
    card.kind=Instrument::Dish;
    wstring station;
    DsnLink dish;
    XmlNodeType type;
    HRESULT status;
    bool timestamp=false;
    while((status=reader->Read(&type))==S_OK){
        UINT depth=0;
        if(FAILED(reader->GetDepth(&depth)))return {};
        if(timestamp && type==XmlNodeType_Text && depth==2){
            double ms=number(value(raw));
            if(!(ms>0 && ms<5e12))return {};
            card.stamp=unixBase+Tick(ms/1000);
        }
        if(type!=XmlNodeType_Element)continue;
        const wchar_t* name=nullptr;
        if(FAILED(reader->GetLocalName(&name,nullptr)))return {};
        std::wstring_view tag(name);
        if(depth==0 && tag!=L"dsn")return {};
        if(depth==1){
            // NASA emits a station marker followed by its sibling dishes.
            timestamp=tag==L"timestamp";
            dish={};
            if(tag==L"station")station=attribute(L"friendlyName");
            if(tag!=L"dish" || station.empty())continue;
            auto activity=attribute(L"activity");
            if(!activity.empty() && activity.find(L"Telemetry")==wstring::npos)continue;
            dish.azimuth=number(attribute(L"azimuthAngle"));
            dish.elevation=number(attribute(L"elevationAngle"));
            if(!(dish.azimuth>=0 && dish.azimuth<=360 && dish.elevation>=0 && dish.elevation<=90))continue;
            dish.station=station;
            dish.dish=attribute(L"name");
            continue;
        }
        const bool rx=tag==L"downSignal";
        if(depth!=2 || dish.dish.empty() || (!rx && tag!=L"upSignal") ||
           attribute(L"active")!=L"true" || attribute(L"signalType")==L"none")continue;
        auto link=dish;
        link.craft=attribute(L"spacecraft");
        link.band=attribute(L"band");
        if(link.craft.empty() || link.craft==L"DSN" || link.craft.size()>24 || link.band.size()>8)continue;
        if(std::any_of(card.links.begin(),card.links.end(),[&](const auto& item){
            return item.dish==link.dish && item.craft==link.craft && item.band==link.band && item.receiving==rx;
        }))continue;
        link.receiving=rx;link.transmitting=!rx;
        double rate=number(attribute(L"dataRate")),power=number(attribute(L"power"));
        if(rate>0 && rate<1e12)link.rate=rate;
        if(rx && power<0 && power> -300)link.power=power;
        if(!rx && power>0 && power<1000)link.power=power;
        if(link.power)link.history.push_back(link.power);
        if(card.links.size()>=64)return {};
        card.links.push_back(std::move(link));
    }
    if(status!=S_FALSE || card.stamp>utc+120 || card.stamp+600<=utc)return {};

    // A craft can use different bands for TX and RX. Keep each downlink and
    // show the return path once, retaining standalone uplinks when present.
    vector<DsnLink> links;
    for(auto& link:card.links){
        bool paired=false;
        for(auto& other:card.links)if(other.dish==link.dish && other.craft==link.craft &&
            other.receiving!=link.receiving){paired=true;break;}
        if(paired && !link.receiving)continue;
        if(paired)link.transmitting=true;
        links.push_back(link);
    }
    card.links=std::move(links);
    return card;
}
// Names for the codes in NASA's feed. Codes that are not here show as they are.
const Spacecraft* spacecraft(const wstring& code){
    static const Spacecraft list[]={
        {L"ACE",L"ACE",L"Sun-Earth L1"},{L"BEPI",L"BepiColombo",L"Mercury mission"},{L"CHDR",L"Chandra",L"Earth orbit"},
        {L"DSCO",L"DSCOVR",L"Sun-Earth L1"},{L"EMM",L"Hope",L"Mars orbit"},{L"EUCL",L"Euclid",L"Sun-Earth L2"},
        {L"EURC",L"Europa Clipper",L"Jupiter mission"},{L"HERA",L"Hera",L"Asteroid mission"},{L"HYB2",L"Hayabusa2",L"Asteroid mission"},
        {L"IMAP",L"IMAP",L"Sun-Earth L1"},{L"JNO",L"Juno",L"Jupiter orbit"},{L"JUICE",L"JUICE",L"Jupiter mission"},
        {L"JWST",L"James Webb",L"Sun-Earth L2"},{L"KPLO",L"Danuri",L"Moon orbit"},{L"LRO",L"Lunar Recon",L"Moon orbit"},
        {L"LUCY",L"Lucy",L"Asteroid mission"},{L"M01O",L"Mars Odyssey",L"Mars orbit"},{L"M20",L"Perseverance",L"Mars surface"},
        {L"MEX",L"Mars Express",L"Mars orbit"},{L"MMS1",L"MMS 1",L"Earth orbit"},{L"MMS2",L"MMS 2",L"Earth orbit"},
        {L"MMS3",L"MMS 3",L"Earth orbit"},{L"MMS4",L"MMS 4",L"Earth orbit"},{L"MRO",L"Mars Recon",L"Mars orbit"},
        {L"MSL",L"Curiosity",L"Mars surface"},{L"MVN",L"MAVEN",L"Mars orbit"},{L"NHPC",L"New Horizons",L"Kuiper Belt"},
        {L"ORX",L"OSIRIS-APEX",L"Asteroid mission"},{L"PSYC",L"Psyche",L"Asteroid mission"},{L"RST",L"Roman",L"Space telescope"},
        {L"SOHO",L"SOHO",L"Sun-Earth L1"},{L"SPP",L"Parker Probe",L"Sun orbit"},{L"STA",L"STEREO-A",L"Sun orbit"},
        {L"TESS",L"TESS",L"Earth orbit"},{L"TGO",L"ExoMars TGO",L"Mars orbit"},{L"THB",L"ARTEMIS P1",L"Moon orbit"},
        {L"THC",L"ARTEMIS P2",L"Moon orbit"},{L"VGR1",L"Voyager 1",L"Interstellar space"},{L"VGR2",L"Voyager 2",L"Interstellar space"},
        {L"WIND",L"Wind",L"Sun-Earth L1"},
    };
    for(auto& item:list)if(code==item.code)return &item;
    return nullptr;
}
void RadarFrame::keep(vector<uint32_t>&& pixels){
    static std::atomic<unsigned> serial{0};
    blank=std::all_of(pixels.begin(),pixels.end(),[](uint32_t p){return !(p>>24);});
    image=std::make_shared<const vector<uint32_t>>(std::move(pixels));id=++serial;
}
void appendDsnHistory(Instrument& current,const Instrument& previous){
    if(current.stamp<previous.stamp || current.stamp-previous.stamp>600)return;
    for(auto& a:current.links)for(const auto& b:previous.links){
        if(a.dish!=b.dish || a.craft!=b.craft || a.band!=b.band || a.receiving!=b.receiving || !a.power)continue;
        a.history=b.history;
        if(current.stamp!=previous.stamp || a.history.empty())a.history.push_back(a.power);
        if(a.history.size()>24)a.history.erase(a.history.begin());
        break;
    }
}
} // namespace hud
