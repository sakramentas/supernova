/* SPDX-License-Identifier: MIT
 *
 * The arguments that the unit starts the program with.
 */
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

enum { ARGUMENTS_MAX = 17 };

/* Splits the command line at its spaces; "..." keeps spaces, and "" is an empty argument. The
 * first argument is the program's name, as in an ordinary main(). Returns the number of arguments.
 * argv is static and ends with a 0. */
int command_line_split(char ***argv);

#ifdef __cplusplus
}
#endif
