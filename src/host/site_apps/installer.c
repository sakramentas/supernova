/* SPDX-License-Identifier: MIT */
#include "host/site_apps/installer.h"
#include "abi/engine_api.h"
#include "host/host.h"
#include "host/site_apps/installed.h"
#include "host/site_apps/places.h"
#include "host/site_apps/progress.h"

/* The kinds of request that QtArbiter knows */
enum { UPDATE_APP = 0, INSTALL_APP = 1, REMOVE_APP = 2 };

/* All times are in milliseconds. */
enum {
  LOOK_INTERVAL = 100,
  REQUEST_TIMEOUT = 15000,
  START_TIMEOUT = 20000,    /* until it begins to unpack, or until the app is gone */
  FINISH_TIMEOUT = 8000,    /* from the last sign of work to the finished app */
  INSTALL_TIMEOUT = 180000, /* for everything */
  GONE_FOR_GOOD = 1500,     /* the folder of a removed app has not come back */
  LET_GO = 300,
};

/* What the look at the drives says when it is too early to tell. No SITE_APP_... has this number.
 */
enum { STILL_AT_WORK = -1 };

/* ---- The request: IPI_QtArbiter::NotifyInstall(type, { NString id, NString path }). The structure
 * is passed by reference, and the function destroys the two strings itself. ---- */

typedef struct NString {
  unsigned words[2];
} NString;

typedef struct InstallInfo {
  NString id;
  NString path;
} InstallInfo;

static struct {
  void *(*make_string)(void *string, const wchar_t *text);
  int (*notify_install)(int type, InstallInfo *info);
} arbiter;

/* A call that may never return. */
typedef struct Request {
  int type;
  InstallInfo info;
  int result;
  volatile int is_done;
} Request;

static DWORD send_request(void *request_) {
  Request *request = request_;
  request->result = arbiter.notify_install(request->type, &request->info);
  __atomic_store_n(&request->is_done, 1, __ATOMIC_RELEASE);
  return 0;
}

static HANDLE load_library(const wchar_t *name) {
  HANDLE library = LoadLibraryW(name);
  if (!library) {
    site_app_progress.detail = (int)GetLastError();
    ihu_log(L"[site app] %s: error %u", name, GetLastError());
  }
  return library;
}

/* The library wants to have one object of this class in each program. */
static int make_interface(void *(*get_instance)(void), void *(*construct)(void *)) {
  static unsigned long long memory[256]; /* more than the object needs */
  if (!get_instance()) {
    construct(memory);
  }
  return get_instance() != 0;
}

/* Finds the functions of the unit. Returns 0 if it does not have them. */
static int load_arbiter(void) {
  if (arbiter.notify_install) {
    return 1;
  }
  HANDLE strings = load_library(L"NStandardLib.dll");
  HANDLE interfaces = load_library(L"IPILib.dll");
  if (!strings || !interfaces) {
    return 0;
  }
  void *(*get_instance)(void);
  void *(*construct)(void *);
  int (*notify_install)(int, InstallInfo *);
  *(void **)&arbiter.make_string = GetProcAddressW(strings, L"??0NString@@QAA@PB_W@Z");
  *(void **)&notify_install =
      GetProcAddressW(interfaces, L"?NotifyInstall@IPI_QtArbiter@@SA?AW4IPI_RESULT@@W4IPI_"
                                  L"QTARBITER_INSTALL_TYPE@@UIPI_QTARBITER_INSTALL_INFO@@@Z");
  *(void **)&get_instance =
      GetProcAddressW(interfaces, L"?GetInstance@IPI_ExternalInterface@@KAPAV1@XZ");
  *(void **)&construct = GetProcAddressW(interfaces, L"??_FIPI_ExternalInterface@@QAAXXZ");
  ihu_log(L"[site app] functions of the unit: %d %d %d %d", arbiter.make_string != 0,
          notify_install != 0, get_instance != 0, construct != 0);
  if (!arbiter.make_string || !notify_install || !get_instance || !construct) {
    return 0;
  }
  if (!make_interface(get_instance, construct)) {
    ihu_log(L"[site app] no IPI_ExternalInterface");
    return 0;
  }
  arbiter.notify_install = notify_install;
  return 1;
}

static int wait_for_request(const Request *request, DWORD start) {
  while (!__atomic_load_n(&request->is_done, __ATOMIC_ACQUIRE)) {
    if (GetTickCount() - start > REQUEST_TIMEOUT) {
      return 0;
    }
    Sleep(20);
  }
  return 1;
}

/* Returns 0 if the request was taken, which says nothing about how it ends, or
 * SITE_APP_ERROR_.... */
static int request_change(int type, unsigned id, const wchar_t *path) {
  static int is_hanging; /* a request did not return: another one would not either */
  wchar_t id_text[16];
  if (is_hanging) {
    return SITE_APP_ERROR_NO_ANSWER;
  }
  if (!load_arbiter()) {
    return SITE_APP_ERROR_NO_INSTALLER;
  }
  Request *request = ihu_alloc(sizeof *request);
  if (!request) {
    return SITE_APP_ERROR_DISK;
  }
  request->type = type;
  wsprintfW(id_text, L"0x%08X", id);
  arbiter.make_string(&request->info.id, id_text);
  arbiter.make_string(&request->info.path, path);
  DWORD start = GetTickCount();
  if (!host_thread_start(send_request, request)) {
    ihu_free(request);
    return SITE_APP_ERROR_NO_ANSWER;
  }
  if (!wait_for_request(request, start)) {
    is_hanging = 1;
    ihu_log(L"[site app] the request does not return");
    return SITE_APP_ERROR_NO_ANSWER; /* the memory stays: the call may still use it */
  }
  int result = request->result;
  ihu_free(request);
  ihu_log(L"[site app] request %d for 0x%x: 0x%x after %u ms", type, id, result,
          GetTickCount() - start);
  site_app_progress.detail = result;
  return result ? SITE_APP_ERROR_REFUSED : 0;
}

