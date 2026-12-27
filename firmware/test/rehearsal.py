"""Run the actual app through the complete desktop event. No internet or hardware."""
from pathlib import Path
import sys
import time
from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'sim'))
from lab import Lab, UP, DOWN, BACK, OK, HOME, screen_image, sample_code


def expect(stats, page):
    assert stats[3] == page, (stats, page)


def expansion():
    lab = Lab()
    lab.advance(1700)
    for i in range(13):
        lab.visit(0, 8 if i < 7 else 9, i if i < 7 else i - 7)
        lab.advance(160)
        pixels, stats = lab.read(0)
        expect(stats, 35)
        assert sum(bool(b) for b in pixels[256:768]) > 25
        lab.tap(0, HOME)
        assert lab.read(0)[1][4] == 0
    lab.visit(0, 8, 7)
    assert lab.read(0)[1][4] == 0
    lab.tap(0, OK)
    assert lab.read(0)[1][4] == 13
    lab.tap(0, BACK)
    assert lab.read(0)[1][4] == 0
    lab.tap(0, HOME)
    lab.visit(0, 9, 0)
    lab.send(0, 0, 'sim connect')
    lab.tap(0, OK, DOWN)
    assert 'code 81' in lab.pop(0)
    lab.tap(0, 8)
    lab.send(0, 0, 'sim disconnect')
    lab.advance(6000)
    lab.send(0, 0, 'sim connect')
    lab.advance(6000)
    assert 'report' not in lab.pop(0)
    lab.visit(0, 9, 2)
    lab.send(0, 0, 'sim nec')
    lab.tap(0, OK, OK, HOME)
    lab.set(0, 2, 0)
    lab.advance(1800)
    lab.visit(0, 9, 1)
    lab.tap(0, OK)
    assert '67 timings' in lab.pop(0)
    for i in (0, 1):
        lab.visit(i, 8, 1)
    lab.tap(1, DOWN, OK)
    lab.tap(0, *([OK] * 9))
    assert lab.read(0)[1][4] == 10 and lab.read(1)[1][4] == 9
    # No simulated CSI values: exercise pairing, exit and observation of missing data only.
    for i in (0, 1):
        lab.visit(i, 8, 5)
    lab.tap(1, DOWN, OK)
    lab.tap(0, *([OK] * 9))
    lab.tap(0, OK)
    lab.advance(60)
    assert lab.read(1)[1][0] > 0
    lab.send(1, 0, 'sim key')
    lab.tap(1, OK)
    lab.advance(60)
    before = lab.read(1)[1][0]
    lab.tap(0, UP, OK)
    lab.advance(60)
    assert lab.read(1)[1][0] == before
    lab.send(0, 0, 'sim key')
    lab.tap(0, OK)
    lab.advance(60)
    assert lab.read(1)[1][0] != before
    lab.visit(0, 8, 4)
    lab.tap(0, OK, OK)
    lab.advance(2000)
    lab.set(0, 4, 0)
    lab.advance(5000)
    assert 'report' not in lab.pop(0)
    print('PASS: 14 desktop apps including simulated Lion Portal, mock disconnect & USB removal, reboot/IR, pair roles and lamp policy (mock, not HMAC)')


