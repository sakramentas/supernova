/* SPDX-License-Identifier: MIT
 *
 * The functions of the engine that the runtime (src/runtime) can call: the object __native. The
 * table at the end of bindings.cpp describes each of them.
 */
#pragma once

#include <quickjs.h>

/* Makes the object for a new page. The caller owns it. */
JSValue make_native_object(JSContext *context);
