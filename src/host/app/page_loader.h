/* SPDX-License-Identifier: MIT
 *
 * Between the engine, which wants pages and their parts, and the places where they are: the files
 * of the app, the cache in memory, and the network. It keeps the cookies, follows redirects and
 * unpacks the answers. Everything here runs on the engine's thread.
 */
#pragma once

#include "abi/engine_api.h"

/* EngineHost.fetch and EngineHost.navigate (abi/engine_api.h). Both only take the order. The engine
 * gets the answer from page_loader_work, never while one of its own functions runs. */
void page_loader_fetch(int id, const char *method, const char *url, const char *headers,
                       const void *body, unsigned size, int allow_cached);
void page_loader_navigate(const char *url, int serial, int allow_cached, const char *post_body);

/* Gives the engine everything that has arrived. */
void page_loader_work(const EngineApi *engine);

/* Whether page_loader_work has something to do already. */
int page_loader_has_work(void);
