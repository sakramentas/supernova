// SPDX-License-Identifier: MIT

/** Orders for native.media: those of src/abi/media_api.h and engine_api.h */
export const COMMAND = {
  OPEN: 0,
  PLAY: 1,
  PAUSE: 2,
  SEEK: 3, // to a time in ms
  CLOSE: 5,
  LOOP: 6,
  VOLUME: 7, // 0 to 256
  CONFIRM_PARKED: 8,
  FULL_SCREEN: 50, // between the runtime and the engine only
};

/** video.readyState */
export const READY = { NOTHING: 0, METADATA: 1, CURRENT_DATA: 2, FUTURE_DATA: 3, ENOUGH_DATA: 4 };

/** video.networkState */
export const NETWORK = { EMPTY: 0, IDLE: 1, LOADING: 2, NO_SOURCE: 3 };

/** video.error.code. The host uses the same numbers. */
export const MEDIA_ERROR = { ABORTED: 1, NETWORK: 2, DECODE: 3, SRC_NOT_SUPPORTED: 4 };
