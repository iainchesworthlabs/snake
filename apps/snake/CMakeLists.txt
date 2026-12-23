# SPDX-License-Identifier: GPL-3.0-or-later
# GuiPrivate: QRhi, for the GPU time of a frame (src/profiling/frame_profiler.cpp).
find_package(Qt6 6.8 REQUIRED COMPONENTS GuiPrivate Network Quick LinguistTools)
qt_standard_project_setup(REQUIRES 6.8)

# The bundled fonts. The files are compiled into the executable as resources. They are TrueType, not WOFF2, which only
# some of Qt's font engines can read (the Qt of Windows cannot, nor the platforms that use Qt's own FreeType), and the
# game would draw its text in whatever font the system has instead. Each family's licence travels with it: see the
# About screen and the install rules below.
# Pixelify Sans, the game's font, from the design package (docs/design/fonts/, whose WOFF2 files are for the website),
# unpacked by tools/fonts/unpack_woff2.py. Its licence is in the design package.
set(SNAKE_FONT_DIR "${PROJECT_SOURCE_DIR}/docs/design/fonts")
set(SNAKE_NOTO_DIR "${CMAKE_CURRENT_SOURCE_DIR}/fonts")
set(SNAKE_FONT_FILES
    pixelify-sans-latin-400-normal.ttf
    pixelify-sans-latin-500-normal.ttf
    pixelify-sans-latin-600-normal.ttf
    pixelify-sans-latin-700-normal.ttf)
# The fonts for the scripts Pixelify Sans does not have, cut down to the characters of the translations by
# tools/fonts/subset_fonts.py.
set(SNAKE_NOTO_FILES
    noto-sans-jp-400.ttf
    noto-sans-jp-700.ttf
    noto-sans-sc-400.ttf
    noto-sans-sc-700.ttf
    noto-sans-hebrew-400.ttf
    noto-sans-hebrew-700.ttf)
function(snake_add_font_resources target)
    list(TRANSFORM SNAKE_FONT_FILES PREPEND "${SNAKE_NOTO_DIR}/" OUTPUT_VARIABLE font_paths)
    qt_add_resources(${target} fonts PREFIX /snake/fonts BASE "${SNAKE_NOTO_DIR}" FILES ${font_paths})
    list(TRANSFORM SNAKE_NOTO_FILES PREPEND "${SNAKE_NOTO_DIR}/" OUTPUT_VARIABLE noto_paths)
    qt_add_resources(${target} noto_fonts PREFIX /snake/fonts BASE "${SNAKE_NOTO_DIR}" FILES ${noto_paths})
endfunction()

