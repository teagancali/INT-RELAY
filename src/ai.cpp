// Custom build: the optional AI model, served by Ollama on this computer.
#include "ai.hpp"
#include <algorithm>
#include <atomic>
#include <mutex>
#include <thread>
#include <picojson.h>
#ifndef __APPLE__
#include <winhttp.h>
#include <shellapi.h>
#endif

namespace hud::ai {
namespace {
using J=picojson::value;
const J& field(const J& a,const char* key){
    static const J empty;
    return a.is<picojson::object>()?a.get(key):empty;
}
// Never destroyed: a download thread may still be running at exit.
struct Shared {
    std::mutex lock;
    Status held;
    ULONGLONG checked=0;
    bool checking=false;
    std::atomic<bool> stop{false};
    std::mutex one; // One question at a time.
};
Shared& shared(){static auto* s=new Shared;return *s;}
bool busy(State s){return s==State::Downloading || s==State::Removing;}
std::string nameBody(const char* extra=""){return std::string("{\"model\":\"")+model+"\""+extra+"}";}
void check(){
    std::string reply;
    const long code=transport("GET","/api/tags","",3,[&](const char* data,size_t n){
        if(reply.size()+n>1048576)return false;
        reply.append(data,n);return true;
    });
    auto& s=shared();
    std::lock_guard<std::mutex> guard(s.lock);
    s.checking=false;s.checked=GetTickCount64();
    if(busy(s.held.state))return;
    if(code!=200){s.held.state=State::NoOllama;s.held.disk=0;return;}
    const double disk=readInstalled(reply);
    s.held.state=disk<0?State::Missing:State::Installed;
    s.held.disk=disk<0?0:disk;
}
}
double readInstalled(const std::string& tags){
    J root;
    if(!picojson::parse(root,tags).empty())return -1;
    const auto& list=field(root,"models");
    if(!list.is<picojson::array>())return -1;
    for(const auto& item:list.get<picojson::array>()){
        const auto& name=field(item,"name");
        if(!name.is<std::string>() || name.get<std::string>()!=model)continue;
        const auto& size=field(item,"size");
        return size.is<double>()?size.get<double>():0;
    }
    return -1;
}
bool readProgress(const std::string& line,double& done,double& total,std::string& error){
    J root;
    if(!picojson::parse(root,line).empty())return false;
    if(const auto& e=field(root,"error");e.is<std::string>()){error=e.get<std::string>();return false;}
    const auto& t=field(root,"total");const auto& c=field(root,"completed");
    // The model is by far the largest part; the small files do not move the bar back.
    if(t.is<double>() && t.get<double>()>=total){total=t.get<double>();done=c.is<double>()?c.get<double>():0;}
    const auto& status=field(root,"status");
    return status.is<std::string>() && status.get<std::string>()=="success";
}
std::string readReply(const std::string& json){
    J root;
    if(!picojson::parse(root,json).empty())return {};
    const auto& text=field(root,"response");
    return text.is<std::string>()?text.get<std::string>():std::string();
}
std::string quoted(const std::string& text){return J(text).serialize();}
std::wstring replyText(const std::string& utf8){
    // Not fromBytes: that is for short single lines and keeps only 320 bytes.
    const int bytes=int(std::min<size_t>(utf8.size(),8192));
    std::wstring out(size_t(bytes),L'\0');
    out.resize(size_t(MultiByteToWideChar(CP_UTF8,0,utf8.data(),bytes,out.data(),bytes)));
    return out;
}
Brief readBrief(const std::wstring& said){
    Brief out;
    for(size_t at=0,end;at<said.size();at=end+1){
        end=said.find(L'\n',at);if(end==std::wstring::npos)end=said.size();
        std::wstring line=said.substr(at,end-at);
        while(!line.empty() && (line.front()<=L' ' || line.front()==L'*' || line.front()==L'#'))line.erase(line.begin());
        while(!line.empty() && (line.back()<=L' ' || line.back()==L'*'))line.pop_back();
        if(line.size()>260)line.resize(260);
        if(!line.compare(0,2,L"- "))line.erase(0,2);
        if(line.empty())continue;
        auto after=[&](size_t n){while(n<line.size() && (line[n]==L' ' || line[n]==L'*'))++n;return line.substr(n);};
        if(!line.compare(0,7,L"CHANGE:"))out.change=after(7);
        else if(!line.compare(0,6,L"WATCH:"))out.watch=after(6);
        else if(out.lines.size()<5)out.lines.push_back(line);
    }
    return out;
}
namespace {
// Takes "[2]" or "[1,4]" out of a line, and says whose posts those were.
std::wstring credit(std::wstring& line,const std::vector<std::wstring>& accounts){
    std::vector<std::wstring> who;
    for(size_t open=line.find(L'[');open!=std::wstring::npos;open=line.find(L'[',open)){
        const size_t close=line.find(L']',open);
        if(close==std::wstring::npos)break;
        const auto inside=line.substr(open+1,close-open-1);
        if(inside.empty() || inside.find_first_not_of(L"0123456789, ")!=std::wstring::npos){open=close;continue;}
        for(size_t at=0,n=0;at<=inside.size();++at){
            if(at<inside.size() && inside[at]>=L'0' && inside[at]<=L'9'){n=std::min<size_t>(n*10+size_t(inside[at]-L'0'),100000);continue;}
            if(n && n<=accounts.size()){
                const auto& a=accounts[n-1];
                const auto name=a.find(L' ')==std::wstring::npos?L"@"+a:a;
                if(std::find(who.begin(),who.end(),name)==who.end())who.push_back(name);
            }
            n=0;
        }
        line.erase(open,close-open+1);
    }
    while(!line.empty() && (line.back()<=L' ' || line.back()==L'.'))line.pop_back();
    for(auto at=line.find(L" .");at!=std::wstring::npos;at=line.find(L" .",at))line.erase(at,1);
    std::wstring out;
    for(size_t i=0;i<who.size() && i<2;++i)out+=(i?L", ":L"")+who[i];
    return out;
}
}
void cite(Brief& brief,const std::vector<std::wstring>& accounts){
    std::vector<std::wstring> backed,bare;
    for(auto line:brief.lines){
        const auto who=credit(line,accounts);
        if(line.empty())continue;
        if(who.empty())bare.push_back(line+L".");
        else backed.push_back(line+L".  "+who);
    }
    brief.lines=backed.empty()?bare:backed;
    for(auto* words:{&brief.change,&brief.watch}){
        const auto who=credit(*words,accounts);
        if(words->size()<6 && (words->rfind(L"one")!=std::wstring::npos || words->rfind(L"ONE")!=std::wstring::npos))words->clear();
        if(!words->empty())*words+=who.empty()?std::wstring(L"."):L".  "+who;
    }
}
Status status(){
    auto& s=shared();
    std::lock_guard<std::mutex> guard(s.lock);
    if(!s.checking && !busy(s.held.state) && (!s.checked || GetTickCount64()-s.checked>15000)){
        s.checking=true;
        try{std::thread(check).detach();}catch(...){s.checking=false;}
    }
    return s.held;
}
bool installed(){return status().state==State::Installed;}
void recheck(){
    auto& s=shared();
    std::lock_guard<std::mutex> guard(s.lock);
    s.checked=0;
}
#ifndef __APPLE__
namespace {
std::wstring ollamaPath(){
    wchar_t local[MAX_PATH]{};
    const DWORD n=GetEnvironmentVariableW(L"LOCALAPPDATA",local,MAX_PATH);
    return n && n<MAX_PATH?std::wstring(local)+L"\\Programs\\Ollama\\ollama app.exe":std::wstring();
}
}
bool ollamaHere(){
    const auto path=ollamaPath();
    return !path.empty() && GetFileAttributesW(path.c_str())!=INVALID_FILE_ATTRIBUTES;
}
bool startOllama(){
    if(!ollamaHere())return false;
    const bool started=reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr,L"open",ollamaPath().c_str(),nullptr,nullptr,SW_SHOWNORMAL))>32;
    recheck();
    return started;
}
#else
bool ollamaHere(){return mac::ollamaApp(false);}
bool startOllama(){const bool started=mac::ollamaApp(true);recheck();return started;}
#endif
void install(){
    auto& s=shared();
    {
        std::lock_guard<std::mutex> guard(s.lock);
        if(busy(s.held.state))return;
        s.held.state=State::Downloading;s.held.done=s.held.total=0;s.held.error.clear();s.stop=false;
    }
    std::thread([]{
        auto& s=shared();
        std::string pending,error;
        double done=0,total=0;
        bool success=false;
        const long code=transport("POST","/api/pull",nameBody(",\"stream\":true"),0,[&](const char* data,size_t n){
            pending.append(data,n);
            for(size_t end;(end=pending.find('\n'))!=std::string::npos;pending.erase(0,end+1))
                success|=readProgress(pending.substr(0,end),done,total,error);
            std::lock_guard<std::mutex> guard(s.lock);
            s.held.done=done;s.held.total=total;
            return !s.stop.load() && pending.size()<65536;
        });
        std::lock_guard<std::mutex> guard(s.lock);
        if(!success && !s.stop)
            s.held.error=code==0?L"Ollama stopped answering. Press Install to carry on where it left off."
                                :L"The download did not finish. Press Install to carry on where it left off.";
        s.held.state=State::Checking;s.checked=0;
    }).detach();
}
void cancel(){shared().stop=true;}
void remove(){
    auto& s=shared();
    {
        std::lock_guard<std::mutex> guard(s.lock);
        if(busy(s.held.state))return;
        s.held.state=State::Removing;s.held.error.clear();
    }
    std::thread([]{
        auto ignore=[](const char*,size_t){return true;};
        const long code=transport("DELETE","/api/delete",nameBody(),30,ignore);
        auto& s=shared();
        std::lock_guard<std::mutex> guard(s.lock);
        if(code!=200)s.held.error=L"Ollama could not remove the model.";
        s.held.state=State::Checking;s.checked=0;
    }).detach();
}
std::string ask(const std::string& system,const std::string& prompt,int words){
    // With nothing to read, a small model invents. Never ask it then.
    if(prompt.empty())return {};
    auto& s=shared();
    std::lock_guard<std::mutex> turn(s.one);
    const std::string body="{\"model\":\""+std::string(model)+"\",\"system\":"+quoted(system)+",\"prompt\":"+quoted(prompt)+
        ",\"stream\":false,\"think\":false,\"keep_alive\":\"2m\",\"options\":{\"temperature\":0.2,\"num_ctx\":4096,\"num_predict\":"+
        std::to_string(std::max(32,words*3))+"}}";
    std::string reply;
    const long code=transport("POST","/api/generate",body,90,[&](const char* data,size_t n){
        if(reply.size()+n>262144)return false;
        reply.append(data,n);return true;
    });
    auto said=code==200?readReply(reply):std::string();
    {std::lock_guard<std::mutex> guard(s.lock);s.held.failing=said.empty();if(said.empty())s.checked=0;}
    return said;
}
std::future<std::string> askLater(std::string system,std::string prompt,int words){
    return std::async(std::launch::async,[system=std::move(system),prompt=std::move(prompt),words]{return ask(system,prompt,words);});
}
void unload(){
    std::thread([]{
        transport("POST","/api/generate",nameBody(",\"keep_alive\":0"),5,[](const char*,size_t){return true;});
    }).detach();
}
#ifdef __APPLE__
long transport(const char* method,const char* path,const std::string& body,long seconds,
               const std::function<bool(const char*,size_t)>& chunk){
    return mac::ollama(method,path,body,seconds,chunk);
}
#else
long transport(const char* method,const char* path,const std::string& body,long seconds,
               const std::function<bool(const char*,size_t)>& chunk){
    // Loopback only. No proxy, redirects, cookies or sign-in.
    struct Http {HINTERNET h;~Http(){if(h)WinHttpCloseHandle(h);}};
    Http session{WinHttpOpen(L"INTMON",WINHTTP_ACCESS_TYPE_NO_PROXY,nullptr,nullptr,0)};
    if(!session.h)return 0;
    // A download may sit quiet while it checks the file.
    const int wait=seconds?int(seconds)*1000:600000;
    WinHttpSetTimeouts(session.h,1000,1000,5000,wait);
    Http conn{WinHttpConnect(session.h,L"127.0.0.1",11434,0)};
    if(!conn.h)return 0;
    const std::wstring verb(method,method+strlen(method)),target(path,path+strlen(path));
    Http req{WinHttpOpenRequest(conn.h,verb.c_str(),target.c_str(),nullptr,nullptr,nullptr,0)};
    if(!req.h)return 0;
    DWORD off=WINHTTP_DISABLE_REDIRECTS|WINHTTP_DISABLE_COOKIES|WINHTTP_DISABLE_AUTHENTICATION;
    if(!WinHttpSetOption(req.h,WINHTTP_OPTION_DISABLE_FEATURE,&off,sizeof(off)))return 0;
    DWORD receive=DWORD(wait);
    WinHttpSetOption(req.h,WINHTTP_OPTION_RECEIVE_RESPONSE_TIMEOUT,&receive,sizeof(receive));
    if(!WinHttpSendRequest(req.h,nullptr,0,body.empty()?nullptr:const_cast<char*>(body.data()),DWORD(body.size()),DWORD(body.size()),0) ||
       !WinHttpReceiveResponse(req.h,nullptr))return 0;
    DWORD status=0,size=sizeof(status);
    if(!WinHttpQueryHeaders(req.h,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,nullptr,&status,&size,nullptr))return 0;
    char block[4096];DWORD n=0;
    for(;;){
        if(!WinHttpReadData(req.h,block,sizeof(block),&n))return 0;
        if(!n)return long(status);
        if(!chunk(block,n))return 0;
    }
}
#endif
}
