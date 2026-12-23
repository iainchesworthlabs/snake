// SPDX-License-Identifier: GPL-3.0-or-later
#include "viewmodel/developer_model.hpp"

#include "device/build_channel.hpp"
#include "platform/network_addresses.hpp"
#include "snake/profiling/control.hpp"
#include "snake/profiling/zones.hpp"

#include <QByteArray>
#include <QSettings>
#include <QString>
#include <QStringList>
#include <cstddef>
#include <optional>
#include <utility>

namespace snake::ui
{

namespace
{

using device::BuildChannel;

const QString PROFILING_KEY = QStringLiteral("developer/profiling");
const QString LAUNCH_WAIT_KEY = QStringLiteral("developer/wait-next-launch");
const QString ON = QStringLiteral("on");
const QString OFF = QStringLiteral("off");

} // namespace

QString channel_key(BuildChannel channel)
{
    switch (channel)
    {
    case BuildChannel::DEBUG:
        return QStringLiteral("debug");
    case BuildChannel::TESTFLIGHT:
        return QStringLiteral("testflight");
    case BuildChannel::APP_STORE:
        return QStringLiteral("app_store");
    case BuildChannel::RELEASE:
        break;
    }
    return QStringLiteral("release");
}

bool profiling_by_default(BuildChannel channel)
{
    return channel == BuildChannel::DEBUG || channel == BuildChannel::TESTFLIGHT;
}

DeveloperSettings::DeveloperSettings(QString path) : m_Path(std::move(path)) {}

std::optional<bool> DeveloperSettings::profiling() const
{
    if (m_Path.isEmpty())
    {
        return std::nullopt;
    }
    const QString value = QSettings(m_Path, QSettings::IniFormat).value(PROFILING_KEY).toString();
    if (value == ON)
    {
        return true;
    }
    if (value == OFF)
    {
        return false;
    }
    return std::nullopt;
}

void DeveloperSettings::set_profiling(std::optional<bool> choice) const
{
    if (m_Path.isEmpty())
    {
        return;
    }
    QSettings settings(m_Path, QSettings::IniFormat);
    if (choice)
    {
        settings.setValue(PROFILING_KEY, *choice ? ON : OFF);
    }
    else
    {
        settings.remove(PROFILING_KEY);
    }
}

bool DeveloperSettings::launch_wait() const
{
    return !m_Path.isEmpty() && QSettings(m_Path, QSettings::IniFormat).value(LAUNCH_WAIT_KEY).toString() == ON;
}

void DeveloperSettings::set_launch_wait(bool on) const
{
    if (m_Path.isEmpty())
    {
        return;
    }
    QSettings settings(m_Path, QSettings::IniFormat);
    if (on)
    {
        settings.setValue(LAUNCH_WAIT_KEY, ON);
    }
    else
    {
        settings.remove(LAUNCH_WAIT_KEY);
    }
}

bool DeveloperSettings::take_launch_wait() const
{
    const bool on = launch_wait();
    if (on)
    {
        set_launch_wait(false);
    }
    return on;
}

Profiler program_profiler()
{
    return {&profiling::available,           &profiling::start,        &profiling::started, &profiling::connected,
            &profiling::wait_for_connection, &profiling::listen_again, &device_addresses};
}

bool start_profiler_at_launch(const Profiler& profiler, BuildChannel channel, const DeveloperSettings& settings)
{
    const bool wait = settings.take_launch_wait();
    if (!wait && !settings.profiling().value_or(profiling_by_default(channel)))
    {
        return false;
    }
    profiler.start();
    if (wait)
    {
        profiler.wait_for_connection(LAUNCH_WAIT);
    }
    return profiler.started();
}

DeveloperModel::DeveloperModel(QObject* parent) : DeveloperModel(program_profiler(), parent) {}

DeveloperModel::DeveloperModel(Profiler profiler, QObject* parent) : QObject(parent), m_Profiler(std::move(profiler)) {}

QString DeveloperModel::channel() const
{
    return channel_key(m_Channel);
}

void DeveloperModel::setChannel(const QString& key)
{
    BuildChannel found = BuildChannel::RELEASE;
    for (const BuildChannel channel : {BuildChannel::DEBUG, BuildChannel::TESTFLIGHT, BuildChannel::APP_STORE})
    {
        if (channel_key(channel) == key)
        {
            found = channel;
        }
    }
    if (found != m_Channel)
    {
        m_Channel = found;
        emit changed();
    }
}

QString DeveloperModel::settingsFile() const
{
    return m_SettingsFile;
}

void DeveloperModel::setSettingsFile(const QString& path)
{
    if (path != m_SettingsFile)
    {
        m_SettingsFile = path;
        emit changed();
    }
}

bool DeveloperModel::listed() const
{
    return m_Channel == BuildChannel::DEBUG || m_Channel == BuildChannel::TESTFLIGHT;
}

bool DeveloperModel::profilingAvailable() const
{
    return m_Profiler.available();
}

bool DeveloperModel::profilingOn() const
{
    return profilingAvailable() &&
           DeveloperSettings(m_SettingsFile).profiling().value_or(profiling_by_default(m_Channel));
}

void DeveloperModel::setProfilingOn(bool on)
{
    if (!profilingAvailable())
    {
        return;
    }
    // The default is not kept as a choice, so it follows the channel: a TestFlight copy that is replaced by the App
    // Store's stops profiling.
    const bool is_default = on == profiling_by_default(m_Channel);
    DeveloperSettings(m_SettingsFile).set_profiling(is_default ? std::nullopt : std::optional<bool>(on));
    if (on)
    {
        m_Profiler.start();
    }
    emit changed();
}

QString DeveloperModel::profilingStatus() const
{
    if (!m_Profiler.started())
    {
        return QStringLiteral("off");
    }
    if (!profilingOn())
    {
        return QStringLiteral("stopping");
    }
    return m_Profiler.connected() ? QStringLiteral("connected") : QStringLiteral("listening");
}

QStringList DeveloperModel::addresses() const
{
    return m_Profiler.started() ? m_Profiler.addresses() : QStringList();
}

bool DeveloperModel::waitNextLaunch() const
{
    return profilingAvailable() && DeveloperSettings(m_SettingsFile).launch_wait();
}

void DeveloperModel::setWaitNextLaunch(bool on)
{
    if (!profilingAvailable())
    {
        return;
    }
    DeveloperSettings(m_SettingsFile).set_launch_wait(on);
    emit changed();
}

void DeveloperModel::setAway(bool away)
{
    if (away == m_Away)
    {
        return;
    }
    m_Away = away;
    if (away)
    {
        SNAKE_PROFILE_MESSAGE("app: put away");
    }
    else
    {
        SNAKE_PROFILE_MESSAGE("app: came back");
        if (m_Profiler.started())
        {
            m_Profiler.listen_again();
        }
    }
    emit awayChanged();
}

void DeveloperModel::setScreen(const QString& name)
{
    if (name == m_Screen)
    {
        return;
    }
    m_Screen = name;
    const QByteArray text = "screen: " + name.toUtf8();
    SNAKE_PROFILE_MESSAGE_TEXT(text.constData(), static_cast<std::size_t>(text.size()));
    emit screenChanged();
}

int DeveloperModel::launchWaitSeconds() noexcept
{
    return static_cast<int>(LAUNCH_WAIT.count());
}

void DeveloperModel::refresh()
{
    const QString status = profilingStatus();
    const QStringList found = addresses();
    if (status != m_SeenStatus || found != m_SeenAddresses)
    {
        m_SeenStatus = status;
        m_SeenAddresses = found;
        emit changed();
    }
}

} // namespace snake::ui
