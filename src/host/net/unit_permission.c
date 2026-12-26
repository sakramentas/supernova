/* SPDX-License-Identifier: MIT
 *
 * Asks the head unit for a way out to one server. The unit's network framework, the class
 * QVICIFStreamCore in QtVictoriaIF.dll, opens its firewall for a host that a view process asks
 * for.
 *
 * The numbers in the calls are those of the document that net.h names.
 */
#include "host/net/net.h"

#include "host/system/callback_table.h"
#include "host/system/library.h"

/* Common_String of the framework */
typedef struct Text {
  const char *bytes;
  unsigned length;
} Text;

enum { CONTROL_START = 0, CONTROL_STOP = 1, RESULT_OK = 1, NO_ANSWER = -1 };

static struct {
  enum { NOT_LOADED, LOADED, MISSING } state;

  void *(*get_instance)(void);
  BOOL (*set_callback)(void *core, void *callback, unsigned short);
  BOOL (*remove_callback)(void *core);
  int (*request_connection)(void *core, const Text *url, unsigned short, int stream_type,
                            const Text *);
  int (*request_control)(void *core, int control);
} stream_core;

/* Written by the unit's message, which may come on any thread */
static volatile int answer = NO_ANSWER;

/* ---- the listener: an object of the unit's class AbstractQVICIFStreamCoreCallback ---- */

static void ignore_message(void *self) {
  (void)self;
}

static void on_status(void *self, int status, const void *data, unsigned size) {
  (void)self;
  (void)data;
  (void)size;
  __atomic_store_n(&answer, status, __ATOMIC_RELEASE);
}

static void *const listener_methods[] = CALLBACK_TABLE((void *)on_status, (void *)ignore_message);

static CallbackObject listener = {listener_methods};

/* ---- */

static void load_stream_core(void) {
  static const LibraryFunction functions[] = {
      {&stream_core.get_instance, L"?GetInstance@QVICIFStreamCore@@SAPAV1@XZ"},
      {&stream_core.set_callback,
       L"?SetOnEventCallback@QVICIFStreamCore@@QAA_NPAVAbstractQVICIFStreamCoreCallback@@G@Z"},
      {&stream_core.remove_callback, L"?SetOffEventCallback@QVICIFStreamCore@@QAA_NXZ"},
      {&stream_core.request_connection,
       L"?RequestStreamConnection@QVICIFStreamCore@@QBA?AW4QVICIF_RES_TYPE@1@UQVICIF_"
       L"Common_String@@GW4QVICIF_STREAM_TYPE@1@0@Z"},
      {&stream_core.request_control, L"?RequestStreamControl@QVICIFStreamCore@@QBA?AW4QVICIF_"
                                     L"RES_TYPE@1@W4QVICIF_CONTROL_TYPE@1@@Z"},
  };
  int result = LIBRARY_LOAD(L"net", L"QtVictoriaIF.dll", functions);
  stream_core.state = result == LIBRARY_COMPLETE ? LOADED : MISSING;
}

static void *get_stream_core(void) {
  return stream_core.state == LOADED ? stream_core.get_instance() : 0;
}

/* "https://HOST:443/", which is what the unit wants to hear. Returns the length. */
static unsigned write_url(char *url, unsigned capacity, const char *host) {
  static const char scheme[] = "https://";
  static const char port[] = ":443/";
  unsigned length = sizeof scheme - 1;
  memcpy(url, scheme, length);
  while (*host && length < capacity - sizeof port) {
    url[length++] = *host++;
  }
  memcpy(url + length, port, sizeof port);
  return length + sizeof port - 1;
}

int net_request_host(const char *host) {
  static const Text nothing = {"", 0};
  static char url[128];
  if (stream_core.state == NOT_LOADED) {
    load_stream_core();
  }
  void *core = get_stream_core();
  net_trace.asked = -1;
  if (!core) {
    ihu_log(L"[net] the unit cannot be asked");
    return 0;
  }
  Text address = {url, write_url(url, sizeof url, host)};
  __atomic_store_n(&answer, NO_ANSWER, __ATOMIC_RELEASE);
  int listens = CXX_BOOL(stream_core.set_callback(core, &listener, 100));
  int taken = stream_core.request_connection(core, &address, 1, 0, &nothing);
  int started = stream_core.request_control(core, CONTROL_START);
  ihu_log(L"[net] the unit is asked: %d %d %d", listens, taken, started);
  net_trace.asked = listens * 100 + (taken == RESULT_OK) * 10 + (started == RESULT_OK);
  return listens && taken == RESULT_OK && started == RESULT_OK;
}

void net_release_host(void) {
  void *core = get_stream_core();
  if (core) {
    stream_core.request_control(core, CONTROL_STOP);
    stream_core.remove_callback(core);
  }
}

int net_request_result(void) {
  return __atomic_load_n(&answer, __ATOMIC_ACQUIRE);
}
