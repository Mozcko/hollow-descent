# Hollow Descent: a third-person soulslike roguelike dungeon crawler on miniGameEngine.
cmake_minimum_required(VERSION 3.25)
project(hollow_descent VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Engine: an installed package, or FetchContent of a release tag
# (local checkout: -DFETCHCONTENT_SOURCE_DIR_MGE=/path/to/miniGameEngine)
find_package(mge 2.1 QUIET)
if(NOT mge_FOUND AND NOT TARGET mge::core)
    include(FetchContent)
    FetchContent_Declare(
        mge
        GIT_REPOSITORY https://github.com/Mozcko/miniGameEngine.git
        GIT_TAG v2.1.1
    )
    FetchContent_MakeAvailable(mge)
endif()

function(hd_warnings target)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wshadow)
        if(HD_WERROR)
            target_compile_options(${target} PRIVATE -Werror)
        endif()
    endif()
endfunction()

# Rules: headless and deterministic (dungeon generation, combat, AI, the run) – tested without a GPU
add_library(hd_logic STATIC
    src/game/core/Types.h
    src/game/world/Dungeon.h
    src/game/world/Dungeon.cpp
    src/game/world/Encounters.cpp
    src/game/core/Rules.h
    src/game/run/Game.h
    src/game/run/Game.cpp
    src/game/core/GameMath.h
    src/game/run/GameFloor.cpp
    src/game/run/GameRelics.cpp
    src/game/run/GameStatus.cpp
    src/game/run/GameFusions.cpp
    src/game/run/GameTriggers.cpp
    src/game/run/GameSkills.cpp
    src/game/run/GameRisk.cpp
    src/game/run/GameEvents.cpp
    src/game/run/Bot.cpp
    src/game/run/GameItems.cpp
    src/game/run/GameInteraction.cpp
    src/game/run/GameCombat.cpp
    src/game/run/GameEnemies.cpp
    src/game/player/Player.h
    src/game/player/Player.cpp
    src/game/enemies/Enemy.h
    src/game/enemies/Enemy.cpp
    src/game/enemies/Enemies.h
    src/game/enemies/Crawler.cpp
    src/game/enemies/Skitterer.cpp
    src/game/enemies/Carapace.cpp
    src/game/enemies/CrystalStalker.cpp
    src/game/enemies/Lancer.cpp
    src/game/enemies/Echo.cpp
    src/game/enemies/Spitter.cpp
    src/game/enemies/Husk.cpp
    src/game/enemies/Golem.cpp
    src/game/enemies/Shade.cpp
    src/game/enemies/Shellback.cpp
    src/game/enemies/EchoMatron.cpp
    src/game/enemies/GildedStalker.cpp
    src/game/enemies/AbyssalWeaver.cpp
    src/game/enemies/ForgeColossus.cpp
    src/game/enemies/Warden.cpp
    src/game/meta/Progress.h
    src/game/meta/Progress.cpp
)
target_include_directories(hd_logic PUBLIC src)
target_link_libraries(hd_logic PUBLIC mge::core mge::procgen mge::physics)
hd_warnings(hd_logic)

