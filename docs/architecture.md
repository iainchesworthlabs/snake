# Architecture

```text
libs/sim/             portable library (see below): board cells, directions, fixed-capacity containers,
                      seeded random numbers; public headers, sources, tests
  include/snake/sim/
  src/
  tests/
libs/audio/           portable library: note table, synthesiser, sound effects and tunes as data; public headers,
                      sources, tests
  include/snake/audio/
  src/
  tests/
libs/input/           portable library: tilt processor, sample sources, swipe recogniser, direction selector, joystick
                      steering, key and gamepad maps; public headers, sources, tests
  include/snake/input/
  src/
  tests/
libs/profile/         portable library: player names, leaderboards, recent names, settings, unlocks, achievements and the
                      save format; public headers, sources, tests
  include/snake/profile/
  src/
  tests/
libs/raster/          portable library: paints the board into 16-bit pixels (the ESP32-P4's panel); public headers,
                      sources, tests
  include/snake/raster/
  src/
  tests/
libs/profiling/       Tracy's zones and the switch that starts the profiler, or empty ones (profiling.md); public headers,
                      sources, tests. Its Tracy port is in cmake/ports/, the window's frames in apps/snake/src/profiling/
libs/core/            Qt-free library: logging, version, window settings; public headers, sources, tests
  include/snake/
  src/
  tests/
apps/snake-esp/       ESP-IDF project, not built with the rest: the ESP32-P4 front end (LVGL on the board support package's
                      panel and touch) over the portable libraries as one component; see its README.md
apps/snake/           Qt Quick application
  src/                main.cpp
  src/about/          the version, licence texts and source location of the About screen
  src/board/          the board item, the shapes it draws and the short-lived effects
  src/device/         accelerometer, haptics, gamepad, screen lock and Game Center, with a directory for each system
  src/input/          Qt key codes to the keys of libs/input
  src/language/       which catalogue to load
  src/platform/       audio output, save file, reduced motion, touch screen
  src/theme/          the design tokens and the fonts
  src/viewmodel/      thin QObject classes that QML binds to (camelCase names, see below)
  qml/                Main.qml, a file for each screen, and the controls they share
  fonts/              the bundled fonts
  translations/       snake_<language>.ts
  packaging/          iOS and Android packaging, and the Game Center components
  tests/              view-model, board, screen, theme, audio and translation tests
cmake/icl/            vendored CMake modules from icl-common-infra (do not edit)
tools/                project scripts, baselines and coverage floors
```

## Portable libraries

`libs/sim` holds the rules of the game and is a portable library (section 3.1 of the project standard). It includes
no Qt or platform header and uses no exceptions, RTTI, iostream or clock, and nothing in it allocates after
construction, so the same code runs on the desktop, on phones and on the ESP32-P4. Its sources are built with
exceptions and RTTI off. The random number generator is its own (PCG32), because the standard library's generators
and distributions give different numbers on different implementations, and a recorded game must replay identically.
A game can be saved and compared. A snapshot holds all of a game's state and has a byte form that is the same on every
platform. The state hash is FNV-1a over those bytes. A replay is the mode, the seed and every turn, with the tick count,
score and hash the game ended on, and it has its own byte form. The golden replay tests play recorded games and compare
the result with the stored values on every platform leg, which is the check that the rules behave identically
everywhere. The golden values come from the library itself, so a change to a rule makes them fail on purpose and they
are updated in the same pull request.
A game has a `Variant`, which its mode chooses (`variant_of()`): PLAIN is food and a bonus item, PORTALS puts two pairs of
portals on the board (the cells are part of the game's state, chosen from the seed, and a head that steps onto one comes out
of its partner), and HOT_POTATO adds bomb food that, once eaten, stays in the body on the cell where it was swallowed
until the tail reaches it, and a `shed()` that drops the body behind it (rules 22 and 23 of the roadmap). A snapshot of a
plain game is still written as version 1, byte for byte as before there were variants, so the hash of every old game and
every golden replay is unchanged; a game of another variant is written as version 2, which adds the variant and its
pieces. A replay's input is a turn or a shed. `libs/raster` is the picture of the board for a front end that has no Qt Quick: `paint_board()` draws the frame, the
checkerboard, the portals, the food, the bonus item, the bomb food, the snake (with its eyes) and the bomb in its body into a
rectangle of 16-bit RGB565 pixels that the caller owns, in flat fills on whole pixels, with the design's measures in 32nds of a
cell (the Qt scene uses the same numbers). It allocates nothing, never writes outside the surface, and is tested on the desktop with probes of
single pixels. The ESP32-P4 firmware (`apps/snake-esp`) paints into a canvas of LVGL with it; its colours are tested against
the Qt application's tokens. The title screen's attract mode plays an ordinary game with a seed of its own, steered by `autoplay()`: a shortest path
to the food (a cell the tail is about to leave counts as free), refused when it would leave the snake less room than its
length, and otherwise the safe step with the most room. It keeps no state and draws no random numbers, so it never
touches the generator of a real game. Two autoplayed games are among the golden tests.
A `Tally` counts what happens in one game for whoever drives it: the foods of each kind, the combo, the portals and sheds, whether the snake wrapped, and how the game ended. It is not part of the game's state, so it is in no snapshot, hash or replay; the driver starts it with the game and feeds it each tick's outcome.
The game loop is a fixed timestep. The platform tells a `TickPacer` how much time has passed since the last frame, in
microseconds, and asks it for each tick that is due, passing the session's current tick interval. The pacer reads no
clock. It keeps at most 250 ms, so a stall (a dragged window, a slow frame) does not make the game race through the
ticks it missed, and the simulation is unaffected by frame timing: a game is the same whatever the frames were.
`libs/profile` is portable in the same way. It holds what a player keeps between runs: names, leaderboards, settings,
unlocks, achievements and the versioned bytes they are saved as. It never reads or writes a file. The platform
service keeps the bytes, so the desktop, the phones and the ESP32-P4 share the rules for names and ranking and each
stores them its own way. It is separate from `libs/core` because `libs/core` has a logger that uses iostream and a mutex.

