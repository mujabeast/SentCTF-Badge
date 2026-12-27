"""Rebuild and run the portable firmware tests / simulator. No hardware required."""
from pathlib import Path
import os
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / 'build'
BUILD.mkdir(exist_ok=True)


def build(main, name):
    common = ['-O2', '-Wall', '-Wextra', '-Iinclude', '-Isrc', '-Ilib/qr/src']
    c_file = 'lib/qr/src/qrcodegen.c'
    qr = BUILD / 'qr.o'
    pic = [] if os.name == 'nt' else ['-fPIC']
    subprocess.run(['gcc', '-std=c99', *common, *pic, '-c', c_file, '-o', qr], cwd=ROOT, check=True)
    sources = [str(path.relative_to(ROOT)) for path in sorted((ROOT / 'src').rglob('*.cpp'))
               if 'hal' not in path.parts and path.name != 'main.cpp']
    shared = main == 'sim/host.cpp'
    if shared:
        suffix = '.dll' if os.name == 'nt' else '.so'
        link = ['-shared', '-static'] if os.name == 'nt' else ['-shared', '-fPIC']
    else:
        suffix = '.exe' if os.name == 'nt' else ''
        link = []
        common.append('-DSENT_PLAYER')  # Exercise the player gate against Fake, never physical flash.
    exe = BUILD / (name + suffix)
    subprocess.run(['g++', '-std=c++17', '-DSENT_NATIVE', '-Werror', *common,
                    *link, *sources, main, qr, '-o', exe], cwd=ROOT, check=True)
    return exe


if __name__ == '__main__':
    if '--sim' in sys.argv:
        build('sim/host.cpp', 'badge')
    else:
        subprocess.run([build('test/check.cpp', 'check')], cwd=ROOT, check=True)
