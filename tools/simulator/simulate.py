#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Runs web.exe, the real program for the head unit, on this computer.

    simulate.py web.exe [options of ihu-tile-sim.py]

run.sh beside this file unpacks a package and calls it. The options, for example --shot, --tap and
--exit-after, are those of the sensus-apps simulator; --help lists them. These environment variables
decide how the unit behaves:

SIM_SLOW=12      The program's clock runs 12 times slower than ours. The simulated processor is
                 about that much slower than the real one, and time limits would end too early.
DRIVE_AT=8:1,12:0
                 The car begins to drive in second 8 and stands from second 12 on.
ENGINE_FAULT_AT=8,20
                 In these seconds a mistake happens in the page engine.
PLAYER_FAULT_AT=8
                 The same in the media player.
SOUND=FILE       Keeps what was played: 16 bits, left and right, each piece with its time.
CAR_SOUND=refuse
                 The unit does not give the car's sound to the program.
CAR_SOUND_AT=8:0,12:1
                 The unit takes the car's sound away in second 8 and gives it back in second 12.
UNIT=NAME,...    What the unit lacks:
                   no-id        the function that names a program to the firewall
                   bad-id       it has that function, which fails
                   no-rules     the firewall takes no rules
                   deaf         it does not take the request to reach a host
                   late         the way is open only two seconds after the request
                   silent       the call with this request never returns
                   slow         the first call with this request takes 12 seconds
                   small        there are only 64 MB for the program
                   no-winsock   no network library
                   old-winsock  the network library knows version 1.1 only
INSTALL=NAME     How the unit's installer behaves when a site app is made:
                   refuse       turns the request down
                   refuse-full  turns it down, and the disk is full
                   silent       takes the request and does nothing
                   back         begins and undoes it
                   hang         the call never returns
                   no-pictures  forgets the icons
HTTPS_PROXY      Connections go through this proxy.
"""

import os

from unit import devices, faults, installer, network, sound, threads
from unit.base import tile


def main() -> None:
    network.install()
    devices.install()
    sound.install()
    threads.install()
    faults.install(set(os.environ.get("UNIT", "").split(",")))
    installer.install(os.environ.get("INSTALL", ""))
    tile.main()


if __name__ == "__main__":
    main()
