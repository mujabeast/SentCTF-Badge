"""Local, explicit-allowlist Pages build. Never traverse the containing repository."""
from pathlib import Path
import hashlib
import os
import re
import shutil
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
FW = HERE.parent / 'firmware'
OUT = HERE / 'dist'
SOURCE = HERE / 'web'
PAGES = ['index.html', 'style.css', 'studio.js', 'serial.js', 'device.js', 'edit.js',
         'guide.js', 'lessons.js', 'front.webp', 'back.webp', 'oled.svg', 'Inter.woff2', 'NOTICE.txt', 'portal.html']


def compile_core(dst):
    sdk = Path(os.environ['WASI_SDK_PATH']) / 'bin'
    ext = '.exe' if os.name == 'nt' else ''
    cpp = [p for p in sorted(Path('src').rglob('*.cpp')) if 'hal' not in p.parts
           and p.name not in {'puzzles.cpp', 'console.cpp', 'main.cpp'}]
    options = ['-Oz', '-DSENT_WEB', '-Isrc', '-Iinclude', '-Ilib/qr/src']
    with tempfile.TemporaryDirectory(dir=OUT) as temp:
        qr = Path(temp) / 'qr.o'
        subprocess.run([sdk / ('clang' + ext), '-std=c99', *options, '-c', 'lib/qr/src/qrcodegen.c', '-o', qr], check=True)
        subprocess.run([sdk / ('clang++' + ext), '-std=c++17', '-fno-rtti', '-fno-exceptions',
                        '-mexec-model=reactor', *options, '-Wl,--strip-all', '-Wl,-z,stack-size=131072',
                        *cpp, HERE / 'simulator.cpp', qr, '-o', dst], check=True)
    data = dst.read_bytes()
    if len(data)>600000 or any(s in data for s in [b'SCTF{', b'answer DOG', b'BEGIN PRIVATE', b'pack check']):
        raise SystemExit('Public firmware check failed')
    print('Simulator:', len(data), 'bytes')


def bundle():
    for name in PAGES:
        if name == 'portal.html':
            source = (FW / 'src/apps/portal.h').read_text(encoding='utf-8')
            begin, end = 'R"portal(', ')portal"'
            if source.count(begin) != 1 or source.count(end) != 1:
                raise SystemExit('Missing or ambiguous Pocket Lion page')
            page = source.split(begin, 1)[1].split(end, 1)[0]
            (OUT / name).write_bytes(page.encode('utf-8'))
            continue
        src = SOURCE / name
        if src.is_symlink():
            raise SystemExit('Symlinks not allowed')
        shutil.copyfile(src, OUT / name)
    names = PAGES + ['badge.wasm']
    worker = (HERE / 'worker.js').read_text(encoding='utf-8')
    digest = hashlib.sha256(worker.encode())
    for name in names:
        data = (OUT / name).read_bytes()
        if re.search(rb'SCTF\{|C:\\Users\\|BEGIN PRIVATE KEY', data):
            raise SystemExit('Check for private data: ' + name)
        digest.update(data)
    (OUT / 'worker.js').write_text(worker.replace('@@hash@@', digest.hexdigest()[:20])
        .replace('@@files@@', repr(names)),encoding='utf-8')
    extras = set(p.name for p in OUT.iterdir()) - set(names) - {'worker.js'}
    if extras:
        raise SystemExit('Unexpected output, do not publish: ' + str(extras))
    print('Static payload:', sum(p.stat().st_size for p in OUT.iterdir()), 'bytes')


if __name__ == '__main__':
    OUT.mkdir(exist_ok=True)
    os.chdir(FW)
    if '--pages-only' not in sys.argv:
        compile_core(OUT / 'badge.wasm')
    if '--wasm-only' not in sys.argv:
        bundle()
