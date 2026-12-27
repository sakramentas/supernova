# SPDX-License-Identifier: MIT
"""Whose sound the car plays: the unit's class QVICIFResourceStat, as far as we know it.

The radio plays until the program asks for the sound. CAR_SOUND_AT says when the unit takes it away
again and gives it back, as for a call, and CAR_SOUND=refuse makes a unit that says no. A unit gives
its sound only to a program whose manifest has the audio priority of music players.
"""

from __future__ import annotations

import os
import re
import threading
from pathlib import Path

from .base import Unit

PRIORITY_MEDIA = 0
DEVICES = {3: 43, 4: 44}  # GetWaveDeviceId: the infotainment and the entertainment sound
ANY_DEVICE = 0xFFFFFFFF

# The methods of the program's listener
INFOTAINMENT_ANSWER, INFOTAINMENT_GIVEN_BACK = 1, 2
ENTERTAINMENT_ANSWER, ENTERTAINMENT_GIVEN_BACK, ENTERTAINMENT_CHANGED = 4, 5, 6


def _audio_priority(self, *_) -> int:
    text = (Path(self.o.exe).parent / "ManifestFile.ini").read_bytes().decode("utf-16")
    return int(re.search(r"^AudioOutputPriority = (\d+)", text, re.MULTILINE)[1])


def _change_at_times(self) -> None:
    def change(is_ours: int) -> None:
        print(f"sim: the car {'gives its sound back' if is_ours else 'takes its sound away'}")
        self.sound_owner = "app" if is_ours else "somebody else"
        self.soon("sound", ENTERTAINMENT_CHANGED, 0xAB00 | is_ours)

    for entry in filter(None, os.environ.get("CAR_SOUND_AT", "").split(",")):
        second, is_ours = entry.split(":")
        timer = threading.Timer(max(0, float(second) - self.now()), change, [int(is_ours)])
        timer.daemon = True
        timer.start()


def set_callback(self, _this, callback, *_):
    self.listeners["sound"] = callback
    self.sound_owner = "radio"
    _change_at_times(self)
    return 0xAB01


def request_entertainment(self, *_):
    is_ours = os.environ.get("CAR_SOUND") != "refuse" and _audio_priority(self) == PRIORITY_MEDIA
    print(f"sim: the app asks for the car's sound: {'yes' if is_ours else 'no'}")
    if is_ours:
        self.sound_owner = "app"
    self.soon("sound", ENTERTAINMENT_ANSWER, 0xAB00 | is_ours)
    return 0xAB01


def report_stopped(self, *_):
    print("sim: the app has stopped playing")
    if self.sound_owner == "app":
        self.sound_owner = "radio"
    self.soon("sound", ENTERTAINMENT_GIVEN_BACK, 0xAB01)
    return 0xAB01


def request_infotainment(self, *_):
    is_ours = os.environ.get("CAR_SOUND") != "refuse"
    print(f"sim: the app asks for the second sound: {'yes' if is_ours else 'no'}")
    self.soon("sound", INFOTAINMENT_ANSWER, 0xAB00 | is_ours)
    return 0xAB01


def release_infotainment(self, *_):
    print("sim: the app gives the second sound back")
    self.soon("sound", INFOTAINMENT_GIVEN_BACK, 0xAB01)
    return 0xAB01


def wave_device_id(self, _this, kind, out, *_):
    self.w32(out, DEVICES[kind])
    return 0xAB01


def set_mute(self, _this, is_muted, *_):
    print(f"sim: the car is {'muted' if is_muted & 0xFF else 'not muted'}")
    return 0xAB01


_original_wave_out_open = Unit.waveOutOpen


def wave_out_open(self, out, device, *rest):
    owner = getattr(self, "sound_owner", "radio")
    is_heard = device == DEVICES[3] or (device == DEVICES[4] and owner == "app")
    print(f"sim: the app is {'heard' if is_heard else 'NOT heard'}, the car plays the {owner}")
    return _original_wave_out_open(self, out, device, *rest)


def install() -> None:
    Unit.q_SetOnEventCallback_QVICIFResourceStat = set_callback
    Unit.q_GetAudioPriority_QVICIFResourceStat = _audio_priority
    Unit.q_RequestAudioOutputEntertainment_QVICIFResourceStat = request_entertainment
    Unit.q_ReportStoppedOutEntertainment_QVICIFResourceStat = report_stopped
    Unit.q_RequestAudioOutputInfotainment_QVICIFResourceStat = request_infotainment
    Unit.q_ReleaseAudioOutputInfotainment_QVICIFResourceStat = release_infotainment
    Unit.q_GetWaveDeviceId_QVICIFMedia = wave_device_id
    Unit.q_RequestSetMuteStatus_QVICIFMedia = set_mute
    Unit.waveOutOpen = wave_out_open
