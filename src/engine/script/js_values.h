/* SPDX-License-Identifier: MIT
 *
 * QuickJS counts references by hand. These two types give a value back when they go out of scope.
 */
#pragma once

#include <cstddef>
#include <quickjs.h>

/* Owns one reference to a JavaScript value. */
class JsValue {
public:
  JsValue(JSContext *context, JSValue value) : context_(context), value_(value) {}

  JsValue(JsValue &&other) : context_(other.context_), value_(other.value_) {
    other.value_ = JS_UNDEFINED;
  }

  JsValue(const JsValue &) = delete;
  JsValue &operator=(const JsValue &) = delete;

  ~JsValue() { JS_FreeValue(context_, value_); }

  /* Still owned by this object. */
  JSValueConst get() const { return value_; }

  bool is_string() const { return JS_IsString(value_); }

  bool is_exception() const { return JS_IsException(value_); }

  bool to_bool() const { return JS_ToBool(context_, value_) > 0; }

  int to_int() const {
    int32_t number = 0;
    JS_ToInt32(context_, &number, value_);
    return number;
  }

private:
  JSContext *context_;
  JSValue value_;
};

/* The UTF-8 text of a JavaScript value. Values without one (their toString() throws) read as "". */
class JsString {
public:
  JsString(JSContext *context, JSValueConst value)
      : context_(context), text_(JS_ToCStringLen(context, &size_, value)) {}

  JsString(const JsString &) = delete;
  JsString &operator=(const JsString &) = delete;

  ~JsString() { JS_FreeCString(context_, text_); }

  const char *c_str() const { return text_ ? text_ : ""; }

  size_t size() const { return text_ ? size_ : 0; }

private:
  JSContext *context_;
  size_t size_ = 0;
  const char *text_;
};
