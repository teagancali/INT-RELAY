#pragma once
// The windows, controls and drawing calls that INT RELAY's shared screens use.
// The Mac side answers them with AppKit, Core Graphics and Core Text, so the
// screens themselves stay the same code on both systems.
//
//   win32-gdi.mm   bitmaps, regions, fonts, text and copying pixels
//   win32-user.mm  windows, messages, timers, controls, menus and screens
//
// Sizes are always real pixels. Screen coordinates start at the top left.
#ifndef __OBJC__
// An old Apple type has the same name as the drawing code's own Rect.
#define Rect MacTypesRect
#include <MacTypes.h>
#undef Rect
#undef nil
#endif
#include <climits>
#include <cstddef>
#include <cstdint>
#include <type_traits>

#define CALLBACK
#define WINAPI
#define APIENTRY
#define TRUE 1
#define FALSE 0
#define SUCCEEDED(hr) ((hr)>=0)
#define FAILED(hr) ((hr)<0)

using BYTE=uint8_t;
using WORD=uint16_t;
using SHORT=int16_t;
using DWORD=uint32_t;
using LONG=long;
using ULONG=unsigned long;
using UINT=unsigned;
#ifndef __OBJC__
using BOOL=int;
#else
// Objective-C has its own BOOL. Both convert to and from int and bool.
#endif
using WBOOL=int;
using INT=int;
using HRESULT=int32_t;
constexpr HRESULT S_OK=0,S_FALSE=1;
using LONGLONG=long long;
using ULONGLONG=unsigned long long;
using WCHAR=wchar_t;
using LPWSTR=wchar_t*;
using LPCWSTR=const wchar_t*;
using LPVOID=void*;
using INT_PTR=intptr_t;
using UINT_PTR=uintptr_t;
using LONG_PTR=intptr_t;
using ULONG_PTR=uintptr_t;
using DWORD_PTR=uintptr_t;
using WPARAM=uintptr_t;
using LPARAM=intptr_t;
using LRESULT=intptr_t;
using COLORREF=uint32_t;
using ATOM=WORD;
using HANDLE=void*;
using HGDIOBJ=void*;
using HWND=struct HWND__*;
using HDC=struct HDC__*;
using HBITMAP=struct HBITMAP__*;
using HFONT=struct HFONT__*;
using HBRUSH=struct HBRUSH__*;
using HPEN=struct HPEN__*;
using HRGN=struct HRGN__*;
using HMENU=struct HMENU__*;
using HICON=struct HICON__*;
using HCURSOR=HICON;
using HINSTANCE=struct HINSTANCE__*;
using HMODULE=HINSTANCE;
using HMONITOR=struct HMONITOR__*;
using HDWP=struct HDWP__*;
using HGLOBAL=void*;

struct POINT {LONG x,y;};
struct SIZE {LONG cx,cy;};
struct RECT {LONG left,top,right,bottom;};
using LPRECT=RECT*;
using LPPOINT=POINT*;

constexpr WORD LOWORD(uintptr_t v){return WORD(v&0xffff);}
constexpr WORD HIWORD(uintptr_t v){return WORD((v>>16)&0xffff);}
constexpr LPARAM MAKELPARAM(int lo,int hi){return LPARAM(DWORD(WORD(lo))|DWORD(WORD(hi))<<16);}
constexpr WPARAM MAKEWPARAM(int lo,int hi){return WPARAM(DWORD(WORD(lo))|DWORD(WORD(hi))<<16);}
inline LPCWSTR MAKEINTRESOURCEW(int id){return reinterpret_cast<LPCWSTR>(uintptr_t(WORD(id)));}
#define GET_X_LPARAM(lp) int(short(LOWORD(lp)))
#define GET_Y_LPARAM(lp) int(short(HIWORD(lp)))
#define GET_WHEEL_DELTA_WPARAM(wp) int(short(HIWORD(wp)))

// ---- Rectangles ----
constexpr COLORREF RGB(unsigned r,unsigned g,unsigned b){return (r&255)|((g&255)<<8)|((b&255)<<16);}
constexpr BYTE GetRValue(COLORREF c){return BYTE(c);}
constexpr BYTE GetGValue(COLORREF c){return BYTE(c>>8);}
constexpr BYTE GetBValue(COLORREF c){return BYTE(c>>16);}
inline bool IsRectEmpty(const RECT* r){return r->right<=r->left || r->bottom<=r->top;}
inline bool IntersectRect(RECT* r,const RECT* a,const RECT* b){
    RECT out{a->left>b->left?a->left:b->left,a->top>b->top?a->top:b->top,
             a->right<b->right?a->right:b->right,a->bottom<b->bottom?a->bottom:b->bottom};
    const bool some=!IsRectEmpty(&out);
    *r=some?out:RECT{};
    return some;
}
inline bool UnionRect(RECT* r,const RECT* a,const RECT* b){
    if(IsRectEmpty(a)){*r=IsRectEmpty(b)?RECT{}:*b;return !IsRectEmpty(r);}
    if(IsRectEmpty(b)){*r=*a;return true;}
    *r={a->left<b->left?a->left:b->left,a->top<b->top?a->top:b->top,
        a->right>b->right?a->right:b->right,a->bottom>b->bottom?a->bottom:b->bottom};
    return true;
}
inline bool PtInRect(const RECT* r,POINT p){return p.x>=r->left && p.x<r->right && p.y>=r->top && p.y<r->bottom;}
inline bool EqualRect(const RECT* a,const RECT* b){
    return a->left==b->left && a->top==b->top && a->right==b->right && a->bottom==b->bottom;
}
inline bool OffsetRect(RECT* r,LONG x,LONG y){r->left+=x;r->right+=x;r->top+=y;r->bottom+=y;return true;}
inline bool InflateRect(RECT* r,LONG x,LONG y){r->left-=x;r->right+=x;r->top-=y;r->bottom+=y;return true;}
inline bool SetRect(RECT* r,LONG a,LONG b,LONG c,LONG d){*r={a,b,c,d};return true;}

