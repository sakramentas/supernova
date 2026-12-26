/* SPDX-License-Identifier: MIT
 *
 * The language that a person has chosen in the settings of the browser. It is a file in the app's
 * data folder with nothing but a code in it, such as "pt-BR". Sites are asked for their pages in
 * this language (Accept-Language), and a new site app gets a copy of the file.
 */
#pragma once

#define LANGUAGE_FILE "language.txt"

/* Reads the file. Must be called at the start and when the file has been written. One thread at a
 * time may call it, while the others go on using the functions below. */
void language_load(void);

/* The code, or an empty string if nobody has chosen a language or the file has something else in
 * it. Any thread. The text stays valid until the language has changed twice. */
const char *language_code(void);

/* The value of the field Accept-Language, such as "pt-BR,pt;q=0.9,en;q=0.8". Any thread, as
 * above. */
const char *language_accept_value(void);
