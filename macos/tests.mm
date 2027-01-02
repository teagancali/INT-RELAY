// The tests of the Mac copy: the shared ones from src/tests/, then those for the Mac layer.
// build.sh links them into a separate program, never into the app itself.
#include "test-support.hpp"
#include "updater-mac.hpp"
#include "updater.hpp"
#include "win32-user.hpp"
#include "screensaver.hpp"
#import <Cocoa/Cocoa.h>
#include <ImageIO/ImageIO.h>
#include <iostream>
#include <csignal>

int sharedTests(int,char**); // src/tests/test.cpp
namespace hud { // media.mm
void notePlayer(NSString*,NSDictionary*);
Song nowPlaying();
}

std::string mac::testPng(const uint32_t* pixels,int w,int h){
    auto rgb=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    auto c=CGBitmapContextCreate(const_cast<uint32_t*>(pixels),w,h,8,size_t(w)*4,rgb,kCGBitmapByteOrder32Little|uint32_t(kCGImageAlphaPremultipliedFirst));
    auto image=CGBitmapContextCreateImage(c);
    auto data=CFDataCreateMutable(nullptr,0);
    auto file=CGImageDestinationCreateWithData(data,CFSTR("public.png"),1,nullptr);
    CGImageDestinationAddImage(file,image,nullptr);CGImageDestinationFinalize(file);
    std::string out(reinterpret_cast<const char*>(CFDataGetBytePtr(data)),size_t(CFDataGetLength(data)));
    CFRelease(file);CFRelease(data);CGImageRelease(image);CGContextRelease(c);CGColorSpaceRelease(rgb);
    return out;
}

