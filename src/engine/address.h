/* SPDX-License-Identifier: MIT
 *
 * What an address tells by itself, before anything is loaded.
 */
#pragma once

#include <string>

/* True if the file name says that a video or a sound is behind this address. A media file with
 * another name is recognised by the host, from the headers of the answer (LOAD_MEDIA). */
bool is_media_url(const std::string &url);

/* The streaming service that an address belongs to, such as ".netflix.com", if its videos cannot
 * play in this browser. Otherwise nullptr. */
const char *locked_streaming_service(const std::string &url);

/* The address for what a person typed into the address bar: supernova://... is one of our own
 * pages. Text that does not look like an address becomes a web search. Returns "" for blank text.
 */
std::string url_from_typed_text(std::string text);
