// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

class QQmlApplicationEngine;

namespace snake::ui
{

/// Puts the application on the screen that an App Store picture shows (tools/store/capture.sh). The environment
/// variable SNAKE_STORE_SCENE names the screen. Only a build with the CMake option SNAKE_STORE_SCENES can do this; in
/// every other build, and so in every release, this does nothing (store_scene_none.cpp).
void show_store_scene(QQmlApplicationEngine& engine);

/// Whether the application was started for such a picture. Game Center is left alone then: nobody is signed in to it in
/// the Simulator, and its sign-in screen would be in the picture.
[[nodiscard]] bool store_scene_wanted();

} // namespace snake::ui
