// SPDX-License-Identifier: MIT
//
// The start of the program on the head unit. QtArbiter, the unit's program that starts and
// installs apps, runs it as a "view process". From then on everything happens in Qt's event loop,
// driven by the signals and the timer of window/tile_window.cpp.
//
// Based on host.cpp of AYastrebov's sensus-apps (MIT). What the HMI expects was learnt from
// sls13n's sensus-sdk and sensus-capture and from aaayd's SensusDoom; this code is written anew.
// No Volvo files and no Qt headers are needed to build it.
#include "host/qt51.h"

#include "host/host.h"
#include "host/screen/screen.h"
#include "host/system/command_line.h"
#include "host/system/crash_guard.h"
#include "host/system/files.h"
#include "host/system/housekeeper.h"
#include "host/system/log.h"
#include "host/system/run_log.h"
#include "host/window/hmi.h"
#include "host/window/tile_window.h"

namespace {

// Room for a Qt object of a size that we do not know. The real ones are far smaller.
constexpr unsigned QT_OBJECT_BYTES = 1024;

// QT_VERSION of the unit's Qt, which the constructor of QGuiApplication wants to hear
constexpr int QT_VERSION_5_1 = 0x050100;

void log_qt_message(QtMsgType type, const QMessageLogContext &, const QString &message) {
  ihu_log(L"[qt %d] %s", (int)type, reinterpret_cast<const wchar_t *>(message.utf16()));
}

QQuickView *create_view() {
  QQuickView *view = new (ihu_alloc(QT_OBJECT_BYTES)) QQuickView(nullptr);
  view->setResizeMode(QQuickView::SizeRootObjectToView);
  view->as<QWindow>()->resize(SCREEN_W, SCREEN_H);
  view->as<QQuickWindow>()->setColor(QColor(Qt::transparent));
  return view;
}

void load_qml(QQuickView *view) {
  wchar_t path[PATH_CAPACITY];
  wsprintfW(path, L"%sqml\\main.qml", host_program_dir());
  QString file =
      QString::fromWCharArray(reinterpret_cast<const ushort_t *>(path), (int)ihu_wcslen(path));
  view->setSource(QUrl::fromLocalFile(file));
}

} // namespace

extern "C" int ihu_main(void) {
  files_init();
  if (crash_guard_holds()) {
    run_log_start_held();
    ihu_log(L"[guard] the last %d starts right after the unit's own ended early: staying out of "
            L"the way until the unit has run for five minutes",
            (int)CRASH_GUARD_TRIES);
    housekeeper_start(0);
    crash_guard_wait();
    return 0;
  }
  run_log_start();
  housekeeper_start(1);
  ihu_log(L"[host] Supernova in %s, arguments: %s", host_program_dir(),
          ihu_cmdline ? ihu_cmdline : L"");

  // Qt keeps a reference to argc, so it must not go away.
  static int argc;
  static char **argv;
  argc = command_line_split(&argv);
  qInstallMessageHandler(log_qt_message);
  new (ihu_alloc(QT_OBJECT_BYTES)) QGuiApplication(argc, argv, QT_VERSION_5_1);
  QQuickView *view = create_view();

  hmi_connect(); // without an HMI the app takes the whole screen
  app_start();
  TileWindow *window = new (ihu_alloc(sizeof(TileWindow))) TileWindow(view);
  window->connect_signals(screen_load());
  load_qml(view);
  if (view->rootObject()) {
    window->connect_touches();
  } else {
    ihu_log(L"[host] main.qml did not load");
  }
  window->begin();
  ihu_log(L"[host] running");

  int code = QGuiApplication::exec();
  // The unit has closed the app, or it has closed itself: no failure.
  ihu_log(L"[host] closing");
  video_shutdown();
  crash_guard_clear();
  log_wait_until_written();
  return code;
}
