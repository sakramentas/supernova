/* SPDX-License-Identifier: MIT
 *
 * Takes addresses of web sites apart and puts them together. Only https:// is of interest: the
 * head unit lets nothing else out.
 */
#pragma once

enum { URL_HOST_SIZE = 128 };

/* Writes the host of an https:// address, without a port, and returns its length. Any other address
 * and a host that is too long: an empty host and 0. */
int url_host(const char *url, char host[URL_HOST_SIZE]);

/* What follows the host and the port: "/page?x", "?x", "#x" or an empty string. */
const char *url_path(const char *url);

/* Whether two https:// addresses have the same host and port. */
int url_same_origin(const char *a, const char *b);

/* The address that `location`, the value of a Location field with `length` bytes, means on the page
 * `base`. http:// becomes https://. The caller releases it with ihu_free. Returns 0 when there is
 * no memory. */
char *url_follow(const char *base, const char *location, int length);

/* The same address with https:// instead of http://. The caller releases it with ihu_free. Returns
 * 0 when there is no memory. */
char *url_with_https(const char *http_url);
