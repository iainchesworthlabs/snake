// SPDX-License-Identifier: GPL-3.0-or-later
// The Developer screen's model: what each build does by default, the switches and where they are kept. The profiler is
// a stand-in, so nothing listens on the machine that runs the tests.
#include "device/build_channel.hpp"
#include "device/device.hpp"
#include "snake/profiling/control.hpp"
#include "viewmodel/developer_model.hpp"

#include <catch2/catch_test_macros.hpp>

#include <QSignalSpy>
#include <QString>
#include <QTemporaryDir>
#include <optional>
#include <tuple>

using snake::ui::DeveloperModel;
using snake::ui::DeveloperSettings;
using snake::ui::device::BuildChannel;

namespace
{

/// A profiler that opens nothing.
struct FakeProfiler
{
    bool available = true;
    bool started = false;
    bool connected = false;
    int starts = 0;

    DeveloperModel::Profiler hooks()
    {
        return {[this] { return available; },
                [this]
                {
                    started = true;
                    ++starts;
                },
                [this] { return started; }, [this] { return connected; }};
    }
};

} // namespace

TEST_CASE("Only a Debug and a TestFlight build profile by default and list the screen", "[developer]")
{
    FakeProfiler profiler;
    DeveloperModel model(profiler.hooks());
    CHECK(model.channel() == "release");
    for (const auto& [channel, key, on] :
         {std::tuple{BuildChannel::DEBUG, "debug", true}, std::tuple{BuildChannel::TESTFLIGHT, "testflight", true},
          std::tuple{BuildChannel::APP_STORE, "app_store", false}, std::tuple{BuildChannel::RELEASE, "release", false}})
    {
        INFO(key);
        CHECK(snake::ui::channel_key(channel) == key);
        CHECK(snake::ui::profiling_by_default(channel) == on);
        model.setChannel(key);
        CHECK(model.channel() == key);
        CHECK(model.profilingOn() == on);
        CHECK(model.listed() == on);
    }
    model.setChannel("testflight");
    model.setChannel("no such build");
    CHECK(model.channel() == "release");
    // Reading what a build does starts nothing.
    CHECK(profiler.starts == 0);
}

TEST_CASE("A computer's build is a release", "[developer]")
{
    CHECK(snake::ui::device::build_channel() == BuildChannel::RELEASE);
}

TEST_CASE("Turning profiling on in an App Store build starts it now and at the next launch", "[developer]")
{
    const QTemporaryDir folder;
    const QString file = folder.filePath("developer.ini");
    FakeProfiler profiler;
    DeveloperModel model(profiler.hooks());
    model.setChannel("app_store");
    model.setSettingsFile(file);
    CHECK(model.settingsFile() == file);
    CHECK(model.profilingStatus() == "off");
    const QSignalSpy changed(&model, &DeveloperModel::changed);

    model.setProfilingOn(true);
    CHECK(profiler.starts == 1);
    CHECK(changed.count() == 1);
    CHECK(model.profilingOn());
    CHECK(model.profilingStatus() == "listening");
    CHECK(DeveloperSettings(file).profiling() == std::optional<bool>(true));

    // Tracy cannot stop while the game runs. Off is the default here, so no choice is kept.
    model.setProfilingOn(false);
    CHECK(profiler.starts == 1);
    CHECK_FALSE(model.profilingOn());
    CHECK(model.profilingStatus() == "stopping");
    CHECK_FALSE(DeveloperSettings(file).profiling().has_value());
}

TEST_CASE("Turning profiling off in a TestFlight build is kept", "[developer]")
{
    const QTemporaryDir folder;
    const QString file = folder.filePath("developer.ini");
    FakeProfiler profiler;
    DeveloperModel model(profiler.hooks());
    model.setChannel("testflight");
    model.setSettingsFile(file);
    model.setProfilingOn(false);
    CHECK_FALSE(model.profilingOn());
    CHECK(DeveloperSettings(file).profiling() == std::optional<bool>(false));
    CHECK(profiler.starts == 0);
}

TEST_CASE("The screen hears when a computer connects", "[developer]")
{
    FakeProfiler profiler;
    profiler.started = true;
    DeveloperModel model(profiler.hooks());
    model.setChannel("testflight");
    model.refresh();
    const QSignalSpy changed(&model, &DeveloperModel::changed);
    model.refresh();
    CHECK(changed.count() == 0);
    profiler.connected = true;
    model.refresh();
    CHECK(changed.count() == 1);
    CHECK(model.profilingStatus() == "connected");
}

TEST_CASE("Waiting for Tracy is for one launch and starts nothing now", "[developer]")
{
    const QTemporaryDir folder;
    const QString file = folder.filePath("developer.ini");
    FakeProfiler profiler;
    DeveloperModel model(profiler.hooks());
    model.setSettingsFile(file);
    CHECK(model.launchWaitSeconds() == 10);
    CHECK_FALSE(model.waitNextLaunch());
    model.setWaitNextLaunch(true);
    CHECK(model.waitNextLaunch());
    CHECK(profiler.starts == 0);

    const DeveloperSettings settings(file);
    CHECK(settings.take_launch_wait());
    CHECK_FALSE(settings.take_launch_wait());
    CHECK_FALSE(model.waitNextLaunch());

    model.setWaitNextLaunch(true);
    model.setWaitNextLaunch(false);
    CHECK_FALSE(settings.launch_wait());
}

TEST_CASE("A build without Tracy has nothing to switch", "[developer]")
{
    const QTemporaryDir folder;
    const QString file = folder.filePath("developer.ini");
    FakeProfiler profiler;
    profiler.available = false;
    DeveloperModel model(profiler.hooks());
    model.setChannel("testflight");
    model.setSettingsFile(file);
    model.setProfilingOn(true);
    model.setWaitNextLaunch(true);
    CHECK_FALSE(model.profilingAvailable());
    CHECK_FALSE(model.profilingOn());
    CHECK_FALSE(model.waitNextLaunch());
    CHECK(profiler.starts == 0);
    CHECK_FALSE(DeveloperSettings(file).profiling().has_value());
    CHECK_FALSE(DeveloperSettings(file).launch_wait());
}

TEST_CASE("Without a file the switches are kept nowhere", "[developer]")
{
    const DeveloperSettings nowhere;
    nowhere.set_profiling(true);
    nowhere.set_launch_wait(true);
    CHECK_FALSE(nowhere.profiling().has_value());
    CHECK_FALSE(nowhere.launch_wait());
}

TEST_CASE("The game's own model uses the program's profiler", "[developer]")
{
    const DeveloperModel model;
    CHECK(model.profilingAvailable() == snake::profiling::available());
    CHECK(model.profilingStatus() == "off");
}