// ---- Drawing ----
struct RGBQUAD {BYTE rgbBlue,rgbGreen,rgbRed,rgbReserved;};
struct BITMAPINFOHEADER {
    DWORD biSize;LONG biWidth,biHeight;WORD biPlanes,biBitCount;DWORD biCompression,biSizeImage;
    LONG biXPelsPerMeter,biYPelsPerMeter;DWORD biClrUsed,biClrImportant;
};
struct BITMAPINFO {BITMAPINFOHEADER bmiHeader;RGBQUAD bmiColors[1];};
struct BITMAP {LONG bmType,bmWidth,bmHeight,bmWidthBytes;WORD bmPlanes,bmBitsPixel;void* bmBits;};
struct BLENDFUNCTION {BYTE BlendOp,BlendFlags,SourceConstantAlpha,AlphaFormat;};
struct RGNDATAHEADER {DWORD dwSize,iType,nCount,nRgnSize;RECT rcBound;};
struct RGNDATA {RGNDATAHEADER rdh;alignas(RECT) char Buffer[1];};
struct TEXTMETRICW {LONG tmHeight,tmAscent,tmDescent,tmInternalLeading,tmExternalLeading,tmAveCharWidth,tmMaxCharWidth,tmWeight;};
struct LOGFONTW {
    LONG lfHeight,lfWidth,lfEscapement,lfOrientation,lfWeight;
    BYTE lfItalic,lfUnderline,lfStrikeOut,lfCharSet,lfOutPrecision,lfClipPrecision,lfQuality,lfPitchAndFamily;
    wchar_t lfFaceName[32];
};
enum {TRANSPARENT=1,OPAQUE=2};
enum {DEFAULT_CHARSET=1,OUT_DEFAULT_PRECIS=0,CLIP_DEFAULT_PRECIS=0,DEFAULT_QUALITY=0,ANTIALIASED_QUALITY=4,CLEARTYPE_QUALITY=5,DEFAULT_PITCH=0};
enum {FW_THIN=100,FW_LIGHT=300,FW_NORMAL=400,FW_MEDIUM=500,FW_SEMIBOLD=600,FW_BOLD=700};
enum {WHITE_BRUSH=0,BLACK_BRUSH=4,NULL_BRUSH=5,HOLLOW_BRUSH=5,WHITE_PEN=6,BLACK_PEN=7,NULL_PEN=8,SYSTEM_FONT=13,DEFAULT_GUI_FONT=17,DC_BRUSH=18,DC_PEN=19};
enum {PS_SOLID=0,DIB_RGB_COLORS=0,BI_RGB=0,HALFTONE=4,COLORONCOLOR=3};
enum : DWORD {SRCCOPY=0x00CC0020};
enum {NULLREGION=1,SIMPLEREGION=2,COMPLEXREGION=3,RGN_ERROR=0};
enum {RGN_AND=1,RGN_OR=2,RGN_XOR=3,RGN_DIFF=4,RGN_COPY=5};
enum {AC_SRC_OVER=0,AC_SRC_ALPHA=1};
enum : UINT {DT_LEFT=0,DT_TOP=0,DT_CENTER=1,DT_RIGHT=2,DT_VCENTER=4,DT_BOTTOM=8,DT_WORDBREAK=0x10,DT_SINGLELINE=0x20,
    DT_NOCLIP=0x100,DT_CALCRECT=0x400,DT_NOPREFIX=0x800,DT_EDITCONTROL=0x2000,DT_END_ELLIPSIS=0x8000};
enum {ETO_OPAQUE=2,ETO_CLIPPED=4};

HDC CreateCompatibleDC(HDC);
bool DeleteDC(HDC);
int SaveDC(HDC);
bool RestoreDC(HDC,int);
HBITMAP CreateCompatibleBitmap(HDC,int w,int h);
HBITMAP CreateDIBSection(HDC,const BITMAPINFO*,UINT,void** bits,HANDLE,DWORD);
HGDIOBJ SelectObject(HDC,HGDIOBJ);
bool DeleteObject(HGDIOBJ);
HGDIOBJ GetStockObject(int);
int GetObjectW(HANDLE,int,void*);
HBRUSH CreateSolidBrush(COLORREF);
HPEN CreatePen(int style,int width,COLORREF);
HFONT CreateFontW(int h,int w,int esc,int orient,int weight,DWORD italic,DWORD underline,DWORD strike,
                  DWORD charset,DWORD out,DWORD clip,DWORD quality,DWORD pitch,LPCWSTR face);
