// SPDX-License-Identifier: MIT
#include "engine/script/modules.h"

#include "engine/engine.h"
#include "engine/script/script_context.h"

/* The full address for the name in an import statement. QuickJS frees the result. */
static char *resolve_module_name(JSContext *context, const char *base, const char *name, void *) {
  const JsValue address = engine_of(context).script.call(
      "resolveModule", {JS_NewString(context, base), JS_NewString(context, name)});
  return js_strdup(context, JsString(context, address.get()).c_str());
}

/* Compiles a module that the runtime has fetched before. Returns nullptr with an exception. */
static JSModuleDef *load_module(JSContext *context, const char *address, void *) {
  const JsValue source =
      engine_of(context).script.call("moduleSource", {JS_NewString(context, address)});
  if (!source.is_string()) {
    JS_ThrowReferenceError(context, "no module %s", address);
    return nullptr;
  }
  const JsString text(context, source.get());
  const JsValue module(context, JS_Eval(context, text.c_str(), text.size(), address,
                                        JS_EVAL_TYPE_MODULE | JS_EVAL_FLAG_COMPILE_ONLY));
  if (module.is_exception()) {
    return nullptr;
  }
  /* The context has a list of its modules and keeps this one, so our reference may go. */
  return (JSModuleDef *)JS_VALUE_GET_PTR(module.get());
}

/* import(): the script has got its promise already, the text may still be on its way. */
static void start_dynamic_import(JSContext *context, const char *base, const char *name,
                                 JSValue token, JSValueConst, void *) {
  engine_of(context).script.call_from_script(
      "importModule", {JS_NewString(context, base), JS_NewString(context, name), token});
}

void finish_dynamic_import(JSContext *context, const char *base, const char *name,
                           JSValueConst token) {
  JSValue promise = JS_LoadModule(context, base, name, JS_UNDEFINED);
  JSValue exception = JS_IsException(promise) ? JS_GetException(context) : JS_UNDEFINED;
  JS_FinishDynamicImport(context, JS_DupValue(context, token), promise, exception);
}

void install_module_loader(JSRuntime *runtime) {
  JS_SetModuleLoaderFunc(runtime, resolve_module_name, load_module, nullptr);
  JS_SetDynamicImportFunc(runtime, start_dynamic_import, nullptr);
}
