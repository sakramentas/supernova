/* SPDX-License-Identifier: MIT
 *
 * Objects that the unit's C++ libraries can call back.
 *
 * The unit's libraries want an object of an abstract class of theirs. For the compiler that built
 * them such an object is a pointer to a table with its virtual functions, a destructor first. We
 * have no headers of these classes and do not know how many functions they have. So the table has
 * more entries than were ever seen, and each one that is of no interest leads to a function that
 * does nothing.
 */
#pragma once

typedef struct CallbackObject {
  void *const *methods;
} CallbackObject;

enum { CALLBACK_TABLE_SIZE = 24 };

/* A table in which only the third function is of interest. It is so in two of the classes that we
 * use. */
#define CALLBACK_TABLE(third, others)                                                              \
  {                                                                                                \
    others, others, third, others, others, others, others, others, others, others, others, others, \
        others, others, others, others, others, others, others, others, others, others, others,    \
        others                                                                                     \
  }

/* A bool of C++ is only the lowest byte of the register it comes in. */
#define CXX_BOOL(value) (((value) & 0xff) != 0)
