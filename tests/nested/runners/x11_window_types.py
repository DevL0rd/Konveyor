#!/usr/bin/env python3
import sys
from pathlib import Path

from Xlib import X, display

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "harness"))

from checks import Checks
from kwinsession import kwin_titles, managed_titles, wait_for

TILED = {
    "NORMAL": "_NET_WM_WINDOW_TYPE_NORMAL",
    "DIALOG": "_NET_WM_WINDOW_TYPE_DIALOG",
    "DROPDOWN": "_NET_WM_WINDOW_TYPE_DROPDOWN_MENU",
    "POPUP": "_NET_WM_WINDOW_TYPE_POPUP_MENU",
    "TOOLTIP": "_NET_WM_WINDOW_TYPE_TOOLTIP",
    "COMBO": "_NET_WM_WINDOW_TYPE_COMBO",
}

LEFT_ALONE = {
    "DOCK": "_NET_WM_WINDOW_TYPE_DOCK",
    "TOOLBAR": "_NET_WM_WINDOW_TYPE_TOOLBAR",
    "MENU": "_NET_WM_WINDOW_TYPE_MENU",
    "UTILITY": "_NET_WM_WINDOW_TYPE_UTILITY",
    "SPLASH": "_NET_WM_WINDOW_TYPE_SPLASH",
    "NOTIFICATION": "_NET_WM_WINDOW_TYPE_NOTIFICATION",
    "OSD": "_KDE_NET_WM_WINDOW_TYPE_ON_SCREEN_DISPLAY",
    "CRITICAL": "_KDE_NET_WM_WINDOW_TYPE_CRITICAL_NOTIFICATION",
    "APPLET": "_KDE_NET_WM_WINDOW_TYPE_APPLET_POPUP",
}


def open_window(conn, title, type_atom=None, skip_taskbar=False):
    screen = conn.screen()
    window = screen.root.create_window(0, 0, 400, 300, 0, screen.root_depth, X.InputOutput, X.CopyFromParent,
                                       background_pixel=screen.white_pixel, event_mask=X.StructureNotifyMask | X.ExposureMask)
    window.set_wm_name(title)
    window.set_wm_class(title.lower(), title)
    if type_atom:
        window.change_property(conn.intern_atom("_NET_WM_WINDOW_TYPE"), conn.intern_atom("ATOM"), 32, [conn.intern_atom(type_atom)])
    if skip_taskbar:
        window.change_property(conn.intern_atom("_NET_WM_STATE"), conn.intern_atom("ATOM"), 32, [conn.intern_atom("_NET_WM_STATE_SKIP_TASKBAR")])
    window.map()
    conn.sync()
    return window


def x11_window_types(checks):
    conn = display.Display()
    windows = []
    for name, atom in TILED.items():
        windows.append(open_window(conn, f"Tiled{name}", atom))
        checks.expect(wait_for(lambda: f"Tiled{name}" in managed_titles(), 30), f"an X11 {name.lower()} window is tiled")
    for name, atom in LEFT_ALONE.items():
        title = f"Alone{name}"
        windows.append(open_window(conn, title, atom))
        checks.expect(wait_for(lambda: title in kwin_titles(), 30), f"KWin has the X11 {name.lower()} window")
    windows.append(open_window(conn, "AloneSkipTaskbar", skip_taskbar=True))
    checks.expect(wait_for(lambda: "AloneSkipTaskbar" in kwin_titles(), 30), "KWin has the X11 window that skips the taskbar")
    managed = managed_titles()
    checks.equal([title for title in managed if title.startswith("Alone")], [], "no window of a special type or one that skips the taskbar is tiled")
    for window in windows:
        window.destroy()
    conn.sync()
    checks.expect(wait_for(lambda: not any(title.startswith(("Tiled", "Alone")) for title in managed_titles()), 30), "the windows are gone again")
    conn.close()


if __name__ == "__main__":
    Checks().run(x11_window_types)
