#!/usr/bin/env python3
"""Rebuild the native tray update and matching website/source archive."""
import base64, hashlib, io, json, pathlib, re, subprocess, tempfile, zipfile

root = pathlib.Path(__file__).resolve().parents[1]
page = root / 'index.html'
html = page.read_text(encoding='utf-8')
start = html.index('const sources=')
end = html.index('\n', start)
line = html[start:end]
split = line.rindex(', nativeNames=')
sources = json.loads(line[len('const sources='):split])
native_names = line[split:]

def replace(s, old, new):
    if old not in s:
        raise RuntimeError('Expected source anchor not found: '+old[:100])
    return s.replace(old,new,1)

if 'static void copyConfig()' not in sources['main.cpp']:
    h = sources['winmini.h']
    h = replace(h, 'DEF(BOOL,GlobalUnlock,(HANDLE))', 'DEF(BOOL,GlobalUnlock,(HANDLE)) DEF(HANDLE,GlobalAlloc,(UINT,SIZE_T)) DEF(HANDLE,GlobalFree,(HANDLE)) DEF(HMODULE,LoadLibraryExW,(LPCWSTR,HANDLE,DWORD)) DEF(void*,GetProcAddress,(HMODULE,const char*))')
    h = replace(h, 'DEF(HANDLE,GetClipboardData,(UINT))', 'DEF(HANDLE,GetClipboardData,(UINT)) DEF(BOOL,EmptyClipboard,()) DEF(HANDLE,SetClipboardData,(UINT,HANDLE)) DEF(BOOL,SystemParametersInfoW,(UINT,UINT,void*,UINT))')
    sources['winmini.h'] = h
    p = sources['preset.h']
    p = replace(p, 'inline void matrix(', '''// Encode a validated preset using the same compact format as the web editor.
inline unsigned encodeConfig(const Preset& c,char* out,unsigned cap) {
    const char alphabet[]="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    const int fields[]={c.w,c.h,c.x,c.y,c.contrast,c.saturation,c.amount,c.bias[0],c.bias[1],c.bias[2],c.opacity,c.modulation,c.customOutline,c.outline[0],c.outline[1],c.outline[2],c.center[0],c.center[1],c.center[2]};
    const int lo[]={1,1,-500,-500,100,0,0,-500,-500,-500,10,0,0,0,0,0,0,0,0};
    if(cap<43 || c.w<1 || c.h<1 || c.w>Limit || c.h>Limit) return 0;
    unsigned n=0;
    out[n++]='r';out[n++]='r';out[n++]='1';out[n++]=':';
    for(int i=0;i<19;++i) {
        int v=fields[i]-lo[i];if(v<0||v>4095)return 0;
        out[n++]=alphabet[v/64];out[n++]=alphabet[v%64];
    }
    bool any=false;int total=c.w*c.h;
    for(int i=0;i<total;) {
        int v=c.mask[i],run=1;if(v>5||n>=cap)return 0;
        any|=v!=0;
        while(run<10&&i+run<total&&c.mask[i+run]==v)++run;
        out[n++]=alphabet[v*10+run-1];i+=run;
    }
    return any?n:0;
}
inline void matrix(''')
    sources['preset.h']=p
    c=sources['main.cpp']
    c=replace(c,'static void addTray() {','''// Export the current mask, including runtime layer toggles and nearest-pixel size.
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
static void addTray() {''')
    c=replace(c,'Quick=10, Configure=11 };','Quick=10, Configure=11, CopyConfig=12 };')
    c=replace(c,'if(id==Load) { pasteConfig(); return; }','if(id==Load) { pasteConfig(); return; }\n    if(id==CopyConfig) { copyConfig(); return; }')
    c=replace(c,'static void menu(HWND w) {\n    POINT','static void menu(HWND w) {\n    syncMenuTheme(w);\n    POINT')
    c=replace(c,'AppendMenuW(m,MF_STRING,Load,L"Paste config");','AppendMenuW(m,MF_STRING,Load,L"Paste config");\n    AppendMenuW(m,MF_STRING,CopyConfig,L"Copy current config");')
    c=replace(c,'SetProcessDpiAwarenessContext((HANDLE)(long long)-4);','SetProcessDpiAwarenessContext((HANDLE)(long long)-4);\n    syncMenuTheme(nullptr);')
    # The user previously requested that Configure launch the hosted configurator.
    a=c.index('static void configure() {')
    b=c.index('static void action(int id)',a)
    c=c[:a]+'''static void configure() {
    if((UPTR)ShellExecuteW(owner,L"open",L"https://rreticle.github.io/",0,0,SW_SHOW)<=32)
        error(L"Open https://rreticle.github.io/ in your browser.");
}
'''+c[b:]
    sources['main.cpp']=c

old_zip=re.search(r"binaryDownload\('([A-Za-z0-9+/=]+)','rreticle-source\.zip'",html)
if not old_zip: raise RuntimeError('Source archive not found')
with zipfile.ZipFile(io.BytesIO(base64.b64decode(old_zip.group(1)))) as archive:
    files={name:archive.read(name) for name in archive.namelist() if not name.endswith('/')}