HFONT CreateFontIndirectW(const LOGFONTW*);
COLORREF SetTextColor(HDC,COLORREF);
COLORREF SetBkColor(HDC,COLORREF);
int SetBkMode(HDC,int);
COLORREF SetDCBrushColor(HDC,COLORREF);
COLORREF SetDCPenColor(HDC,COLORREF);
int SetTextCharacterExtra(HDC,int);
int SetStretchBltMode(HDC,int);
bool SetBrushOrgEx(HDC,int,int,POINT*);
bool SetViewportOrgEx(HDC,int,int,POINT*);
int FillRect(HDC,const RECT*,HBRUSH);
int FrameRect(HDC,const RECT*,HBRUSH);
bool DrawFocusRect(HDC,const RECT*);
bool MoveToEx(HDC,int,int,POINT*);
bool LineTo(HDC,int,int);
bool BitBlt(HDC,int x,int y,int w,int h,HDC src,int sx,int sy,DWORD);
bool StretchBlt(HDC,int x,int y,int w,int h,HDC src,int sx,int sy,int sw,int sh,DWORD);
int SetDIBitsToDevice(HDC,int x,int y,DWORD w,DWORD h,int sx,int sy,UINT start,UINT lines,const void*,const BITMAPINFO*,UINT);
int StretchDIBits(HDC,int x,int y,int w,int h,int sx,int sy,int sw,int sh,const void*,const BITMAPINFO*,UINT,DWORD);
int GetDIBits(HDC,HBITMAP,UINT start,UINT lines,void*,BITMAPINFO*,UINT);
int SetDIBits(HDC,HBITMAP,UINT start,UINT lines,const void*,const BITMAPINFO*,UINT);
int DrawTextW(HDC,LPCWSTR,int n,RECT*,UINT);
bool ExtTextOutW(HDC,int x,int y,UINT,const RECT*,LPCWSTR,UINT n,const int*);
bool GetTextExtentPoint32W(HDC,LPCWSTR,int n,SIZE*);
bool GetTextExtentExPointW(HDC,LPCWSTR,int n,int width,int* fit,int* dx,SIZE*);
bool GetTextMetricsW(HDC,TEXTMETRICW*);
bool GdiFlush();
HRGN CreateRectRgn(int,int,int,int);
HRGN CreateRectRgnIndirect(const RECT*);
HRGN CreateRoundRectRgn(int,int,int,int,int w,int h);
int CombineRgn(HRGN out,HRGN a,HRGN b,int mode);
int OffsetRgn(HRGN,int,int);
DWORD GetRegionData(HRGN,DWORD,RGNDATA*);
int SelectClipRgn(HDC,HRGN);
int IntersectClipRect(HDC,int,int,int,int);
int ExcludeClipRect(HDC,int,int,int,int);
int GetClipBox(HDC,RECT*);
bool RectVisible(HDC,const RECT*);
enum {DI_NORMAL=3,IMAGE_ICON=1,LR_SHARED=0x8000};
bool DrawIconEx(HDC,int x,int y,HICON,int w,int h,UINT,HBRUSH,UINT);

// ---- Windows and messages ----
using WNDPROC=LRESULT(*)(HWND,UINT,WPARAM,LPARAM);
using DLGPROC=INT_PTR(*)(HWND,UINT,WPARAM,LPARAM);
using TIMERPROC=void(*)(HWND,UINT,UINT_PTR,DWORD);
using SUBCLASSPROC=LRESULT(*)(HWND,UINT,WPARAM,LPARAM,UINT_PTR,DWORD_PTR);
using MONITORENUMPROC=WBOOL(*)(HMONITOR,HDC,LPRECT,LPARAM);
struct MSG {HWND hwnd;UINT message;WPARAM wParam;LPARAM lParam;DWORD time;POINT pt;};
struct WNDCLASSW {UINT style;WNDPROC lpfnWndProc;int cbClsExtra,cbWndExtra;HINSTANCE hInstance;HICON hIcon;HCURSOR hCursor;
    HBRUSH hbrBackground;LPCWSTR lpszMenuName,lpszClassName;};
struct CREATESTRUCTW {void* lpCreateParams;HINSTANCE hInstance;HMENU hMenu;HWND hwndParent;int cy,cx,y,x;LONG style;LPCWSTR lpszName,lpszClass;DWORD dwExStyle;};
struct PAINTSTRUCT {HDC hdc;WBOOL fErase;RECT rcPaint;};
struct MINMAXINFO {POINT ptReserved,ptMaxSize,ptMaxPosition,ptMinTrackSize,ptMaxTrackSize;};
struct WINDOWPOS {HWND hwnd,hwndInsertAfter;int x,y,cx,cy;UINT flags;};
struct WINDOWPLACEMENT {UINT length,flags,showCmd;POINT ptMinPosition,ptMaxPosition;RECT rcNormalPosition;};
struct TRACKMOUSEEVENT {DWORD cbSize,dwFlags;HWND hwndTrack;DWORD dwHoverTime;};
struct DRAWITEMSTRUCT {UINT CtlType,CtlID,itemID,itemAction,itemState;HWND hwndItem;HDC hDC;RECT rcItem;ULONG_PTR itemData;};
struct NMHDR {HWND hwndFrom;UINT_PTR idFrom;UINT code;};
struct NMCUSTOMDRAW {NMHDR hdr;DWORD dwDrawStage;HDC hdc;RECT rc;DWORD_PTR dwItemSpec;UINT uItemState;LPARAM lItemlParam;};
struct SCROLLINFO {UINT cbSize,fMask;int nMin,nMax;UINT nPage;int nPos,nTrackPos;};
struct INITCOMMONCONTROLSEX {DWORD dwSize,dwICC;};
struct MARGINS {int cxLeftWidth,cxRightWidth,cyTopHeight,cyBottomHeight;};
struct MONITORINFO {DWORD cbSize;RECT rcMonitor,rcWork;DWORD dwFlags;};
struct MONITORINFOEXW:MONITORINFO {wchar_t szDevice[32];};
struct GUID {DWORD Data1;WORD Data2,Data3;BYTE Data4[8];};
struct NOTIFYICONDATAW {DWORD cbSize;HWND hWnd;UINT uID,uFlags,uCallbackMessage;HICON hIcon;wchar_t szTip[128];
    DWORD dwState,dwStateMask;wchar_t szInfo[256];union {UINT uTimeout,uVersion;};wchar_t szInfoTitle[64];DWORD dwInfoFlags;GUID guidItem;};
