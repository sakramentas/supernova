/* SPDX-License-Identifier: MIT
 *
 * See library.h.
 */
#include "host/system/library.h"

int library_load(const wchar_t *part, const wchar_t *dll, const LibraryFunction *functions,
                 int count) {
  HANDLE library = LoadLibraryW(dll);
  if (!library) {
    ihu_log(L"[%s] %s: error %u", part, dll, GetLastError());
    return LIBRARY_NOT_FOUND;
  }
  int result = LIBRARY_COMPLETE;
  for (int i = 0; i < count; i++) {
    void *function = GetProcAddressW(library, functions[i].name);
    if (!function) {
      ihu_log(L"[%s] no %s", part, functions[i].name);
      result = LIBRARY_FUNCTION_MISSING - i;
    }
    *(void **)functions[i].pointer = function;
  }
  return result;
}
