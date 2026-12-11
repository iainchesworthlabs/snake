// SPDX-License-Identifier: GPL-3.0-or-later
// Built into the font tests when AddressSanitizer is on (CMakeLists.txt). LeakSanitizer asks the program it checks for
// its suppressions, so ctest and a run by hand behave the same with no variable set.

// NOLINTBEGIN(bugprone-reserved-identifier,readability-identifier-naming): the name is the sanitizer's own.
extern "C" const char* __lsan_default_suppressions();

extern "C" const char* __lsan_default_suppressions()
{
    // The system's fontconfig keeps 320 bytes of its configuration and never frees them. The library is named and not
    // a function, because which Qt call loads the configuration first decides the stack. Nothing in this repository
    // calls fontconfig, so no leak of its own can hide here.
    return "leak:libfontconfig.so\n";
}
// NOLINTEND(bugprone-reserved-identifier,readability-identifier-naming)
