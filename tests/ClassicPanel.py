"""Check the fullscreen PLAY panel in four native 640x256 Amiga bitplanes."""

from pathlib import Path
import sys


def rectangle(left, top, width, height):
    for y in range(top, top + height):
        for x in range(left, left + width):
            yield x, y


def panel():
    # Keep these independent of the MUI layout. Text, switch state and
    # dynamic values inside a control can change without moving its frame.
    expected = dict.fromkeys(rectangle(0, 13, 640, 64), 3)

    def bevel(x, y, w, h, recessed=False):
        light, dark = (2, 1) if recessed else (1, 2)
        for i, j in rectangle(x, y, w, h):
            if j == y:
                expected[i, j] = dark if i == x else light
            elif j == y + h - 1:
                expected[i, j] = light if i == x + w - 1 else dark
            elif i < x + 2:
                expected[i, j] = dark
            elif i >= x + w - 2:
                expected[i, j] = light

    def omit(*box):
        for point in rectangle(*box):
            expected.pop(point, None)

    def row(x, y, height, widths):
        for width in widths:
            bevel(x, y, width, height)
            omit(x + 2, y + 1, width - 4, height - 2)
            x += width

    bevel(50, 0, 48, 12)
    bevel(52, 1, 44, 10)
    bevel(0, 13, 640, 64)
    bevel(8, 17, 452, 47, recessed=True)
    for y in range(15, 65, 10):
        row(462, y, 10, [58] * 3)

    row(12, 19, 43, [36])
    for y, h in [(19, 11), (30, 10), (41, 10), (51, 11)]:
        row(48, y, h, [20])
    expected.update(dict.fromkeys(rectangle(48, 40, 20, 1), 0))
    row(68, 19, 10, [18, 18])
    for y in (29, 40, 51):
        row(68, y, 11, [36])

    row(104, 18, 15, [190, 18, 18, 92, 18, 18])
    omit(105, 33, 27, 11)  # VOL
    row(132, 33, 11, [30, 30, 51, 26, 26, 26, 30])
    row(357, 33, 11, [36, 65])
    omit(105, 44, 50, 9)  # CH.MODE
    row(155, 44, 9, [26])
    row(106, 53, 9, [15] * 5)
    row(183, 44, 18, [48])
    row(231, 44, 9, [113, 114])
    row(231, 53, 9, [95, 18, 114])
    row(3, 65, 11, [84, 68, 22, 14, 22, 35])
    for y in (64, 70):
        row(248, y, 6, [7] * 8)
    row(304, 65, 11, [20, 237, 13, 13, 49])
    return expected


def check(path):
    data = path.read_bytes()
    size = 80 * 256
    if len(data) != 4 * size:
        raise ValueError(f"{path} requires four consecutive 20480-byte planes")

    def pen(x, y):
        offset = y * 80 + x // 8
        mask = 128 >> (x % 8)
        return sum(1 << p for p in range(4) if data[p * size + offset] & mask)

    expected = panel()
    errors = [(x, y, value, pen(x, y)) for (x, y), value in expected.items()
              if value != pen(x, y)]
    if errors:
        raise ValueError(f"{path} has {len(errors)} mismatches (x, y, expected, actual) {errors[:5]}")
    for x, width in [(106, 186), (332, 88)]:
        # The native MUI knob can move. Both a knob and an alternating
        # background must be present even at either end of the slider.
        track = [pen(i, j) for i, j in rectangle(x, 19, width, 13)]
        changes = sum(pen(i, j) != pen(i + 1, j) for i, j in rectangle(x, 19, width - 1, 13))
        if 1 not in track or 3 not in track or changes < len(track) // 2:
            raise ValueError(f"{path} has a missing slider handle or track at x={x}")
    print(f"{path} passed {len(expected)} frame and margin pixels and both sliders")


if __name__ == "__main__":
    if len(sys.argv) < 2:
        sys.exit("Usage: python3 tests/ClassicPanel.py PLAY.planes [...]")
    for filename in sys.argv[1:]:
        try:
            check(Path(filename))
        except ValueError as error:
            sys.exit(str(error))
