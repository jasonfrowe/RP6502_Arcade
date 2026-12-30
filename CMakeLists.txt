cmake_minimum_required(VERSION 3.28)

include(${CMAKE_CURRENT_LIST_DIR}/tools/rp6502.cmake)

project(Arcade C CXX ASM)

add_executable(Arcade)

# Shown for a program that has no cover. Made by tools/covers.py
rp6502_asset(Arcade none.cov images/none.cov)
rp6502_asset(Arcade help src/help.txt)

rp6502_executable(Arcade DATA file RESET file)

target_sources(Arcade PRIVATE
    src/main.c
    src/catalog.c
    src/covers.c
    src/input.c
    src/screen.c
    src/sound.c
)

target_compile_options(Arcade PRIVATE $<$<COMPILE_LANGUAGE:C>:-Os> -Wall -Wextra)
target_link_options(Arcade PRIVATE -Os)

# A game for the tests: it notes where it ran, and quits
add_executable(testgame)
rp6502_executable(testgame DATA file RESET file)
target_sources(testgame PRIVATE tests/testgame.c)
