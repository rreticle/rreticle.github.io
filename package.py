from pathlib import Path
import json, shutil, zipfile, hashlib, base64
p=Path(__file__).resolve().parent
native=p/'native'; web=p/'web'; dist=p/'release'; dist.mkdir(exist_ok=True)
files=['main.cpp','preset.h','winmini.h','build.py','app.manifest']
sources={name:(native/name).read_text() for name in files}
sources['web/index.template.html']=(web/'index.template.html').read_text()
sources['package.py']=(p/'package.py').read_text()
sources['README.md']=(p/'README.md').read_text()
lines=sum(len(sources[n].splitlines()) for n in files[:3]);exe=native/'build/rreticle.exe';size=exe.stat().st_size;digest=hashlib.sha256(exe.read_bytes()).hexdigest()
with zipfile.ZipFile(dist/'source.zip','w',zipfile.ZIP_DEFLATED) as z:
    for n in files+['icon.ico','icon_16.png']:z.write(native/n,'native/'+n)
    for n in ['package.py','README.md']:z.write(p/n,n)
    z.write(web/'index.template.html','web/index.template.html')
    for f in (p/'tests').glob('*'):
        if f.is_file():z.write(f,'tests/'+f.name)
enc=lambda b:base64.b64encode(b).decode()
html=(web/'index.template.html').read_text().replace('__LINES__',str(lines)).replace('__SIZE__',f'{size/1024:g}').replace('__HASH__',digest).replace('__EXE64__',enc(exe.read_bytes())).replace('__ZIP64__',enc((dist/'source.zip').read_bytes()))
html=html.replace('src="icon_16.png"','src="data:image/png;base64,'+enc((native/'icon_16.png').read_bytes())+'"').replace('href="icon_16.png"','href="data:image/png;base64,'+enc((native/'icon_16.png').read_bytes())+'"')
html=html.replace('__SOURCES__',json.dumps(sources,ensure_ascii=True).replace('<','\\u003c'))
(dist/'index.html').write_text(html)
shutil.copy2(exe,dist/'rreticle.exe');shutil.copy2(native/'icon_16.png',dist/'icon_16.png');shutil.copy2(p/'README.md',dist/'README.md')
(dist/'SHA256SUMS.txt').write_text(''.join(f'{hashlib.sha256(f.read_bytes()).hexdigest()}  {f.name}\n' for f in sorted(dist.iterdir()) if f.is_file() and f.name!='SHA256SUMS.txt'))
print(f'{lines} native source lines; {size} bytes; SHA256 {digest}')
