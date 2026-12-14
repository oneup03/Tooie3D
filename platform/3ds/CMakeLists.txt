# Tooie3D: Banjo-Tooie recompiled for the Nintendo 3DS.
#
#   cmake -S platform/3ds -B build-3ds -G Ninja \
#         -DCMAKE_TOOLCHAIN_FILE=<rt64-3ds>/cmake/devkitARM-3ds.cmake
#
# The recompiled sources (RecompiledFuncs/, RecompiledPatches/, rsp/) are
# generated on the host first; see the Makefile beside this file.
cmake_minimum_required(VERSION 3.20)
project(Tooie3D LANGUAGES C CXX ASM)

set(TOOIE_ROOT "${CMAKE_CURRENT_LIST_DIR}/../..")
set(RT64_3DS_DIR "${TOOIE_ROOT}/lib/rt64-3ds" CACHE PATH "rt64-3ds checkout")
set(RT64_3DS_NMR_DIR "${TOOIE_ROOT}/lib/N64ModernRuntime")
# 12 MB of RDRAM rather than 16, as DK64's port: the N64's 8, the patches
# (from 0x80801000, below 0x80A00000) and a 2 MB recomp heap, which Tooie
# never used (an Old 3DS's opening cinematic: peak 0 of 6 MB). The 4 MB saved
# lets an Old 3DS hold the 32 MB ROM in the CIA's 80 MB mode (main_3ds.cpp,
# rom_room_mb) instead of reading it from the card.
set(RT64_3DS_MEM_SIZE_MB 12)
# 32-bit N64 registers (N64Recomp's recomp.h, RECOMP_GPR32): the ARM11's own
# width, so each register operation in the recompiled code is one instruction
# instead of two, and the code is smaller. The game's only code holding 64-bit
# values in registers is stubbed in banjotooie.us.toml (the boot segment's
# unused long long helpers) or redone in patches/gpr32_patches.c. Everything
# that sees recomp_context must agree, hence the whole build;
# rt64_3ds_check_gpr32 below fails the configure step should the generated
# code ever gain such an instruction. TOOIE_GPR32=OFF builds with 64-bit
# registers, for comparison.
option(TOOIE_GPR32 "32-bit N64 registers (RECOMP_GPR32)" ON)
if(TOOIE_GPR32)
    add_compile_definitions(RECOMP_GPR32=1)
endif()
add_subdirectory("${RT64_3DS_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/rt64-3ds")
if(TOOIE_GPR32)
    rt64_3ds_check_gpr32("${TOOIE_ROOT}/RecompiledFuncs" "${TOOIE_ROOT}/RecompiledPatches")
endif()

# The generated game code. tooie_host_protos.h makes the originals weak so the
# patched functions in RecompiledPatches replace them (GCC's RECOMP_FUNC is
# not weak, clang's is).
file(GLOB FUNC_SOURCES "${TOOIE_ROOT}/RecompiledFuncs/*.c")
add_library(RecompiledFuncs STATIC ${FUNC_SOURCES} "${TOOIE_ROOT}/RecompiledFuncs/lookup.cpp")
target_include_directories(RecompiledFuncs PRIVATE
    "${TOOIE_ROOT}/RecompiledFuncs" "${CMAKE_CURRENT_LIST_DIR}" "${TOOIE_ROOT}/include" "${RT64_3DS_DIR}/include"
    "${RT64_3DS_NMR_DIR}/N64Recomp/include" "${RT64_3DS_NMR_DIR}/ultramodern/include" "${RT64_3DS_NMR_DIR}/librecomp/include")
target_compile_options(RecompiledFuncs PRIVATE
    -O2 -fno-strict-aliasing -w -Wno-implicit-function-declaration -Wno-error=implicit-function-declaration
    -include "${CMAKE_CURRENT_LIST_DIR}/tooie_host_protos.h")

add_library(RecompiledPatches STATIC
    "${TOOIE_ROOT}/RecompiledPatches/patches.c"
    "${TOOIE_ROOT}/RecompiledPatches/patches_bin.c")
target_include_directories(RecompiledPatches PRIVATE
    "${TOOIE_ROOT}/RecompiledPatches" "${CMAKE_CURRENT_LIST_DIR}" "${TOOIE_ROOT}/include" "${RT64_3DS_DIR}/include"
    "${RT64_3DS_NMR_DIR}/N64Recomp/include" "${RT64_3DS_NMR_DIR}/ultramodern/include" "${RT64_3DS_NMR_DIR}/librecomp/include")
target_compile_options(RecompiledPatches PRIVATE
    -O2 -fno-strict-aliasing -w -Wno-implicit-function-declaration -Wno-error=implicit-function-declaration)
