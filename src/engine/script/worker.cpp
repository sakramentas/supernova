// SPDX-License-Identifier: MIT
#include "engine/script/worker.h"

#include "engine/engine.h"
#include "engine/script/js_values.h"

namespace {
constexpr unsigned MAX_BYTES = 6 << 20;
constexpr unsigned MAX_SCRIPT = 1 << 20;
constexpr unsigned MAX_MESSAGE = 256 << 10;

// A worker shares the engine's thread: while it works, the page stands still, as it does for one of
// its own scripts. Whoever ends it too early leaves the page without the answer it waits for.
constexpr unsigned MAX_TURN_MS = 2000;

// Only data produced immediately above by this VM crosses the boundary. No external byte
// streams, bytecode, pointers or shared memory. Preserve typed arrays, aliases and cycles.
JSValue copy_value(JSContext *from, JSContext *to, JSValueConst value) {
  size_t length = 0;
  uint8_t *bytes = JS_WriteObject(from, &length, value, JS_WRITE_OBJ_REFERENCE);
  if (!bytes) {
    if (from == to) {
      return JS_EXCEPTION;
    }
    JS_FreeValue(from, JS_GetException(from));
    return JS_ThrowTypeError(to, "Cannot clone worker message");
  }
  const JSValue copy = length <= MAX_MESSAGE
                           ? JS_ReadObject(to, bytes, length, JS_READ_OBJ_REFERENCE)
                           : JS_ThrowRangeError(to, "Worker message exceeds 256 KiB");
  js_free(from, bytes);
  return copy;
}
} // namespace

JSValue copy_worker_message(JSContext *context, JSValueConst, int, JSValueConst *arguments) {
  const JSValue copy = copy_value(context, context, arguments[0]);
  if (JS_IsException(copy)) {
    return JS_EXCEPTION;
  }
  // The runtime checks the transfer list before the snapshot. No shared buffers are supported.
  int64_t count = 0;
  if (JS_GetLength(context, arguments[1], &count) < 0) {
    JS_FreeValue(context, copy);
    return JS_EXCEPTION;
  }
  for (int64_t i = 0; i < count && i < 64; ++i) {
    const JsValue item(context, JS_GetPropertyUint32(context, arguments[1], (uint32_t)i));
    if (JS_IsArrayBuffer(item.get()) && !JS_IsImmutableArrayBuffer(item.get())) {
      JS_DetachArrayBuffer(context, item.get());
    }
  }
  return copy;
}

int ScriptWorker::interrupt(JSContext *, void *opaque) {
  const auto &worker = *static_cast<ScriptWorker *>(opaque);
  return worker.engine_->host.ticks() - worker.start_ >= MAX_TURN_MS ||
         worker.engine_->work_limit.is_over();
}

void ScriptWorker::close() {
  if (context_) {
    JS_FreeValue(context_, dispatch_);
    JS_FreeContext(context_);
  }
  if (runtime_) {
    JS_FreeRuntime(runtime_);
  }
  *this = ScriptWorker{};
}

JSValue ScriptWorker::step(JSContext *page, Engine &engine, int number, JSValueConst input,
                           const char *bootstrap, size_t length) {
  engine_ = &engine;
  start_ = engine.host.ticks();
  if (bootstrap) {
    if (runtime_ || !(runtime_ = JS_NewRuntime())) {
      return JS_NULL;
    }
    id = number;
    JS_SetMaxStackSize(runtime_, 192 << 10);
    JS_SetMemoryLimit(runtime_, MAX_BYTES);
    JS_SetCanBlock(runtime_, false);
    JS_SetInterruptHandler(runtime_, interrupt, this);
    context_ = JS_NewContext(runtime_);
    if (!context_) {
      close();
      return JS_NULL;
    }
  }
  if (!context_) {
    return JS_NULL;
  }
  JS_UpdateStackTop(runtime_);
  const JSValue reply = exchange(page, input, bootstrap, length);
  // exchange's temporary JS handles must be gone before freeing their runtime.
  if (JS_IsNull(reply) || JS_IsException(reply)) {
    close();
  }
  return reply;
}

JSValue ScriptWorker::exchange(JSContext *page, JSValueConst input, const char *bootstrap,
                               size_t length) {
  if (bootstrap) {
    const JsString source(page, input);
    if (source.size() > MAX_SCRIPT) {
      return JS_NULL;
    }
    const JsValue global(context_, JS_GetGlobalObject(context_));
    JS_SetPropertyStr(context_, global.get(), "copyMessage",
                      JS_NewCFunction(context_, copy_worker_message, "copyMessage", 2));
    dispatch_ = JS_Eval(context_, bootstrap, length, "worker-init", JS_EVAL_TYPE_GLOBAL);
    if (JS_IsException(dispatch_)) {
      return JS_NULL;
    }
    const JsValue loaded(
        context_, JS_Eval(context_, source.c_str(), source.size(), "worker", JS_EVAL_TYPE_GLOBAL));
    if (loaded.is_exception()) {
      // As in every browser, the page hears of the error and the worker lives on.
      const JsValue error(context_, JS_GetException(context_));
      if (JS_IsUncatchableError(error.get())) {
        return JS_NULL;
      }
      JSValue report[] = {JS_UNDEFINED, error.get()};
      const JsValue told(context_, JS_Call(context_, dispatch_, JS_UNDEFINED, 2, report));
      if (told.is_exception()) {
        return JS_NULL;
      }
    }
  } else {
    const JsValue message(context_, copy_value(page, context_, input));
    if (message.is_exception()) {
      return JS_NULL;
    }
    JSValue arg = message.get();
    const JsValue sent(context_, JS_Call(context_, dispatch_, JS_UNDEFINED, 1, &arg));
    if (sent.is_exception()) {
      return JS_NULL;
    }
  }
  while (JS_IsJobPending(runtime_)) {
    JSContext *job = nullptr;
    if (interrupt(context_, this) || JS_ExecutePendingJob(runtime_, &job) < 0) {
      return JS_NULL;
    }
  }
  const JsValue result(context_, JS_Call(context_, dispatch_, JS_UNDEFINED, 0, nullptr));
  if (result.is_exception() || interrupt(context_, this)) {
    return JS_NULL;
  }
  const JSValue output = copy_value(context_, page, result.get());
  if (JS_IsException(output)) {
    JS_FreeValue(page, JS_GetException(page));
    return JS_NULL;
  }
  return output;
}
