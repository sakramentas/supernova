// SPDX-License-Identifier: MIT
//
// The steps on the command line of the desktop program: what a person would do with a finger, and
// looks at the result.
#pragma once

#include <string>

// Is there such a step, and are its arguments of the right kind? Writes a message when not.
bool check_step(const std::string &step);

// Carries out a step like "tap:100,200". Returns false after a message when it fails.
bool run_step(const std::string &step);

// The part of the help text about the steps.
void print_steps_help();
