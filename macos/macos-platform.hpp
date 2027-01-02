#pragma once
// The original drawing and calendar code uses fixed Win32 data layouts.
// These small value types keep that code independent of AppKit and Objective-C.
#include <functional>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <cwctype>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>
#include "win32.hpp"
#include <unistd.h>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>

constexpr bool IS_HIGH_SURROGATE(wchar_t c){return c>=0xd800 && c<=0xdbff;}
constexpr bool IS_LOW_SURROGATE(wchar_t c){return c>=0xdc00 && c<=0xdfff;}
constexpr int LF_FACESIZE=32;
inline int MulDiv(int n,int a,int b){return b?int(std::round(double(n)*a/b)):-1;}
inline bool IsCharAlphaW(wchar_t c){return std::iswalpha(c);}
inline bool IsCharUpperW(wchar_t c){return std::iswupper(c);}
inline void CharLowerBuffW(wchar_t* p,unsigned n){
    for(unsigned i=0;i<n;i++)p[i]=std::towlower(p[i]);
}
inline void CharUpperBuffW(wchar_t* p,unsigned n){
    for(unsigned i=0;i<n;i++)p[i]=std::towupper(p[i]);
}
inline int _wtoi(const wchar_t* s){return int(wcstol(s,nullptr,10));}
inline double _wtof(const wchar_t* s){return wcstod(s,nullptr);}
template<size_t N> int wcscpy_s(wchar_t (&out)[N],const wchar_t* s){wcsncpy(out,s,N-1);out[N-1]=0;return 0;}
inline int _wcsicmp(const wchar_t* a,const wchar_t* b){
    while(*a && towlower(*a)==towlower(*b)){++a;++b;}
    return int(towlower(*a))-int(towlower(*b));
}

struct SYSTEMTIME {WORD wYear,wMonth,wDayOfWeek,wDay,wHour,wMinute,wSecond,wMilliseconds;};
struct FILETIME {DWORD dwLowDateTime,dwHighDateTime;};
struct ZoneId {const char* name;};
// Windows' own names for the few places on the Newswire clocks.
struct DYNAMIC_TIME_ZONE_INFORMATION:ZoneId {wchar_t TimeZoneKeyName[128];};
DWORD EnumDynamicTimeZoneInformation(DWORD,DYNAMIC_TIME_ZONE_INFORMATION*);
void GetSystemTime(SYSTEMTIME*);
bool FileTimeToSystemTime(const FILETIME*,SYSTEMTIME*);
bool SystemTimeToFileTime(const SYSTEMTIME*,FILETIME*);
bool SystemTimeToTzSpecificLocalTimeEx(const ZoneId*,const SYSTEMTIME*,SYSTEMTIME*);
void GetSystemTimeAsFileTime(FILETIME*);
int GetDateFormatEx(const wchar_t*,int,const SYSTEMTIME*,const wchar_t*,wchar_t*,int,void*);
inline DWORD GetCurrentProcessId(){return DWORD(getpid());}
inline ULONGLONG GetTickCount64(){
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

constexpr int CP_UTF8=65001,MB_ERR_INVALID_CHARS=8;
int MultiByteToWideChar(int,int,const char*,int,wchar_t*,int);
int WideCharToMultiByte(int,int,const wchar_t*,int,char*,int,void*,void*);
namespace mac {
std::string utf8(std::wstring_view);
std::wstring wide(std::string_view);
std::string path(std::wstring_view);
bool writeFile(const std::wstring&,const std::string&);
std::string download(const wchar_t*,const std::wstring&,size_t,bool,unsigned*,bool quick=false,bool follow=false);
std::wstring language(const std::wstring&);
std::wstring decompose(const std::wstring&);
std::vector<uint32_t> radarImage(const std::string&);
std::vector<uint32_t> picture(const std::string&,int& width,int& height);
void play(const void*,size_t);
bool offline();
std::string loopback(int port,const wchar_t* path);
bool ollamaApp(bool open); // Whether Ollama is installed, opening it if asked.
long ollama(const char* method,const char* path,const std::string& body,long seconds,
            const std::function<bool(const char*,size_t)>& chunk);
}
// Text files are always UTF-8 here, so the Windows "ccs=" suffix is not needed.
inline FILE* _wfopen(const wchar_t* file,const wchar_t* mode){
    auto m=mac::utf8(mode);
    if(auto comma=m.find(',');comma!=std::string::npos)m.resize(comma);
    return fopen(mac::path(file).c_str(),m.c_str());
}

// Small files, enough for the settings and request counts.
#define INVALID_HANDLE_VALUE (reinterpret_cast<HANDLE>(intptr_t(-1)))
constexpr DWORD GENERIC_READ=1,GENERIC_WRITE=2,FILE_SHARE_READ=1,OPEN_EXISTING=3,CREATE_ALWAYS=2,FILE_ATTRIBUTE_NORMAL=128,
    INVALID_FILE_ATTRIBUTES=0xffffffff,FILE_ATTRIBUTE_DIRECTORY=16,FILE_ATTRIBUTE_REPARSE_POINT=1024,MOVEFILE_REPLACE_EXISTING=1;
HANDLE CreateFileW(LPCWSTR,DWORD access,DWORD,void*,DWORD,DWORD,HANDLE);
bool ReadFile(HANDLE,void*,DWORD,DWORD* got,void*);
bool WriteFile(HANDLE,const void*,DWORD,DWORD* put,void*);
bool CloseHandle(HANDLE);
DWORD GetFileAttributesW(LPCWSTR);
bool MoveFileExW(LPCWSTR,LPCWSTR,DWORD);
bool DeleteFileW(LPCWSTR);
bool CopyFileW(LPCWSTR,LPCWSTR,WBOOL keep);
HANDLE ShellExecuteW(HWND,LPCWSTR,LPCWSTR url,LPCWSTR,LPCWSTR,int);

// The bundled licenses and maps, by the numbers in hud.rc.
struct HRSRC__;using HRSRC=HRSRC__*;
#define RT_RCDATA MAKEINTRESOURCEW(10)
inline HRSRC FindResourceW(HINSTANCE,LPCWSTR id,LPCWSTR){return reinterpret_cast<HRSRC>(uintptr_t(id));}
inline HANDLE LoadResource(HINSTANCE,HRSRC id){return reinterpret_cast<HANDLE>(id);}
const void* LockResource(HANDLE id);
DWORD SizeofResource(HINSTANCE,HRSRC id);
namespace mac {
// Bundled bytes live for the entire process. Map tiles retain views into them.
std::string_view resource(int id);
std::vector<std::pair<std::wstring,std::string>> userSkins();
bool unpack(const BYTE*,size_t,char*,size_t);
}
