import overview_kit as kit
import overview_state as state
from fakepointer import Held, click, keys, move, wheel
from integrity_support import LEFT_BUTTON, centre, index_of, restore, same_as_plain, unchanged
from keycodes import KEY_CODES
from kwinsession import activate, konveyor_action, konveyor_windows, wait_for

LABEL_EDGE = 12 + 48 * 1.35


def landing_on_another_row(checks):
    target = str(index_of("D"))

    def plain():
        konveyor_action("focus-workspace", target)

    def run():
        kit.open_overview()
        move(*centre("D"))
        for _ in range(80):
            if not kit.overview_open():
                break
            wheel(0, -15, kit.ZOOM_MODIFIERS)
            kit.quiet()

    before, after = same_as_plain(checks, "zooming in over another row does exactly what switching to that workspace does", plain, run)
    checks.expect(kit.workspace_of("D") in after["active"] and before["active"] != after["active"], f"it landed in D's workspace ({before['active']} -> {after['active']})")
    restore()


def click_a_window(checks):
    target = str(index_of("D"))

    def plain():
        konveyor_action("focus-workspace", target)
        kit.quiet()
        activate("D")

    def run():
        kit.open_overview()
        click(*centre("D"))
        kit.settle_overview(False)

    before, after = same_as_plain(checks, "clicking a window does exactly what switching to its workspace and activating it does", plain, run)
    checks.expect(after["focus"] == "D" and kit.workspace_of("D") in after["active"], f"D is focused in its workspace ({after['focus']})")
    restore()


def drag_cancelled(checks):
    before = state.capture()
    kit.open_overview()
    source, target = centre("B"), centre("D")
    with Held() as pointer:
        pointer.send(f"move:{source[0]}:{source[1]}", f"button:{LEFT_BUTTON}:1")
        pointer.glide(source, target, steps=24)
        keys((KEY_CODES["Escape"], 1), (KEY_CODES["Escape"], 0))
        kit.quiet()
        pointer.send(f"button:{LEFT_BUTTON}:0")
    kit.quiet()
    konveyor_action("close-overview")
    checks.expect(kit.settle_overview(False), "drag cancel: the overview closes")
    kit.quiet()
    found = state.differences(before, state.capture())
    checks.expect(not found, f"Escape during a drag returns the layout exactly ({'; '.join(found)})")
    restore()


def drag_a_window(checks):
    def run():
        kit.open_overview()
        source, target = centre("B"), centre("D")
        with Held() as pointer:
            pointer.send(f"move:{source[0]}:{source[1]}", f"button:{LEFT_BUTTON}:1")
            pointer.glide(source, target, steps=24)
            pointer.send(f"button:{LEFT_BUTTON}:0")
        kit.quiet()
        konveyor_action("close-overview")
        kit.settle_overview(False)

    first = state.capture()
    spaces = {first["windows"][title]["workspace"] for title in ("A", "D")}
    reflow = tuple(title for title, window in first["windows"].items() if window["workspace"] in spaces)
    before = state.capture()
    run()
    kit.quiet()
    after = state.capture()
    found = state.differences(before, after, frames=False, allow_focus=True, stacking=False, ignore=("B",), layout_ignore=reflow)
    checks.expect(not found, f"dragging a window moves only that window and reflows its source and target workspaces ({'; '.join(found)})")
    orders = state.workspace_stacking(before, ignore=("B",)), state.workspace_stacking(after, ignore=("B",))
    checks.expect(orders[0] == orders[1], f"the windows of every workspace keep their stacking among themselves ({orders[0]} -> {orders[1]})")
    checks.expect(after["windows"]["B"]["workspace"] == after["windows"]["D"]["workspace"], "B moved to D's workspace")


def separator_label_point(rects, upper, lower):
    y = round((rects[upper][1] + rects[upper][3] + rects[lower][1]) / 2)
    screen = next(geometry for geometry in kit.outputs().values() if geometry[0] <= rects[upper][0] < geometry[0] + geometry[2])
    content = min(rect[0] for rect in rects.values() if rect is not None and screen[0] <= rect[0] < screen[0] + screen[2])
    return round(max(screen[0] + LABEL_EDGE + 10, content - 34)), y


