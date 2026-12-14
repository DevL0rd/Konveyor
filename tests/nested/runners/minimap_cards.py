#!/usr/bin/env python3
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import minimap as base
import minimap_support as support
import overview_kit as kit
from checks import Checks
from minimap_variants import STATE, click_minimap_at, close_overview

CARDS = (
    ("a vignette alone", ("vignette { strength 0.6; radius 0.4; }",)),
    ("a backdrop without blur", ("backdrop { blur 0; desaturate 0.4; }",)),
    (
        "a backdrop that only tints",
        ('backdrop { blur 0; desaturate 0; tint "#3050ff"; tint-strength 0.5; }',),
    ),
)


def expands_with(checks, what, lines):
    kit.set_effects("none", *lines)
    kit.quiet()
    before = support.log_count("could not draw its overview backdrop")
    rect = support.minimap_rect(support.held_snapshot("minimap-card"))
    if not checks.expect(rect is not None, f"the minimap is found with {what}"):
        return
    target = (round(rect[0] + rect[2] * 0.9), round(rect[1] + rect[3] * 0.8))
    opened, _ = click_minimap_at(target)
    checks.expect(opened, f"the minimap expands into the overview with {what}")
    checks.equal(
        support.log_count("could not draw its overview backdrop"),
        before,
        f"the expanding minimap draws its card with {what}",
    )
    close_overview(checks, f"Escape closes the overview opened with {what}")
    kit.reset_to_workspace()


def cards(checks):
    for what, lines in CARDS:
        expands_with(checks, what, lines)
    kit.set_effects("none")
    kit.quiet()


def teardown(checks):
    base.scene.stop_wallpapers(STATE["processes"])


if __name__ == "__main__":
    Checks().run(base.setup, cards, teardown)
