#!/usr/bin/env python3
"""Measure the horizontal margins of a message list from a UI screenshot.

The viewer keeps both margins equal: the delegate is centred with a fixed gap on
each side of the message list.  This script checks that invariant on a screenshot
produced by ``msgui_smoke --screenshot``:

    pane edge  <->  leftmost avatar (incoming rows)        left margin
    rightmost avatar (outgoing rows)  <->  pane edge       right margin

The chat pane is the white region right of the tinted conversation list; the
right boundary is the window card edge.  Pass ``--dpr`` to report logical pixels
(the smoke window renders at the monitor scale, e.g. 1.75).

Exit code 0 when |left - right| <= tolerance, 1 otherwise.
"""

import argparse
import sys

try:
    from PIL import Image
except ImportError:  # pragma: no cover - environment guard
    print("FAIL: Pillow is required (pip install pillow)", file=sys.stderr)
    sys.exit(1)

WHITE_LEVEL = 250


def differs(a, b, threshold):
    return max(abs(a[i] - b[i]) for i in range(3)) > threshold


def modal_color(pixels, height, x, top, bottom, step=5):
    """Dominant colour of one column; text and avatars are a minority of rows."""
    counts = {}
    for y in range(top, bottom, step):
        pixel = pixels[x, y]
        key = (pixel[0] // 4, pixel[1] // 4, pixel[2] // 4)
        counts[key] = counts.get(key, 0) + 1
    key = max(counts, key=counts.get)
    return (key[0] * 4, key[1] * 4, key[2] * 4)


def is_white(color):
    return all(channel >= WHITE_LEVEL for channel in color)


def find_pane_edges(pixels, width, height):
    """Return (left, right) of the chat pane in physical pixels."""
    top = int(height * 0.03)
    bottom = int(height * 0.97)

    def white(x):
        return is_white(modal_color(pixels, height, x, top, bottom))

    pane_left = None
    for x in range(int(width * 0.2), int(width * 0.6)):
        if white(x) and not white(x - 8):
            pane_left = x
            break
    if pane_left is None:
        return None, None

    # The card edge is the rightmost white column followed by the window shadow
    # (or by the backdrop when the window is not rendered on a white surface).
    pane_right = None
    for x in range(width - 1, pane_left + 50, -1):
        if not white(x):
            continue
        shadowed = sum(1 for offset in range(1, 13)
                       if x + offset < width and not white(x + offset))
        if shadowed >= 8:
            pane_right = x
            break
    return pane_left, pane_right


def find_content_bottom(pixels, width, height, left, right):
    """Lowest row of the window card; the area below it is backdrop/shadow."""
    for y in range(height - 1, max(left, height - 400), -1):
        samples = 0
        light = 0
        for x in range(left, right, 8):
            samples += 1
            pixel = pixels[x, y]
            if all(channel >= 200 for channel in pixel):
                light += 1
        if samples and light / samples >= 0.85:
            return y
    return height - 1


def content_extents(pixels, width, height, left, right, top, bottom, threshold):
    """Robust left/right content boundaries inside the message area.

    Each row contributes its own leftmost/rightmost strong pixel; the outer
    percentiles are used so window shadows, scrollbars and rounded corners
    cannot move the result.  Rows without real content are ignored.
    """
    row_minima = []
    row_maxima = []
    for y in range(top, bottom):
        strong = [x for x in range(left, right)
                  if differs(pixels[x, y], (255, 255, 255), threshold)]
        if len(strong) < 2:
            continue
        row_minima.append(strong[0])
        row_maxima.append(strong[-1])
    if not row_minima:
        return None, None

    def percentile(values, fraction):
        ordered = sorted(values)
        index = min(len(ordered) - 1, max(0, int(round(fraction * (len(ordered) - 1)))))
        return ordered[index]

    return percentile(row_minima, 0.03), percentile(row_maxima, 0.97)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("image", type=str, help="PNG produced by msgui_smoke --screenshot")
    parser.add_argument("--dpr", type=float, default=None, help="device pixel ratio used for logical sizes")
    parser.add_argument("--pane-left", type=int, default=None, help="chat pane left edge (physical px)")
    parser.add_argument("--pane-right", type=int, default=None, help="card right edge (physical px)")
    parser.add_argument("--top-ratio", type=float, default=0.18,
                        help="skip this fraction of the image height (header/title bar)")
    parser.add_argument("--threshold", type=int, default=55, help="colour distance treated as content")
    parser.add_argument("--tolerance", type=float, default=1.0,
                        help="allowed |left-right| difference in logical px")
    args = parser.parse_args()

    image = Image.open(args.image).convert("RGB")
    pixels = image.load()
    width, height = image.size

    pane_left = args.pane_left
    pane_right = args.pane_right
    if pane_left is None or pane_right is None:
        detected_left, detected_right = find_pane_edges(pixels, width, height)
        pane_left = pane_left if pane_left is not None else detected_left
        pane_right = pane_right if pane_right is not None else detected_right
    if pane_left is None or pane_right is None:
        print("FAIL: cannot locate the chat pane; pass --pane-left/--pane-right", file=sys.stderr)
        return 1

    top = int(height * args.top_ratio)
    bottom = find_content_bottom(pixels, width, height, pane_left + 8, pane_right - 8)
    # Inset the pane edges: the chat pane draws a 1px border that is not content.
    min_x, max_x = content_extents(pixels, width, height, pane_left + 8, pane_right - 8,
                                   top, bottom, args.threshold)
    if min_x is None or max_x is None:
        print("FAIL: no message content found between x={} and x={}".format(pane_left, pane_right),
              file=sys.stderr)
        return 1

    left_margin = min_x - pane_left
    right_margin = pane_right - max_x
    scale = args.dpr if args.dpr else 1.0

    print("image={} size={}x{} pane=[{},{}] content=[{},{}]".format(
        args.image, width, height, pane_left, pane_right, min_x, max_x))
    print("left_margin={}px ({:.1f} logical)".format(left_margin, left_margin / scale))
    print("right_margin={}px ({:.1f} logical)".format(right_margin, right_margin / scale))
    print("difference={:.1f} logical px".format(abs(left_margin - right_margin) / scale))

    if abs(left_margin - right_margin) / scale > args.tolerance:
        print("FAIL: margins differ by more than {} logical px".format(args.tolerance), file=sys.stderr)
        return 1
    print("OK: margins are balanced")
    return 0


if __name__ == "__main__":
    sys.exit(main())
