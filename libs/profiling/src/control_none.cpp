// SPDX-License-Identifier: GPL-3.0-or-later
// profiling::start and the rest in a build without Tracy: nothing to start.
#include "snake/profiling/control.hpp"

namespace snake::profiling
{

bool available() noexcept
{
    return false;
}

void start() {}

void listen_again() {}

bool started() noexcept
{
    return false;
}

bool connected() noexcept
{
    return false;
}

bool wait_for_connection(std::chrono::milliseconds /*timeout*/)
{
    return false;
}

} // namespace snake::profiling
