/* SPDX-License-Identifier: MIT */
#include "host/util/coredll.h"

void *coredll_function(const wchar_t *name) {
  static HANDLE coredll;
  if (!coredll) {
    coredll = LoadLibraryW(L"coredll.dll");
  }
  return coredll ? GetProcAddressW(coredll, name) : 0;
}
