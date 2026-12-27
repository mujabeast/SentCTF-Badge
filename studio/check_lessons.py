"""Apply the published diffs to temporary trees and syntax-check them with PlatformIO flags.
Run `pio run -e badge -t compiledb` in firmware first. Requires Node 22+, Git, Python 3.
"""
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
import os
import json
import shlex
import shutil
import tempfile
import subprocess

HERE = Path(__file__).resolve().parent
FW = HERE.parent / 'firmware'


def node(code):
    return subprocess.check_output(['node', '--input-type=module', '-e', code], cwd=HERE)


def check_cpp(filename, folder):
    row = commands[filename]
    source = folder / filename
    relative = row['file']
    command = row['command']
    # Remove compilation database output flags. Compile only in the disposable tree.
    flags = command[command.index(' -c ')+4: -len(relative)].strip().replace(' -MMD ', ' ')
    compiler = command.split(' -o ', 1)[0].strip('"')
    if os.name == 'nt':
        args = f'"{compiler}" -fsyntax-only -I"{folder / "src"}" -I"{folder / "include"}" {flags} "{source}"'
    else:
        args = [compiler, '-fsyntax-only', '-I'+str(folder/'src'), '-I'+str(folder/'include'),
                *shlex.split(flags), str(source)]
    result = subprocess.run(args, cwd=FW, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    if result.returncode:
        raise RuntimeError(result.stdout.decode(errors='replace')[-2000:])


def exercise(entry):
    number, lesson = entry
    with tempfile.TemporaryDirectory() as space:
        root = Path(space)
        folder = root / 'firmware'
        if number == 22:
            script = lesson['extra'].split('<script type="module">', 1)[1].split('</script>')[0]
            subprocess.run(['node','--input-type=module','--check'],input=script.encode(),check=True)
            return '22 browser module parses'
        shutil.copytree(FW / 'src', folder / 'src')
        shutil.copytree(FW / 'include', folder / 'include')
        patch = lesson['patch'].encode()
        subprocess.run(['git', '-c', 'core.autocrlf=false', 'apply', '--check', '-'], cwd=root, input=patch, check=True)
        subprocess.run(['git', '-c', 'core.autocrlf=false', 'apply', '-'], cwd=root, input=patch, check=True)
        files = set()
        for filename, old, new in lesson['edits']:
            assert new in (folder / filename).read_text(encoding='utf8'), filename
            if filename.endswith('.cpp'):
                files.add(filename)
        for name in files:
            check_cpp(name, folder)
        subprocess.run(['git', '-c', 'core.autocrlf=false', 'apply','--reverse','-'], cwd=root, input=patch, check=True)
        for filename, *_ in lesson['edits']:
            assert (folder / filename).read_bytes() == (FW / filename).read_bytes()
        if number == 5:
            (folder / 'include' / 'art.h').write_bytes(node(
                "import {sourceCode} from './web/edit.js';console.log(sourceCode([{bytes:new Uint8Array(1024),ms:200}],true))"))
            path = folder / 'src/core/faces.cpp'
            snippet = lesson['extra'].split('// Put these two lines at the start of drawFace instead.\n')[1]
            path.write_text('#include "art.h"\n' + path.read_text(encoding='utf8').replace(
                'void Badge::drawFace() {','void Badge::drawFace() {\n'+snippet), encoding='utf8')
            check_cpp('src/core/faces.cpp', folder)
        return f'{number:02} ' + ', '.join(sorted(files)) + (' + header' if number == 5 else '')


if __name__ == '__main__':
    db = json.loads((FW/'compile_commands.json').read_text(encoding='utf8'))
    commands = {row['file'].replace('\\','/'):row for row in db}
    lessons = json.loads(node("import {lessons} from './web/lessons.js';console.log(JSON.stringify(lessons))"))
    assert len(lessons)==22
    with ThreadPoolExecutor(max_workers=3) as jobs:
        for response in jobs.map(exercise, enumerate(lessons, 1)):
            print('PASS', response, flush=True)