struct CHOOSECOLORW {DWORD lStructSize;HWND hwndOwner;HWND hInstance;COLORREF rgbResult;COLORREF* lpCustColors;DWORD Flags;};

enum : UINT {
    WM_NULL=0,WM_CREATE=1,WM_DESTROY=2,WM_MOVE=3,WM_SIZE=5,WM_ACTIVATE=6,WM_SETFOCUS=7,WM_KILLFOCUS=8,WM_ENABLE=0x0A,
    WM_SETREDRAW=0x0B,WM_SETTEXT=0x0C,WM_GETTEXT=0x0D,WM_GETTEXTLENGTH=0x0E,WM_PAINT=0x0F,WM_CLOSE=0x10,WM_QUIT=0x12,WM_ERASEBKGND=0x14,WM_SHOWWINDOW=0x18,
    WM_ENDSESSION=0x16,WM_SETTINGCHANGE=0x1A,WM_SETCURSOR=0x20,WM_MOUSEACTIVATE=0x21,WM_GETMINMAXINFO=0x24,WM_DRAWITEM=0x2B,
    WM_SETFONT=0x30,WM_GETFONT=0x31,WM_WINDOWPOSCHANGING=0x46,WM_WINDOWPOSCHANGED=0x47,WM_NOTIFY=0x4E,WM_CONTEXTMENU=0x7B,
    WM_DISPLAYCHANGE=0x7E,WM_NCCREATE=0x81,WM_NCDESTROY=0x82,WM_NCCALCSIZE=0x83,WM_NCHITTEST=0x84,WM_NCPAINT=0x85,WM_NCACTIVATE=0x86,
    WM_GETDLGCODE=0x87,WM_NCLBUTTONDOWN=0xA1,WM_KEYDOWN=0x100,WM_KEYUP=0x101,WM_CHAR=0x102,WM_SYSKEYDOWN=0x104,WM_SYSKEYUP=0x105,
    WM_INITDIALOG=0x110,WM_COMMAND=0x111,WM_SYSCOMMAND=0x112,WM_TIMER=0x113,WM_HSCROLL=0x114,WM_VSCROLL=0x115,WM_UPDATEUISTATE=0x128,WM_QUERYUISTATE=0x129,
    WM_CTLCOLOREDIT=0x133,WM_CTLCOLORLISTBOX=0x134,WM_CTLCOLORBTN=0x135,WM_CTLCOLORSTATIC=0x138,
    WM_MOUSEMOVE=0x200,WM_LBUTTONDOWN=0x201,WM_LBUTTONUP=0x202,WM_LBUTTONDBLCLK=0x203,WM_RBUTTONDOWN=0x204,WM_RBUTTONUP=0x205,
    WM_MBUTTONDOWN=0x207,WM_MOUSEWHEEL=0x20A,WM_XBUTTONDOWN=0x20B,WM_MOUSEHWHEEL=0x20E,WM_CAPTURECHANGED=0x215,WM_POWERBROADCAST=0x218,
    WM_ENTERSIZEMOVE=0x231,WM_EXITSIZEMOVE=0x232,WM_MOUSELEAVE=0x2A3,WM_DPICHANGED=0x2E0,WM_PRINTCLIENT=0x318,WM_USER=0x400,WM_APP=0x8000
};
enum {PBT_APMRESUMEAUTOMATIC=0x12};
enum {WA_INACTIVE=0,WA_ACTIVE=1,WA_CLICKACTIVE=2};
enum {SIZE_RESTORED=0,SIZE_MINIMIZED=1,SIZE_MAXIMIZED=2};
enum {MA_ACTIVATE=1,MA_NOACTIVATE=3};
enum {HTTRANSPARENT=-1,HTNOWHERE=0,HTCLIENT=1,HTCAPTION=2,HTLEFT=10,HTRIGHT,HTTOP,HTTOPLEFT,HTTOPRIGHT,HTBOTTOM,HTBOTTOMLEFT,HTBOTTOMRIGHT};
enum : DWORD {WS_POPUP=0x80000000u,WS_CHILD=0x40000000,WS_VISIBLE=0x10000000,WS_DISABLED=0x08000000,WS_CLIPSIBLINGS=0x04000000,WS_CLIPCHILDREN=0x02000000,
    WS_CAPTION=0x00C00000,WS_BORDER=0x00800000,WS_VSCROLL=0x00200000,WS_SYSMENU=0x00080000,WS_THICKFRAME=0x00040000,WS_GROUP=0x00020000,WS_MINIMIZEBOX=0x00020000,
    WS_MAXIMIZEBOX=0x00010000,WS_TABSTOP=0x00010000};
