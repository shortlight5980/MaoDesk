"""Exercise physical pointer routing against an isolated pet above our own test window."""
import ctypes
import json
import subprocess
import time
from ctypes import wintypes
from pathlib import Path

import numpy as np
from PIL import ImageGrab
import win32api
import win32con as C
import win32gui
import win32process

from desktop_acceptance import Body, EXE, HERE, Input, KeyInput, MouseInput, TAG, U


def pump(seconds):
    until = time.perf_counter() + seconds
    while time.perf_counter() < until:
        win32gui.PumpWaitingMessages()
        time.sleep(.003)


def wait_for(predicate, label):
    end = time.perf_counter() + 3
    while time.perf_counter() < end:
        result = predicate()
        if result:
            return result
        pump(.012)
    raise AssertionError(label)


def packet(flags, x=0, y=0):
    event = Input(0, Body(mouse=MouseInput(x, y, 0, flags, 0, TAG)))
    assert U.SendInput(1, ctypes.byref(event), ctypes.sizeof(event)) == 1


def move(point):
    x, y = point
    vx, vy, vw, vh = (win32api.GetSystemMetrics(i) for i in (76, 77, 78, 79))
    packet(C.MOUSEEVENTF_MOVE | C.MOUSEEVENTF_ABSOLUTE | 0x4000,
           int(((x-vx)+.5)*65536/vw), int(((y-vy)+.5)*65536/vh))


def click(point, allowed, right=False):
    move(point)
    pump(.045)
    target = win32gui.WindowFromPoint(win32gui.GetCursorPos())
    assert target in allowed, f"Point outside test surfaces: {point}, class={win32gui.GetClassName(target)}"
    packet(C.MOUSEEVENTF_RIGHTDOWN if right else C.MOUSEEVENTF_LEFTDOWN)
    try:
        pump(.040)
    finally:
        packet(C.MOUSEEVENTF_RIGHTUP if right else C.MOUSEEVENTF_LEFTUP)
    pump(.075)