def drag_label(destination, cancel):
    kit.start_recording()
    kit.open_overview()
    rects = kit.shown_rects(kit.finish_recording())
    source = separator_label_point(rects, "A", "D")
    target = (source[0], round(rects["A"][1] - 2)) if destination == "top" else source
    with Held() as pointer:
        pointer.send(f"move:{source[0]}:{source[1]}", f"button:{LEFT_BUTTON}:1")
        pointer.glide(source, target, steps=16)
        if cancel:
            keys((KEY_CODES["Escape"], 1), (KEY_CODES["Escape"], 0))
            kit.quiet()
        pointer.send(f"button:{LEFT_BUTTON}:0")
    kit.quiet()
    konveyor_action("close-overview")
    kit.settle_overview(False)


def reorder_cancelled(checks):
    unchanged(checks, "Escape while dragging a workspace label", lambda: drag_label("top", True))
    move(*kit.CENTER)


def reorder_a_row(checks):
    before = state.capture()
    moved = kit.workspace_of("D")
    drag_label("top", False)
    kit.quiet()
    after = state.capture()
    found = state.differences(before, after, stacking=False, allow_order=True, allow_desktops=True)
    if state.workspace_stacking(before) != state.workspace_stacking(after):
        found.append(f"stacking within workspaces {state.workspace_stacking(before)} -> {state.workspace_stacking(after)}")
    checks.expect(not found, f"dragging a workspace label changes only the workspace order and the desktops that follow it ({'; '.join(found)})")
    first = next(entry["id"] for entry in kit.workspaces() if entry["idx"] == 1 and entry["output"] == before["windows"]["D"]["output"])
    checks.expect(first == moved, f"the dragged workspace is now first on its output ({before['order']} -> {after['order']})")
    move(*kit.CENTER)


def held_hints(pointer):
    pointer.send((kit.SUPER, 1))
    shown = wait_for(lambda: kit.status()["hints_shown"], 5)
    return shown, kit.status()["hints"]


def hint_a_window(checks):
    target = str(index_of("D"))
    ids = {window["title"]: str(window["id"]) for window in konveyor_windows()}

    def plain():
        konveyor_action("focus-workspace", target)
        kit.quiet()
        activate("D")

    def run():
        kit.open_overview()
        move(*kit.CENTER)
        with Held() as pointer:
            shown, hints = held_hints(pointer)
            checks.expect(shown, "holding Meta in the overview shows the key hints")
            code = hints.get(ids["D"], "")
            checks.expect(bool(code), f"D has a key hint ({hints})")
            for letter in code:
                pointer.send((KEY_CODES[letter.upper()], 1), (KEY_CODES[letter.upper()], 0))
            pointer.send((kit.SUPER, 0))
        kit.settle_overview(False)

    before, after = same_as_plain(checks, "a window's key hint does exactly what switching to its workspace and activating it does", plain, run)
    checks.expect(after["focus"] == "D" and kit.workspace_of("D") in after["active"], f"D is focused in its workspace ({after['focus']})")
    restore()


def hint_a_workspace(checks):
    target = index_of("D")

    def plain():
        konveyor_action("focus-workspace", str(target))

    def run():
        kit.open_overview()
        move(*kit.CENTER)
        with Held() as pointer:
            shown, _ = held_hints(pointer)
            checks.expect(shown, "holding Meta in the overview shows the key hints")
            pointer.send((KEY_CODES[str(target)], 1), (KEY_CODES[str(target)], 0))
            pointer.send((kit.SUPER, 0))
        kit.settle_overview(False)

    before, after = same_as_plain(checks, "a workspace's shortcut in the overview does exactly what that shortcut does", plain, run)
    checks.expect(kit.workspace_of("D") in after["active"] and before["active"] != after["active"], f"it landed in D's workspace ({before['active']} -> {after['active']})")
    restore()


def hints_released(checks):
    def run():
        kit.open_overview()
        move(*kit.CENTER)
        with Held() as pointer:
            shown, _ = held_hints(pointer)
            checks.expect(shown, "holding Meta in the overview shows the key hints")
            pointer.send((kit.SUPER, 0))
        checks.expect(wait_for(lambda: not kit.status()["hints_shown"], 5), "releasing Meta hides the hints")
        checks.expect(kit.overview_open(), "releasing Meta takes no action")
        keys((KEY_CODES["Escape"], 1), (KEY_CODES["Escape"], 0))

    unchanged(checks, "Meta held and released in the overview", run)
