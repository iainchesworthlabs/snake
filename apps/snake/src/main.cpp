// SPDX-License-Identifier: GPL-3.0-or-later
#include "device/build_channel.hpp"
#include "device/device.hpp"
#include "device/game_center.hpp"
#include "device/haptics.hpp"
#include "language/language_choice.hpp"
#include "platform/audio_output.hpp"
#include "platform/sound_sink.hpp"
#include "platform/touch_screen.hpp"
#include "profiling/frame_profiler.hpp"
#include "snake/profiling/control.hpp"
#include "snake/profiling/zones.hpp"
#include "snake/version.hpp"
#include "snake/window_settings.hpp"
#include "theme/theme.hpp"
#include "viewmodel/developer_model.hpp"

#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDebug>
#include <QFileInfo>
#include <QGuiApplication>
#include <QLocale>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QStandardPaths>
#include <QString>
#include <QSurfaceFormat>
#include <QTranslator>
#include <QVariantMap>

namespace
{

/// The options of the program. Each one is added to the parser that is given.
struct Options
{
    explicit Options(QCommandLineParser& parser)
    {
        parser.setApplicationDescription(QStringLiteral("Snake"));
        parser.addHelpOption();
        parser.addVersionOption();
        parser.addOption(smoke_test);
        parser.addOption(save_file);
        parser.addOption(language);
    }

    QCommandLineOption smoke_test{QStringLiteral("smoke-test"),
                                  QStringLiteral("Exit after the first frame has been shown.")};
    QCommandLineOption save_file{
        QStringLiteral("save-file"),
        QStringLiteral("Keep the leaderboards and settings in <file> instead of the user's data folder."),
        QStringLiteral("file")};
    QCommandLineOption language{QStringLiteral("language"),
                                QStringLiteral("Show the game in <language> (en, fr, es, de, ja, zh_CN, he, yi) "
                                               "instead of the language of the system."),
                                QStringLiteral("language")};
};

void name_the_program()
{
    QCoreApplication::setApplicationName(QStringLiteral("snake"));
    QCoreApplication::setApplicationVersion(
        QString::fromUtf8(snake::VERSION_STRING.data(), snake::VERSION_STRING.size()));
}

/// Whether this is a Debug build, from CMake as a value (apps/snake/CMakeLists.txt).
constexpr bool DEBUG_BUILD = SNAKE_DEBUG_BUILD != 0;

/// Starts Tracy's profiler where it is wanted (docs/profiling.md): by itself in a Debug or a TestFlight build, or where
/// the Developer screen's switch was turned on. "Wait for Tracy" starts it for this launch whatever the switch says,
/// and waits for Tracy to connect, because nothing before the connection is recorded.
void start_profiler(snake::ui::device::BuildChannel channel, const snake::ui::DeveloperSettings& settings)
{
    const bool wait = settings.take_launch_wait();
    if (!wait && !settings.profiling().value_or(snake::ui::profiling_by_default(channel)))
    {
        return;
    }
    snake::profiling::start();
    if (snake::profiling::started())
    {
        // The GPU's time of each frame: the scene graph reads this when it makes its first window.
        qputenv("QSG_RHI_PROFILE", "1");
    }
    if (wait)
    {
        snake::profiling::wait_for_connection(snake::ui::LAUNCH_WAIT);
    }
}

} // namespace