# What the About screen shows. The revision is the exact tag or commit this build was configured from: `git describe`,
# else the commit of the CI run, else "unknown". It is read when CMake configures, so a configure is needed to follow a
# new commit; every CI and release build configures afresh.
find_program(SNAKE_GIT git)
set(SNAKE_SOURCE_REVISION "")
if(SNAKE_GIT)
    execute_process(COMMAND "${SNAKE_GIT}" -C "${PROJECT_SOURCE_DIR}" describe --tags --always --dirty
        OUTPUT_VARIABLE SNAKE_SOURCE_REVISION OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
endif()
if(NOT SNAKE_SOURCE_REVISION AND DEFINED ENV{GITHUB_SHA})
    set(SNAKE_SOURCE_REVISION "$ENV{GITHUB_SHA}")
endif()
if(NOT SNAKE_SOURCE_REVISION)
    set(SNAKE_SOURCE_REVISION "unknown")
endif()
configure_file(src/about/source_info.hpp.in "${CMAKE_CURRENT_BINARY_DIR}/generated/snake/source_info.hpp" @ONLY)

if(ANDROID OR IOS)
    include("${CMAKE_CURRENT_SOURCE_DIR}/packaging/mobile.cmake")
endif()

# The licence texts the About screen shows are compiled into the executable: the licence of the program, the notices
# that icl_install_qt_app() generates when CMake configures (one entry per runtime dependency, with its licence text),
# and the licence of the bundled font.
set(SNAKE_NOTICES_FILE "${CMAKE_CURRENT_BINARY_DIR}/snake-THIRD-PARTY-NOTICES.txt")
set_source_files_properties("${PROJECT_SOURCE_DIR}/LICENSE" PROPERTIES QT_RESOURCE_ALIAS licence.txt)
set_source_files_properties("${SNAKE_NOTICES_FILE}" PROPERTIES QT_RESOURCE_ALIAS notices.txt)
set_source_files_properties("${SNAKE_FONT_DIR}/LICENSE-pixelify-sans.txt" PROPERTIES QT_RESOURCE_ALIAS font-licence.txt)
set_source_files_properties("${SNAKE_NOTO_DIR}/LICENSE-noto-sans.txt" PROPERTIES QT_RESOURCE_ALIAS font-licence-noto.txt)
function(snake_add_about_resources target)
    qt_add_resources(${target} about PREFIX /snake/about
        FILES "${PROJECT_SOURCE_DIR}/LICENSE" "${SNAKE_NOTICES_FILE}" "${SNAKE_FONT_DIR}/LICENSE-pixelify-sans.txt"
             "${SNAKE_NOTO_DIR}/LICENSE-noto-sans.txt")
endfunction()

# The QML module of the application: the screens and the C++ types they use. The executable and the UI tests each build
# one, so the tests run the same screens against the same types.
set(SNAKE_QML_FILES
    qml/AboutScreen.qml
    qml/AchievementsScreen.qml
    qml/ArrowButton.qml
    qml/ConfirmDialog.qml
    qml/DashedFrame.qml
    qml/DeveloperScreen.qml
    qml/DPad.qml
    qml/JoystickPad.qml
    qml/KeyHints.qml
    qml/GameOverScreen.qml
    qml/GameScreen.qml
    qml/LeaderboardScreen.qml
    qml/LetterKey.qml
    qml/Main.qml
    qml/ModeCard.qml
    qml/NameEntryScreen.qml
    qml/NoticeScreen.qml
    qml/PauseScreen.qml
    qml/PhonePage.qml
    qml/PixelNumber.qml
    qml/SettingsScreen.qml
    qml/ShadowText.qml
    qml/SwipeCue.qml
    qml/TitleScreen.qml
    qml/TiltIndicator.qml
    qml/ToggleSwitch.qml
    qml/VolumeControl.qml
    qml/ToyButton.qml)
# The QML files sit at the root of the module (SnakeApp/Main.qml), as the tools expect: qmllint finds the types of the
# other files in the directory only then.
foreach(qml_file IN LISTS SNAKE_QML_FILES)
    get_filename_component(qml_name "${qml_file}" NAME)
    set_source_files_properties("${qml_file}" PROPERTIES QT_RESOURCE_ALIAS "${qml_name}")
endforeach()
# miniaudio is a single-file C library from vcpkg. Its code is compiled once, here, with its own settings: the
# project's strict warnings and coverage are for the project's code. The audio thread and the runtime loading of the
# system's audio libraries need the thread library and, on Linux, libdl.
find_package(Threads REQUIRED)
find_path(SNAKE_MINIAUDIO_INCLUDE_DIR miniaudio.h REQUIRED)
add_library(snake_miniaudio STATIC src/platform/miniaudio_impl.cpp)
target_include_directories(snake_miniaudio SYSTEM PUBLIC "${SNAKE_MINIAUDIO_INCLUDE_DIR}")
set_source_files_properties(src/platform/miniaudio_impl.cpp PROPERTIES COMPILE_DEFINITIONS MINIAUDIO_IMPLEMENTATION)
target_link_libraries(snake_miniaudio PUBLIC Threads::Threads ${CMAKE_DL_LIBS})
if(IOS)
    # On iOS miniaudio's code is Objective-C++ (it uses AVAudioSession), and the system's audio frameworks are linked in
    # rather than opened at run time.
    set_source_files_properties(src/platform/miniaudio_impl.cpp PROPERTIES
        LANGUAGE OBJCXX COMPILE_DEFINITIONS "MINIAUDIO_IMPLEMENTATION;MA_NO_RUNTIME_LINKING")
    target_link_libraries(snake_miniaudio PUBLIC
        "$<LINK_LIBRARY:FRAMEWORK,CoreFoundation>" "$<LINK_LIBRARY:FRAMEWORK,CoreAudio>"
        "$<LINK_LIBRARY:FRAMEWORK,AudioToolbox>" "$<LINK_LIBRARY:FRAMEWORK,AVFoundation>")
endif()
add_library(snake::miniaudio ALIAS snake_miniaudio)

set(SNAKE_UI_SOURCES
    src/device/accelerometer.cpp
    src/device/accelerometer.hpp
    src/device/build_channel.hpp
    src/device/device.hpp
    src/device/game_center.cpp
    src/device/game_center.hpp
    src/device/gamepad.cpp
    src/device/gamepad.hpp
    src/device/haptics.cpp
    src/device/haptics.hpp
    src/platform/audio_output.cpp
    src/platform/audio_output.hpp
    src/platform/sound_sink.cpp
    src/platform/sound_sink.hpp
    src/about/about_info.cpp
    src/language/language_choice.cpp
    src/language/language_choice.hpp
    src/about/about_info.hpp
    src/board/board_item.cpp
    src/board/board_item.hpp
    src/board/board_scene.cpp
    src/board/board_scene.hpp
    src/board/effects.cpp
    src/board/effects.hpp
    src/input/qt_keys.cpp
    src/input/qt_keys.hpp
    src/platform/motion_preference.cpp
    src/platform/motion_preference.hpp
    src/platform/save_file.cpp
    src/platform/save_file.hpp
    src/platform/network_addresses.cpp
    src/platform/network_addresses.hpp
    src/platform/touch_screen.cpp
    src/platform/touch_screen.hpp
    src/theme/theme.cpp
    src/theme/theme.hpp
    src/theme/tokens.hpp
    src/viewmodel/achievement_list_model.cpp
    src/viewmodel/achievement_list_model.hpp
    src/viewmodel/developer_model.cpp
    src/viewmodel/developer_model.hpp
    src/viewmodel/effects_model.cpp
    src/viewmodel/effects_model.hpp
    src/viewmodel/game_view_model.cpp
    src/viewmodel/game_view_model.hpp
    src/viewmodel/gamepad_controller.cpp
    src/viewmodel/gamepad_controller.hpp
    src/viewmodel/game_center_director.cpp
    src/viewmodel/game_center_director.hpp
    src/viewmodel/haptics_director.cpp
    src/viewmodel/haptics_director.hpp
    src/viewmodel/input_controller.cpp
    src/viewmodel/input_controller.hpp
    src/viewmodel/leaderboard_model.cpp
    src/viewmodel/leaderboard_model.hpp
    src/viewmodel/mode_list_model.cpp
    src/viewmodel/mode_list_model.hpp
    src/viewmodel/orientation_director.cpp
    src/viewmodel/orientation_director.hpp
    src/viewmodel/profile_view_model.cpp
    src/viewmodel/profile_view_model.hpp
    src/viewmodel/sound_director.cpp
    src/viewmodel/sound_director.hpp
    src/viewmodel/ui_events.cpp
    src/viewmodel/ui_events.hpp)
# QML is compiled ahead of time by qmlcachegen; no QML file is parsed from source at run time.
# The URI must differ from the executable name: the module gets a directory of that name in the build tree,
# and on a case-insensitive file system (macOS, Windows) "Snake" and "snake" are the same path.
# A second module of the same URI needs an output directory of its own: pass OUTPUT_DIRECTORY.
function(snake_add_ui_module target)
    cmake_parse_arguments(PARSE_ARGV 1 arg "" "OUTPUT_DIRECTORY" "")
    set(output_directory)
    if(arg_OUTPUT_DIRECTORY)
        set(output_directory OUTPUT_DIRECTORY "${arg_OUTPUT_DIRECTORY}")
    endif()
    qt_add_qml_module(${target}
        URI SnakeApp
        VERSION 1.0
        QML_FILES ${SNAKE_QML_FILES}
        SOURCES ${SNAKE_UI_SOURCES}
        ${output_directory})
    # qmltyperegistrar includes each header by its file name, so the directories of the QML types are on the path too.
    target_include_directories(${target} PRIVATE src src/about src/board src/theme src/viewmodel
        "${CMAKE_CURRENT_BINARY_DIR}/generated")
    snake_add_font_resources(${target})
    snake_add_about_resources(${target})
    # What a phone has and a computer does not: the accelerometer and the motor, one directory for each operating system.
    icl_platform_sources(${target} DIR "${CMAKE_CURRENT_SOURCE_DIR}/src/device")
    if(ANDROID OR IOS)
        find_package(Qt6 6.8 REQUIRED COMPONENTS Sensors)
        target_sources(${target} PRIVATE src/device/qt_accelerometer.cpp src/device/qt_accelerometer.hpp)
        target_link_libraries(${target} PRIVATE Qt6::Sensors)
    endif()
    if(NOT (ANDROID OR IOS))
        # A computer's gamepads are read with SDL's gamepad subsystem and nothing else of it. vcpkg builds it with no video
        # or audio support, and with the triplets of this project it is a static library.
        find_package(SDL3 CONFIG REQUIRED)
        target_sources(${target} PRIVATE src/device/sdl_gamepad.cpp src/device/sdl_gamepad.hpp)
        target_link_libraries(${target} PRIVATE SDL3::SDL3)
    endif()
    if(ICL_PLATFORM STREQUAL "linux")
        # SDL's own file of C library calls (SDL_stdlib.c) calls these float functions, and glibc 2.43 gave some of them (the
        # release workflow found atan2f, asinf, sqrtf, acosf and log10f) a new symbol version, so a program linked on a
        # system with glibc 2.43 does not start on glibc 2.39. The linker sends the calls to
        # src/device/linux/float_math.cpp, which works in double. The ones SDL calls that are not here (roundf, lroundf,
        # fmodf, modff, scalbnf) are exact, and keep the C library's. The check-glibc-floor step of the release workflow is
        # what fails if a call of this kind is added.
        set(snake_wrapped_float_functions acosf asinf atanf atan2f cosf expf logf log10f powf sinf sqrtf tanf)
        foreach(function IN LISTS snake_wrapped_float_functions)
            target_link_options(${target} PRIVATE "LINKER:--wrap=${function}")
        endforeach()
        # The wrapped sqrtf is a square root in double, which the optimiser would turn back into a call of the sqrtf that
        # is wrapped, for a negative number, unless the C library's error number is left alone.
        set_source_files_properties(src/device/linux/float_math.cpp PROPERTIES COMPILE_OPTIONS -fno-math-errno)
    endif()
    if(IOS)
        # The haptics and Game Center are Objective-C++, with automatic reference counting. GameKit is Game Center's framework.
        set_source_files_properties(src/device/ios/device.mm PROPERTIES COMPILE_OPTIONS -fobjc-arc)
        target_link_libraries(${target} PRIVATE "$<LINK_LIBRARY:FRAMEWORK,GameKit>")
    endif()
    target_link_libraries(${target}
        PRIVATE snake::audio snake::core snake::input snake::miniaudio snake::profile snake::profiling snake::sim Qt6::Network Qt6::Quick icl::warnings icl::hardening icl::coverage)
    # qmlcachegen, rcc and moc write C++ files that the strict warning set rejects with some compilers.
    icl_relax_generated_warnings(${target})
endfunction()

# What a sanitizer must be told about the libraries a Qt program runs on. It is compiled into the program because
# catch_discover_tests gives a test only the first variable of an ENVIRONMENT list.
function(snake_add_sanitizer_defaults target)
    if(ICL_SANITIZERS MATCHES "address|thread")
        target_sources(${target} PRIVATE "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/tests/sanitizer_defaults.cpp")
        target_compile_definitions(${target} PRIVATE
            SNAKE_TSAN_SUPPRESSIONS="${PROJECT_SOURCE_DIR}/tools/sanitizers/tsan.supp")
    endif()
endfunction()

# A build that takes the App Store pictures can be started on one of the screens they show. No other build has that code.
if(SNAKE_STORE_SCENES)
    set(snake_store_scene_source src/scene/store_scene.cpp)
else()
    set(snake_store_scene_source src/scene/store_scene_none.cpp)
endif()
qt_add_executable(snake_app
    src/main.cpp
    src/profiling/frame_profiler.cpp
    src/profiling/frame_profiler.hpp
    src/scene/store_scene.hpp
    ${snake_store_scene_source})
# 0 or 1, read as a value (main.cpp), never by #if.
target_compile_definitions(snake_app PRIVATE SNAKE_DEBUG_BUILD=$<CONFIG:Debug>)
# The executable is named snake while the target is snake_app, so the QML module and the target stay distinct. (Not on
# Android, where the name of the library is the target's: androiddeployqt and the manifest go by it.)
if(NOT ANDROID)
    set_target_properties(snake_app PROPERTIES OUTPUT_NAME snake)
endif()
snake_add_ui_module(snake_app)
snake_add_sanitizer_defaults(snake_app)

# Translations: the source language and the others of docs/i18n.md. `cmake --build <dir> --target
# update_translations` refreshes the .ts files from the sources. docs/i18n.md records where each translation came from.
qt_add_translations(snake_app
    TS_FILES translations/snake_en.ts translations/snake_zh_CN.ts translations/snake_fr.ts
             translations/snake_es.ts translations/snake_de.ts translations/snake_ja.ts
             translations/snake_he.ts translations/snake_yi.ts
    LUPDATE_OPTIONS -locations none -no-obsolete)

target_link_libraries(snake_app PRIVATE snake::core Qt6::GuiPrivate)

# The notices take the packages from the manifest's dependencies, and Tracy is in a feature of it (`profiling`), so a build
# that has Tracy names the packages it ships itself. Keep the list the same as vcpkg.json, less catch2.
set(SNAKE_NOTICE_PACKAGES "")
if(ICL_ENABLE_TRACY)
    set(SNAKE_NOTICE_PACKAGES miniaudio sdl3 tracy)
endif()

if(ANDROID OR IOS)
    # A phone or a tablet: no installer. The package is androiddeployqt's or Xcode's, from the target's properties
    # (packaging/mobile.cmake). The notices that the About screen shows are still generated, from the manifest.
    include(IclNotices)
    icl_generate_notices(
        OUTPUT "${SNAKE_NOTICES_FILE}"
        NAME "${SNAKE_DISPLAY_NAME}"
        QT_VERSION "${Qt6_VERSION}"
        PACKAGES ${SNAKE_NOTICE_PACKAGES}
        EXCLUDE catch2 sdl3)
    snake_configure_mobile_app(snake_app)
else()
    # Installs the program, copies the Qt libraries, plugins and QML modules next to it so the installed tree runs on a
    # machine without Qt, and adds the licence, notices and source information. The bundle identifier is
    # com.iainchesworthlabs.snake on every system (the App ID registered with Apple, the Android application id, and here);
    # change it everywhere together, because macOS keys saved settings and permissions by it. catch2 is used by the tests only and is not shipped.
    icl_install_qt_app(snake_app
        BUNDLE_IDENTIFIER com.iainchesworthlabs.snake
        DISPLAY_NAME Snake
        NOTICE_PACKAGES ${SNAKE_NOTICE_PACKAGES}
        NOTICE_EXCLUDE catch2)
    # The font's licence asks for its copyright notice and text to travel with the font.
    if(APPLE)
        install(FILES "${SNAKE_FONT_DIR}/LICENSE-pixelify-sans.txt" "${SNAKE_NOTO_DIR}/LICENSE-noto-sans.txt"
            DESTINATION "snake.app/Contents/Resources/doc")
    else()
        install(FILES "${SNAKE_FONT_DIR}/LICENSE-pixelify-sans.txt" "${SNAKE_NOTO_DIR}/LICENSE-noto-sans.txt"
            DESTINATION "share/doc/snake")
    endif()
endif()

if(SNAKE_BUILD_TESTS)
    find_package(Qt6 6.8 REQUIRED COMPONENTS Test)
    set(snake_ui_test_environment
        QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software QSG_RENDER_LOOP=basic)

    # With MSVC's AddressSanitizer the screens draw about twenty times slower, and a test that goes through every
    # language takes minutes.
    set(snake_ui_test_timeout 120)
    if(MSVC AND ICL_SANITIZERS MATCHES "address")
        set(snake_ui_test_timeout 600)
    endif()

    # The screens, run for real: the application's QML module is built into a second executable with the tests, which
    # load Main.qml in an off-screen window and press the keys and buttons.
    qt_add_executable(snake_ui_tests tests/test_screens.cpp tests/test_screens_main.cpp)
    snake_add_ui_module(snake_ui_tests OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/ui_tests/SnakeApp")
    snake_add_sanitizer_defaults(snake_ui_tests)
    # The language tests load the compiled catalogues that the application is built with.
    target_compile_definitions(snake_ui_tests PRIVATE SNAKE_QM_DIR="${CMAKE_CURRENT_BINARY_DIR}")
    add_dependencies(snake_ui_tests release_translations)
    target_link_libraries(snake_ui_tests PRIVATE Qt6::Test Catch2::Catch2)
    catch_discover_tests(snake_ui_tests
        PROPERTIES
            LABELS ui
            TIMEOUT ${snake_ui_test_timeout}
            ENVIRONMENT "${snake_ui_test_environment}")

    # Starts the real application without a display, waits for the first frame and exits.
    # The save file is in the build tree, so the run neither reads nor writes the user's own.
    add_test(NAME app.smoke
        COMMAND snake_app --smoke-test --save-file "${CMAKE_CURRENT_BINARY_DIR}/smoke-save.snk")
    set_tests_properties(app.smoke PROPERTIES
        LABELS ui
        TIMEOUT 60
        ENVIRONMENT "${snake_ui_test_environment}")

    # The version and the help are answered without a window system: the platform plugin is one that does not exist.
    add_test(NAME app.version COMMAND snake_app --version)
    set_tests_properties(app.version PROPERTIES
        LABELS ui
        TIMEOUT 30
        ENVIRONMENT "QT_QPA_PLATFORM=there-is-no-such-plugin"
        PASS_REGULAR_EXPRESSION "^snake [0-9]+\\.[0-9]+\\.[0-9]+")
    add_test(NAME app.help COMMAND snake_app --help)
    set_tests_properties(app.help PROPERTIES
        LABELS ui
        TIMEOUT 30
        ENVIRONMENT "QT_QPA_PLATFORM=there-is-no-such-plugin"
        PASS_REGULAR_EXPRESSION "--language")

    # qmllint over the QML files; any warning fails (see qml/.qmllint.ini).
    add_test(NAME app.qmllint
        COMMAND "${CMAKE_COMMAND}" --build "${CMAKE_BINARY_DIR}" --target snake_app_qmllint)
    set_tests_properties(app.qmllint PROPERTIES LABELS ui TIMEOUT 120)

    add_subdirectory(tests)
endif()
