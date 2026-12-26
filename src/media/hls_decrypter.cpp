// SPDX-License-Identifier: MIT
#include "media/hls_decrypter.h"

#include <algorithm>
#include <cstring>

extern "C" {
#include <libavutil/aes.h>
#include <libavutil/mem.h>
}

enum { BLOCK = 16, READ_SIZE = 4096 };

void HlsDecrypter::CipherDeleter::operator()(AVAES *cipher) const {
  av_free(cipher);
}

bool HlsDecrypter::start(const std::string &key, const unsigned char iv[16]) {
  cipher_.reset(av_aes_alloc());
  memcpy(iv_, iv, sizeof iv_);
  const int decrypt = 1;
  return cipher_ && av_aes_init(cipher_.get(), (const uint8_t *)key.data(), 128, decrypt) >= 0;
}

int HlsDecrypter::read(HttpStream &stream, unsigned char *to, int size) {
  // The last block of a segment ends with padding, so a block is only given out when it is known
  // whether another one follows.
  int result = 0;
  while (encrypted_.size() < 2 * BLOCK) {
    unsigned char buffer[READ_SIZE];
    result = stream.read(buffer, sizeof buffer);
    if (result <= 0) {
      break;
    }
    encrypted_.append((const char *)buffer, (size_t)result);
  }

  int blocks = std::min(size / BLOCK, (int)encrypted_.size() / BLOCK - 1);
  if (blocks <= 0 && result == MEDIA_STREAM_END && encrypted_.size() >= BLOCK) {
    blocks = 1; // the last one
  }
  if (blocks <= 0) {
    return result;
  }
  av_aes_crypt(cipher_.get(), to, (const uint8_t *)encrypted_.data(), blocks, iv_, 1);
  int count = blocks * BLOCK;
  encrypted_.erase(0, (size_t)count);
  if (encrypted_.empty() && to[count - 1] <= BLOCK) {
    count -= to[count - 1]; // so many bytes at the end only fill the last block
  }
  return count ? count : (int)MEDIA_STREAM_END;
}
