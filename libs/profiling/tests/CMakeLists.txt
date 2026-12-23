# SPDX-License-Identifier: GPL-3.0-or-later
add_executable(snake_profiling_tests test_profiling.cpp)
target_link_libraries(snake_profiling_tests
    PRIVATE snake::profiling Catch2::Catch2WithMain icl::warnings icl::coverage)
catch_discover_tests(snake_profiling_tests PROPERTIES LABELS unit)
