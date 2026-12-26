// SPDX-License-Identifier: MIT
#include "engine/script/script_context.h"

#include <cstring>
#include <string>

#include "engine/engine.h"
#include "engine/log.h"
#include "engine/script/bindings.h"
#include "engine/script/modules.h"

namespace {

/* The host's thread for the engine has 1 MB. */
constexpr size_t STACK_LIMIT = 600 << 10;

/* A page that wants more gets an error, instead of taking the head unit's memory. */
constexpr size_t MEMORY_LIMIT = 32 << 20;

/* Then a script is taken for one that never ends. */
constexpr unsigned TIME_LIMIT_MS = 20000;

/* Promises can wake each other without end, quicker than the clock moves. */
constexpr int MAX_JOBS = 100000;

/* The first error is shown on the page if nothing else is, so it has to be short. */
constexpr size_t MAX_ERROR_MESSAGE = 260;
constexpr size_t MAX_ERROR_PLACE = 140;

std::string error_for_page(const char *message, const char *stack) {
  std::string text = std::string(message).substr(0, MAX_ERROR_MESSAGE);
  if (*stack) {
    const std::string innermost_call(stack, strcspn(stack, "\n"));
    text += "\n" + innermost_call.substr(0, MAX_ERROR_PLACE);
  }
  return text;
}

void delete_property(JSContext *context, JSValueConst object, const char *name) {
  const JSAtom atom = JS_NewAtom(context, name);
  JS_DeleteProperty(context, object, atom, 0);
  JS_FreeAtom(context, atom);
}

} // namespace

/* ---- life ---- */

bool ScriptContext::start() {
  runtime_ = JS_NewRuntime();
  if (!runtime_) {
    return false;
  }
  JS_SetMaxStackSize(runtime_, STACK_LIMIT);
  JS_SetMemoryLimit(runtime_, MEMORY_LIMIT);
  JS_SetInterruptHandler(runtime_, on_interrupt, this);
  JS_SetHostPromiseRejectionTracker(runtime_, on_unhandled_rejection, this);
  install_module_loader(runtime_);
  return true;
}

void ScriptContext::end_page() {
  if (!context_) {
    return;
  }
  /* This also runs all that is waiting for promises: QuickJS has one queue for all contexts, and
   * what is left in it would go on inside the next page. */
  call("pageLeft");
  JS_FreeValue(context_, hooks_);
  hooks_ = JS_UNDEFINED;
  JS_FreeContext(context_);
  context_ = nullptr;
  JS_RunGC(runtime_);
}

bool ScriptContext::start_page() {
  const EngineHost &host = engine_.host;
  const unsigned started_at = host.ticks();
  context_ = JS_NewContext(runtime_);
  if (!context_) {
    return false;
  }
  JS_SetContextOpaque(context_, &engine_);
  const JsValue global(context_, JS_GetGlobalObject(context_));
  JS_SetPropertyStr(context_, global.get(), "__native", make_native_object(context_));

  const JsValue result(context_, run_page_runtime());
  const bool failed = report_exception(result.get(), "runtime");

  hooks_ = JS_GetPropertyStr(context_, global.get(), "__hooks");
  /* The page's scripts have no business with them. */
  delete_property(context_, global.get(), "__native");
  delete_property(context_, global.get(), "__hooks");
  run_jobs();

  log_line(host, "[engine] a new world in %u ms", host.ticks() - started_at);
  return !failed && JS_IsObject(hooks_);
}

JSValue ScriptContext::run_page_runtime() {
  const EngineHost &host = engine_.host;
  if (!bytecode_) {
    bytecode_ = host.read_file("runtime.bin", &bytecode_size_);
  }
  if (bytecode_) {
    JSValue code =
        JS_ReadObject(context_, (const uint8_t *)bytecode_, bytecode_size_, JS_READ_OBJ_BYTECODE);
    return JS_IsException(code) ? code : JS_EvalFunction(context_, code);
  }

  /* The package always holds the bytecode, because parsing the source for every page is slow. The
   * source is for work on the runtime. */
  unsigned size = 0;
  void *file = host.read_file("runtime.js", &size);
  if (!file) {
    log_line(host, "[engine] no runtime");
    return JS_UNDEFINED;
  }
  const std::string source((const char *)file, size); // JS_Eval wants a zero at the end
  host.release(file);
  return JS_Eval(context_, source.c_str(), source.size(), "runtime.js", JS_EVAL_TYPE_GLOBAL);
}

