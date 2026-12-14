#!/usr/bin/env python3
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import overview_kit as kit
import seams
from checks import Checks
from fakepointer import Held, click, keys, wheel
from keycodes import KEY_CODES
from kwinsession import active_title, column_titles, frame, konveyor_action, wait_for

LEFT_BUTTON = 0x110


def at(point):
    return round(point[0]), round(point[1])


def setup(checks):
    kit.open_on_workspace("D", 2, client="text-client.qml")
    konveyor_action("set-column-width", "30%")
    konveyor_action("focus-workspace", "1")
    kit.quiet()
    checks.expect(kit.workspace_of("A") != kit.workspace_of("D"), "D is on another workspace than A")


def click_a_window(checks):
    opened, trace, rects = kit.open_with_rects()
    checks.expect(opened and "D" in rects, f"the overview opens with both workspaces painted ({sorted(rects)})")
    click(*at(kit.center(rects["D"])))
    checks.expect(kit.settle_overview(False), "clicking a window closes the overview")
    checks.expect(wait_for(lambda: kit.active_workspace_id() == kit.workspace_of("D"), 10), "it returns into the clicked window's workspace")
    checks.expect(wait_for(lambda: active_title() == "D", 10), f"and focuses the clicked window ({active_title()})")
    konveyor_action("focus-workspace", "1")
    kit.quiet()


def empty_click_and_escape(checks):
    before = kit.active_workspace_id()
    opened, trace, rects = kit.open_with_rects()
    shown = kit.shown_rects(trace)
    point = kit.empty_point(shown)
    checks.expect(point is not None, "the overview has empty canvas to click")
    if point is not None:
        click(*point)
        checks.expect(kit.settle_overview(False), "clicking empty canvas lands and closes the overview")
        konveyor_action("focus-workspace", "1")
        kit.quiet()
    kit.open_overview()
    keys((KEY_CODES["Escape"], 1), (KEY_CODES["Escape"], 0))
    checks.expect(kit.settle_overview(False), "Escape closes the overview")
    checks.expect(kit.active_workspace_id() == before, "and keeps the workspace")


def arrows_and_enter(checks):
    konveyor_action("focus-column-first")
    kit.quiet()
    first = kit.focused_title()
    expected = column_titles()[1]
    kit.open_overview()
    keys((KEY_CODES["Right"], 1), (KEY_CODES["Right"], 0))
    kit.quiet()
    checks.equal(kit.focused_title(), first, "Right moves only the selection, the real focus stays")
    keys((KEY_CODES["Return"], 1), (KEY_CODES["Return"], 0))
    checks.expect(kit.settle_overview(False), "Enter closes the overview")
    checks.expect(wait_for(lambda: active_title() == expected, 10), f"and activates the selected window, the next column ({active_title()}, expected {expected})")


def typing_reaches_no_client(checks):
    konveyor_action("focus-column-first")
    kit.quiet()
    x, y, width, height = frame(active_title())
    click(round(x + width / 2), round(y + height - 40))
    keys((KEY_CODES["Q"], 1), (KEY_CODES["Q"], 0))
    checks.expect(wait_for(lambda: any(line.endswith(":q") for line in kit.typed_lines()), 10), "outside the overview typing reaches the focused client")
    before = len(kit.typed_lines())
    kit.open_overview()
    for name in ("Z", "X", "Space", "A"):
        keys((KEY_CODES[name], 1), (KEY_CODES[name], 0))
    kit.quiet()
    checks.equal(len(kit.typed_lines()), before, "letters typed in the overview reach no client")
    kit.reset_to_workspace()


def wheel_pans(checks):
    tall = kit.open_on_workspace("E", 3)
    konveyor_action("focus-workspace", "1")
    kit.quiet()
    before = kit.active_workspace_id()
    kit.open_overview()
    still = kit.snapshot("before-pan")
    wheel(0, 15)
    kit.quiet()
    checks.expect(kit.changed_fraction(still, kit.snapshot("after-pan")) > 0.02, "the plain wheel pans the canvas")
    checks.expect(kit.active_workspace_id() == before, "and changes no workspace")
    wheel(0, -15)
    kit.quiet()
    kit.reset_to_workspace()
    tall.terminate()
    tall.wait(timeout=30)
    checks.expect(wait_for(lambda: "E" not in [window["title"] for window in kit.konveyor_windows()], 10), "the extra row's window closes")
    konveyor_action("focus-workspace", "1")
    kit.quiet()