enum : DWORD {WS_EX_TOPMOST=8,WS_EX_TRANSPARENT=0x20,WS_EX_TOOLWINDOW=0x80,WS_EX_CONTROLPARENT=0x10000,WS_EX_APPWINDOW=0x40000,WS_EX_LAYERED=0x80000,WS_EX_NOACTIVATE=0x08000000};
enum {CS_VREDRAW=1,CS_HREDRAW=2,CS_DBLCLKS=8,CS_DROPSHADOW=0x20000};
enum : UINT {SWP_NOSIZE=1,SWP_NOMOVE=2,SWP_NOZORDER=4,SWP_NOREDRAW=8,SWP_NOACTIVATE=0x10,SWP_FRAMECHANGED=0x20,SWP_SHOWWINDOW=0x40,SWP_HIDEWINDOW=0x80,SWP_NOOWNERZORDER=0x200};
enum {SW_HIDE=0,SW_SHOWNORMAL=1,SW_SHOWMINIMIZED=2,SW_SHOWMAXIMIZED=3,SW_MAXIMIZE=3,SW_SHOWNOACTIVATE=4,SW_SHOW=5,SW_MINIMIZE=6,SW_SHOWNA=8,SW_RESTORE=9,SW_SHOWDEFAULT=10};
enum : UINT {RDW_INVALIDATE=1,RDW_ERASE=4,RDW_NOCHILDREN=0x40,RDW_ALLCHILDREN=0x80,RDW_UPDATENOW=0x100,RDW_FRAME=0x400};
enum {GWLP_USERDATA=-21,GWLP_WNDPROC=-4,GWLP_ID=-12,GWL_STYLE=-16,GWL_EXSTYLE=-20,DWLP_USER=16};
enum {GW_HWNDNEXT=2,GW_HWNDPREV=3,GW_OWNER=4,GW_CHILD=5,GA_PARENT=1,GA_ROOT=2};
enum {TME_LEAVE=2,WPF_RESTORETOMAXIMIZED=2,PM_REMOVE=1,PM_NOREMOVE=0};
enum {VK_LBUTTON=1,VK_BACK=8,VK_TAB=9,VK_RETURN=13,VK_SHIFT=16,VK_CONTROL=17,VK_MENU=18,VK_ESCAPE=27,VK_SPACE=32,VK_PRIOR=33,VK_NEXT=34,VK_END=35,VK_HOME=36,
    VK_LEFT=37,VK_UP=38,VK_RIGHT=39,VK_DOWN=40,VK_DELETE=46,VK_F1=112,VK_F10=121,VK_F11=122,VK_OEM_COMMA=0xBC};
enum {WHEEL_DELTA=120};
enum {IDOK=1,IDCANCEL=2,IDYES=6,IDNO=7};
enum : UINT {MB_OK=0,MB_OKCANCEL=1,MB_YESNO=4,MB_ICONERROR=0x10,MB_ICONQUESTION=0x20,MB_ICONWARNING=0x30,MB_ICONINFORMATION=0x40,MB_DEFBUTTON2=0x100};
enum {SM_CXSCREEN=0,SM_CYSCREEN=1,SM_CXVSCROLL=2,SM_CXDRAG=68,SM_CYDRAG=69,SM_XVIRTUALSCREEN=76,SM_YVIRTUALSCREEN=77,SM_CXVIRTUALSCREEN=78,SM_CYVIRTUALSCREEN=79};
enum {MONITOR_DEFAULTTONULL=0,MONITOR_DEFAULTTOPRIMARY=1,MONITOR_DEFAULTTONEAREST=2,MONITORINFOF_PRIMARY=1,MDT_EFFECTIVE_DPI=0};
enum {SPI_GETCLIENTAREAANIMATION=0x1042,SPI_GETWORKAREA=0x30};
enum {SMTO_BLOCK=1,SMTO_ABORTIFHUNG=2};
enum {ERROR_SUCCESS=0,ERROR_ALREADY_EXISTS=183,ERROR_CLASS_ALREADY_EXISTS=1410};

// Controls
enum : DWORD {BS_PUSHBUTTON=0,BS_DEFPUSHBUTTON=1,BS_OWNERDRAW=0xB,BS_NOTIFY=0x4000,
    SS_LEFT=0,SS_CENTER=1,SS_RIGHT=2,SS_ICON=3,SS_OWNERDRAW=0xD,SS_REALSIZECONTROL=0x40,SS_NOPREFIX=0x80,SS_NOTIFY=0x100,SS_CENTERIMAGE=0x200,SS_ENDELLIPSIS=0x4000,
    ES_LEFT=0,ES_CENTER=1,ES_MULTILINE=4,ES_AUTOHSCROLL=0x80,ES_READONLY=0x800,ES_NUMBER=0x2000,
    CBS_DROPDOWNLIST=3,CBS_HASSTRINGS=0x200,LBS_NOTIFY=1,LBS_OWNERDRAWFIXED=0x10,LBS_HASSTRINGS=0x40,LBS_NOINTEGRALHEIGHT=0x100,
    TBS_HORZ=0,TBS_AUTOTICKS=1,TBS_NOTICKS=0x10};