int main(int argc, char* argv[])
{
    // --help, --version and a mistake in the options need no window system, so they are dealt with first by an
    // application that has none: a machine without a display, or a check of an installed package, can ask the version.
    {
        const QCoreApplication core(argc, argv);
        name_the_program();
        QCommandLineParser parser;
        const Options options(parser);
        parser.process(core);
    }

    QGuiApplication app(argc, argv);
    name_the_program();
    QCommandLineParser parser;
    const Options options(parser);
    parser.process(app);
    const QCommandLineOption& smoke_test = options.smoke_test;
    const QCommandLineOption& save_file = options.save_file;
    const QCommandLineOption& language = options.language;

    // The leaderboards, recent names, unlocks and settings live in one file in the user's data folder, and the switches
    // of the Developer screen in another beside it.
    const QString save_path =
        parser.isSet(save_file)
            ? parser.value(save_file)
            : QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/save.snk");
    const QString developer_path = QFileInfo(save_path).absolutePath() + QStringLiteral("/developer.ini");

    // The profiler, before anything worth measuring. Not in the smoke test, which opens no port.
    const auto channel = DEBUG_BUILD ? snake::ui::device::BuildChannel::DEBUG : snake::ui::device::build_channel();
    if (!parser.isSet(smoke_test))
    {
        start_profiler(channel, snake::ui::DeveloperSettings(developer_path));
    }

    // The language: the one asked for, or the first of the system's preferred languages that the game has a catalogue
    // for. It is chosen here, by the language alone (any English is English), and not left to the translator's search
    // of the system's list, which differs from one system to the next. It also sets how numbers are written.
    QStringList preferred =
        parser.isSet(language) ? QStringList{parser.value(language)} : QLocale::system().uiLanguages();
    if (preferred.isEmpty())
    {
        preferred = QStringList{QLocale::system().name()};
    }
    const snake::ui::LanguageChoice choice = snake::ui::choose_language(preferred, snake::ui::available_languages());
    snake::ui::record_language_choice(choice, preferred);
    // The system's own locale where it is in the chosen language (its region keeps its way of writing numbers), else
    // the chosen language's.
    const QLocale system_locale = QLocale::system();
    const QLocale locale = parser.isSet(language) || QLocale(choice.code).language() != system_locale.language()
                               ? QLocale(choice.code)
                               : system_locale;
    QLocale::setDefault(locale);

    // A font that fails to load leaves the fallback families of the font in use, so the game still runs.
    {
        SNAKE_PROFILE_ZONE("app: load fonts");
        snake::ui::load_fonts();
    }
    QGuiApplication::setFont(snake::ui::application_font(locale));

    // The catalogues are compiled into the executable. A language without one shows the English source.
    QTranslator translator;
    if (translator.load(QStringLiteral(":/i18n/snake_%1.qm").arg(choice.code)))
    {
        QGuiApplication::installTranslator(&translator);
    }

    QSurfaceFormat format = QSurfaceFormat::defaultFormat();
    format.setSamples(snake::MAIN_WINDOW.multisample_count);
    QSurfaceFormat::setDefaultFormat(format);

    // The sound. A machine with no audio device leaves the game silent. The smoke test opens a device that plays
    // nothing, so it does not depend on the machine, but still runs the audio thread.
    snake::ui::AudioOutput audio;
    const auto device =
        parser.isSet(smoke_test) ? snake::ui::AudioOutput::Device::NONE : snake::ui::AudioOutput::Device::SYSTEM;
    if (audio.start(device))
    {
        snake::ui::set_default_sound_sink(&audio);
    }
    else
    {
        qWarning() << "No audio output could be opened. The game is silent.";
    }

    // The motor of a phone. A computer has none, and nothing buzzes.
    const auto haptics = snake::ui::device::make_haptics();
    snake::ui::device::set_default_haptics(haptics.get());

    // Game Center, for a phone whose player is signed in to it. A computer has none.
    const auto game_center = snake::ui::device::make_game_center();
    snake::ui::device::set_default_game_center(game_center.get());

    QQmlApplicationEngine engine;
    QObject::connect(
        &engine, &QQmlApplicationEngine::objectCreationFailed, &app, [] { QCoreApplication::exit(1); },
        Qt::QueuedConnection);
    engine.setInitialProperties({{QStringLiteral("windowWidth"), snake::MAIN_WINDOW.width},
                                 {QStringLiteral("windowHeight"), snake::MAIN_WINDOW.height},
                                 {QStringLiteral("saveFile"), save_path},
                                 {QStringLiteral("developerFile"), developer_path},
                                 {QStringLiteral("buildChannel"), snake::ui::channel_key(channel)},
                                 {QStringLiteral("touchDevice"), snake::ui::has_touch_screen()}});
    {
        SNAKE_PROFILE_ZONE("app: load qml");
        engine.loadFromModule("SnakeApp", "Main");
    }
    const auto roots = engine.rootObjects();
    auto* window = roots.isEmpty() ? nullptr : qobject_cast<QQuickWindow*>(roots.first());
    if (window != nullptr)
    {
        snake::ui::profile_frames(*window);
    }

    if (parser.isSet(smoke_test))
    {
        if (window == nullptr)
        {
            return 1;
        }
        QObject::connect(window, &QQuickWindow::frameSwapped, &app, [] { QCoreApplication::quit(); });
    }

    const int status = QGuiApplication::exec();
    // The user interface is gone: nothing may play on the sink, which goes with this function.
    snake::ui::set_default_sound_sink(nullptr);
    snake::ui::device::set_default_haptics(nullptr);
    snake::ui::device::set_default_game_center(nullptr);
    return status;
}
