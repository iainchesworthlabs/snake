# Profiling with Tracy

`snake::profiling` (`libs/profiling`) is the project's way into [Tracy](https://github.com/wolfpld/tracy): the zone macros
that code uses, and the switch that starts the profiler. (`libs/profile` is something else: the player's names, scores and
settings.)

## What a build has

| Build | Tracy compiled in | Profiler started | Developer screen |
|---|---|---|---|
| Debug (`linux-debug`) | yes | with the game | listed on About |
| TestFlight (`ios-release`) | yes | with the game | listed on About |
| App Store (the same build) | yes | only by the switch | after five taps on the version in About |
| Release for a computer | yes | only by the switch | after five taps on the version in About |
| Android, sanitizers, coverage | no: the macros are empty | never | as above, and it says there is no profiler |

The hidden `tracy` preset sets `ICL_ENABLE_TRACY` and the vcpkg feature `profiling`. `libs/profiling/CMakeLists.txt` picks
`tracy/` or `none/` for `snake/profiling/zones.hpp`, and `control_tracy.cpp` or `control_none.cpp`, so no code tests a macro
to know which build it is in. Android has no Tracy because its package asks for no network permission. The smoke test never
starts the profiler.

The App Store and TestFlight get the same build. `device::build_channel()` tells them apart by the receipt that the system
gives the app: TestFlight's is a sandbox receipt. **A copy that Apple's reviewers install has a sandbox receipt too**, so it
behaves like TestFlight: the profiler starts, and iOS may ask to allow the local network. The notes for App Review say so
([App Store](app-store.md)).

## The Developer screen

In Settings, About:

- **Profiling** starts the profiler now and at every launch. Off takes effect at the next launch: Tracy cannot stop while
  the program runs. A choice that is the build's default is not kept, so a TestFlight copy that is replaced by the App
  Store's stops profiling.
- **Wait for Tracy** has the next launch start the profiler and wait up to 10 seconds for Tracy to connect, before the
  fonts and the screens load. Tracy records nothing before it connects, so this is how to record a whole launch. It is for
  one launch only.

The switches are kept in `developer.ini`, beside the save file. The file exists only once a switch has been changed.

## Connecting

Use a Tracy profiler of the version in `cmake/ports/tracy/vcpkg.json`: another version refuses the connection. On the same
network, type the device's address in the Connect field. The Developer screen shows it while the profiler
runs; where there are several, use the one of the network that the computer is on. It leaves out mobile data and VPNs.
Tracy's own list of clients needs Apple's multicast entitlement, which the game does not have, so it does not show an iPhone.
iOS asks once to allow the local network, and nothing connects until that is allowed.

Keep the game in front while you connect. iOS suspends a game in the background and closes the port it listens on, which Tracy's
client does not notice by itself. When the game comes back, `DeveloperModel` calls `profiling::listen_again()`, which opens the
port again.

The profiler listens on TCP port 8086 and announces itself on the local network. Anyone on that network can connect while it
runs, and sees zone names, timings, and what Tracy says about the device: the processor, the memory, the system version, and the
user and host names where the system gives them. A zone never holds a player's name or score. The [privacy page](privacy.md) says this
too: keep the two the same.

## The client

vcpkg's own port builds Tracy's client without on-demand profiling or a manual lifetime. The overlay port `cmake/ports/tracy`
(named in `vcpkg.json`) builds it with:

- `TRACY_MANUAL_LIFETIME` and `TRACY_DELAYED_INIT`: the profiler does not exist until `profiling::start()`, so a build that
  ships opens no socket until it is asked to.
- `TRACY_ON_DEMAND`: nothing is recorded until a profiler connects.
- No `TRACY_ONLY_LOCALHOST`, so that a computer reaches a phone.
- `TRACY_NO_CRASH_HANDLER`: a crash is the system's to report.
- `TRACY_NO_CODE_TRANSFER`: without it, a connected profiler can read any file that the program can open and that is older
  than the program. The profiler cannot show the machine code of a function.
- `listen-again.patch`: adds `tracy::ListenAgain()`, for the port that iOS took.

## Zones

```cpp
#include "snake/profiling/zones.hpp"

SNAKE_PROFILE_ZONE("save: write");             // to the end of the scope
SNAKE_PROFILE_FRAME();                         // one frame of the window
SNAKE_PROFILE_PLOT("gpu: frame ms", gpu_ms);   // a value over time
SNAKE_PROFILE_MESSAGE("app: put away");        // an event with no duration
```

A name is a string literal, `"<area>: <what>"`, in lower case. Every macro first asks whether the profiler was started, which
is one atomic load, so a zone may go in code that runs every frame. The portable libraries (`libs/sim` and the others) have
none: they include nothing of the kind.

| Where | Zones |
|---|---|
| `main.cpp` | `app: load fonts`, `app: use translation`, `app: open sound`, `app: load qml` |
| View-models | `model: advance` (the ticks of a frame), `model: event` (what a bite or a crash sets off), `model: publish` and in it `model: state changed` (what a start, a pause or an end sets off), `model: effects`, `effects: event`, `effects: state`, `profile: record game` |
| Input | `input: update` (tilt and joystick, each frame), `input: swipe`, `input: joystick`, `input: key`, `input: gamepad`, `input: finish calibration`, `screen: hold orientation` |
| Sound | `sound: play effect`, `sound: change music`, `sound: render` (the audio thread) |
| Haptics and Game Center | `haptics: prepare`, `haptics: play`, `game center: state`, `game center: report`, `game center: send score`, `game center: send achievement` |
| Board | `render: board` |
| Save file | `save: load`, `save: write` |

Messages mark what the player was doing: `screen: ` and the name of each screen that shows (`shownScreen` in `Main.qml`),
`app: put away` and `app: came back`. Give a zone to work that can take a noticeable part of a frame or that a slow frame would
leave unexplained, not to every function: a zone costs a little time in a recording, and a full timeline is hard to read.

`profile_frames()` (`apps/snake/src/profiling/`) marks each frame of the window and plots `render: sync ms`,
`render: render ms` and `gpu: frame ms`. The GPU's time needs the scene graph's timestamps, which are asked for only when the
profiler starts with the game. Tracy does not see inside QML: Qt Creator's QML Profiler shows that.
