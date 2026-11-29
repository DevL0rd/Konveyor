import re
from pathlib import Path

DEFAULT = Path(__file__).resolve().parents[3] / "data" / "default-config.kdl"
STYLE_LINES = re.compile(r'\n[ \t]*(?:active|inactive|urgent)-style "[^"]*"')


def default_text():
    return DEFAULT.read_text()


def plain_ring_config():
    text = default_text()
    plain = STYLE_LINES.sub("", text)
    if plain == text:
        raise RuntimeError("the default config has no focus-ring style lines to remove")
    return plain


def number(key, text=None):
    match = re.search(rf"^[ \t]*{re.escape(key)}[ \t]+([0-9.]+)", default_text() if text is None else text, re.MULTILINE)
    if match is None:
        raise RuntimeError(f"the default config has no {key}")
    return float(match.group(1))
