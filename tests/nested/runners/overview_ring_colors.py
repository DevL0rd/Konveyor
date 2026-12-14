#!/usr/bin/env python3
import re
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))

import overview_effects_support as fx
import overview_kit as kit
import overview_pixels as pix
import overview_scene as scene
from checks import Checks, config_path, load_config
from fakepointer import keys, move
from keycodes import KEY_CODES

STATE = {}
RED = (255, 32, 32)
GREEN = (32, 255, 32)
FOCUS_RING = re.compile(r"focus-ring \{.*?\n    \}", re.DOTALL)
MINIMUM = 150


def ring_block(*lines):
    body = "".join(f"        {line}\n" for line in lines)
    return f"focus-ring {{\n{body}    }}"


def overview_selecting(name, *lines):
    text = FOCUS_RING.sub(lambda _: ring_block(*lines), STATE["config"], count=1)
    if not load_config(text):
        raise RuntimeError(f"the config with the focus ring {list(lines)} did not load")
    kit.open_overview()
    move(*kit.CENTER)
    keys((KEY_CODES["Right"], 1), (KEY_CODES["Right"], 0))
    kit.quiet()
    array = fx.shot(name)
    kit.reset_to_workspace()
    return array


def setup(checks):
    STATE["processes"] = fx.start_detail_wallpapers(checks)
    scene.build(checks)
    STATE["config"] = config_path().read_text()
    checks.expect(FOCUS_RING.search(STATE["config"]) is not None, "the config has a focus ring block")
    STATE["plain"] = overview_selecting("ring-plain", "width 4", 'active-color "#808080"')


def matching(array, colour):
    return int(pix.colour_mask(array, colour, 24).sum()) - int(pix.colour_mask(STATE["plain"], colour, 24).sum())


def the_ring_takes_its_colour(checks):
    variants = (
        ("a plain active colour", RED, ("width 4", 'active-color "#ff2020"')),
        ("an active gradient, from its first colour", GREEN, ("width 4", 'active-gradient from="#20ff20" to="#2020ff" angle=0')),
        ("an active colour next to an unknown border style", RED, ("width 4", 'active-color "#ff2020"', 'active-style "No-Such-Style"')),
    )
    for label, colour, lines in variants:
        array = overview_selecting("ring-variant", *lines)
        found = matching(array, colour)
        checks.expect(found > MINIMUM, f"the selection is ringed in the colour of {label} ({found} pixels)")


def the_ring_follows_the_accent_without_a_colour(checks):
    accent = overview_selecting("ring-accent", "width 4", 'active-color "accent"')
    bare = overview_selecting("ring-bare", "width 4")
    checks.expect(fx.max_difference(accent, STATE["plain"]) > 40, "the accent ring differs from the grey one")
    drawn = np.abs(bare - STATE["plain"]).max(axis=2) > 60
    checks.expect(int(drawn.sum()) > MINIMUM, f"a focus ring with no colour is still drawn around the selection ({int(drawn.sum())} pixels differ from the grey one)")
    colour = np.median(bare[drawn], axis=0)
    checks.expect(float(colour.max() - colour.min()) > 40, f"and in a colour of its own, not grey ({colour})")
    checks.expect(abs(colour - np.median(accent[np.abs(accent - STATE["plain"]).max(axis=2) > 60], axis=0)).max() < 100, "close to the accent ring")


def teardown(checks):
    load_config(STATE["config"])
    kit.reset_to_workspace()
    scene.stop_wallpapers(STATE["processes"])


if __name__ == "__main__":
    Checks().run(setup, the_ring_takes_its_colour, the_ring_follows_the_accent_without_a_colour, teardown)
