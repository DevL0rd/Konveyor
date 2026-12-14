#!/usr/bin/env python3
import sys

from Xlib import X, Xatom, display, error

TITLE = sys.argv[1]
TINT = 0x80101010


def argb_visual(screen):
    for depth in screen.allowed_depths:
        if depth.depth == 32:
            for visual in depth.visuals:
                if visual.visual_class == X.TrueColor:
                    return visual.visual_id
    raise SystemExit("the X server offers no 32 bit TrueColor visual for a translucent window")


def main():
    conn = display.Display()
    screen = conn.screen()
    visual = argb_visual(screen)
    colormap = screen.root.create_colormap(visual, X.AllocNone)
    window = screen.root.create_window(0, 0, 600, 500, 0, 32, X.InputOutput, visual, background_pixel=TINT, border_pixel=0,
                                       colormap=colormap, event_mask=X.StructureNotifyMask | X.ExposureMask)
    window.set_wm_name(TITLE)
    window.set_wm_class(TITLE, TITLE)
    window.change_property(conn.intern_atom("_KDE_NET_WM_BLUR_BEHIND_REGION"), Xatom.CARDINAL, 32, [0])
    window.map()
    conn.flush()
    while True:
        try:
            event = conn.next_event()
        except error.ConnectionClosedError:
            return
        if event.type == X.Expose:
            window.clear_area(event.x, event.y, event.width, event.height)
            conn.flush()


if __name__ == "__main__":
    main()
