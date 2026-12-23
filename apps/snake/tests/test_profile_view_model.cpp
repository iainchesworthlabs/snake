// SPDX-License-Identifier: GPL-3.0-or-later
#include "platform/motion_preference.hpp"
#include "played_tally.hpp"
#include "snake/profile/achievements.hpp"
#include "snake/profile/settings.hpp"
#include "snake/profile/unlocks.hpp"
#include "snake/sim/mode.hpp"
#include "snake/sim/scoring.hpp"
#include "snake/sim/tally.hpp"
#include "viewmodel/achievement_list_model.hpp"
#include "viewmodel/game_view_model.hpp"
#include "viewmodel/leaderboard_model.hpp"
#include "viewmodel/mode_list_model.hpp"
#include "viewmodel/profile_view_model.hpp"

#include <catch2/catch_test_macros.hpp>

#include <QByteArray>
#include <QChar>
#include <QDir>
#include <QFile>
#include <QIODevice>
#include <QLocale>
#include <QModelIndex>
#include <QSignalSpy>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QVariant>
#include <QVariantList>
#include <QVariantMap>
#include <array>
#include <cstdint>
#include <utility>

using snake::profile::Achievement;
using snake::sim::Mode;
using snake::test::full_tally;
using snake::test::Played;
using snake::test::tally_of;
using snake::ui::AchievementListModel;
using snake::ui::GameViewModel;
using snake::ui::ModeListModel;
using snake::ui::ProfileViewModel;
using Entry = ModeListModel::Entry;

namespace
{

QVariant value(const ModeListModel& model, Entry entry, ModeListModel::Role role)
{
    return model.data(model.index(static_cast<int>(entry)), role);
}

GameViewModel::SeedSource counting_seeds()
{
    return [next = std::uint64_t{1}]() mutable { return next++; };
}

// Numbers in the hints are written for the player's locale; the tests fix one.
struct UsLocale
{
    QLocale previous;

    UsLocale() : previous(QLocale())
    {
        QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedStates));
    }
    UsLocale(const UsLocale&) = delete;
    UsLocale& operator=(const UsLocale&) = delete;
    ~UsLocale()
    {
        QLocale::setDefault(previous);
    }
};

// Types `name` and saves the score that waits for it.
void save_as(ProfileViewModel& profile, const QString& name)
{
    for (const QChar letter : name)
    {
        profile.typeCharacter(QString(letter));
    }
    REQUIRE(profile.saveScore());
}

// Plays a Classic game straight on until it hits the wall.
void play_into_the_wall(GameViewModel& game)
{
    game.start();
    for (int i = 0; i < 20 && game.state() == GameViewModel::State::Running; ++i)
    {
        game.advance(0.15);
    }
    REQUIRE(game.state() == GameViewModel::State::GameOver);
}

} // namespace

TEST_CASE("The mode list has the four modes in order", "[modes]")
{
    ProfileViewModel profile;
    const ModeListModel& modes = *profile.modes();
    REQUIRE(modes.rowCount() == 4);
    CHECK(modes.rowCount(modes.index(0)) == 0);
    CHECK(value(modes, Entry::Easy, ModeListModel::NameRole).toString() == "Easy");
    CHECK(value(modes, Entry::Classic, ModeListModel::NameRole).toString() == "Classic");
    CHECK(value(modes, Entry::Portals, ModeListModel::NameRole).toString() == "Portals");
    CHECK(value(modes, Entry::HotPotato, ModeListModel::NameRole).toString() == "Hot potato");
    CHECK(value(modes, Entry::Easy, ModeListModel::EntryRole).toInt() == static_cast<int>(Entry::Easy));
    CHECK(modes.roleNames().size() == 7);
}

TEST_CASE("Easy and Classic are open and can be started, with their rules in words", "[modes]")
{
    ProfileViewModel profile;
    const ModeListModel& modes = *profile.modes();
    for (const Entry entry : {Entry::Easy, Entry::Classic})
    {
        CHECK_FALSE(value(modes, entry, ModeListModel::LockedRole).toBool());
        CHECK(value(modes, entry, ModeListModel::SelectableRole).toBool());
    }
    CHECK(value(modes, Entry::Easy, ModeListModel::GameModeRole).toInt() ==
          static_cast<int>(GameViewModel::Mode::Easy));
    CHECK(value(modes, Entry::Classic, ModeListModel::GameModeRole).toInt() ==
          static_cast<int>(GameViewModel::Mode::Classic));
    CHECK(value(modes, Entry::Easy, ModeListModel::DetailRole).toString() == "Slower snake. Go through the walls.");
    CHECK(value(modes, Entry::Classic, ModeListModel::DetailRole).toString() == "Faster snake. Walls end the game.");
}

TEST_CASE("Portals and Hot potato are locked, with what it takes to open them, and cannot be chosen", "[modes]")
{
    const UsLocale locale;
    ProfileViewModel profile;
    const ModeListModel& modes = *profile.modes();
    for (const Entry entry : {Entry::Portals, Entry::HotPotato})
    {
        CHECK(value(modes, entry, ModeListModel::LockedRole).toBool());
        CHECK_FALSE(value(modes, entry, ModeListModel::SelectableRole).toBool());
    }
    CHECK(value(modes, Entry::Portals, ModeListModel::GameModeRole).toInt() ==
          static_cast<int>(GameViewModel::Mode::Portals));
    CHECK(value(modes, Entry::HotPotato, ModeListModel::GameModeRole).toInt() ==
          static_cast<int>(GameViewModel::Mode::HotPotato));
    CHECK(value(modes, Entry::Portals, ModeListModel::DetailRole).toString() == "Get 2,000 points in Classic to open");
    CHECK(value(modes, Entry::HotPotato, ModeListModel::DetailRole).toString() ==
          "Get 3,000 points in Classic to open");
}

TEST_CASE("An unknown row or role gives nothing", "[modes]")
{
    ProfileViewModel profile;
    const ModeListModel& modes = *profile.modes();
    CHECK_FALSE(modes.data(QModelIndex{}, ModeListModel::NameRole).isValid());
    CHECK_FALSE(modes.data(modes.index(4), ModeListModel::NameRole).isValid());
    CHECK_FALSE(modes.data(modes.index(0), Qt::DisplayRole).isValid());
}

