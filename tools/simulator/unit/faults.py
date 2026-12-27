# SPDX-License-Identifier: MIT
"""Units that lack something. The names for UNIT= are explained in simulate.py."""

from __future__ import annotations

from .base import Unit

WSAEACCES = 10013
WSAVERNOTSUPPORTED = 10092
FWP_E_ALREADY_EXISTS = 0x80320009
LATE_S = 2


def _hide_functions(names: set[str]) -> None:
    original = Unit.GetProcAddressW

    def get_proc_address(self, module, name, *_):
        return 0 if self.wstr(name) in names else original(self, module, name)

    Unit.GetProcAddressW = get_proc_address


def _open_the_way_late() -> None:
    original_request = Unit.q_RequestStreamConnection_QVICIFStreamCore
    original_connect = Unit.n_connect

    def request(self, *arguments):
        self.asked_at = self.now()
        return original_request(self, *arguments)

    def connect(self, *arguments):
        if self.now() - self.asked_at < LATE_S:
            return self.fail(WSAEACCES)
        return original_connect(self, *arguments)

    Unit.q_RequestStreamConnection_QVICIFStreamCore = request
    Unit.n_connect = connect


def _never_return(self, *_):
    print("sim: a call that never returns")
    while True:
        self.pump(0.01)


def install(faults: set[str]) -> None:
    hidden = set()
    if "no-id" in faults:
        hidden.add("FwpmGetAppIdFromFileName0")
    if "no-winsock" in faults:
        hidden.add("WSAStartup")
    if hidden:
        _hide_functions(hidden)
    if "bad-id" in faults:
        Unit.n_FwpmGetAppIdFromFileName0 = lambda self, *_: 1
    if "no-rules" in faults:
        Unit.n_FwpmFilterAdd0 = lambda self, *_: FWP_E_ALREADY_EXISTS
    if "deaf" in faults:
        Unit.q_RequestStreamConnection_QVICIFStreamCore = lambda self, *_: 0
    if "old-winsock" in faults:
        Unit.n_WSAStartup = lambda self, version, *_: 0 if version == 0x101 else WSAVERNOTSUPPORTED
    if "silent" in faults:
        Unit.q_RequestStreamConnection_QVICIFStreamCore = _never_return
    if "late" in faults:
        _open_the_way_late()
