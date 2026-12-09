cmake_minimum_required(VERSION 3.20)
project(maximumchase_recomp C)

# Maximum Chase (Xbox, 2003) - static recompilation on antbox.
#
# Built the way wreckless-recomp and doublesteal2-recomp build: the toolkit is
# a dependency beside this checkout (../antbox-pinned-<pin8>: AntAir267/antbox, at the commit in ANTBOX_PIN), not a copy. This repository holds
# only the per-title work.

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

add_compile_definitions(WIN32_LEAN_AND_MEAN NOMINMAX)

set(XBOXRECOMP_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../antbox-pinned-<pin8>"
    CACHE PATH "Path to the toolkit (antbox)")

# Off Windows the kernel links OpenSSL::Crypto but finds it in its own
# subdirectory, where the imported target is invisible to the executable;
# finding it here first puts it in scope for both.
if(NOT WIN32)
    find_package(OpenSSL REQUIRED)
endif()

# First bring-up: the enhancements layer and the settings overlay stay off
# (the toolkit's defaults) until the game boots; the plan is its options in the
# game's own menu or, failing that, antbox's overlay.
add_subdirectory(${XBOXRECOMP_DIR} ${CMAKE_BINARY_DIR}/xboxrecomp)

# This title's defaults for runtime keys (src/game/env/recomp_env_game.h).
# PUBLIC, so every part of the runtime reads the same table.
if(TARGET recomp_env AND EXISTS "${XBOXRECOMP_DIR}/src/platform/recomp_env.h")
    target_compile_definitions(recomp_env PUBLIC RECOMP_ENV_HAVE_GAME_KEYS)
    target_include_directories(recomp_env PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src/game/env)
endif()
add_subdirectory(src/game)
