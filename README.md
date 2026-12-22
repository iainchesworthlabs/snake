# snake

[![CI](https://github.com/iainchesworthlabs/snake/actions/workflows/ci.yml/badge.svg?branch=develop)](https://github.com/iainchesworthlabs/snake/actions/workflows/ci.yml)
[![CodeQL](https://github.com/iainchesworthlabs/snake/actions/workflows/codeql.yml/badge.svg?branch=develop)](https://github.com/iainchesworthlabs/snake/actions/workflows/codeql.yml)
[![Licence: GPL-3.0-or-later](https://img.shields.io/badge/licence-GPL--3.0--or--later-blue)](LICENSE)

A Snake game with four modes, on Qt 6 and C++23, for Linux, macOS, Windows, iPhone and iPad. Steer with the keys, a
gamepad, tilt, a swipe or on-screen controls. Each mode has a leaderboard, there are twelve achievements, and both are
kept on the device; on an iPhone or iPad they can also go to Game Center. The game is in eight languages.

![The title screen: a small board with a snake, a Play button, and a card for each of the four modes](docs/assets/img/snake-desktop-title.png)

What the game does, how to play it and its privacy statement are on its pages: <https://iainchesworthlabs.com/snake/>.

| Platform | State |
|---|---|
| Linux, macOS, Windows | Pre-release packages on [GitHub Releases](https://github.com/iainchesworthlabs/snake/releases) |
| iPhone and iPad | Builds go out through TestFlight; version 1.0.0 is being prepared for the App Store as ICL Snake, a free app ([docs/app-store.md](docs/app-store.md)) |
| Android | The package builds; it has not been tried on a device, so there is no download |
| ESP32-P4 board | The firmware builds; it has not run on a board, so there is no download |

The project started as a clean port of a 2017 Visual Studio prototype (see [docs/migration.md](docs/migration.md)); its
history is in [iainchesworth/snake.old](https://github.com/iainchesworth/snake.old).

## Layout

| Path | Contents |
|---|---|
| `libs/sim` | The rules of the game: a portable library with no Qt. Unit tested with Catch2. |
| `libs/audio` | Sound effects and music made from square, triangle and noise voices, with no sample files: a portable library with no Qt. Unit tested with Catch2. |
| `libs/input` | Tilt, swipe, key and gamepad input turned into directions: a portable library with no Qt. Unit tested with Catch2. |
| `libs/profile` | Names, leaderboards, settings, unlocks, achievements and the save format: a portable library with no Qt. Unit tested with Catch2. |
| `libs/raster` | The board drawn into 16-bit pixels, for the ESP32-P4's panel: a portable library with no Qt. Unit tested with Catch2. |
| `libs/core` | Qt-free logic: logging, version and window settings. Unit tested with Catch2. |
| `apps/snake` | The Qt Quick application, its view-models, translations (eight languages), packaging and tests. |
| `apps/snake-esp` | The ESP32-P4 front end: an ESP-IDF project (see its README), built in CI and not yet run on a board. |
| `docs/` | The game's public pages, built with MkDocs, and the developer documentation, which is read here and not published. |
| `tools/` | Project scripts: the checks, the site theme, the fonts, the Game Center sync and the coverage floors. |

## Build

The project builds with CMake presets, vcpkg and Qt 6.12. The build finds them through environment variables:

| Variable | Meaning |
|---|---|
| `ICL_VCPKG_STORE` | Directory for vcpkg checkouts of the organisation's vcpkg fork (one per baseline commit) |
| `ICL_VCPKG_MIRROR` | Optional clone of the fork to make them from |
| `ICL_QT_ROOT` | The Qt kit, for example `~/Qt/6.12.0/gcc_64` |

```bash
cmake --preset linux-release        # macos-release, windows-msvc-release on the other systems
cmake --build --preset linux-release
ctest --preset linux-release
```

Each platform's steps (Android and iOS too), the compiler floor (GCC 16, Clang 23, MSVC 14.51, newest Apple Clang) and the other
presets (sanitizers, coverage) are in [docs/building.md](docs/building.md).

## Releases

A release is a `v*` tag on a `develop` commit. The Release workflow builds the Linux, macOS and Windows packages,
and the publish step adds `SHA512SUMS`, detached GPG signatures, an SPDX SBOM and build provenance. The same workflow
builds the signed iPhone and iPad app and uploads it to TestFlight. To verify a
download, see [docs/releasing.md](docs/releasing.md); the public key is `docs/signing-key.asc`.

Licence: GPL-3.0-or-later. Contributions need a DCO sign-off (`git commit -s`). See [AGENTS.md](AGENTS.md) for the
working rules.
