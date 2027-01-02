// The Mac entry point, and the few parts that Windows does its own way.
#include "hud.hpp"
#include "screensaver.hpp"
#include "windows-saver.hpp"
#include "app.hpp"
#import <Cocoa/Cocoa.h>
#import <ServiceManagement/ServiceManagement.h>
#include <clocale>
#include <csignal>
#include <fstream>

// macos/build.sh --test links the tests into a copy of the app instead of this.
__attribute__((weak)) int runTests(){fputs("Run macos/build.sh --test\n",stderr);return 2;}

namespace hud {
// Windows starts a separate .scr program. Here the saver runs inside the app.
SaverCommand SaverCommand::parse(const wchar_t*){return {};}
SaverSetup SaverSetup::beside(const wstring&){return {};}
bool SaverSetup::available() const{return false;}
bool SaverSetup::install(HWND,decltype(&ShellExecuteExW)) const{return false;}
int runPreview(HINSTANCE,HWND){return 0;}

// Open at login, through the switch in System Settings.
StartupShortcut StartupShortcut::currentUser(){return {L"login item",L""};}
bool StartupShortcut::upgradeLegacyLink(const StartupShortcut&,const wchar_t*) const{return false;}
bool StartupShortcut::enabled() const{return SMAppService.mainAppService.status==SMAppServiceStatusEnabled;}
bool StartupShortcut::setEnabled(bool on) const{
    @autoreleasepool {
        // A copy running on test data must never change what opens at login.
        if([NSProcessInfo.processInfo.arguments containsObject:@"--data"])return false;
        auto item=SMAppService.mainAppService;
        return on?[item registerAndReturnError:nil]:[item unregisterAndReturnError:nil];
    }
}
wstring restorePreferences(const wstring&,const wstring& local,Config& c){
    if(!loadConfig(local,c)){c.color=c.skinPrimary();c.firstRun=true;}
    return local;
}
}

HANDLE ShellExecuteW(HWND,LPCWSTR,LPCWSTR url,LPCWSTR,LPCWSTR,int){
    @autoreleasepool {
        // Only web pages. Everything the app opens is one.
        if(!hud::reportUrl(url))return nullptr;
        auto link=[NSURL URLWithString:@(mac::utf8(url).c_str())];
        return link && [NSWorkspace.sharedWorkspace openURL:link]?reinterpret_cast<HANDLE>(intptr_t(33)):nullptr;
    }
}

struct TP_WORK {PTP_WORK_CALLBACK call;void* data;dispatch_group_t group;};
PTP_WORK CreateThreadpoolWork(PTP_WORK_CALLBACK call,void* data,void*){return new TP_WORK{call,data,dispatch_group_create()};}
void SubmitThreadpoolWork(PTP_WORK w){
    dispatch_group_async_f(w->group,dispatch_get_global_queue(QOS_CLASS_USER_INTERACTIVE,0),w,[](void* p){auto t=static_cast<TP_WORK*>(p);t->call(nullptr,t->data,t);});
}
void WaitForThreadpoolWorkCallbacks(PTP_WORK w,WBOOL){dispatch_group_wait(w->group,DISPATCH_TIME_FOREVER);}
void CloseThreadpoolWork(PTP_WORK w){delete w;}

// With --pictures and a folder, a USR1 signal runs the clicks and keys in its
// script.txt and saves PNGs of the windows there. The app draws the pictures
// itself, so tests need no screen recording permission.
// With the window closed the news is still being watched, so macOS must not put
// the app to sleep. The Mac itself may still sleep.
static void stayAwake(){
    static id<NSObject> watching;
    watching=[NSProcessInfo.processInfo beginActivityWithOptions:NSActivityUserInitiatedAllowingIdleSystemSleep reason:@"Watching for breaking news"];
}
static void watchForPictures(){
    auto args=NSProcessInfo.processInfo.arguments;
    const auto at=[args indexOfObject:@"--pictures"];
    if(at==NSNotFound || at+1>=args.count)return;
    std::string folder=args[at+1].fileSystemRepresentation;
    mac::alwaysShown=![args containsObject:@"--rest"];
    mac::background=[args containsObject:@"--background"];
    // A hidden test copy keeps the timing of one in front.
    static id<NSObject> awake;
    if(mac::background)awake=[NSProcessInfo.processInfo beginActivityWithOptions:NSActivityUserInitiatedAllowingIdleSystemSleep|NSActivityLatencyCritical reason:@"Test"];
    signal(SIGUSR1,SIG_IGN);
    static dispatch_source_t source=dispatch_source_create(DISPATCH_SOURCE_TYPE_SIGNAL,SIGUSR1,0,dispatch_get_main_queue());
    dispatch_source_set_event_handler(source,^{
        std::ifstream file(folder+"/script.txt");
        mac::script(std::string(std::istreambuf_iterator<char>(file),{}),folder);
    });
    dispatch_resume(source);
}

namespace hud { void observePlayers(); } // media.mm

int main(int argc,char** argv){
    // Layout files hold names in any language.
    setlocale(LC_CTYPE,"en_US.UTF-8");
    signal(SIGPIPE,SIG_IGN);
    std::wstring args;
    for(int i=1;i<argc;++i){
        if(!strcmp(argv[i],"--test"))return runTests();
        if(!args.empty())args+=L' ';
        args+=mac::wide(argv[i]);
    }
    @autoreleasepool {
        mac::startApplication();
        mac::onCommand=hud::macCommand;
        mac::frameMessage=hud::widgetMapReady;
        watchForPictures();stayAwake();
        hud::observePlayers(); // Without this, "now playing" stays empty.
        return hud::macRun(args.c_str());
    }
}
