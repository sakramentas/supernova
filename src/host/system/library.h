/* SPDX-License-Identifier: MIT
 *
 * Functions of the head unit's DLLs, found by name while the program runs.
 *
 * The program could also be linked with these DLLs. But then a unit that lacks a single function
 * would refuse to start it. Found this way, a missing function is a line in the log and one
 * feature less.
 */
#pragma once

#include <ihu/ihu.h>

#ifdef __cplusplus
extern "C" {
#endif

/* pointer is the address of a function pointer that gets the function called name. C++ functions
 * are listed under the name that Microsoft's compiler gave them. */
typedef struct LibraryFunction {
  void *pointer;
  const wchar_t *name;
} LibraryFunction;

enum { LIBRARY_COMPLETE = 0, LIBRARY_NOT_FOUND = -1, LIBRARY_FUNCTION_MISSING = -2 };

/* Loads a DLL, which stays loaded, and looks up count functions. What is missing goes to the log
 * under the name of the part of the program that asks, as in "[net] no FwpmFilterAdd0".
 *
 * Returns LIBRARY_COMPLETE, LIBRARY_NOT_FOUND, or LIBRARY_FUNCTION_MISSING - i, where i is the
 * place of the last missing function in the list. Any thread. */
int library_load(const wchar_t *part, const wchar_t *dll, const LibraryFunction *functions,
                 int count);

#define LIBRARY_LOAD(part, dll, functions)                                                         \
  library_load(part, dll, functions, (int)(sizeof(functions) / sizeof *(functions)))

#ifdef __cplusplus
}
#endif
