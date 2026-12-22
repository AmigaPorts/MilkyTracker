#!/usr/bin/env python3
"""Forward local Ableton Link announcements to FS-UAE's loopback socket.

Run on the same host as a Link application and FS-UAE. Only the discovery
packets are forwarded. The guest measures the application's clock directly.
"""

import argparse
import socket


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", type=int, default=28108,
                        help="MilkyTracker LINKPORT value (default 28108)")
    args = parser.parse_args()
    if not 1024 <= args.port <= 65535 or args.port == 20808:
        parser.error("choose a port from 1024 to 65535 other than 20808")

    local = "127.0.0.1"
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as discovery, \
            socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as output:
        discovery.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        discovery.bind(("", 20808))
        group = socket.inet_aton("224.76.78.75") + socket.inet_aton(local)
        discovery.setsockopt(socket.IPPROTO_IP, socket.IP_ADD_MEMBERSHIP, group)
        output.bind((local, 0))
        print(f"Forwarding local Link discovery to LINKPORT={args.port}", flush=True)
        while True:
            data, source = discovery.recvfrom(513)
            if source[0] == local and 20 <= len(data) <= 512 and data.startswith(b"_asdp_v\x01"):
                output.sendto(data, (local, args.port))


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        pass
