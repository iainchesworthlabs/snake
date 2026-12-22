// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

class QQmlApplicationEngine;

namespace snake::ui
{

/// Puts the application on the screen that an App Store picture shows (tools/store/capture.sh). The environment
/// variable SNAKE_STORE_SCENE names the screen. Only a build with the CMake option SNAKE_STORE_SCENES can do this; in
/// every other build, and so in every release, this does nothing (store_scene_none.cpp).
void show_store_scene(QQmlApplicationEngine& engine);

} // namespace snake::ui