enum {BN_CLICKED=0,BN_SETFOCUS=6,BN_KILLFOCUS=7,EN_SETFOCUS=0x100,EN_KILLFOCUS=0x200,EN_CHANGE=0x300,
    CBN_SELCHANGE=1,CBN_SETFOCUS=3,CBN_KILLFOCUS=4,CBN_DROPDOWN=7,CBN_CLOSEUP=8,CBN_SELENDOK=9,LBN_SELCHANGE=1,LBN_DBLCLK=2,LBN_SETFOCUS=4,LBN_KILLFOCUS=5,LB_ERR=-1,CB_ERR=-1};
enum : UINT {BM_CLICK=0xF5,EM_SETSEL=0xB1,EM_SETLIMITTEXT=0xC5,EM_SETCUEBANNER=0x1501,STM_SETICON=0x170,
    CB_ADDSTRING=0x143,CB_GETCURSEL=0x147,CB_RESETCONTENT=0x14B,CB_SETCURSEL=0x14E,CB_SHOWDROPDOWN=0x14F,CB_GETITEMDATA=0x150,CB_SETITEMDATA=0x151,
    CB_SETITEMHEIGHT=0x153,CB_GETDROPPEDSTATE=0x157,CB_SETDROPPEDWIDTH=0x160,CB_SETMINVISIBLE=0x1701,CB_GETCOUNT=0x146,CB_FINDSTRING=0x14C,CB_FINDSTRINGEXACT=0x158,
    LB_ADDSTRING=0x180,LB_RESETCONTENT=0x184,LB_SETCURSEL=0x186,LB_GETCURSEL=0x188,LB_GETCOUNT=0x18B,LB_GETTOPINDEX=0x18E,LB_GETITEMRECT=0x198,LB_SETTOPINDEX=0x197,LB_SETITEMHEIGHT=0x1A0,LB_ITEMFROMPOINT=0x1A9,
    TBM_GETPOS=WM_USER,TBM_GETRANGEMIN=WM_USER+1,TBM_GETRANGEMAX=WM_USER+2,TBM_SETPOS=WM_USER+5,TBM_SETRANGE=WM_USER+6,TBM_SETPAGESIZE=WM_USER+21,TBM_GETTHUMBRECT=WM_USER+25,TBM_GETCHANNELRECT=WM_USER+26};
enum : UINT {ODT_LISTBOX=2,ODT_COMBOBOX=3,ODT_BUTTON=4,ODT_STATIC=5,ODA_DRAWENTIRE=1,ODS_SELECTED=1,ODS_DISABLED=4,ODS_FOCUS=0x10,ODS_NOFOCUSRECT=0x200,UISF_HIDEFOCUS=1};
enum : UINT {NM_CUSTOMDRAW=UINT(-12),CDDS_PREPAINT=1,CDRF_DODEFAULT=0,CDRF_SKIPDEFAULT=4};
enum {SB_VERT=1,SB_LINEUP=0,SB_LINEDOWN,SB_PAGEUP,SB_PAGEDOWN,SB_THUMBPOSITION,SB_THUMBTRACK,SB_TOP,SB_BOTTOM,SB_ENDSCROLL};
enum : UINT {SIF_RANGE=1,SIF_PAGE=2,SIF_POS=4,SIF_DISABLENOSCROLL=8,SIF_TRACKPOS=16,SIF_ALL=23};
enum {ICC_BAR_CLASSES=4,ICC_STANDARD_CLASSES=0x4000};
#define TRACKBAR_CLASSW L"msctls_trackbar32"

