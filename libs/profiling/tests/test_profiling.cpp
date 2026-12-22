// SPDX-License-Identifier: GPL-3.0-or-later
// snake::profiling before the profiler is started, which is every program's state until its switch says otherwise:
// the zones, frames, plots and messages run and record nothing, and nothing reports a connection. The tests do not
// call profiling::start(), which would open a port on the machine that runs them.
#include "snake/profiling/control.hpp"
#include "snake/profiling/zones.hpp"

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <string>
#include <thread>

namespace
{

int counted_work(int count)
{
    SNAKE_PROFILE_ZONE("test: counted work");
    int total = 0;
    for (int i = 0; i < count; ++i)
    {
        total += i;
    }
    SNAKE_PROFILE_PLOT("test: total", static_cast<double>(total));
    return total;
}

} // namespace

TEST_CASE("the profiler is not running until it is started", "[profiling]")
{
    CHECK_FALSE(snake::profiling::started());
    CHECK_FALSE(snake::profiling::connected());
}

TEST_CASE("waiting for a profiler that was not started returns at once", "[profiling]")
{
    const auto began = std::chrono::steady_clock::now();
    CHECK_FALSE(snake::profiling::wait_for_connection(std::chrono::seconds{30}));
    CHECK(std::chrono::steady_clock::now() - began < std::chrono::seconds{1});
}

TEST_CASE("listening again starts nothing", "[profiling]")
{
    snake::profiling::listen_again();
    CHECK_FALSE(snake::profiling::started());
}

TEST_CASE("zones, frames, plots and messages are harmless while the profiler is not running", "[profiling]")
{
    int other_total = 0;
    std::thread other([&other_total] { other_total = counted_work(1000); });
    CHECK(counted_work(10) == 45);
    SNAKE_PROFILE_FRAME();
    SNAKE_PROFILE_MESSAGE("test: a message nobody records");
    const std::string text = "test: another";
    SNAKE_PROFILE_MESSAGE_TEXT(text.data(), text.size());
    other.join();
    CHECK(other_total == 499500);
    CHECK_FALSE(snake::profiling::started());
}

TEST_CASE("a build without Tracy has nothing to start", "[profiling]")
{
    if (snake::profiling::available())
    {
        SKIP("this build has Tracy, and starting it would open a port");
    }
    snake::profiling::start();
    CHECK_FALSE(snake::profiling::started());
}