// ---- The updater. Works in a temporary folder, with copies of the app just built. ----
#define EXPECT(x) do{if(!(x)){std::cerr<<"Failed at macos/tests.mm line "<<__LINE__<<": " #x "\n";return 1;}}while(0)
template<class F> static bool refused(F work){try{work();return false;}catch(const wchar_t*){return true;}}
static int shell(const std::string& line){return system(line.c_str());}
static int updater(bool restart){
    using namespace hud::update;
    const std::string digest(64,'a');
    auto answer=[&](const std::string& tag){
        return R"({"draft":false,"prerelease":false,"tag_name":")"+tag+R"(","assets":[{"name":"INTMON-)"+(tag.empty()?tag:tag.substr(1))+
            R"(-mac.zip","size":123,"digest":"sha256:)"+digest+R"("}]})";
    };
    auto good=parseRelease(answer("v1.10.12"));
    EXPECT(good.version>parseRelease(answer("v1.9.99")).version && good.size==123 && good.digest==digest);
    for(auto tag:{"","v","v1","v1.2.","v1.2.3-beta","v01.2.3","v1.2.65536","v1.2.3/..","v0.0.0"})EXPECT(refused([&]{parseRelease(answer(tag));}));
    auto change=[&](const char* from,const char* to){auto s=answer("v2.0.1");s.replace(s.find(from),strlen(from),to);return s;};
    for(auto& s:{change("aaaa","aaaX"),change("false","true"),change(":123,",":999999999,"),change("-mac.zip",".zip"),std::string("{}"),std::string("[")})
        EXPECT(refused([&]{parseRelease(s);}));
    EXPECT(!parseRelease(change("-mac.zip",".zip"),false).size);

    NSString* made=[NSTemporaryDirectory() stringByAppendingPathComponent:NSUUID.UUID.UUIDString];
    const std::string root=made.fileSystemRepresentation,q="'"+root+"'",app=root+"/INTMON.app",stage=root+"/stage",
        built=[NSBundle.mainBundle.bundlePath.stringByDeletingLastPathComponent stringByAppendingPathComponent:@"INTMON.app"].fileSystemRepresentation;
    // macOS lists every app it has opened, even a deleted one, so take the copy off its list first.
    struct Clean {
        NSString* path;
        ~Clean(){
            char full[PATH_MAX];
            if(realpath(path.fileSystemRepresentation,full))
                shell("/System/Library/Frameworks/CoreServices.framework/Frameworks/LaunchServices.framework/Support/lsregister -u '"+
                    std::string(full)+"/INTMON.app' >/dev/null 2>&1");
            [NSFileManager.defaultManager removeItemAtPath:path error:nil];
        }
    } clean{made};
    // A newer version, zipped the way build.sh does it.
    EXPECT(shell("mkdir -p "+q+"/stage "+q+"/new && cp -Rc '"+built+"' "+q+" && cp -Rc '"+built+"' "+q+"/new && cd "+q+
        "/new && plutil -replace CFBundleShortVersionString -string 9.9.9 'INTMON.app/Contents/Info.plist' && "
        "codesign --force --sign - 'INTMON.app' 2>/dev/null && ditto -c -k --norsrc --keepParent 'INTMON.app' ../good.zip")==0);
    auto pack=[&](const char* zip){
        shell("rm -rf "+q+"/stage/* && cp "+q+"/"+zip+" "+q+"/stage/package.zip");
        Release r;r.version={9,9,9};r.digest=sha256(root+"/"+zip);r.size=size_t([[NSFileManager.defaultManager attributesOfItemAtPath:[made stringByAppendingPathComponent:@(zip)] error:nil] fileSize]);
        return r;
    };
    auto r=pack("good.zip");
    auto wrong=r;++wrong.size;EXPECT(refused([&]{unpack(stage,wrong);}));
    wrong=r;wrong.digest=digest;EXPECT(refused([&]{unpack(stage,wrong);}));
    wrong=r;wrong.version={9,9,8};EXPECT(refused([&]{unpack(stage,wrong);}));
    // Changed after signing, a link inside, and an extra file beside the app.
    EXPECT(shell("cd "+q+"/new && echo x >>'INTMON.app/Contents/Resources/LICENSE' && ditto -c -k --norsrc --keepParent 'INTMON.app' ../changed.zip && "
        "ln -s /etc/hosts 'INTMON.app/Contents/Resources/link' && codesign --force --sign - 'INTMON.app' 2>/dev/null; "
        "ditto -c -k --norsrc --keepParent 'INTMON.app' ../link.zip && touch extra && ditto -c -k --norsrc . ../extra.zip")==0);
    for(auto zip:{"changed.zip","link.zip","extra.zip"}){auto bad=pack(zip);EXPECT(refused([&]{unpack(stage,bad);}));}
    r=pack("good.zip");unpack(stage,r);
    EXPECT(access((stage+"/package.zip").c_str(),F_OK)!=0);
    EXPECT(refused([&]{verify(app,{9,9,9});}));verify(stage+"/next.app",{9,9,9});
    // Not started: the old one is back. Started: the new one stays.
    EXPECT(!replaceApp(app,stage,[]{return false;}));EXPECT(refused([&]{verify(app,{9,9,9});}));verify(stage+"/next.app",{9,9,9});
    if(!restart){EXPECT(replaceApp(app,stage,[]{return true;}));verify(app,{9,9,9});return 0;}

    // For real: a broken program is rolled back, and the good one opens and answers.
    const std::string id=NSUUID.UUID.UUIDString.UTF8String,folder=root+"/.relay-update-"+id;
    EXPECT(shell("mv "+q+"/stage '"+folder+"' && mkdir "+q+"/data && printf '{\"name\":\"Chicago\",\"latitude\":41.85,\"longitude\":-87.65,\"checkUpdates\":false}' >"+q+"/data/norad-at-home.json && cd '"+folder+"' && mv next.app good.app && cp -Rc good.app next.app && "
        "printf '#!/bin/sh\\nexit 1\\n' >'next.app/Contents/MacOS/INTMON' && codesign --force --sign - next.app 2>/dev/null")==0);
    const std::vector<std::string> options{"--data",root+"/data","--offline","--startup"};
    auto open=[&]{return launch(app,folder,id,options);};
    EXPECT(!replaceApp(app,folder,open));EXPECT(refused([&]{verify(app,{9,9,9});}));
    EXPECT(shell("cd '"+folder+"' && rm -rf next.app && mv good.app next.app")==0);
    EXPECT(replaceApp(app,folder,open));verify(app,{9,9,9});
    EXPECT(access((folder+"/ready").c_str(),F_OK)==0);
    // Closes the copies in this folder, whose name is unique, and waits until they are gone.
    const std::string name="'"+std::string(made.lastPathComponent.UTF8String)+"/INTMON.app/Contents'";
    // A copy closed while its icon is still arriving leaves a dead icon in the Dock, so wait first.
    auto close=[&]{return shell("sleep 3; pkill -f "+name+" && for i in $(seq 50); do pgrep -f "+name+" >/dev/null || { sleep 1; exit 0; }; sleep .1; done; exit 1")==0;};
    EXPECT(close());
    // The whole way: this program, inside an old copy, replaces and reopens itself.
    // An installed copy still under the old name takes the new ZIP in place.
    EXPECT(shell("cd "+q+" && rm -rf .relay-update-* 'INT RELAY.app' && cp -Rc '"+built+"' 'INT RELAY.app' && cp '"+NSBundle.mainBundle.executablePath.UTF8String+
        "' 'INT RELAY.app/Contents/MacOS/INTMON' && './INT RELAY.app/Contents/MacOS/INTMON' --test --install "+q+"/good.zip --data "+q+"/data --offline --startup")==0);
    verify(root+"/INT RELAY.app",{9,9,9}); // Updated in place, folder name and all.
    EXPECT(shell("cd "+q+" && ! ls -d .relay-update-* 2>/dev/null")==0);
    const std::string former="'"+std::string(made.lastPathComponent.UTF8String)+"/INT RELAY.app/Contents'";
    EXPECT(shell("sleep 3; pkill -f "+former+" && for i in $(seq 50); do pgrep -f "+former+" >/dev/null || { sleep 1; exit 0; }; sleep .1; done; exit 1")==0);
    std::cout<<"The update installed, restarted and was rolled back when broken."<<std::endl;
    return 0;
}

