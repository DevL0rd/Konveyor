import numpy as np

COLORS = {
    "A": (200, 0, 0),
    "B": (0, 200, 0),
    "C": (200, 0, 200),
    "D": (200, 200, 0),
    "E": (0, 200, 200),
    "F": (200, 100, 0),
    "G": (100, 0, 200),
    "H": (90, 140, 40),
    "P": (200, 100, 140),
}
MATCH = 22
MIN_AREA = 12
SHADE_MATCH = 0.12
SHADE_CHROMA = 60


def pixels(image):
    return np.asarray(image.convert("RGB"), dtype=np.int16)


def colour_mask(array, rgb, tolerance=MATCH):
    return np.abs(array - np.array(rgb, dtype=np.int16)).max(axis=2) <= tolerance


def window_masks(array):
    return {title: colour_mask(array, rgb) for title, rgb in COLORS.items()}


def chroma_shape(array):
    low = array.min(axis=-1, keepdims=True)
    span = array.max(axis=-1, keepdims=True) - low
    return (array - low) / np.maximum(span, 1), span[..., 0]


def shaded_window_masks(array):
    shape, span = chroma_shape(array.astype(np.float32))
    strong = span >= SHADE_CHROMA
    references = {title: chroma_shape(np.array(rgb, dtype=np.float32))[0] for title, rgb in COLORS.items()}
    return {title: strong & (np.abs(shape - reference).max(axis=2) <= SHADE_MATCH) for title, reference in references.items()}


def dilate(mask, radius):
    grown = mask
    for axis in (0, 1):
        result = grown.copy()
        for shift in range(1, radius + 1):
            result |= np.roll(grown, shift, axis)
            result |= np.roll(grown, -shift, axis)
        grown = result
    return grown


def all_windows(array, radius):
    union = np.zeros(array.shape[:2], dtype=bool)
    for mask in window_masks(array).values():
        union |= mask
    return dilate(union, radius)


def span(counts, share):
    indices = np.flatnonzero(counts >= counts.max() * share)
    return int(indices[0]), int(indices[-1]) + 1


def blob(mask, region, share=0.5):
    left, top, right, bottom = (int(value) for value in region)
    part = mask[max(top, 0) : bottom, max(left, 0) : right]
    if int(part.sum()) < MIN_AREA:
        return None
    first, last = span(part.sum(axis=0), share)
    upper, lower = span(part.sum(axis=1), share)
    return (max(left, 0) + first, max(top, 0) + upper, last - first, lower - upper)


def area(mask, region):
    left, top, right, bottom = (int(value) for value in region)
    return int(mask[max(top, 0) : bottom, max(left, 0) : right].sum())


def edges(rect):
    return (rect[0], rect[1], rect[0] + rect[2], rect[1] + rect[3])


def edge_gap(first, second):
    return max(abs(a - b) for a, b in zip(edges(first), edges(second)))


def intersect(first, second):
    left, top = max(first[0], second[0]), max(first[1], second[1])
    right, bottom = min(first[0] + first[2], second[0] + second[2]), min(first[1] + first[3], second[1] + second[3])
    return (left, top, right - left, bottom - top) if right > left and bottom > top else None


def inside(rect, bounds, slack):
    return rect[0] >= bounds[0] - slack and rect[1] >= bounds[1] - slack and rect[0] + rect[2] <= bounds[0] + bounds[2] + slack and rect[1] + rect[3] <= bounds[1] + bounds[3] + slack


def region_of(rect):
    return (rect[0], rect[1], rect[0] + rect[2], rect[1] + rect[3])


def deviation(array, expected, exclude, region, tolerance):
    left, top, right, bottom = (int(value) for value in region)
    keep = ~exclude[top:bottom, left:right]
    difference = np.abs(array[top:bottom, left:right] - expected[top:bottom, left:right]).max(axis=2) > tolerance
    return float((difference & keep).sum()) / max(int(keep.sum()), 1)


def dimmed(reference, dim):
    return reference * (1.0 - dim)


def dense_rect(mask, region, share=0.55):
    left, top, right, bottom = (int(value) for value in region)
    part = mask[top:bottom, left:right]
    if not part.any():
        return None
    first, last = span(part.sum(axis=0), share)
    upper, lower = span(part.sum(axis=1), share)
    return (left + first, top + upper, last - first, lower - upper)


def changed(first, second, threshold=24):
    return np.abs(first - second).max(axis=2) > threshold
