"""Check classic fullscreen panels in two or four native 640x256 Amiga bitplanes."""

import argparse
from pathlib import Path
import sys


def rectangle(left, top, width, height):
    for y in range(top, top + height):
        for x in range(left, left + width):
            yield x, y


def edit_letters():
    # Coordinates of the proportional EDIT captions. Do not depend on
    # specific glyph bitmaps, but require every ink column and gap.
    captions = (
        (11, 21, [6, 6, 6, 0, 6, 7, 2]),
        (16, 32, [6, 5, 6, 6, 6, 6, 2]),
        (17, 43, [6, 5, 6, 6, 6, 5, 2]),
        (17, 55, [6, 6, 6, 2]),
        (211, 55, [6, 2, 5, 6, 2]),
    )
    for x, y, widths in captions:
        for width in widths:
            if width:
                yield x, y, width
            x += width + 2


def misc_letters():
    for y, width in ((22, 8), (32, 8), (42, 9)):
        yield 13, y, width, 6
    for x in (231, 239, 247, 255, 263):
        yield x, 21, 6, 5
    yield 270, 21, 2, 5
    yield 231, 32, 7, 5
    yield 240, 32, 6, 5
    yield 248, 32, 2, 5


def volume_letters():
    # Coordinates of the labels on the first bank (tracks 0 through 15).
    for x, widths in ((14, [6, 6, 5]), (43, [6, 5, 5, 6, 6, 2, 6, 5]),
                      (106, [6, 6, 5, 6, 7, 5, 6]), (167, [6, 5]),
                      (188, [6, 6, 6, 5, 6, 6]), (241, [5]), (250, [6]), (260, [4, 5, 2])):
        for w in widths:
            yield x, 21, w, 5
            x += w + 2
    for y, widths in ((30, [7, 6, 6, 6, 5, 6]), (36, [6, 6, 5, 6, 7, 5])):
        x = 183
        for w in widths:
            yield x, y, w, 5
            x += w + 2


