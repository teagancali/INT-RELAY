// The tests of the Mac copy: the shared ones from tests/, then those for the Mac layer.
// build.sh links them into a separate program, never into the app itself.
#include "test-support.hpp"
#include "win32-user.hpp"
#import <Cocoa/Cocoa.h>
#include <ImageIO/ImageIO.h>
#include <iostream>

int sharedTests(int,char**); // tests/test.cpp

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

int runTests(){
    @autoreleasepool {
        mac::startApplication();
        mac::alwaysShown=true; // Windows that nobody sees would rest otherwise.
        char name[]="tests";char* args[]{name,nullptr};
        if(int bad=sharedTests(1,args))return bad;
        std::cout<<"All tests passed."<<std::endl;
        return 0;
    }
}
