/* SPDX-License-Identifier: MIT
 *
 * The JavaScript engine (QuickJS) with the runtime and the scripts of the open page in it.
 *
 * Every page gets a new JavaScript world. First the runtime (src/runtime) runs in it. It finds the
 * engine's functions in the object __native (bindings.h) and leaves an object __hooks behind, whose
 * functions the engine calls. Neither can be seen by the page's own scripts.
 */
#pragma once

#include "engine/script/js_values.h"
#include "engine/script/worker.h"

#include <cstddef>
#include <initializer_list>

struct Engine;

class ScriptContext {
public:
  /* The scripts reach every part of the engine through the bindings. */
  explicit ScriptContext(Engine &engine) : engine_(engine) {}

  /* Prepares QuickJS. Returns false if there is no memory for it. */
  bool start();

  /* Makes a new world for a page. Returns false if the runtime does not work. */
  bool start_page();

  /* Tells the page that it is left, so that it can store what it has not stored yet, and throws its
   * world away. To be called while the engine still has the state of this page. */
  void end_page();

  /* The same without a word to the page: there may not even be the memory for that. */
  void abandon_page();

  /* There is a page with scripts. False until the first one has come. */
  bool is_running() const { return context_ != nullptr; }

  ScriptWorker workers[2];

  JSContext *context() const { return context_; }

  /* Calls a function of __hooks and then all that is waiting for promises. Takes over the
   * arguments. An exception is logged; the result is then undefined. */
  JsValue call(const char *hook, std::initializer_list<JSValue> arguments = {});

  /* The same for calls out of a running script, which goes on before any promise does. */
  JsValue call_from_script(const char *hook, std::initializer_list<JSValue> arguments);

  /* If the value stands for an exception: logs it and returns true. where: what was running. */
  bool report_exception(JSValueConst value, const char *where);

  /* Scripts may work from here until a time limit. To be called whenever the host calls the
   * engine. */
  void start_time_limit();

  /* Scripts of this page have reached the time limit more than once. */
  bool never_ends() const { return times_stopped_ > 1; }

  /* The page has used up the memory for scripts, and nothing in it can be done without. */
  bool is_out_of_memory() const { return is_out_of_memory_; }

  /* The page's own scripts do not get another turn. */
  void stop_page_scripts();

  bool page_scripts_are_stopped() const { return page_scripts_are_stopped_; }

  /* Milliseconds in scripts since reset_time_spent(). */
  unsigned time_spent_ms() const { return time_spent_ms_; }

  void reset_time_spent() { time_spent_ms_ = 0; }

  size_t memory_used() const;

private:
  static int on_interrupt(JSContext *context, void *self);
  static void on_unhandled_rejection(JSContext *context, JSValueConst promise, JSValueConst reason,
                                     bool is_handled, void *self);

  void drop_context();
  void run_jobs();
  void collect_garbage_in_time();
  bool memory_is_used_up(const char *where);
  JSValue run_page_runtime();
  void log_error(const char *where, JSValueConst error);

  Engine &engine_;
  JSRuntime *runtime_ = nullptr;
  JSContext *context_ = nullptr;
  JSValue hooks_ = JS_UNDEFINED;

  /* The runtime as QuickJS bytecode; read once and kept for the following pages. */
  void *bytecode_ = nullptr;
  unsigned bytecode_size_ = 0;

  unsigned time_spent_ms_ = 0;

  /* Of the open page */
  int times_stopped_ = 0;
  bool page_scripts_are_stopped_ = false;
  bool is_out_of_memory_ = false;
  size_t garbage_limit_ = 0; /* what collect_garbage_in_time() has set last */
};

/* The engine that a script belongs to. For functions that QuickJS calls. */
inline Engine &engine_of(JSContext *context) {
  return *(Engine *)JS_GetContextOpaque(context);
}