The save file holds the settings, unlocks, achievements, recent names and leaderboards, at most 1,076 bytes. The
achievements are the earned bits, the blueberries eaten in all (which stops at its largest value) and the modes a game
has been finished in. The file starts with the marker `SNKS` and a version number, which stay in those places in every
version, then the size of the rest, the data, and an FNV-1a checksum. `decode_save()` reads every version up to the
current one and fills fields that a newer version added with their defaults (a file from before the achievements reads
with none earned except the two that its unlock bits give), so an update never loses a player's scores. It
returns an error value, never a partly filled save, for a file that is cut short, has bytes left over, fails its
checksum or holds a value that is not allowed. A file written by a newer program is reported as `NEWER_VERSION`, and
the program then leaves it alone instead of replacing it with an older save. The recorded games are separate files in
the replay format, because they are up to 64 KB each and change at other times. The platform service stores the bytes:
it writes a new file next to the old one and renames it into place, so a crash or a flat battery leaves the old save
whole.
`libs/audio` is portable in the same way, and makes the sound of the game from numbers. `note_frequency_q8()` gives the
frequency of a MIDI note, times 256, in whole-number arithmetic. `Synth` has four effect voices and up to three music
channels, each a square (with a duty), triangle or noise oscillator on a 32-bit phase; an effect is a list of `Segment`s,
each a slide from one note to another that fades out, and a tune is channels of `TuneNote`s that loop. `render()` writes
16-bit mono samples, mixing the effects at half and the music at a quarter of their level, and giving the same samples
whether it is called once or in pieces. Because it uses no floating point, a given sequence of calls gives the same
samples on every platform, and golden hashes in the tests are the proof. It does not know how the samples reach a
speaker: the platform asks for them when its audio output needs them. The tunes and effects are placeholders to be
judged by ear.
`libs/input` is portable in the same way, and may use floating point because none of it is part of the simulation. It
turns what the player does into directions for the input buffer in `libs/sim`; reading the sensor, the touch screen
and the keyboard stays with the platform, which hands the library plain numbers and its own key codes translated to the
library's `Key` and `GamepadButton` values. `DirectionSelector` is the rule that tilt and the left stick share: two
signed axis values become at most one direction. A direction is set when an axis reaches the engage value and the
larger axis wins, it is kept until its axis falls below the release value, and the axis in control keeps priority until
the other is a margin larger, so a diagonal hold does not flicker. Keys and buttons map through fixed tables: arrow
keys, W A S D and the d-pad steer, and the others ask for an action (pause and resume, menu, confirm).

Tilt comes in through a `SampleSource`, an interface that returns accelerometer samples in g in the frame of the
screen (x to the right edge, y to the top edge, z out of the screen, a device lying face up reading z = 1). The phones
implement it over the system sensor API, the ESP32-P4 over the MPU-6050 driver, and tests and the ESP work before the
IMU is wired use a `TraceSource`, which plays back a recording. A platform whose sensor has other axes, signs or units
converts before it hands a sample over. `TiltProcessor` smooths the samples with a low-pass filter (50 ms time
constant), measures two angles from the filtered gravity (the roll about the long axis and the pitch above the
horizontal), subtracts the neutral pose set by `calibrate()`, and gives the angles to a `DirectionSelector` set to
12, 18 and 5 degrees. The player can hold the device at any angle from flat to nearly upright. The result is the
direction in force, not an event. The caller offers it to the input buffer every frame it is set, and the buffer drops
repeats. The reading also carries the two angles, which the on-screen tilt indicator draws. A sample whose size is not
close to 1 g (free fall, a knock, a failed read) is skipped. The library is built without RTTI, so no virtual function
of a class that its users also derive from or instantiate is defined in a source file.