ATOM RegisterClassW(const WNDCLASSW*);
UINT RegisterWindowMessageW(LPCWSTR);
HWND CreateWindowExW(DWORD ex,LPCWSTR cls,LPCWSTR text,DWORD style,int x,int y,int w,int h,HWND parent,HMENU id,HINSTANCE,void* param);
HWND CreateDialogParamW(HINSTANCE,LPCWSTR,HWND,DLGPROC,LPARAM);
bool DestroyWindow(HWND);
LRESULT DefWindowProcW(HWND,UINT,WPARAM,LPARAM);
LRESULT SendMessageW(HWND,UINT,WPARAM,LPARAM);
LRESULT SendDlgItemMessageW(HWND,int,UINT,WPARAM,LPARAM);
LRESULT SendMessageTimeoutW(HWND,UINT,WPARAM,LPARAM,UINT,UINT,DWORD_PTR*);
bool PostMessageW(HWND,UINT,WPARAM,LPARAM);
void PostQuitMessage(int);
int GetMessageW(MSG*,HWND,UINT,UINT);
bool PeekMessageW(MSG*,HWND,UINT,UINT,UINT);
bool TranslateMessage(const MSG*);
LRESULT DispatchMessageW(const MSG*);
bool IsDialogMessageW(HWND,MSG*);
UINT_PTR SetTimer(HWND,UINT_PTR,UINT,TIMERPROC);
bool KillTimer(HWND,UINT_PTR);
bool SetWindowSubclass(HWND,SUBCLASSPROC,UINT_PTR,DWORD_PTR);
bool RemoveWindowSubclass(HWND,SUBCLASSPROC,UINT_PTR);
LRESULT DefSubclassProc(HWND,UINT,WPARAM,LPARAM);
LONG_PTR SetWindowLongPtrW(HWND,int,LONG_PTR);
LONG_PTR GetWindowLongPtrW(HWND,int);
bool SetPropW(HWND,LPCWSTR,HANDLE);
HANDLE GetPropW(HWND,LPCWSTR);
HANDLE RemovePropW(HWND,LPCWSTR);
bool ShowWindow(HWND,int);
bool SetWindowPos(HWND,HWND after,int x,int y,int w,int h,UINT);
bool MoveWindow(HWND,int,int,int,int,WBOOL);
HDWP BeginDeferWindowPos(int);
HDWP DeferWindowPos(HDWP,HWND,HWND,int,int,int,int,UINT);
bool EndDeferWindowPos(HDWP);
bool GetWindowPlacement(HWND,WINDOWPLACEMENT*);
bool SetWindowPlacement(HWND,const WINDOWPLACEMENT*);
int SetWindowRgn(HWND,HRGN,WBOOL);
bool GetWindowRect(HWND,RECT*);
bool GetClientRect(HWND,RECT*);
bool ClientToScreen(HWND,POINT*);
bool ScreenToClient(HWND,POINT*);
int MapWindowPoints(HWND from,HWND to,POINT*,UINT);
bool AdjustWindowRectExForDpi(RECT*,DWORD,WBOOL,DWORD,UINT);
bool IsWindow(HWND);
bool IsWindowVisible(HWND);
bool IsWindowEnabled(HWND);
bool IsIconic(HWND);
bool IsZoomed(HWND);
// The Mac's own full screen, in a space of its own.
bool macFullScreen(HWND);
void macSetFullScreen(HWND,bool);
bool IsChild(HWND,HWND);
bool EnableWindow(HWND,WBOOL);
HWND GetParent(HWND);
HWND GetAncestor(HWND,UINT);
HWND GetWindow(HWND,UINT);
HWND GetDlgItem(HWND,int);
int GetDlgCtrlID(HWND);
bool SetDlgItemTextW(HWND,int,LPCWSTR);
HWND WindowFromPoint(POINT);
HWND FindWindowW(LPCWSTR,LPCWSTR);
int GetClassNameW(HWND,LPWSTR,int);
bool SetWindowTextW(HWND,LPCWSTR);
int GetWindowTextW(HWND,LPWSTR,int);
int GetWindowTextLengthW(HWND);
DWORD GetWindowThreadProcessId(HWND,DWORD*);
HWND SetFocus(HWND);
HWND GetFocus();
HWND SetCapture(HWND);
HWND GetCapture();
bool ReleaseCapture();
bool TrackMouseEvent(TRACKMOUSEEVENT*);
HWND GetForegroundWindow();
bool SetForegroundWindow(HWND);
inline bool AllowSetForegroundWindow(DWORD){return true;}
SHORT GetKeyState(int);
SHORT GetAsyncKeyState(int);
bool GetCursorPos(POINT*);
HCURSOR SetCursor(HCURSOR);
HDC GetDC(HWND);
int ReleaseDC(HWND,HDC);
HDC BeginPaint(HWND,PAINTSTRUCT*);
bool EndPaint(HWND,const PAINTSTRUCT*);
bool InvalidateRect(HWND,const RECT*,WBOOL);
bool ValidateRect(HWND,const RECT*);
bool RedrawWindow(HWND,const RECT*,HRGN,UINT);
bool UpdateWindow(HWND);
bool GetUpdateRect(HWND,RECT*,WBOOL);
int GetUpdateRgn(HWND,HRGN,WBOOL);
bool UpdateLayeredWindow(HWND,HDC,POINT*,SIZE*,HDC,POINT*,COLORREF,BLENDFUNCTION*,DWORD);
enum {ULW_ALPHA=2};
int SetScrollInfo(HWND,int,const SCROLLINFO*,WBOOL);
bool GetScrollInfo(HWND,int,SCROLLINFO*);
int GetScrollPos(HWND,int);
UINT GetDpiForWindow(HWND);
UINT GetDpiForSystem();
HRESULT GetDpiForMonitor(HMONITOR,int,UINT*,UINT*);
int GetSystemMetrics(int);
bool SystemParametersInfoW(UINT,UINT,void*,UINT);
HMONITOR MonitorFromWindow(HWND,DWORD);
HMONITOR MonitorFromRect(const RECT*,DWORD);
HMONITOR MonitorFromPoint(POINT,DWORD);
bool GetMonitorInfoW(HMONITOR,MONITORINFO*);
bool EnumDisplayMonitors(HDC,const RECT*,MONITORENUMPROC,LPARAM);
inline bool InitCommonControlsEx(const INITCOMMONCONTROLSEX*){return true;}
int MessageBoxW(HWND,LPCWSTR text,LPCWSTR title,UINT);
#define IDC_ARROW MAKEINTRESOURCEW(32512)
#define IDC_IBEAM MAKEINTRESOURCEW(32513)
#define IDC_HAND MAKEINTRESOURCEW(32649)
#define IDC_SIZENWSE MAKEINTRESOURCEW(32642)
#define IDC_SIZENESW MAKEINTRESOURCEW(32643)
#define IDC_SIZEWE MAKEINTRESOURCEW(32644)
#define IDC_SIZENS MAKEINTRESOURCEW(32645)
#define IDC_SIZEALL MAKEINTRESOURCEW(32646)
#define IDI_APPLICATION MAKEINTRESOURCEW(32512)
HCURSOR LoadCursorW(HINSTANCE,LPCWSTR);
HICON LoadIconW(HINSTANCE,LPCWSTR);
HANDLE LoadImageW(HINSTANCE,LPCWSTR,UINT,int,int,UINT);
inline HINSTANCE GetModuleHandleW(LPCWSTR){return nullptr;}
DWORD GetModuleFileNameW(HMODULE,LPWSTR,DWORD);
DWORD GetLastError();
#define HWND_TOP (static_cast<HWND>(nullptr))
#define HWND_BOTTOM (reinterpret_cast<HWND>(intptr_t(1)))
#define HWND_TOPMOST (reinterpret_cast<HWND>(intptr_t(-1)))
#define HWND_NOTOPMOST (reinterpret_cast<HWND>(intptr_t(-2)))
#define HWND_MESSAGE (reinterpret_cast<HWND>(intptr_t(-3)))

