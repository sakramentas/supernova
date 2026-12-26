/* SPDX-License-Identifier: MIT
 *
 * ES modules: import and export statements, and import().
 *
 * QuickJS wants the text of a module at once, but on the web it has to be fetched. So the runtime
 * fetches a module with everything that it imports before the module is started. The functions here
 * only ask the runtime for names and texts (hooks resolveModule, moduleSource and importModule).
 */
#pragma once

#include <quickjs.h>

/* The scripts of this runtime can use modules. */
void install_module_loader(JSRuntime *runtime);

/* The second half of import(). The runtime has fetched the module `name` for the script `base` and
 * `token` is what the hook importModule was given. Keeps the promise that the script waits for. */
void finish_dynamic_import(JSContext *context, const char *base, const char *name,
                           JSValueConst token);
