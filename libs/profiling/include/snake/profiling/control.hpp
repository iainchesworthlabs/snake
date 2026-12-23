// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <chrono>

namespace snake::profiling
{

/// Whether this build has Tracy's client (ICL_ENABLE_TRACY: every preset but the sanitizer, coverage and Android ones).
/// When it has not, the zones of snake/profiling/zones.hpp are empty and start() does nothing.
[[nodiscard]] bool available() noexcept;

/// Starts the profiler: from now on it listens on TCP port 8086 and says on the local network that it is there, so that
/// Tracy's profiler on a computer on the same network can connect. Nothing is recorded until one does
/// (TRACY_ON_DEMAND), and nothing leaves the device but to that profiler. Call it on the main thread. Calling it again
/// does nothing.
///
/// There is no stop: Tracy may only be shut down when no other thread is inside a zone, which a running program cannot
/// promise. Switching profiling off takes effect at the next launch.
void start();

/// Opens the profiler's port again. iOS takes the port from a program that it suspends, and Tracy does not notice, so
/// nothing could connect until the program was started again. Call it when the program comes back from the background.
/// A profiler that is connected stays connected. Does nothing when the profiler was not started.
void listen_again();

/// Whether start() was called.
[[nodiscard]] bool started() noexcept;

/// Whether a profiler on a computer is connected now.
[[nodiscard]] bool connected() noexcept;

/// Waits, on the calling thread, until a profiler connects or `timeout` has passed, and says whether one connected.
/// With TRACY_ON_DEMAND nothing before the connection is recorded, so a launch is recorded whole only when the program
/// waits here before it does anything worth measuring (the Developer screen's "Wait for Tracy"). Returns
/// false at once when the profiler was not started or the build has none.
bool wait_for_connection(std::chrono::milliseconds timeout);

} // namespace snake::profiling
