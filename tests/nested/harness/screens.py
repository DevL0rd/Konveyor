from kwinsession import for_window, run_script


def outputs():
    printed = run_script('for (const o of workspace.screens) { const g = o.geometry; print("MARK|" + o.name + "|" + g.x + "|" + g.width); }')
    result = {}
    for line in printed:
        name, x, width = line.split("|")
        result[name] = (float(x), float(width))
    return result


def kwin_output(title):
    printed = run_script(for_window(title, 'print("MARK|" + (w.output ? w.output.name : "none"));'))
    return printed[0] if printed else None