def rehearsal():
    engine = Lab()
    snapshots = []

    def record(label, who=0):
        pixels, stats = engine.read(who)
        assert any(pixels), label
        snapshots.append((label, screen_image(pixels, 2), stats[:3]))

    engine.advance(640)
    record('Boot')
    engine.advance(1250)
    record('Name tag')
    engine.tap(0, OK)
    record('Main menu')
    engine.visit(0, 4)
    record('My QR')
    for guest in (1, 3, 4):
        engine.set(1, 5, guest)
        for i in (0, 1):
            engine.visit(i, 0, 0)
        engine.advance(2300)
        if guest == 1:
            record('Match codes')
        engine.tap(0, OK)
        engine.advance(620)
        engine.tap(1, OK)
        engine.advance(2000)
        if guest == 1:
            record('Card exchange')
        assert engine.read(1)[1][6] == 1
    details = engine.read(0)[1]
    assert details[6] == 3 and details[7] == 512, details
    engine.visit(0, 0, 1)
    record('Contact book')
    for who in (0, 1):
        engine.visit(who, 0, 2)
    engine.advance(800)
    record('BLE room')
    assert engine.read(0)[1][4] == 2
    engine.visit(0, 1)
    record('Challenge book')
    for q in range(9):
        engine.visit(0, 1, q)
        expect(engine.read(0)[1], 15)
        if q == 0:
            engine.tap(0, UP, DOWN, UP, DOWN, OK, BACK, OK, BACK)
            record('Practice flag')
        if q == 1:
            assert 'animal' in engine.send(0, 1, 'zoo')
            engine.send(0, 1, 'answer DOG')
        if q == 2:
            engine.send(0, 0, 'callsign star')
        if q == 3:
            engine.advance(1500)
            record('IR beacon')
            engine.tap(0, OK)
            engine.advance(450)
        if q == 4:
            record('BLE puzzle')
            engine.send(0, 2, 'SKY')
        if q == 5:
            engine.send(0, 0, 'morse SUN')
        if q == 6:
            engine.send(0, 0, 'postcard LEAF')
        if q == 7:
            engine.set(0, 1, 1)
            engine.advance(1300)
        if q == 8:
            record('Trail Map')
            engine.send(0, 3, 'map')
        assert engine.read(0)[1][7] & (1 << q), q
    assert engine.read(0)[1][7] == 1023
    engine.set(0, 2, 0)
    engine.advance(1800)
    assert engine.read(0)[1][6:8] == [3, 1023]
    record('Restored state')
    engine.visit(0, 2)
    record('Arcade')
    for game, title in enumerate(('Snake', 'Echo Paws', 'IR duel', 'Rock Paper Claw',
                                   'Pocket Sentinel', 'Spark Tag', 'Cloud Cub', 'Brick Patrol')):
        engine.visit(0, 2, game)
        expect(engine.read(0)[1], 17)
        engine.tap(0, OK)
        if game == 5:
            engine.tap(0, UP)
        engine.advance(670 if game == 1 else 175)
        record(title)
    engine.visit(0, 3)
    record('Field tools')
    for tool in range(9):
        engine.visit(0, 3, tool)
        if tool == 0:
            engine.tap(0, OK)
            engine.advance(1500)
            record('Event link')
        if tool == 3:
            record('I2C bus')
        if tool == 6:
            record('2FA sample')
    engine.visit(0, 5)
    record('Settings')
    engine.set(0, 2, 1)
    assert engine.send(0, 0, 'test').startswith('TEST WAIT')
    engine.advance(4200)
    engine.tap(0, UP, DOWN, BACK, OK, OK)
    assert engine.send(0, 0, 'test').startswith('TEST PASS')
    record('Factory mode')
    record('Organiser beacon', 2)
    engine.links(0)
    for who in (0, 1):
        engine.visit(who, 0, 0)
    engine.advance(48000)
    record('Timeout recovery')
    assert sample_code(59) == 287082
    print('PASS: three guest identities, 10 puzzles, IR station, BLE mode, reset, 8 games, 9 tools, factory & timeout')
    return snapshots


def poster(items, path):
    cols = 4
    rows = (len(items) + cols - 1) // cols
    canvas = Image.new('RGB', (cols * 282 + 24, rows * 178 + 110), '#11151c')
    draw = ImageDraw.Draw(canvas)
    try:
        heading = ImageFont.truetype('segoeuib.ttf', 29)
        font = ImageFont.truetype('segoeui.ttf', 15)
    except OSError:
        heading = ImageFont.load_default(size=26)
        font = ImageFont.load_default(size=14)
    draw.text((26, 13), 'SentCTF   /   Badge Lab', fill='#ffbe81', font=heading)
    draw.text((28, 57), 'ESP32-S3   /   128 x 64 framebuffer   /   Desktop rehearsal   /   Mock radio and sensors   /   Practice flags only', fill='#b2c7cf', font=font)
    for i, (title, pixels, leds) in enumerate(items):
        x, y = 24 + i % cols * 282, 94 + i // cols * 178
        draw.rounded_rectangle((x, y, x + 270, y + 165), 10, fill='#202833')
        draw.text((x + 8, y + 4), title, fill='#f2ede2', font=font)
        for n, rgb in enumerate(leds):
            colour = [(rgb >> shift) & 255 for shift in (16, 8, 0)]
            light = tuple(int(20 + 234 * c / max(max(colour), 8)) for c in colour)
            draw.ellipse((x + 220 + 15 * n, y + 10, x + 228 + 15 * n, y + 18), fill=light)
        canvas.paste(pixels, (x + 7, y + 29))
    canvas.save(path)


if __name__ == '__main__':
    expansion()
    sheets = rehearsal()
    if len(sys.argv) > 1:
        poster(sheets, Path(sys.argv[1]))
