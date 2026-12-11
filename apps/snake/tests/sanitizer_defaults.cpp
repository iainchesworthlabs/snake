// SPDX-License-Identifier: GPL-3.0-or-later
// Built into the Qt programs of a sanitizer build (snake_add_sanitizer_defaults in ../CMakeLists.txt). A sanitizer asks
// the program it checks for its defaults, so ctest and a run by hand behave the same with no variable set. The matching
// variable (LSAN_OPTIONS, TSAN_OPTIONS) still overrides them.

// NOLINTBEGIN(bugprone-reserved-identifier,readability-identifier-naming): the names are the sanitizers' own.
extern "C" const char* __lsan_default_suppressions();
extern "C" const char* __tsan_default_options();

extern "C" const char* __lsan_default_suppressions()
{
    // The system's fontconfig keeps 320 bytes of its configuration and never frees them. The library is named and not
    // a function, because which Qt call loads the configuration first decides the stack. Nothing in this repository
    // calls fontconfig, so no leak of its own can hide here.
    return "leak:libfontconfig.so\n";
}

extern "C" const char* __tsan_default_options()
{
    // The prebuilt Qt libraries are not instrumented. The file says what is dropped and why.
    return "suppressions='" SNAKE_TSAN_SUPPRESSIONS "'";
}
// NOLINTEND(bugprone-reserved-identifier,readability-identifier-naming)
