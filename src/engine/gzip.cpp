// SPDX-License-Identifier: MIT
//
// The work is done by the inflate code that stb_image has for PNG files. It comes with plutovg, so
// we need no zlib. The gzip format is described in RFC 1952.
#include "engine/gzip.h"

#include <cstring>
#include <initializer_list>

#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#define STBI_NO_THREAD_LOCALS
#include "plutovg-stb-image.h"

namespace {

constexpr unsigned HEADER_SIZE = 10;
/* A checksum, which we do not look at, and the unpacked size. */
constexpr unsigned TRAILER_SIZE = 8;

constexpr unsigned MAX_UNPACKED_SIZE = 16 << 20;

/* Flags in the header: these fields follow it, in this order except for the checksum. */
enum { HAS_CHECKSUM = 2, HAS_EXTRA_FIELD = 4, HAS_NAME = 8, HAS_COMMENT = 16 };

unsigned read_u16(const unsigned char *bytes) {
  return bytes[0] | (unsigned)bytes[1] << 8;
}

unsigned read_u32(const unsigned char *bytes) {
  return read_u16(bytes) | read_u16(bytes + 2) << 16;
}

/* The position of the packed data. It may be behind the end if the header is damaged. */
unsigned skip_header(const unsigned char *bytes, unsigned size) {
  const unsigned flags = bytes[3];
  unsigned position = HEADER_SIZE;
  if (flags & HAS_EXTRA_FIELD) {
    position += 2 + read_u16(bytes + position);
  }
  for (unsigned text_flag : {HAS_NAME, HAS_COMMENT}) {
    if (flags & text_flag) {
      while (position < size && bytes[position]) {
        position++;
      }
      position++;
    }
  }
  if (flags & HAS_CHECKSUM) {
    position += 2;
  }
  return position;
}

} // namespace

void *gunzip(const EngineHost &host, const void *data, unsigned size, unsigned *unpacked_size) {
  const auto *bytes = (const unsigned char *)data;
  if (size < HEADER_SIZE + TRAILER_SIZE) {
    return nullptr;
  }
  const bool is_gzip = bytes[0] == 0x1f && bytes[1] == 0x8b;
  const bool is_deflated = bytes[2] == 8;
  if (!is_gzip || !is_deflated) {
    return nullptr;
  }
  const unsigned start = skip_header(bytes, size);
  const unsigned result_size = read_u32(bytes + size - 4);
  if (start + TRAILER_SIZE > size || result_size > MAX_UNPACKED_SIZE) {
    return nullptr;
  }

  char *result = (char *)host.alloc(result_size + 1); // the host's memory is zero: ends a text
  if (!result) {
    return nullptr;
  }
  const int unpacked = stbi_zlib_decode_noheader_buffer(
      result, (int)result_size, (const char *)bytes + start, (int)(size - start - TRAILER_SIZE));
  if (unpacked != (int)result_size) {
    host.release(result);
    return nullptr;
  }
  *unpacked_size = result_size;
  return result;
}