def panel(files=False, instr=False, block=False, edit=False, misc=False, volume=False, trans=False, ranges=False, slist=False, notation=False, synth=False):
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

    if ranges:
        row(58, 18, 11, [22] * 16 + [24, 24])
        row(10, 29, 11, [104, 58, 58, 58, 80, 90])
        # RST sits inside the CHORD frame.
        row(431, 30, 9, [25])
        row(10, 40, 11, [104, 58, 58])
        row(288, 40, 11, [14] * 3)
        row(386, 40, 11, [18, 18, 36])
        row(10, 52, 11, [76])
        for x, width in ((117, 28), (172, 28), (348, 12), (370, 12), (386, 28), (424, 28)):
            bevel(x, 52, width, 11, True)
            omit(x + 2, 53, width - 4, 9)
        for x, y, width in ((14, 21, 41), (238, 43, 48), (349, 43, 35),
                            (90, 55, 25), (150, 55, 20), (305, 55, 41),
                            (362, 55, 6), (416, 55, 6)):
            omit(x, y, width, 5)
    elif trans:
        row(70, 18, 11, [50, 52, 50, 56, 54])
        row(380, 18, 11, [34, 44])
        row(178, 29, 11, [28, 20, 20, 28, 44, 44, 48, 48])
        row(12, 40, 11, [34])
        row(66, 40, 11, [20, 20])
        row(251, 40, 11, [132, 22, 22])
        for x, y, width in ((46, 40, 20), (106, 40, 20), (427, 40, 31), (50, 51, 408)):
            bevel(x, y, width, 11, True)
            omit(x + 2, y + 1, width - 4, 9)
        for box in ((22, 21, 46, 5), (339, 21, 39, 5), (15, 33, 39, 5),
                    (142, 32, 33, 5), (138, 43, 111, 5), (15, 54, 33, 5)):
            omit(*box)
    elif volume:
        # The values and selected track change. Require the exact 8 x 2
        # grid of recessed fields and both sets of four raised controls.
        for y in (28, 39, 51):
            for x in range(20, 180 if y != 51 else 40, 20):
                bevel(x, y, 20, 11, True)
                omit(x + 2, y + 1, 16, 9)
        for x in (52, 169):
            bevel(x, 51, 28, 11, True)
            omit(x + 2, 52, 24, 9)
            row(x + 28, 51, 11, [20] * 4)
            # Single and double triangles, two pixels at the tip and
            # six at the base. Include the blank area around the glyphs.
            for k in range(4):
                left = x + 30 + 20 * k
                expected.update(dict.fromkeys(rectangle(left, 52, 16, 9), 3))
                for start in ((2, 8) if k in (0, 3) else (5,)):
                    for y in range(54, 59):
                        width = 6 - 2 * abs(y - 56)
                        first = left + start + (6 - width if k < 2 else 0)
                        expected.update(dict.fromkeys(rectangle(first, y, width, 1), 0))
        for box in volume_letters():
            omit(*box)
        for y, width in enumerate((6, 6, 12, 10, 8, 6, 4, 2), 42):
            expected.update(dict.fromkeys(rectangle(190 - width // 2, y, width, 1), 0))
        for y in (55, 57):
            expected.update(dict.fromkeys(rectangle(43, y, 2, 1), 0))
        expected.update(dict.fromkeys(rectangle(279, 18, 2, 45), 0))
        omit(281, 18, 177, 45)  # decorative area
    elif misc:
        for y in (20, 30, 40):
            row(24, y, 10, [134, 12])
        row(10, 50, 12, [20] * 8)
        row(170, 20, 21, [22])
        row(170, 41, 21, [22])
        row(192, 18, 11, [37])
        for box in misc_letters():
            omit(*box)
        row(274, 18, 11, [32, 32])
        row(192, 29, 11, [37])
        row(252, 29, 11, [43, 43])
        row(192, 40, 11, [57, 54])
        row(192, 51, 11, [76, 35, 35])
        for y in (18, 29, 40, 51):
            row(340, y, 12 if y == 51 else 11, [118])
    elif edit:
        for x, y, width in edit_letters():
            omit(x, y, width, 5)
        row(58, 18, 11, [22] * 16 + [24, 24])
        row(68, 29, 11, [73, 65, 36])
        row(68, 40, 12, [17] * 9)
        row(45, 52, 11, [23] * 7)
        row(242, 29, 23, [34])
        bevel(276, 29, 13, 12, True)
        omit(278, 30, 9, 10)
        row(302, 29, 12, [76])
        omit(289, 29, 13, 12)
        row(276, 41, 11, [20, 20, 31, 31])
        row(242, 52, 11, [46, 54, 36])
        row(378, 29, 10, [80])
        expected.update(dict.fromkeys(rectangle(378, 39, 80, 12), 0))
        row(380, 40, 10, [76])
        row(378, 51, 12, [44, 36])
    elif block:
        for y in (18, 29):
            omit(10, y, 30, 11)
            row(40, y, 11, [48] * 4)
            row(234, y, 11, [54])
        omit(288, 18, 38, 11)
        row(326, 18, 11, [33] * 4)
        omit(288, 29, 46, 11)
        bevel(334, 29, 44, 11, True)
        omit(336, 30, 40, 9)
        row(378, 29, 11, [20] * 4)
        # The single length arrows grow by two pixels per scanline.
        # Each half of a double arrow grows by one.
        for button in range(4):
            for y in range(31, 38):
                for x in range(8):
                    dx = x if button % 2 == 0 else 7 - x
                    inset = abs(y - 34)
                    inside = dx >= 2 * inset if button < 2 else dx % 4 >= inset
                    expected[384 + 20 * button + x, y] = 0 if inside else 3
        row(10, 41, 11, [78])
        bevel(88, 41, 24, 11, True)
        omit(90, 42, 20, 9)
        row(112, 41, 11, [78, 50, 50, 70] + [14] * 7)
        row(10, 52, 11, [65, 25, 65, 25, 90, 90, 44, 44])
    elif instr:
        # MilkyTracker reserves the last 60 pixels of the v4 name field
        # for the per-instrument MIDI button in both backends.
        row(12, 18, 10, [20, 280, 60])
        expected[13, 18] = 2
        row(12, 28, 11, [31, 31, 31, 31, 22])
        row(12, 39, 11, [44, 102])
        for x, width in [(158, 84), (242, 76)]:
            bevel(x, 28, width, 22)
            omit(x + 2, 29, width - 4, 7)
            bevel(x + 6, 36, width - 48, 11, recessed=True)
            omit(x + 8, 37, width - 52, 9)
            row(x + width - 42, 36, 11, [18, 18])
        for y in (28, 39):
            omit(318, y, 26, 11)
            bevel(344, y, 28, 11, recessed=True)
            omit(346, y + 1, 24, 9)
        omit(372, 18, 32, 32)
        row(404, 18, 10, [52])
        for y in (28, 39):
            row(404, y, 11, [52])
        omit(10, 50, 37, 13)
        row(47, 50, 13, [50] * 3)
        omit(197, 50, 37, 13)
        row(234, 50, 13, [50, 138, 18, 18])
    elif files:
        bevel(10, 18, 90, 45)
        omit(12, 19, 86, 7)
        for y in range(26, 62, 9):
            row(12, y, 9, [86])
        for y in (18, 29):
            row(100, y, 11, [34, 94, 94])
        row(322, 18, 22, [35])
        bevel(357, 18, 101, 22)
        omit(359, 20, 31, 18)
        for y in (20, 29):
            row(390, y, 9, [33, 33])
        for y in (41, 52):
            omit(100, y, 34, 11)
            row(134, y, 11, [324])

        expected.update(dict.fromkeys(rectangle(0, 77, 640, 120), 3))
        bevel(0, 77, 640, 120)
        omit(8, 80, 424, 8)
        row(6, 88, 106, [428])
        row(454, 88, 106, [164])
        for x in (434, 618):
            row(x, 88, 86, [20])
            row(x, 174, 10, [20])
            row(x, 184, 10, [20])
    else:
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
    if slist:
        expected.update(dict.fromkeys(rectangle(0, 77, 640, 120), 3))
        bevel(0, 77, 640, 120)
        bevel(10, 78, 620, 11, recessed=True)
        omit(12, 79, 616, 9)
        for x in (10, 350):
            bevel(x, 90, 260, 106, recessed=True)
            omit(x + 2, 91, 256, 104)
            for y, h in ((90, 86), (176, 10), (186, 10)):
                row(x + 260, y, h, [20])
        for y in (90, 109, 128, 169):
            omit(290, y, 60, 5)
        for y in (96, 115, 175):
            row(290, y, 11, [30, 30])
        for y in (134, 145, 156):
            row(290, y, 11, [60])
    if synth:
        # Hunk 9+$10fc hit records omit two horizontal pixels and one
        # vertical pixel per side. The two COPY bevels meet at x=321.
        bevel(0, 77, 640, 120)
        for x in (12, 370):
            bevel(x, 78, 260, 66, recessed=True)
        for y, widths in ((78, [49, 49]), (89, [98]), (100, [48, 50]),
                          (111, [48, 50]), (122, [98]), (133, [98]),
                          (144, [44, 38, 34])):
            row(272, y, 11, widths)
        for x, y, w, h in ((31, 144, 32, 11), (63, 144, 24, 11),
                           (139, 144, 28, 11), (198, 144, 32, 11),
                           (394, 146, 28, 50), (423, 146, 20, 50),
                           (444, 146, 36, 50), (481, 146, 36, 50),
                           (539, 167, 32, 11), (539, 185, 32, 11)):
            bevel(x, y, w, h, recessed=True)
        for x in (87, 230):
            row(x, 144, 11, [20, 20])
        for y in (155, 166):
            row(38, y, 11, [42, 42])
        row(152, 155, 11, [32, 40, 46, 30, 30, 30, 14, 14])
        row(194, 166, 11, [50, 56])
        row(108, 177, 20, [14, 14, 14])
        for y in (177, 187):
            row(69, y, 10, [39])
            row(150, y, 10, [40] * 4)
        for y in (174, 185):
            row(346, y, 11, [20, 20])
        row(530, 146, 11, [32, 32, 36])
        for y in (167, 185):
            row(571, y, 11, [20, 20])
    if notation:
        # The staff is dynamic. The control image begins independently
        # at y=153. Each duration bank has one continuous black frame.
        expected.update(dict.fromkeys(rectangle(0, 153, 640, 44), 3))
        for y in (153, 164, 175):
            row(11, y, 11, [50, 50])
            row(376, y, 11, [16] * 16)
            omit(276, y + 3, 100, 5)
        for x, w in ((115, 76), (194, 63)):
            expected.update(dict.fromkeys(rectangle(x, 154, w, 18), 0))
            omit(x + 2, 155, w - 4, 16)
        row(115, 172, 11, [28, 29])
        for x, w in ((194, 30), (235, 22)):
            bevel(x, 172, w, 11, recessed=True)
            omit(x + 2, 173, w - 4, 9)
        omit(172, 175, 22, 5)
        omit(224, 175, 11, 5)
        for x, w in ((38, 20), (63, 20), (192, 36), (472, 16)):
            bevel(x, 186, w, 11, recessed=True)
            omit(x + 2, 187, w - 4, 9)
        for x, w in ((9, 29), (58, 5), (112, 29), (178, 14), (265, 37), (440, 32), (552, 24)):
            omit(x, 189, w, 5)
        row(83, 186, 11, [28])
        row(141, 186, 11, [37])
        row(231, 186, 11, [34])
        row(302, 186, 11, [16] * 5 + [26, 32])
        row(488, 186, 11, [16] * 4)
        row(576, 186, 11, [28, 28])
    return expected


def check(path, files=False, instr=False, block=False, edit=False, misc=False, volume=False, trans=False, ranges=False, slist=False, notation=False, window_score=False, synth=False):
    data = path.read_bytes()
    size = 80 * 256
    if len(data) not in (2 * size, 4 * size):
        raise ValueError(f"{path} requires two or four consecutive 20480-byte planes")
    depth = len(data) // size

    def pen(x, y):
        offset = y * 80 + x // 8
        mask = 128 >> (x % 8)
        return sum(1 << p for p in range(depth) if data[p * size + offset] & mask)

    if window_score:
        # Four-colour 640x256 Workbench with the horizontal scrollbar at
        # its right limit. The editor origin is (-39,22). Leave out the
        # clipped edges and toolbar, which changes during playback.
        if depth != 2:
            raise ValueError(f"{path} requires a four-colour Workbench capture")
        pens = (1, 0, 3, 0)
        expected = {(x - 39, y + 22): pens[value]
                    for (x, y), value in panel(notation=True).items()
                    if 62 <= x < 638 and 153 <= y < 195}
    else:
        expected = panel(files, instr, block, edit, misc, volume, trans, ranges, slist, notation, synth)
    errors = [(x, y, value, pen(x, y)) for (x, y), value in expected.items()
              if value != pen(x, y)]
    if errors:
        raise ValueError(f"{path} has {len(errors)} mismatches (x, y, expected, actual) {errors[:5]}")
    if synth:
        # The numeric string gadgets can disappear inside a correctly
        # sized native bevel. Only expect LEN for an editable left wave.
        def has_ink(x, width):
            return any(pen(i, j) == 0 for i in range(x, x + width) for j in range(146, 154))
        if has_ink(65, 20) and not has_ink(37, 24):
            raise ValueError(f"{path} missing synth WF number")
        if any(pen(14, j) & 4 for j in range(79, 143)) and not has_ink(204, 24):
            raise ValueError(f"{path} missing synth LEN value")
    if notation or window_score:
        for y in (95, 99, 103, 107, 111, 119, 123, 127, 131, 135):
            if window_score:
                line = [pen(x, y + 22) for x in range(25, 585)]
            else:
                line = [pen(x, y) for x in range(12, 628)]
            if line.count(1 if window_score else 0) < len(line) - 56 or max(line) > 3:
                raise ValueError(f"{path} missing staff or bad cursor palette at y={y}")
        if window_score:
            print(f"{path} passed {len(expected)} Workbench notation pixels and both staves")
            return
    if files or slist:
        for x in ((434, 618) if files else (270, 610)):
            y = 174 if files else 176
            for j in range(6):
                for i in range(16):
                    for row, radius in ((y + 2 + j, j + 1), (y + 12 + j, 6 - j)):
                        if (pen(x + 2 + i, row) == 0) != (8 - radius <= i < 8 + radius):
                            raise ValueError(f"{path} incorrect list arrow at {x},{row}")
    if slist:
        # Measure the ink separately from the native frames. In particular
        # the two arrow captions have unequal leading and trailing space.
        for x, y, w, left, width in (
                (290, 90, 60, 304, 31), (290, 109, 60, 311, 18),
                (290, 128, 60, 309, 23), (290, 169, 60, 293, 53),
                (292, 99, 26, 294, 22), (322, 99, 26, 325, 20),
                (292, 118, 26, 294, 22), (322, 118, 26, 325, 20),
                (292, 137, 56, 294, 52), (292, 148, 56, 295, 49),
                (292, 159, 56, 298, 42), (292, 178, 26, 293, 23),
                (322, 178, 26, 325, 21)):
            ink = [(i, j) for i, j in rectangle(x, y, w, 5) if pen(i, j) == 0]
            if not ink or any((min(axis), max(axis)) != bounds for axis, bounds in
                              zip(zip(*ink), ((left, left + width - 1), (y, y + 4)))):
                raise ValueError(f"{path} incorrect SLIST label bounds at {x},{y}")
    if trans:
        # The annotation, numeric fields and scope toggles are dynamic.
        # The six static captions must occupy their full original bounds.
        for x, y, width in ((22, 21, 46), (339, 21, 39), (15, 33, 39),
                            (142, 32, 33), (138, 43, 111), (15, 54, 33)):
            for i in (x, x + width - 1):
                if not any(pen(i, j) == 0 for j in range(y, y + 5)):
                    raise ValueError(f"{path} missing TRANS caption at column {i}, row {y}")
    if edit:
        for x, y, width in edit_letters():
            for i in range(x, x + width):
                if not any(pen(i, j) == 0 for j in range(y, y + 5)):
                    raise ValueError(f"{path} missing EDIT caption ink at column {i}, row {y}")
    if misc or volume:
        page = "VOL" if volume else "MISC"
        for x, y, width, height in (volume_letters() if volume else misc_letters()):
            for i in range(x, x + width):
                if not any(pen(i, j) == 0 for j in range(y, y + height)):
                    raise ValueError(f"{path} missing {page} caption ink at column {i}, row {y}")
    if ranges:
        for x, y, width in ((14, 21, 41), (238, 43, 48), (349, 43, 35),
                            (90, 55, 25), (150, 55, 20), (305, 55, 41)):
            for i in (x, x + width - 1):
                if not any(pen(i, j) == 0 for j in range(y, y + 5)):
                    raise ValueError(f"{path} missing RANGE caption at column {i}, row {y}")
        print(f"{path} passed {len(expected)} RANGE layout pixels")
        return
    if files or block or edit or volume:
        page = "FILES" if files else "BLOCK" if block else "VOL" if volume else "EDIT"
        print(f"{path} passed {len(expected)} {page} layout pixels")
        return
    tracks = [(286, 51, 134, 11)] if instr else [(106, 19, 186, 13), (332, 19, 88, 13)]
    if trans:
        tracks = [(253, 41, 128, 9)]
    if misc:
        tracks = [(26, y, 130, 8) for y in (21, 31, 41)]
    for x, y, width, height in tracks:
        # The native MUI knob can move. Both a knob and an alternating
        # background must be present even at either end of the slider.
        track = [pen(i, j) for i, j in rectangle(x, y, width, height)]
        changes = sum(pen(i, j) != pen(i + 1, j) for i, j in rectangle(x, y, width - 1, height))
        if 1 not in track or 3 not in track or changes < len(track) // 2:
            raise ValueError(f"{path} has a missing slider handle or track at x={x}")
    print(f"{path} passed {len(expected)} frame and margin pixels and {len(tracks)} slider(s)")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    page = parser.add_mutually_exclusive_group()
    page.add_argument("--synth", action="store_true", help="check the live synth panel below PLAY")
    page.add_argument("--window-score", action="store_true", help="check notation on 640x256 four-colour Workbench scrolled fully right")
    page.add_argument("--notation", action="store_true", help="check the notation panel below PLAY")
    page.add_argument("--slist", action="store_true", help="check SLIST below PLAY")
    page.add_argument("--range", dest="ranges", action="store_true", help="check the RANGE page instead of PLAY")
    page.add_argument("--trans", action="store_true", help="check the TRANS page instead of PLAY")
    page.add_argument("--volume", action="store_true", help="check the VOL page instead of PLAY")
    page.add_argument("--misc", action="store_true", help="check the MISC page instead of PLAY")
    page.add_argument("--edit", action="store_true", help="check the EDIT page instead of PLAY")
    page.add_argument("--block", action="store_true", help="check the BLOCK page instead of PLAY")
    page.add_argument("--instr", action="store_true", help="check the INSTR page instead of PLAY")
    page.add_argument("--files", action="store_true", help="check the FILES page instead of PLAY")
    parser.add_argument("planes", type=Path, nargs="+")
    args = parser.parse_args()
    for path in args.planes:
        try:
            check(path, args.files, args.instr, args.block, args.edit, args.misc, args.volume, args.trans, args.ranges, args.slist, args.notation, args.window_score, args.synth)
        except ValueError as error:
            sys.exit(str(error))
