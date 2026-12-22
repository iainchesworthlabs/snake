// SPDX-License-Identifier: GPL-3.0-or-later
#include "viewmodel/game_view_model.hpp"

#include "input/qt_keys.hpp"
#include "snake/input/action.hpp"
#include "snake/input/key_map.hpp"
#include "snake/profiling/zones.hpp"
#include "snake/sim/autoplayer.hpp"
#include "snake/sim/mode.hpp"
#include "snake/sim/scoring.hpp"
#include "snake/sim/session.hpp"

#include <QRandomGenerator>
#include <QString>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <utility>

namespace snake::ui
{

namespace
{

constexpr GameViewModel::State from_sim(sim::GameState state) noexcept
{
    switch (state)
    {
    case sim::GameState::NOT_STARTED:
        return GameViewModel::State::NotStarted;
    case sim::GameState::RUNNING:
        return GameViewModel::State::Running;
    case sim::GameState::PAUSED:
        return GameViewModel::State::Paused;
    case sim::GameState::GAME_OVER:
        break;
    }
    return GameViewModel::State::GameOver;
}

std::uint64_t system_seed()
{
    return QRandomGenerator::system()->generate64();
}

} // namespace

GameViewModel::GameViewModel(QObject* parent) : GameViewModel(&system_seed, parent) {}

GameViewModel::GameViewModel(SeedSource seeds, QObject* parent)
    : QObject(parent), m_Seeds(std::move(seeds)), m_Session(sim::Mode::CLASSIC, next_seed())
{
    restart_tally();
}

void GameViewModel::restart_tally() noexcept
{
    m_Tally.start(m_Session.simulation().head());
}

GameViewModel::State GameViewModel::state() const
{
    return from_sim(m_Session.state());
}

QString GameViewModel::score() const
{
    const auto digits = sim::score_digits(m_Session.simulation().score());
    return QString::fromLatin1(digits.data(), static_cast<qsizetype>(digits.size()));
}

int GameViewModel::points() const
{
    // A score cannot reach the limit of an int: the board holds 400 cells and the combo and bonus are small.
    return static_cast<int>(std::min<std::uint32_t>(m_Session.simulation().score(), std::numeric_limits<int>::max()));
}

GameViewModel::Mode GameViewModel::mode() const
{
    return from_sim(m_Session.mode());
}

double GameViewModel::tickProgress() const
{
    const double interval_us = static_cast<double>(m_Session.tick_interval_ms()) * 1000.0;
    return std::clamp(static_cast<double>(m_Pacer.pending_us()) / interval_us, 0.0, 1.0);
}

void GameViewModel::setMode(Mode mode)
{
    if (mode == this->mode())
    {
        return;
    }
    const sim::GameState state_before = m_Session.state();
    const std::uint32_t score_before = m_Session.simulation().score();
    m_Session = sim::Session(to_sim(mode), next_seed());
    restart_tally();
    m_Pacer.reset();
    emit modeChanged();
    publish(state_before, score_before, true);
}

void GameViewModel::newGame()
{
    const sim::GameState state_before = m_Session.state();
    const std::uint32_t score_before = m_Session.simulation().score();
    m_Session = sim::Session(m_Session.mode(), next_seed());
    restart_tally();
    m_Pacer.reset();
    publish(state_before, score_before, true);
}

void GameViewModel::restart()
{
    // One change of state, from wherever the game was to running: the title is not passed through, so nothing that
    // watches the state (the music, the screens) sees a pause at the start.
    const sim::GameState state_before = m_Session.state();
    const std::uint32_t score_before = m_Session.simulation().score();
    m_Session = sim::Session(m_Session.mode(), next_seed());
    restart_tally();
    static_cast<void>(m_Session.start());
    m_Pacer.reset();
    publish(state_before, score_before, true);
    emit gameStarted();
}

void GameViewModel::start()
{
    const sim::GameState state_before = m_Session.state();
    if (m_Session.start())
    {
        m_Pacer.reset();
        publish(state_before, m_Session.simulation().score(), false);
        if (state_before == sim::GameState::NOT_STARTED)
        {
            emit gameStarted();
        }
    }
}

void GameViewModel::pause()
{
    const sim::GameState state_before = m_Session.state();
    if (m_Session.pause())
    {
        publish(state_before, m_Session.simulation().score(), false);
    }
}

void GameViewModel::resume()
{
    const sim::GameState state_before = m_Session.state();
    if (m_Session.resume())
    {
        // The time of the pause is not the game's: the pacer collects none while the game is paused, and what it held
        // when the game stopped is kept, so that the snake carries on from where the picture showed it.
        publish(state_before, m_Session.simulation().score(), false);
    }
}

std::uint64_t GameViewModel::next_seed()
{
    return m_Autoplay ? m_DemoSeed++ : m_Seeds();
}

void GameViewModel::setAutoplay(bool on)
{
    if (on == m_Autoplay)
    {
        return;
    }
    m_Autoplay = on;
    m_DemoSeed = DEMO_SEED;
    emit autoplayChanged();
    if (on)
    {
        restart();
    }
}

int GameViewModel::headRow() const
{
    return m_Session.simulation().head().y;
}

bool GameViewModel::hasBomb() const
{
    return m_Session.simulation().lump().has_value();
}

bool GameViewModel::canShed() const
{
    const auto index = m_Session.simulation().lump_index();
    return m_Session.state() == sim::GameState::RUNNING && index && *index >= 1;
}

double GameViewModel::fuse() const
{
    const sim::Simulation& game = m_Session.simulation();
    const auto index = game.lump_index();
    if (!index || game.length() < 2)
    {
        return 1.0;
    }
    // The bomb is on the tail when its index is length - 1.
    return static_cast<double>(game.length() - 1 - *index) / static_cast<double>(game.length() - 1);
}

bool GameViewModel::shed()
{
    if (m_Session.state() != sim::GameState::RUNNING)
    {
        return false;
    }
    const sim::GameState state_before = m_Session.state();
    const std::uint32_t score_before = m_Session.simulation().score();
    // The parts that are dropped, written down before they are gone.
    const sim::Simulation& game = m_Session.simulation();
    std::vector<sim::Cell> dropped;
    if (const auto index = game.lump_index())
    {
        for (std::size_t part = *index; part < game.length(); ++part)
        {
            dropped.push_back(game.snake()[part]);
        }
    }
    if (!m_Session.shed())
    {
        return false;
    }
    m_Tally.note_shed();
    m_LastShed = std::move(dropped);
    emit tickEvent(Event::Shed);
    publish(state_before, score_before, true);
    return true;
}

std::optional<GameViewModel::Event> GameViewModel::event_of(sim::TickOutcome outcome) noexcept
{
    switch (outcome)
    {
    case sim::TickOutcome::ATE:
        return Event::Ate;
    case sim::TickOutcome::ATE_BONUS:
        return Event::AteBonus;
    case sim::TickOutcome::ATE_POTATO:
        return Event::AtePotato;
    case sim::TickOutcome::TELEPORTED:
        return Event::Teleported;
    case sim::TickOutcome::HIT_WALL:
    case sim::TickOutcome::HIT_SELF:
        return Event::Crashed;
    case sim::TickOutcome::EXPLODED:
        return Event::Exploded;
    case sim::TickOutcome::WON:
        return Event::Won;
    case sim::TickOutcome::MOVED:
    case sim::TickOutcome::NOT_RUNNING:
        break;
    }
    return std::nullopt;
}

void GameViewModel::advance(double seconds)
{
    if (m_Session.state() != sim::GameState::RUNNING || !(seconds > 0.0))
    {
        return;
    }
    SNAKE_PROFILE_ZONE("model: advance");
    constexpr double MAX_US = std::numeric_limits<std::uint32_t>::max();
    m_Pacer.add(static_cast<std::uint32_t>(std::llround(std::min(seconds * 1.0e6, MAX_US))));

    const sim::GameState state_before = m_Session.state();
    const std::uint32_t score_before = m_Session.simulation().score();
    bool ticked = false;
    while (m_Session.state() == sim::GameState::RUNNING && m_Pacer.due(m_Session.tick_interval_ms()))
    {
        if (m_Autoplay && m_Session.simulation().pending_turns().empty())
        {
            static_cast<void>(m_Session.turn(sim::autoplay(m_Session.simulation())));
        }
        const sim::TickOutcome outcome = m_Session.tick();
        m_Tally.observe(outcome, m_Session.simulation());
        const auto event = event_of(outcome);
        if (event)
        {
            SNAKE_PROFILE_ZONE("model: event");
            emit tickEvent(*event);
        }
        ticked = true;
    }
    if (ticked)
    {
        publish(state_before, score_before, true);
    }
    // The demo has no game over screen: it begins again.
    if (m_Autoplay && m_Session.state() == sim::GameState::GAME_OVER)
    {
        restart();
    }
    emit progressChanged();
}

bool GameViewModel::turn(sim::Direction direction)
{
    return m_Session.turn(direction);
}

bool GameViewModel::handleKey(int qtKey, bool autoRepeat)
{
    SNAKE_PROFILE_ZONE("input: key");
    const auto key = key_from_qt(qtKey);
    if (!key)
    {
        return false;
    }
    if (autoRepeat)
    {
        return true;
    }
    if (const auto direction = input::steer_for(*key))
    {
        static_cast<void>(m_Session.turn(*direction));
    }
    else if (const auto action = input::action_for(*key))
    {
        perform(*action);
    }
    return true;
}

void GameViewModel::perform(input::Action action)
{
    const sim::GameState state = m_Session.state();
    switch (action)
    {
    case input::Action::PAUSE_RESUME:
        if (state == sim::GameState::RUNNING)
        {
            pause();
        }
        else
        {
            resume();
        }
        break;
    case input::Action::MENU:
        // There is no menu yet; it pauses, as the menu will.
        pause();
        break;
    case input::Action::CONFIRM:
        switch (state)
        {
        case sim::GameState::GAME_OVER:
            restart();
            break;
        case sim::GameState::PAUSED:
            resume();
            break;
        case sim::GameState::NOT_STARTED:
            start();
            break;
        case sim::GameState::RUNNING:
            // Enter is a face button of the keyboard: in Hot potato it sheds.
            static_cast<void>(shed());
            break;
        }
        break;
    }
}

void GameViewModel::publish(sim::GameState state_before, std::uint32_t score_before, bool board_changed)
{
    SNAKE_PROFILE_ZONE("model: publish");
    if (m_Session.state() != state_before)
    {
        // The end of a game, a pause and a start: everything that follows the state runs in here.
        SNAKE_PROFILE_ZONE("model: state changed");
        emit stateChanged();
    }
    if (m_Session.simulation().score() != score_before)
    {
        emit scoreChanged();
    }
    if (board_changed)
    {
        emit boardChanged();
    }
}

} // namespace snake::ui
