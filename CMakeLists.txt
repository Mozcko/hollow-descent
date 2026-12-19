# Hollow Descent: a third-person soulslike roguelike dungeon crawler on miniGameEngine.
cmake_minimum_required(VERSION 3.25)
project(hollow_descent VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Engine: an installed package, or FetchContent of a release tag
# (local checkout: -DFETCHCONTENT_SOURCE_DIR_MGE=/path/to/miniGameEngine)
find_package(mge 1.2 QUIET)
if(NOT mge_FOUND AND NOT TARGET mge::core)
    include(FetchContent)
    FetchContent_Declare(
        mge
        GIT_REPOSITORY https://github.com/Mozcko/miniGameEngine.git
        GIT_TAG v1.3.0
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
    src/game/Types.h
    src/game/Dungeon.h
    src/game/Dungeon.cpp
    src/game/Rules.h
    src/game/Game.h
    src/game/Game.cpp
    src/game/GameMath.h
    src/game/GameFloor.cpp
    src/game/GameRelics.cpp
    src/game/GameItems.cpp
    src/game/GameInteraction.cpp
    src/game/GameCombat.cpp
    src/game/GameEnemies.cpp
    src/game/Player.h
    src/game/Player.cpp
    src/game/Enemy.h
    src/game/Enemy.cpp
    src/game/enemies/Enemies.h
    src/game/enemies/Crawler.cpp
    src/game/enemies/Carapace.cpp
    src/game/enemies/CrystalStalker.cpp
    src/game/enemies/Echo.cpp
    src/game/enemies/Shellback.cpp
    src/game/enemies/EchoMatron.cpp
    src/game/enemies/GildedStalker.cpp
    src/game/enemies/Warden.cpp
    src/game/Progress.h
    src/game/Progress.cpp
)
target_include_directories(hd_logic PUBLIC src)
target_link_libraries(hd_logic PUBLIC mge::core mge::procgen mge::physics)
hd_warnings(hd_logic)

# The playable game: models, third-person camera, HUD and menus
mge_add_game(hollow_descent
    SOURCES
        src/app/Main.cpp
        src/app/App.h
        src/app/App.cpp
        src/app/AppInput.cpp
        src/app/AppWorld.cpp
        src/app/AppEvents.cpp
        src/app/AppAnimation.cpp
        src/app/AppRender.cpp
        src/app/AppHud.cpp
        src/app/AppMenus.cpp
        src/app/AppRunMenus.cpp
        src/app/Kit.h
        src/app/Kit.cpp
        src/app/Actor.h
        src/app/Actor.cpp
        src/app/AnimLibrary.h
        src/app/AnimLibrary.cpp
        src/app/Music.h
        src/app/Music.cpp
        src/app/Settings.h
        src/app/Settings.cpp
    LIBRARIES hd_logic
    MODULES platform gpu graphics audio gltf ui
    SMOKE_FRAMES 120
)
hd_warnings(hollow_descent)
target_compile_definitions(hollow_descent PRIVATE HD_SOURCE_ASSET_DIR="${CMAKE_CURRENT_SOURCE_DIR}/assets")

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
    add_executable(hd_tests tests/test_main.cpp tests/test_dungeon.cpp tests/test_game.cpp tests/test_progress.cpp
                            tests/test_lore.cpp)
    target_link_libraries(hd_tests PRIVATE hd_logic hd_doctest)
    hd_warnings(hd_tests)
    add_test(NAME hd_tests COMMAND hd_tests)
endif()
