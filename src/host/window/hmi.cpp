// SPDX-License-Identifier: MIT
//
// See hmi.h. Based on host.cpp of AYastrebov's sensus-apps (MIT).
//
// What the HMI expects was learnt from sls13n's sensus-sdk and sensus-capture and from aaayd's
// SensusDoom; this code is written anew. No Volvo files are needed to build it.
#include "host/window/hmi.h"

#include "host/host.h"
#include "host/system/files.h"
#include "host/system/library.h"
#include "host/system/watchdog.h"

namespace {

// The unit's object of the class QIVIBuiltInSystemUI. The real one is far smaller than this.
constexpr unsigned SYSTEM_UI_BYTES = 1024;
void *system_ui;

// Methods of that class. A method of Microsoft's C++ for ARM is a function whose first argument
// is the object.
struct {
  void (*construct)(void *ui);
  void (*report_will_done)(const void *ui, int pausing_result);
  void (*report_did_done)(const void *ui, int drawing_result);
  void (*request_full_screen)(const void *ui);
  void (*describe)(void *ui, void *name, void *spoken_name, void *icon, int slider_type, unsigned,
                   unsigned, unsigned, int);
} methods;

// A method that returns a struct gets a hidden argument for it, and it is the compiler that knows
// where. This class exists only to make it generate such a call.
class SystemUi {
public:
  Layout layout() const;
};

typedef Layout (SystemUi::*LayoutMethod)() const;
LayoutMethod layout_method;

// PausingResult: the unit need not take a picture of the app for the time of the change.
constexpr int PAUSING_NO_CAPTURE = 1;
constexpr int DRAWING_DONE = 0;

QString to_qstring(const wchar_t *text) {
  return QString::fromWCharArray(reinterpret_cast<const ushort_t *>(text), (int)ihu_wcslen(text));
}

} // namespace

bool hmi_connect() {
  void *layout = nullptr;
  const LibraryFunction functions[] = {
      {&methods.construct, L"??0QIVIBuiltInSystemUI@@QAA@XZ"},
      {&layout, L"?getWidgetAttribute@QIVIBuiltInSystemUI@@QBA?AUSystemUI_LayoutInfo@@XZ"},
      {&methods.report_will_done,
       L"?reportWillSetWidgetStateCompleted@QIVIBuiltInSystemUI@@QBAXW4PausingResult@1@@Z"},
      {&methods.report_did_done,
       L"?reportDidSetWidgetStateCompleted@QIVIBuiltInSystemUI@@QBAXW4DrawingResult@1@@Z"},
      {&methods.request_full_screen, L"?requestFullScreenView@QIVIBuiltInSystemUI@@QBAXXZ"},
      {&methods.describe,
       L"?registerAppDescriptions@QIVIBuiltInSystemUI@@QAAXVQString@@00W4SliderType@1@III_N@Z"},
  };
  if (LIBRARY_LOAD(L"host", L"IVIExtension.dll", functions) != LIBRARY_COMPLETE) {
    return false;
  }
  static_assert(sizeof layout_method == sizeof layout, "a method pointer is a plain address");
  memcpy(&layout_method, &layout, sizeof layout);
  system_ui = ihu_alloc(SYSTEM_UI_BYTES);
  methods.construct(system_ui);
  return true;
}

bool hmi_is_available() {
  return system_ui != nullptr;
}

QObject *hmi_signal_source() {
  return static_cast<QObject *>(system_ui);
}

Layout hmi_layout() {
  WatchedStep step(L"asking the HMI for the place");
  const SystemUi *ui = static_cast<const SystemUi *>(system_ui);
  return (ui->*layout_method)();
}

void hmi_accept_change() {
  WatchedStep step(L"agreeing to a change of the tile");
  methods.report_will_done(system_ui, PAUSING_NO_CAPTURE);
}

void hmi_finish_change() {
  WatchedStep step(L"reporting the end of a change of the tile");
  methods.report_did_done(system_ui, DRAWING_DONE);
}

// Declared in host.h. The HMI answers with a change of state, or not at all.
void host_request_full_screen(void) {
  ihu_log(L"[host] asking for full screen");
  if (system_ui) {
    WatchedStep step(L"asking for full screen");
    methods.request_full_screen(system_ui);
  }
}

void hmi_describe_tile(bool closed) {
  WatchedStep step(L"describing the closed tile");
  wchar_t icon[PATH_CAPACITY];
  wsprintfW(icon, L"%stile.png", host_program_dir());
  // The called function takes over the three strings and frees them. So they are made in plain
  // memory, where no destructor frees them a second time.
  void *name;
  void *spoken_name;
  void *picture;
  static_assert(sizeof(QString) == sizeof(void *), "a QString is one pointer");
  new (&name) QString(to_qstring(closed ? app_name() : L""));
  new (&spoken_name) QString(to_qstring(L""));
  new (&picture) QString(to_qstring(closed ? icon : L""));
  methods.describe(system_ui, &name, &spoken_name, &picture, 0, 0, 0, 0, 0);
}
