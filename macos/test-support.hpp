#pragma once
// A few more Windows calls, which only the shared tests in src/tests/ use.
#include "win32-private.hpp"
#include <future>
#include <thread>
#include <commctrl.h>
constexpr int MAX_PATH=1024;
constexpr DWORD CREATE_NEW=1;
constexpr UINT QS_ALLINPUT=0x4FF,TB_THUMBTRACK=5,CBN_SELENDCANCEL=10;
inline void Sleep(DWORD ms){std::this_thread::sleep_for(std::chrono::milliseconds(ms));}
inline bool CreateDirectoryW(LPCWSTR path,void*){std::error_code e;return std::filesystem::create_directory(mac::path(path),e);}
inline bool RemoveDirectoryW(LPCWSTR path){return rmdir(mac::path(path).c_str())==0;}
inline bool UnregisterClassW(LPCWSTR,HINSTANCE){return true;}
inline DWORD GetTempPathW(DWORD n,LPWSTR out){
    auto p=std::filesystem::temp_directory_path().wstring();
    if(p.empty() || p.back()!=L'/')p+=L'/';
    if(p.size()>=n)return 0;
    wcscpy(out,p.c_str());return DWORD(p.size());
}
inline UINT GetTempFileNameW(LPCWSTR folder,LPCWSTR prefix,UINT,LPWSTR out){
    static int count=0;
    auto p=std::wstring(folder)+prefix+std::to_wstring(getpid())+L"-"+std::to_wstring(++count)+L".tmp";
    if(p.size()>=size_t(MAX_PATH) || !mac::writeFile(p,""))return 0;
    wcscpy(out,p.c_str());return UINT(count);
}
inline HWND FindWindowExW(HWND parent,HWND after,LPCWSTR type,LPCWSTR title){
    for(auto w=after?GetWindow(after,GW_HWNDNEXT):GetWindow(parent,GW_CHILD);w;w=GetWindow(w,GW_HWNDNEXT)){
        wchar_t name[256]{},text[1024]{};
        GetClassNameW(w,name,256);GetWindowTextW(w,text,1024);
        if((!type || !_wcsicmp(type,name)) && (!title || !wcscmp(title,text)))return w;
    }
    return nullptr;
}
inline UINT GetDlgItemInt(HWND w,int id,WBOOL*,WBOOL){
    wchar_t text[64]{};GetWindowTextW(GetDlgItem(w,id),text,64);return UINT(_wtoi(text));
}
constexpr int PixelFormat32bppARGB=0;
namespace mac {std::string testPng(const uint32_t* pixels,int w,int h);} // blue first, with transparency
// PeekMessageW looks at everything itself, so a short rest is enough here.
inline DWORD MsgWaitForMultipleObjects(DWORD,const HANDLE*,WBOOL,DWORD ms,DWORD){Sleep(std::min<DWORD>(ms,5));return 0;}
