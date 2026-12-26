// SPDX-License-Identifier: MIT
//
// Addresses.
#pragma once

#include <string>

// The complete address of a link that was found in the document at `base`. The link may be
// complete already, or begin with //, /, ?, or be a path with "." and ".." in it.
std::string join_url(const std::string &base, const std::string &link);
