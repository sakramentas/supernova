/* SPDX-License-Identifier: MIT
 *
 * How long the engine may work on a page before it has to look up again.
 *
 * The engine has one thread. While a script runs or a page is laid out, nothing else happens in
 * the window, and some pages would go on for ever. So both ask now and then whether it is enough.
 * It is when the time is over, or when a person has pressed a button that leads away from the page:
 * then nobody needs the result any more.
 */
#pragma once

#include "abi/engine_api.h"

class Shell;

class WorkLimit {
public:
  WorkLimit(const EngineHost &host, const Shell &shell) : host_(host), shell_(shell) {}

  /* The time counts from here. */
  void start(unsigned ms);

  /* Cheap enough for the innermost loops. Once it is true, it stays so until the next start(). */
  bool is_over();

  /* What the last is_over() was about. */
  bool somebody_leaves() const { return somebody_leaves_; }

private:
  const EngineHost &host_;
  const Shell &shell_;
  unsigned started_at_ = 0;
  unsigned duration_ms_ = 0;
  unsigned questions_ = 0;
  bool is_over_ = false;
  bool somebody_leaves_ = false;
};
