#include "winmini.h"
#include "preset.h"

extern "C" void* memset(void* p,int c,SIZE_T n) {
    auto d=(volatile BYTE*)p; while(n--) *d++=(BYTE)c; return p;
}
extern "C" void* memcpy(void* p,const void* q,SIZE_T n) {
    auto d=(volatile BYTE*)p; auto s=(const volatile BYTE*)q;
    while(n--) *d++=*s++; return p;
}
extern "C" int _fltused=0;

static const wchar_t* Class=L"rreticle.runtime.05";
static const wchar_t* Key=L"Software\\rreticle";
static const char Default[]=
    "rreticle 1\nsize 12 12\noffset 0 0\nfilter 1000 1000 1000 0 0 0\n"
    "outline 100 60 0 194 154 255\ncenter 114 239 180\nmask\n"
    "............\n............\n............\n............\n............\n"
    "IIIIIII.....\nIIIIIII.....\n.....II.....\n.....II.....\n.....II.....\n.....II.....\n.....II.....\n";
static HINSTANCE instance;
static HWND owner;
static HICON icon;
static UINT taskbar;
static bool enabled=true, trayAdded=false, magnification=false;
static Preset active, candidate, previous;
static bool showFill=true, showOutline=true, showCenter=true, quickKeys=false;
static int resize=0, width, height;
static unsigned char visible[Limit*Limit];
static char saved[MaxText], incoming[MaxText];
static unsigned savedSize;
static RECT source;
struct Layer { HWND host, mag; COLORREF color; };
// Fill, outline, center dot, center stacked on fill, center stacked on outline.
static Layer layers[5];
static NOTIFYICONDATAW tray;

