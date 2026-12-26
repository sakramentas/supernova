// SPDX-License-Identifier: MIT
//
// Where the bytes of a video come from. There are two kinds: one file on a server (HttpFile) and
// a playlist of many small files (HlsSource).
#pragma once

class Source {
public:
  virtual ~Source() = default;

  // Waits for bytes. Returns how many came, 0 at the end, or a negative number when they do not
  // come (error() says why) or a new command interrupted the wait (then error() is 0).
  virtual int read(unsigned char *to, int size) = 0;
  // Would read() return without waiting?
  virtual bool ready() = 0;

  // In bytes, or -1 when it is not known.
  virtual long long size() const { return -1; }

  virtual bool can_seek() const { return false; }

  // The next read() begins at this byte. Returns false when that is not possible.
  virtual bool seek(long long position) {
    (void)position;
    return false;
  }

  // 0 or MEDIA_ERROR_...
  int error() const { return error_; }

protected:
  int error_ = 0;
};
