"""SentCTF Badge Lab. Calls the real C++ app core, never real radios or serial ports."""
from pathlib import Path
import base64
import binascii
import ctypes as c
import hashlib
import hmac
import os
import subprocess
import sys
import time
import tkinter as tk
from tkinter import ttk
from PIL import Image, ImageTk, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[1]
LIB = ROOT / 'build' / ('badge.dll' if os.name == 'nt' else 'badge.so')
BRAND = Path(__file__).with_name('lion.png')
INK = '#15161e'
PAPER = '#fff2d8'
MUTED = '#b1b3c4'
ORANGE = '#ffb56c'
AQUA = '#6ee2c3'
RAISED = '#272934'
SHADE = '#1e202b'
DARK = '#0c1018'
RED = '#fa8366'
PAGES = ('Splash', 'Name tag', 'Main menu', 'Meet people', 'Swap cards', 'Contacts', 'Card',
         'Remove', 'Export', 'Nearby', 'Messages', 'Beacon', 'Achievements', 'My QR',
         'Challenges', 'Puzzle', 'Arcade', 'Game', 'Field tools', 'Event link', 'IR bench',
         'I2C', 'USB bridge', 'Logic trace', '2FA demo', 'Codecs', 'Health', 'Settings',
         'Handle', 'Reset', 'Confirm', 'About', 'Factory', 'Beacon TX', 'Sleep', 'Lab / Remote')
RADIOS = ('OFF', 'ESP-NOW', 'BLE', 'BLE NOTE', 'MAP AP', 'SIM HID', 'SIM BLE',
          'SIM SURVEY', 'NO CSI', 'SIM TX', 'NO CSI', 'SIM LAMP', 'SIM CTRL')
UP, DOWN, BACK, OK, HOME = range(5)
ACTIONS = {'Swap cards': (0, 0), 'Nearby BLE': (0, 2), 'Messages': (0, 3), 'IR duel': (2, 2),
           'Rock / paper': (2, 3), 'Spark tag': (2, 5), 'IR bench': (3, 2), 'Event link': (3, 0)}


def screen_image(raw, scale=3, brightness=90):
    # SH1106/SSD1306 vertical pages, not a redrawn approximation of the UI.
    pixels = bytes(255 if b & (1 << bit) else 0
                   for page in range(8) for bit in range(8)
                   for b in raw[128 * page:128 * (page + 1)])
    mask = Image.frombytes('L', (128, 64), pixels)
    lum = min(255, 138 + brightness)
    image = Image.new('RGB', (128, 64), '#050e15')
    image.paste((int(lum * 0.84), lum, lum), mask=mask)
    return image.resize((128 * scale, 64 * scale), Image.Resampling.NEAREST)