static void error(const wchar_t* message) {
    MessageBoxW(owner,message,L"rreticle",MB_OK|MB_ICONERROR);
}
static void remember() {
    HKEY key;
    if (!RegCreateKeyExW(HKEY_CURRENT_USER,Key,0,0,0,KEY_WRITE,0,&key,0)) {
        RegSetValueExW(key,L"Preset",0,REG_BINARY,(BYTE*)saved,savedSize);
        DWORD options=(showFill?1:0)|(showOutline?2:0)|(showCenter?4:0)|(quickKeys?8:0);
        RegSetValueExW(key,L"Options",0,4,(BYTE*)&options,4);
        RegSetValueExW(key,L"Resize",0,4,(BYTE*)&resize,4);
        DWORD on=enabled;
        RegSetValueExW(key,L"Enabled",0,4,(BYTE*)&on,sizeof(on));
        RegCloseKey(key);
    }
}
static void restore() {
    memcpy(saved,Default,sizeof(Default)-1);
    savedSize=sizeof(Default)-1;
    parsePreset(saved,savedSize,active);
    HKEY key;
    if (RegOpenKeyExW(HKEY_CURRENT_USER,Key,0,KEY_READ,&key)) return;
    DWORD type=0,n=MaxText,on=1;
    candidate={};
    if (!RegQueryValueExW(key,L"Preset",0,&type,(BYTE*)incoming,&n) &&
        type==REG_BINARY && parsePreset(incoming,n,candidate)) {
        active=candidate; memcpy(saved,incoming,n); savedSize=n;
    }
    n=sizeof(on);
    if (!RegQueryValueExW(key,L"Enabled",0,&type,(BYTE*)&on,&n) && type==4 && n==4)
        enabled=on!=0;
    DWORD options=7; n=4;
    if (!RegQueryValueExW(key,L"Options",0,&type,(BYTE*)&options,&n) && type==4 && n==4) {
        showFill=options&1; showOutline=options&2; showCenter=options&4; quickKeys=options&8;
    }
    int z=0; n=4;
    if (!RegQueryValueExW(key,L"Resize",0,&type,(BYTE*)&z,&n) && type==4 && n==4 &&
        z>=-94 && z<=94 && active.w+z>=1 && active.h+z>=1 && active.w+z<=Limit && active.h+z<=Limit) resize=z;
    RegCloseKey(key);
}
static HRGN region(int kind) {
    HRGN result=CreateRectRgn(0,0,0,0);
    if (!result) return 0;
    for (int y=0;y<height;++y) for (int x=0;x<width;) {
        if (visible[y*width+x]!=kind) { ++x; continue; }
        int left=x;
        while (x<width && visible[y*width+x]==kind) ++x;
        HRGN run=CreateRectRgn(left,y,x,y+1);
        if (!run || !CombineRgn(result,result,run,RGN_OR)) {
            if(run) DeleteObject(run); DeleteObject(result); return 0;
        }
        DeleteObject(run);
    }
    return result;
}
static LRESULT WINAPI layerProc(HWND w,UINT m,WPARAM a,LPARAM b) {
    if (m==WM_NCHITTEST) return HTTRANSPARENT;
    if (m==WM_MOUSEACTIVATE) return MA_NOACTIVATE;
    if (m==WM_ERASEBKGND) return 1;
    if (m==WM_PAINT) {
        PAINTSTRUCT p;
        HDC dc=BeginPaint(w,&p);
        for (auto& l:layers) if (l.host==w && !l.mag) {
            RECT rc={0,0,width,height};
            HBRUSH brush=CreateSolidBrush(l.color);
            FillRect(dc,&rc,brush); DeleteObject(brush);
        }
        EndPaint(w,&p); return 0;
    }
    return DefWindowProcW(w,m,a,b);
}
static void stop() {
    KillTimer(owner,1);
    for (auto& l:layers) { if(l.host) DestroyWindow(l.host); l={}; }
}
static bool refresh() {
    bool ok=true;
    for (auto& l:layers) if (l.mag) {
        ok=MagSetWindowSource(l.mag,source)&&ok;
        ok=InvalidateRect(l.mag,0,FALSE)&&ok;
    }
    return ok;
}
static bool render() {
    stop();
    if (!enabled) return true;
    width=active.w+resize; height=active.h+resize;
    if (width<1 || height<1 || width>Limit || height>Limit) return false;
    // Visible kinds: 1 fill, 2 outline, 3 center, 4 center on fill, 5 center on outline.
    bool kinds[6]={};
    const bool stack=active.centerMode==1&&active.centerStack;
    for (int y=0;y<height;++y) for(int x=0;x<width;++x) {
        unsigned char v=active.mask[((2*y+1)*active.h/(2*height))*active.w+(2*x+1)*active.w/(2*width)];
        if(v>=4) {
            bool under=v==4?showFill:showOutline;
            v=showCenter?(stack&&under?v:3):v==4?1:2;
        }
        if ((v==1&&!showFill)||(v==2&&!showOutline)||(v==3&&!showCenter)) v=0;
        visible[y*width+x]=v; kinds[v]=true;
    }
    int x=GetSystemMetrics(SM_CXSCREEN)/2+active.x-width/2;
    int y=GetSystemMetrics(SM_CYSCREEN)/2+active.y-height/2;
    source={x,y,x+width,y+height};
    for (int i=0;i<5;++i) {
        if (!kinds[i+1]) continue;
        auto& l=layers[i];
        const int* rgb=i==0?active.fill+3:i==1?active.outline:active.center;
        l.color=RGB(rgb[0],rgb[1],rgb[2]);
        l.host=CreateWindowExW(WS_EX_TOPMOST|WS_EX_TOOLWINDOW|WS_EX_TRANSPARENT|
            WS_EX_LAYERED|WS_EX_NOACTIVATE,L"rreticle.layer",L"",WS_POPUP|WS_CLIPCHILDREN,
            x,y,width,height,0,0,instance,0);
        if (!l.host) goto fail;
        if (!SetLayeredWindowAttributes(l.host,0,(BYTE)(((i==0?100-active.fill[0]:i==1?active.opacity:100-active.centerTransparency)*255+50)/100),LWA_ALPHA)) goto fail;
        HRGN shape=region(i+1);
        if (!shape) goto fail;
        if (!SetWindowRgn(l.host,shape,FALSE)) { DeleteObject(shape); goto fail; }
        if ((i==0 && !active.fill[2]) || (i==1 && !active.customOutline) || (i>=2 && active.centerMode==1)) {
            if (!magnification) goto fail;
            l.mag=CreateWindowExW(0,L"Magnifier",L"",WS_CHILD|WS_VISIBLE,
                0,0,width,height,l.host,0,instance,0);
            MAGTRANSFORM t={}; t.v[0][0]=t.v[1][1]=t.v[2][2]=1;
            MAGCOLOREFFECT effect;
            if (i<3) matrix(active,effect.v,i);
            else stackedMatrix(active,effect.v,i-3);
            if (!l.mag || !MagSetWindowTransform(l.mag,&t) || !MagSetColorEffect(l.mag,&effect)) goto fail;
        }
    }
    {
        HWND exclude[5]; int n=0;
        for (auto& l:layers) if (l.host) exclude[n++]=l.host;
        for (auto& l:layers) if (l.mag && !MagSetWindowFilterList(l.mag,MW_FILTERMODE_EXCLUDE,n,exclude)) goto fail;
    }
    if (!refresh()) goto fail;
    for (auto& l:layers) if (l.host && !SetWindowPos(l.host,HWND_TOPMOST,x,y,width,height,SWP_NOACTIVATE|SWP_SHOWWINDOW)) goto fail;
    // Static color-only masks need no refresh timer.
    {
        bool live=false;
        for (auto& l:layers) live|=l.mag!=0;
        if (live && !SetTimer(owner,1,10,0)) goto fail;
    }
    return true;
fail:
    stop(); return false;
}
static bool apply(const char* text,unsigned n) {
    candidate={};
    if (!parsePreset(text,n,candidate)) return false;
    previous=active;
    int oldResize=resize; bool f=showFill,o=showOutline,c=showCenter;
    resize=0; showFill=showOutline=showCenter=true;
    active=candidate;
    if (!render()) {
        active=previous; resize=oldResize; showFill=f; showOutline=o; showCenter=c;
        if (!render()) { enabled=false; stop(); remember(); }
        return false;
    }
    memcpy(saved,text,n); savedSize=n; remember(); return true;
}
static unsigned readFile(const wchar_t* path) {
    if(!path || (path[0]==L'\\' && path[1]==L'\\')) return 0;
    HANDLE file=CreateFileW(path,0x80000000,1,0,3,0x80,0);
    if(file==(HANDLE)(long long)-1) return 0;
    if(GetFileType(file)!=1) { CloseHandle(file); return 0; }
    DWORD n=0, extra=0; char byte;
    bool ok=ReadFile(file,incoming,MaxText,&n,0)!=0;
    if (ok && n==MaxText) ok=ReadFile(file,&byte,1,&extra,0)&&extra==0;
    CloseHandle(file);
    return ok?n:0;
}
static void pasteConfig() {
    // Clipboard is accessed only in response to this explicit menu command.
    if(!OpenClipboard(owner)) { error(L"Clipboard unavailable. Try again."); return; }
    HANDLE data=GetClipboardData(13); // CF_UNICODETEXT
    SIZE_T count=data?GlobalSize(data)/sizeof(wchar_t):0;
    auto text=data?(const wchar_t*)GlobalLock(data):nullptr;
    unsigned n=0; bool valid=false;
    if(text) {
        SIZE_T i=0;
        for(;i<count && i<=MaxText && text[i];++i) {
            if(text[i]>127 || i==MaxText) break;
            incoming[n++]=(char)text[i];
        }
        valid=i<count && text[i]==0;
        GlobalUnlock(data);
    }
    CloseClipboard();
    while(n && (incoming[n-1]==' '||incoming[n-1]=='\r'||incoming[n-1]=='\n'||incoming[n-1]=='\t')) --n;
    unsigned first=0; while(first<n && (incoming[first]==' '||incoming[first]=='\r'||incoming[first]=='\n'||incoming[first]=='\t')) ++first;
    if(!valid || !apply(incoming+first,n-first)) error(L"Invalid config. Copy a config from the website and try again.");
}
// Export the current mask, including runtime layer toggles and nearest-pixel size.
static void copyConfig() {
    static Preset exported;
    static char code[MaxText];
    exported=active;
    exported.w=active.w+resize;exported.h=active.h+resize;
    for(int y=0;y<exported.h;++y)for(int x=0;x<exported.w;++x) {
        unsigned char v=active.mask[((2*y+1)*active.h/(2*exported.h))*active.w+(2*x+1)*active.w/(2*exported.w)];
        if(v==4) v=showCenter?(showFill?4:3):(showFill?1:0);
        else if(v==5) v=showCenter?(showOutline?5:3):(showOutline?2:0);
        else if((v==1&&!showFill)||(v==2&&!showOutline)||(v==3&&!showCenter))v=0;
        exported.mask[y*exported.w+x]=v;
    }
    unsigned n=encodeConfig(exported,code,sizeof(code));
    if(!n){error(L"No visible layers to copy. Enable a reticle layer first.");return;}
    HANDLE data=GlobalAlloc(2,(n+1)*sizeof(wchar_t)); // GMEM_MOVEABLE
    if(!data){error(L"Could not allocate clipboard data.");return;}
    auto text=(wchar_t*)GlobalLock(data);
    if(!text){GlobalFree(data);error(L"Could not prepare clipboard data.");return;}
    for(unsigned i=0;i<n;++i)text[i]=(wchar_t)(unsigned char)code[i];
    text[n]=0;GlobalUnlock(data);
    if(!OpenClipboard(owner)){GlobalFree(data);error(L"Clipboard unavailable. Try again.");return;}
    bool ok=EmptyClipboard()&&SetClipboardData(13,data);
    CloseClipboard();
    if(!ok){GlobalFree(data);error(L"Could not copy config.");}
}
// Native dark menu opt-in. The ordinal exports are undocumented and optional.
// Restrict to compatible Windows builds and preserve high-contrast mode.
static void syncMenuTheme(HWND w) {
    using SetMode=int(WINAPI*)(int);
    using AllowWindow=bool(WINAPI*)(HWND,bool);
    using Refresh=void(WINAPI*)();
    static SetMode setMode=nullptr;
    static AllowWindow allowWindow=nullptr;
    static Refresh refreshPolicy=nullptr,flushMenus=nullptr;
    static bool tried=false;
    if(!tried){
        tried=true;
        struct Version {DWORD size,major,minor,build,platform;wchar_t service[128];} version={};
        version.size=sizeof(version);
        using GetVersion=LONG(WINAPI*)(Version*);
        auto ntdll=GetModuleHandleW(L"ntdll.dll");
        auto getVersion=ntdll?(GetVersion)GetProcAddress(ntdll,"RtlGetVersion"):nullptr;
        if(getVersion&&getVersion(&version)==0&&version.major==10&&version.build>=18362){
            auto ux=LoadLibraryExW(L"uxtheme.dll",0,0x800); // system32 only
            if(ux){
                setMode=(SetMode)GetProcAddress(ux,(const char*)(UPTR)135);
                allowWindow=(AllowWindow)GetProcAddress(ux,(const char*)(UPTR)133);
                refreshPolicy=(Refresh)GetProcAddress(ux,(const char*)(UPTR)104);
                flushMenus=(Refresh)GetProcAddress(ux,(const char*)(UPTR)136);
            }
        }
    }
    if(!setMode)return;
    struct HighContrast {UINT cbSize,dwFlags;LPWSTR scheme;} hc={sizeof(HighContrast),0,nullptr};
    bool high=SystemParametersInfoW(0x42,sizeof(hc),&hc,0)&&(hc.dwFlags&1);
    if(refreshPolicy)refreshPolicy();
    setMode(high?0:1); // Default or AllowDark: follow the OS preference.
    if(w&&allowWindow)allowWindow(w,!high);
    if(flushMenus)flushMenus();
}
static void addTray() {
    tray={}; tray.cbSize=sizeof(tray); tray.hWnd=owner; tray.uID=1;
    tray.uFlags=NIF_MESSAGE|NIF_ICON|NIF_TIP; tray.uCallbackMessage=WM_APP+1;
    tray.hIcon=icon;
    const wchar_t* name=L"rreticle";
    for(int i=0;name[i];++i) tray.szTip[i]=name[i];
    trayAdded=Shell_NotifyIconW(NIM_ADD,&tray)!=0;
}
static void failClosed() { enabled=false; stop(); remember(); }
static void toggle() {
    enabled=!enabled;
    if (!render()) { enabled=false; stop(); error(L"The reticle could not be started."); }
    remember();
}
enum { Enable=1, Load=2, Quit=3, Fill=4, Outline=5, Center=6, Larger=7, Smaller=8, Quick=10, Configure=11, CopyConfig=12 };
static bool hasKind(int k) {
    for(int i=0;i<active.w*active.h;++i) if(active.mask[i]==k || (active.mask[i]==4 && (k==1||k==3)) || (active.mask[i]==5 && (k==2||k==3))) return true;
    return false;
}
static bool hotkeys(bool on) {
    const UINT keys[]={'R','O','F','C',0x6b,0x6d};
    const int ids[]={Enable,Outline,Fill,Center,Larger,Smaller};
    for(int id:ids) UnregisterHotKey(owner,id);
    if(!on) return true;
    for(int i=0;i<6;++i) if(!RegisterHotKey(owner,ids[i],MOD_ALT|MOD_CONTROL|MOD_NOREPEAT,keys[i])) {
        for(int id:ids) UnregisterHotKey(owner,id);
        return false;
    }
    return true;
}
// Ask once before the first browser launch, then remember the answer.
static bool browserAllowed() {
    HKEY key; DWORD allowed=0,size=sizeof(allowed),type=0;
    if (!RegOpenKeyExW(HKEY_CURRENT_USER,Key,0,KEY_READ,&key)) {
        if (RegQueryValueExW(key,L"BrowserAllowed",0,&type,(BYTE*)&allowed,&size) || type!=4) allowed=0;
        RegCloseKey(key);
    }
    if (allowed) return true;
    if (MessageBoxW(owner, L"Allow rreticle to open rreticle.github.io in your browser with your current reticle settings?\n\nYou'll only be asked once.",
                    L"Configure rreticle", MB_YESNO | MB_ICONINFORMATION | MB_DEFBUTTON2) != IDYES)
        return false;
    if (!RegCreateKeyExW(HKEY_CURRENT_USER,Key,0,0,0,KEY_WRITE,0,&key,0)) {
        allowed=1; RegSetValueExW(key,L"BrowserAllowed",0,4,(BYTE*)&allowed,sizeof(allowed));
        RegCloseKey(key);
    }
    return true;
}
static void configure() {
    if (!browserAllowed()) return;
    static char url[MaxText + 64];
    static wchar_t target[sizeof(url)];
    const unsigned layers = (showFill ? 1 : 0) | (showOutline ? 2 : 0) | (showCenter ? 4 : 0);
    const unsigned n = configureUrl(active, resize, layers, url, sizeof(url));
    if (!n) { error(L"Could not encode the current configuration."); return; }
    for (unsigned i = 0; i <= n; ++i) target[i] = url[i];
    if ((UPTR)ShellExecuteW(owner, L"open", target, 0, 0, SW_SHOW) <= 32)
        error(L"Could not open the configurator in your browser.");
}
static void action(int id) {
    if(id==Enable) { toggle(); return; }
    if(id==Load) { pasteConfig(); return; }
    if(id==CopyConfig) { copyConfig(); return; }
    if(id==Configure) { configure(); return; }
    if(id==Quit) { DestroyWindow(owner); return; }
    if(id==Quick) {
        quickKeys=!quickKeys;
        if(!hotkeys(quickKeys)) { quickKeys=false; error(L"One or more hotkeys are already in use."); }
        remember(); return;
    }
    bool f=showFill,o=showOutline,c=showCenter; int z=resize;
    if(id==Fill && hasKind(1)) showFill=!showFill;
    else if(id==Outline && hasKind(2)) showOutline=!showOutline;
    else if(id==Center && hasKind(3)) showCenter=!showCenter;
    else if(id==Larger) resize+=2;
    else if(id==Smaller) resize-=2;
    else return;
    if(active.w+resize<1 || active.h+resize<1 || active.w+resize>Limit || active.h+resize>Limit) { resize=z; return; }
    if(!render()) {
        showFill=f; showOutline=o; showCenter=c; resize=z;
        if(!render()) { enabled=false; stop(); }
        error(L"Could not change the reticle.");
    }
    remember();
}
// The tray menu is fully owner-drawn so every item is large, high-contrast and
// consistent with the Windows app theme: an icon per item, a clear highlight,
// and Paste config as a solid violet button.
struct MenuEntry { UINT id; const wchar_t* text; const wchar_t* shortcut; wchar_t glyph; };
static bool menuLight=true;
static HFONT menuText=0, menuBold=0, menuGlyph=0;
static int scaled(HWND w,int value) {
    UINT dpi=w?GetDpiForWindow(w):96; if(!dpi) dpi=96;
    return (int)((value*dpi+48)/96);
}
static void menuFonts(bool create) {
    HFONT* fonts[]={&menuText,&menuBold,&menuGlyph};
    for (HFONT* f:fonts) if(*f){ DeleteObject(*f); *f=0; }
    if(!create) return;
    NONCLIENTMETRICSW metrics={}; metrics.cbSize=sizeof(metrics);
    if(!SystemParametersInfoW(SPI_GETNONCLIENTMETRICS,sizeof(metrics),&metrics,0)) return;
    LOGFONTW f=metrics.lfMenuFont;
    f.lfHeight=f.lfHeight*5/4;                     // 25% larger than the system menu
    f.lfWeight=500; menuText=CreateFontIndirectW(&f);
    f.lfWeight=700; menuBold=CreateFontIndirectW(&f);
    LOGFONTW g={}; g.lfHeight=f.lfHeight; g.lfWeight=400; g.lfCharSet=1; g.lfQuality=5;
    const wchar_t face[]=L"Segoe MDL2 Assets";
    for(unsigned i=0;i<sizeof(face)/sizeof(wchar_t);++i) g.lfFaceName[i]=face[i];
    menuGlyph=CreateFontIndirectW(&g);
}
static COLORREF mix(COLORREF a,COLORREF b,int pct) {
    auto c=[&](int s){ return (((a>>s)&255)*(100-pct)+((b>>s)&255)*pct)/100; };
    return RGB(c(0),c(8),c(16));
}
static int textWidth(HDC dc,HFONT font,const wchar_t* text) {
    if(!text) return 0;
    int n=0; while(text[n]) ++n;
    SIZE size={0,0}; HGDIOBJ old=font?SelectObject(dc,font):0;
    GetTextExtentPoint32W(dc,text,n,&size);
    if(old) SelectObject(dc,old);
    return size.cx;
}
static void measureEntry(HWND w,MEASUREITEMSTRUCT* item) {
    auto e=(const MenuEntry*)item->itemData;
    if(!e) { item->itemWidth=scaled(w,40); item->itemHeight=scaled(w,11); return; }
    HDC dc=GetDC(w); int width=0, height=scaled(w,16);
    if(dc) {
        SIZE size={0,0}; HGDIOBJ old=menuText?SelectObject(dc,menuText):0;
        GetTextExtentPoint32W(dc,L"Ag",2,&size); height=size.cy;
        if(old) SelectObject(dc,old);
        width=textWidth(dc,e->id==Load?menuBold:menuText,e->text);
        if(e->shortcut) width+=scaled(w,28)+textWidth(dc,menuText,e->shortcut);
        ReleaseDC(w,dc);
    }
    item->itemWidth=width+scaled(w,62);
    if((int)item->itemWidth<scaled(w,250)) item->itemWidth=scaled(w,250);
    item->itemHeight=height+scaled(w,e->id==Load?22:16);
}
static void fillRound(HDC dc,RECT r,int radius,COLORREF fill,COLORREF edge,int stroke) {
    HGDIOBJ pen=CreatePen(PS_SOLID,stroke,edge);
    HBRUSH brush=CreateSolidBrush(fill);
    HGDIOBJ oldPen=pen?SelectObject(dc,pen):0, oldBrush=brush?SelectObject(dc,brush):0;
    RoundRect(dc,r.left,r.top,r.right,r.bottom,radius,radius);
    if(oldPen) SelectObject(dc,oldPen);
    if(oldBrush) SelectObject(dc,oldBrush);
    if(pen) DeleteObject(pen);
    if(brush) DeleteObject(brush);
}
static void drawEntry(HWND w,const DRAWITEMSTRUCT* item) {
    const COLORREF bg=menuLight?RGB(0xff,0xff,0xff):RGB(0x20,0x21,0x26);
    const COLORREF fg=menuLight?RGB(0x14,0x15,0x1a):RGB(0xf4,0xf4,0xf7);
    const COLORREF muted=menuLight?RGB(0x5c,0x5e,0x6a):RGB(0xb4,0xb6,0xc2);
    const COLORREF violet=menuLight?RGB(0x51,0x47,0xb0):RGB(0xa5,0x98,0xff);
    const COLORREF onViolet=menuLight?RGB(0xff,0xff,0xff):RGB(0x14,0x15,0x1a);
    HDC dc=item->hDC; RECT r=item->rcItem;
    HBRUSH clear=CreateSolidBrush(bg);
    if(clear){ FillRect(dc,&r,clear); DeleteObject(clear); }
    auto e=(const MenuEntry*)item->itemData;
    if(!e) {                                      // separator: a clear full-width rule
        RECT line={r.left+scaled(w,12),(r.top+r.bottom)/2,r.right-scaled(w,12),(r.top+r.bottom)/2+(scaled(w,1)<1?1:scaled(w,1))};
        HBRUSH b=CreateSolidBrush(mix(bg,fg,22)); if(b){ FillRect(dc,&line,b); DeleteObject(b); }
        return;
    }
    const bool hot=(item->itemState&ODS_SELECTED)!=0, primary=e->id==Load;
    const int stroke=scaled(w,2)<2?2:scaled(w,2), radius=scaled(w,10);
    RECT pill={r.left+scaled(w,6),r.top+scaled(w,primary?5:2),r.right-scaled(w,6),r.bottom-scaled(w,primary?5:2)};
    COLORREF text=fg, icon=violet, hint=muted;
    if(primary) {
        fillRound(dc,pill,radius,hot?mix(violet,menuLight?RGB(0,0,0):RGB(255,255,255),18):violet,
                  hot?fg:violet,stroke);
        text=icon=hint=onViolet;
    } else if(hot) {
        fillRound(dc,pill,radius,mix(bg,violet,menuLight?14:26),violet,stroke);
    }
    SetBkMode(dc,TRANSPARENT_BK);
    if(menuGlyph && e->glyph) {
        wchar_t g[2]={e->glyph,0};
        HGDIOBJ old=SelectObject(dc,menuGlyph); SetTextColor(dc,icon);
        RECT box={pill.left+scaled(w,8),r.top,pill.left+scaled(w,38),r.bottom};
        DrawTextW(dc,g,1,&box,DT_SINGLELINE|DT_VCENTER|DT_CENTER|DT_NOPREFIX);
        SelectObject(dc,old);
    }
    HGDIOBJ old=SelectObject(dc,primary&&menuBold?menuBold:menuText);
    SetTextColor(dc,text);
    RECT label={pill.left+scaled(w,46),r.top,pill.right-scaled(w,12),r.bottom};
    DrawTextW(dc,e->text,-1,&label,DT_SINGLELINE|DT_VCENTER|DT_LEFT|DT_NOPREFIX);
    if(e->shortcut) {
        SelectObject(dc,menuText); SetTextColor(dc,hint);
        DrawTextW(dc,e->shortcut,-1,&label,DT_SINGLELINE|DT_VCENTER|DT_RIGHT|DT_NOPREFIX);
    }
    SelectObject(dc,old);
}
static void menu(HWND w) {
    syncMenuTheme(w);
    POINT p; GetCursorPos(&p);
    HMENU m=CreatePopupMenu();
    if(!m) return;
    DWORD light=1,size=sizeof(light),type=0;
    HKEY theme;
    if(!RegOpenKeyExW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",0,KEY_READ,&theme)){
        RegQueryValueExW(theme,L"AppsUseLightTheme",0,&type,(BYTE*)&light,&size);
        RegCloseKey(theme);
    }
    menuLight=light!=0;
    menuFonts(true);
    // Segoe MDL2 Assets glyphs: Paste, Hide/View, Keyboard, Settings, Copy, Close.
    const MenuEntry entries[]={
        {Load,L"Paste config",0,0xE77F},
        {0,0,0,0},
        {Enable,enabled?L"Hide reticle":L"Show reticle",quickKeys?L"Ctrl+Alt+R":0,enabled?(wchar_t)0xED1A:(wchar_t)0xE890},
        {Quick,quickKeys?L"Disable hotkeys":L"Enable hotkeys",0,0xE765},
        {0,0,0,0},
        {Configure,L"Configure rreticle",0,0xE713},
        {CopyConfig,L"Copy current config",0,0xE8C8},
        {0,0,0,0},
        {Quit,L"Exit",0,0xE8BB},
    };
    for(const auto& e:entries)
        AppendMenuW(m,e.text?MF_OWNERDRAW:(MF_OWNERDRAW|MF_SEPARATOR),e.id,(LPCWSTR)(e.text?&e:nullptr));
    HBRUSH back=CreateSolidBrush(menuLight?RGB(0xff,0xff,0xff):RGB(0x20,0x21,0x26));
    MENUINFO info={}; info.cbSize=sizeof(info); info.fMask=MIM_BACKGROUND; info.hbrBack=back;
    if(back) SetMenuInfo(m,&info);
    SetForegroundWindow(w);
    int selected=TrackPopupMenu(m,TPM_RIGHTBUTTON|TPM_RETURNCMD,p.x,p.y,0,w,0);
    DestroyMenu(m); if(back) DeleteObject(back); menuFonts(false);
    PostMessageW(w,WM_NULL,0,0);
    action(selected);
}
static LRESULT WINAPI ownerProc(HWND w,UINT m,WPARAM a,LPARAM b) {
    if(taskbar && m==taskbar) { addTray(); if(!trayAdded) DestroyWindow(w); return 0; }
    switch(m) {
    case WM_APP+1:
        if(b==WM_LBUTTONUP) configure();
        if(b==WM_RBUTTONUP) menu(w);
        return 0;
    case WM_MEASUREITEM: {
        auto item=(MEASUREITEMSTRUCT*)b;
        if(item && item->CtlType==ODT_MENU) { measureEntry(w,item); return 1; }
        break;
    }
    case WM_DRAWITEM: {
        auto item=(const DRAWITEMSTRUCT*)b;
        if(item && item->CtlType==ODT_MENU) { drawEntry(w,item); return 1; }
        break;
    }
    case WM_COPYDATA: {
        auto data=(const COPYDATASTRUCT*)b;
        return data && data->dwData==1 && data->lpData && apply((const char*)data->lpData,data->cbData);
    }
    case WM_TIMER: if(a==1 && !refresh()) failClosed(); return 0;
    case WM_DISPLAYCHANGE: if(!render()) failClosed(); return 0;
    case WM_HOTKEY: action((int)a); return 0;
    case WM_CLOSE: DestroyWindow(w); return 0;
    case WM_DESTROY:
        stop(); if(trayAdded) Shell_NotifyIconW(NIM_DELETE,&tray);
        hotkeys(false); PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(w,m,a,b);
}
static bool registerClass(const wchar_t* name,WNDPROC proc) {
    WNDCLASSEXW c={}; c.cbSize=sizeof(c); c.hInstance=instance;
    c.lpfnWndProc=proc; c.lpszClassName=name; c.hIcon=c.hIconSm=icon;
    return RegisterClassExW(&c)!=0;
}
extern "C" void WINAPI entry() {
    instance=GetModuleHandleW(0);
    SetProcessDpiAwarenessContext((HANDLE)(long long)-4);
    syncMenuTheme(nullptr);
    int argc=0; auto argv=CommandLineToArgvW(GetCommandLineW(),&argc);
    unsigned n=argc==2?readFile(argv[1]):0;
    if(argv) LocalFree(argv);
    if(argc!=1 && (argc!=2 || !n)) { error(L"Could not read settings."); ExitProcess(1); }
    HANDLE mutex=CreateMutexW(0,FALSE,L"Local\\rreticle.runtime.05");
    if(!mutex) ExitProcess(1);
    if(GetLastError()==ERROR_ALREADY_EXISTS) {
        HWND old=FindWindowW(Class,0);
        if(n) {
            COPYDATASTRUCT data={1,n,incoming};
            UPTR applied=0;
            if(!old || !SendMessageTimeoutW(old,WM_COPYDATA,0,(LPARAM)&data,3,2000,&applied) || !applied) {
                error(L"Settings update not confirmed. Check the running instance and retry.");
                CloseHandle(mutex); ExitProcess(1);
            }
        } else if(old) PostMessageW(old,WM_APP+1,0,WM_LBUTTONUP);
        CloseHandle(mutex); ExitProcess(0);
    }
    // Preserve the command-line preset across registry restoration.
    static char requested[MaxText];
    if(n) memcpy(requested,incoming,n);
    restore();
    icon=(HICON)LoadImageW(instance,MAKEINTRESOURCEW(101),IMAGE_ICON,
        GetSystemMetrics(SM_CXSMICON),GetSystemMetrics(SM_CYSMICON),LR_DEFAULTCOLOR);
    taskbar=RegisterWindowMessageW(L"TaskbarCreated");
    magnification=MagInitialize()!=0;
    if(!registerClass(Class,ownerProc)||!registerClass(L"rreticle.layer",layerProc)) ExitProcess(1);
    owner=CreateWindowExW(WS_EX_TOOLWINDOW,Class,L"rreticle",WS_POPUP,0,0,0,0,0,0,instance,0);
    if(!owner) ExitProcess(1);
    addTray();
    if(!trayAdded) { error(L"Could not create tray icon."); DestroyWindow(owner); }
    else {
        if(quickKeys && !hotkeys(true)) { quickKeys=false; remember(); }
        if(n && apply(requested,n)) { /* already rendered */ }
        else {
            if(n) error(L"Settings not applied. Keeping the previous configuration.");
            if(!render()) { failClosed(); error(L"The reticle could not be started."); }
        }
    }
    MSG msg;
    while(GetMessageW(&msg,0,0,0)>0) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    if(magnification) MagUninitialize();
    if(icon) DestroyIcon(icon);
    CloseHandle(mutex); ExitProcess(0);
}
