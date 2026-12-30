"""Write the gallery's four-channel scope calibration fixture to a new scope.mod."""

import math
import argparse
from pathlib import Path
import struct


def cycle(function):
    return bytes(int(62 * function(i / 64)) & 255 for i in range(64))


parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--channels", type=int, choices=range(4, 9), default=4)
channels = parser.parse_args().channels

signals = [
    (b"Sine", 428, cycle(lambda x: math.sin(2 * math.pi * x))),
    (b"Triangle", 339, cycle(lambda x: 4 * abs(x - .5) - 1)),
    (b"Pulse", 285, cycle(lambda x: 1 if x < .5 else -1)),
    (b"Saw", 214, cycle(lambda x: 2 * x - 1)),
]
data = bytearray(1084 + 256 * channels)
data[:20] = b"Scope test".ljust(20, b"\0")
data[950] = 1
data[1080:1084] = b"M.K." if channels == 4 else f"{channels}CHN".encode()
for channel, (name, period, samples) in enumerate(signals):
    # One looped waveform per channel. Stagger the triggers and volume steps.
    struct.pack_into(">22sHBBHH", data, 20 + 30 * channel, name, 32, 0, 28, 0, 32)
    for row in range(channel, 64, 4 + channel):
        struct.pack_into(">HBB", data, 1084 + (row * channels + channel) * 4,
                         period, (channel + 1) << 4 | 12, 16 + (row % 4) * 6)
    data.extend(samples)

# The second bank uses the same signals to test all Paula pair combinations.
for row in range(64):
    start = 1084 + row * channels * 4
    data[start + 16:start + channels * 4] = data[start:start + (channels - 4) * 4]

with Path("scope.mod").open("xb") as output:
    output.write(data)