`SwipeRecogniser` follows the first finger on the touch screen and gives a direction as soon as the finger has gone
24 device-independent pixels along its larger axis, without waiting for it to lift. A finger that carries on is measured
from where the last direction was given, so one stroke can turn the snake more than once. The platform passes touch
presses, moves and releases, and calls `cancel()` when the system takes the touch away. The on-screen d-pad is a set of
buttons that call the same turn function as every other input and needs no code in the library.

`EightWaySelector` reads the on-screen joystick (the knob's place as a fraction of its travel) in eight ways, and
`JoystickSteering` applies it to a game: it judges a diagonal against the heading the snake will have when the turn is made,
holds a diagonal back while a turn is waiting, and asks again after each tick, so that a thumb held on a diagonal steers a
staircase. The phones and the ESP32-P4 panel both use it, with the platform only reporting where the thumb is.

## The application

`GameViewModel` is what QML sees of the game. It owns a `sim::Session`, a `sim::TickPacer` and a `sim::Tally` and holds no rules. A
`FrameAnimation` in `Main.qml` runs in step with the display and calls `advance()` with the time each frame took; the
view-model runs the ticks that are due, at the speed the game has reached, so the game plays the same whatever the
frame rate. Key presses go to `handleKey()`, which maps the Qt key code to the library's key and either steers or
performs an action: Enter starts a game, resumes a paused one and starts a new one after game over, Space pauses and
resumes, and Escape pauses, which shows the pause dialog. A held key's repeats are used up without effect, and a window that
loses the focus pauses the game. Each new game takes its seed from the system's random number generator, or from a
function the tests give. The state, score and mode are properties, and `boardChanged` tells the board item to redraw.

`ProfileViewModel` is what QML sees of the player's record. It watches a `GameViewModel` and, when a game ends, notes
the score against the best of the game's mode and against the unlock rules of `libs/profile`, which gives the game-over
screen its figures (`newBest`, `pointsToBest`, `unlockedNow`, `achievedNow`). It owns the `profile::SaveData` in memory
and a `ModeListModel`, the four modes of the title screen with their names, what each one says under its name, and whether it
is locked or open: Easy and Classic always are, and Portals and Hot potato open at 2,000 and 3,000 points in Classic, and
can be chosen and played from then on. The best score of a mode is the top of its leaderboard.

A finished game also earns achievements. `record_game` gives `profile::Achievements::note_game` the mode, the score,
the game's `sim::Tally` (read from `GameViewModel::tally()`; a game recorded without one has an empty tally), the unlocks
after the game and the best of the mode before it. What the call newly earned is `achievedNow`, the names in the order of
`profile::Achievement`, which the game over screen shows as one line and `SoundDirector` answers with the new-best jingle
(once, whether the game was a new best, earned an achievement, or both). The profile saves after every game, so what was
earned lasts. `AchievementListModel` is the twelve achievements as rows (`number`, `name`, `description`, `earned` and
`progress`, which is text such as "37 / 100" for the two blueberry counts and empty for the others), refreshed when a game
is recorded and when a save file is loaded. The names and descriptions are translated; the numbers in them come from
`Scoring` and the targets in `profile/achievements.hpp`, never from the text. The title's second `GameViewModel`, which
plays the demo, is not watched by the profile and earns nothing.

`AchievementsScreen` lists the twelve rows of that model, opened from the title by the Achievements button between Leaderboard and
Settings. Upright the rows are one column of twelve; lying down they are two of six, the first six on the leading side. One row is
always chosen (a tap, or the arrow keys, which a gamepad also sends), and the strip under the panel gives its description and
whether it is earned. A row shows a tick when earned and a padlock when not, and its accessible name is the name, the
description, whether it is earned and the progress, in one string.

The new modes reach the screens through the events of `GameViewModel`: `AtePotato`, `Teleported`, `Shed` and `Exploded`
join `Ate`, `AteBonus`, `Crashed` and `Won`, each with a sound (`Effect::POTATO`, `PORTAL`, `SHED`, `EXPLODE`), a show of
specks in `Effects`, and for the haptics a tap (the bomb, a shed) or a knock (an explosion). `canShed`, `hasBomb` and `fuse`
(1 when the bomb has just been swallowed, 0 when it is on the tail) are what the Shed control of `GameScreen` reads, and
`shed()` is what it calls; Enter sheds too, because a running game has nothing else for it to confirm (and so does the south
button of a gamepad). The board draws the portals as rings in the colours of their pair (the first pair has a dot in the hole),
a bomb food as an ink ball with a lit fuse that blinks in its last ten ticks, and the bomb in the body as a small ball on its
piece, which flashes pink in the last three pieces before the tail. A head that is about to go through a portal does not glide.

A game that makes the top 10 (`Leaderboard::rank_for()`) does not go on the board at once: it waits as the pending score
(`qualifies`, `pendingScore`, `pendingRank`) while the player types a name. `typeCharacter()`, `eraseCharacter()` and
`chooseRecent()` build a `profile::PlayerName`, `standing` gives the lines around the place the score will take, and
`saveScore()` puts the entry on the board under the name without its outer spaces, with the time the game ended (a
clock the tests can replace), and remembers the name. A game that is not saved is lost when the next one ends or the
program closes, and does not count as the best to beat.

The settings are properties of `ProfileViewModel` (`controls`, `invertAxes`, `sound`, `music`, `volume`, `reducedMotion`); a change
is written to the save file and announced once through `settingsChanged`. On a first run the reduced-motion setting
starts on when the system asks for less motion (`system_prefers_reduced_motion()` in `src/platform/`, which reads Qt's
accessibility hints); a choice made later is kept. `resetLeaderboard(mode)` empties one board and leaves the unlocks
(an unlock is for good) and the recent names. `calibrateTilt()` only emits `calibrationRequested`: the tilt source of
the device answers it.

`AudioOutput` (`src/platform/`) takes the samples of `libs/audio` to the speakers through miniaudio, a single-file C
library from vcpkg that opens the default device of each system (WASAPI, Core Audio, PulseAudio, ALSA and, on the
phones, AAudio and the iOS audio session) by loading the system's libraries at run time. Its code is compiled once in
the `snake_miniaudio` library, without the project's warnings and coverage; the project's own wrapper has them. The
device asks for samples from a thread of its own, so `AudioOutput` keeps the synthesiser behind a lock that `play()`,
`render()` and the status calls take, and never holds it while the device is started or stopped (stopping waits for
the audio thread, which takes the lock to render). `Device::NONE` opens miniaudio's null device, which plays nothing but
asks at the speed of a real one: the tests use it to drive the callback path under the sanitizers. A machine that has
no audio device leaves `start()` returning false and the game silent. `SoundSink` is the small interface the game talks
to, so the game does not depend on the platform and tests can record what it plays.

`SoundDirector` decides what is heard when and tells a `SoundSink`; it holds no sound and does nothing without a sink.
`GameViewModel` sends `tickEvent` (ate, ate the bonus item, crashed, won) as a tick happens, before the state changes.
The director plays an effect for each, a jingle when a game starts from the title or the end of another (not when it
resumes from a pause), a jingle when `ProfileViewModel` reports a new best, and a button sound when `UiEvents` says a
button was pressed. It plays the title tune on the title and the game tune while a game runs, and stops the music while
the game is paused or over. It follows the sound and music settings as they change: with sound off no effect plays, with
music off no tune does, and turning music back on brings back the tune for the moment. The volume (0 to 10, saved from
version 2 of the save file; a version 1 file reads as 10) goes to the sink as a gain, the step over the top step squared,
and `AudioOutput` applies it to what the synthesiser renders; the sound and music switches are on top of it. `UiEvents` is the one QML
singleton that every `ToyButton`, `ToggleSwitch` and mode card tells when it is pressed. `restart()` is one change of
state, from wherever the game was to running, so the title tune never starts between games. The program gives the
director its sink through `set_default_sound_sink()` before the user interface is created.

`SaveFile` (`src/platform/`) is the platform service that keeps `SaveData` in one file. The profile library turns the
data into bytes; `SaveFile` reads them, and writes them through `QSaveFile`, so a crash leaves the old file or the new
one and never half of either. `ProfileViewModel::saveFile` names the file (`save.snk` in the user's data folder; the
`--save-file` option of the program changes it; empty keeps everything in memory, which is what the tests use). Setting
it loads the file. A missing file is a first run. A file that fails its checks is renamed `save.snk.damaged` and the
profile starts afresh. A file from a newer version, or one that cannot be read, is left alone and the profile stops
writing, so an older program never destroys what a newer one saved. The profile is written after each game that ends
(the unlocks may have changed) and after each score is saved; a write that fails is logged and tried again next time.

On a computer, lying down, the column beside the board that holds the d-pad of a phone holds `KeyHints` instead: a card with a chip
for each key (W A S D, Space, Esc and, in Hot potato, Enter) and what it does, with the buttons of a gamepad in coral beside
them when `GameScreen.gamepad` is set (the program sets it from `GamepadController.connected`). The names of the keys that have
a name in the language are translated as the keyboards of the language print them.

The leaderboard is a `LeaderboardModel` (place, name, score as six digits, and whether the line is the one saved last) of
the mode in `boardMode`; saving a score sets the mode and marks its line, and loading a save file clears the mark.

`SettingsScreen` shows the sound and music switches (`ToggleSwitch`), the volume (`VolumeControl`: minus and plus buttons
and a row of pips, which the left and right arrow keys also turn), the reduced-motion switch, the inverted-axes switch on a device
with a touch screen (`has_touch_screen()`, passed to `Main.qml` as `touchDevice`), and one reset button for each
leaderboard. A reset asks first through `ConfirmDialog`, whose keyboard starts on the answer that keeps the scores. The
pause dialog has the same sound and music switches and, on a touch device, the choice of controls (Tilt, Swipe, D-pad,
Joystick) and Recalibrate tilt, which is shown only while Tilt is chosen. With reduced motion the food in `GameScreen` stays where
it is, and the shake and the flashing are off. The design has no Settings page: this one follows its components.

Settings leads to About, which shows the version, the licence of the program (GPL-3.0-or-later), where the source is and
the exact tag or commit this build came from, as standard section 7.5 asks. A button each opens `NoticeScreen` on the text
of the program's licence, of the third-party notices (the file `icl_install_qt_app()` generates when CMake configures, one
entry per runtime dependency with its licence text) or of the font licence. The three texts are compiled into the
executable as resources and `AboutInfo` hands them to QML, so they are always those of the build. The revision is
`git describe --tags --always --dirty` read when CMake configures (`source_info.hpp`), else the commit of the CI run, else
"unknown"; a local build needs a configure to follow a new commit.