TEST_CASE("A score that opens a mode unlocks it for good and says so", "[profile]")
{
    ProfileViewModel profile;
    const ModeListModel& modes = *profile.modes();
    QSignalSpy changed(profile.modes(), &ModeListModel::dataChanged);
    QSignalSpy result(&profile, &ProfileViewModel::resultChanged);

    profile.record_game(Mode::CLASSIC, 2000);
    CHECK(profile.unlockedNow() == QStringList{"Portals"});
    CHECK(profile.data().unlocks.has(snake::profile::Unlockable::PORTALS));
    CHECK_FALSE(profile.data().unlocks.has(snake::profile::Unlockable::HOT_POTATO));
    CHECK(changed.count() == 1);
    CHECK(result.count() == 1);
    // Open: not locked, and it can be chosen. The other is still locked.
    CHECK_FALSE(value(modes, Entry::Portals, ModeListModel::LockedRole).toBool());
    CHECK(value(modes, Entry::Portals, ModeListModel::SelectableRole).toBool());
    CHECK(value(modes, Entry::Portals, ModeListModel::DetailRole).toString() ==
          "Go into one portal. Come out of the other.");
    CHECK(value(modes, Entry::HotPotato, ModeListModel::LockedRole).toBool());
    CHECK_FALSE(value(modes, Entry::HotPotato, ModeListModel::SelectableRole).toBool());

    // A worse game later does not close it, and does not announce it again.
    profile.record_game(Mode::CLASSIC, 10);
    CHECK(profile.unlockedNow().isEmpty());
    CHECK_FALSE(value(modes, Entry::Portals, ModeListModel::LockedRole).toBool());
    CHECK(changed.count() == 1);

    profile.record_game(Mode::CLASSIC, 3500);
    CHECK(profile.unlockedNow() == QStringList{"Hot potato"});
}

TEST_CASE("Easy scores do not open modes that are earned in Classic", "[profile]")
{
    ProfileViewModel profile;
    profile.record_game(Mode::EASY, 5000);
    CHECK(profile.unlockedNow().isEmpty());
    CHECK(profile.data().unlocks.none());
}

TEST_CASE("The best score is kept for each mode", "[profile]")
{
    GameViewModel game(counting_seeds());
    ProfileViewModel profile;
    profile.setGame(&game);
    CHECK(profile.best() == "000000");

    // A score that waits for its name already counts as the best.
    profile.record_game(Mode::CLASSIC, 420);
    CHECK(profile.best() == "000420");
    save_as(profile, "MUM");
    CHECK(profile.best() == "000420");
    // The best shown is the one of the mode being played.
    game.setMode(GameViewModel::Mode::Easy);
    CHECK(profile.best() == "000000");
    profile.record_game(Mode::EASY, 90);
    save_as(profile, "DAD");
    CHECK(profile.best() == "000090");
    game.setMode(GameViewModel::Mode::Classic);
    CHECK(profile.best() == "000420");
}

TEST_CASE("A game says whether it beat the best and by how far it fell short", "[profile]")
{
    ProfileViewModel profile;

    // Nothing scored on an empty record: no best to compare with.
    profile.record_game(Mode::CLASSIC, 0);
    CHECK_FALSE(profile.newBest());
    CHECK(profile.pointsToBest() == -1);

    profile.record_game(Mode::CLASSIC, 1480);
    CHECK(profile.newBest());
    CHECK(profile.pointsToBest() == 0);
    save_as(profile, "MUM");

    // The figures of the design: 420 against a best of 1480 is 1060 short.
    profile.record_game(Mode::CLASSIC, 420);
    CHECK_FALSE(profile.newBest());
    CHECK(profile.pointsToBest() == 1060);

    // A tie is not a new best.
    profile.record_game(Mode::CLASSIC, 1480);
    CHECK_FALSE(profile.newBest());
    CHECK(profile.pointsToBest() == 0);

    // The other mode has its own record.
    profile.record_game(Mode::EASY, 30);
    CHECK(profile.newBest());
}

TEST_CASE("The profile notes each game the view-model finishes, once", "[profile]")
{
    GameViewModel game(counting_seeds());
    ProfileViewModel profile;
    QSignalSpy result(&profile, &ProfileViewModel::resultChanged);
    QSignalSpy best(&profile, &ProfileViewModel::bestChanged);
    profile.setGame(&game);
    CHECK(profile.game() == &game);
    CHECK(best.count() == 1);

    play_into_the_wall(game);
    CHECK(result.count() == 1);
    CHECK(profile.best() == game.score());

    // The change of state to a new game and back to the running state records nothing.
    game.restart();
    CHECK(result.count() == 1);
}

TEST_CASE("Changing the game stops the profile watching the old one", "[profile]")
{
    GameViewModel first(counting_seeds());
    GameViewModel second(counting_seeds());
    ProfileViewModel profile;
    QSignalSpy result(&profile, &ProfileViewModel::resultChanged);

    profile.setGame(&first);
    profile.setGame(&first);
    profile.setGame(&second);
    play_into_the_wall(first);
    CHECK(result.count() == 0);
    play_into_the_wall(second);
    CHECK(result.count() == 1);

    profile.setGame(nullptr);
    CHECK(profile.best() == "000000");
}

TEST_CASE("A score that makes the top 10 waits for a name", "[profile][name]")
{
    ProfileViewModel profile;
    CHECK_FALSE(profile.qualifies());
    CHECK(profile.pendingRank() == 0);
    CHECK(profile.pendingScore().isEmpty());
    CHECK(profile.standing().isEmpty());

    // A score of nothing never gets on.
    profile.record_game(Mode::CLASSIC, 0);
    CHECK_FALSE(profile.qualifies());

    QSignalSpy pending(&profile, &ProfileViewModel::pendingChanged);
    profile.record_game(Mode::CLASSIC, 420);
    CHECK(profile.qualifies());
    CHECK(profile.pendingScore() == "000420");
    CHECK(profile.pendingRank() == 1);
    CHECK(pending.count() == 1);
    // Nothing is on the board until it is saved.
    CHECK(profile.data().leaderboards.of(Mode::CLASSIC).empty());
    CHECK_FALSE(profile.canSave());
}

TEST_CASE("The name is typed a letter at a time in capitals, up to twelve", "[profile][name]")
{
    ProfileViewModel profile;
    // Without a waiting score there is nothing to type into.
    profile.typeCharacter("A");
    CHECK(profile.entryName().isEmpty());

    profile.record_game(Mode::EASY, 100);
    QSignalSpy entry(&profile, &ProfileViewModel::entryChanged);
    profile.typeCharacter("m");
    profile.typeCharacter("A");
    CHECK(profile.entryName() == "MA");
    CHECK(entry.count() == 2);

    // Anything but a letter or a space is left out, and so is more than one character at a time.
    profile.typeCharacter("7");
    profile.typeCharacter("!");
    profile.typeCharacter("\xC3\xA4");
    profile.typeCharacter("");
    profile.typeCharacter("YA");
    CHECK(profile.entryName() == "MA");
    CHECK(entry.count() == 2);

    for (int i = 0; i < 20; ++i)
    {
        profile.typeCharacter("Z");
    }
    CHECK(profile.entryName() == "MAZZZZZZZZZZ");
    CHECK(profile.entryName().size() == profile.nameLength());

    profile.eraseCharacter();
    CHECK(profile.entryName() == "MAZZZZZZZZZ");
}

