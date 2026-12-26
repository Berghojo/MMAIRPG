#pragma once

#include <string>

namespace mm {

/** From here on every way the program can fail leaves a note in `file`; `visible` also shows it on the screen. */
void watchForFailures(const std::string& file, bool visible);
void reportFailure(const std::string& what);

}  // namespace mm