size_t ScriptContext::memory_used() const {
  JSMemoryUsage usage;
  JS_ComputeMemoryUsage(runtime_, &usage);
  return (size_t)usage.malloc_size;
}

/* ---- calls ---- */

JsValue ScriptContext::call_from_script(const char *hook,
                                        std::initializer_list<JSValue> arguments) {
  const JsValue function(context_, JS_GetPropertyStr(context_, hooks_, hook));
  JSValue result = JS_UNDEFINED;
  if (JS_IsFunction(context_, function.get())) {
    result = JS_Call(context_, function.get(), hooks_, (int)arguments.size(),
                     const_cast<JSValue *>(arguments.begin()));
  }
  if (report_exception(result, hook)) {
    result = JS_UNDEFINED;
  }
  for (const JSValue &argument : arguments) {
    JS_FreeValue(context_, argument);
  }
  return JsValue(context_, result);
}

JsValue ScriptContext::call(const char *hook, std::initializer_list<JSValue> arguments) {
  const unsigned started_at = engine_.host.ticks();
  JsValue result = call_from_script(hook, arguments);
  run_jobs();
  time_spent_ms_ += engine_.host.ticks() - started_at;
  return result;
}

void ScriptContext::run_jobs() {
  for (int i = 0; i < MAX_JOBS && !is_out_of_time(); i++) {
    JSContext *context;
    const int result = JS_ExecutePendingJob(runtime_, &context);
    if (result == 0) {
      return;
    }
    if (result < 0) {
      report_exception(JS_EXCEPTION, "promise");
    }
  }
}

/* ---- scripts that do not end ---- */

void ScriptContext::start_time_limit() {
  time_limit_start_ = engine_.host.ticks();
}

bool ScriptContext::is_out_of_time() const {
  return engine_.host.ticks() - time_limit_start_ >= TIME_LIMIT_MS;
}

/* QuickJS calls this now and then while a script runs. Returning 1 stops the script. */
int ScriptContext::on_interrupt(JSContext *, void *self) {
  ScriptContext &script = *(ScriptContext *)self;
  if (!script.is_out_of_time()) {
    return 0;
  }
  log_line(script.engine_.host, "[engine] a script ran for %u s and was stopped",
           TIME_LIMIT_MS / 1000);
  script.start_time_limit(); // what is called next gets its own time
  return 1;
}

/* ---- errors ---- */

void ScriptContext::log_error(const char *where, JSValueConst error) {
  const JsString message(context_, error);
  const JsValue stack_value(context_, JS_GetPropertyStr(context_, error, "stack"));
  const JsString stack_text(context_, stack_value.get());
  /* Scripts may throw anything, also things without a stack. */
  const char *stack = stack_value.is_string() ? stack_text.c_str() : "";

  log_line(engine_.host, "[js] %s: %s %.300s", where, message.c_str(), stack);
  if (engine_.page.first_error.empty()) {
    engine_.page.first_error = error_for_page(message.c_str(), stack);
  }
}

bool ScriptContext::report_exception(JSValueConst value, const char *where) {
  if (!JS_IsException(value)) {
    return false;
  }
  const JsValue error(context_, JS_GetException(context_));
  log_error(where, error.get());
  return true;
}

/* QuickJS calls this again, with is_handled, if a handler is added later. */
void ScriptContext::on_unhandled_rejection(JSContext *, JSValueConst, JSValueConst reason,
                                           bool is_handled, void *self) {
  if (!is_handled) {
    ((ScriptContext *)self)->log_error("promise refused", reason);
  }
}
