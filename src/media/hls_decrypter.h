// SPDX-License-Identifier: MIT
//
// Decrypts segments of HLS. Only the method AES-128 is known here: the playlist says where the
// key is, and whoever may read the playlist may read the key. Protection that asks for a licence
// (DRM) is another thing, and nothing here tries to get around it.
#pragma once

#include <memory>
#include <string>

#include "media/http_stream.h"

struct AVAES;

class HlsDecrypter {
public:
  enum { KEY_SIZE = 16 };

  // Returns false when there is no memory for it.
  bool start(const std::string &key, const unsigned char iv[16]);

  bool started() const { return cipher_ != nullptr; }

  // Like stream.read(), but with the decrypted bytes. size has to be 16 at least.
  int read(HttpStream &stream, unsigned char *to, int size);

private:
  struct CipherDeleter {
    void operator()(AVAES *cipher) const;
  };

  std::unique_ptr<AVAES, CipherDeleter> cipher_;
  unsigned char iv_[16] = {};
  std::string encrypted_; // read already, but not decrypted yet
};
