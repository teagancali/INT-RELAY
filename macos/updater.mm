// Finds, downloads and installs a newer release from this project's own GitHub
// page. The Mac side of src/updater.cpp, with the same checks:
// a fixed address, the size and SHA-256 that GitHub lists, the settings left
// alone, and the old version put back when the new one does not start.
#include "updater.hpp"
#include "updater-mac.hpp"
#include "version.h"
#include "win32-user.hpp"
#import <Cocoa/Cocoa.h>
#import <CommonCrypto/CommonDigest.h>
#import <Security/Security.h>
#include <curl/curl.h>
#include <picojson.h>
#include <atomic>
#include <thread>
#include <unistd.h>

namespace hud::update {
using std::string;
namespace {
constexpr size_t maxPackage=256*1024*1024;
constexpr char repo[]="teagancali/INTMON";
NSString* const appName=@"INTMON.app";
// The identifier keeps the old name: macOS ties the login item, permissions
// and every copy up to 0.8.0 to it.
NSString* const identifier=@"io.github.teagancali.int-relay";
struct Progress {
    std::atomic<size_t> bytes{0};
    std::atomic<bool> cancel{false},verifying{false},done{false};
    const wchar_t* error=nullptr;
};
constexpr auto missing=L"The latest release has no Mac download yet. Try again later.";
void require(bool ok,const wchar_t* error){if(!ok)throw error;}
NSString* ns(const wstring& s){return @(mac::utf8(s).c_str());}
wstring label(const Version& v){ // The fourth number is only written when there is one.
    const auto text=format(L"v%u.%u.%u",v[0],v[1],v[2]);
    return v[3]?text+format(L".%u",v[3]):text;
}
string digits(const Version& v){return mac::utf8(label(v)).substr(1);}

// Only whole numbers without leading zeros: 1.2.3 or 1.2.3.4
bool parseVersion(const string& text,Version& out){
    size_t pos=0;
    out={};
    for(size_t i=0;i<out.size();++i){
        if(i==3 && pos==text.size())break;
        if(i && (pos>=text.size() || text[pos++]!='.'))return false;
        const auto start=pos;
        while(pos<text.size() && text[pos]>='0' && text[pos]<='9'){
            out[i]=out[i]*10+unsigned(text[pos++]-'0');
            if(out[i]>65535)return false;
        }
        if(pos==start || (pos>start+1 && text[start]=='0'))return false;
        if(i==3 && !out[i])return false; // 1.2.3, never 1.2.3.0
    }
    return pos==text.size() && out!=Version{};
}
// Nothing unless this really is a copy of INTMON.
Version bundleVersion(NSString* path){
    NSDictionary* info=[NSDictionary dictionaryWithContentsOfFile:[path stringByAppendingPathComponent:@"Contents/Info.plist"]];
    id name=info[@"CFBundleIdentifier"],number=info[@"CFBundleShortVersionString"];
    Version v{};
    if(![name isEqual:identifier] || ![number isKindOfClass:NSString.class] || !parseVersion([number UTF8String],v))return {};
    return v;
}
Version current(){
    static const auto v=bundleVersion(NSBundle.mainBundle.bundlePath);
    return v;
}

struct Transfer {
    Progress& state;
    size_t limit;
    const std::function<bool(const char*,size_t)>& sink;
    bool large=false,failed=false;
    static size_t write(char* data,size_t one,size_t n,void* self){
        auto& t=*static_cast<Transfer*>(self);
        n*=one;
        if(n>t.limit-t.state.bytes){t.large=true;return 0;}
        if(!t.sink(data,n)){t.failed=true;return 0;}
        t.state.bytes+=n;
        return n;
    }
    static int watch(void* self,curl_off_t,curl_off_t,curl_off_t,curl_off_t){return static_cast<Transfer*>(self)->state.cancel;}
};
// The address is built from fixed text and numbers. Redirects stay on HTTPS,
// and nothing that the release notes say is ever opened.
void get(Progress& state,const string& url,size_t limit,const std::function<bool(const char*,size_t)>& sink){
    const auto error=L"Couldn’t reach GitHub. Check your connection and try again.";
    require(!mac::offline(),error);
    std::unique_ptr<CURL,decltype(&curl_easy_cleanup)> curl(curl_easy_init(),curl_easy_cleanup);
    require(bool(curl),error);
    Transfer t{state,limit,sink};
    state.bytes=0;
    auto c=curl.get();
    curl_easy_setopt(c,CURLOPT_URL,url.c_str());
    curl_easy_setopt(c,CURLOPT_USERAGENT,mac::utf8(L"INTMON/" APP_VERSION).c_str());
    curl_easy_setopt(c,CURLOPT_FOLLOWLOCATION,1L);curl_easy_setopt(c,CURLOPT_MAXREDIRS,5L);
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
    curl_easy_setopt(c,CURLOPT_PROTOCOLS,long(CURLPROTO_HTTPS)); // The newer names are missing on macOS 13.
    curl_easy_setopt(c,CURLOPT_REDIR_PROTOCOLS,long(CURLPROTO_HTTPS));
#pragma clang diagnostic pop
    curl_easy_setopt(c,CURLOPT_NOSIGNAL,1L);curl_easy_setopt(c,CURLOPT_CONNECTTIMEOUT,8L);
    curl_easy_setopt(c,CURLOPT_LOW_SPEED_LIMIT,1L);curl_easy_setopt(c,CURLOPT_LOW_SPEED_TIME,20L);
    curl_easy_setopt(c,CURLOPT_WRITEFUNCTION,Transfer::write);curl_easy_setopt(c,CURLOPT_WRITEDATA,&t);
    curl_easy_setopt(c,CURLOPT_NOPROGRESS,0L);
    curl_easy_setopt(c,CURLOPT_XFERINFOFUNCTION,Transfer::watch);curl_easy_setopt(c,CURLOPT_XFERINFODATA,&t);
    const auto result=curl_easy_perform(c);
    require(!state.cancel,L"Cancelled");
    require(!t.large,L"The download is larger than expected.");
    require(!t.failed,L"Cannot save update. Check free space.");
    require(result==CURLE_OK,error);
    long code=0;
    curl_easy_getinfo(c,CURLINFO_RESPONSE_CODE,&code);
    require(code==200,L"GitHub couldn’t provide the update. Please try again later.");
}
Release latest(Progress& state){
    string response;
    get(state,string("https://api.github.com/repos/")+repo+"/releases/latest",1024*1024,
        [&](const char* data,size_t n){response.append(data,n);return true;});
    return parseRelease(response,false);
}

// A private folder beside the app, so the swap is two renames on one disk.
struct Stage {
    NSString* id=nil;
    NSString* folder=nil;
    NSString* file(NSString* name)const{return [folder stringByAppendingPathComponent:name];}
    void create(NSString* root){
        id=NSUUID.UUID.UUIDString;
        auto dir=[root stringByAppendingPathComponent:[@".relay-update-" stringByAppendingString:id]];
        require(mkdir(dir.fileSystemRepresentation,0700)==0,L"Please move INTMON to your Applications folder before updating.");
        folder=dir;
    }
    ~Stage(){
        if(!folder)return;
        // Never discard the only remaining backup if recovery was interrupted.
        for(NSString* name in @[@"package.zip",@"new",@"next.app",@"ready"])[NSFileManager.defaultManager removeItemAtPath:file(name) error:nil];
        rmdir(folder.fileSystemRepresentation);
    }
};
std::unique_ptr<Stage> pending;
Version pendingVersion{};

void download(Progress& p,Stage& stage,const Release& release){
    auto zip=stage.file(@"package.zip");
    {
        std::unique_ptr<FILE,decltype(&fclose)> out(fopen(zip.fileSystemRepresentation,"wbx"),fclose);
        require(bool(out),L"Cannot write the update. Check free space and folder permissions.");
        const auto number=digits(release.version);
        get(p,string("https://github.com/")+repo+"/releases/download/v"+number+"/INTMON-"+number+"-mac.zip",release.size,
            [&](const char* data,size_t n){return fwrite(data,1,n,out.get())==n;});
        require(fflush(out.get())==0,L"Cannot save update. Check free space.");
    }
    p.verifying=true;
    unpack(stage.folder.fileSystemRepresentation,release,&p.cancel);
}

long alert(NSString* title,NSString* text,NSArray<NSString*>* buttons,NSView* extra=nil){
    auto a=[NSAlert new];
    a.messageText=title;a.informativeText=text;a.accessoryView=extra;
    for(NSString* name in buttons)[a addButtonWithTitle:name];
    if(buttons.count>1)a.buttons.lastObject.keyEquivalent=@"\e";
    return mac::runAlert((__bridge void*)a);
}
// Work on its own thread while a small window shows how far it is.
template<class Work>
bool run(const wstring& title,size_t total,const Config& c,Work action){
    Progress work;
    auto p=&work;
    auto bar=[[NSProgressIndicator alloc] initWithFrame:NSMakeRect(0,0,260,20)];
    bar.indeterminate=!total;bar.maxValue=double(std::max<size_t>(1,total));
    [bar startAnimation:nil];
    auto a=[NSAlert new];
    a.messageText=ns(title);a.informativeText=total?@"0%":@"GitHub  ·  teagancali/INTMON";
    a.accessoryView=bar;
    auto cancel=[a addButtonWithTitle:ns(c.tr(L"Cancel"))];
    cancel.keyEquivalent=@"\e";
    auto verifying=ns(c.tr(L"Verifying download…"));
    auto timer=[NSTimer timerWithTimeInterval:.1 repeats:YES block:^(NSTimer*){
        if(p->done){[NSApp stopModalWithCode:NSModalResponseStop];return;}
        if(!total)return;
        const double bytes=double(p->bytes.load());
        bar.doubleValue=bytes;
        a.informativeText=p->verifying?verifying:[NSString stringWithFormat:@"%.0f%%     %.1f / %.1f MB",100*bytes/total,bytes/1e6,total/1e6];
    }];
    [NSRunLoop.currentRunLoop addTimer:timer forMode:NSModalPanelRunLoopMode];
    std::thread thread([&]{
        @autoreleasepool {
            try{action(work);}
            catch(const wchar_t* error){work.error=error;}
            catch(...){work.error=L"Could not finish the update. Please try again.";}
            work.done=true;
        }
    });
    const bool stopped=mac::runAlert((__bridge void*)a)!=NSModalResponseStop;
    if(stopped)work.cancel=true;
    thread.join();
    [timer invalidate];
    if(stopped)return false;
    if(work.error)throw work.error;
    return true;
}
bool validId(NSString* id){return id && [[NSUUID alloc] initWithUUIDString:id]!=nil;}
} // namespace

Release parseRelease(const string& response,bool needed){
    const auto bad=L"GitHub did not return a valid stable INTMON release.";
    picojson::value data;
    require(picojson::parse(data,response).empty() && data.is<picojson::object>(),bad);
    auto text=[](const picojson::value& v){return v.is<string>()?v.get<string>():string();};
    for(auto key:{"draft","prerelease"})
        require(data.get(key).is<bool>() && !data.get(key).get<bool>(),bad);
    Release release;
    const auto tag=text(data.get("tag_name"));
    require(!tag.empty() && tag[0]=='v' && parseVersion(tag.substr(1),release.version),bad);
    release.notes=mac::wide(text(data.get("body")));
    if(release.notes.size()>700)release.notes=release.notes.substr(0,697)+L"…";
    // Rebuilt from the numbers, never taken from the answer.
    const auto package="INTMON-"+digits(release.version)+"-mac.zip";
    require(data.get("assets").is<picojson::array>(),missing);
    for(auto& a:data.get("assets").get<picojson::array>()){
        if(!a.is<picojson::object>() || text(a.get("name"))!=package)continue;
        require(a.get("size").is<double>() && !release.size,missing);
        const auto size=a.get("size").get<double>();
        require(size>0 && size<=maxPackage && size==floor(size),missing);
        const auto hash=text(a.get("digest"));
        require(hash.size()==71 && hash.compare(0,7,"sha256:")==0 &&
                hash.find_first_not_of("0123456789abcdef",7)==string::npos,missing);
        release.size=size_t(size);release.digest=hash.substr(7);
    }
    require(!needed || release.size>0,missing);
    return release;
}
string sha256(const string& path){
    std::unique_ptr<FILE,decltype(&fclose)> f(fopen(path.c_str(),"rb"),fclose);
    if(!f)return {};
    CC_SHA256_CTX state;CC_SHA256_Init(&state);
    vector<char> block(1<<20);
    while(auto n=fread(block.data(),1,block.size(),f.get()))CC_SHA256_Update(&state,block.data(),CC_LONG(n));
    if(ferror(f.get()))return {};
    unsigned char bytes[CC_SHA256_DIGEST_LENGTH];CC_SHA256_Final(bytes,&state);
    string out;
    for(auto b:bytes){out+="0123456789abcdef"[b>>4];out+="0123456789abcdef"[b&15];}
    return out;
}
// Checks package.zip in the folder and leaves the new program as next.app.
void unpack(const string& folder,const Release& release,const std::atomic<bool>* cancel){
    @autoreleasepool {
        const auto error=L"Cannot unpack the update. Download it from the project page instead.";
        auto files=NSFileManager.defaultManager;
        auto root=@(folder.c_str()),zip=[root stringByAppendingPathComponent:@"package.zip"],fresh=[root stringByAppendingPathComponent:@"new"];
        require([[files attributesOfItemAtPath:zip error:nil] fileSize]==release.size && sha256(zip.fileSystemRepresentation)==release.digest,
                L"The download is incomplete or has changed. Please check for updates again.");
        auto tool=[NSTask new];
        tool.executableURL=[NSURL fileURLWithPath:@"/usr/bin/ditto"];
        tool.arguments=@[@"-x",@"-k",@"--noqtn",zip,fresh];
        tool.standardOutput=tool.standardError=NSFileHandle.fileHandleWithNullDevice;
        require([tool launchAndReturnError:nil],error);
        const auto start=GetTickCount64();
        while(tool.running){
            if((cancel && *cancel) || GetTickCount64()-start>60000){[tool terminate];[tool waitUntilExit];throw error;}
            usleep(50000);
        }
        require(tool.terminationStatus==0,error);
        // One app and nothing else. No links that could lead out of it.
        require([[files contentsOfDirectoryAtPath:fresh error:nil] isEqual:@[appName]],error);
        auto app=[fresh stringByAppendingPathComponent:appName];
        require([[files attributesOfItemAtPath:app error:nil].fileType isEqual:NSFileTypeDirectory],error);
        for(NSString* item in [files enumeratorAtPath:app]){
            auto type=[files attributesOfItemAtPath:[app stringByAppendingPathComponent:item] error:nil].fileType;
            require([type isEqual:NSFileTypeRegular] || [type isEqual:NSFileTypeDirectory],error);
        }
        verify(app.fileSystemRepresentation,release.version);
        require(rename(app.fileSystemRepresentation,[root stringByAppendingPathComponent:@"next.app"].fileSystemRepresentation)==0,error);
        [files removeItemAtPath:fresh error:nil];[files removeItemAtPath:zip error:nil];
    }
}
void verify(const string& app,const Version& version){
    @autoreleasepool {
        const auto error=L"The downloaded application does not match the release version.";
        auto path=@(app.c_str());
        require(bundleVersion(path)==version,error);
        SecStaticCodeRef code=nullptr;
        require(SecStaticCodeCreateWithPath((__bridge CFURLRef)[NSURL fileURLWithPath:path],kSecCSDefaultFlags,&code)==errSecSuccess,error);
        const auto sealed=SecStaticCodeCheckValidity(code,kSecCSCheckAllArchitectures|kSecCSStrictValidate,nullptr);
        CFRelease(code);
        require(sealed==errSecSuccess,L"The downloaded application is damaged. Please check for updates again.");
    }
}
// Two renames, undone in reverse when anything goes wrong.
bool replaceApp(const string& app,const string& folder,const std::function<bool()>& start){
    const auto next=folder+"/next.app",previous=folder+"/previous.app";
    if(rename(app.c_str(),previous.c_str())!=0)return false;
    const bool installed=rename(next.c_str(),app.c_str())==0;
    if(installed && start())return true;
    const bool restored=(!installed || rename(app.c_str(),next.c_str())==0) && rename(previous.c_str(),app.c_str())==0;
    require(restored,L"Could not fully restore the previous version. A copy of it is in the update folder.");
    return false;
}
// Opens the app and waits until it says that it runs. The same start options
// go along, so a copy with its own data folder keeps it.
bool launch(const string& app,const string& folder,const string& id,const vector<string>& options){
    @autoreleasepool {
        auto setup=NSWorkspaceOpenConfiguration.configuration;
        setup.createsNewApplicationInstance=YES;
        auto args=[NSMutableArray array];
        if(!id.empty())[args addObjectsFromArray:@[@"--updated",@(id.c_str())]];
        for(auto& s:options)[args addObject:@(s.c_str())];
        setup.arguments=args;
        __block NSRunningApplication* running=nil;
        auto opened=dispatch_semaphore_create(0);
        [NSWorkspace.sharedWorkspace openApplicationAtURL:[NSURL fileURLWithPath:@(app.c_str())] configuration:setup
            completionHandler:^(NSRunningApplication* a,NSError*){running=a;dispatch_semaphore_signal(opened);}];
        if(dispatch_semaphore_wait(opened,dispatch_time(DISPATCH_TIME_NOW,30*NSEC_PER_SEC)) || !running)return false;
        if(id.empty())return true;
        const auto ready=folder+"/ready";
        const auto pid=running.processIdentifier;
        auto alive=[&]{return pid>0 && kill(pid,0)==0;}; // An app that has already quit has no number.
        for(int i=0;i<300 && access(ready.c_str(),F_OK)!=0;++i){
            if(!alive())return access(ready.c_str(),F_OK)==0;
            usleep(100000);
        }
        // A slow but running app must not be replaced under its feet.
        return access(ready.c_str(),F_OK)==0 || alive();
    }
}

// For the tests: the state after "Install and restart", with a ZIP from this disk.
void prepare(const string& zip,const Release& release){
    auto stage=std::make_unique<Stage>();
    stage->create(NSBundle.mainBundle.bundlePath.stringByDeletingLastPathComponent);
    require([NSFileManager.defaultManager copyItemAtPath:@(zip.c_str()) toPath:stage->file(@"package.zip") error:nil],L"No package");
    unpack(stage->folder.fileSystemRepresentation,release);
    pendingVersion=release.version;
    pending=std::move(stage);
}

bool available(){return current()!=Version{};}
wstring currentVersion(){return L"v" APP_VERSION;}
std::optional<wstring> newer(){
    if(!available())return wstring();
    @autoreleasepool {
        try{
            Progress quiet;
            auto release=latest(quiet);
            return release.size && release.version>current()?label(release.version):wstring();
        }catch(...){return std::nullopt;} // Offline is not worth a message at launch.
    }
}
void show(HWND owner,HWND host,const Config& c,bool atLaunch){
    if(!available() || pending)return;
    @autoreleasepool {
        try{
            Release release;
            if(!run(c.tr(L"Checking for updates…"),0,c,[&](Progress& p){release=latest(p);}))return;
            if(release.version<=current()){
                if(!atLaunch)alert(ns(L"INTMON "+currentVersion()),ns(c.tr(L"You’re up to date.")),@[@"OK"]);
                return;
            }
            require(release.size>0,missing);
            const auto name=L"INTMON "+label(release.version);
            auto text=L"You have "+currentVersion()+format(L". The download is %.1f MB. Your settings and layouts stay as they are.",release.size/1e6);
            if(!release.notes.empty())text+=L"\n\n"+release.notes;
            if(alert(ns(name+L" is available"),ns(text),@[ns(c.tr(L"Download update")),atLaunch?@"Later":ns(c.tr(L"Cancel"))])!=NSAlertFirstButtonReturn)return;
            auto app=NSBundle.mainBundle.bundlePath;
            // macOS runs a freshly downloaded app from a hidden read-only place.
            require([app.lastPathComponent.pathExtension isEqual:@"app"] && ![app containsString:@"/AppTranslocation/"],
                    L"Please move INTMON to your Applications folder before updating.");
            auto stage=std::make_unique<Stage>();
            stage->create(app.stringByDeletingLastPathComponent);
            if(!run(name,release.size,c,[&](Progress& p){download(p,*stage,release);}))return;
            if(alert(ns(name),ns(c.tr(L"Download verified. Restart INTMON to install the update?")),
                     @[ns(c.tr(L"Install and restart")),ns(c.tr(L"Cancel"))])!=NSAlertFirstButtonReturn)return;
            require(IsWindow(host) && PostMessageW(host,WM_CLOSE,0,0),L"Cannot restart. Please quit INTMON and try again.");
            pendingVersion=release.version;
            pending=std::move(stage);
        }catch(const wchar_t* message){
            MessageBoxW(owner,message,L"INTMON",MB_OK|MB_ICONWARNING);
        }catch(...){
            MessageBoxW(owner,L"Unable to check for updates.",L"INTMON",MB_OK|MB_ICONWARNING);
        }
    }
}
// The new version runs. Tell the old one, which then tidies up and leaves.
void restarted(const wchar_t* args){
    @autoreleasepool {
        auto words=[ns(args) componentsSeparatedByString:@" "];
        if(words.count<2 || ![words[0] isEqual:@"--updated"] || !validId(words[1]))return;
        auto folder=[NSBundle.mainBundle.bundlePath.stringByDeletingLastPathComponent stringByAppendingPathComponent:[@".relay-update-" stringByAppendingString:words[1]]];
        struct stat info;
        if(lstat(folder.fileSystemRepresentation,&info) || !S_ISDIR(info.st_mode))return;
        const int f=open([folder stringByAppendingPathComponent:@"ready"].fileSystemRepresentation,O_CREAT|O_EXCL|O_WRONLY|O_NOFOLLOW,0600);
        if(f>=0)close(f);
    }
}
int finish(int code){
    if(!pending || code)return code;
    @autoreleasepool {
        const string app=NSBundle.mainBundle.bundlePath.fileSystemRepresentation,folder=pending->folder.fileSystemRepresentation;
        vector<string> options;
        auto args=NSProcessInfo.processInfo.arguments;
        for(NSUInteger i=1;i<args.count;++i){
            if([args[i] isEqual:@"--updated"]){++i;continue;}
            if([args[i] isEqual:@"--test"])continue; // The tests go through here too.
            options.push_back(args[i].UTF8String);
        }
        try{
            // Checked again, as time has passed since the download.
            require(pendingVersion>current(),L"Unable to reopen the verified update.");
            verify(folder+"/next.app",pendingVersion);
            require(replaceApp(app,folder,[&]{return launch(app,folder,pending->id.UTF8String,options);}),
                    L"Update failed. Your previous version was restored.");
            [NSFileManager.defaultManager removeItemAtPath:pending->file(@"previous.app") error:nil];
            pending.reset();
            return 0;
        }catch(const wchar_t* message){
            auto text=wstring(message);
            if(access((folder+"/previous.app").c_str(),F_OK)==0)text+=L"\n\n"+mac::wide(folder);
            MessageBoxW(nullptr,text.c_str(),L"INTMON",MB_OK|MB_ICONWARNING);
            if(bundleVersion(@(app.c_str()))==current())launch(app,{},{},options);
            pending.reset();
            return 1;
        }
    }
}
} // namespace hud::update