def run():
    folder = HERE / "qa-pointer"
    folder.mkdir(exist_ok=True)
    prefs = folder / "settings.json"
    prefs.write_text(json.dumps(dict(located=True, x=.37, y=.40, scale=1)), encoding="utf-8")
    previous = win32gui.GetForegroundWindow()
    cursor = win32gui.GetCursorPos()
    events = []

    def wndproc(h, msg, w, l):
        if msg in (C.WM_LBUTTONDOWN, C.WM_LBUTTONUP, C.WM_RBUTTONDOWN, C.WM_RBUTTONUP, C.WM_CONTEXTMENU):
            events.append(msg)
        return win32gui.DefWindowProc(h, msg, w, l)

    cls = win32gui.WNDCLASS()
    cls.lpszClassName, cls.lpfnWndProc = "MaoDeskOwnedInputTest", wndproc
    cls.hInstance = win32api.GetModuleHandle(None)
    cls.hbrBackground = win32gui.CreateSolidBrush(win32api.RGB(74, 91, 104))
    atom = win32gui.RegisterClass(cls)
    area = win32api.GetMonitorInfo(win32api.MonitorFromPoint((0, 0)))["Work"]
    x, y, w, h = area[0], area[1], area[2]-area[0], area[3]-area[1]
    pad = win32gui.CreateWindowEx(C.WS_EX_TOOLWINDOW | C.WS_EX_TOPMOST, atom, "小猫鼠标验收",
                                  C.WS_POPUP, x+int(.1*w), y+int(.1*h), int(.75*w), int(.80*h),
                                  0, 0, cls.hInstance, None)
    app = overlay = None
    report = {}
    try:
        win32gui.ShowWindow(pad, C.SW_SHOWNORMAL)
        try:
            win32gui.SetForegroundWindow(pad)
        except win32gui.error:
            pass
        if win32gui.GetForegroundWindow() != pad:
            click(win32gui.ClientToScreen(pad, (24, 24)), {pad})
        assert win32gui.GetForegroundWindow() == pad
        app = subprocess.Popen([str(EXE), "--raw-audit", str(folder)])

        def owned_overlay():
            hwnd = win32gui.FindWindow("MaoDesk.RawAudit.1", None)
            if hwnd and win32gui.IsWindowVisible(hwnd) and win32process.GetWindowThreadProcessId(hwnd)[1] == app.pid:
                return hwnd

        overlay = wait_for(owned_overlay, "Isolated pet did not appear")

        def popup_windows():
            matches = []

            def inspect(hwnd, _):
                if (win32gui.IsWindowVisible(hwnd) and win32gui.GetClassName(hwnd) == "#32768"
                        and win32process.GetWindowThreadProcessId(hwnd)[1] == app.pid):
                    matches.append(hwnd)
                return True

            win32gui.EnumWindows(inspect, None)
            return matches

        def point(px, py):
            left, top, right, _ = win32gui.GetWindowRect(overlay)
            scale = (right-left)/384
            return left+round(px*scale), top+round(py*scale)

        def mini_key_lights():
            rig = json.loads((Path(__file__).resolve().parents[1]/"rig_anchors.json").read_text(encoding="utf-8"))
            result = {}
            for key in (k for k in rig["keys"] if k["name"] in ("F", "Esc", "Enter")):
                assert win32gui.GetForegroundWindow() == pad, "Test pad lost focus"
                modifiers = (C.VK_CONTROL, C.VK_MENU, C.VK_SHIFT, C.VK_LWIN, C.VK_RWIN)
                assert not any(win32api.GetAsyncKeyState(v) & 0x8000 for v in modifiers)
                xs, ys = zip(*key["face"])
                bounds = (*point(min(xs)*384, min(ys)*320), *point(max(xs)*384, max(ys)*320))
                down = Input(1, Body(key=KeyInput(0, key["scan"], 8, 0, TAG)))
                up = Input(1, Body(key=KeyInput(0, key["scan"], 8 | C.KEYEVENTF_KEYUP, 0, TAG)))
                assert U.SendInput(1, ctypes.byref(down), ctypes.sizeof(Input)) == 1
                try:
                    pump(.16)
                    rgb = np.asarray(ImageGrab.grab(bounds, include_layered_windows=True, all_screens=True), dtype=np.int16)
                    red, green, blue = (rgb[:, :, i] for i in range(3))
                    result[key["name"]] = int(np.count_nonzero((green>115) & (green>red+24) & (green>blue+56)))
                finally:
                    U.SendInput(1, ctypes.byref(up), ctypes.sizeof(Input))
                assert result[key["name"]] >= 3, (key["name"], result)
            return result

        def shell_center(sequence):
            bounds = (*point(2, 212), *point(92, 304))
            pic = ImageGrab.grab(bounds, include_layered_windows=True, all_screens=True)
            pic.save(folder/f"mouse-{sequence}.png")
            a = np.array(pic)
            rows, cols = np.where(np.all(a[:, :, :3] == (245, 241, 230), axis=2))
            assert len(cols) > 80, "Rendered mouse shell missing"
            scale = (win32gui.GetWindowRect(overlay)[2]-win32gui.GetWindowRect(overlay)[0])/384
            return cols.mean()/scale, rows.mean()/scale

        def sweep(start, end):
            for t in np.linspace(0, 1, 20):
                p = point(*(a+(b-a)*t for a, b in zip(start, end)))
                assert win32gui.WindowFromPoint(p) in (pad, overlay)
                move(p)
                pump(.009)
            return shell_center(f"{end[0]}-{end[1]}")

        sweep((12, 16), (344, 16))
        leftward = sweep((344, 16), (12, 16))
        rightward = sweep((12, 16), (344, 16))
        downward = sweep((344, 16), (344, 235))
        upward = sweep((344, 235), (344, 16))
        report["mouse_horizontal_travel_dip"] = round(rightward[0]-leftward[0], 2)
        report["mouse_vertical_travel_dip"] = round(downward[1]-upward[1], 2)
        print("Pointer sweep:", report, flush=True)

        for label, xy in (("empty", (16, 36)), ("keyboard", (310, 280)), ("cat", (193, 117))):
            events.clear()
            click(point(*xy), {pad, overlay})
            report[f"{label}_left_down_up"] = [events.count(C.WM_LBUTTONDOWN), events.count(C.WM_LBUTTONUP)]
        for label, xy in (("empty", (16, 36)), ("keyboard", (310, 280))):
            events.clear()
            click(point(*xy), {pad, overlay}, right=True)
            report[f"{label}_right_through"] = events.count(C.WM_CONTEXTMENU) == 1 and not popup_windows()
        print("Button routing:", report, flush=True)

        def choose(label, xy=(186, 190), disabled=None):
            events.clear()
            click(point(*xy), {pad, overlay}, right=True)
            menus = wait_for(popup_windows, f"No cat menu for {label} at {xy}, pad events {events}")
            assert len(menus) == 1 and C.WM_CONTEXTMENU not in events and C.WM_RBUTTONUP not in events
            window = menus[0]
            menu = win32gui.SendMessage(window, 0x01e1, 0, 0)  # MN_GETHMENU
            labels = []
            for i in range(win32gui.GetMenuItemCount(menu)):
                text = ctypes.create_unicode_buffer(64)
                U.GetMenuStringW(wintypes.HMENU(menu), i, text, len(text), C.MF_BYPOSITION)
                labels.append(text.value)
            assert labels == ["放大", "缩小", "", "退出"], labels
            if disabled:
                assert win32gui.GetMenuState(menu, labels.index(disabled), C.MF_BYPOSITION) & C.MF_GRAYED
            bounds = wintypes.RECT()
            assert U.GetMenuItemRect(None, wintypes.HMENU(menu), labels.index(label), ctypes.byref(bounds))
            click(((bounds.left+bounds.right)//2, (bounds.top+bounds.bottom)//2), {window})
            wait_for(lambda: not popup_windows(), "Menu did not close")
            return labels

        def width():
            rect = win32gui.GetWindowRect(overlay)
            return rect[2]-rect[0]

        original = width()
        move(point(44, 118))
        pump(.26)
        eye_area = (*point(58, 11), *point(260, 134))
        face = np.array(ImageGrab.grab(eye_area, include_layered_windows=True, all_screens=True))
        eye_y, eye_x = np.where((face[:, :, 0] > 150) & (face[:, :, 1] > 214) & (face[:, :, 2] < 143))
        assert len(eye_x) > 30, "Moving B eyes missing"
        pet_scale = original / 384
        face_point = (58+eye_x.mean()/pet_scale, 11+eye_y.mean()/pet_scale+8)
        report["cat_menu"] = choose("放大", face_point)
        large = wait_for(lambda: width() if width() > original else 0, "Zoom in failed")
        assert json.loads(prefs.read_text(encoding="utf-8"))["scale"] == 1.15
        choose("缩小", (208, 188))
        wait_for(lambda: width() == original, "Zoom out failed")
        report["widths_px"] = [original, large, width()]
        assert win32gui.GetForegroundWindow() == pad, "Resize left focus on pet"
        for _ in range(4):
            choose("缩小")
        small = width()
        assert json.loads(prefs.read_text(encoding="utf-8"))["scale"] == .50
        choose("退出", disabled="缩小")
        assert app.wait(timeout=3) == 0
        app = subprocess.Popen([str(EXE), "--raw-audit", str(folder)])
        overlay = wait_for(owned_overlay, "Mini pet did not reopen")
        assert width() == small
        report["mini_persists_after_restart"] = True
        report["mini_lit_pixels_while_held"] = mini_key_lights()
        choose("放大", disabled="缩小")
        for _ in range(7):
            choose("放大")
        big = width()
        assert abs(small-original*.50)<=1 and abs(big-original*1.65)<=1
        report["zoom_limits_px"] = [small, big]
        choose("退出", disabled="放大")
        assert app.wait(timeout=3) == 0
        app = subprocess.Popen([str(EXE), "--raw-audit", str(folder)])
        overlay = wait_for(owned_overlay, "Isolated pet did not reopen")
        assert width() == big
        report["zoom_persists_after_restart"] = True
        choose("退出", (210, 185))
        assert app.wait(timeout=3) == 0
        report["menu_exit"] = True
        print(json.dumps(report, ensure_ascii=True), flush=True)
        assert report["mouse_horizontal_travel_dip"] > 12 and report["mouse_vertical_travel_dip"] > 8, report
        assert all(report[f"{label}_left_down_up"] == [1, 1] for label in ("empty", "keyboard", "cat")), report
        assert report["empty_right_through"] and report["keyboard_right_through"], report
        (folder/"pointer-e2e.json").write_text(json.dumps(report, ensure_ascii=False, indent=2), encoding="utf-8")
    finally:
        if app and app.poll() is None:
            if overlay and win32gui.IsWindow(overlay):
                win32gui.PostMessage(overlay, C.WM_CANCELMODE, 0, 0)
                win32gui.PostMessage(overlay, C.WM_CLOSE, 0, 0)
            try:
                app.wait(timeout=3)
            except subprocess.TimeoutExpired:
                app.terminate()
                app.wait(timeout=3)
        win32gui.DestroyWindow(pad)
        win32gui.UnregisterClass(cls.lpszClassName, cls.hInstance)
        win32api.SetCursorPos(cursor)
        if previous and win32gui.IsWindow(previous):
            try:
                win32gui.SetForegroundWindow(previous)
            except win32gui.error:
                pass


if __name__ == "__main__":
    run()
