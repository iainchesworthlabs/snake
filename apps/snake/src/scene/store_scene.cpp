// SPDX-License-Identifier: GPL-3.0-or-later
#include "scene/store_scene.hpp"

#include "snake/sim/autoplayer.hpp"
#include "snake/sim/session.hpp"
#include "viewmodel/effects_model.hpp"
#include "viewmodel/game_view_model.hpp"
#include "viewmodel/profile_view_model.hpp"

#include <QLatin1StringView>

#include <QCoreApplication>
#include <QDebug>
#include <QObject>
#include <QQmlApplicationEngine>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariant>
#include <array>
#include <cstdint>

namespace snake::ui
{

namespace
{

using State = GameViewModel::State;

/// Made-up names, the ones on the website's pictures.
constexpr std::array NAMES{"MAYA", "LEO", "JUNO", "KAI", "POPPY", "SAM"};

/// The time the game is moved on by at each step: shorter than a tick, so that every tick is steered.
constexpr double STEP_SECONDS = 0.01;

/// More steps than a long game takes.
constexpr int MOST_STEPS = 400'000;

/// How long the window is given to appear, and the screen to settle before its picture.
constexpr int START_MS = 2000;
constexpr int SETTLE_MS = 2500;

/// What a scene needs of the running application.
struct Scene
{
    QObject* window;
    GameViewModel* game;
    ProfileViewModel* profile;
    EffectsModel* effects;
};

/// Plays a real game with the title screen's player at the controls, until it has `score` points or is over.
void play_to(const Scene& scene, GameViewModel::Mode mode, std::uint32_t score)
{
    scene.game->newGame();
    scene.game->setMode(mode);
    scene.game->start();
    for (int i = 0; i < MOST_STEPS && scene.game->state() == State::Running; ++i)
    {
        const sim::Simulation& simulation = scene.game->session().simulation();
        if (simulation.score() >= score)
        {
            return;
        }
        if (simulation.pending_turns().empty())
        {
            scene.game->turn(sim::autoplay(simulation));
        }
        scene.game->advance(STEP_SECONDS);
    }
}

/// Lets the snake run straight on until the game is over, and saves the score under `name`.
void finish_as(const Scene& scene, const QString& name)
{
    for (int i = 0; i < MOST_STEPS && scene.game->state() == State::Running; ++i)
    {
        scene.game->advance(STEP_SECONDS);
    }
    scene.effects->skipDeath();
    for (const QChar letter : name)
    {
        scene.profile->typeCharacter(QString(letter));
    }
    if (!scene.profile->saveScore())
    {
        qWarning() << "The score of" << name << "was not saved.";
    }
}

/// Fills the Classic leaderboard, which also opens the other modes and earns the achievements such games earn.
void fill_leaderboard(const Scene& scene)
{
    std::uint32_t score = 3400;
    for (const char* name : NAMES)
    {
        play_to(scene, GameViewModel::Mode::Classic, score);
        finish_as(scene, QString::fromLatin1(name));
        score -= 450;
    }
    scene.game->newGame();
}

/// Shows the screen called `name`. False when there is no such scene.
bool show(const Scene& scene, const QString& name)
{
    const QStringList overlays{QStringLiteral("leaderboard"), QStringLiteral("achievements"),
                               QStringLiteral("settings")};
    // A game steered by tilt would wait to be calibrated, and a computer or a Simulator cannot be tilted.
    scene.profile->setControls(ProfileViewModel::Controls::Swipe);
    fill_leaderboard(scene);
    if (name == QLatin1StringView("title"))
    {
        scene.game->setMode(GameViewModel::Mode::Classic);
        return true;
    }
    if (name == QLatin1StringView("classic") || name == QLatin1StringView("portals"))
    {
        // The game stands still for its picture: nobody is steering it.
        scene.window->setProperty("gameHeld", true);
        play_to(scene,
                name == QLatin1StringView("portals") ? GameViewModel::Mode::Portals : GameViewModel::Mode::Classic,
                800);
        return scene.game->state() == State::Running;
    }
    if (overlays.contains(name))
    {
        scene.profile->setBoardMode(GameViewModel::Mode::Classic);
        return scene.window->setProperty("overlay", name);
    }
    return false;
}

} // namespace

bool store_scene_wanted()
{
    return qEnvironmentVariableIsSet("SNAKE_STORE_SCENE");
}

void show_store_scene(QQmlApplicationEngine& engine)
{
    const QString name = qEnvironmentVariable("SNAKE_STORE_SCENE");
    if (name.isEmpty() || engine.rootObjects().isEmpty())
    {
        return;
    }
    QObject* window = engine.rootObjects().constFirst();
    const Scene scene{.window = window,
                      .game = window->findChild<GameViewModel*>(QStringLiteral("game")),
                      .profile = window->findChild<ProfileViewModel*>(QStringLiteral("profile")),
                      .effects = window->findChild<EffectsModel*>(QStringLiteral("effects"))};
    QTimer::singleShot(START_MS, window,
                       [scene, name]
                       {
                           if (scene.game == nullptr || scene.profile == nullptr || scene.effects == nullptr ||
                               !show(scene, name))
                           {
                               qCritical().noquote() << "store scene" << name << "could not be shown";
                               QCoreApplication::exit(1);
                               return;
                           }
                           QTimer::singleShot(SETTLE_MS, scene.window,
                                              [name] { qInfo().noquote() << "store scene" << name << "ready"; });
                       });
}

} // namespace snake::ui
