#!/usr/bin/env python3
"""Cross-compile using Clang and LLD; no Windows SDK or CRT required."""
import pathlib, re, subprocess, struct, io, sys, shutil
p=pathlib.Path(__file__).resolve().parent
out=p/'build';out.mkdir(exist_ok=True)
def run(*args): subprocess.run([str(x) for x in args],check=True,cwd=p)
header=(p/'winmini.h').read_text()
libs={'KERNEL32':[], 'USER32':[], 'GDI32':[], 'SHELL32':[], 'ADVAPI32':[], 'Magnification':[], 'COMDLG32':[]}
lines=header.split('extern "C" {')[1].split('\n}')[0].strip().strip().splitlines()
for line,lib in zip(lines,libs):
    libs[lib]=re.findall(r'DEF\([^,]+,([^,]+),',line)
assert all(libs.values()),libs
for lib, funcs in libs.items():
    df=out/(lib+'.def');df.write_text('LIBRARY '+lib+'.dll\nEXPORTS\n'+'\n'.join(funcs)+'\n')
    run('lld-link','/lib','/def:'+str(df),'/machine:x64','/out:'+str(out/(lib+'.lib')))
# Standard Windows .res records: icon and group icon, plus application manifest.
def resource(typ,name,data,lang=0x409):
    head=struct.pack('<HHHHIHHII',0xffff,typ,0xffff,name,0,0x1030,lang,0,0)
    return struct.pack('<II',len(data),8+len(head))+head+data+b'\0'*((-len(data))%4)
res=struct.pack('<IIHHHHIHHII',0,32,0xffff,0,0xffff,0,0,0,0,0,0)
raw=(p/'icon.ico').read_bytes();_,_,n=struct.unpack_from('<HHH',raw)
group=struct.pack('<HHH',0,1,n)
for i in range(n):
    w,h,colors,reserved,planes,bpp,size,offset=struct.unpack_from('<BBBBHHII',raw,6+i*16)
    res+=resource(3,1+i,raw[offset:offset+size]);group+=struct.pack('<BBBBHHIH',w,h,colors,reserved,planes,bpp,size,1+i)
res+=resource(14,101,group)
res+=resource(24,1,(p/'app.manifest').read_bytes());(out/'app.res').write_bytes(res)
run('clang++','--target=x86_64-pc-windows-msvc','-std=c++17','-O2','-ffreestanding','-fno-builtin','-fno-exceptions','-fno-rtti','-fno-stack-protector','-mno-stack-arg-probe','-Wall','-Wextra','-Wno-unused-parameter','-c','main.cpp','-o',out/'main.obj')
run('lld-link','/subsystem:windows','/entry:entry','/nodefaultlib','/machine:x64','/brepro','/dynamicbase','/nxcompat','/highentropyva','/out:'+str(out/'rreticle.exe'),out/'main.obj',out/'app.res',*[out/(l+'.lib') for l in libs])
print(out/'rreticle.exe')