`effects::Effects` (`src/board/`) is the short-lived show of the game: eating throws eight specks (fourteen, in gold, for
the bonus item) from the middle of the cell and raises the points as "+10" in a 3 by 5 pixel font, and a crash shakes the
board by up to three art pixels for a third of a second. It holds no game rules and has its own random numbers, so it never
touches the generator of a game. At most 64 specks live at once, which the small displays can take. `EffectsModel` is its
QML face: it starts the effects from `GameViewModel::tickEvent`, works out the points of a food from how the score grew,
clears them when a new game starts (a pause and its resume leave them where they were), and takes the reduced-motion
setting by a binding. `Main.qml` runs a frame animation while the model is `active`. `BoardItem` draws the specks and
points as a third layer over the game and moves the whole scene by the shake, in whole pixels. Reduced motion turns the
shake off; the specks and points stay, because they are not shake or flashing.

The snake dies in `Effects` too. A crash gives it the cells of the snake: it flashes white for 0.6 seconds (lit for the first
half of each 0.4 second cycle, two and a half a second, under the three that are safe), then its pieces pop off one by one
from the tail, every 0.05 seconds or faster for a long snake so that the pops take at most a second, each with a puff of
three specks in its stripe's colour. The head is left. `death_look()` says how far it has gone and `board_scene` leaves the
popped pieces out and paints the rest white in a flash. A game that ended in a crash draws its head with crosses for eyes
(a won game does not), so the game over screen shows the head that is left, which `GameOverScreen` gets by sharing the
effects. `EffectsModel::dying` keeps the game screen up until the death is over and then the game over screen shows; a key
or a tap on the dying board calls `skipDeath()`. With reduced motion there is no flash and no shake, and the pieces still
pop, from the first moment.

