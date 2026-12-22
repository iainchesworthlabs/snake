# SPDX-License-Identifier: GPL-3.0-or-later

# snake::profiling: Tracy's zones and the switch that starts the profiler (docs/profiling.md). (libs/profile is something
# else: the player's names, scores and settings.) With ICL_ENABLE_TRACY on the zones are Tracy's and profiling::start()
# starts its client; with it off they are empty and Tracy need not be installed. The choice is a directory and a source
# file, not a macro: tracy/ or none/ for snake/profiling/zones.hpp, control_tracy.cpp or control_none.cpp.
if(ICL_ENABLE_TRACY AND NOT ICL_TRACY_IN_PROCESS)
    set(profiling_variant tracy)
else()
    set(profiling_variant none)
endif()

add_library(snake_profiling STATIC "src/control_${profiling_variant}.cpp")
add_library(snake::profiling ALIAS snake_profiling)
target_include_directories(snake_profiling
    PUBLIC
        "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
        "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/${profiling_variant}>")
target_compile_features(snake_profiling PUBLIC cxx_std_23)
# icl::tracy is PUBLIC: the zones of a target that links this one are Tracy's macros, and need its headers and its
# definitions (the ones the client was built with come from Tracy::TracyClient itself; cmake/ports/tracy).
target_link_libraries(snake_profiling
    PUBLIC icl::tracy
    PRIVATE icl::warnings icl::hardening icl::coverage)

if(SNAKE_BUILD_TESTS)
    add_subdirectory(tests)
endif()