# The playable game: models, third-person camera, HUD and menus
mge_add_game(hollow_descent
    SOURCES
        src/app/core/Main.cpp
        src/app/core/App.h
        src/app/core/App.cpp
        src/app/core/AppInput.cpp
        src/app/world/AppWorld.cpp
        src/app/core/AppEvents.cpp
        src/app/core/AppReports.cpp
        src/app/animation/AppAnimation.cpp
        src/app/animation/AppSwings.cpp
        src/app/render/AppAtmosphere.cpp
        src/app/render/AppCulling.cpp
        src/app/render/AppRender.cpp
        src/app/render/AppTrails.cpp
        src/app/ui/AppHud.cpp
        src/app/ui/AppMenus.cpp
        src/app/ui/AppControls.cpp
        src/app/ui/AppSettingsMenu.cpp
        src/app/ui/AppWidgets.cpp
        src/app/ui/UiSkin.h
        src/app/ui/UiSkin.cpp
        src/app/ui/AppRunMenus.cpp
        src/app/world/Kit.h
        src/app/world/Kit.cpp
        src/app/animation/Actor.h
        src/app/animation/Actor.cpp
        src/app/animation/AnimLibrary.h
        src/app/animation/AnimLibrary.cpp
        src/app/audio/Music.h
        src/app/audio/Music.cpp
        src/app/audio/Voice.h
        src/app/audio/Voice.cpp
        src/app/audio/AppSoundscape.cpp
        src/app/core/Settings.h
        src/app/core/Settings.cpp
    LIBRARIES hd_logic
    MODULES platform gpu graphics audio gltf ui
    SMOKE_FRAMES 120
)
hd_warnings(hollow_descent)
# Our own post-processing pass (src/app/render/shaders): GLSL compiled into an embedded header
mge_add_shaders(hollow_descent SHADERS src/app/render/shaders/dungeon_sight.frag
    src/app/render/shaders/character_rim.frag)
target_compile_definitions(hollow_descent PRIVATE HD_VERSION="${PROJECT_VERSION}")

# To download and play: the executable beside its assets/, with no path of this computer in it
#   cmake --preset package && cmake --build --preset package && cmake --install build-package --component game --prefix <folder>
option(HD_PACKAGE "Build for a package: only the assets beside the executable, no console on Windows" OFF)
if(HD_PACKAGE)
    if(WIN32)
        set_target_properties(hollow_descent PROPERTIES WIN32_EXECUTABLE ON)
        if(MSVC)
            target_link_options(hollow_descent PRIVATE /ENTRY:mainCRTStartup)
        endif()
    endif()
    if(MINGW) # Nothing to install first: GCC's libraries go in the executable
        target_link_options(hollow_descent PRIVATE -static)
    endif()
else()
    target_compile_definitions(hollow_descent PRIVATE HD_SOURCE_ASSET_DIR="${CMAKE_CURRENT_SOURCE_DIR}/assets")
endif()
install(TARGETS hollow_descent RUNTIME DESTINATION . COMPONENT game)
install(DIRECTORY assets DESTINATION . COMPONENT game)
install(FILES LICENSE packaging/PLAY.txt DESTINATION . COMPONENT game)

# Unit tests (doctest, headless)
option(HD_BUILD_TESTS "Build the unit tests" ON)
if(HD_BUILD_TESTS)
    if(NOT TARGET doctest_header)
        include(FetchContent)
        FetchContent_Declare(
            hd_doctest
            URL https://github.com/doctest/doctest/archive/refs/tags/v2.4.11.tar.gz
            URL_HASH SHA256=632ed2c05a7f53fa961381497bf8069093f0d6628c5f26286161fbd32a560186
            SOURCE_SUBDIR cmake-is-empty
        )
        FetchContent_MakeAvailable(hd_doctest)
        add_library(hd_doctest INTERFACE)
        target_include_directories(hd_doctest SYSTEM INTERFACE ${hd_doctest_SOURCE_DIR})
    else()
        add_library(hd_doctest INTERFACE)
        target_link_libraries(hd_doctest INTERFACE doctest_header)
    endif()
    enable_testing()
    add_executable(hd_tests tests/test_main.cpp tests/test_dungeon.cpp tests/test_game.cpp tests/test_risk.cpp
                   tests/test_events.cpp tests/test_relics.cpp
                   tests/test_progress.cpp
                            tests/test_lore.cpp)
    target_link_libraries(hd_tests PRIVATE hd_logic hd_doctest)
    hd_warnings(hd_tests)

    # The Bot plays many runs and tells where they end: ./build-release/hd_bot 200
    find_package(Threads REQUIRED)
    add_executable(hd_bot tools/bot/Main.cpp)
    target_link_libraries(hd_bot PRIVATE hd_logic Threads::Threads)
    hd_warnings(hd_bot)
    add_test(NAME hd_tests COMMAND hd_tests)
endif()
