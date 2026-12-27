// SPDX-License-Identifier: MIT
#pragma once
#include <quickjs.h>
struct Engine;
JSValue copy_worker_message(JSContext *context, JSValueConst, int, JSValueConst *arguments);

// One classic blob worker. The engine thread drives short, bounded turns. A separate VM
// keeps the DOM, the file and network bindings and all page objects out of the worker.
class ScriptWorker {
public:
  int id = 0;
  void close();
  JSValue step(JSContext *page, Engine &engine, int number, JSValueConst input,
               const char *bootstrap, size_t length);

private:
  JSRuntime *runtime_ = nullptr;
  JSContext *context_ = nullptr;
  JSValue dispatch_ = JS_UNDEFINED;
  Engine *engine_ = nullptr;
  unsigned start_ = 0;
  unsigned budget_ = 0;
  static int interrupt(JSContext *, void *);
  JSValue exchange(JSContext *page, JSValueConst input, const char *bootstrap, size_t length);
};
