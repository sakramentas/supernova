/* SPDX-License-Identifier: MIT
 *
 * Between the engine, which wants pages and their parts, and the places where they are: the files
 * of the app, the cache in memory, and the network. It keeps the cookies, follows redirects and
 * unpacks the answers. Everything here runs on the engine's thread.
 */
#pragma once

#include "abi/engine_api.h"
#include "host/app/error_page.h"

/* EngineHost.fetch and EngineHost.navigate (abi/engine_api.h). Both only take the order. The engine
 * gets the answer from page_loader_work, never while one of its own functions runs. */
void page_loader_fetch(int id, const char *method, const char *url, const char *headers,
                       const void *body, unsigned size, int options);
void page_loader_navigate(const char *url, int serial, int options, const char *post_body);

/* Gives the engine everything that has arrived. */
void page_loader_work(const EngineApi *engine);

/* The engine has failed, whatever it was doing, and is about to start anew: forgets everything that
 * was meant for the old one. The first page that the new one asks for is replaced by an explanation
 * in the place of the page that was open. details: a line for whoever looks for the reason. Not to
 * be called before the old engine's thread has ended. */
void page_loader_engine_failed(EngineFailure failure, const char *details);

/* Whether page_loader_work has something to do already. */
int page_loader_has_work(void);
