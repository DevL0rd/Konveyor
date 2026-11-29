#!/usr/bin/env python3
import os
import subprocess
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import overview_kit as kit
import seams
from checks import Checks
from kwinsession import konveyor_action, managed_titles, wait_for
from nested import build_dir

SCREEN = (0.0, 0.0, 1920.0, 1080.0)
SAMPLES = 8
SAMPLE_GAP = 0.37
ACK_DELAY_MS = 500
SLOW = "Slow"


def visible_centre(rect):
    left = max(rect[0], SCREEN[0])
    top = max(rect[1], SCREEN[1])
    right = min(rect[0] + rect[2], SCREEN[0] + SCREEN[2])
    bottom = min(rect[1] + rect[3], SCREEN[1] + SCREEN[3])
    if right - left < 8 or bottom - top < 8:
        return None
    return round((left + right) / 2), round((top + bottom) / 2)


def colours_seen(points):
    seen = {title: set() for title in points}
    for _ in range(SAMPLES):
        image = kit.snapshot("live")
        for title, point in points.items():
            seen[title].add(tuple(value // 64 for value in image.getpixel(point)[:3]))
        time.sleep(SAMPLE_GAP)
    return seen


def setup(checks):
    konveyor_action("focus-column-first")
    for _ in range(3):
        konveyor_action("set-column-width", "80%")
        konveyor_action("focus-column-right")
    konveyor_action("focus-column-first")
    kit.open_on_workspace("D", 2, client="live-client.qml")
    konveyor_action("focus-workspace", "1")
    kit.quiet()
    checks.expect(kit.workspace_of("A") != kit.workspace_of("D"), "D is on its own workspace")


def other_columns_and_desktops_keep_updating(checks):
    opened, trace, rects = kit.open_with_rects()
    checks.expect(opened, "the overview opens")
    shown = kit.shown_rects(trace)
    points = {}
    for title in ("A", "B", "D"):
        part = shown.get(title)
        point = visible_centre(part) if part else None
        checks.expect(point is not None, f"{title} is painted on the screen in the overview ({part})")
        if point is not None:
            points[title] = point
    checks.expect(shown.get("C") is not None, f"C, scrolled fully off the screen at zoom 1, is laid out in the overview and not clipped ({shown.get('C')})")
    seen = colours_seen(points)
    for title in points:
        checks.expect(len(seen[title]) >= 2, f"{title} keeps updating in the overview ({len(seen[title])} different colours seen)")
    kit.reset_to_workspace()


def start_slow_client():
    log = open(os.environ["KONVEYOR_KWIN_LOG"], "a")
    process = subprocess.Popen([str(build_dir() / "bin" / "delayed_ack_client"), SLOW, "delayed-ack", str(ACK_DELAY_MS)], stdout=log, stderr=subprocess.STDOUT)
    wait_for(lambda: SLOW in managed_titles(), 60)
    return process


def delayed_ack_causes_no_jump(checks):
    process = start_slow_client()
    try:
        checks.expect(SLOW in managed_titles(), "the delayed-ack client is managed")
        kit.quiet()
        konveyor_action("set-column-width", "30%")
        kit.start_recording()
        kit.open_overview()
        time.sleep(ACK_DELAY_MS / 1000 + 0.3)
        kit.quiet()
        trace = kit.finish_recording()
        locals_, titles = kit.trace_context()
        first = next((frame for frame in trace if abs(frame["u"]) < seams.REST_EPSILON), None)
        checks.expect(first is None or seams.is_identity(first, locals_, titles), "the first frame at u=0 is the identity even with a configure pending")
        found = seams.jumps(trace, locals_, titles, seams.spring_peak_speed(trace, locals_, titles))
        checks.expect(not found, f"no window jumps while the client's ack arrives late ({found[:3]})")
        rest = kit.rests(trace)
        checks.expect(SLOW in rest, "the slow window is painted at rest")
        kit.reset_to_workspace()
    finally:
        process.terminate()
        process.wait(timeout=10)


if __name__ == "__main__":
    Checks().run(setup, other_columns_and_desktops_keep_updating, delayed_ack_causes_no_jump)
