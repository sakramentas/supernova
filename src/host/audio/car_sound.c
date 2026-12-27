/* SPDX-License-Identifier: MIT
 *
 * See car_sound.h. The unit's classes QVICIFResourceStat and QVICIFMedia are in QtVictoriaIF.dll.
 * That an app may ask them, and what their answers mean, is known from the app Android Auto+.
 *
 * There are two ways to be heard. The entertainment sound is that of the radio, and only one source
 * has it. The infotainment sound is a second one, for short messages over the radio. We want the
 * first and take the second if there is nothing better.
 *
 * Not yet in a car: whether the unit gives its sound to an app of the category "other", as we are.
 */
#include "host/audio/car_sound.h"

#include "host/system/callback_table.h"
#include "host/system/library.h"
#include "host/video/first_try.h"

/* What GetWaveDeviceId wants to know */
enum { DEVICE_INFOTAINMENT = 3, DEVICE_ENTERTAINMENT = 4 };

/* The answer to a request comes through the listener, mostly before the request returns. */
enum { ANSWER_TRIES = 16, ANSWER_WAIT_MS = 25 };

static const wchar_t SOUND_NOTE[] = L"sound.txt";

typedef struct Output {
  const wchar_t *name;
  int device_kind;
  int (*request)(void *resources);
  int (*give_back)(void *resources);
  volatile int is_ours; /* written by the unit's messages, which may come on any thread */
} Output;

static Output entertainment = {.name = L"entertainment", .device_kind = DEVICE_ENTERTAINMENT};
static Output infotainment = {.name = L"infotainment", .device_kind = DEVICE_INFOTAINMENT};

/* What we play on, as far as the unit has given it to us */
static Output *in_use;

static volatile int was_returned;

/* ---- the listener: an object of the unit's class AbstractQVICIFResourceStatCallBack ---- */

static void ignore_message(void *self) {
  (void)self;
}

static void on_infotainment_answer(void *self, int is_ours) {
  (void)self;
  infotainment.is_ours = CXX_BOOL(is_ours);
}

static void on_infotainment_given_back(void *self) {
  (void)self;
  infotainment.is_ours = 0;
}

static void on_entertainment_answer(void *self, int is_ours) {
  (void)self;
  entertainment.is_ours = CXX_BOOL(is_ours);
}

static void on_entertainment_given_back(void *self) {
  (void)self;
  entertainment.is_ours = 0;
}

/* Without having been asked: somebody else wants to be heard, or has finished. */
static void on_entertainment_changed(void *self, int value) {
  (void)self;
  int is_ours = CXX_BOOL(value);
  if (is_ours && !entertainment.is_ours) {
    was_returned = 1;
  }
  entertainment.is_ours = is_ours;
}

/* A destructor and thirteen messages, as far as we know. The later ones are about microphones. */
static void *const listener_methods[CALLBACK_TABLE_SIZE] = {
    ignore_message,           on_infotainment_answer,  on_infotainment_given_back,
    on_infotainment_answer,   on_entertainment_answer, on_entertainment_given_back,
    on_entertainment_changed, ignore_message,          ignore_message,
    ignore_message,           ignore_message,          ignore_message,
    ignore_message,           ignore_message,          ignore_message,
    ignore_message,           ignore_message,          ignore_message,
    ignore_message,           ignore_message,          ignore_message,
    ignore_message,           ignore_message,          ignore_message,
};

static const CallbackObject listener = {listener_methods};

/* ---- the unit's classes ---- */

static struct {
  void *(*get_resources)(void);
  void *(*get_media)(void);
  int (*set_callback)(void *resources, const void *listener);
  int (*priority)(void *resources);
  int (*wave_device)(void *media, int kind, DWORD *id);
  int (*set_mute)(void *media, int is_muted);
} unit;

static void *resources;
static void *media;

