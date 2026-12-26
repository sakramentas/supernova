/* SPDX-License-Identifier: MIT */
#include "host/site_apps/zip_writer.h"
#include "host/util/strings.h"

/* The records of a ZIP archive, as in PKWARE's APPNOTE.TXT */
enum {
  FILE_SIGNATURE = 0x04034B50,
  LIST_SIGNATURE = 0x02014B50,
  END_SIGNATURE = 0x06054B50,
  FILE_RECORD_SIZE = 30,
  LIST_RECORD_SIZE = 46,
  END_RECORD_SIZE = 22,
  VERSION = 20, /* 2.0 */
};

/* CRC-32, as ZIP and PNG use it. Begin with 0. */
static unsigned add_to_checksum(unsigned checksum, const BYTE *bytes, unsigned size) {
  static unsigned table[256];
  if (!table[1]) {
    for (unsigned i = 0; i < 256; i++) {
      unsigned value = i;
      for (int bit = 0; bit < 8; bit++) {
        value = value & 1 ? value >> 1 ^ 0xEDB88320u : value >> 1;
      }
      table[i] = value;
    }
  }
  unsigned sum = ~checksum;
  for (unsigned i = 0; i < size; i++) {
    sum = table[(sum ^ bytes[i]) & 0xFF] ^ sum >> 8;
  }
  return ~sum;
}

static BYTE *put16(BYTE *to, unsigned value) {
  to[0] = (BYTE)value;
  to[1] = (BYTE)(value >> 8);
  return to + 2;
}

static BYTE *put32(BYTE *to, unsigned value) {
  return put16(put16(to, value), value >> 16);
}

unsigned short zip_date(int year, int month, int day) {
  int years = year < 1980 ? 0 : year - 1980;
  return (unsigned short)(years << 9 | month << 5 | day);
}

static void write_bytes(ZipWriter *zip, const void *bytes, unsigned size) {
  DWORD written = 0;
  if (zip->has_failed) {
    return;
  }
  if (!WriteFile(zip->file, bytes, size, &written, 0) || written != size) {
    zip->error = GetLastError();
    zip->has_failed = 1;
  }
}

/* The fields that the record before a file and its record in the list have in common. */
static BYTE *put_common(const ZipWriter *zip, BYTE *to) {
  to = put16(to, VERSION); /* that is needed to unpack it */
  to = put16(to, 0);       /* flags */
  to = put16(to, 0);       /* not compressed */
  to = put16(to, 0);       /* time */
  to = put16(to, zip->date);
  to = put32(to, zip->checksum);
  to = put32(to, zip->file_size); /* compressed */
  to = put32(to, zip->file_size);
  to = put16(to, (unsigned)str_len(zip->name));
  return put16(to, 0); /* additional fields */
}

static void write_file_record(ZipWriter *zip) {
  BYTE record[FILE_RECORD_SIZE];
  put_common(zip, put32(record, FILE_SIGNATURE));
  write_bytes(zip, record, sizeof record);
}

static void add_to_list(ZipWriter *zip) {
  BYTE *to = zip->list + zip->list_size;
  unsigned name_length = (unsigned)str_len(zip->name);
  to = put32(to, LIST_SIGNATURE);
  to = put16(to, VERSION); /* that made it */
  to = put_common(zip, to);
  to = put16(to, 0); /* comment */
  to = put16(to, 0); /* number of the disk */
  to = put16(to, 0); /* internal attributes */
  to = put32(to, 0); /* external attributes */
  to = put32(to, zip->size);
  memcpy(to, zip->name, name_length);
  zip->list_size += LIST_RECORD_SIZE + name_length;
}

int zip_open(ZipWriter *zip, const wchar_t *path, unsigned short date) {
  memset(zip, 0, sizeof *zip);
  zip->date = date;
  zip->file = CreateFileW(path, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
  if (zip->file == INVALID_HANDLE_VALUE) {
    zip->error = GetLastError();
    zip->has_failed = 1;
  }
  return !zip->has_failed;
}

void zip_begin_file(ZipWriter *zip, const char *name) {
  unsigned name_length = (unsigned)str_len(name);
  zip->name = name;
  zip->file_size = 0;
  zip->checksum = 0;
  if (zip->list_size + LIST_RECORD_SIZE + name_length > ZIP_LIST_SIZE) {
    zip->has_failed = 1;
    return;
  }
  write_file_record(zip); /* zip_end_file writes it again, with the size and the checksum */
  write_bytes(zip, name, name_length);
}

void zip_write(ZipWriter *zip, const void *bytes, unsigned size) {
  zip->checksum = add_to_checksum(zip->checksum, bytes, size);
  zip->file_size += size;
  write_bytes(zip, bytes, size);
}

void zip_end_file(ZipWriter *zip) {
  if (zip->has_failed) {
    return;
  }
  SetFilePointer(zip->file, (LONG)zip->size, 0, FILE_BEGIN);
  write_file_record(zip);
  SetFilePointer(zip->file, 0, 0, FILE_END);
  add_to_list(zip);
  zip->size += FILE_RECORD_SIZE + (unsigned)str_len(zip->name) + zip->file_size;
  zip->files++;
}

static void write_list(ZipWriter *zip) {
  BYTE end[END_RECORD_SIZE];
  BYTE *to = put32(end, END_SIGNATURE);
  to = put32(to, 0); /* numbers of disks */
  to = put16(to, (unsigned)zip->files);
  to = put16(to, (unsigned)zip->files);
  to = put32(to, zip->list_size);
  to = put32(to, zip->size);
  put16(to, 0); /* comment */
  write_bytes(zip, zip->list, zip->list_size);
  write_bytes(zip, end, sizeof end);
}

int zip_close(ZipWriter *zip) {
  if (zip->file == INVALID_HANDLE_VALUE) {
    return 0;
  }
  write_list(zip);
  if (!zip->has_failed && !FlushFileBuffers(zip->file)) {
    zip->error = GetLastError();
    zip->has_failed = 1;
  }
  CloseHandle(zip->file);
  zip->file = INVALID_HANDLE_VALUE;
  return !zip->has_failed;
}