native=['main.cpp','preset.h','winmini.h','build.py','app.manifest']
with tempfile.TemporaryDirectory() as tmp:
    work=pathlib.Path(tmp)
    for name in native:
        (work/name).write_text(sources[name],encoding='utf-8')
    for name in ['icon.ico','icon_16.png']:
        (work/name).write_bytes(files['native/'+name])
    # Validate the compact codec on the host before building the Windows executable.
    (work/'codec_test.cpp').write_text('''#include "preset.h"
#include <cassert>
int main(){
    Preset a{},b{};
    a.w=a.h=96;a.x=-500;a.y=500;a.contrast=1500;a.saturation=1000;
    a.amount=1000;a.bias[0]=-500;a.bias[1]=500;a.opacity=60;a.modulation=60;
    a.center[0]=114;a.center[1]=239;a.center[2]=180;
    for(int i=0;i<a.w*a.h;++i)a.mask[i]=i%6;
    char text[MaxText];unsigned n=encodeConfig(a,text,sizeof(text));
    assert(n&&parseConfig(text,n,b)&&b.w==a.w&&b.h==a.h&&b.x==a.x&&b.y==a.y&&b.contrast==a.contrast&&b.bias[0]==a.bias[0]);
    for(int i=0;i<a.w*a.h;++i)assert(a.mask[i]==b.mask[i]);
    assert(!encodeConfig(a,text,42));return 0;
}
''')
    subprocess.run(['clang++','-std=c++17',str(work/'codec_test.cpp'),'-o',str(work/'codec_test')],check=True)
    subprocess.run([str(work/'codec_test')],check=True)
    subprocess.run(['python3',str(work/'build.py')],check=True)
    exe=(work/'build/rreticle.exe').read_bytes()
if exe[:2]!=b'MZ':raise RuntimeError('Not a Windows PE executable')
digest=hashlib.sha256(exe).hexdigest()
lines=sum(len(sources[n].splitlines()) for n in native[:3])

# Keep website, bundled binary, source viewer and source ZIP in sync.
prefix=html[:start]
tail=html[end:]
prefix=prefix.replace('v0.5.4','v0.5.5')
prefix=re.sub(r'<b>\d+</b><span>Lines of native C\+\+',f'<b>{lines}</b><span>Lines of native C++',prefix,count=1)
prefix=re.sub(r'<b>[\d.]+ KiB</b><span>Windows executable',f'<b>{len(exe)/1024:g} KiB</b><span>Windows executable',prefix,count=1)
prefix=re.sub(r'(<code style="overflow-wrap:anywhere">)[a-f0-9]{64}(</code>)',lambda m:m[1]+digest+m[2],prefix,count=1)
prefix=prefix.replace('The current executable’s Configure command opens a local index.html file if it is beside the executable. You can also visit this website directly.','Configure opens this website in your browser. Select Copy current config in the tray to recover your current design, including hotkey changes.')
prefix=prefix.replace('The native app reads the clipboard only when Paste config is selected.','The native app reads or writes the clipboard only when Paste config or Copy current config is selected, respectively.')
template_tail=re.sub(r"binaryDownload\('[A-Za-z0-9+/=]+','rreticle\.exe'","binaryDownload('__EXE64__','rreticle.exe'",tail,count=1)
template_tail=re.sub(r"binaryDownload\('[A-Za-z0-9+/=]+','rreticle-source\.zip'","binaryDownload('__ZIP64__','rreticle-source.zip'",template_tail,count=1)
template_prefix=re.sub(r'(src|href)="data:image/png;base64,[A-Za-z0-9+/=]+"',r'\1="icon_16.png"',prefix)
template_prefix=template_prefix.replace(f'<b>{lines}</b><span>Lines of native C++','<b>__LINES__</b><span>Lines of native C++').replace(f'<b>{len(exe)/1024:g} KiB</b>','<b>__SIZE__ KiB</b>').replace(digest,'__HASH__')
sources['web/index.template.html']=template_prefix+'const sources=__SOURCES__'+native_names+template_tail
sources['README.md']='''# яReticle — v0.5.5

The portable Windows overlay uses physical pixels and the Windows Magnification API for adaptive colors. Run rreticle.exe, configure a reticle at https://rreticle.github.io/, select Copy config, and use Paste config in the tray. Copy current config exports the active mask with current size and layer changes. Configure opens the website. Clipboard operations are initiated by the user. The tray uses native menus with optional Windows dark-mode support.

Build using Python 3, Clang and LLD: python native/build.py, then python package.py. The source is unsigned and not independently audited. Game and anti-cheat compatibility require real Windows testing. The native renderer uses no network APIs; browser launch is an explicit action. Configs are bounded rr1: pixel-mask data, not executable code. Legacy version 1 text is supported.
'''
for name in native:files['native/'+name]=sources[name].encode()
for name in ['web/index.template.html','README.md','package.py']:files[name]=sources[name].encode()
# Include the same-origin screenshots for offline inspection of the source archive.
for asset in (root/'assets/gallery').glob('*'):
    if asset.is_file():files[asset.relative_to(root).as_posix()]=asset.read_bytes()
archive=io.BytesIO()
with zipfile.ZipFile(archive,'w',zipfile.ZIP_DEFLATED) as z:
    for name,data in files.items():z.writestr(name,data)
tail=template_tail.replace('__EXE64__',base64.b64encode(exe).decode()).replace('__ZIP64__',base64.b64encode(archive.getvalue()).decode())
page.write_text(prefix+'const sources='+json.dumps(sources,ensure_ascii=True).replace('<','\\u003c')+native_names+tail,encoding='utf-8')
(root/'rreticle.exe').write_bytes(exe)
print('Built',len(exe),'bytes, SHA-256',digest)
