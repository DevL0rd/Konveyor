#!/usr/bin/env python3
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import overview_kit as kit
from checks import Checks
from fakepointer import Held, click, keys, wheel
from keycodes import KEY_CODES
from kwinsession import active_title, frame, konveyor_action, wait_for

LEFT_BUTTON = 0x110
BACKDROP = (40, 540)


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


def backdrop_and_escape(checks):
    before = kit.active_workspace_id()
    kit.open_overview()
    click(*BACKDROP)
    checks.expect(kit.settle_overview(False), "clicking the backdrop closes the overview")
    checks.expect(kit.active_workspace_id() == before, "and keeps the workspace")
    kit.open_overview()
    keys((KEY_CODES["Escape"], 1), (KEY_CODES["Escape"], 0))
    checks.expect(kit.settle_overview(False), "Escape closes the overview")


def arrows_and_enter(checks):
    konveyor_action("focus-column-first")
    kit.quiet()
    first = kit.focused_title()
    kit.open_overview()
    keys((KEY_CODES["Right"], 1), (KEY_CODES["Right"], 0))
    checks.expect(wait_for(lambda: kit.focused_title() != first, 10), f"Right moves the selection from {first} to {kit.focused_title()}")
    moved = kit.focused_title()
    keys((KEY_CODES["Return"], 1), (KEY_CODES["Return"], 0))
    checks.expect(kit.settle_overview(False), "Enter closes the overview")
    checks.expect(active_title() == moved, f"and activates the selected window ({active_title()})")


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
    kit.open_overview()
    before = kit.active_workspace_id()
    wheel(0, 15)
    checks.expect(wait_for(lambda: kit.active_workspace_id() != before, 10), "the plain wheel steps to the next workspace")
    wheel(0, -15)
    checks.expect(wait_for(lambda: kit.active_workspace_id() == before, 10), "and back")
    kit.reset_to_workspace()


def drag_to_another_workspace(checks):
    opened, trace, rects = kit.open_with_rects()
    shown = kit.shown_rects(trace)
    if shown.get("A") is None or shown.get("D") is None:
        checks.expect(False, f"A and D are painted inside their cards ({shown})")
        return
    source = at(kit.center(shown["A"]))
    target = at(kit.center(shown["D"]))
    with Held() as pointer:
        pointer.send(f"move:{source[0]}:{source[1]}", f"button:{LEFT_BUTTON}:1")
        pointer.glide(source, target, steps=24)
        pointer.send(f"button:{LEFT_BUTTON}:0")
    kit.quiet()
    checks.expect(wait_for(lambda: kit.workspace_of("A") == kit.workspace_of("D"), 10), "dragging a window onto another workspace's card moves it there")
    checks.expect(kit.overview_open(), "the overview stays open after a drop")
    kit.reset_to_workspace()


def reorder_cards(checks):
    opened, trace, rects = kit.open_with_rects()
    order = kit.workspace_order()
    mine = kit.workspace_of("D")
    below = next((title for title in sorted(rects) if kit.workspace_of(title) == mine), None)
    card = kit.card_of(trace, below) if below else None
    top = kit.card_of(trace, "B") if "B" in rects else None
    if card is None or top is None:
        checks.expect(False, f"a window of D's workspace and B are painted ({sorted(rects)}, active {kit.active_workspace_id()}, D on {mine})")
        return
    start = at((card[0] + card[2] * 0.92, card[1] + card[3] * 0.5))
    end = at((card[0] + card[2] * 0.92, top[1] + top[3] * 0.1))
    with Held() as pointer:
        pointer.send(f"move:{start[0]}:{start[1]}", f"button:{LEFT_BUTTON}:1")
        pointer.glide(start, end, steps=24)
        pointer.send(f"button:{LEFT_BUTTON}:0")
    kit.quiet()
    after = kit.workspace_order()
    checks.expect(after != order and after.index(mine) < order.index(mine), f"dragging a card up reorders the workspaces ({order} -> {after})")
    kit.reset_to_workspace()


if __name__ == "__main__":
    Checks().run(setup, click_a_window, backdrop_and_escape, arrows_and_enter, typing_reaches_no_client, wheel_pans, drag_to_another_workspace, reorder_cards)
