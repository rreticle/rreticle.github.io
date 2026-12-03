#!/usr/bin/env python3
"""Build the Windows tray app and the website from the files in native/ and web/.

Runs the native codec tests, cross-compiles rreticle.exe, packages index.html
(which embeds the executable and source archive) and refreshes downloads/.
"""
import hashlib, pathlib, shutil, subprocess, tempfile

root = pathlib.Path(__file__).resolve().parents[1]
tests = root / 'tests'

def run(*args, cwd=root):
    subprocess.run([str(a) for a in args], check=True, cwd=cwd)

with tempfile.TemporaryDirectory() as tmp:
    tmp = pathlib.Path(tmp)
    # Browser-generated configs must decode identically in the native parser, glass
    # outlines must get the same window on every pixel, and filters the same matrix.
    pairs = []
    for text in sorted(tests.glob('generated_*.rreticle')):
        code = text.with_suffix('.code')
        if code.exists():
            pairs += [text, code]
    for name, args in [('config_test', pairs), ('center_test', []), ('preset_test', sorted(tests.glob('generated_*.rreticle'))),
                       ('glass_test', [tests / 'glass_cases.txt'])]:
        run('clang++', '-std=c++17', '-O1', tests / f'{name}.cpp', '-o', tmp / name)
        run(tmp / name, *args, cwd=tests)
    if pairs:
        run('clang++', '-std=c++17', '-O1', tests / 'hardening_test.cpp', '-o', tmp / 'hardening_test')
        run(tmp / 'hardening_test', pairs[0], cwd=tests)

run('python3', root / 'native' / 'build.py')
run('python3', root / 'package.py')
release = root / 'release'
exe = (release / 'rreticle.exe').read_bytes()
if exe[:2] != b'MZ':
    raise RuntimeError('Not a Windows PE executable')
shutil.copy2(release / 'index.html', root / 'index.html')
shutil.copy2(release / 'rreticle.exe', root / 'rreticle.exe')
downloads = root / 'downloads'
shutil.copy2(release / 'rreticle.exe', downloads / 'rreticle.exe')
shutil.copy2(release / 'source.zip', downloads / 'rreticle-source.zip')
(downloads / 'SHA256SUMS.txt').write_text(''.join(
    f'{hashlib.sha256((downloads / n).read_bytes()).hexdigest()}  {n}\n'
    for n in ['rreticle.exe', 'rreticle-source.zip']))
print('Built', len(exe), 'bytes, SHA-256', hashlib.sha256(exe).hexdigest())
