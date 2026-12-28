cmake_minimum_required(VERSION 3.20)

# Gunfight Championship: Unreal Championship (original Xbox),
# statically recompiled with xboxrecomp. The toolkit sits next to this folder
# (../xboxrecomp), and the game's code is lifted into src/recomp/gen/ by
# lift.sh from your own copy. That folder is never committed.

project(gunfightchampionship C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
add_compile_definitions(WIN32_LEAN_AND_MEAN NOMINMAX)

set(XBOXRECOMP_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../xboxrecomp" CACHE PATH
    "Path to the xboxrecomp toolkit (v0.16.0 with Aggro Royale's patch applied)")
add_subdirectory(${XBOXRECOMP_DIR} ${CMAKE_BINARY_DIR}/xboxrecomp)

# CONFIGURE_DEPENDS so a re-lift that adds or removes a file is picked up
# without re-running cmake by hand.
# UC1_GEN_DIR: the generated C to build (src/recomp/gen; a copy run through
# xboxrecomp/tools/recomp/reg_locals.py, say, to compare).
set(UC1_GEN_DIR "src/recomp/gen" CACHE STRING "Directory of the lifted C")
file(GLOB RECOMP_GEN_SOURCES CONFIGURE_DEPENDS "${UC1_GEN_DIR}/*.c")

add_executable(${PROJECT_NAME} WIN32
    src/main.c
    src/recomp_manual.c          # hand-written replacements for game functions
    src/game_check.c             # is this the supported default.xbe?
    src/game_import.c            # first-run setup from a disc image or folder
    src/xiso.c                   # Xbox disc image reader
    src/prof_sampler.c           # sampling profiler, off unless RECOMP_PROF=1
    src/uc1_controls.c           # Settings > Controls: mouse aim, controls card
    src/uc1_unlock.c             # unlock all: ladders and Survival open, from patched copies
    src/uc1_dump.c               # F8 / UC1_DUMP_AFTER: guest memory snapshot for tools/uc1dump
    ${RECOMP_GEN_SOURCES}
)
target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/src/recomp
    ${XBOXRECOMP_DIR}/include
    ${XBOXRECOMP_DIR}/src/video  # game_options.h, fb_game.h, fb_ui.h: the settings menu
    ${XBOXRECOMP_DIR}/src/input  # mkb_input.h: mouse aim
    # recomp_types.h, which the lifted code includes: a fresh lift
    # writes none, so a build from build.bat takes the toolkit's.
    ${XBOXRECOMP_DIR}/templates/runtime
)
target_link_libraries(${PROJECT_NAME} PRIVATE
    xboxrecomp
    d3d11 dxgi dxguid xinput winmm
    bcrypt                       # SHA-1 for the game check
    dbghelp                      # crash reports name the guest function that faulted
)
if(MSVC)
    # The generated files are huge: /bigobj for their section count.
    target_compile_options(${PROJECT_NAME} PRIVATE /bigobj /MP8)
    target_link_options(${PROJECT_NAME} PRIVATE /LARGEADDRESSAWARE /MAP)
endif()

# Window title prefix and settings file name (gunfightchampionship.ini).
target_compile_definitions(xbox_video PRIVATE RECOMP_APP_NAME="GunfightChampionship")

option(UC1_RELEASE "Build for a downloadable release" OFF)
if(UC1_RELEASE)
    target_compile_definitions(${PROJECT_NAME} PRIVATE UC1_RELEASE=1)
else()
    file(TO_NATIVE_PATH "${XBOXRECOMP_DIR}/game_files" UC1_FALLBACK_GAME_DIR_NATIVE)
    string(REPLACE "\\" "\\\\" UC1_FALLBACK_GAME_DIR_C "${UC1_FALLBACK_GAME_DIR_NATIVE}")
    target_compile_definitions(${PROJECT_NAME} PRIVATE
        UC1_FALLBACK_GAME_DIR="${UC1_FALLBACK_GAME_DIR_C}")
endif()

set(UC1_VERSION "dev" CACHE STRING "Version shown on the launcher")
target_compile_definitions(${PROJECT_NAME} PRIVATE UC1_VERSION="${UC1_VERSION}")


# The exe's icon, the settings sidebar's logo, the title screen's wordmark and
# the menu theme, from assets/ (src/gc.rc.in).
set(UC1_ICON "${CMAKE_CURRENT_SOURCE_DIR}/assets/gc.ico")
set(UC1_LOGO "${CMAKE_CURRENT_SOURCE_DIR}/assets/Gunfight2.png")
set(UC1_TITLE "${CMAKE_CURRENT_SOURCE_DIR}/assets/Gunfight.png")
set(UC1_TITLE_MARK "${CMAKE_CURRENT_SOURCE_DIR}/assets/asukaneo-mark.png")
set(UC1_THEME "${CMAKE_CURRENT_SOURCE_DIR}/assets/gc-theme.txt")
set(UC1_VERSION_RC "0,0,0,0")
if(UC1_VERSION MATCHES "([0-9]+)\\.([0-9]+)\\.([0-9]+)")
    set(UC1_VERSION_RC "${CMAKE_MATCH_1},${CMAKE_MATCH_2},${CMAKE_MATCH_3},0")
endif()
configure_file(src/gc.rc.in ${CMAKE_CURRENT_BINARY_DIR}/gc.rc @ONLY)
target_sources(${PROJECT_NAME} PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/gc.rc)
