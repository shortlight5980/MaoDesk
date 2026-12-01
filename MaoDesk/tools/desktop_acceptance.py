"""Measure only the test overlay's marker and send the specification's F/J pair to our own test pad."""
import csv
import ctypes
import json
import math
from pathlib import Path
import subprocess
import sys
import time
from ctypes import wintypes

import win32api
import win32con as C
import win32gui

HERE = Path(__file__).resolve().parents[1] / "build"
EXE = HERE / "Release/MaoDesk.exe"
U = ctypes.windll.user32
U.SetProcessDpiAwarenessContext(ctypes.c_void_p(-4))
TAG = 0x4D414F31
KEYS = ((ord("F"), 0x21), (ord("J"), 0x24))


class MouseInput(ctypes.Structure):
    _fields_ = [("x", wintypes.LONG), ("y", wintypes.LONG), ("data", wintypes.DWORD),
                ("flags", wintypes.DWORD), ("time", wintypes.DWORD), ("extra", ctypes.c_size_t)]


class KeyInput(ctypes.Structure):
    _fields_ = [("key", wintypes.WORD), ("scan", wintypes.WORD), ("flags", wintypes.DWORD),
                ("time", wintypes.DWORD), ("extra", ctypes.c_size_t)]


class Body(ctypes.Union):
    _fields_ = [("key", KeyInput), ("mouse", MouseInput)]


class Input(ctypes.Structure):
    _fields_ = [("kind", wintypes.DWORD), ("body", Body)]


def match_hz(hz):
    current = win32api.EnumDisplaySettings(None, C.ENUM_CURRENT_SETTINGS)
    index = 0
    while True:
        try:
            mode = win32api.EnumDisplaySettings(None, index)
        except win32api.error:
            raise RuntimeError(f"No matching {hz} Hz display mode")
        index += 1
        fields = ("PelsWidth", "PelsHeight", "BitsPerPel", "DisplayOrientation", "DisplayFlags")
        if mode.DisplayFrequency == hz and all(getattr(current, f) == getattr(mode, f) for f in fields):
            return mode


def switch_to(mode):
    if win32api.ChangeDisplaySettings(mode, C.CDS_TEST) != 0:
        raise RuntimeError("Display mode check failed")
    if win32api.ChangeDisplaySettings(mode, 0) != 0:
        raise RuntimeError("Display mode switch failed")


def percentile(values, p):
    return round(sorted(values)[math.ceil(len(values) * p) - 1], 3) if values else None


