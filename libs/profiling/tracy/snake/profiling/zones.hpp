// SPDX-License-Identifier: GPL-3.0-or-later
// The profiling macros with Tracy's client (libs/profiling/CMakeLists.txt picks this directory when ICL_ENABLE_TRACY
// is on; ../../none/ has the same names, empty). docs/profiling.md says where zones go and how they are named.
//
// The client is built with TRACY_MANUAL_LIFETIME (cmake/ports/tracy), so it does not exist until profiling::start(),
// and touching it before then is an error. Every macro here asks TracyIsStarted first: one atomic load when profiling
// is off.
#pragma once

#include <tracy/Tracy.hpp>

/// A zone from here to the end of the scope, named by a string literal: "area: what", such as "store: open".
#define SNAKE_PROFILE_ZONE(name) ZoneNamedN(TracyConcat(snake_profile_zone_, __LINE__), name, TracyIsStarted)

/// One frame of the window: Tracy's frame bar, and the unit its statistics are in.
#define SNAKE_PROFILE_FRAME()                                                                                          \
    do                                                                                                                 \
    {                                                                                                                  \
        if (TracyIsStarted)                                                                                            \
        {                                                                                                              \
            FrameMark;                                                                                                 \
        }                                                                                                              \
    } while (false)

/// A value over time (a string literal name and a number), such as the GPU time of a frame in milliseconds.
#define SNAKE_PROFILE_PLOT(name, value)                                                                                \
    do                                                                                                                 \
    {                                                                                                                  \
        if (TracyIsStarted)                                                                                            \
        {                                                                                                              \
            TracyPlot(name, value);                                                                                    \
        }                                                                                                              \
    } while (false)

/// A message whose text is put together as the game runs, from its characters and their number: the name of a screen.
/// As with a zone, never a player's name or score.
#define SNAKE_PROFILE_MESSAGE_TEXT(text, size)                                                                         \
    do                                                                                                                 \
    {                                                                                                                  \
        if (TracyIsStarted)                                                                                            \
        {                                                                                                              \
            TracyMessage(text, size);                                                                                  \
        }                                                                                                              \
    } while (false)

/// A message on the timeline, from a string literal: an event with no duration, such as "app: came to the front".
#define SNAKE_PROFILE_MESSAGE(text)                                                                                    \
    do                                                                                                                 \
    {                                                                                                                  \
        if (TracyIsStarted)                                                                                            \
        {                                                                                                              \
            TracyMessageL(text);                                                                                       \
        }                                                                                                              \
    } while (false)
