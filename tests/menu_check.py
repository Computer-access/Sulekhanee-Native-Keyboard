#!/usr/bin/env python3
"""Starts Sulekhanee Editor with a small text and opens the menu of the Applications key, Shift+F10 and the right
click with real keys and clicks: each must open once, with its commands, in the text. Windows only.

    python tests/menu_check.py build/SulekhaneeEditor.exe

The keys go to the window in front, so it runs in the GitHub build; elsewhere only with MENU_TESTS=1."""
import ctypes
import os
import subprocess
import sys
import tempfile
import time
from ctypes import wintypes

if not (os.environ.get("GITHUB_ACTIONS") or os.environ.get("MENU_TESTS")):
    sys.exit("Left out: this test presses real keys. Set MENU_TESTS=1 to run it, and touch nothing meanwhile.")

user32 = ctypes.WinDLL("user32", use_last_error=True)
HWND, UINT, WPARAM, LPARAM = wintypes.HWND, wintypes.UINT, wintypes.WPARAM, wintypes.LPARAM
user32.FindWindowW.restype = user32.FindWindowExW.restype = HWND
user32.FindWindowExW.argtypes = [HWND, HWND, wintypes.LPCWSTR, wintypes.LPCWSTR]
user32.SendMessageTimeoutW.argtypes = [HWND, UINT, WPARAM, LPARAM, UINT, UINT, ctypes.POINTER(ctypes.c_size_t)]
user32.GetMenuItemCount.argtypes = [wintypes.HMENU]
user32.GetMenuStringW.argtypes = [wintypes.HMENU, UINT, wintypes.LPWSTR, ctypes.c_int, UINT]
user32.GetMenuState.argtypes = [wintypes.HMENU, UINT, UINT]
user32.GetSubMenu.argtypes = [wintypes.HMENU, ctypes.c_int]
user32.GetSubMenu.restype = wintypes.HMENU
user32.PostMessageW.argtypes = [HWND, UINT, WPARAM, LPARAM]
VK_APPS, VK_SHIFT, VK_CONTROL, VK_F10, VK_ESCAPE = 0x5D, 0x10, 0x11, 0x79, 0x1B
wrong = []


def check(condition, name):
    print(("ok   " if condition else "FAIL ") + name, flush=True)
    if not condition:
        wrong.append(name)


def press(*codes):
    for code in codes:
        user32.keybd_event(code, 0, 0, 0)
    for code in reversed(codes):
        user32.keybd_event(code, 0, 2, 0)
    time.sleep(0.25)


def menu_window():
    window = user32.FindWindowExW(None, None, "#32768", None)
    return window if window and user32.IsWindowVisible(HWND(window)) else None


def lines(handle):
    result = {}
    for i in range(user32.GetMenuItemCount(handle)):
        text = ctypes.create_unicode_buffer(300)
        user32.GetMenuStringW(handle, i, text, 300, 0x400)
        if text.value:
            result[text.value.split("\t")[0].replace("&", "")] = not user32.GetMenuState(handle, i, 0x400) & 3
    return result


def open_menu(how, at=None):
    if how == "click":
        user32.SetCursorPos(*at)
        user32.mouse_event(8, 0, 0, 0, 0)
        user32.mouse_event(16, 0, 0, 0, 0)
    else:
        press(*((VK_SHIFT, VK_F10) if how == "shift+f10" else (VK_APPS,)))
    end = time.time() + 3
    while time.time() < end and not menu_window():
        time.sleep(0.05)
    window = menu_window()
    if not window:
        return None, None
    handle, rect = ctypes.c_size_t(), wintypes.RECT()
    user32.SendMessageTimeoutW(window, 0x01E1, 0, 0, 2, 2000, ctypes.byref(handle))        # MN_GETHMENU
    user32.GetWindowRect(HWND(window), ctypes.byref(rect))
    return lines(handle.value), rect


def three(name, control, wanted, off=()):
    rect = wintypes.RECT()
    user32.GetWindowRect(HWND(control), ctypes.byref(rect))
    for how in ("apps", "shift+f10", "click"):
        menu, place = open_menu(how, (rect.left + 40, rect.top + 12))
        check(menu is not None and all(menu.get(w) for w in wanted) and all(menu.get(o) is False for o in off),
              f"{name}, {how}: {menu}")
        if menu is not None:
            check(rect.left - 4 <= place.left <= rect.right and rect.top - 4 <= place.top <= rect.bottom,
                  f"{name}, {how}: the menu is at the control")
            press(VK_ESCAPE)
            check(menu_window() is None, f"{name}, {how}: one Escape closes it")


def main(program):
    folder = tempfile.mkdtemp(prefix="sulekhanee-menu-")
    path = os.path.join(folder, "text.txt")
    with open(path, "w", encoding="utf-8") as out:
        out.write("ಕನ್ನಡ text to test the menu\n" * 3)
    env = dict(os.environ, APPDATA=folder)
    process = subprocess.Popen([os.path.abspath(program), path], env=env, cwd=folder)
    try:
        frame = None
        for _try in range(100):
            time.sleep(0.1)
            frame = user32.FindWindowW("SulekhaneeEditorWindow", None)
            if frame and user32.IsWindowVisible(HWND(frame)):
                break
        check(bool(frame), "the editor starts")
        time.sleep(1.5)
        user32.SetForegroundWindow(HWND(frame))
        text = user32.FindWindowExW(frame, None, "RICHEDIT50W", None)
        always = ["Select all", "Find...", "Select language", "Switch between English and the last language",
                  "Convert old-font (ANSI) text to Unicode", "Word count", "Say where I am"]
        three("nothing selected", text, always, ["Cut", "Copy", "Delete"])
        press(VK_CONTROL, ord("A"))
        three("all selected", text, always + ["Cut", "Copy", "Delete"])
        # a command chosen in the menu is done: Delete, and then there is nothing more to select
        open_menu("apps")
        press(ord("L"))
        time.sleep(0.5)
        size = ctypes.c_size_t()
        user32.SendMessageTimeoutW(text, 0x000E, 0, 0, 2, 2000, ctypes.byref(size))        # WM_GETTEXTLENGTH
        check(size.value == 0, f"Delete in the menu deletes the selected text: {size.value} letters left")
    finally:
        process.kill()
    print("ALL OK" if not wrong else f"{len(wrong)} PROBLEM(S)")
    return 1 if wrong else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1]))