def drag_to_another_workspace(checks):
    opened, trace, rects = kit.open_with_rects()
    shown = kit.shown_rects(trace)
    if shown.get("A") is None or shown.get("D") is None:
        checks.expect(False, f"A and D are painted on the screen ({shown})")
        return
    source = at(kit.center(shown["A"]))
    target = at(kit.center(shown["D"]))
    with Held() as pointer:
        pointer.send(f"move:{source[0]}:{source[1]}", f"button:{LEFT_BUTTON}:1")
        pointer.glide(source, target, steps=24)
        kit.start_recording()
        pointer.glide(target, (target[0] + 4, target[1]), steps=4)
        held = kit.shown_rects(kit.finish_recording())
        pointer.send(f"button:{LEFT_BUTTON}:0")
    kit.quiet()
    lifted = held.get("A")
    checks.expect(lifted is not None and kit.intersection(lifted, (target[0] + 3, target[1] - 1, 2, 2)) is not None,
                  f"the dragged window is painted under the pointer while it is held ({lifted}, pointer {target})")
    checks.expect(held.get("D") is not None and kit.intersection(held["D"], (target[0] + 3, target[1] - 1, 2, 2)) is not None,
                  f"and the row it is held over stays under the pointer ({held.get('D')})")
    checks.expect(wait_for(lambda: kit.workspace_of("A") == kit.workspace_of("D"), 10), "dragging a window onto another workspace's window moves it there")
    checks.expect(kit.overview_open(), "the overview stays open after a drop")
    kit.reset_to_workspace()


def columns():
    return {window["title"]: tuple(window["layout"]["pos_in_scrolling_layout"]) for window in kit.konveyor_windows()}


def moved_windows(trace, dragged):
    locals_, titles = kit.trace_context()
    first = {}
    moved = set()
    for painted_frame in trace:
        for title, rect in seams.painted(painted_frame, locals_, titles).items():
            if title == dragged:
                continue
            start = first.setdefault(title, rect)
            if max(abs(a - b) for a, b in zip(start, rect)) > 1.0:
                moved.add(f"{title} {tuple(round(v) for v in start)} -> {tuple(round(v) for v in rect)}")
    return sorted(moved)


def held_drag_moves_nothing_else(checks):
    opened, trace, rects = kit.open_with_rects()
    shown = kit.shown_rects(trace)
    if any(shown.get(title) is None for title in ("A", "B", "C", "D")):
        checks.expect(False, f"A, B, C and D are painted on the screen ({shown})")
        return
    source = at(kit.center(shown["B"]))
    path = [source, at(kit.center(shown["C"])), at(kit.center(shown["D"])), at(kit.center(shown["A"])), (source[0] + 30, source[1] + 200)]
    with Held() as pointer:
        pointer.send(f"move:{source[0]}:{source[1]}", f"button:{LEFT_BUTTON}:1")
        kit.start_recording()
        for start, end in zip(path, path[1:]):
            pointer.glide(start, end, steps=16)
        held = kit.finish_recording()
        keys((KEY_CODES["Escape"], 1), (KEY_CODES["Escape"], 0))
        pointer.send(f"button:{LEFT_BUTTON}:0")
    kit.quiet()
    moved = moved_windows(held, "B")
    checks.expect(len(held) > 10 and not moved, f"while B is held over C, D and A no other window moves on screen ({len(held)} frames, moved {moved})")
    checks.expect(kit.overview_open(), "Escape cancels the drag and leaves the overview open")
    kit.reset_to_workspace()


def small_drag_does_not_stack(checks):
    before = columns()
    opened, trace, rects = kit.open_with_rects()
    shown = kit.shown_rects(trace)
    if shown.get("B") is None:
        checks.expect(False, f"B is painted on the screen ({shown})")
        return
    source = at(kit.center(shown["B"]))
    with Held() as pointer:
        pointer.send(f"move:{source[0]}:{source[1]}", f"button:{LEFT_BUTTON}:1")
        pointer.glide(source, (source[0] + 120, source[1]), steps=12)
        pointer.send(f"button:{LEFT_BUTTON}:0")
    kit.quiet()
    checks.equal(columns(), before, "a 120 pixel drag inside B's own middle changes no column")
    kit.reset_to_workspace()


def drag_empty_canvas_pans(checks):
    before = kit.active_workspace_id()
    opened, trace, rects = kit.open_with_rects()
    start = kit.empty_point(kit.shown_rects(trace))
    if start is None:
        checks.expect(False, "the overview has empty canvas to drag")
        return
    still = kit.snapshot("before-drag-pan")
    with Held() as pointer:
        pointer.send(f"move:{start[0]}:{start[1]}", f"button:{LEFT_BUTTON}:1")
        pointer.glide(start, (start[0] + 150, start[1] + 100), steps=16)
        pointer.send(f"button:{LEFT_BUTTON}:0")
    kit.quiet()
    checks.expect(kit.overview_open(), "dragging empty canvas keeps the overview open")
    checks.expect(kit.changed_fraction(still, kit.snapshot("after-drag-pan")) > 0.02, "and pans the canvas")
    checks.expect(kit.active_workspace_id() == before, "without changing a workspace")
    kit.reset_to_workspace()


if __name__ == "__main__":
    Checks().run(setup, click_a_window, empty_click_and_escape, arrows_and_enter, typing_reaches_no_client, wheel_pans, held_drag_moves_nothing_else,
                 small_drag_does_not_stack, drag_to_another_workspace, drag_empty_canvas_pans)
