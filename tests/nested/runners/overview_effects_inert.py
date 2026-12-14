#!/usr/bin/env python3
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))

import overview_effects_support as fx
import overview_kit as kit
import overview_scene as scene
from checks import Checks
from fakepointer import move

STATE = {}
INERT = (
    ("a vignette of strength 0", 'vignette { on; strength 0; radius 0.3; softness 0.8; shape "ellipse"; color "#000000"; over-windows false; }'),
    ("a vignette over the windows of strength 0", 'vignette { on; strength 0; radius 0.3; softness 0.8; shape "edges"; color "#000000"; over-windows true; }'),
    ("an ambient layer of density 0", 'ambient { on; style "stars"; density 0; speed 0.3; size 1.5; twinkle 0.5; opacity 0.6; color "#ffffff"; }'),
    ("an ambient layer of opacity 0", 'ambient { on; style "stars"; density 0.8; speed 0.3; size 2; twinkle 0.5; opacity 0; color "#ffffff"; }'),
    ("a hover glow of radius 0", 'hover { on; lift 0; glow 0.9; glow-radius 0; glow-color "#ff2020"; pulse false; }'),
    ("an edge glow of strength 0", 'edge-glow { on; strength 0; size 64; color "#ff2020"; }'),
    ("shadows of strength 0", "shadows { on; strength 0; radius 28; offset 10; }"),
    ("shadows of radius 0", "shadows { on; strength 0.5; radius 0; offset 10; }"),
)
MOTES = 'ambient { on; style "motes"; density 0.9; speed 0.3; size 4; twinkle 0.5; opacity 0.9; color "#ffffff"; }'
STARS = 'ambient { on; style "stars"; density 0.9; speed 0.3; size 4; twinkle 0.5; opacity 0.9; color "#ffffff"; }'


def whole(array):
    return (0, 0, array.shape[1], array.shape[0])


def overview_with(name, *lines):
    fx.only(*lines)
    array = fx.at_overview(name)
    kit.reset_to_workspace()
    return array


def setup(checks):
    STATE["processes"] = fx.start_detail_wallpapers(checks)
    scene.build(checks)
    move(*kit.CENTER)
    STATE["base"] = overview_with("inert-base")
    checks.expect(STATE["base"].any(), "the plain overview is drawn")


def inert_effects_paint_nothing(checks):
    base = STATE["base"]
    for label, line in INERT:
        array = overview_with("inert-effect", line)
        changed = fx.share_over(base, array, whole(array), 3)
        checks.expect(changed < 0.001, f"{label} leaves the overview as it is ({changed:.5f} of it differs)")


def motes_and_stars_draw_on_the_wallpaper(checks):
    base = STATE["base"]
    shapes = {}
    for style, line in (("motes", MOTES), ("stars", STARS)):
        array = overview_with(f"ambient-{style}", line)
        free = ~fx.covered(base, array, radius=6)
        differing = (np.abs(array.astype(int) - base.astype(int)).max(axis=2) > 12) & free
        shapes[style] = array
        checks.expect(differing.sum() > 40, f"the {style} ambient layer draws particles on the wallpaper ({int(differing.sum())} pixels)")
    checks.expect(fx.share_over(shapes["motes"], shapes["stars"], whole(base), 12) > 0.0002, "motes and stars are drawn differently")


def teardown(checks):
    fx.only()
    kit.reset_to_workspace()
    scene.stop_wallpapers(STATE["processes"])


if __name__ == "__main__":
    Checks().run(setup, inert_effects_paint_nothing, motes_and_stars_draw_on_the_wallpaper, teardown)
