// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace snake::ui::device
{

/// Where this copy of the program came from, which decides whether the profiler starts by itself and whether About
/// lists the Developer screen (docs/profiling.md).
enum class BuildChannel
{
    DEBUG,      ///< a developer's Debug build, on any system
    TESTFLIGHT, ///< the iPhone or iPad build, installed from TestFlight
    APP_STORE,  ///< the same build, installed from the App Store
    RELEASE,    ///< any other release: a computer's, or an Android package
};

} // namespace snake::ui::device
