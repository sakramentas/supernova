/* SPDX-License-Identifier: MIT
 *
 * Cookies: what a site gives us so that it knows us again. They follow RFC 6265 and are stricter
 * in one thing: a site gets its cookies only from its own pages, never from a page of another
 * site.
 *
 * Cookies with a date are kept in data\cookies.txt, the others until the app is closed. Only the
 * engine's thread may call these functions.
 */
#pragma once

/* Takes in a cookie.
 *
 *   url          the address that sends it, or whose page sets it
 *   page         the page that made the request, or 0 when a person goes to a page
 *   line         the value of Set-Cookie or document.cookie; it ends at a line break or zero byte
 *   from_script  a script of the page sets it: it can neither make nor replace a cookie that is
 *                hidden from scripts */
void cookies_store(const char *url, const char *page, const char *line, int from_script);

/* The cookies for a request to `url`, such as "a=1; b=2", or 0 if there are none. The caller
 * releases them with ihu_free. page is as above; for_script leaves out what is hidden from
 * scripts. */
char *cookies_header(const char *url, const char *page, int for_script);

/* Deletes all cookies of all sites, in the file too. */
void cookies_clear(void);

/* Writes the file if something has changed. Unless at_once is set, that waits until nothing has
 * changed for a moment, so it may be called often. */
void cookies_save(int at_once);
