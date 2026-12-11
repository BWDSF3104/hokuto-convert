#!/usr/bin/env python3
"""NAT traversal mediator: rendezvous + relay forwarding.

Mechanism code only. Hosting / operations / cost / exposure decisions are NOT
made here - see docs/ai/reference/nat-traversal-design.md (proposals section).
Run locally for verification (loopback or .114); a public deployment needs a
user decision first.

Protocol (UDP, text):
  client -> control port:  JOIN <room> <seat> <ggpo_local_port>
  control -> client:       NAT_WAIT <room> <seat>
                           NAT_OK <room> <seat> <self_ip> <self_port>
                                    <peer_ip> <peer_port> <peer_ggpo_port>
                                    <relay_ip> <relay_port>
The ggpo_local_port reported in JOIN is echoed back as the peer's punch-target
port (works when NATs preserve port numbers; on mismatch the client's sync
times out and falls back to the relay). GGPO validates that received packets
come from its configured peer address (udp_proto.cpp HandlesMsg), so relay
forwarding is transparent only while both sides configure the relay as peer -
the relay forwards from its own room socket, which is exactly that address.
Relay: per-room UDP port assigned from the pool; the first two source endpoints
seen on that port are paired and packets are forwarded bidirectionally. A
re-JOIN after both seats were present clears the relay pairing (retry support;
GGPO traffic is not running during the JOIN phase).

Usage:
  python nat_server.py --control-port 47600 --relay-base 47700 --relay-count 64
"""
import argparse
import socket
import sys
import threading
import time


def log(msg: str) -> None:
    print(f"[nat-server {time.strftime('%H:%M:%S')}] {msg}", flush=True)


class Room:
    def __init__(self, room_id: str):
        self.id = room_id
        self.seats = {}            # seat -> (ip, port, ggpo_port) observed
        self.addrs = {}            # seat -> client control addr (reply target)
        self.relay_port = None
        self.relay_sock = None
        self.relay_endpoints = []  # shared with the forwarding thread (<= 2)
        self.lock = threading.Lock()


class NatServer:
    def __init__(self, control_port: int, relay_base: int, relay_count: int):
        self.control_port = control_port
        self.relay_base = relay_base
        self.relay_count = relay_count
        self.rooms = {}            # room_id -> Room (control thread only)
        self.used_relay_ports = set()
        self.control = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.control.bind(("0.0.0.0", control_port))

    def _get_room(self, room_id: str) -> Room:
        room = self.rooms.get(room_id)
        if room is None:
            room = Room(room_id)
            self.rooms[room_id] = room
        return room

    def _outbound_ip(self, client_addr) -> str:
        # The IP this host uses to reach the client (what the client should use
        # as relay_ip). getsockname() on a 0.0.0.0 bind would return 0.0.0.0.
        probe = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        try:
            probe.connect(client_addr)
            return probe.getsockname()[0]
        except OSError:
            return "127.0.0.1"
        finally:
            probe.close()

    def _assign_relay_port(self, room: Room) -> None:
        for port in range(self.relay_base, self.relay_base + self.relay_count):
            if port in self.used_relay_ports:
                continue
            sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
            sock.bind(("0.0.0.0", port))
            room.relay_port = port
            room.relay_sock = sock
            room.relay_endpoints = []
            self.used_relay_ports.add(port)
            log(f"room={room.id} relay port {port} bound")
            threading.Thread(target=self._relay_forward, args=(room,),
                             daemon=True).start()
            return
        raise RuntimeError("relay port pool exhausted")

    def _relay_forward(self, room: Room) -> None:
        endpoints = room.relay_endpoints
        sock = room.relay_sock
        while True:
            try:
                data, addr = sock.recvfrom(4096)
            except ConnectionResetError:
                # Windows: sendto to a departed endpoint queues an ICMP
                # port-unreachable; the next recvfrom raises WSAECONNRESET.
                # Transient artifact - keep forwarding (fix 2026-12-11).
                continue
            except OSError:
                return
            if addr in endpoints:
                if len(endpoints) == 2:
                    other = endpoints[1] if endpoints[0] == addr else endpoints[0]
                    try:
                        sock.sendto(data, other)
                    except OSError:
                        return
                continue
            if len(endpoints) >= 2:
                log(f"room={room.id} relay ignoring 3rd endpoint {addr}")
                continue
            endpoints.append(addr)
            log(f"room={room.id} relay endpoint {addr} registered ({len(endpoints)}/2)")

    def _handle_join(self, data: bytes, addr) -> None:
        parts = data.decode("ascii", errors="replace").split()
        if len(parts) != 4 or parts[0] != "JOIN":
            return
        _, room_id, seat_s, ggpo_s = parts
        try:
            seat = int(seat_s)
            ggpo_port = int(ggpo_s)
        except ValueError:
            return
        room = self._get_room(room_id)
        with room.lock:
            room.seats[seat] = (addr[0], addr[1], ggpo_port)
            room.addrs[seat] = addr
            both = 1 in room.seats and 2 in room.seats
            if both and room.relay_sock is None:
                self._assign_relay_port(room)
            elif both:
                # Retry support: a re-JOIN clears the relay pairing so
                # restarted clients (new public endpoints) can re-pair.
                room.relay_endpoints.clear()
                log(f"room={room_id} relay endpoints cleared on re-JOIN")
            relay_ip = self._outbound_ip(addr)
            for s, s_addr in list(room.addrs.items()):
                peer_seat = 2 if s == 1 else 1
                if both:
                    peer_ip, peer_port, peer_ggpo = room.seats[peer_seat]
                    self_ip, self_port = room.addrs[s]
                    msg = (f"NAT_OK {room_id} {s} {self_ip} {self_port} "
                           f"{peer_ip} {peer_port} {peer_ggpo} "
                           f"{relay_ip} {room.relay_port}")
                else:
                    msg = f"NAT_WAIT {room_id} {s}"
                try:
                    self.control.sendto(msg.encode("ascii"), s_addr)
                except OSError as exc:
                    log(f"sendto {s_addr} failed: {exc}")
            log(f"room={room_id} seat={seat} from {addr} ggpo_port={ggpo_port} "
                f"(seats={sorted(room.seats.keys())})")

    def serve_forever(self) -> None:
        log(f"control port {self.control.getsockname()[1]} "
            f"relay pool {self.relay_base}-{self.relay_base + self.relay_count - 1}")
        while True:
            try:
                data, addr = self.control.recvfrom(2048)
            except KeyboardInterrupt:
                return
            except ConnectionResetError:
                # Windows: after sendto NAT_OK/NAT_WAIT to a client that
                # already left (e.g. gave up after NAT_WAIT), the queued ICMP
                # port-unreachable raises WSAECONNRESET on the next recvfrom.
                # Not fatal - keep serving (crash found 2026-12-11, bogus
                # server test; fixed in mechanism per user directive).
                continue
            except OSError as exc:
                log(f"control recvfrom failed: {exc}")
                return
            self._handle_join(data, addr)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--control-port", type=int, default=47600)
    parser.add_argument("--relay-base", type=int, default=47700)
    parser.add_argument("--relay-count", type=int, default=64)
    args = parser.parse_args()
    server = NatServer(args.control_port, args.relay_base, args.relay_count)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        return 0
    return 0


if __name__ == "__main__":
    sys.exit(main())