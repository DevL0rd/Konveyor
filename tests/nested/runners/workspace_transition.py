#!/usr/bin/env python3
import re
import sys
import threading
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import overview_kit as kit
import seams
from checks import Checks, default_config, load_config
from kwinsession import konveyor_action, run_script, wait_for
from kwinsession import frame as local_frame

WATCH_SECONDS = 2.5
TRIGGER_AFTER = 0.6
SLOW_WATCH_SECONDS = 6.0
OUTLAST_MS = 300
FRAME_SLACK_MS = 80
SCREEN = (0.0, 0.0, 1920.0, 1080.0)
WATCH = (
    'for (const w of workspace.windowList()) { if (!w.normalWindow) { continue; } const caption = w.caption; '
    'w.frameGeometryChanged.connect(() => { const g = w.frameGeometry; '
    'print("MARK|" + caption + "|" + Date.now() + "|" + g.x + "|" + g.y + "|" + g.width + "|" + g.height); }); }'
)


def overlaps(rect):
    return rect[0] < SCREEN[2] and rect[0] + rect[2] > 0 and rect[1] < SCREEN[3] and rect[1] + rect[3] > 0


def watch_while(trigger):
    lines = []
    thread = threading.Thread(target=lambda: lines.extend(run_script(WATCH, WATCH_SECONDS)))
    thread.start()
    time.sleep(TRIGGER_AFTER)
    effects = []
    watching = threading.Event()

    def sample_effects():
        while not watching.wait(0.05):
            effects.extend(kit.kde_effects())

    sampler = threading.Thread(target=sample_effects)
    sampler.start()
    trigger()
    time.sleep(1.2)
    watching.set()
    sampler.join()
    thread.join()
    timeline = {}
    for line in lines:
        title, stamp, *values = line.split("|")
        timeline.setdefault(title, []).append((int(stamp), tuple(float(value) for value in values)))
    return timeline, effects


def distinct_positions(timeline, title, axis):
    return sorted({round(values[axis], 1) for _, values in timeline.get(title, [])})


def both_visible_together(timeline, first, second):
    events = sorted([(stamp, title, values) for title, rows in timeline.items() if title in (first, second) for stamp, values in rows])
    latest = {}
    for _, title, values in events:
        latest[title] = values
        if len(latest) == 2 and all(overlaps(rect) for rect in latest.values()):
            return True
    return False


def setup(checks):
    kit.open_on_workspace("D", 2)
    konveyor_action("focus-workspace", "1")
    konveyor_action("focus-column-first")
    kit.quiet()
    checks.expect(kit.workspace_of("A") != kit.workspace_of("D"), "D lives on the second workspace")


def keyboard_switch_moves_like_a_swipe(checks):
    timeline, effects = watch_while(lambda: konveyor_action("focus-workspace-down"))
    positions = distinct_positions(timeline, "A", 1) + distinct_positions(timeline, "D", 1)
    checks.expect(len(set(positions)) >= 5, f"a keyboard switch moves the windows through several positions ({len(set(positions))})")
    checks.expect(both_visible_together(timeline, "A", "D"), "both workspaces are on screen at once during the switch")
    checks.expect("slide" not in effects, "KDE's Slide stays quiet for a Konveyor switch")
    kit.quiet()
    checks.expect(kit.active_workspace_id() == kit.workspace_of("D"), "the switch lands on the second workspace")


def switching_back_and_repeating(checks):
    timeline, effects = watch_while(lambda: konveyor_action("focus-workspace-up"))
    checks.expect("slide" not in effects, "Slide stays quiet on the way back too")
    checks.expect(len(distinct_positions(timeline, "D", 1)) >= 3, "the way back animates as well")
    kit.quiet()
    first = local_frame("A")
    for _ in range(3):
        konveyor_action("focus-workspace-down")
        konveyor_action("focus-workspace-up")
    kit.quiet()
    checks.equal(local_frame("A"), first, "rapid switching ends where it began")


def claim_released_at(deadline):
    seen = False
    while time.time() < deadline:
        claimed = seams.frames()[-1]["claimed"]
        if claimed:
            seen = True
        elif seen:
            return time.time() * 1000
    return None


def slow_switches():
    config, replaced = re.subn(r"^(\s*)overview-zoom \{", r"\1workspace-switch { spring damping-ratio=1.0 stiffness=25 epsilon=0.0001; }\n\1overview-zoom {", default_config(), count=1, flags=re.M)
    if replaced != 1:
        raise RuntimeError("default config has no overview-zoom line to put the slow switch before")
    return config


def switch_outlasting_the_overview(checks):
    checks.expect(load_config(slow_switches()), "a config with a slow workspace switch loads")
    konveyor_action("focus-workspace", "1")
    kit.quiet()
    kit.start_recording()
    lines = []
    thread = threading.Thread(target=lambda: lines.extend(run_script(WATCH, SLOW_WATCH_SECONDS)))
    thread.start()
    time.sleep(TRIGGER_AFTER)
    konveyor_action("focus-workspace-down")
    konveyor_action("open-overview")
    checks.expect(wait_for(kit.overview_open, 30), "the overview opens while the switch runs")
    konveyor_action("close-overview")
    closed = time.time() * 1000
    released = claim_released_at(time.time() + SLOW_WATCH_SECONDS)
    thread.join()
    kit.finish_recording()
    moved = max((int(line.split("|")[1]) for line in lines), default=0)
    checks.expect(released is not None and moved - closed > OUTLAST_MS, f"the switch is still moving {moved - closed:.0f} ms after the close starts")
    checks.expect(released is not None and released >= moved - FRAME_SLACK_MS,
                  f"the claim is held until the switch stops moving (released {released and released - moved:.0f} ms from the last move)")
    checks.expect(kit.active_workspace_id() == kit.workspace_of("D"), "the switch lands on the second workspace")
    load_config(default_config())
    konveyor_action("focus-workspace-up")
    kit.quiet()


def pager_switch_slides(checks):
    switch = 'workspace.currentDesktop = workspace.desktops[1];'
    timeline, effects = watch_while(lambda: run_script(switch))
    checks.expect("slide" in effects, f"a KDE pager switch still plays Slide ({sorted(set(effects))})")
    kit.quiet()
    checks.expect(kit.active_workspace_id() == kit.workspace_of("D"), "Konveyor follows the KDE switch")
    run_script('workspace.currentDesktop = workspace.desktops[0];')
    kit.quiet()


def with_ring(mode):
    config, replaced = re.subn(r'^(\s*)focus-ring-transition ".*"$', rf'\1focus-ring-transition "{mode}"', default_config(), count=1, flags=re.M)
    if replaced != 1:
        raise RuntimeError("default config has no focus-ring-transition line to replace")
    return config


def ring_modes(checks):
    for mode in ("ride", "crossfade", "delayed"):
        checks.expect(load_config(with_ring(mode)), f"focus-ring-transition {mode} loads")
        konveyor_action("focus-workspace-down")
        kit.quiet()
        konveyor_action("focus-workspace-up")
        kit.quiet()
        checks.expect(kit.active_workspace_id() == kit.workspace_of("A"), f"a switch completes with the {mode} ring")
    checks.expect(not load_config(with_ring("sideways")), "an unknown ring mode is rejected")
    load_config(default_config())


if __name__ == "__main__":
    Checks().run(setup, keyboard_switch_moves_like_a_swipe, switching_back_and_repeating, switch_outlasting_the_overview, pager_switch_slides, ring_modes)
