cmake_minimum_required(VERSION 3.28)

include(${CMAKE_CURRENT_LIST_DIR}/tools/rp6502.cmake)

project(Arcade C CXX ASM)

add_executable(Arcade)

# Shown for a program that has no cover. Made by tools/covers.py
rp6502_asset(Arcade none.cov images/none.cov)
# And for the settings. Made by tools/gen_settings.py
rp6502_asset(Arcade card.cov images/card.cov)
rp6502_asset(Arcade read.cov images/read.cov)
rp6502_asset(Arcade covers.cov images/covers.cov)
rp6502_asset(Arcade sound.cov images/sound.cov)
rp6502_asset(Arcade hearts.cov images/hearts.cov)
rp6502_asset(Arcade recent.cov images/recent.cov)
rp6502_asset(Arcade help src/help.txt)

rp6502_executable(Arcade DATA file RESET file)

target_sources(Arcade PRIVATE
    src/main.c
    src/catalog.c
    src/covers.c
    src/input.c
    src/nfc.c
    src/screen.c
    src/sound.c
)

target_compile_options(Arcade PRIVATE $<$<COMPILE_LANGUAGE:C>:-Oz> -Wall -Wextra)
target_link_options(Arcade PRIVATE -Oz)

# A game for the tests: it notes where it ran, and quits
add_executable(testgame)
rp6502_executable(testgame DATA file RESET file)
target_sources(testgame PRIVATE tests/testgame.c)

# The Arcade with a pretend NFC reader, as the emulator has none
add_executable(nfctest)
rp6502_asset(nfctest none.cov images/none.cov)
rp6502_asset(nfctest card.cov images/card.cov)
rp6502_asset(nfctest read.cov images/read.cov)
rp6502_asset(nfctest covers.cov images/covers.cov)
rp6502_asset(nfctest sound.cov images/sound.cov)
rp6502_asset(nfctest hearts.cov images/hearts.cov)
rp6502_asset(nfctest recent.cov images/recent.cov)
rp6502_executable(nfctest DATA file RESET file)
target_sources(nfctest PRIVATE src/main.c src/catalog.c src/covers.c src/input.c src/nfc.c src/screen.c src/sound.c tests/fakenfc.c)
target_compile_definitions(nfctest PRIVATE NFC_FAKE POOL=13000)
target_compile_options(nfctest PRIVATE $<$<COMPILE_LANGUAGE:C>:-Oz>)
target_link_options(nfctest PRIVATE -Oz)