# The running function's name for the sampling profile of the game
# (settings.ini's dbg_profile=2), kept by trace.h in every call: off by
# default, as it makes the game's code bigger.
option(TOOIE_GAME_PROFILE "trace.h names the running game function, for dbg_profile=2" OFF)
if(TOOIE_GAME_PROFILE)
    target_compile_definitions(RecompiledFuncs PRIVATE TOOIE_GAME_PROFILE)
    target_compile_definitions(RecompiledPatches PRIVATE TOOIE_GAME_PROFILE)
endif()

add_executable(Tooie3D
    main_3ds.cpp
    recomp_api_3ds.cpp
    tooie_language.cpp
    tooie_stop_n_swop.cpp
    "${TOOIE_ROOT}/rsp/n_aspMain.cpp"
    "${TOOIE_ROOT}/src/main/register_overlays.cpp"
    "${TOOIE_ROOT}/src/main/register_patches.cpp"
)
target_include_directories(Tooie3D PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}" "${TOOIE_ROOT}/include" "${TOOIE_ROOT}" "${RT64_3DS_DIR}/include"
    "${TOOIE_ROOT}/RecompiledFuncs" "${TOOIE_ROOT}/RecompiledPatches"
    "${RT64_3DS_NMR_DIR}/N64Recomp/include" "${RT64_3DS_NMR_DIR}/thirdparty")
target_compile_options(Tooie3D PRIVATE -O2 -Wno-unused-parameter)
# The touch-screen HUD's background: Banjo-Kazooie's port's darkened
# jiggy-puzzle image (BanjoRecomp3D platform/3ds), hud_background.png as the
# raw little-endian RGB565 the renderer takes, built into main_3ds.cpp.
set(TOOIE_HUD_BACKGROUND "${CMAKE_CURRENT_LIST_DIR}/hud_background.rgb565")
target_compile_definitions(Tooie3D PRIVATE TOOIE_HUD_BACKGROUND="${TOOIE_HUD_BACKGROUND}")
set_source_files_properties(main_3ds.cpp PROPERTIES OBJECT_DEPENDS "${TOOIE_HUD_BACKGROUND}")
# The audio microcode runs scalar on the ARM11 and is the hottest file.
set_source_files_properties("${TOOIE_ROOT}/rsp/n_aspMain.cpp" PROPERTIES COMPILE_OPTIONS "-O3;-fno-strict-aliasing")
target_link_libraries(Tooie3D PRIVATE
    recomp_3ds rt64_3ds RecompiledPatches RecompiledFuncs ultramodern librecomp citro3d ctru z m)
target_link_options(Tooie3D PRIVATE "-Wl,-Map,${CMAKE_CURRENT_BINARY_DIR}/Tooie3D.map")
rt64_3ds_check_patch_ram(Tooie3D "${TOOIE_ROOT}/patches/patches.map")
# Bring-up: accept the display lists and draw nothing.
option(TOOIE_NULL_RENDERER "Build with rt64-3ds's null renderer" OFF)
if(TOOIE_NULL_RENDERER)
    target_compile_definitions(Tooie3D PRIVATE TOOIE_NULL_RENDERER)
endif()

# No publisher. The icon is Banjo-ReTooie's (icons/app.png, at 48 x 48). The
# banner: BanjoRecomp3D's golden Jiggy with a 2 pressed into each face, and
# its sound (the band's entrance on the main theme), made by the tools in a
# separate repository (3ds-banner-tools, examples/tooie); only their output
# is here. Re-run CMake after adding or removing a file in cia/.
set(TOOIE_TITLE "Banjo Tooie 3D")
set(TOOIE_DESCRIPTION "Banjo-Tooie recompiled for 3DS")
set(TOOIE_ICON "${CMAKE_CURRENT_LIST_DIR}/icon.png")
set(TOOIE_ICON_ARGS)
if(EXISTS "${TOOIE_ICON}")
    set(TOOIE_ICON_ARGS ICON "${TOOIE_ICON}")
endif()
set(TOOIE_BANNER_ARGS)
if(EXISTS "${CMAKE_CURRENT_LIST_DIR}/cia/banner.cgfx" AND EXISTS "${CMAKE_CURRENT_LIST_DIR}/cia/banner.wav")
    set(TOOIE_BANNER_ARGS BANNER_CGFX "${CMAKE_CURRENT_LIST_DIR}/cia/banner.cgfx"
                          BANNER_WAV "${CMAKE_CURRENT_LIST_DIR}/cia/banner.wav")
endif()
add_3dsx(Tooie3D TITLE "${TOOIE_TITLE}" DESCRIPTION "${TOOIE_DESCRIPTION}" ${TOOIE_ICON_ARGS})
include("${RT64_3DS_DIR}/cmake/Cia.cmake")
add_cia(Tooie3D RSF "${RT64_3DS_DIR}/cia/template.rsf" TITLE "${TOOIE_TITLE}" PRODUCT "TOOIE-3DS" UNIQUEID 0xF5B7E
        DESCRIPTION "${TOOIE_DESCRIPTION}" ${TOOIE_ICON_ARGS} ${TOOIE_BANNER_ARGS}
        OLD3DS_MODE 80MB)
