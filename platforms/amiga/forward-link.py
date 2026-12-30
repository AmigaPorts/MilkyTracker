#!/usr/bin/env python3
"""Forward local Ableton Link announcements to FS-UAE's loopback socket.

Run on the same host as a Link application and FS-UAE. Forward discovery
and return the guest's responses to the originating application. The
guest measures the application's clock directly.
"""

import argparse
import select
import socket
import time


def forward(discovery, guest, publisher=None):
    # Give each sender its own return port. A tempo edit belongs only to
    # the peer selected by the guest, even with multiple local applications.
    routes = {}
    try:
        while True:
            now = time.monotonic()
            for source, (route, expires) in list(routes.items()):
                if now >= expires:
                    route.close()
                    del routes[source]
            destinations = {route: source for source, (route, _) in routes.items()}
            sockets = [discovery, *destinations]
            if publisher:
                sockets.append(publisher)
            ready, _, _ = select.select(sockets, [], [], 1.0)
            for sock in ready:
                data, source = sock.recvfrom(513)
                if source[0] != guest[0] or not 20 <= len(data) <= 512 or not data.startswith(b"_asdp_v\x01"):
                    continue
                if sock is publisher:
                    if source == guest and data[8] in (1, 3):
                        publisher.sendto(data, ("224.76.78.75", 20808))
                    elif source != guest and data[8] == 2:
                        publisher.sendto(data, guest)
                    continue
                if sock is not discovery:
                    if source == guest and data[8] in (2, 3):
                        sock.sendto(data, destinations[sock])
                    continue
                if data[8] not in (1, 3) or source == guest:
                    continue
                if publisher and source == publisher.getsockname():
                    continue
                if source in routes:
                    route = routes[source][0]
                elif len(routes) < 32 and data[8] == 1:
                    route = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
                    route.bind((guest[0], 0))
                else:
                    continue
                routes[source] = (route, time.monotonic() + 12)
                route.sendto(data, guest)
    finally:
        for route, _ in routes.values():
            route.close()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", type=int, default=28108,
                        help="MilkyTracker LINKPORT value (default 28108)")
    parser.add_argument("--create", action="store_true",
                        help="enable guest session announcements on loopback using port + 1")
    args = parser.parse_args()
    if not 1024 <= args.port <= 65535 or args.port == 20808:
        parser.error("choose a port from 1024 to 65535 other than 20808")
    if args.create and args.port in (20807, 65535):
        parser.error("session creation also needs the next port")

    local = "127.0.0.1"
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as discovery:
        discovery.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        discovery.bind(("", 20808))
        group = socket.inet_aton("224.76.78.75") + socket.inet_aton(local)
        discovery.setsockopt(socket.IPPROTO_IP, socket.IP_ADD_MEMBERSHIP, group)
        print(f"Forwarding local Link discovery to LINKPORT={args.port}", flush=True)
        if not args.create:
            forward(discovery, (local, args.port))
            return
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as publisher:
            publisher.bind((local, args.port + 1))
            publisher.setsockopt(socket.IPPROTO_IP, socket.IP_MULTICAST_IF, socket.inet_aton(local))
            publisher.setsockopt(socket.IPPROTO_IP, socket.IP_MULTICAST_TTL, 0)
            forward(discovery, (local, args.port), publisher)


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        pass