def sample_code(epoch):
    # RFC 6238 public sample secret only; not an enrolment mechanism.
    data = (epoch // 30).to_bytes(8, 'big')
    digest = hmac.new(b'12345678901234567890', data, hashlib.sha1).digest()
    offset = digest[-1] & 15
    number = int.from_bytes(digest[offset:offset + 4], 'big') & 0x7fffffff
    return number % 1000000


class Lab:
    def __init__(self):
        if not LIB.exists():
            subprocess.run([sys.executable, ROOT / 'tools/native.py', '--sim'], cwd=ROOT, check=True)
        self.dll = c.CDLL(str(LIB))
        functions = {
            'init': (None, c.c_uint32),
            'advance': (None, c.c_uint32),
            'links': (None, c.c_int),
            'key': (None, c.c_int, c.c_int),
            'set': (None, c.c_int, c.c_int, c.c_int),
            'input': (None, c.c_int, c.c_int, c.c_char_p),
            'output': (c.c_size_t, c.c_int, c.c_void_p, c.c_size_t),
            'time': (c.c_uint32, c.c_int),
            'frame': (None, c.c_int, c.c_void_p, c.c_void_p),
        }
        for name, (result, *args) in functions.items():
            fn = getattr(self.dll, 'lab_' + name)
            fn.argtypes = args
            fn.restype = result
            setattr(self, name, fn)
        self.init(int(time.time()))

    def read(self, device):
        bitmap = (c.c_uint8 * 1024)()
        stats = (c.c_uint32 * 16)()
        self.set(device, 3, sample_code(self.time(device)))
        self.frame(device, bitmap, stats)
        return bytes(bitmap), list(stats)

    def pop(self, device):
        buf = c.create_string_buffer(16384)
        self.output(device, buf, len(buf))
        return buf.value.decode('ascii', errors='replace').strip()

    def tap(self, device, *keys):
        for key in keys:
            self.key(device, key)
            self.advance(28)

    def choose(self, device, index):
        for _ in range(16):
            if self.read(device)[1][5] == index:
                self.tap(device, OK)
                return
            self.tap(device, DOWN)
        raise ValueError('No matching item. Check IR and BLE settings.')

    def visit(self, device, section, index=None):
        self.tap(device, HOME, OK)
        self.choose(device, section)
        if index is not None:
            self.choose(device, index)

    def send(self, device, source, text):
        text = text.strip()
        if not text:
            return ''
        if not text.isascii() or len(text) > 319:
            return 'Use up to 319 ASCII characters.'
        command, _, value = text.partition(' ')
        if command in ('wifi', 'lampkey'):
            return '[SIM] No credentials. Use sim key for mock lamp.'
        if source == 0 and not self.read(device)[1][14]:
            # Desktop parity for the three functions implemented in the ESP32 mbedTLS HAL.
            if command == 'sha256':
                return hashlib.sha256(value.encode()).hexdigest()
            if command == 'b64':
                return base64.b64encode(value.encode()).decode()
            if command == 'unb64':
                try:
                    raw = base64.b64decode(value, validate=True)
                    return ''.join(chr(b) if 32 <= b <= 126 else f'\\x{b:02x}' for b in raw)
                except binascii.Error:
                    return 'Invalid base64.'
        self.input(device, source, text.encode('ascii'))
        return self.pop(device)


def make_label(parent, text, size=10, color=PAPER, bg=None, bold=False):
    family = 'Segoe UI Semibold' if bold else 'Segoe UI'
    return tk.Label(parent, text=text, background=bg or parent.cget('bg'), fg=color,
                    font=(family, -size), borderwidth=0, highlightthickness=0)


def make_button(parent, title, action, fill=RAISED, ink=PAPER, width=0):
    return tk.Button(parent, text=title, command=action, font=('Segoe UI Semibold', -13),
                     bg=fill, fg=ink, activebackground=AQUA, activeforeground=INK,
                     width=width, highlightthickness=0, bd=0, padx=8, pady=5,
                     cursor='hand2', relief='flat', takefocus=False)


class Player:
    def __init__(self, parent, ui, index, scale):
        self.ui = ui
        self.i = index
        self.scale = scale
        self.accent = ORANGE if index == 0 else AQUA
        self.previous = None
        self.bitmap = None
        self.photo = None
        self.frame = tk.Frame(parent, bg=SHADE, padx=14, pady=11)
        top = tk.Frame(self.frame, bg=SHADE)
        top.pack(fill='x', pady=(0, 8))
        title = 'A   /   W A S D' if index == 0 else 'B   /   ARROWS'
        make_label(top, title, 14, self.accent, bold=True).pack(side='left')
        self.info = make_label(top, '', 13, MUTED)
        self.info.pack(side='right')
        bezel = tk.Frame(self.frame, bg='#050e15', padx=9, pady=9)
        bezel.pack(padx=0, pady=(0, 4))
        self.panel = tk.Label(bezel, bg='#050e15', bd=0, highlightthickness=0)
        self.panel.pack()
        strip = tk.Frame(self.frame, bg=SHADE)
        strip.pack(fill='x')
        self.leds = tk.Canvas(strip, width=86, height=26, highlightthickness=0, bg=SHADE)
        self.leds.pack(side='left')
        self.state = make_label(strip, '', 12, MUTED)
        self.state.pack(side='right')
        control = tk.Frame(self.frame, bg=SHADE)
        control.pack(fill='x', pady=3)
        for col in range(3):
            control.columnconfigure(col, weight=1, uniform='p')
        for key, label, row, col in [(UP, 'UP', 0, 1), (BACK, 'BACK', 1, 0),
                                      (OK, 'OK', 1, 2), (DOWN, 'DOWN', 2, 1)]:
            make_button(control, label, lambda k=key: self.press(k),
                        self.accent if key == OK else RAISED,
                        INK if key == OK else PAPER).grid(row=row, column=col, sticky='ew', padx=2, pady=2)
        make_button(control, 'HOME', lambda: self.press(HOME), DARK, MUTED).grid(
            row=1, column=1, sticky='ew', padx=2, pady=2)
        bar = tk.Frame(self.frame, bg=SHADE)
        bar.pack(fill='x', pady=(6, 0))
        for title, callback in [('Restart', lambda: ui.lab.set(index, 2, 0)),
                                ('Self-test', lambda: ui.lab.set(index, 2, 1)),
                                ('Qwiic key', self.toggle_key), ('Battery', self.battery)]:
            make_button(bar, title, callback, DARK, MUTED).pack(side='left', padx=1, expand=True, fill='x')

    def press(self, key):
        self.ui.root.focus_set()
        self.ui.lab.key(self.i, key)
        self.refresh()

    def toggle_key(self):
        stats = self.ui.lab.read(self.i)[1]
        self.ui.lab.set(self.i, 1, 1 - stats[12])
        self.ui.log(f'Qwiic key {"removed" if stats[12] else "attached"}.', self.i)

    def battery(self):
        stats = self.ui.lab.read(self.i)[1]
        percent = stats[13] - 1
        next_level = 7 if percent > 10 else 2 if percent > 2 else 90
        self.ui.lab.set(self.i, 0, next_level)
        self.ui.lab.set(self.i, 4, int(next_level != 2))
        self.ui.log(f'Simulated battery {next_level}% (2% also disconnects simulated USB).', self.i)

    def refresh(self):
        frame, stats = self.ui.lab.read(self.i)
        if self.previous == (frame, stats):
            return
        self.previous = frame, stats
        brightness = stats[8]
        if self.bitmap != (frame, brightness):
            self.bitmap = frame, brightness
            self.photo = ImageTk.PhotoImage(screen_image(frame, self.scale, brightness))
            self.panel.configure(image=self.photo)
        self.info.configure(text=f'{PAGES[stats[3]]}   /   {RADIOS[stats[4]]}')
        field = f'{stats[6]} met    {stats[7].bit_count()}/10 flags'
        if stats[12]:
            field += '    KEY'
        if stats[9]:
            field = 'Asleep  /  tap a key to wake'
        self.state.configure(text=field)
        self.leds.delete('all')
        for idx, rgb in enumerate(stats[:3]):
            parts = [(rgb >> shift) & 255 for shift in (16, 8, 0)]
            color = '#' + ''.join(f'{min(255, 18 + int(237 * channel / max(12, max(parts)))):02x}'
                                  for channel in parts)
            x = 4 + idx * 27
            self.leds.create_oval(x, 5, x + 15, 20, fill=color, outline='#50505a')


class App:
    def __init__(self, root):
        self.root = root
        self.lab = Lab()
        self.last = time.monotonic()
        self.hotkeys = {}
        self.root.title('SentCTF   /   SIM ONLY   /   Hold UP, DOWN, OK: 1/2/3 or 7/8/9   /   USB: sim connect')
        self.root.configure(bg=INK)
        self.root.resizable(False, False)
        self.scale = 3 if root.winfo_screenwidth() >= 1170 and root.winfo_screenheight() >= 790 else 2
        wrap = tk.Frame(root, bg=INK, padx=15, pady=12)
        wrap.pack(fill='both', expand=True)
        header = tk.Frame(wrap, bg=INK)
        header.pack(fill='x', pady=(0, 8))
        self.logo = ImageTk.PhotoImage(Image.open(BRAND).resize((52, 43), Image.Resampling.LANCZOS))
        tk.Label(header, image=self.logo, bg=INK, bd=0).pack(side='left')
        make_label(header, '  SentCTF  /  Badge Lab', 23, PAPER, bold=True).pack(side='left')
        make_label(header, 'OFFLINE    •    PRACTICE FLAGS    •    NO USB OR RADIO ACCESS', 12, MUTED).pack(side='right')
        panels = tk.Frame(wrap, bg=INK)
        panels.pack(fill='x')
        self.players = [Player(panels, self, i, self.scale) for i in range(2)]
        self.players[0].frame.grid(row=0, column=0, sticky='nsew')
        self.players[1].frame.grid(row=0, column=2, sticky='nsew')
        hub = tk.Frame(panels, bg=INK, padx=13, pady=3)
        hub.grid(row=0, column=1, sticky='ns')
        make_label(hub, 'LINKS', 12, MUTED, bold=True).pack(anchor='w', pady=(0, 5))
        self.switches = []
        for label in ['IR line of sight', 'Radio delivery', 'Organiser beacon']:
            control = tk.IntVar(value=1)
            self.switches.append(control)
            tk.Checkbutton(hub, text=label, variable=control, command=self.update_links, bg=INK,
                           activebackground=INK, activeforeground=AQUA, fg=PAPER, selectcolor=SHADE,
                           cursor='hand2', bd=0, font=('Segoe UI', -13)).pack(anchor='w')
        make_label(hub, 'OPEN ON BOTH', 12, MUTED, bold=True).pack(anchor='w', pady=(12, 5))
        for title in ACTIONS:
            make_button(hub, title, lambda name=title: self.quick(name), SHADE, PAPER, 18).pack(fill='x', pady=1)
        make_label(hub, 'PLAYER B', 12, MUTED, bold=True).pack(anchor='w', pady=(10, 5))
        self.alias = ttk.Combobox(hub, values=['Pucaru / blue', 'Ember / yellow', 'Nori / red', 'Wisp / blue'],
                                  state='readonly', width=15)
        self.alias.current(0)
        self.alias.pack(fill='x')
        self.alias.bind('<<ComboboxSelected>>', self.other)
        self.console = tk.Frame(wrap, bg=SHADE, padx=12, pady=9)
        self.console.pack(fill='x', pady=(10, 0))
        self.output = tk.Text(self.console, height=4 if self.scale == 3 else 3, width=70,
                              fg=AQUA, bg=DARK, font=('Consolas', -13), bd=0, padx=8, pady=5,
                              highlightthickness=0, wrap='word', state='disabled')
        self.output.pack(fill='x', pady=(0, 6))
        tools = tk.Frame(self.console, bg=SHADE)
        tools.pack(fill='x')
        self.target = ttk.Combobox(tools, values=['Badge A', 'Badge B', 'Beacon'], state='readonly', width=9)
        self.target.current(0)
        self.target.pack(side='left', padx=(0, 6))
        self.source = ttk.Combobox(tools, values=['USB', 'J5 UART', 'BLE note', 'Trail Map'], state='readonly', width=10)
        self.source.current(0)
        self.source.pack(side='left', padx=(0, 7))
        self.entry = tk.Entry(tools, fg=PAPER, bg=DARK, font=('Consolas', -14), relief='flat',
                              insertbackground=PAPER, bd=5)
        self.entry.pack(side='left', fill='x', expand=True, padx=(0, 6))
        self.entry.bind('<Return>', self.submit)
        self.entry.bind('<Escape>', lambda event: root.focus_set())
        make_button(tools, 'Send', self.submit, AQUA, INK).pack(side='left')
        make_button(tools, 'Map', self.map_dialog, RAISED).pack(side='left', padx=5)
        make_button(tools, 'Bulletin', self.bulletin, RAISED).pack(side='left')
        make_label(wrap, 'A: W / S / A / D     B: ↑ / ↓ / ← / →     Home: Q or Enter     Esc: leave text input     Changes last until you close the lab.',
                   12, MUTED).pack(pady=(6, 0))
        self.log('Choose Swap cards and press OK on both matching screens. Or select a game. Try help in USB.')
        self.root.bind('<KeyPress>', self.keyboard)
        self.root.bind('<KeyRelease>', self.release)
        self.root.bind('<FocusOut>', lambda event: self.hotkeys.clear())
        self.loop()
        self.root.update_idletasks()
        width = self.root.winfo_reqwidth()
        height = self.root.winfo_reqheight()
        root.geometry(f'+{max(0, (root.winfo_screenwidth() - width) // 2)}+{max(0, (root.winfo_screenheight() - height) // 2 - 20)}')

    def other(self, event):
        self.lab.set(1, 5, [1, 3, 4, 5][self.alias.current()])
        self.root.focus_set()
        self.log('Switched B. Each guest keeps a separate profile in this session.')

    def update_links(self):
        self.lab.links(sum(control.get() << i for i, control in enumerate(self.switches)))
        self.root.focus_set()

    def log(self, message, who=None):
        if not message:
            return
        tag = ('A', 'B', 'Station')[who] if who is not None else 'Lab'
        self.output.configure(state='normal')
        self.output.insert('end', f'[{tag}] {message}\n')
        self.output.see('end')
        self.output.configure(state='disabled')

    def quick(self, name):
        self.root.focus_set()
        try:
            for i in range(2):
                self.lab.visit(i, *ACTIONS[name])
            if name == 'Swap cards':
                self.log('Wait for the same 4 digits. Both players approve with OK. Use public contact details only.')
            elif ACTIONS[name][0] == 2:
                self.log('Press OK on each player to start. Home leaves a game.')
            else:
                self.log(f'Both badges requested {name}. Check settings if a radio is disabled.')
        except ValueError as error:
            self.log(str(error))

    def keyboard(self, event):
        if isinstance(event.widget, (tk.Entry, ttk.Combobox)):
            return
        keys = {'1': (0, 6), '2': (0, 7), '3': (0, 8),
                '7': (1, 6), '8': (1, 7), '9': (1, 8), 'w': (0, UP), 'a': (0, BACK), 's': (0, DOWN), 'd': (0, OK), 'q': (0, HOME),
                'up': (1, UP), 'left': (1, BACK), 'down': (1, DOWN), 'right': (1, OK), 'return': (1, HOME)}
        key = event.keysym.lower()
        if key not in keys:
            return
        now = time.monotonic()
        if key in self.hotkeys and (keys[key][1] not in (UP, DOWN) or now - self.hotkeys[key] < .105):
            return 'break'
        self.hotkeys[key] = now
        self.lab.key(*keys[key])
        return 'break'

    def release(self, event):
        self.hotkeys.pop(event.keysym.lower(), None)

    def bulletin(self):
        if not self.switches[2].get():
            self.log('Enable the organiser beacon first.')
            return
        self.lab.tap(2, OK, DOWN)
        self.log('Sent a preset bulletin to badges listening in Meet people > Event beacon.')

    def map_dialog(self):
        device = self.target.current()
        if device not in (0, 1) or self.lab.read(device)[1][4] != 4:
            self.log('First open Challenges > Trail Map on the selected badge.')
            return
        dialog = tk.Toplevel(self.root)
        dialog.title('Trail Map   /   offline replica')
        dialog.configure(bg=SHADE, padx=24, pady=24)
        make_label(dialog, 'The ranger’s trail', 22, ORANGE, bold=True).pack(anchor='w')
        make_label(dialog, 'Start on the star. Go east, south, west, west, north.\nKeep only letters from steps 1, 3 and 5.', 15).pack(pady=12)
        tk.Label(dialog, text='P  *  M\nL  A  T\nW  O  S', font=('Consolas', -24), fg=INK, bg=ORANGE,
                 padx=32, pady=14).pack(fill='x', pady=10)
        def submit(answer):
            self.log(self.lab.send(device, 3, answer), device)
            dialog.destroy()
        for answer in ['mat', 'map', 'pal']:
            make_button(dialog, answer.upper(), lambda a=answer: submit(a), AQUA, INK, 8).pack(side='left', expand=True)

    def submit(self, event=None):
        who = self.target.current()
        text = self.entry.get()
        self.entry.delete(0, 'end')
        self.log(self.lab.send(who, self.source.current(), text), who)
        return 'break'

    def loop(self):
        now = time.monotonic()
        delta = min(250, max(0, round((now - self.last) * 1000)))
        self.last = now
        self.lab.advance(delta)
        for player in self.players:
            player.refresh()
            self.log(self.lab.pop(player.i), player.i)
        self.log(self.lab.pop(2), 2)
        self.root.after(24, self.loop)


if __name__ == '__main__':
    window = tk.Tk()
    if '--check' in sys.argv:
        window.withdraw()
    app = App(window)
    if '--check' in sys.argv:
        app.quick('Swap cards')
        app.lab.advance(2500)
        for i in range(2):
            app.lab.tap(i, OK)
        app.lab.advance(3500)
        for player in app.players:
            player.refresh()
            assert app.lab.read(player.i)[1][6] == 1
        window.update_idletasks()
        print('PASS: Tk GUI, both C++ players, virtual exchange.', window.winfo_reqwidth(), window.winfo_reqheight())
        window.destroy()
    else:
        window.mainloop()