// What a player announces becomes the "now playing" reading, until it stops.
static int players(){
    hud::notePlayer(@"music",@{@"Player State":@"Playing",@"Name":@"Song",@"Artist":@"Band",@"Total Time":@180000});
    auto song=hud::nowPlaying();
    EXPECT(song.available() && song.title==L"Song" && song.artist==L"Band" && song.duration==180);
    hud::notePlayer(@"other",@{@"Player State":@"Paused"});
    EXPECT(hud::nowPlaying().available()); // Another player pausing changes nothing.
    hud::notePlayer(@"music",@{@"Player State":@"Paused"});
    EXPECT(!hud::nowPlaying().available());
    return 0;
}

// Moving a panel must not lose the Default layout at the next start.
static int defaultLayout(){
    auto folder=hud::settingsPath(false);folder.erase(folder.find_last_of(L"\\/")+1);
    const auto moved=folder+L"panel-layout.txt",kept=folder+L"panel-layouts-saved.txt";
    auto write=[](const std::wstring& path,const char* text){FILE* f=_wfopen(path.c_str(),L"w");if(f){fputs(text,f);fclose(f);}return f!=nullptr;};
    const std::vector<std::wstring> only{L"Default"},mine{L"Mine"};
    EXPECT(hud::layoutNames()==only);
    EXPECT(write(moved,"grid 24 512\n8368 8 0 8 8 6\n") && hud::layoutNames()==only);
    EXPECT(write(kept,"layout Mine\ngrid 24 512\n8368 8 0 8 8 6\n") && hud::layoutNames()==mine);
    EXPECT(write(kept,"") && hud::layoutNames().empty()); // Deleted on purpose, so it stays away.
    DeleteFileW(moved.c_str());DeleteFileW(kept.c_str());
    return 0;
}

// Every symbol the shared screens draw needs a Mac one.
static int symbolsHaveMacOnes(){
    const auto folder=[NSFileManager.defaultManager contentsOfDirectoryAtPath:@"src" error:nil];
    auto pattern=[NSRegularExpression regularExpressionWithPattern:@"\\\\u(e[0-9a-f]{3})" options:NSRegularExpressionCaseInsensitive error:nil];
    int seen=0;
    for(NSString* file in folder){
        NSString* text=[NSString stringWithContentsOfFile:[@"src" stringByAppendingPathComponent:file] encoding:NSUTF8StringEncoding error:nil];
        for(NSTextCheckingResult* found in [pattern matchesInString:text?:@"" options:0 range:NSMakeRange(0,text.length)]){
            const auto code=wchar_t(strtoul([text substringWithRange:[found rangeAtIndex:1]].UTF8String,nullptr,16));
            if(!mac::knownSymbol(code)){std::cerr<<"No Mac symbol for "<<[text substringWithRange:[found rangeAtIndex:0]].UTF8String<<" in "<<file.UTF8String<<std::endl;return 1;}
            ++seen;
        }
    }
    EXPECT(seen>20); // Run from the project folder, as build.sh does.
    return 0;
}

int runTests(){
    @autoreleasepool {
        mac::startApplication();
        mac::alwaysShown=true; // Windows that nobody sees would rest otherwise.
        // Started by the restart test below, from inside a copy of the app.
        auto words=NSProcessInfo.processInfo.arguments;
        if(const auto at=[words indexOfObject:@"--install"];at!=NSNotFound && at+1<words.count){
            const std::string zip=words[at+1].fileSystemRepresentation;
            hud::update::Release r;r.version={9,9,9};r.digest=hud::update::sha256(zip);
            r.size=size_t([[NSFileManager.defaultManager attributesOfItemAtPath:words[at+1] error:nil] fileSize]);
            try{hud::update::prepare(zip,r);return hud::update::finish(0);}
            catch(const wchar_t* error){std::cerr<<mac::utf8(error)<<std::endl;return 1;}
        }
        // tests --test --restart also opens a real updated copy for a moment.
        const bool restart=[NSProcessInfo.processInfo.arguments containsObject:@"--restart"];
        if(int bad=updater(restart))return bad;
        if(restart)return 0;
        char name[]="tests";char* args[]{name,nullptr};
        if(int bad=symbolsHaveMacOnes())return bad;
        if(int bad=defaultLayout())return bad;
        if(int bad=players())return bad;
        if(int bad=sharedTests(1,args))return bad;
        std::cout<<"All tests passed."<<std::endl;
        return 0;
    }
}
