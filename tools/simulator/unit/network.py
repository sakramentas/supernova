# SPDX-License-Identifier: MIT
"""The way to the internet through a proxy, for computers that have no other (HTTPS_PROXY)."""

from __future__ import annotations

import os
import re
import socket
import sys
import urllib.parse

from .base import Unit, core

WSAEACCES = 10013
WSAECONNREFUSED = 10061
CONNECT_TIMEOUT_S = 20


def install() -> None:
    """Connects through the proxy, unless there is none or `--net` asks for a kind of failure."""
    proxy = urllib.parse.urlsplit(os.environ.get("HTTPS_PROXY", ""))
    if not proxy.hostname or "--net" in sys.argv:
        return
    addresses: dict[str, str] = {}  # host name -> an address that we invent for it

    def look_up(self, name, *_):
        host = self.cstr(name).decode()
        ip = addresses.setdefault(host, f"198.51.100.{len(addresses) + 1}")
        self.hosts[ip] = host
        # struct hostent, then its list of addresses, then the address
        hostent = self.alloc(256)
        self.wr(hostent + 128, socket.inet_aton(ip))
        self.wr(
            hostent,
            core.struct.pack("<IIhhI", name, 0, 2, 4, hostent + 16)
            + core.struct.pack("<2I", hostent + 128, 0),
        )
        return hostent

    def open_tunnel(connection: socket.socket, target: str) -> bool:
        connection.setblocking(True)
        connection.settimeout(CONNECT_TIMEOUT_S)
        connection.connect((proxy.hostname, proxy.port))
        connection.sendall(f"CONNECT {target} HTTP/1.1\r\nHost: {target}\r\n\r\n".encode())
        answer = b""
        while not answer.endswith(b"\r\n\r\n"):
            byte = connection.recv(1)
            if not byte:
                break
            answer += byte
        connection.setblocking(False)
        return bool(re.match(rb"HTTP/1\.\d 200", answer))

    def connect(self, handle, address, _size, *_):
        port = core.struct.unpack(">H", self.rd(address + 2, 2))[0]
        ip = socket.inet_ntoa(self.rd(address + 4, 4))
        host = self.hosts.get(ip)
        if self.asked != host or (6, port) not in self.permits:
            return self.fail(WSAEACCES)  # the unit's way out is closed
        try:
            is_open = self.away(lambda: open_tunnel(self.socks[handle], f"{host}:{port}"))
        except OSError:
            is_open = False
        return 0 if is_open else self.fail(WSAECONNREFUSED)

    Unit.n_gethostbyname = look_up
    Unit.n_connect = connect