// Menus, the menu bar icon and system panels
enum : UINT {MF_STRING=0,MF_GRAYED=1,MF_DISABLED=2,MF_CHECKED=8,MF_POPUP=0x10,MF_SEPARATOR=0x800,TPM_RIGHTBUTTON=2,TPM_RETURNCMD=0x100};
HMENU CreatePopupMenu();
bool AppendMenuW(HMENU,UINT,UINT_PTR,LPCWSTR);
bool SetMenuDefaultItem(HMENU,UINT,UINT);
bool DestroyMenu(HMENU);
int TrackPopupMenu(HMENU,UINT,int x,int y,int,HWND,const RECT*);
enum : UINT {NIM_ADD=0,NIM_MODIFY=1,NIM_DELETE=2,NIM_SETVERSION=4,NIF_MESSAGE=1,NIF_ICON=2,NIF_TIP=4,NIF_INFO=0x10,NIF_SHOWTIP=0x80,NOTIFYICON_VERSION_4=4,
    NIN_SELECT=WM_USER,NIN_KEYSELECT=WM_USER+1};
bool Shell_NotifyIconW(DWORD,NOTIFYICONDATAW*);
enum : DWORD {CC_RGBINIT=1,CC_FULLOPEN=2};
bool ChooseColorW(CHOOSECOLORW*);
struct SHELLEXECUTEINFOW;
inline bool ShellExecuteExW(SHELLEXECUTEINFOW*){return false;}
inline HRESULT DwmSetWindowAttribute(HWND,DWORD,const void*,DWORD){return -1;}
inline HRESULT DwmExtendFrameIntoClientArea(HWND,const MARGINS*){return -1;}
inline HRESULT SetWindowTheme(HWND,LPCWSTR,LPCWSTR){return 0;}

// ---- Small system calls ----
union LARGE_INTEGER {struct {DWORD LowPart;int32_t HighPart;};LONGLONG QuadPart;};
enum : DWORD {CREATE_WAITABLE_TIMER_HIGH_RESOLUTION=2,TIMER_MODIFY_STATE=2,SYNCHRONIZE=0x100000,WAIT_OBJECT_0=0,WAIT_TIMEOUT=258,INFINITE=0xffffffffu};
// Frames are paced with the ordinary C++ clock here. See FrameTimer.
inline HANDLE CreateWaitableTimerExW(void*,LPCWSTR,DWORD,DWORD){return nullptr;}
inline bool SetWaitableTimer(HANDLE,const LARGE_INTEGER*,LONG,void*,void*,WBOOL){return false;}
inline DWORD WaitForSingleObject(HANDLE,DWORD){return WAIT_TIMEOUT;}
bool CloseHandle(HANDLE);
bool QueryPerformanceCounter(LARGE_INTEGER*);
bool QueryPerformanceFrequency(LARGE_INTEGER*);
enum : DWORD {MAP_COMPOSITE=0x40};
int FoldStringW(DWORD,LPCWSTR,int,LPWSTR,int);
inline int lstrlenW(LPCWSTR s){int n=0;while(s && s[n])++n;return n;}

namespace mac {
// Pixels behind a device context, for the painters that draw shapes on it.
struct CanvasView {
    uint32_t* pixels=nullptr;
    int pitch=0,width=0,height=0; // The whole picture, in pixels.
    POINT origin{};               // Where (0,0) of the device context is.
    const RECT* clip=nullptr;int clips=0;
};
CanvasView canvas(HDC);
void touched(HDC,const RECT* area=nullptr); // The area just drawn, in picture coordinates.
}

// Extra hands for a picture that is drawn in rows.
struct TP_WORK;using PTP_WORK=TP_WORK*;using PTP_CALLBACK_INSTANCE=void*;
using PTP_WORK_CALLBACK=void(*)(PTP_CALLBACK_INSTANCE,void*,PTP_WORK);
PTP_WORK CreateThreadpoolWork(PTP_WORK_CALLBACK,void*,void*);
void SubmitThreadpoolWork(PTP_WORK);
void WaitForThreadpoolWorkCallbacks(PTP_WORK,WBOOL cancel);
void CloseThreadpoolWork(PTP_WORK);
