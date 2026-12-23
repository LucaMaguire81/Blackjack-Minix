cmake_minimum_required(VERSION 3.16)

project(blackjack_minix
        VERSION 1.0.0
        DESCRIPTION "Blackjack for the MINIX/LCF environment (LCOM)"
        LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

# The full game is built on MINIX with its own Makefile. This CMake project only
# builds the hardware-independent model so it can be compiled and tested on a
# normal machine (see the README). game_mp.c is excluded because it needs the
# LCOM serial layer.
add_library(blackjack_model STATIC
        project/model/deck.c
        project/model/player.c
        project/model/dealer.c
        project/model/game.c)

target_include_directories(blackjack_model PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/project/model/include)

if(MSVC)
    target_compile_options(blackjack_model PRIVATE /W4)
else()
    target_compile_options(blackjack_model PRIVATE -Wall -Wextra -pedantic)
endif()

enable_testing()
add_subdirectory(tests)
