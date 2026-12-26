// SPDX-License-Identifier: MIT
//
// Sites that are apps of their own on the head unit's home screen. `supernova` is the object
// that only built-in pages get (src/runtime); the states are those of abi/engine_api.h.
export const State = {
  IDLE: 0,
  PACKING: 1,
  INSTALLING: 2,
  DONE: 3,
  AFTER_RESTART: 4,
  NO_SLOT: 10,
  DISK: 11,
  NO_INSTALLER: 12,
  REFUSED: 13,
  ROLLED_BACK: 14,
  BUSY: 15,
  NO_ANSWER: 16,
};

export const isBusy = ({ state }) => state === State.PACKING || state === State.INSTALLING;

// Calls onProgress(status) while the head unit works, then onEnd(status).
export const follow = (onProgress, onEnd) => {
  const look = () => {
    const status = supernova.state();
    if (!isBusy(status)) return onEnd(status);
    onProgress(status);
    setTimeout(look, 250);
  };
  look();
};
