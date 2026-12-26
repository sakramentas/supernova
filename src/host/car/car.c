/* SPDX-License-Identifier: MIT
 *
 * See car.h. From AYastrebov's sensus-apps (slint-showcase/host/car), changed.
 */
#include "host/car/car.h"

#include "host/system/callback_table.h"
#include "host/system/library.h"

/* Written by the unit's message, which may come on any thread */
static volatile int driving_level;
static volatile int driving_state = -1;

/* ---- the listener: an object of the unit's class AbstractQVICIFHUInfoCallBack ---- */

/* The parameters of the other messages are not looked at and not logged: some of it may be
 * private. */
static void ignore_message(void *self) {
  (void)self;
}

static void on_driving_changed(void *self, int level, int restricted) {
  (void)self;
  __atomic_store_n(&driving_level, level, __ATOMIC_SEQ_CST);
  __atomic_store_n(&driving_state, CXX_BOOL(restricted), __ATOMIC_SEQ_CST);
}

static void *const listener_methods[] =
    CALLBACK_TABLE((void *)on_driving_changed, (void *)ignore_message);

static const CallbackObject listener = {listener_methods};

/* ---- the unit's class QVICIFHUInfo ---- */

static struct {
  enum { NOT_LOADED, LOADED, MISSING } state;

  void *(*get_instance)(void);
  int (*add_callback)(void *info, const void *listener);
  int (*delete_callback)(void *info, const void *listener);
} hu_info;

static void load_hu_info(void) {
  static const LibraryFunction functions[] = {
      {&hu_info.get_instance, L"?GetInstance@QVICIFHUInfo@@SAPAV1@XZ"},
      {&hu_info.add_callback,
       L"?AddEventCallback@QVICIFHUInfo@@QAA_NPBVAbstractQVICIFHUInfoCallBack@@@Z"},
      {&hu_info.delete_callback,
       L"?DeleteEventCallback@QVICIFHUInfo@@QAA_NPBVAbstractQVICIFHUInfoCallBack@@@Z"},
  };
  int result = LIBRARY_LOAD(L"car", L"QtVictoriaIF.dll", functions);
  hu_info.state = result == LIBRARY_COMPLETE ? LOADED : MISSING;
}

int car_watch_start(void) {
  if (hu_info.state == NOT_LOADED) {
    load_hu_info();
  }
  void *info = hu_info.state == LOADED ? hu_info.get_instance() : 0;
  if (!info) {
    return 0;
  }
  driving_state = -1;
  /* Two lines, because nobody knows yet whether the program survives what is between them. */
  ihu_log(L"[car] listens for driving");
  int accepted = CXX_BOOL(hu_info.add_callback(info, &listener));
  ihu_log(L"[car] heard: %d", accepted);
  return accepted;
}

void car_watch_stop(void) {
  void *info = hu_info.state == LOADED ? hu_info.get_instance() : 0;
  if (info) {
    ihu_log(L"[car] listens no more: %d", CXX_BOOL(hu_info.delete_callback(info, &listener)));
  }
}

int car_driving_state(int *level) {
  *level = __atomic_load_n(&driving_level, __ATOMIC_SEQ_CST);
  return __atomic_load_n(&driving_state, __ATOMIC_SEQ_CST);
}
