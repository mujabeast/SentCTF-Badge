"""Windows desktop lifecycle soak. Reports process memory, not ESP32 heap."""
from pathlib import Path
import sys
import ctypes as c
import gc
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'sim'))
from lab import Lab, UP, DOWN, BACK, OK, HOME


class Counters(c.Structure):
    _fields_ = [('size', c.c_uint32), ('faults', c.c_uint32)] + [
        (field, c.c_size_t) for field in ('peak_ws', 'ws', 'peak_paged', 'paged',
                                          'peak_nonpaged', 'nonpaged', 'pagefile',
                                          'peak_pagefile', 'private_bytes')
    ]


kernel = c.WinDLL('kernel32', use_last_error=True)
ps = c.WinDLL('psapi', use_last_error=True)
kernel.GetCurrentProcess.restype = c.c_void_p
process = c.c_void_p(kernel.GetCurrentProcess())


def sample():
    gc.collect()
    mem = Counters()
    mem.size = c.sizeof(mem)
    handles = c.c_uint32()
    assert kernel.GetProcessHandleCount(process, c.byref(handles))
    assert ps.GetProcessMemoryInfo(process, c.byref(mem), mem.size)
    return mem.private_bytes, handles.value


engine = Lab()
engine.advance(1800)
engine.send(0, 0, 'sim connect')
for cycle in range(121):
    for tool in range(13):
        engine.visit(0, 8 if tool < 7 else 9, tool if tool < 7 else tool - 7)
        engine.advance(150)
        assert engine.read(0)[1][3] == 35
        if tool in (1, 5):
            engine.tap(0, DOWN, OK)
        if tool in (7, 12):
            engine.tap(0, OK, DOWN)
        if tool == 6:
            engine.send(0, 0, 'sim nec')
            engine.tap(0, OK, 8)
        if tool == 2:
            engine.send(0, 0, 'sim burst')
        if tool in (2, 3):
            engine.tap(0, OK, OK)
        engine.pop(0)
        engine.tap(0, HOME)
        assert engine.read(0)[1][4] == 0
    engine.visit(0, 8, 7)
    engine.tap(0, OK)
    assert engine.read(0)[1][4] == 13
    engine.tap(0, HOME)
    assert engine.read(0)[1][4] == 0
    if cycle % 20 == 0:
        print(cycle, *sample(), flush=True)
