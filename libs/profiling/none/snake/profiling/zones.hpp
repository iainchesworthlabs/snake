// SPDX-License-Identifier: GPL-3.0-or-later
// The profiling macros of a build without Tracy (ICL_ENABLE_TRACY off): the same names as ../../tracy/, doing nothing.
// Only the value of a plot and the text of a message are evaluated, so that a variable made for them is not unused.
#pragma once

#define SNAKE_PROFILE_ZONE(name) static_cast<void>(0)
#define SNAKE_PROFILE_FRAME() static_cast<void>(0)
#define SNAKE_PROFILE_PLOT(name, value) static_cast<void>(value)
#define SNAKE_PROFILE_MESSAGE(text) static_cast<void>(0)
#define SNAKE_PROFILE_MESSAGE_TEXT(text, size) (static_cast<void>(text), static_cast<void>(size))