/* Leaves `resources` at 0 if the unit cannot be asked. */
static void connect(void) {
  static const LibraryFunction functions[] = {
      {&unit.get_resources, L"?GetInstance@QVICIFResourceStat@@SAPAV1@XZ"},
      {&unit.get_media, L"?GetInstance@QVICIFMedia@@SAPAV1@XZ"},
      {&unit.set_callback, L"?SetOnEventCallback@QVICIFResourceStat@@QAA_"
                           L"NPAVAbstractQVICIFResourceStatCallBack@@@Z"},
      {&unit.priority, L"?GetAudioPriority@QVICIFResourceStat@@QBA?AW4QVICIF_AUDIO_PRIORITY@"
                       L"QtVictoriaIF_Common@@XZ"},
      {&unit.wave_device,
       L"?GetWaveDeviceId@QVICIFMedia@@QBA_NW4QVICIF_SOUND_WAVE_DEVICE_TYPE@1@PAK@Z"},
      {&unit.set_mute, L"?RequestSetMuteStatus@QVICIFMedia@@QAA_N_N@Z"},
      {&entertainment.request, L"?RequestAudioOutputEntertainment@QVICIFResourceStat@@QBA_NXZ"},
      {&entertainment.give_back, L"?ReportStoppedOutEntertainment@QVICIFResourceStat@@QBA_NXZ"},
      {&infotainment.request, L"?RequestAudioOutputInfotainment@QVICIFResourceStat@@QBA_NXZ"},
      {&infotainment.give_back, L"?ReleaseAudioOutputInfotainment@QVICIFResourceStat@@QBA_NXZ"},
  };
  if (LIBRARY_LOAD(L"sound", L"QtVictoriaIF.dll", functions) != LIBRARY_COMPLETE) {
    return;
  }
  void *found = unit.get_resources();
  media = unit.get_media();
  if (!found || !media) {
    ihu_log(L"[sound] the unit has nobody to ask for its sound");
    return;
  }
  int is_heard = CXX_BOOL(unit.set_callback(found, &listener));
  ihu_log(L"[sound] our priority is %d (0: media), answers are heard: %d", unit.priority(found),
          is_heard);
  if (is_heard) {
    resources = found;
  }
}

/* ---- asking ---- */

static int ask_for(Output *output) {
  int was_ours = output->is_ours;
  /* Two lines, so that the log tells if the program does not survive what is between them. */
  ihu_log(L"[sound] asks for the %s sound", output->name);
  int accepted = CXX_BOOL(output->request(resources));
  for (int i = 0; i < ANSWER_TRIES && !output->is_ours; i++) {
    Sleep(ANSWER_WAIT_MS);
  }
  ihu_log(L"[sound] accepted: %d, it is ours: %d", accepted, output->is_ours);
  if (!output->is_ours) {
    return 0;
  }
  if (!was_ours) {
    unit.set_mute(media, 0); /* whoever starts a film wants to hear it */
  }
  in_use = output;
  return 1;
}

static unsigned device_of(const Output *output) {
  DWORD id = CAR_SOUND_ANY_DEVICE;
  int is_known = CXX_BOOL(unit.wave_device(media, output->device_kind, &id));
  ihu_log(L"[sound] the device for it: %d, number %d", is_known, id);
  return is_known ? id : CAR_SOUND_ANY_DEVICE;
}

static unsigned request(void) {
  static int has_connected;
  if (!has_connected) {
    has_connected = 1;
    connect();
  }
  if (!resources || (!ask_for(&entertainment) && !ask_for(&infotainment))) {
    return CAR_SOUND_ANY_DEVICE;
  }
  return device_of(in_use);
}

unsigned car_sound_request(void) {
  static FirstTry permission = TRY_IS_FIRST;
  static int has_tried;
  in_use = 0;
  was_returned = 0;
  if (!has_tried) {
    has_tried = 1;
    permission = first_try_begin(SOUND_NOTE);
  }
  if (permission == TRY_NOT_ALLOWED) {
    return CAR_SOUND_ANY_DEVICE;
  }
  unsigned device = request();
  if (permission == TRY_IS_FIRST) {
    permission = TRY_IS_SAFE;
    first_try_passed(SOUND_NOTE);
  }
  return device;
}

int car_sound_was_taken(void) {
  return in_use && !in_use->is_ours;
}

int car_sound_was_returned(void) {
  return __atomic_exchange_n(&was_returned, 0, __ATOMIC_ACQ_REL);
}

void car_sound_give_back(void) {
  if (!in_use) {
    return;
  }
  Output *output = in_use;
  in_use = 0;
  int answer = CXX_BOOL(output->give_back(resources));
  output->is_ours = 0;
  ihu_log(L"[sound] gives the %s sound back: %d", output->name, answer);
}