The head reacts to food: from one to three cells ahead of the way it faces, and no more than one to a side, it opens its
mouth (a dark square at the front, in place of the tongue). The title shows the attract mode, as the design does: a second
`GameViewModel` with `autoplay` on plays Easy by `sim::autoplay()`, steering before each tick, starting again by itself
when a game ends, and taking its seeds from a sequence of its own (`DEMO_SEED`), so a real game's seeds are never used up
and the demo is the same every time. A frame animation runs it only while the title shows. The preview is the board in a
frame, clipped to a window about ten rows high that scrolls to keep the head's row (`headRow`) in view.

**What a phone has.** `src/device/` is what a phone has and a computer mostly does not, declared once in `device.hpp` and
defined once for each operating system (`src/device/<os>/`, picked by `icl_platform_sources()`, so no `#if` is in the
code). `make_accelerometer()` gives a `SampleSource` for the tilt processor, or nothing: Android and iOS use Qt Sensors'
accelerometer (`qt_accelerometer.cpp`, built only for them, with the `Sensors` module), which collects the readings on the
main thread and hands them out oldest first; `accel_sample_from()` turns Qt's metres per second squared into g and its
timestamp into the 32 bits `AccelSample` uses. A computer returns nothing. `make_haptics()` gives a `Haptics` (a light `tap()`
and a harder `thud()`): on Android a one-shot `VibrationEffect` through JNI, which needs the `VIBRATE` permission (a
normal one, granted at install and never asked of the person, and the only permission the package has), and on iOS a
`UIImpactFeedbackGenerator` (`device.mm`, Objective-C++ with automatic reference counting). Anywhere else it does nothing.
`HapticsDirector` listens to `GameViewModel::tickEvent`: a tap for eating, a thud for a crash. Neither has run on a device.

