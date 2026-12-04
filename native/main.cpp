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
// Default reticle: an 11 px cross, a 1 px inverted line inside a 1 px glass outline (the designer's default).
static const char Default[]="rr4:ALALH0H0OEPoPoH0H0H0BaAAACCmB9DVByDvC0AAAAAAAAAAAAABQaAAPoKAGkL4AAAAAAAAABD_D_D_AAD_D_D_AAD_D_D_AAJGWIUKUIUKUIUKUEYKYAUSUAYKYEUKUIUKUIUKUIWD";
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
// dx, dy: where the window samples the screen, relative to where it sits (glass windows only).
struct Layer { HWND host, mag; COLORREF color; int dx, dy; };
// Fill, outline, center dot, center stacked on fill, center stacked on outline;
// then the 16 windows of a glass outline and the 16 of a glass center dot (8 edge directions, near and far).
constexpr int GlassBase[3]={0,5,21};
static Layer layers[5+32];
static NOTIFYICONDATAW tray;

static void error(const wchar_t* message) {
    MessageBoxW(owner,message,L"rreticle",MB_OK|MB_ICONERROR);
}
// Config slot the website fills in when someone downloads the app; empty in the published build.
static volatile char Embedded[25+MaxText]="RRETICLE-EMBEDDED-CONFIG:";
static DWORD embeddedSeed;
static bool uninstalled; // set once Uninstall starts, so nothing writes the key again
static void remember() {
    if (uninstalled) return;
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
// Marks the built-in crosshair as applied, so later pastes are not overridden by it.
static void writeSeed() {
    HKEY key;
    if (!embeddedSeed || RegCreateKeyExW(HKEY_CURRENT_USER,Key,0,0,0,KEY_WRITE,0,&key,0)) return;
    RegSetValueExW(key,L"Seed",0,4,(BYTE*)&embeddedSeed,4);
    RegCloseKey(key);
}
static DWORD readSeed() {
    HKEY key; DWORD seed=0,type=0,size=4;
    if (RegOpenKeyExW(HKEY_CURRENT_USER,Key,0,KEY_READ,&key)) return 0;
    if (RegQueryValueExW(key,L"Seed",0,&type,(BYTE*)&seed,&size) || type!=4 || size!=4) seed=0;
    RegCloseKey(key);
    return seed;
}
static unsigned embeddedConfig(DWORD& seed) {
    unsigned length=0; seed=2166136261u;
    while (length<MaxText && Embedded[25+length]) { incoming[length]=Embedded[25+length]; seed=(seed^(BYTE)incoming[length])*16777619u; ++length; }
    if (!seed) seed=1;
    return length;
}
static void restore() {
    memcpy(saved,Default,sizeof(Default)-1);
    savedSize=sizeof(Default)-1;
    parsePreset(saved,savedSize,active);
    // A crosshair built into this download applies once; after that, pasted configs win.
    DWORD seed=0; unsigned length=embeddedConfig(seed);
    candidate={};
    bool fresh=length && parsePreset(incoming,length,candidate);
    if (fresh) { active=candidate; memcpy(saved,incoming,length); savedSize=length; embeddedSeed=seed; }
    HKEY key;
    if (RegOpenKeyExW(HKEY_CURRENT_USER,Key,0,KEY_READ,&key)) { if (fresh) { remember(); writeSeed(); } return; }
    DWORD type=0,n=4,known=0,on=1,options=7;
    if (fresh && !RegQueryValueExW(key,L"Seed",0,&type,(BYTE*)&known,&n) && type==4 && n==4 && known==embeddedSeed) fresh=false;
    n=4;
    if (!RegQueryValueExW(key,L"Options",0,&type,(BYTE*)&options,&n) && type==4 && n==4) {
        quickKeys=options&8;
        if (!fresh) { showFill=options&1; showOutline=options&2; showCenter=options&4; }
    }
    if (fresh) { RegCloseKey(key); remember(); writeSeed(); return; }
    n=MaxText; candidate={};
    if (!RegQueryValueExW(key,L"Preset",0,&type,(BYTE*)incoming,&n) &&
        type==REG_BINARY && parsePreset(incoming,n,candidate)) {
        active=candidate; memcpy(saved,incoming,n); savedSize=n;
    }
    n=sizeof(on);
    if (!RegQueryValueExW(key,L"Enabled",0,&type,(BYTE*)&on,&n) && type==4 && n==4)
        enabled=on!=0;
    int z=0; n=4;
    if (!RegQueryValueExW(key,L"Resize",0,&type,(BYTE*)&z,&n) && type==4 && n==4 &&
        z>=-(Limit-2) && z<=Limit-2 && active.w+z>=1 && active.h+z>=1 && active.w+z<=Limit && active.h+z<=Limit) resize=z;
    RegCloseKey(key);
}
static bool inRegion(int pixel,int kind) {
    if(active.centerStack==2 && pixel>=4)
        return kind==3 || kind==(pixel==4?1:2);
    return pixel==kind;
}
// The pixels for which inside(index) is true, as one region built from horizontal runs.
template<class F> static HRGN region(F inside) {
    HRGN result=CreateRectRgn(0,0,0,0);
    if (!result) return 0;
    for (int y=0;y<height;++y) for (int x=0;x<width;) {
        if (!inside(y*width+x)) { ++x; continue; }
        int left=x;
        while (x<width && inside(y*width+x)) ++x;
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
        ok=MagSetWindowSource(l.mag,RECT{source.left+l.dx,source.top+l.dy,source.right+l.dx,source.bottom+l.dy})&&ok;
        ok=InvalidateRect(l.mag,0,FALSE)&&ok;
    }
    return ok;
}
// One overlay window cut to shape. With an effect it shows the screen through that color matrix;
// without one it paints its flat color.
static bool makeLayer(Layer& l,int x,int y,BYTE alpha,HRGN shape,MAGCOLOREFFECT* effect,COLORREF color) {
    l.color=color;
    l.host=CreateWindowExW(WS_EX_TOPMOST|WS_EX_TOOLWINDOW|WS_EX_TRANSPARENT|
        WS_EX_LAYERED|WS_EX_NOACTIVATE,L"rreticle.layer",L"",WS_POPUP|WS_CLIPCHILDREN,
        x,y,width,height,0,0,instance,0);
    if (!l.host || !SetLayeredWindowAttributes(l.host,0,alpha,LWA_ALPHA) || !SetWindowRgn(l.host,shape,FALSE)) {
        DeleteObject(shape); return false;
    }
    if (!effect) return true;
    if (!magnification) return false;
    l.mag=CreateWindowExW(0,L"Magnifier",L"",WS_CHILD|WS_VISIBLE,0,0,width,height,l.host,0,instance,0);
    MAGTRANSFORM t={}; t.v[0][0]=t.v[1][1]=t.v[2][2]=1;
    return l.mag && MagSetWindowTransform(l.mag,&t) && MagSetColorEffect(l.mag,effect);
}
static bool render() {
    stop();
    if (!enabled) return true;
    width=active.w+resize; height=active.h+resize;
    if (width<1 || height<1 || width>Limit || height>Limit) return false;
    // Visible kinds: 1 fill, 2 outline, 3 center, 4 center on fill, 5 center on outline.
    bool kinds[6]={};
    const bool stack=active.centerMode==1&&active.centerStack==1;
    for (int y=0;y<height;++y) for(int x=0;x<width;++x) {
        unsigned char v=active.mask[((2*y+1)*active.h/(2*height))*active.w+(2*x+1)*active.w/(2*width)];
        if(v>=4) {
            bool under=v==4?showFill:showOutline;
            v=showCenter?((stack||active.centerStack==2)&&under?v:3):v==4?1:2;
        }
        if ((v==1&&!showFill)||(v==2&&!showOutline)||(v==3&&!showCenter)) v=0;
        visible[y*width+x]=v;
        if(active.centerStack==2 && v>=4){kinds[3]=true;kinds[v==4?1:2]=true;}
        else kinds[v]=true;
    }
    int x=GetSystemMetrics(SM_CXSCREEN)/2+active.x-width/2;
    int y=GetSystemMetrics(SM_CYSCREEN)/2+active.y-height/2;
    source={x,y,x+width,y+height};
    for (int i=0;i<5;++i) {
        if (!kinds[i+1]) continue;
        const int* rgb=i==0?active.fill+3:i==1?active.outline:active.center;
        const BYTE alpha=(BYTE)(((i==0?100-active.fill[0]:i==1?active.opacity:100-active.centerTransparency)*255+50)/100);
        const bool filtered=(i==0 && active.fill[2]!=1) || (i==1 && active.customOutline!=1) || (i>=2 && active.centerMode==1);
        MAGCOLOREFFECT effect;
        if ((i==1 && active.customOutline==2) || (i==2 && active.centerMode==2)) {
            // Glass outline or center dot: one window per edge direction and mirror distance, each sampling the
            // scene past its edge. The outline's edges are the reticle's; the center dot's are its own.
            signed char rim[Limit*Limit]; unsigned char dot[Limit*Limit];
            for (int p=0;p<width*height;++p) dot[p]=inRegion(visible[p],3);
            const unsigned char* grid=i==1?visible:dot;
            for (int p=0;p<width*height;++p) rim[p]=inRegion(visible[p],i+1)?(signed char)glassRim(grid,width,height,p%width,p/width):-1;
            for (int k=0;k<16;++k) {
                bool used=false;
                for (int p=0;p<width*height;++p) used|=rim[p]==k;
                if (!used) continue;
                HRGN shape=region([&](int p){return rim[p]==k;});
                if (!shape) goto fail;
                glassMatrix(effect.v,GlassKind[k/2]);
                Layer& l=layers[GlassBase[i]+k];
                l.dx=GlassDirections[k/2][0]*(k%2?3:1); l.dy=GlassDirections[k/2][1]*(k%2?3:1);
                if (!makeLayer(l,x,y,alpha,shape,&effect,RGB(rgb[0],rgb[1],rgb[2]))) goto fail;
            }
            continue;
        }
        HRGN shape=region([&](int p){return inRegion(visible[p],i+1);});
        if (!shape) goto fail;
        if (filtered) {
            if (i<3) matrix(active,effect.v,i);
            else stackedMatrix(active,effect.v,i-3);
        }
        if (!makeLayer(layers[i],x,y,alpha,shape,filtered?&effect:0,RGB(rgb[0],rgb[1],rgb[2]))) goto fail;
    }
    {
        HWND exclude[5+32]; int n=0;
        for (auto& l:layers) if (l.host) exclude[n++]=l.host;
        for (auto& l:layers) if (l.mag && !MagSetWindowFilterList(l.mag,MW_FILTERMODE_EXCLUDE,n,exclude)) goto fail;
    }
    if (!refresh()) goto fail;
    for (int i=0;i<5;++i) {
        // Raise the center first in bottom mode, then fill and outline above it (with any glass windows).
        const int index=active.centerStack==2 && i<3?(i+2)%3:i;
        for (int b=-1;b<(index==1||index==2?16:0);++b) {
            HWND host=layers[b<0?index:GlassBase[index]+b].host;
            if(host && !SetWindowPos(host,HWND_TOPMOST,x,y,width,height,SWP_NOACTIVATE|SWP_SHOWWINDOW)) goto fail;
        }
    }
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
    const wchar_t* name=L"rreticle\nClick: show or hide\nDouble-click: paste config";
    for(int i=0;name[i];++i) tray.szTip[i]=name[i];
    trayAdded=Shell_NotifyIconW(NIM_ADD,&tray)!=0;
}
static void failClosed() { enabled=false; stop(); remember(); }
static void toggle() {
    enabled=!enabled;
    if (!render()) { enabled=false; stop(); error(L"The reticle could not be started."); }
    remember();
}
enum { Enable=1, Load=2, Quit=3, Fill=4, Outline=5, Center=6, Larger=7, Smaller=8, Quick=10, Configure=11, CopyConfig=12, Uninstall=13,
       ProfileSave=20, ProfileReplace=21, ProfileLoad=31 }; // ProfileReplace and ProfileLoad take slots 0-2
// Three saved configs, kept as Profile1-Profile3 beside Preset in the same registry key.
static char profiles[3][MaxText];
static unsigned profileSize[3];
static Preset probe;
static void readProfiles() {
    for (int i=0;i<3;++i) profileSize[i]=0;
    HKEY key;
    if (RegOpenKeyExW(HKEY_CURRENT_USER,Key,0,KEY_READ,&key)) return;
    wchar_t name[]=L"Profile1";
    for (int i=0;i<3;++i) {
        name[7]=(wchar_t)(L'1'+i); DWORD type=0,n=MaxText; probe={};
        if (!RegQueryValueExW(key,name,0,&type,(BYTE*)profiles[i],&n) && type==REG_BINARY && parsePreset(profiles[i],n,probe)) profileSize[i]=n;
    }
    RegCloseKey(key);
}
static void writeProfile(int i) {
    HKEY key; wchar_t name[]=L"Profile1"; name[7]=(wchar_t)(L'1'+i);
    if (RegCreateKeyExW(HKEY_CURRENT_USER,Key,0,0,0,KEY_WRITE,0,&key,0)) { error(L"Could not save the profile."); return; }
    if (RegSetValueExW(key,name,0,REG_BINARY,(BYTE*)saved,savedSize)) error(L"Could not save the profile.");
    RegCloseKey(key);
}
// The loaded profile is the one whose text matches the current config.
static int loadedProfile() {
    for (int i=0;i<3;++i) {
        if (profileSize[i]!=savedSize) continue;
        unsigned k=0; while (k<savedSize && profiles[i][k]==saved[k]) ++k;
        if (k==savedSize) return i;
    }
    return -1;
}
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
// Uninstall deletes the settings key (Preset, profiles, everything), closes the overlay, and asks cmd.exe to
// delete this file once the process has exited. A running program cannot delete its own file directly.
static void uninstall() {
    static wchar_t path[1024], args[1100];
    DWORD n=GetModuleFileNameW(0,path,1024);
    if (!n || n>=1000) { error(L"Could not find rreticle.exe."); return; }
    if (MessageBoxW(owner,L"Remove rreticle from this computer?\n\nThis deletes its settings and profiles (HKEY_CURRENT_USER\\Software\\rreticle), then deletes rreticle.exe.",
        L"Uninstall rreticle",MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)!=IDYES) return;
    uninstalled=true;
    RegDeleteKeyW(HKEY_CURRENT_USER,Key);
    const wchar_t* prefix=L"/c ping 127.0.0.1 -n 3 >nul & del /f /q \"";
    unsigned k=0; while (prefix[k]) { args[k]=prefix[k]; ++k; }
    for (DWORD i=0;i<n;++i) args[k++]=path[i];
    args[k++]=L'"'; args[k]=0;
    ShellExecuteW(0,L"open",L"cmd.exe",args,0,0);
    DestroyWindow(owner);
}
static void action(int id) {
    if(id==Enable) { toggle(); return; }
    if(id==Load) { pasteConfig(); return; }
    if(id==CopyConfig) { copyConfig(); return; }
    if(id==ProfileSave) { for(int i=0;i<3;++i) if(!profileSize[i]) { writeProfile(i); return; } return; }
    if(id>=ProfileReplace && id<ProfileReplace+3) { writeProfile(id-ProfileReplace); return; }
    if(id>=ProfileLoad && id<ProfileLoad+3) {
        int i=id-ProfileLoad;
        if(profileSize[i] && !apply(profiles[i],profileSize[i])) error(L"Could not load the profile.");
        return;
    }
    if(id==Configure) { configure(); return; }
    if(id==Quit) { DestroyWindow(owner); return; }
    if(id==Uninstall) { uninstall(); return; }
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
// Inside test for a rounded rectangle; all values are in 1/64 of a 16-unit icon grid.
static bool inRound(int x,int y,int l,int t,int r,int b,int radius) {
    if(x<l||x>r||y<t||y>b) return false;
    int dx=x<l+radius?l+radius-x:x>r-radius?x-(r-radius):0;
    int dy=y<t+radius?t+radius-y:y>b-radius?y-(b-radius):0;
    return dx*dx+dy*dy<=radius*radius;
}
// Menu glyphs in the configurator's violet, drawn with 4x4 supersampling into a premultiplied 32-bit DIB.
// inside(x,y) tests a point on a 1024-unit square (1/64 of the 16-unit icon grid).
template<class F> static HANDLE menuIcon(HWND w,DWORD rgb,F inside) {
    UINT dpi=GetDpiForWindow(w); if(!dpi) dpi=96;
    int size=(16*dpi+48)/96;
    BITMAPINFO info={}; info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER); info.bmiHeader.biWidth=size; info.bmiHeader.biHeight=-size; info.bmiHeader.biPlanes=1; info.bmiHeader.biBitCount=32;
    DWORD* bits=0;
    HANDLE bitmap=CreateDIBSection(0,&info,0,(void**)&bits,0,0);
    if(!bitmap||!bits) return bitmap;
    DWORD red=rgb>>16&255,green=rgb>>8&255,blue=rgb&255;
    for(int py=0;py<size;py++) for(int px=0;px<size;px++) {
        int hits=0;
        for(int sy=0;sy<4;sy++) for(int sx=0;sx<4;sx++) {
            int x=((px*4+sx)*2+1)*16*64/(8*size), y=((py*4+sy)*2+1)*16*64/(8*size);
            if(inside(x,y)) hits++;
        }
        DWORD a=hits*255/16;
        bits[py*size+px]=a<<24|(red*a/255)<<16|(green*a/255)<<8|(blue*a/255);
    }
    return bitmap;
}
// Clipboard (Paste config).
static bool clipboardGlyph(int x,int y) {
    bool board=inRound(x,y,160,128,864,992,128)&&!inRound(x,y,256,224,768,896,64);
    bool clip=inRound(x,y,320,32,704,288,64);
    bool lines=(x>=352&&x<=672&&((y>=448&&y<=528)||(y>=640&&y<=720)));
    return board||clip||lines;
}
// Crosshair (Configure rreticle): four arms around a gap and a center dot.
static bool reticleGlyph(int x,int y) {
    bool across=y>=448&&y<=576&&((x>=64&&x<=352)||(x>=672&&x<=960));
    bool down=x>=448&&x<=576&&((y>=64&&y<=352)||(y>=672&&y<=960));
    return across||down||inRound(x,y,432,432,592,592,80);
}
static void menu(HWND w) {
    syncMenuTheme(w);
    POINT p; GetCursorPos(&p);
    HMENU m=CreatePopupMenu();
    if(!m) return;
    AppendMenuW(m, MF_STRING, Load, L"Paste config");
    DWORD light=1,size=sizeof(light),type=0;
    HKEY theme;
    if(!RegOpenKeyExW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",0,KEY_READ,&theme)){
        RegQueryValueExW(theme,L"AppsUseLightTheme",0,&type,(BYTE*)&light,&size);
        RegCloseKey(theme);
    }
    const DWORD violet=light?0x7d55c0:0xa67dd5;
    HANDLE accent=menuIcon(w,violet,clipboardGlyph), configure=menuIcon(w,violet,reticleGlyph);
    MENUITEMINFOW item={}; item.cbSize=sizeof(item); item.fMask=MIIM_BITMAP;
    item.hbmpItem=accent;
    if(accent)SetMenuItemInfoW(m,Load,0,&item);
    SetMenuDefaultItem(m,Load,0);
    const wchar_t* reticleAction = enabled ? L"Hide reticle" : L"Show reticle";
    if (quickKeys)
        reticleAction = enabled ? L"Hide reticle\tCtrl+Alt+R" : L"Show reticle\tCtrl+Alt+R";
    AppendMenuW(m, MF_STRING, Enable, reticleAction);
    AppendMenuW(m, MF_STRING, Quick, quickKeys ? L"Disable hotkeys" : L"Enable hotkeys");
    AppendMenuW(m,MF_SEPARATOR,0,0);
    AppendMenuW(m,MF_STRING,Configure,L"Configure rreticle");
    item.hbmpItem=configure;
    if(configure)SetMenuItemInfoW(m,Configure,0,&item);
    readProfiles();
    if(HMENU load=CreatePopupMenu()) {
        wchar_t text[]=L"Profile 1";
        for(int i=0;i<3;++i) {
            text[8]=(wchar_t)(L'1'+i);
            if(profileSize[i]) AppendMenuW(load,MF_STRING,ProfileLoad+i,text);
            else AppendMenuW(load,MF_STRING|MF_GRAYED,0,L"(empty)");
        }
        AppendMenuW(m,MF_POPUP,(UPTR)load,L"Load profile");
    }
    // Saving is offered only while the current config is not already a profile.
    if(loadedProfile()<0) {
        int empty=-1;
        for(int i=0;i<3 && empty<0;++i) if(!profileSize[i]) empty=i;
        if(empty>=0) {
            wchar_t text[]=L"Save config to profile (1/3)"; text[24]=(wchar_t)(L'1'+empty);
            AppendMenuW(m,MF_STRING,ProfileSave,text);
        } else if(HMENU replace=CreatePopupMenu()) {
            wchar_t text[]=L"Replace profile 1";
            for(int i=0;i<3;++i) { text[16]=(wchar_t)(L'1'+i); AppendMenuW(replace,MF_STRING,ProfileReplace+i,text); }
            AppendMenuW(m,MF_POPUP,(UPTR)replace,L"Save config to profile");
        }
    }
    AppendMenuW(m,MF_STRING,CopyConfig,L"Copy config to clipboard");
    AppendMenuW(m,MF_SEPARATOR,0,0);
    AppendMenuW(m,MF_STRING,Uninstall,L"Uninstall rreticle");
    AppendMenuW(m,MF_STRING,Quit,L"Exit");
    SetForegroundWindow(w);
    int selected=TrackPopupMenu(m,TPM_RIGHTBUTTON|TPM_RETURNCMD,p.x,p.y,0,w,0);
    DestroyMenu(m); if(accent)DeleteObject(accent); if(configure)DeleteObject(configure); PostMessageW(w,WM_NULL,0,0);
    action(selected);
}
// A click shows or hides the reticle after one double-click interval; a double click pastes a config instead.
// Two clicks inside the interval count as a double click even when the shell sends no WM_LBUTTONDBLCLK.
static bool clickPending, skipUp;
static LRESULT WINAPI ownerProc(HWND w,UINT m,WPARAM a,LPARAM b) {
    if(taskbar && m==taskbar) { addTray(); if(!trayAdded) DestroyWindow(w); return 0; }
    switch(m) {
    case WM_APP+1:
        if(b==WM_LBUTTONDBLCLK) {
            if(clickPending) { KillTimer(w,2); clickPending=false; }
            skipUp=true; pasteConfig();
        } else if(b==WM_LBUTTONUP) {
            if(skipUp) skipUp=false;
            else if(clickPending) { KillTimer(w,2); clickPending=false; pasteConfig(); }
            else if(SetTimer(w,2,GetDoubleClickTime(),0)) clickPending=true;
            else toggle();
        }
        if(b==WM_RBUTTONUP) menu(w);
        return 0;
    case WM_APP+2: configure(); return 0;
    case WM_COPYDATA: {
        auto data=(const COPYDATASTRUCT*)b;
        return data && data->dwData==1 && data->lpData && apply((const char*)data->lpData,data->cbData);
    }
    case WM_TIMER:
        if(a==2) { KillTimer(w,2); clickPending=false; toggle(); return 0; }
        if(a==1 && !refresh()) failClosed();
        return 0;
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
        if(!n) {
            // A new download with a built-in crosshair hands it to the running copy once.
            DWORD seed=0; unsigned length=embeddedConfig(seed); candidate={};
            if(length && seed!=readSeed() && parsePreset(incoming,length,candidate)) { n=length; embeddedSeed=seed; }
        }
        if(n) {
            COPYDATASTRUCT data={1,n,incoming};
            UPTR applied=0;
            if(!old || !SendMessageTimeoutW(old,WM_COPYDATA,0,(LPARAM)&data,3,2000,&applied) || !applied) {
                error(L"Settings update not confirmed. Check the running instance and retry.");
                CloseHandle(mutex); ExitProcess(1);
            }
            writeSeed();
        } else if(old) PostMessageW(old,WM_APP+2,0,0);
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