def measure(folder, total):
    previous = win32gui.GetForegroundWindow()

    def proc(window, message, wp, lp):
        return win32gui.DefWindowProc(window, message, wp, lp)

    cls = win32gui.WNDCLASS()
    cls.lpszClassName = "MaoDeskOwnedInputTest"
    cls.lpfnWndProc = proc
    cls.hInstance = win32api.GetModuleHandle(None)
    atom = win32gui.RegisterClass(cls)
    pad = win32gui.CreateWindowEx(C.WS_EX_TOOLWINDOW | C.WS_EX_TOPMOST, atom, "桌宠键鼠验收",
                                  C.WS_OVERLAPPED | C.WS_CAPTION, 40, 40, 188, 55,
                                  0, 0, cls.hInstance, None)
    edit = win32gui.CreateWindowEx(0, "EDIT", "", C.WS_CHILD | C.WS_VISIBLE | C.ES_AUTOHSCROLL,
                                   25, 0, 145, 22, pad, 101, cls.hInstance, None)
    ctypes.windll.imm32.ImmAssociateContext(wintypes.HWND(edit), None)
    app = subprocess.Popen([str(EXE), "--raw-audit", str(folder)])
    h = None
    initial = time.perf_counter()
    stamps = []
    try:
        while time.perf_counter() - initial < 4:
            h = win32gui.FindWindow("MaoDesk.RawAudit.1", None)
            if h and win32gui.IsWindowVisible(h):
                break
            time.sleep(.025)
        if not h or not win32gui.IsWindowVisible(h):
            raise RuntimeError("Audit overlay did not open")
        win32gui.ShowWindow(pad, C.SW_SHOWNORMAL)
        try:
            win32gui.SetForegroundWindow(pad)
        except win32gui.error:
            pass
        win32gui.PumpWaitingMessages()
        if win32gui.GetForegroundWindow() != pad:
            original_pointer = win32gui.GetCursorPos()
            target = win32gui.ClientToScreen(pad, (16, 7))
            if win32gui.WindowFromPoint(target) == pad:
                win32api.SetCursorPos(target)
                clicks = (Input * 2)(Input(0, Body(mouse=MouseInput(0, 0, 0, 2, 0, TAG))),
                                     Input(0, Body(mouse=MouseInput(0, 0, 0, 4, 0, TAG))))
                if win32gui.WindowFromPoint(win32gui.GetCursorPos()) == pad:
                    U.SendInput(2, clicks, ctypes.sizeof(Input))
                until = time.perf_counter()+.3
                while time.perf_counter()<until and win32gui.GetForegroundWindow()!=pad:
                    win32gui.PumpWaitingMessages()
                    time.sleep(.005)
                win32api.SetCursorPos(original_pointer)
        if win32gui.GetForegroundWindow() != pad:
            raise RuntimeError("The test keys require focus on the dedicated test pad")
        win32gui.SetFocus(edit)
        if win32gui.GetFocus() != edit:
            raise RuntimeError("The native test editor did not get focus")
        time.sleep(.12)
        left, top, right, bottom = win32gui.GetWindowRect(h)
        scale = (right - left) / 384
        x, y = left + round(6 * scale), top + round(6 * scale)
        display = win32gui.GetDC(0)
        mem = win32gui.CreateCompatibleDC(display)
        bmp = win32gui.CreateCompatibleBitmap(display, 1, 1)
        old = win32gui.SelectObject(mem, bmp)
        try:
            for i in range(total):
                win32gui.PumpWaitingMessages()
                if win32gui.GetForegroundWindow() != pad:
                    raise RuntimeError("Test pad lost focus")
                if any(win32api.GetAsyncKeyState(v) & 0x8000 for v in (C.VK_CONTROL, C.VK_MENU, C.VK_SHIFT, C.VK_LWIN, C.VK_RWIN)):
                    raise RuntimeError("A modifier was held during the test")
                key, scan = KEYS[i % 2]
                down = Input(1, Body(key=KeyInput(0, scan, 8, 0, TAG)))
                up = Input(1, Body(key=KeyInput(0, scan, 8 | C.KEYEVENTF_KEYUP, 0, TAG)))
                t = time.perf_counter()
                if U.SendInput(1, ctypes.byref(down), ctypes.sizeof(Input)) != 1:
                    raise RuntimeError("Test pad input failure")
                green = i % 2 == 0
                try:
                    while time.perf_counter() - t < .28:
                        win32gui.PumpWaitingMessages()
                        win32gui.BitBlt(mem, 0, 0, 1, 1, display, x, y, C.SRCCOPY | 0x40000000)
                        color = win32gui.GetPixel(mem, 0, 0)
                        red, g = color & 255, (color >> 8) & 255
                        if (g > 180 and red < 110) if green else (red > 150 and g < 130):
                            stamps.append((time.perf_counter()-t)*1000)
                            break
                    else:
                        raise RuntimeError(f"Marker timeout at {i+1}, foreground {len(win32gui.GetWindowText(edit))}, rgb {color:06x}")
                    if i == total-1 and total>=100:
                        until = time.perf_counter()+2.4
                        while time.perf_counter()<until:
                            win32gui.PumpWaitingMessages()
                            if win32gui.GetForegroundWindow()!=pad:
                                raise RuntimeError("Test pad lost focus during held-key cadence sample")
                            time.sleep(.012)
                finally:
                    U.SendInput(1, ctypes.byref(up), ctypes.sizeof(Input))
                time.sleep(.032 + ((i * 7) % 17) * .001)
            win32gui.PumpWaitingMessages()
            text = win32gui.GetWindowText(edit).lower()
        finally:
            win32gui.SelectObject(mem, old)
            win32gui.DeleteObject(bmp)
            win32gui.DeleteDC(mem)
            win32gui.ReleaseDC(0, display)
    finally:
        if h:
            win32gui.PostMessage(h, C.WM_CLOSE, 0, 0)
        try:
            app.wait(timeout=4)
        except subprocess.TimeoutExpired:
            app.terminate()
            app.wait(timeout=4)
        focused = win32gui.GetForegroundWindow() == pad
        win32gui.DestroyWindow(pad)
        if focused and previous and win32gui.IsWindow(previous):
            try:
                win32gui.SetForegroundWindow(previous)
            except win32gui.error:
                pass
    with (folder / "raw-input-samples.csv").open(encoding="utf-8", newline="") as src:
        samples = [float(row[1]) for row in csv.reader(src) if row[0].isdigit()]
    expected = "".join("fj"[i%2] for i in range(total))
    if len(samples) != total or text != expected:
        raise RuntimeError(f"Expected {total} each; foreground text length {len(text)}, raw {len(samples)}")
    report = dict(display_hz=win32api.EnumDisplaySettings(None, C.ENUM_CURRENT_SETTINGS).DisplayFrequency,
                  foreground_text_verified=len(text), raw_key_down=len(samples), pixels_seen=len(stamps),
                  raw_to_submit_p50_ms=percentile(samples, .50), raw_to_submit_p95_ms=percentile(samples, .95),
                  inject_to_desktop_pixel_p50_ms=percentile(stamps, .50),
                  inject_to_desktop_pixel_p95_ms=percentile(stamps, .95))
    with (folder / "active-frame-intervals.csv").open(encoding="utf-8", newline="") as src:
        cadence = [float(row["active_frame_interval_ms"]) for row in csv.DictReader(src)]
    if cadence:
        report.update(active_frame_intervals=len(cadence), active_frame_p50_ms=percentile(cadence,.5),
                      active_frame_p95_ms=percentile(cadence,.95),
                      active_mean_fps=round(1000*len(cadence)/sum(cadence),2))
    (folder / "raw-e2e.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
    with (folder / "desktop-pixel-samples.csv").open("w", encoding="utf-8", newline="") as dst:
        writer = csv.writer(dst)
        writer.writerow(["sample", "inject_to_composited_pixel_ms"])
        writer.writerows((i+1, round(v, 3)) for i, v in enumerate(stamps))
    print(json.dumps(report))


def run():
    mode = sys.argv[1] if len(sys.argv) > 1 else "smoke"
    folder = HERE / ("qa-panel60" if mode == "full" else "qa-pad-smoke")
    folder.mkdir(exist_ok=True)
    current = win32api.EnumDisplaySettings(None, C.ENUM_CURRENT_SETTINGS)
    try:
        if mode == "full" and current.DisplayFrequency != 60:
            switch_to(match_hz(60))
            time.sleep(.65)
        measure(folder, 100 if mode == "full" else 3)
        if mode == "full":
            subprocess.run([str(EXE), "--check", str(folder)], timeout=22, check=True)
    finally:
        reset = win32api.EnumDisplaySettings(None, C.ENUM_CURRENT_SETTINGS)
        if mode == "full" and reset.DisplayFrequency == 60 and current.DisplayFrequency != 60:
            switch_to(current)
        print("Final display frequency:", win32api.EnumDisplaySettings(None, C.ENUM_CURRENT_SETTINGS).DisplayFrequency)


if __name__ == "__main__":
    run()