**Game Center.** `device::GameCenter` (`device/game_center.hpp`) is the interface to Apple's Game Center: `available()` (the player is
signed in), `submit_score()`, `show_leaderboard()`, `report_achievement()` and `show_achievements()`, each of which does nothing
when the player is not signed in, and none of which is tried again when it fails. `NoGameCenter` is every other device. The iOS one
(`device/ios/device.mm`) uses GameKit; it has not been compiled or run on a device. `GameCenterDirector` is the only user of it,
and has the `game` and the `profile` it watches. It sends the score of a finished game, and for achievements it reports what
`ProfileViewModel::earnedNow()` says a game newly earned at 100 and each of the two blueberry counts that is not earned at its whole
percentage (rounded down, and nothing at zero). Whenever Game Center becomes available (start-up with a signed-in player, or a later
sign-in), and whenever the profile is set or loads a save file while it is, it reports everything the device holds, so that what was
earned offline or before signing in gets there without a retry; reporting twice does no harm. The device is the record and Game
Center is a copy, so nothing here changes what the device holds. `GameCenterDirector::achievement_id()` and `leaderboard_id()` are
the identifiers entered in App Store Connect and never change; a test checks them against
`apps/snake/packaging/ios/game-center/components.json`, which lists what the owner enters there.

**Steering by gamepad.** A computer's gamepads are read through SDL3's gamepad subsystem and nothing else of SDL (the vcpkg port is
built with no video, so no display library is needed; it is a static library, which on Windows is why the preset uses the
`x64-windows-static-md` triplet). `device::GamepadSource` is the interface (`poll()` gives the events since the last call: a
button of libs/input's `GamepadButton` list down or up, the left stick, a pad connected or gone); `SdlGamepads` in
`src/device/sdl_gamepad.cpp` is the SDL one, and each desktop system's `make_gamepad_source()` returns it, while Android and iOS
return nothing (a pad on a tablet is not read yet). `GamepadController` (`viewmodel/`, in `Main.qml`) polls the source every 8 ms
and sends the window the keys the keyboard has for each button, so that the game and every menu answer a pad exactly as they
answer the keyboard: the d-pad and a push of the left stick (`STICK_SELECTOR`, once for each push) are the arrow keys, Start is
Space, Select and the east button are Escape, and the south button is Enter. It sends nothing while its window is not the active
one, because SDL is told to deliver events to a program that has no SDL window. The tests drive it with a scripted source, and a
test of the SDL reader attaches one of SDL's virtual gamepads, so no hardware is needed. Nothing here has been tried on a real pad.

**Steering by touch.** `InputController` (`viewmodel/`) is the one place where a phone's input becomes a turn. It reads three
things: the profile's choice (`controls`: tilt, swipe or d-pad, and `invertAxes`), whether the device has a touch screen
(`touchDevice`) and `device::accelerometer()`. `controls` is the choice made good: no touch screen is the keyboard, and
tilt on a device with no accelerometer is swiping. `update()` is called once a frame from the timer in `Main.qml`, before
the game advances: it takes in the accelerometer's readings through libs/input's `TiltProcessor` (which filters them, takes
the neutral from the calibration and applies a dead zone and hysteresis), and while a game runs with tilt chosen it offers
the direction in force to `GameViewModel::turn()` every frame, which the input buffer de-duplicates. The tilt is
calibrated at `GameViewModel::gameStarted` (a new game or a restart, not a resume), so the player holds the device however
is comfortable and that is neutral, and again when the pause dialog's Recalibrate tilt asks (`calibrationRequested`). A
swipe goes through `SwipeRecogniser` from a `MultiPointTouchArea` over the game screen (only while swiping is chosen and a
game runs; the first finger down is followed and the rest are ignored), and the d-pad's four buttons call `steer()`.
The on-screen joystick (`JoystickPad`) is a plate with a knob that follows a thumb, clamped to its travel, and calls
`joystickMoved(right, up)` with the knob's place as a fraction of that travel (`joystickReleased()` when the thumb lifts). An
`EightWaySelector` (`TOUCH_JOYSTICK`: engage 0.30, release 0.20) reads it in eight ways: straight is that way, and a diagonal
(33 degrees or more off an axis, 24 degrees wide) is a turn across the snake's own line, so north-east is up while the snake
heads east and east while it heads north. The controller reads the knob when it moves and every frame, against the heading the
snake will have after the turns that are waiting: a thumb held on a diagonal queues one turn per tick, a staircase, and a
flick to the diagonal and back within a tick queues two, which is one row aside. The four choices (tilt, swipe, d-pad, joystick) are in the pause dialog; `ControlScheme::JOYSTICK` is 3
in the save file, so a file with it is refused by a build from before it. On a phone the game screen keeps the score, the
best and the controls inside `SafeArea.margins` (the status bar, the camera cut-out, the home indicator), and the pause
button, which is also the way to leave a game (Pause has Quit to menu), is at the bottom on the leading side, clear of a score
that can be six digits wide. Tilt has a wait at the start of a game and on every resume or Recalibrate tilt (`InputController::calibrating`, 1.5 s of
frames): the controller holds the game by pausing it, the game screen shows `calibrationOverlay` (a bar that fills), the
filter settles on the pose meanwhile, and at the end the pose is taken as neutral, the phone gives a tap and the game
resumes. The pause dialog stays hidden during the wait, so it does not flash up, and `InputController::resume()` replaces
`GameViewModel::resume()` in the dialog. A game that is left or restarted ends the wait. Scores, the best score and the
leaderboard numbers are drawn by `PixelNumber` from squares on a 3 by 5 grid at a whole pixel size, because Pixelify Sans
draws a 2, a 3 and a 5 as an 8, an 8 and an S at those sizes. On a phone the window carries `Qt.ExpandedClientAreaHint`, so
it fills the screen under the system's bars, and every page keeps inside the safe area: `PhonePage` reads
`SafeArea.margins` of a probe item over the whole screen and fits the 390 by 844 page in what is left; the game screen
does the same for its own layout. The board's shadow is one frame deep and a lighter brown than the frame, where the design
has two frames of the same navy, because the dark band under the board read as a wall three times as thick as the others in a
mode where a wall ends the game. About shows the language the game chose and how the save file was found and last
written (`ProfileViewModel::saveStatus`), for reports about the wrong language or scores that did not last.
`TiltIndicator` draws the tilt read as a dot on a plate with the dead zone and the turning angle marked, so a player sees
why the snake does or does not turn; `DPad` is four `ArrowButton`s in a cross. Where there is a touch screen the game
screen also has a pause button, since there is no Escape. The accelerometer comes from `device::accelerometer()`, which
is the device's own unless a test has set a factory (`set_accelerometer_factory`): the tests give it a recording.

**Leaving and coming back.** A window that is not the active one pauses the game (`Main.qml`), which covers the home button,
a call and another program on a phone, and the music of a game follows it. `SoundDirector::active` is true while the program
is active or inactive (a call, the notification shade) and false when it is put away (suspended or hidden): then the music
stops and no effect sounds, and the tune for the moment comes back with the program.

**Orientation and storage.** A phone or a tablet may be held either way (the iOS property list and the Android manifest allow
it, and every screen has a layout for each), but the screen does not turn during a game, so tilting to steer cannot turn it.
`OrientationDirector` calls `device::lock_orientation(true)` when a game starts and `false` when the player is back at the
title: on Android it is `Activity.setRequestedOrientation` (locked, then full user), and on iOS the program answers
`application:supportedInterfaceOrientationsForWindow:` for Qt's delegate with the orientation the screen was in when the game
began, because Qt's view controller takes its orientations from the property list and offers no way to hold one. A computer's
window does nothing. If the screen turns anyway the game pauses (`Main.qml`), because the layout is new and the tilt was
calibrated for the old one; resuming calibrates again. The accelerometer asks Qt for `AutomaticOrientation`, which turns its axes
with the screen so that x is to the player's right in either orientation, but only where the sensor backend supports
`QSensor::AxesOrientation`, and iOS's (`IOSAccelerometer`) does not: it reads in the device's own axes whichever way the screen is
drawn. Such a source says `SampleSource::in_device_frame()`, and `input::ScreenFrameSource` turns its samples: a screen in
portrait has its top along the device's y, and a screen in landscape has it along the end of x that points up (gravity), taken
when the window changes shape, when Qt says the screen turned and at each calibration (`InputController::screenTurned()`).
An iPad drawn upside down is not told from upright. The rotation lock above has not run on a device and has been seen not to hold
on an iPhone, so the turn of the screen has to be handled whether or not the lock works. The save file is `save.snk` in `QStandardPaths::AppDataLocation`, which Qt makes the program's own
private folder on Android and `Library/Application Support` in the bundle's container on iOS: no storage permission, and
Android's backup is off, so the scores stay on the device.

The screens follow the state of the game, so there is almost no navigation to keep in step with it. The screens
that are not states of the game, name entry, the leaderboard, the achievements and the settings, are an `overlay` property of `Main.qml` (`""`,
`"nameEntry"`, `"leaderboard"`, `"achievements"`, `"settings"`, `"about"` or `"notice"`) shown over the title or the game over screen; a game that starts clears it. The game
over screen offers Save score in place of Play again while a score waits for a name, and Menu lets that score go. The
leaderboard's Back goes to the title (through `newGame()` when it was reached from the end of a game). `NameEntryScreen`
keeps the keyboard on the screen itself, so letters and Space type into the name and the buttons on it answer touch only;
steering the letter grid with tilt or a gamepad comes with the settings and the tilt work. `Main.qml` shows the title
screen while the game has not started, the game screen (the score, the best score and the board) while it runs or is
paused, the pause dialog over the game while it is paused, and the game over screen after it. Each screen takes the
keyboard when it shows and puts it on its main button. The screens are drawn on the 390 by 844 page of the design
(`PhonePage`), scaled to fit the window and centred, so the phone layout is used at any window size; the design has no
desktop title, pause or game over screen yet. A screen that sets `PhonePage.landscapeLayout` has a second layout for a
window that is wider than it is tall: the page lies down, 360 high and 600 to 900 wide by the shape of the window, and
the screen reads `PhonePage.landscape` to place its parts in two columns (every screen does: the leaderboard's ten
lines become two columns of five, and the name entry's letters eight to a row). The game screen reads its own size: lying down the board takes the height,
and the score, the best and the pause button are on the leading side and the steering controls on the other. The buttons (`ToyButton`) and the mode cards (`ModeCard`) are drawn from
rectangles in the style of the design, with a hard shadow, an outline and a focus ring. The up and down arrows move
between them along the Tab order, so a locked mode is skipped, and a mode takes the choice when it gets the focus. The
QML files sit at the root of the `SnakeApp` module, which is where `qmllint` looks for the types of the other files.

`board_scene` works out what the board looks like and `BoardItem` hands it to the scene graph. The scene builder is
plain C++ over the simulation's state: `layout_for()` picks the largest whole-pixel cell that fits the item, with the
frame (a quarter of a cell) and its hard shadow (twice that), centred in the item; `background_shapes()` gives the
shadow, the frame and the checkerboard; `game_shapes()` gives the striped snake, the head with its eyes and tongue,
the food with its highlight and leaf, and the bonus item. Everything is rectangles on whole pixels, in the measures
and colours of the design (rounded corners and the berries are built from rows of rectangles), so that every renderer
draws it the same and the edges stay crisp. The shapes are tested as data, without a window.

The snake glides between cells. The view-model gives `tickProgress()`, the time since the last tick as a fraction of
the interval, and the scene draws each piece of the snake that far into its next move: the head into the cell it will
take, facing the way it will turn, and every other piece into the cell of the piece in front of it. The stripes
alternate by place in the snake, so they travel with it. A move that ends the game, that crosses the edge of a
wrapping board or that is not coming (the game is paused or over) is not drawn ahead. When the next cell has food, the
tail stays and a new piece is uncovered behind it, so the body stretches. At the end of a tick the picture is the one
the next tick starts from, so nothing jumps. This draws the game a fraction of a tick ahead of the simulation, which
adds no delay to the controls. Pausing keeps the picture where it is and resuming carries on from there. The board
item redraws on `progressChanged`, which the view-model emits each frame that the game runs.

`BoardItem` turns the shapes into the window's rectangle nodes (`QQuickWindow::createRectangleNode()`) and not its own
geometry, because the software renderer, which the UI tests and CI use, draws only the standard node types and shows
nothing for a custom one. The background is drawn again only when the layout changes; the game's shapes are drawn
again when the board changes or the food moves. The `foodLift` property, from 0 to 1, raises the food and the bonus
item; `Main.qml` animates it up and down (0.9 seconds a cycle, ease in and out) so the food bobs. The tests draw the
item into an off-screen window and read the pixels back.

The look of the application comes from the Toybox Pixel design tokens in `docs/design/tokens.json`. `tokens.hpp` holds
the colours and the font family as constants, and a test compares each with the JSON file, so a change to the file
fails the build until the constants follow. The `Theme` singleton gives QML the colours (`Theme.ink`,
`Theme.surface`) and the family name. The fonts in `apps/snake/fonts` are compiled into the executable and loaded at
start-up: Pixelify Sans, which holds the Latin range only, and Noto Sans cuts for the other scripts
([Translations](i18n.md#fonts)). The fonts' licence files are installed with the program.

## Platform code

What differs between systems lives in `apps/snake/src/device/<os>/` (`android`, `ios`, `linux`, `macos`, `windows`), with
the same main file name in each directory. `icl_platform_sources(target DIR <dir>)` adds the one that matches the target
system. Source files
contain no `#if` on the platform or compiler; the preprocessor check fails the pull request if
one appears. Other directives are counted per file against `tools/preprocessor-baseline.json`,
which can go down but not up.

## Naming

Namespaces, functions and variables use `snake_case`. Types use `PascalCase`. Members use
`m_PascalCase`. Constants and enumerators use `UPPER_SNAKE_CASE`. Braces follow Allman style.
`.clang-format` and `.clang-tidy` enforce this.

## View-models

QML sees the game through `snake::ui::GameViewModel`, which holds a `sim::Session` and has no rules of its own (see
"The application"). Names that QML sees (properties, signals, invokable functions) are camelCase; the
override is in `apps/snake/src/viewmodel/.clang-tidy`. A bulk change emits one signal, not one per item.

## Vendored modules

`cmake/icl/` is a copy of `icl-common-infra/cmake/`. `cmake/icl/SOURCE` records the commit.
CI compares the copy with the commit its workflows pin and fails on a difference. Update with
`python3 tools/ci/sync_cmake.py --infra <checkout of icl-common-infra>`.
