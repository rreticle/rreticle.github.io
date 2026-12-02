#pragma once
// Minimal Windows x64 ABI declarations for a freestanding, SDK-free build.
typedef unsigned char BYTE; typedef unsigned short WORD; typedef unsigned int UINT,DWORD,COLORREF; typedef int BOOL,LONG; typedef unsigned long long UPTR,WPARAM; typedef long long LPARAM,LRESULT; typedef unsigned long long SIZE_T; typedef void *HANDLE,*HWND,*HINSTANCE,*HICON,*HCURSOR,*HBRUSH,*HDC,*HRGN,*HFONT,*HGDIOBJ,*HMENU,*HKEY,*HMODULE; typedef const wchar_t *LPCWSTR; typedef wchar_t *LPWSTR;
#define WINAPI __stdcall
#define IMPORT __declspec(dllimport)
#define FALSE 0
#define RGB(r,g,b) ((COLORREF)((BYTE)(r)|((WORD)(BYTE)(g)<<8)|((DWORD)(BYTE)(b)<<16)))
#define MAKEINTRESOURCEW(i) ((LPCWSTR)(UPTR)(WORD)(i))
typedef struct {LONG x,y;} POINT;
typedef struct {LONG left,top,right,bottom;} RECT;
typedef struct {HWND hwnd; UINT message; WPARAM wParam; LPARAM lParam; DWORD time; POINT pt; DWORD lPrivate;} MSG;
typedef LRESULT (WINAPI *WNDPROC)(HWND,UINT,WPARAM,LPARAM);
typedef struct {UINT cbSize,style; WNDPROC lpfnWndProc; int cbClsExtra,cbWndExtra; HINSTANCE hInstance; HICON hIcon; HCURSOR hCursor; HBRUSH hbrBackground; LPCWSTR lpszMenuName,lpszClassName; HICON hIconSm;} WNDCLASSEXW;
typedef struct {HDC hdc; BOOL fErase; RECT rcPaint; BOOL fRestore,fIncUpdate; BYTE rgbReserved[32];} PAINTSTRUCT;
typedef struct {DWORD cbSize; HWND hWnd; UINT uID,uFlags,uCallbackMessage; HICON hIcon; wchar_t szTip[128]; DWORD dwState,dwStateMask; wchar_t szInfo[256]; UINT uVersion; wchar_t szInfoTitle[64]; DWORD dwInfoFlags; BYTE guidItem[16]; HICON hBalloonIcon;} NOTIFYICONDATAW;
typedef struct {float v[3][3];} MAGTRANSFORM; typedef struct {float v[5][5];} MAGCOLOREFFECT;
#define WS_POPUP 0x80000000u
#define WS_CHILD 0x40000000
#define WS_VISIBLE 0x10000000
#define WS_CLIPCHILDREN 0x02000000
#define WS_EX_TOPMOST 8
#define WS_EX_TRANSPARENT 0x20
#define WS_EX_TOOLWINDOW 0x80
#define WS_EX_LAYERED 0x80000
#define WS_EX_NOACTIVATE 0x08000000
#define WM_DESTROY 2
#define WM_PAINT 15
#define WM_CLOSE 16
#define WM_ERASEBKGND 20
#define WM_DISPLAYCHANGE 0x7e
#define WM_NCHITTEST 0x84
#define WM_MOUSEACTIVATE 0x21
#define WM_TIMER 0x113
#define WM_HOTKEY 0x312
#define WM_LBUTTONUP 0x202
#define WM_LBUTTONDBLCLK 0x203
#define WM_RBUTTONUP 0x205
#define WM_APP 0x8000
#define WM_NULL 0
#define HTTRANSPARENT -1
#define MA_NOACTIVATE 3
#define SW_SHOW 5
#define SWP_NOACTIVATE 0x10
#define SWP_SHOWWINDOW 0x40
#define HWND_TOPMOST ((HWND)(long long)-1)
#define LWA_ALPHA 2
#define RGN_OR 2
#define SM_CXSCREEN 0
#define SM_CYSCREEN 1
#define SM_CXSMICON 49
#define SM_CYSMICON 50
#define IMAGE_ICON 1
#define LR_DEFAULTCOLOR 0
#define NIM_ADD 0
#define NIM_DELETE 2
#define NIF_MESSAGE 1
#define NIF_ICON 2
#define NIF_TIP 4
#define MF_STRING 0
#define MF_CHECKED 8
#define MF_GRAYED 1
#define MF_POPUP 0x10
#define MF_SEPARATOR 0x800
#define TPM_RIGHTBUTTON 2
#define TPM_RETURNCMD 0x100
#define MOD_ALT 1
#define MOD_CONTROL 2
#define MOD_NOREPEAT 0x4000
#define MB_OK 0
#define MB_YESNO 0x04
#define MB_ICONINFORMATION 0x40
#define MB_DEFBUTTON2 0x100
#define IDYES 6
#define MB_ICONERROR 0x10
#define MB_ICONQUESTION 0x20
#define ERROR_ALREADY_EXISTS 183
#define KEY_READ 0x20019
#define KEY_WRITE 0x20006
#define REG_BINARY 3
#define HKEY_CURRENT_USER ((HKEY)(long long)(int)0x80000001)
#define MW_FILTERMODE_EXCLUDE 0
#define WM_COPYDATA 0x004A
// Owner-drawn menu item (the accented Paste config entry).
#define MF_OWNERDRAW 0x100
#define WM_MEASUREITEM 0x2C
#define WM_DRAWITEM 0x2B
#define ODT_MENU 1
#define ODS_SELECTED 1
#define TRANSPARENT_BK 1
#define NULL_BRUSH 5
#define PS_SOLID 0
#define DT_SINGLELINE 0x20
#define DT_VCENTER 4
#define DT_LEFT 0
#define DT_NOPREFIX 0x800
#define SPI_GETNONCLIENTMETRICS 0x29
typedef struct {UINT CtlType,CtlID,itemID,itemWidth,itemHeight; UPTR itemData;} MEASUREITEMSTRUCT;
typedef struct {UINT CtlType,CtlID,itemID,itemAction,itemState; HWND hwndItem; HDC hDC; RECT rcItem; UPTR itemData;} DRAWITEMSTRUCT;
typedef struct {LONG lfHeight,lfWidth,lfEscapement,lfOrientation,lfWeight; BYTE lfItalic,lfUnderline,lfStrikeOut,lfCharSet,lfOutPrecision,lfClipPrecision,lfQuality,lfPitchAndFamily; wchar_t lfFaceName[32];} LOGFONTW;
typedef struct {UINT cbSize; int iBorderWidth,iScrollWidth,iScrollHeight,iCaptionWidth,iCaptionHeight; LOGFONTW lfCaptionFont; int iSmCaptionWidth,iSmCaptionHeight; LOGFONTW lfSmCaptionFont; int iMenuWidth,iMenuHeight; LOGFONTW lfMenuFont,lfStatusFont,lfMessageFont; int iPaddedBorderWidth;} NONCLIENTMETRICSW;
typedef struct {LONG cx,cy;} SIZE;
#define MIM_BACKGROUND 2
#define DT_CENTER 1
#define DT_RIGHT 2
typedef struct {DWORD cbSize,fMask,dwStyle; UINT cyMax; HBRUSH hbrBack; DWORD dwContextHelpID; UPTR dwMenuData;} MENUINFO;
#define MIIM_BITMAP 0x80
typedef struct {UINT cbSize,fMask,fType,fState,wID; HMENU hSubMenu; HANDLE hbmpChecked,hbmpUnchecked; UPTR dwItemData; LPWSTR dwTypeData; UINT cch; HANDLE hbmpItem;} MENUITEMINFOW;
typedef struct {DWORD biSize; LONG biWidth,biHeight; WORD biPlanes,biBitCount; DWORD biCompression,biSizeImage; LONG biXPelsPerMeter,biYPelsPerMeter; DWORD biClrUsed,biClrImportant;} BITMAPINFOHEADER;
typedef struct {BITMAPINFOHEADER bmiHeader; DWORD bmiColors[1];} BITMAPINFO;
struct COPYDATASTRUCT { UPTR dwData; DWORD cbData; void* lpData; };
struct OPENFILENAMEW { DWORD lStructSize; HWND hwndOwner; HINSTANCE hInstance; LPCWSTR lpstrFilter; LPWSTR lpstrCustomFilter; DWORD nMaxCustFilter,nFilterIndex; LPWSTR lpstrFile; DWORD nMaxFile; LPWSTR lpstrFileTitle; DWORD nMaxFileTitle; LPCWSTR lpstrInitialDir,lpstrTitle; DWORD Flags; WORD nFileOffset,nFileExtension; LPCWSTR lpstrDefExt; LPARAM lCustData; void* lpfnHook; LPCWSTR lpTemplateName; void* pvReserved; DWORD dwReserved,FlagsEx; };
#define DEF(ret,name,args) IMPORT ret WINAPI name args;
extern "C" {
DEF(DWORD,GetModuleFileNameW,(HMODULE,LPWSTR,DWORD)) DEF(HMODULE,GetModuleHandleW,(LPCWSTR)) DEF(DWORD,GetLastError,()) DEF(HANDLE,CreateMutexW,(void*,BOOL,LPCWSTR)) DEF(BOOL,CloseHandle,(HANDLE)) DEF(void,ExitProcess,(UINT)) DEF(HANDLE,CreateFileW,(LPCWSTR,DWORD,DWORD,void*,DWORD,DWORD,HANDLE)) DEF(DWORD,GetFileType,(HANDLE)) DEF(BOOL,ReadFile,(HANDLE,void*,DWORD,DWORD*,void*)) DEF(LPWSTR,GetCommandLineW,()) DEF(HANDLE,LocalFree,(HANDLE)) DEF(SIZE_T,GlobalSize,(HANDLE)) DEF(void*,GlobalLock,(HANDLE)) DEF(BOOL,GlobalUnlock,(HANDLE)) DEF(HANDLE,GlobalAlloc,(UINT,SIZE_T)) DEF(HANDLE,GlobalFree,(HANDLE)) DEF(HMODULE,LoadLibraryExW,(LPCWSTR,HANDLE,DWORD)) DEF(void*,GetProcAddress,(HMODULE,const char*))
DEF(WORD,RegisterClassExW,(const WNDCLASSEXW*)) DEF(HWND,CreateWindowExW,(DWORD,LPCWSTR,LPCWSTR,DWORD,int,int,int,int,HWND,HMENU,HINSTANCE,void*)) DEF(LRESULT,DefWindowProcW,(HWND,UINT,WPARAM,LPARAM)) DEF(BOOL,DestroyWindow,(HWND)) DEF(BOOL,SetWindowPos,(HWND,HWND,int,int,int,int,UINT)) DEF(BOOL,GetMessageW,(MSG*,HWND,UINT,UINT)) DEF(BOOL,TranslateMessage,(const MSG*)) DEF(LRESULT,DispatchMessageW,(const MSG*)) DEF(void,PostQuitMessage,(int)) DEF(BOOL,PostMessageW,(HWND,UINT,WPARAM,LPARAM)) DEF(LRESULT,SendMessageTimeoutW,(HWND,UINT,WPARAM,LPARAM,UINT,UINT,UPTR*)) DEF(HWND,FindWindowW,(LPCWSTR,LPCWSTR)) DEF(BOOL,SetForegroundWindow,(HWND)) DEF(BOOL,GetCursorPos,(POINT*)) DEF(int,GetSystemMetrics,(int)) DEF(BOOL,SetLayeredWindowAttributes,(HWND,COLORREF,BYTE,DWORD)) DEF(int,SetWindowRgn,(HWND,HRGN,BOOL)) DEF(BOOL,InvalidateRect,(HWND,const RECT*,BOOL)) DEF(HDC,BeginPaint,(HWND,PAINTSTRUCT*)) DEF(BOOL,EndPaint,(HWND,const PAINTSTRUCT*)) DEF(int,FillRect,(HDC,const RECT*,HBRUSH)) DEF(HANDLE,LoadImageW,(HINSTANCE,LPCWSTR,UINT,int,int,UINT)) DEF(BOOL,DestroyIcon,(HICON)) DEF(BOOL,RegisterHotKey,(HWND,int,UINT,UINT)) DEF(BOOL,UnregisterHotKey,(HWND,int)) DEF(UPTR,SetTimer,(HWND,UPTR,UINT,void*)) DEF(BOOL,KillTimer,(HWND,UPTR)) DEF(UINT,GetDoubleClickTime,()) DEF(BOOL,SetMenuItemBitmaps,(HMENU,UINT,UINT,HANDLE,HANDLE)) DEF(BOOL,SetMenuItemInfoW,(HMENU,UINT,BOOL,const MENUITEMINFOW*)) DEF(BOOL,SetMenuDefaultItem,(HMENU,UINT,UINT)) DEF(HMENU,CreatePopupMenu,()) DEF(BOOL,AppendMenuW,(HMENU,UINT,UPTR,LPCWSTR)) DEF(BOOL,DestroyMenu,(HMENU)) DEF(BOOL,TrackPopupMenu,(HMENU,UINT,int,int,int,HWND,const RECT*)) DEF(UINT,RegisterWindowMessageW,(LPCWSTR)) DEF(int,MessageBoxW,(HWND,LPCWSTR,LPCWSTR,UINT)) DEF(BOOL,SetProcessDpiAwarenessContext,(HANDLE)) DEF(BOOL,OpenClipboard,(HWND)) DEF(BOOL,CloseClipboard,()) DEF(HANDLE,GetClipboardData,(UINT)) DEF(BOOL,EmptyClipboard,()) DEF(HANDLE,SetClipboardData,(UINT,HANDLE)) DEF(BOOL,SystemParametersInfoW,(UINT,UINT,void*,UINT)) DEF(int,DrawTextW,(HDC,LPCWSTR,int,RECT*,UINT)) DEF(HDC,GetDC,(HWND)) DEF(int,ReleaseDC,(HWND,HDC)) DEF(UINT,GetDpiForWindow,(HWND)) DEF(BOOL,SetMenuInfo,(HMENU,const MENUINFO*))
DEF(HRGN,CreateRectRgn,(int,int,int,int)) DEF(int,CombineRgn,(HRGN,HRGN,HRGN,int)) DEF(BOOL,DeleteObject,(HGDIOBJ)) DEF(HANDLE,CreateBitmap,(int,int,UINT,UINT,const void*)) DEF(HANDLE,CreateDIBSection,(HDC,const BITMAPINFO*,UINT,void**,HANDLE,DWORD)) DEF(HBRUSH,CreateSolidBrush,(COLORREF)) DEF(HGDIOBJ,CreatePen,(int,int,COLORREF)) DEF(HGDIOBJ,SelectObject,(HDC,HGDIOBJ)) DEF(BOOL,RoundRect,(HDC,int,int,int,int,int,int)) DEF(int,SetBkMode,(HDC,int)) DEF(COLORREF,SetTextColor,(HDC,COLORREF)) DEF(HGDIOBJ,GetStockObject,(int)) DEF(HFONT,CreateFontIndirectW,(const LOGFONTW*)) DEF(BOOL,GetTextExtentPoint32W,(HDC,LPCWSTR,int,SIZE*))
DEF(HANDLE,ShellExecuteW,(HWND,LPCWSTR,LPCWSTR,LPCWSTR,LPCWSTR,int)) DEF(BOOL,Shell_NotifyIconW,(DWORD,NOTIFYICONDATAW*)) DEF(LPWSTR*,CommandLineToArgvW,(LPCWSTR,int*))
DEF(LONG,RegCreateKeyExW,(HKEY,LPCWSTR,DWORD,LPWSTR,DWORD,DWORD,void*,HKEY*,DWORD*)) DEF(LONG,RegOpenKeyExW,(HKEY,LPCWSTR,DWORD,DWORD,HKEY*)) DEF(LONG,RegDeleteKeyW,(HKEY,LPCWSTR)) DEF(LONG,RegQueryValueExW,(HKEY,LPCWSTR,DWORD*,DWORD*,BYTE*,DWORD*)) DEF(LONG,RegSetValueExW,(HKEY,LPCWSTR,DWORD,DWORD,const BYTE*,DWORD)) DEF(LONG,RegCloseKey,(HKEY))
DEF(BOOL,MagInitialize,()) DEF(BOOL,MagUninitialize,()) DEF(BOOL,MagSetWindowTransform,(HWND,MAGTRANSFORM*)) DEF(BOOL,MagSetColorEffect,(HWND,MAGCOLOREFFECT*)) DEF(BOOL,MagSetWindowSource,(HWND,RECT)) DEF(BOOL,MagSetWindowFilterList,(HWND,DWORD,int,HWND*))
DEF(BOOL,GetOpenFileNameW,(OPENFILENAMEW*))
}
#undef DEF
