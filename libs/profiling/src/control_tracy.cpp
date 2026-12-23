// SPDX-License-Identifier: GPL-3.0-or-later
// profiling::start and the rest with Tracy's client (cmake/ports/tracy: on demand, manual lifetime).
#include "snake/profiling/control.hpp"

#include <tracy/Tracy.hpp>

#include <mutex>
#include <thread>

namespace snake::profiling
{

bool available() noexcept
{
    return true;
}

void start()
{
    static std::once_flag once;
    std::call_once(once, [] { tracy::StartupProfiler(); });
}

void listen_again()
{
    if (started())
    {
        tracy::ListenAgain(); // cmake/ports/tracy/listen-again.patch
    }
}

bool started() noexcept
{
    return TracyIsStarted;
}

bool connected() noexcept
{
    return TracyIsStarted && TracyIsConnected;
}

bool wait_for_connection(std::chrono::milliseconds timeout)
{
    if (!started())
    {
        return false;
    }
    // Tracy says nothing when a profiler connects, so the connection is looked at every few milliseconds.
    constexpr std::chrono::milliseconds LOOK_EVERY{10};
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    while (!connected())
    {
        if (std::chrono::steady_clock::now() >= deadline)
        {
            return false;
        }
        std::this_thread::sleep_for(LOOK_EVERY);
    }
    return true;
}

} // namespace snake::profiling
