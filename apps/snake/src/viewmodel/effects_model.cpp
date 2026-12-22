// SPDX-License-Identifier: GPL-3.0-or-later
#include "viewmodel/effects_model.hpp"

#include "snake/profiling/zones.hpp"
#include "viewmodel/game_view_model.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace snake::ui
{

EffectsModel::EffectsModel(QObject* parent) : QObject(parent) {}

void EffectsModel::setGame(GameViewModel* game)
{
    if (game == m_Game)
    {
        return;
    }
    if (m_Game != nullptr)
    {
        disconnect(m_Game, nullptr, this, nullptr);
    }
    m_Game = game;
    m_Effects.clear();
    m_LastPoints = 0;
    if (m_Game != nullptr)
    {
        connect(m_Game, &GameViewModel::tickEvent, this, &EffectsModel::on_tick_event);
        connect(m_Game, &GameViewModel::stateChanged, this, &EffectsModel::on_state_changed);
        m_LastPoints = m_Game->points();
    }
    update_active();
    emit changed();
    emit gameChanged();
}

void EffectsModel::setReducedMotion(bool reduced)
{
    if (reduced == m_Effects.reduced_motion())
    {
        return;
    }
    m_Effects.set_reduced_motion(reduced);
    update_active();
    emit changed();
    emit reducedMotionChanged();
}

void EffectsModel::on_tick_event(GameViewModel::Event event)
{
    SNAKE_PROFILE_ZONE("effects: event");
    const std::int64_t points = m_Game->points();
    const auto worth = static_cast<std::uint32_t>(points > m_LastPoints ? points - m_LastPoints : 0);
    m_LastPoints = points;
    switch (event)
    {
    case GameViewModel::Event::Ate:
    case GameViewModel::Event::Won:
        m_Effects.eaten(m_Game->session().simulation().head(), worth, false);
        break;
    case GameViewModel::Event::AteBonus:
        m_Effects.eaten(m_Game->session().simulation().head(), worth, true);
        break;
    case GameViewModel::Event::AtePotato:
        m_Effects.potato_eaten(m_Game->session().simulation().head(), worth);
        break;
    case GameViewModel::Event::Teleported:
    {
        // The head is on the exit; the portal it went into is the other of the pair.
        const sim::Simulation& game = m_Game->session().simulation();
        if (game.portals())
        {
            m_Effects.teleported(game.portals()->exit_from(game.head()).value_or(game.head()), game.head());
        }
        break;
    }
    case GameViewModel::Event::Shed:
        m_Effects.shed(m_Game->lastShed());
        break;
    case GameViewModel::Event::Exploded:
    {
        const sim::Simulation& game = m_Game->session().simulation();
        const auto& snake = game.snake();
        std::vector<sim::Cell> cells;
        cells.reserve(snake.size());
        for (std::size_t i = 0; i < snake.size(); ++i)
        {
            cells.push_back(snake[i]);
        }
        m_Effects.exploded(game.lump().value_or(game.head()), cells);
        break;
    }
    case GameViewModel::Event::Crashed:
    {
        const auto& snake = m_Game->session().simulation().snake();
        std::vector<sim::Cell> cells;
        cells.reserve(snake.size());
        for (std::size_t i = 0; i < snake.size(); ++i)
        {
            cells.push_back(snake[i]);
        }
        m_Effects.crashed(cells);
        break;
    }
    }
    update_active();
    emit changed();
}

void EffectsModel::on_state_changed()
{
    SNAKE_PROFILE_ZONE("effects: state");
    // A game that begins from the title or from the end of another starts with a clean board. A pause and its resume
    // leave everything where it was.
    const bool fresh = m_Game->state() == GameViewModel::State::Running && m_Game->session().simulation().ticks() == 0;
    if (m_Game->state() == GameViewModel::State::NotStarted || fresh)
    {
        m_Effects.clear();
    }
    m_LastPoints = m_Game->points();
    update_active();
    emit changed();
}

void EffectsModel::skipDeath()
{
    m_Effects.skip_death();
    update_active();
    emit changed();
}

void EffectsModel::advance(double seconds)
{
    SNAKE_PROFILE_ZONE("model: effects");
    m_Effects.advance(seconds);
    update_active();
    emit changed();
}

void EffectsModel::update_active()
{
    const bool active = m_Effects.active() && (m_Game == nullptr || m_Game->state() != GameViewModel::State::Paused);
    if (active != m_Active)
    {
        m_Active = active;
        emit activeChanged();
    }
    if (m_Effects.dying() != m_Dying)
    {
        m_Dying = m_Effects.dying();
        emit dyingChanged();
    }
}

} // namespace snake::ui
