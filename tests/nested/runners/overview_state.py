import overview_kit as kit
from kwinsession import konveyor_windows, run_script

SNAPSHOT = """
const order = workspace.stackingOrder;
for (let i = 0; i < order.length; ++i) {
    const w = order[i];
    if (w.deleted || !w.normalWindow) {
        continue;
    }
    const g = w.frameGeometry;
    const desktops = w.onAllDesktops ? "all" : w.desktops.map(d => d.id).sort().join(",");
    print("MARK|" + w.caption + "|" + g.x + "|" + g.y + "|" + g.width + "|" + g.height + "|" + desktops + "|" + (w.output ? w.output.name : "none") + "|" + i);
}
"""


def capture():
    real = {}
    stacking = []
    for line in run_script(SNAPSHOT):
        title, x, y, width, height, desktops, output, _ = line.split("|")
        real[title] = {"frame": (float(x), float(y), float(width), float(height)), "desktops": desktops, "output": output}
        stacking.append(title)
    for window in konveyor_windows():
        mine = real[window["title"]]
        layout = window["layout"]
        mine.update(workspace=window["workspace_id"], floating=window["is_floating"], position=str(layout["pos_in_scrolling_layout"]), size=str(layout["tile_size"]))
    return {"windows": real, "stacking": stacking, "active": tuple(sorted(workspace["id"] for workspace in kit.workspaces() if workspace["is_active"])), "focus": kit.focused_title(), "order": kit.workspace_order()}


def workspace_stacking(capture, ignore=()):
    orders = {}
    for title in capture["stacking"]:
        if title not in ignore:
            orders.setdefault(capture["windows"][title]["workspace"], []).append(title)
    return orders


def differences(before, after, frames=True, allow_active=False, allow_focus=False, stacking=True, ignore=(), layout_ignore=(), allow_order=False, allow_desktops=False):
    found = []
    for title, state in before["windows"].items():
        if title in ignore:
            continue
        now = after["windows"].get(title)
        if now is None:
            found.append(f"{title} is gone")
            continue
        keys = ["output", "workspace", "floating"] if allow_desktops else ["desktops", "output", "workspace", "floating"]
        if title not in layout_ignore:
            keys += ["position", "size"]
            if frames:
                keys.append("frame")
        found += [f"{title} {key}: {state[key]} -> {now[key]}" for key in keys if state[key] != now[key]]
    if stacking:
        first = [title for title in before["stacking"] if title not in ignore]
        second = [title for title in after["stacking"] if title not in ignore]
        if first != second:
            found.append(f"stacking {first} -> {second}")
    if not allow_active and before["active"] != after["active"]:
        found.append(f"active workspace {before['active']} -> {after['active']}")
    if not allow_focus and before["focus"] != after["focus"]:
        found.append(f"focus {before['focus']} -> {after['focus']}")
    if not allow_order and before["order"] != after["order"]:
        found.append(f"workspace order {before['order']} -> {after['order']}")
    return found