/* ---- Watching an installation. QtArbiter unpacks the package into a folder on another drive,
 * moves that to its place and deletes the package. If something goes wrong, it removes what it has
 * made. ---- */

typedef struct Installation {
  unsigned id;
  unsigned version;
  const wchar_t *package;
  const wchar_t *unpacking; /* the folder on the other drive */
  DWORD started_at;
  DWORD last_sign_at; /* when there was the last sign that it works or is going to */
  int has_begun;
} Installation;

/* Nothing has happened for long. If the package can be deleted, nobody uses it. */
static int withdraw_package(const Installation *installation) {
  if (!DeleteFileW(installation->package)) {
    return 0;
  }
  Sleep(LET_GO);
  return !ihu_file_exists(installation->unpacking);
}

static int look_at_installation(Installation *installation) {
  DWORD now = GetTickCount();
  DWORD elapsed = now - installation->started_at;
  int is_unpacking = ihu_file_exists(installation->unpacking);
  int has_package = ihu_file_exists(installation->package);
  if (is_unpacking) {
    if (!installation->has_begun) {
      ihu_log(L"[site app] +%u ms: it unpacks", elapsed);
    }
    installation->has_begun = 1;
    installation->last_sign_at = now;
    site_app_progress.percent = 60;
    return STILL_AT_WORK;
  }
  if (!has_package && installed_version(installation->id) == installation->version &&
      installed_is_site_app(installation->id)) {
    ihu_log(L"[site app] +%u ms: it is there", elapsed);
    return SITE_APP_DONE;
  }
  if (has_package && !installation->has_begun) {
    installation->last_sign_at = now;
    if (elapsed > START_TIMEOUT && withdraw_package(installation)) {
      ihu_log(L"[site app] nothing within %u s", START_TIMEOUT / 1000);
      return SITE_APP_ERROR_REFUSED;
    }
  } else if (now - installation->last_sign_at > FINISH_TIMEOUT) {
    ihu_log(L"[site app] +%u ms: it was undone", elapsed);
    return SITE_APP_ERROR_ROLLED_BACK;
  }
  return elapsed > INSTALL_TIMEOUT ? SITE_APP_ERROR_NO_ANSWER : STILL_AT_WORK;
}

int installer_install(unsigned id, const wchar_t *package, unsigned version, int is_new) {
  wchar_t unpacking[SITE_APP_PATH_SIZE];
  place_of_unpacking(unpacking, id);
  if (ihu_file_exists(unpacking)) {
    ihu_log(L"[site app] %s is there already", unpacking);
    return SITE_APP_ERROR_BUSY;
  }
  if (!is_new) { /* QtArbiter wants to take over the data folder, so there has to be one */
    wchar_t data[SITE_APP_PATH_SIZE];
    place_of_app(data, id, L"\\data");
    CreateDirectoryW(data, 0);
  }
  int error = request_change(is_new ? INSTALL_APP : UPDATE_APP, id, package);
  if (error) {
    return error;
  }
  DWORD now = GetTickCount();
  Installation installation = {
      .id = id,
      .version = version,
      .package = package,
      .unpacking = unpacking,
      .started_at = now,
      .last_sign_at = now,
  };
  int result = look_at_installation(&installation);
  while (result == STILL_AT_WORK) {
    Sleep(LOOK_INTERVAL);
    result = look_at_installation(&installation);
  }
  return result;
}

/* ---- Watching a removal. The folder of the app goes, and comes back if something went wrong.
 * ---- */

typedef struct Removal {
  const wchar_t *folder;
  DWORD started_at;
  DWORD gone_at;
  int is_gone;
} Removal;

static int look_at_removal(Removal *removal) {
  DWORD now = GetTickCount();
  if (ihu_file_exists(removal->folder)) {
    if (removal->is_gone) {
      return SITE_APP_ERROR_ROLLED_BACK;
    }
    return now - removal->started_at > START_TIMEOUT ? SITE_APP_ERROR_REFUSED : STILL_AT_WORK;
  }
  if (!removal->is_gone) {
    removal->is_gone = 1;
    removal->gone_at = now;
  }
  return now - removal->gone_at > GONE_FOR_GOOD ? SITE_APP_DONE : STILL_AT_WORK;
}

int installer_remove(unsigned id) {
  wchar_t folder[SITE_APP_PATH_SIZE];
  place_of_app(folder, id, L"");
  int error = request_change(REMOVE_APP, id, L"");
  if (error) {
    return error;
  }
  Removal removal = {.folder = folder, .started_at = GetTickCount()};
  int result = look_at_removal(&removal);
  while (result == STILL_AT_WORK) {
    Sleep(LOOK_INTERVAL);
    result = look_at_removal(&removal);
  }
  return result;
}
