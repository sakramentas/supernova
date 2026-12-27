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

/* With so much in use, garbage is collected in any case. */
constexpr size_t MUCH_MEMORY = MEMORY_LIMIT - (4 << 20);
constexpr size_t MIN_NEW_GARBAGE = 3 << 19;

/* For what a page does when it is left */
constexpr unsigned FAREWELL_LIMIT_MS = 1000;

/* Then a script is taken for one that never ends. After the first time there is less patience with
 * the page. */
constexpr unsigned TIME_LIMIT_MS = 20000;
constexpr unsigned NEXT_TIME_LIMIT_MS = 5000;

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
  engine_.work_limit.start(FAREWELL_LIMIT_MS);
  call("pageLeft");
  drop_context();
  start_time_limit();
}

void ScriptContext::abandon_page() {
  if (context_) {
    drop_context();
  }
}

void ScriptContext::drop_context() {
  for (auto &worker : workers) {
    worker.close();
  }
  JS_FreeValue(context_, hooks_);
  hooks_ = JS_UNDEFINED;
  JS_FreeValue(context_, JS_GetException(context_)); /* it may hold on to the whole page */
  JS_FreeContext(context_);
  context_ = nullptr;
  if (JS_IsJobPending(runtime_)) {
    /* QuickJS has one queue for all contexts: these promises would go on inside the next page. */
    JS_FreeRuntime(runtime_);
    start();
  } else {
    JS_RunGC(runtime_);
  }
}

bool ScriptContext::start_page() {
  const EngineHost &host = engine_.host;
  const unsigned started_at = host.ticks();
  times_stopped_ = 0;
  page_scripts_are_stopped_ = false;
  is_out_of_memory_ = false;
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

/* QuickJS collects garbage when the memory in use has grown by half. From two thirds of the limit
 * on, that would be beyond the limit, so it would never happen again. */
void ScriptContext::collect_garbage_in_time() {
  const size_t planned = JS_GetGCThreshold(runtime_);
  if (planned <= MUCH_MEMORY || planned == garbage_limit_) {
    return;
  }
  const size_t in_use = planned / 3 * 2;
  garbage_limit_ = std::max(MUCH_MEMORY, in_use + MIN_NEW_GARBAGE);
  JS_SetGCThreshold(runtime_, garbage_limit_);
}

/* where: the hook that has failed for want of memory */
bool ScriptContext::memory_is_used_up(const char *where) {
  /* Without these two there is no page at all. What they had made is garbage by now. */
  if (!strcmp(where, "startPage") || !strcmp(where, "renderDocument")) {
    return true;
  }
  JS_RunGC(runtime_);
  return memory_used() > MUCH_MEMORY;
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
  for (int i = 0; i < MAX_JOBS; i++) {
    if (engine_.work_limit.is_over()) {
      times_stopped_ += engine_.work_limit.somebody_leaves() ? 0 : 1;
      return;
    }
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
  const bool is_known = times_stopped_ > 0 || engine_.page.layout_is_hopeless;
  engine_.work_limit.start(is_known ? NEXT_TIME_LIMIT_MS : TIME_LIMIT_MS);
  collect_garbage_in_time();
}

void ScriptContext::stop_page_scripts() {
  log_line(engine_.host, "[engine] this page does not end: its scripts are stopped for good");
  page_scripts_are_stopped_ = true;
  for (auto &worker : workers) {
    worker.close();
  }
  start_time_limit();
  call("stopPageScripts", {JS_NewBool(context_, engine_.page.layout_is_hopeless)});
}

/* QuickJS calls this now and then while a script runs. Returning 1 stops the script. */
int ScriptContext::on_interrupt(JSContext *, void *self) {
  ScriptContext &script = *(ScriptContext *)self;
  WorkLimit &limit = script.engine_.work_limit;
  if (!limit.is_over()) {
    return 0;
  }
  if (limit.somebody_leaves()) {
    return 1; // and so does every other script until the touch has arrived
  }
  log_line(script.engine_.host, "[engine] a script ran for too long and was stopped");
  script.times_stopped_++;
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

  log_line(engine_.host, "[js] %.100s: %.200s %.300s", where, message.c_str(), stack);
  if (engine_.page.first_error.empty()) {
    engine_.page.first_error = error_for_page(message.c_str(), stack);
  }
}

bool ScriptContext::report_exception(JSValueConst value, const char *where) {
  if (!JS_IsException(value)) {
    return false;
  }
  const JsValue error(context_, JS_GetException(context_));
  /* Without any memory, there is not even an error object. */
  if (JS_IsNull(error.get()) && !is_out_of_memory_) {
    is_out_of_memory_ = memory_is_used_up(where);
  }
  if (!engine_.work_limit.somebody_leaves()) { // else it is only our own interruption
    log_error(where, error.get());
  }
  return true;
}

/* QuickJS calls this again, with is_handled, if a handler is added later. */
void ScriptContext::on_unhandled_rejection(JSContext *, JSValueConst, JSValueConst reason,
                                           bool is_handled, void *self) {
  if (!is_handled) {
    ((ScriptContext *)self)->log_error("promise refused", reason);
  }
}
