"""Developer checks for the built player, distribution allowlist and optional QR bitmaps."""
from pathlib import Path
import argparse
import hashlib
import re
import struct

from build import FW, OUT, PAGES


def images():
    marker = b'SENT-R11-S3-N8-PLAYER-2'
    for name in ('badge', 'devkit', 'sim', 'beacon', 'lamp', 'ranger'):
        binary = (FW / '.pio' / 'build' / name / 'firmware.bin').read_bytes()
        assert 65536 <= len(binary) <= 3342336
        assert binary[0] == 0xe9 and 1 <= binary[1] <= 16
        assert struct.unpack_from('<H', binary, 12)[0] == 9
        assert struct.unpack_from('<I', binary, 32)[0] == 0xabcd5432
        assert (marker in binary) == (name == 'badge'), name
        print(name, len(binary), hashlib.sha256(binary).hexdigest())
    print('PASS six S3 application headers and slot bounds, only player has Studio target marker')


def distribution():
    names = set(PAGES) | {'badge.wasm', 'worker.js'}
    assert names == {entry.name for entry in OUT.iterdir()}
    pattern = re.compile(rb'SCTF\{|C:\\Users\\|BEGIN PRIVATE KEY|answer DOG|[A-Za-z]+_SECRET=|testWire')
    for name in names:
        entry = OUT / name
        assert not entry.is_symlink() and entry.is_file()
        assert not pattern.search(entry.read_bytes()), name
    print('PASS static distribution:', len(names), 'allowlisted assets')


def decode_qr(folder):
    from PIL import Image
    import zxingcpp
    expected = ['Marigold', 'https://a.co', 'https://github.com/ntus', 'https://ntu.edu.sg/' + 'f' * 53]
    for index, value in enumerate(expected):
        data = (folder / f'qr{index}.raw').read_bytes()
        assert len(data) == 1024
        # Left 64 by 64 pixels are the QR viewport. No replacement quiet zone or recolouring.
        pixels = bytes(255 if data[x+128*(y//8)] & (1 << (y%8)) else 0
                       for y in range(64) for x in range(64))
        bitmap = Image.frombytes('L', (64,64), pixels).resize((768,768), Image.Resampling.NEAREST)
        result = zxingcpp.read_barcode(bitmap)
        assert result and result.text == value, (index, getattr(result,'text',None))
        print('PASS QR', index, len(value), 'ASCII characters')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--qr', type=Path, help='Optional directory of raw frames produced by test.mjs')
    parser.add_argument('--images', action='store_true', help='Check all six application binaries after PlatformIO builds')
    flags = parser.parse_args()
    distribution()
    if flags.images:
        images()
    if flags.qr:
        decode_qr(flags.qr)
