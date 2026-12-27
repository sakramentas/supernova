/* SPDX-License-Identifier: MIT
 *
 * How the browser introduces itself to web sites, and to their scripts as navigator.userAgent. Many
 * sites look for "Mobile" to decide which of their pages they send.
 */
#pragma once

#include "host/version.h"

#define USER_AGENT_MOBILE "Mozilla/5.0 (Windows CE 7; ARM; Mobile) Supernova/" SUPERNOVA_VERSION

/* For REQUEST_DESKTOP_SITE. It must not say "Windows CE", which means a telephone to many sites. */
#define USER_AGENT_DESKTOP "Mozilla/5.0 (X11; Linux armv7l) Supernova/" SUPERNOVA_VERSION
