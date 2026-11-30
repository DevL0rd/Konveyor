import overview_kit as kit
import overview_pixels as pix
import overview_state as state
from fakepointer import move
from kwinsession import activate, konveyor_action

LEFT_BUTTON = 0x110


def blobs():
    array = pix.pixels(kit.snapshot("integrity"))
    height, width = array.shape[:2]
    masks = pix.shaded_window_masks(array)
    return {title: pix.blob(mask, (0, 0, width, height)) for title, mask in masks.items()}


def centre(title):
    rect = blobs()[title]
    if rect is None:
        raise RuntimeError(f"{title} is not painted")
    return round(rect[0] + rect[2] / 2), round(rect[1] + rect[3] / 2)


def empty_on_row(title):
    rects = {name: rect for name, rect in blobs().items() if rect is not None}
    row = rects[title]
    y = round(row[1] + row[3] / 2)
    for x in range(100, 1800, 20):
        if all(not (rect[0] - 24 <= x <= rect[0] + rect[2] + 24 and rect[1] - 24 <= y <= rect[1] + rect[3] + 24) for rect in rects.values()):
            return x, y
    raise RuntimeError(f"no empty canvas on the row of {title}")


def unchanged(checks, label, action, **allowed):
    before = state.capture()
    action()
    checks.expect(kit.settle_overview(False), f"{label}: the overview closes")
    kit.quiet()
    found = state.differences(before, state.capture(), **allowed)
    checks.expect(not found, f"{label}: no real window changed workspace, geometry, layout or stacking, and focus stayed ({'; '.join(found)})")


def restore():
    konveyor_action("focus-workspace", "1")
    kit.quiet()
    activate("A")
    move(*kit.CENTER)
    kit.quiet()


def run_actions(*actions):
    for action in actions:
        konveyor_action(action)
        kit.quiet()


def fixed_point(checks, label, plain):
    for _ in range(4):
        before = state.capture()
        plain()
        kit.quiet()
        if not state.differences(before, state.capture()):
            return True
    return checks.expect(False, f"{label}: the same switches without the overview settle to one state")


def like_plain(checks, label, plain, action):
    if fixed_point(checks, label, plain):
        unchanged(checks, label, action)


def index_of(title):
    workspace = kit.workspace_of(title)
    return next(entry["idx"] for entry in kit.workspaces() if entry["id"] == workspace)


def same_as_plain(checks, label, plain, action):
    before = state.capture()
    plain()
    kit.quiet()
    expected = state.capture()
    restore()
    undone = state.differences(before, state.capture())
    checks.expect(not undone, f"{label}: the plain action is undone before the overview runs ({'; '.join(undone)})")
    action()
    kit.quiet()
    after = state.capture()
    found = state.differences(expected, after, stacking=False)
    orders = state.workspace_stacking(expected), state.workspace_stacking(after)
    if orders[0] != orders[1]:
        found.append(f"stacking within workspaces {orders[0]} -> {orders[1]}")
    checks.expect(not found, f"{label} ({'; '.join(found)})")
    return before, after
