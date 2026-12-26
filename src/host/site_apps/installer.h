/* SPDX-License-Identifier: MIT
 *
 * Asks the unit's app manager, QtArbiter, to install or remove an app, as it does with apps that
 * come over the air. It takes a request and never tells how it ended, so that is seen from the
 * files that come and go on the drives.
 *
 * What the request looks like, and how to watch it, was learnt from docs/qtarbiter.md of aaayd's
 * SPAppstore, where it works in a car. This code is written anew.
 *
 * The functions take up to some minutes and belong on a worker thread. They return SITE_APP_DONE or
 * one of SITE_APP_ERROR_... (abi/engine_api.h).
 */
#pragma once

#include <ihu/ihu.h>

/* package: the archive; QtArbiter deletes it at the end. version: what its manifest says. is_new:
 * the unit has no app with this id yet; otherwise it is updated and keeps its data. */
int installer_install(unsigned id, const wchar_t *package, unsigned version, int is_new);

int installer_remove(unsigned id);
