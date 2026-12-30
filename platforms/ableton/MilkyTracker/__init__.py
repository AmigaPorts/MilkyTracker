"""Read-only local Arrangement loop sender for Ableton Live 12."""

import socket
import struct

from _Framework.ControlSurface import ControlSurface


def create_instance(c_instance):
    return MilkyTracker(c_instance)


class MilkyTracker(ControlSurface):
    def __init__(self, c_instance):
        super().__init__(c_instance)
        self._sender = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self._sender.setblocking(False)
        self._send_range()

    def update_display(self):
        super().update_display()
        self._send_range()

    def _send_range(self):
        # Only send positions. Link owns playback time, tempo and transport.
        song = self.song()
        if not song.is_ableton_link_enabled or not song.is_ableton_link_start_stop_sync_enabled:
            return

        def ticks(beats):
            return min(0xffffffff, max(0, round(beats * 960)))

        data = struct.pack("!4sIII", b"MTL1", ticks(song.start_time),
                           ticks(song.loop_start) if song.loop else 0,
                           ticks(song.loop_length) if song.loop else 0)
        try:
            self._sender.sendto(data, ("127.0.0.1", 20809))
        except OSError:
            # Dropping an update is harmless. The next one is self-contained.
            pass

    def disconnect(self):
        self._sender.close()
        super().disconnect()