TEST_CASE("A name can be saved once it has a letter in it", "[profile][name]")
{
    ProfileViewModel profile;
    profile.record_game(Mode::EASY, 100);
    CHECK_FALSE(profile.canSave());
    CHECK_FALSE(profile.saveScore());

    profile.typeCharacter(" ");
    profile.typeCharacter(" ");
    CHECK_FALSE(profile.canSave());
    CHECK_FALSE(profile.saveScore());
    CHECK(profile.qualifies());

    profile.typeCharacter("a");
    CHECK(profile.canSave());

    // Taking the letter off again closes the way.
    profile.eraseCharacter();
    CHECK_FALSE(profile.canSave());
    profile.eraseCharacter();
    profile.eraseCharacter();
    profile.eraseCharacter();
    CHECK(profile.entryName().isEmpty());
}

TEST_CASE("Saving puts the score on the leaderboard under the name without its outer spaces", "[profile][name]")
{
    ProfileViewModel profile([] { return std::int64_t{1'700'000'000}; });
    profile.record_game(Mode::CLASSIC, 1480);
    QSignalSpy pending(&profile, &ProfileViewModel::pendingChanged);
    QSignalSpy recent(&profile, &ProfileViewModel::recentNamesChanged);

    for (const char letter : {' ', 'm', 'u', 'm', ' '})
    {
        profile.typeCharacter(QString(QChar::fromLatin1(letter)));
    }
    REQUIRE(profile.saveScore());

    const auto& board = profile.data().leaderboards.of(Mode::CLASSIC);
    REQUIRE(board.size() == 1);
    CHECK(board.at(0).name.view() == "MUM");
    CHECK(board.at(0).score == 1480);
    CHECK(board.at(0).unix_seconds == 1'700'000'000);
    CHECK(profile.data().leaderboards.of(Mode::EASY).empty());
    CHECK(profile.recentNames() == QStringList{"MUM"});
    CHECK(recent.count() == 1);

    CHECK_FALSE(profile.qualifies());
    CHECK(profile.pendingRank() == 0);
    CHECK(pending.count() == 1);
    CHECK(profile.entryName().isEmpty());
    CHECK(profile.best() == "000000");
    // Nothing is left to save.
    CHECK_FALSE(profile.saveScore());
}

TEST_CASE("The time of the game is taken when it ends, not when the name is saved", "[profile][name]")
{
    std::int64_t now = 1000;
    ProfileViewModel profile([&now] { return now; });
    profile.record_game(Mode::EASY, 50);
    now = 5000;
    save_as(profile, "A");
    CHECK(profile.data().leaderboards.of(Mode::EASY).at(0).unix_seconds == 1000);
}

TEST_CASE("The three latest names are kept, newest first, and a name is kept once", "[profile][name]")
{
    ProfileViewModel profile;
    for (const char* name : {"MUM", "DAD", "LEO", "MAYA", "DAD"})
    {
        profile.record_game(Mode::EASY, 10);
        save_as(profile, name);
    }
    CHECK(profile.recentNames() == QStringList{"DAD", "MAYA", "LEO"});
}

TEST_CASE("A recent name replaces the name typed", "[profile][name]")
{
    ProfileViewModel profile;
    profile.record_game(Mode::EASY, 10);
    save_as(profile, "MUM");
    profile.record_game(Mode::EASY, 20);
    save_as(profile, "DAD");

    profile.record_game(Mode::EASY, 30);
    profile.typeCharacter("X");
    profile.chooseRecent(1);
    CHECK(profile.entryName() == "MUM");
    CHECK(profile.canSave());
    profile.chooseRecent(0);
    CHECK(profile.entryName() == "DAD");

    // A place with no name, or none at all, changes nothing.
    profile.chooseRecent(2);
    profile.chooseRecent(-1);
    CHECK(profile.entryName() == "DAD");
    REQUIRE(profile.saveScore());
    CHECK(profile.data().leaderboards.of(Mode::EASY).at(0).name.view() == "DAD");
    CHECK(profile.recentNames() == QStringList{"DAD", "MUM"});

    // With no score waiting there is nothing to put a name in.
    profile.chooseRecent(0);
    CHECK(profile.entryName().isEmpty());
}

TEST_CASE("Erasing from an empty name does nothing", "[profile][name]")
{
    ProfileViewModel profile;
    profile.record_game(Mode::EASY, 10);
    QSignalSpy entry(&profile, &ProfileViewModel::entryChanged);
    profile.eraseCharacter();
    CHECK(entry.count() == 0);
}

TEST_CASE("The standing shows the place the score will take among its neighbours", "[profile][name]")
{
    ProfileViewModel profile;
    for (const auto& [name, score] : {std::pair{"MUM", 1480}, std::pair{"DAD", 1310}, std::pair{"LEO", 980}})
    {
        profile.record_game(Mode::CLASSIC, static_cast<std::uint32_t>(score));
        save_as(profile, name);
    }

    // The design's example: third place, between DAD and LEO, with the name as far as it is typed.
    profile.record_game(Mode::CLASSIC, 1280);
    CHECK(profile.pendingRank() == 3);
    profile.typeCharacter("M");
    profile.typeCharacter("A");
    const QVariantList standing = profile.standing();
    REQUIRE(standing.size() == 3);
    const auto at = [&](int index) { return standing.at(index).toMap(); };
    CHECK(at(0).value("place") == 2);
    CHECK(at(0).value("name") == "DAD");
    CHECK(at(0).value("score") == "001310");
    CHECK_FALSE(at(0).value("mine").toBool());
    CHECK(at(1).value("place") == 3);
    CHECK(at(1).value("name") == "MA");
    CHECK(at(1).value("score") == "001280");
    CHECK(at(1).value("mine").toBool());
    CHECK(at(2).value("place") == 4);
    CHECK(at(2).value("name") == "LEO");
    CHECK_FALSE(at(2).value("mine").toBool());
}

TEST_CASE("The standing at the top has no line above and at the bottom none below", "[profile][name]")
{
    ProfileViewModel profile;
    profile.record_game(Mode::CLASSIC, 500);
    save_as(profile, "MUM");

    profile.record_game(Mode::CLASSIC, 900);
    QVariantList standing = profile.standing();
    REQUIRE(standing.size() == 2);
    CHECK(standing.at(0).toMap().value("mine").toBool());
    CHECK(standing.at(0).toMap().value("place") == 1);
    CHECK(standing.at(1).toMap().value("name") == "MUM");
    CHECK(standing.at(1).toMap().value("place") == 2);

    profile.record_game(Mode::CLASSIC, 100);
    standing = profile.standing();
    REQUIRE(standing.size() == 2);
    CHECK(standing.at(0).toMap().value("name") == "MUM");
    CHECK(standing.at(1).toMap().value("mine").toBool());
    CHECK(standing.at(1).toMap().value("place") == 2);
}

TEST_CASE("On a full board the last place has nothing below it and a tie does not get on", "[profile][name]")
{
    ProfileViewModel profile;
    for (std::uint32_t score = 100; score <= 1000; score += 100)
    {
        profile.record_game(Mode::EASY, score);
        save_as(profile, "AAA");
    }
    REQUIRE(profile.data().leaderboards.of(Mode::EASY).size() == 10);

    // Equal to the 10th entry: the earlier one ranks higher, so this does not qualify.
    profile.record_game(Mode::EASY, 100);
    CHECK_FALSE(profile.qualifies());
    CHECK(profile.standing().isEmpty());

    // Better than the 10th: it takes its place, and the old 10th falls off, so there is no line below.
    profile.record_game(Mode::EASY, 150);
    CHECK(profile.pendingRank() == 10);
    const QVariantList standing = profile.standing();
    REQUIRE(standing.size() == 2);
    CHECK(standing.at(1).toMap().value("mine").toBool());
    save_as(profile, "BBB");
    const auto& board = profile.data().leaderboards.of(Mode::EASY);
    CHECK(board.size() == 10);
    CHECK(board.at(9).score == 150);
}

TEST_CASE("A score that is not saved can be let go, and the next game replaces it", "[profile][name]")
{
    ProfileViewModel profile;
    profile.record_game(Mode::CLASSIC, 700);
    profile.discardScore();
    CHECK_FALSE(profile.qualifies());
    CHECK(profile.best() == "000000");
    profile.discardScore();

    profile.record_game(Mode::CLASSIC, 800);
    profile.typeCharacter("A");
    profile.record_game(Mode::CLASSIC, 900);
    CHECK(profile.pendingScore() == "000900");
    CHECK(profile.entryName().isEmpty());
    // The game that was never saved does not count as the best to beat.
    CHECK(profile.newBest());
}

TEST_CASE("Without a save file the profile lives in memory", "[profile][save]")
{
    ProfileViewModel profile;
    CHECK(profile.saveFile().isEmpty());
    CHECK_FALSE(profile.persistent());
    profile.setSaveFile("");
    CHECK_FALSE(profile.persistent());
}

TEST_CASE("Unlocks, names and scores come back from the save file", "[profile][save]")
{
    const QTemporaryDir folder;
    REQUIRE(folder.isValid());
    const QString path = folder.filePath("deeper/save.snk");

    {
        ProfileViewModel profile;
        QSignalSpy changed(&profile, &ProfileViewModel::saveFileChanged);
        profile.setSaveFile(path);
        CHECK(changed.count() == 1);
        CHECK(profile.saveFile() == path);
        CHECK(profile.persistent());
        // The same file again is no change.
        profile.setSaveFile(path);
        CHECK(changed.count() == 1);

        // A game that opens a mode is written without waiting for a name, a moment after it ends.
        profile.record_game(Mode::CLASSIC, 2100);
        REQUIRE(changed.wait(5000));
        CHECK(QFile::exists(path));
        save_as(profile, "MAYA");
        profile.record_game(Mode::EASY, 40);
        save_as(profile, "LEO");
    }

    ProfileViewModel again;
    again.setSaveFile(path);
    CHECK(again.persistent());
    CHECK(again.data().unlocks.has(snake::profile::Unlockable::PORTALS));
    CHECK(again.recentNames() == QStringList{"LEO", "MAYA"});
    REQUIRE(again.data().leaderboards.of(Mode::CLASSIC).size() == 1);
    CHECK(again.data().leaderboards.of(Mode::CLASSIC).at(0).name.view() == "MAYA");
    CHECK(again.data().leaderboards.of(Mode::CLASSIC).at(0).score == 2100);
    CHECK(again.data().leaderboards.of(Mode::EASY).at(0).name.view() == "LEO");
    // The mode list was told, so Portals is open on the title screen.
    CHECK_FALSE(value(*again.modes(), Entry::Portals, ModeListModel::LockedRole).toBool());

    GameViewModel game(counting_seeds());
    game.setMode(GameViewModel::Mode::Classic);
    again.setGame(&game);
    CHECK(again.best() == "002100");
}

TEST_CASE("A first run has no file and starts afresh", "[profile][save]")
{
    const QTemporaryDir folder;
    ProfileViewModel profile;
    profile.setSaveFile(folder.filePath("save.snk"));
    CHECK(profile.persistent());
    CHECK(profile.recentNames().isEmpty());
    CHECK_FALSE(QFile::exists(folder.filePath("save.snk")));
}

TEST_CASE("A damaged save file is put aside and the profile starts afresh", "[profile][save]")
{
    const QTemporaryDir folder;
    const QString path = folder.filePath("save.snk");
    {
        QFile file(path);
        REQUIRE(file.open(QIODevice::WriteOnly));
        file.write("this is not a save file");
    }

    ProfileViewModel profile;
    profile.setSaveFile(path);
    CHECK(profile.persistent());
    CHECK(profile.recentNames().isEmpty());
    CHECK_FALSE(QFile::exists(path));
    CHECK(QFile::exists(path + ".damaged"));

    profile.record_game(Mode::EASY, 10);
    save_as(profile, "A");
    CHECK(QFile::exists(path));
}

TEST_CASE("A save file from a newer version is left as it is", "[profile][save]")
{
    const QTemporaryDir folder;
    const QString path = folder.filePath("save.snk");
    const QByteArray newer("SNKS\x63\x00more than this program knows", 32);
    {
        QFile file(path);
        REQUIRE(file.open(QIODevice::WriteOnly));
        file.write(newer);
    }

    ProfileViewModel profile;
    profile.setSaveFile(path);
    CHECK_FALSE(profile.persistent());
    profile.record_game(Mode::EASY, 10);
    save_as(profile, "A");

    QFile file(path);
    REQUIRE(file.open(QIODevice::ReadOnly));
    CHECK(file.readAll() == newer);
    CHECK_FALSE(QFile::exists(path + ".damaged"));
}

TEST_CASE("A save file that cannot be read is left alone", "[profile][save]")
{
    const QTemporaryDir folder;
    // A folder in the place of the file: it exists and cannot be opened for reading.
    REQUIRE(QDir(folder.path()).mkdir("save.snk"));

    ProfileViewModel profile;
    profile.setSaveFile(folder.filePath("save.snk"));
    CHECK_FALSE(profile.persistent());
}

TEST_CASE("A save that cannot be written does not stop the game", "[profile][save]")
{
    const QTemporaryDir folder;
    // The folder of the save file is a file, so it can never be made.
    QFile blocker(folder.filePath("blocker"));
    REQUIRE(blocker.open(QIODevice::WriteOnly));
    blocker.close();

    ProfileViewModel profile;
    profile.setSaveFile(folder.filePath("blocker/save.snk"));
    CHECK(profile.persistent());
    profile.record_game(Mode::EASY, 10);
    save_as(profile, "A");
    CHECK(profile.data().leaderboards.of(Mode::EASY).size() == 1);
    CHECK_FALSE(QFile::exists(folder.filePath("blocker/save.snk")));
}

TEST_CASE("The end of a game is written a moment later, not in the frame that ends it", "[profile][save]")
{
    const QTemporaryDir folder;
    const QString path = folder.filePath("save.snk");
    ProfileViewModel profile;
    profile.setSaveFile(path);
    QSignalSpy written(&profile, &ProfileViewModel::saveFileChanged);
    profile.record_game(Mode::CLASSIC, 2100);
    CHECK(written.count() == 0);
    CHECK_FALSE(QFile::exists(path));

    CHECK(written.wait(5000));
    CHECK(written.count() == 1);
    CHECK(QFile::exists(path));
}

TEST_CASE("What a game left to write is written when the program closes or another file is chosen", "[profile][save]")
{
    const QTemporaryDir folder;
    const QString path = folder.filePath("save.snk");
    {
        ProfileViewModel profile;
        profile.setSaveFile(path);
        profile.record_game(Mode::CLASSIC, 2100);
        SECTION("the program closes")
        {
            CHECK_FALSE(QFile::exists(path));
        }
        SECTION("another file is chosen")
        {
            profile.setSaveFile(folder.filePath("other.snk"));
            CHECK(QFile::exists(path));
            CHECK_FALSE(QFile::exists(folder.filePath("other.snk")));
        }
    }
    ProfileViewModel again;
    again.setSaveFile(path);
    CHECK(again.data().unlocks.has(snake::profile::Unlockable::PORTALS));
}

TEST_CASE("Choosing another file drops the score that waited for a name", "[profile][save]")
{
    const QTemporaryDir folder;
    ProfileViewModel profile;
    profile.record_game(Mode::EASY, 10);
    REQUIRE(profile.qualifies());
    profile.setSaveFile(folder.filePath("save.snk"));
    CHECK_FALSE(profile.qualifies());
}

namespace
{

QVariant line_value(const snake::ui::LeaderboardModel& model, int row, snake::ui::LeaderboardModel::Role role)
{
    return model.data(model.index(row), role);
}

} // namespace

TEST_CASE("The leaderboard model lists the lines of the mode shown, best first", "[profile][leaderboard]")
{
    using snake::ui::LeaderboardModel;
    ProfileViewModel profile;
    const LeaderboardModel& board = *profile.leaderboard();
    CHECK(board.rowCount() == 0);
    CHECK(board.rowCount(board.index(0)) == 0);
    CHECK(board.roleNames().size() == 4);

    profile.record_game(Mode::EASY, 300);
    save_as(profile, "LEO");
    profile.record_game(Mode::CLASSIC, 1480);
    save_as(profile, "MUM");
    profile.record_game(Mode::CLASSIC, 1310);
    save_as(profile, "DAD");

    // The leaderboard is on the mode just played.
    CHECK(profile.boardMode() == GameViewModel::Mode::Classic);
    REQUIRE(board.rowCount() == 2);
    CHECK(line_value(board, 0, LeaderboardModel::PlaceRole) == 1);
    CHECK(line_value(board, 0, LeaderboardModel::NameRole) == "MUM");
    CHECK(line_value(board, 0, LeaderboardModel::ScoreRole) == "001480");
    CHECK(line_value(board, 1, LeaderboardModel::PlaceRole) == 2);
    CHECK(line_value(board, 1, LeaderboardModel::NameRole) == "DAD");

    QSignalSpy mode(&profile, &ProfileViewModel::boardModeChanged);
    profile.setBoardMode(GameViewModel::Mode::Easy);
    CHECK(mode.count() == 1);
    profile.setBoardMode(GameViewModel::Mode::Easy);
    CHECK(mode.count() == 1);
    REQUIRE(board.rowCount() == 1);
    CHECK(line_value(board, 0, LeaderboardModel::NameRole) == "LEO");
}

TEST_CASE("Only the line saved last is marked, and only on its own mode's board", "[profile][leaderboard]")
{
    using snake::ui::LeaderboardModel;
    ProfileViewModel profile;
    const LeaderboardModel& board = *profile.leaderboard();
    profile.record_game(Mode::CLASSIC, 500);
    save_as(profile, "MUM");
    profile.record_game(Mode::CLASSIC, 900);
    save_as(profile, "DAD");

    // DAD went in above MUM.
    CHECK(line_value(board, 0, LeaderboardModel::NameRole) == "DAD");
    CHECK(line_value(board, 0, LeaderboardModel::LatestRole).toBool());
    CHECK_FALSE(line_value(board, 1, LeaderboardModel::LatestRole).toBool());

    profile.setBoardMode(GameViewModel::Mode::Easy);
    CHECK(board.rowCount() == 0);
}

TEST_CASE("The leaderboard model gives nothing for a row that is not there", "[profile][leaderboard]")
{
    using snake::ui::LeaderboardModel;
    ProfileViewModel profile;
    profile.record_game(Mode::EASY, 10);
    save_as(profile, "A");
    const LeaderboardModel& board = *profile.leaderboard();
    CHECK_FALSE(board.data(QModelIndex{}, LeaderboardModel::NameRole).isValid());
    CHECK_FALSE(board.data(board.index(1), LeaderboardModel::NameRole).isValid());
    CHECK_FALSE(board.data(board.index(0), Qt::DisplayRole).isValid());
}

TEST_CASE("The leaderboard comes back from the save file with no line marked", "[profile][leaderboard]")
{
    using snake::ui::LeaderboardModel;
    const QTemporaryDir folder;
    const QString path = folder.filePath("save.snk");
    {
        ProfileViewModel profile;
        profile.setSaveFile(path);
        profile.record_game(Mode::EASY, 70);
        save_as(profile, "MAYA");
    }
    ProfileViewModel again;
    again.setSaveFile(path);
    again.setBoardMode(GameViewModel::Mode::Easy);
    const LeaderboardModel& board = *again.leaderboard();
    REQUIRE(board.rowCount() == 1);
    CHECK(line_value(board, 0, LeaderboardModel::NameRole) == "MAYA");
    CHECK_FALSE(line_value(board, 0, LeaderboardModel::LatestRole).toBool());
}

TEST_CASE("The settings start as a first run has them", "[profile][settings]")
{
    ProfileViewModel profile;
    CHECK(profile.controls() == ProfileViewModel::Controls::Tilt);
    CHECK_FALSE(profile.invertAxes());
    CHECK(profile.sound());
    CHECK(profile.music());
    CHECK(profile.volume() == profile.volumeMax());
    CHECK_FALSE(profile.reducedMotion());
}

TEST_CASE("A setting that changes says so once, and one that does not says nothing", "[profile][settings]")
{
    ProfileViewModel profile;
    QSignalSpy changed(&profile, &ProfileViewModel::settingsChanged);

    profile.setInvertAxes(true);
    profile.setSound(false);
    profile.setMusic(false);
    profile.setReducedMotion(true);
    profile.setVolume(4);
    profile.setControls(ProfileViewModel::Controls::Dpad);
    CHECK(changed.count() == 6);
    CHECK(profile.volume() == 4);
    CHECK(profile.invertAxes());
    CHECK_FALSE(profile.sound());
    CHECK_FALSE(profile.music());
    CHECK(profile.reducedMotion());
    CHECK(profile.controls() == ProfileViewModel::Controls::Dpad);
    CHECK(profile.data().settings.controls == snake::profile::ControlScheme::DPAD);

    profile.setInvertAxes(true);
    profile.setSound(false);
    profile.setMusic(false);
    profile.setReducedMotion(true);
    profile.setVolume(4);
    profile.setControls(ProfileViewModel::Controls::Dpad);
    CHECK(changed.count() == 6);
}

TEST_CASE("A volume outside 0 to the loudest is brought to the nearest level", "[profile][settings][volume]")
{
    ProfileViewModel profile;
    profile.setVolume(-3);
    CHECK(profile.volume() == 0);
    profile.setVolume(99);
    CHECK(profile.volume() == profile.volumeMax());
    CHECK(profile.volumeMax() == 10);
}

TEST_CASE("The settings come back from the save file", "[profile][settings]")
{
    const QTemporaryDir folder;
    const QString path = folder.filePath("save.snk");
    {
        ProfileViewModel profile;
        profile.setSaveFile(path);
        profile.setControls(ProfileViewModel::Controls::Swipe);
        profile.setInvertAxes(true);
        profile.setSound(false);
        profile.setMusic(false);
        profile.setReducedMotion(true);
        profile.setVolume(3);
    }

    ProfileViewModel again;
    QSignalSpy changed(&again, &ProfileViewModel::settingsChanged);
    again.setSaveFile(path);
    CHECK(changed.count() == 1);
    CHECK(again.controls() == ProfileViewModel::Controls::Swipe);
    CHECK(again.invertAxes());
    CHECK_FALSE(again.sound());
    CHECK_FALSE(again.music());
    CHECK(again.reducedMotion());
    CHECK(again.volume() == 3);
}

TEST_CASE("A first run starts with reduced motion when the system asks for it", "[profile][settings]")
{
    const auto now = [] { return std::int64_t{0}; };
    const QTemporaryDir folder;

    ProfileViewModel asks(now, [] { return true; });
    asks.setSaveFile(folder.filePath("first.snk"));
    CHECK(asks.reducedMotion());

    ProfileViewModel does_not_ask(now, [] { return false; });
    does_not_ask.setSaveFile(folder.filePath("second.snk"));
    CHECK_FALSE(does_not_ask.reducedMotion());

    // Without a file there is no first run to speak of.
    ProfileViewModel in_memory(now, [] { return true; });
    CHECK_FALSE(in_memory.reducedMotion());
}

TEST_CASE("A choice made on an earlier run is not overruled by the system", "[profile][settings]")
{
    const auto now = [] { return std::int64_t{0}; };
    const QTemporaryDir folder;
    const QString path = folder.filePath("save.snk");
    {
        ProfileViewModel profile(now, [] { return true; });
        profile.setSaveFile(path);
        REQUIRE(profile.reducedMotion());
        profile.setReducedMotion(false);
    }
    ProfileViewModel again(now, [] { return true; });
    again.setSaveFile(path);
    CHECK_FALSE(again.reducedMotion());
}

TEST_CASE("A damaged save file starts afresh with the system's motion preference", "[profile][settings]")
{
    const QTemporaryDir folder;
    const QString path = folder.filePath("save.snk");
    {
        QFile file(path);
        REQUIRE(file.open(QIODevice::WriteOnly));
        file.write("damaged");
    }
    ProfileViewModel profile([] { return std::int64_t{0}; }, [] { return true; });
    profile.setSaveFile(path);
    CHECK(profile.reducedMotion());
}

TEST_CASE("Resetting a leaderboard empties it and leaves the other and the unlocks", "[profile][settings]")
{
    ProfileViewModel profile;
    profile.record_game(Mode::CLASSIC, 2500);
    save_as(profile, "MUM");
    profile.record_game(Mode::EASY, 300);
    save_as(profile, "LEO");
    REQUIRE(profile.data().unlocks.has(snake::profile::Unlockable::PORTALS));

    GameViewModel game(counting_seeds());
    game.setMode(GameViewModel::Mode::Classic);
    profile.setGame(&game);
    REQUIRE(profile.best() == "002500");
    QSignalSpy best(&profile, &ProfileViewModel::bestChanged);

    profile.resetLeaderboard(GameViewModel::Mode::Classic);
    CHECK(best.count() == 1);
    CHECK(profile.data().leaderboards.of(Mode::CLASSIC).empty());
    CHECK(profile.best() == "000000");
    CHECK(profile.data().leaderboards.of(Mode::EASY).size() == 1);
    CHECK(profile.data().unlocks.has(snake::profile::Unlockable::PORTALS));
    // The names that were used are still the recent ones.
    CHECK(profile.recentNames() == QStringList{"LEO", "MUM"});
    // The board the screen shows follows, and nothing on it is marked as the latest.
    profile.setBoardMode(GameViewModel::Mode::Classic);
    CHECK(profile.leaderboard()->rowCount() == 0);
}

TEST_CASE("A reset is written to the save file", "[profile][settings]")
{
    const QTemporaryDir folder;
    const QString path = folder.filePath("save.snk");
    {
        ProfileViewModel profile;
        profile.setSaveFile(path);
        profile.record_game(Mode::EASY, 10);
        save_as(profile, "A");
        profile.resetLeaderboard(GameViewModel::Mode::Easy);
    }
    ProfileViewModel again;
    again.setSaveFile(path);
    CHECK(again.data().leaderboards.of(Mode::EASY).empty());
}

TEST_CASE("A reset takes back the place a waiting score was given", "[profile][settings]")
{
    ProfileViewModel profile;
    profile.record_game(Mode::EASY, 10);
    REQUIRE(profile.qualifies());
    profile.resetLeaderboard(GameViewModel::Mode::Classic);
    CHECK(profile.qualifies());
    profile.resetLeaderboard(GameViewModel::Mode::Easy);
    CHECK_FALSE(profile.qualifies());
}

TEST_CASE("Asking to recalibrate tilt tells whoever reads the tilt", "[profile][settings]")
{
    ProfileViewModel profile;
    QSignalSpy asked(&profile, &ProfileViewModel::calibrationRequested);
    profile.calibrateTilt();
    CHECK(asked.count() == 1);
}

TEST_CASE("Without a GUI application the system asks for no reduced motion", "[profile][settings]")
{
    CHECK_FALSE(snake::ui::system_prefers_reduced_motion());
}

namespace
{

QVariant row(const AchievementListModel& model, Achievement achievement, AchievementListModel::Role role)
{
    return model.data(model.index(static_cast<int>(achievement)), role);
}

// A version 3 file, the one the library's tests pin: Easy and Classic scores, Portals open, no achievements.
constexpr std::array<std::uint8_t, 99> SAVE_FILE_V3{
    0x53, 0x4E, 0x4B, 0x53, 0x03, 0x00, 0x53, 0x00, 0x01, 0x0B, 0x06, 0x01, 0x00, 0x00, 0x00, 0x02, 0x04,
    0x49, 0x41, 0x49, 0x4E, 0x09, 0x4D, 0x41, 0x52, 0x59, 0x20, 0x4A, 0x41, 0x4E, 0x45, 0x02, 0x04, 0x49,
    0x41, 0x49, 0x4E, 0xCE, 0x04, 0x00, 0x00, 0x80, 0xC1, 0xFA, 0x68, 0x00, 0x00, 0x00, 0x00, 0x09, 0x4D,
    0x41, 0x52, 0x59, 0x20, 0x4A, 0x41, 0x4E, 0x45, 0xC2, 0x01, 0x00, 0x00, 0x40, 0xBA, 0xF6, 0x68, 0x00,
    0x00, 0x00, 0x00, 0x01, 0x04, 0x49, 0x41, 0x49, 0x4E, 0x92, 0x09, 0x00, 0x00, 0x20, 0x4E, 0xFB, 0x68,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x87, 0xFC, 0x29, 0x96, 0x44, 0x80, 0xD0, 0x5C,
};

} // namespace

TEST_CASE("The achievement list has the twelve achievements in order, none earned", "[achievements]")
{
    const UsLocale locale;
    ProfileViewModel profile;
    const AchievementListModel& list = *profile.achievements();
    REQUIRE(list.rowCount() == 12);
    CHECK(list.rowCount(list.index(0)) == 0);
    CHECK(list.roleNames().size() == 5);
    for (int number = 0; number < 12; ++number)
    {
        const auto achievement = static_cast<Achievement>(number);
        CHECK(row(list, achievement, AchievementListModel::NumberRole).toInt() == number);
        CHECK_FALSE(row(list, achievement, AchievementListModel::EarnedRole).toBool());
        CHECK_FALSE(row(list, achievement, AchievementListModel::NameRole).toString().isEmpty());
        CHECK_FALSE(row(list, achievement, AchievementListModel::DescriptionRole).toString().isEmpty());
    }

    CHECK(row(list, Achievement::WRAP, AchievementListModel::NameRole).toString() == "Through the wall");
    CHECK(row(list, Achievement::WRAP, AchievementListModel::DescriptionRole).toString() ==
          "In Easy, go through one side of the board and come back on the opposite side.");
    CHECK(row(list, Achievement::COMBO, AchievementListModel::DescriptionRole).toString() ==
          "Eat a blueberry worth 50 points.");
    CHECK(row(list, Achievement::BERRIES_100, AchievementListModel::NameRole).toString() == "100 blueberries");
    CHECK(row(list, Achievement::BERRIES_1000, AchievementListModel::NameRole).toString() == "1,000 blueberries");
    CHECK(row(list, Achievement::BERRIES_1000, AchievementListModel::DescriptionRole).toString() ==
          "Eat a total of 1,000 blueberries in one or more games.");
    CHECK(row(list, Achievement::ALL_MODES, AchievementListModel::NameRole).toString() == "All four modes");
    CHECK(row(list, Achievement::HOT_POTATO, AchievementListModel::DescriptionRole).toString() ==
          "Open the Hot potato mode.");
}

TEST_CASE("The numbers in the achievement texts come from the rules", "[achievements]")
{
    const UsLocale locale;
    ProfileViewModel profile;
    const AchievementListModel& list = *profile.achievements();
    const QLocale us;
    CHECK(row(list, Achievement::COMBO, AchievementListModel::DescriptionRole)
              .toString()
              .contains(us.toString(snake::sim::Scoring::FOOD_POINTS * snake::sim::Scoring::MAX_COMBO)));
    CHECK(row(list, Achievement::BERRIES_100, AchievementListModel::NameRole)
              .toString()
              .contains(us.toString(snake::profile::BERRIES_100_TARGET)));
    CHECK(row(list, Achievement::BERRIES_1000, AchievementListModel::NameRole)
              .toString()
              .contains(us.toString(snake::profile::BERRIES_1000_TARGET)));
}

TEST_CASE("An unknown row or role of the achievement list gives nothing", "[achievements]")
{
    ProfileViewModel profile;
    const AchievementListModel& list = *profile.achievements();
    CHECK_FALSE(list.data(QModelIndex{}, AchievementListModel::NameRole).isValid());
    CHECK_FALSE(list.data(list.index(12), AchievementListModel::NameRole).isValid());
    CHECK_FALSE(list.data(list.index(0), Qt::DisplayRole).isValid());
}

TEST_CASE("A game whose tally meets a rule earns it, says so once and keeps it", "[achievements]")
{
    ProfileViewModel profile;
    const AchievementListModel& list = *profile.achievements();
    QSignalSpy result(&profile, &ProfileViewModel::resultChanged);
    QSignalSpy changed(profile.achievements(), &AchievementListModel::dataChanged);
    CHECK(profile.achievedNow().isEmpty());

    const auto bonus = tally_of(Played{.bonus = true});
    profile.record_game(Mode::CLASSIC, 100, bonus);
    CHECK(profile.achievedNow() == QStringList{"Bonus item"});
    CHECK(result.count() == 1);
    CHECK(changed.count() == 1);
    CHECK(row(list, Achievement::BONUS, AchievementListModel::EarnedRole).toBool());
    CHECK_FALSE(row(list, Achievement::PORTAL, AchievementListModel::EarnedRole).toBool());
    CHECK(profile.data().achievements.has(Achievement::BONUS));

    // The next identical game earns nothing new, and the list still has it.
    profile.record_game(Mode::CLASSIC, 100, bonus);
    CHECK(profile.achievedNow().isEmpty());
    CHECK(result.count() == 2);
    CHECK(row(list, Achievement::BONUS, AchievementListModel::EarnedRole).toBool());
}

TEST_CASE("What a game earned is named in the order of the list", "[achievements]")
{
    ProfileViewModel profile;
    profile.record_game(Mode::CLASSIC, 100, tally_of(Played{.bonus = true, .portal = true, .shed = true}));
    CHECK(profile.achievedNow() == QStringList{"Bonus item", "Through a portal", "Shed in time"});
}

TEST_CASE("A game with an empty tally earns only what the score and the unlocks give", "[achievements]")
{
    ProfileViewModel profile;
    profile.record_game(Mode::CLASSIC, 100);
    CHECK(profile.achievedNow().isEmpty());
    CHECK(profile.data().achievements.none());

    // A score that opens Portals earns the achievement for it, and so does the next one for Hot potato.
    profile.record_game(Mode::CLASSIC, 2000);
    CHECK(profile.achievedNow() == QStringList{"Portals open"});
    profile.record_game(Mode::CLASSIC, 3000);
    CHECK(profile.achievedNow() == QStringList{"Hot potato open"});
}

TEST_CASE("A score that beats a saved best earns New best, and the first game does not", "[achievements]")
{
    ProfileViewModel profile;
    profile.record_game(Mode::EASY, 100);
    CHECK(profile.newBest());
    CHECK(profile.achievedNow().isEmpty());
    save_as(profile, "MUM");

    profile.record_game(Mode::EASY, 200);
    CHECK(profile.achievedNow() == QStringList{"New best"});
}

TEST_CASE("A game of each mode earns All four modes", "[achievements]")
{
    ProfileViewModel profile;
    profile.record_game(Mode::EASY, 1);
    profile.record_game(Mode::CLASSIC, 1);
    profile.record_game(Mode::PORTALS, 1);
    CHECK_FALSE(profile.data().achievements.has(Achievement::ALL_MODES));
    profile.record_game(Mode::HOT_POTATO, 1);
    CHECK(profile.achievedNow() == QStringList{"All four modes"});
}

TEST_CASE("The blueberries of every game are counted, and the list shows how far they have come", "[achievements]")
{
    const UsLocale locale;
    ProfileViewModel profile;
    const AchievementListModel& list = *profile.achievements();
    CHECK(row(list, Achievement::BERRIES_100, AchievementListModel::ProgressRole).toString() == "0 / 100");
    CHECK(row(list, Achievement::BERRIES_1000, AchievementListModel::ProgressRole).toString() == "0 / 1,000");
    // The others have no count to show.
    CHECK(row(list, Achievement::WRAP, AchievementListModel::ProgressRole).toString().isEmpty());
    CHECK(row(list, Achievement::ALL_MODES, AchievementListModel::ProgressRole).toString().isEmpty());

    profile.record_game(Mode::CLASSIC, 100, tally_of(Played{.blueberries = 37}));
    CHECK(row(list, Achievement::BERRIES_100, AchievementListModel::ProgressRole).toString() == "37 / 100");
    CHECK(row(list, Achievement::BERRIES_1000, AchievementListModel::ProgressRole).toString() == "37 / 1,000");
    CHECK_FALSE(row(list, Achievement::BERRIES_100, AchievementListModel::EarnedRole).toBool());

    profile.record_game(Mode::CLASSIC, 100, tally_of(Played{.blueberries = 63}));
    CHECK(profile.achievedNow() == QStringList{"100 blueberries"});
    CHECK(row(list, Achievement::BERRIES_100, AchievementListModel::EarnedRole).toBool());
    CHECK(row(list, Achievement::BERRIES_100, AchievementListModel::ProgressRole).toString() == "100 / 100");
    CHECK(row(list, Achievement::BERRIES_1000, AchievementListModel::ProgressRole).toString() == "100 / 1,000");
}

TEST_CASE("What a game earned is written to the save file and read back", "[achievements][save]")
{
    const UsLocale locale;
    const QTemporaryDir folder;
    const QString path = folder.filePath("save.snk");
    {
        ProfileViewModel profile;
        profile.setSaveFile(path);
        profile.record_game(Mode::CLASSIC, 100, tally_of(Played{.blueberries = 40, .bonus = true}));
        REQUIRE(profile.achievedNow() == QStringList{"Bonus item"});
    }
    ProfileViewModel again;
    again.setSaveFile(path);
    CHECK(again.data().achievements.has(Achievement::BONUS));
    CHECK(again.data().achievements.blueberries_eaten() == 40);
    const AchievementListModel& list = *again.achievements();
    CHECK(row(list, Achievement::BONUS, AchievementListModel::EarnedRole).toBool());
    CHECK(row(list, Achievement::BERRIES_100, AchievementListModel::ProgressRole).toString() == "40 / 100");
    // Nothing was earned in this run.
    CHECK(again.achievedNow().isEmpty());
}

TEST_CASE("Loading a save file refreshes the list", "[achievements][save]")
{
    const QTemporaryDir folder;
    const QString path = folder.filePath("save.snk");
    {
        ProfileViewModel profile;
        profile.setSaveFile(path);
        profile.record_game(Mode::CLASSIC, 100, tally_of(Played{.portal = true}));
    }
    ProfileViewModel again;
    QSignalSpy changed(again.achievements(), &AchievementListModel::dataChanged);
    again.setSaveFile(path);
    CHECK(changed.count() == 1);
    CHECK(row(*again.achievements(), Achievement::PORTAL, AchievementListModel::EarnedRole).toBool());
}

TEST_CASE("A version 3 save with Portals open loads with that achievement earned", "[achievements][save]")
{
    const QTemporaryDir folder;
    const QString path = folder.filePath("save.snk");
    {
        QFile file(path);
        REQUIRE(file.open(QIODevice::WriteOnly));
        file.write(reinterpret_cast<const char*>(SAVE_FILE_V3.data()), static_cast<qint64>(SAVE_FILE_V3.size()));
    }
    ProfileViewModel profile;
    profile.setSaveFile(path);
    REQUIRE(profile.persistent());
    REQUIRE(profile.data().unlocks.has(snake::profile::Unlockable::PORTALS));
    const AchievementListModel& list = *profile.achievements();
    CHECK(row(list, Achievement::PORTALS, AchievementListModel::EarnedRole).toBool());
    CHECK_FALSE(row(list, Achievement::HOT_POTATO, AchievementListModel::EarnedRole).toBool());
    CHECK(profile.data().achievements.blueberries_eaten() == 0);
    // Nothing is announced for what a load found.
    CHECK(profile.achievedNow().isEmpty());
}

TEST_CASE("The profile reads the tally of the game it watches", "[achievements]")
{
    GameViewModel game(counting_seeds());
    ProfileViewModel profile;
    profile.setGame(&game);
    play_into_the_wall(game);
    // Whatever the game came to, what is counted is what the game's tally holds.
    CHECK(profile.data().achievements.blueberries_eaten() == game.tally().blueberries());
    CHECK(profile.data().achievements.modes_finished() == (1U << static_cast<unsigned>(Mode::CLASSIC)));
}

TEST_CASE("A full tally earns every achievement a game can in one go", "[achievements]")
{
    ProfileViewModel profile;
    profile.record_game(Mode::EASY, 100);
    save_as(profile, "MUM");
    profile.record_game(Mode::EASY, 3000, full_tally());
    CHECK(profile.achievedNow() == QStringList{"Through the wall", "Bonus item", "Top combo", "New best", "Top speed",
                                               "Through a portal", "Shed in time"});
}
