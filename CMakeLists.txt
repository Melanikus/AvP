# The Linux build of the game (written 2026-12-15 by Melanikus for the AvP port). Windows keeps Visual Studio's build
# (projects/windows/AvP.sln) until this one matches it; this file never builds the Windows game.
#
# WHAT IT BUILDS TODAY. A 32-bit Linux build of the game's portable files, one object each, nothing linked yet: the first thing it is for is the
# list of what gcc still refuses (platform names, Windows types, code only MSVC accepts), so each of those can be answered one at a time.
# cmake/avp_sources.cmake says which compile units of AvP.vcxproj are built here and which wait for their step; tests/cmake_sources_test
# holds that list to the project, so a file added to the Windows build can't be forgotten here.
#
# HOW TO RUN IT (Ubuntu 24.04, gcc 13 with multilib, cmake, ninja):
#   cmake -S . -B ~/avp-build -G Ninja
#   ninja -C ~/avp-build -k 0 2> ~/avp-build/errors.txt     # -k 0: go on after an error, so the whole list of them is there
# OpenAL Soft (and the fmt it needs) is built here from the same pinned source the Windows build uses: cmake/openal_soft.cmake says where it looks for the archives.
# The other third-party headers (ENet, fmt ...) are the libraries' own source, built and scanned by us (the project's rule: nothing precompiled);
# until that build exists here, point at their headers with -DAVP_THIRD_PARTY_INCLUDE=<folder> to see what the compile says.

cmake_minimum_required(VERSION 3.20)

project(AvPx LANGUAGES C CXX)

if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
	message(FATAL_ERROR "This file builds the game on Linux only. Windows is built with projects/windows/AvP.sln.")
endif()

# THE WORD SIZE (added 2026-12-15). The main build is 32-bit, as the Windows game is. -DAVP_64BIT=ON builds the same game for 64-bit x86 in another build folder, the way
# to reach a graphics card from WSL (only a 64-bit program does). The 32-bit build is the default and with the option off nothing below changes. AVP_WORD_FLAG is the
# flag every target and the two libraries OpenAL Soft needs are built with.
option(AVP_64BIT "Build for 64-bit x86 in this build folder (the 32-bit build stays the main one)" OFF)

if(AVP_64BIT)
	set(AVP_WORD_FLAG -m64)
else()
	set(AVP_WORD_FLAG -m32)
endif()

# THE HARDENING THAT EVERY BINARY OF THE PACKAGE SHARES, set before the third-party libraries are built (they are given it too: cmake/openal_soft.cmake); the whole reason for it is written with the rest of
# the hardening, below. The checks (the stack protector and the fortified calls) and the relocation and stack settings of the linker fit a program and a shared library alike; -fPIE and -pie are the program's alone.
set(AVP_HARDENING_CHECKS -fstack-protector-all -U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=3)
set(AVP_HARDENING_RELRO -Wl,-z,relro,-z,now -Wl,-z,noexecstack)

include(cmake/openal_soft.cmake)   # OpenAL Soft (and the fmt it needs), built from the pinned source of vcpkg-overlay-ports; ALSA is the only sound system

# AVP_THIRD_PARTY_ONLY (added 2026-12-21): configure nothing but the third-party libraries above, so that the scan of the Linux build's own source (.github/workflows/snyk.yml, job "Linux compiled source of the libraries")
# can build avp_openal_soft and avp_fmt alone and read which files the compiler read. Off by default: nothing changes for the game's build.
option(AVP_THIRD_PARTY_ONLY "Configure only the pinned third-party libraries (avp_openal_soft, avp_fmt), for the library scan" OFF)
if(AVP_THIRD_PARTY_ONLY)
	return()
endif()

# The game's own lists of files. Taken in only here, after the libraries-only build above has returned (moved 2026-12-22): that build never reads this file, so a
# change to the game's lists doesn't rebuild and rescan the libraries (snyk.yml's list of library files leaves it out, and tests/release-test.ps1 holds the two to this order).
include(cmake/avp_sources.cmake)

# ---- The settings. Each one that changes what the code MEANS (not only how fast it runs) says which line of AvP.vcxproj it matches. ----

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS ON)

# 32-bit first: the Windows game is 32-bit x86, and its files and saves are the bytes of its structs, so the same layout is the first thing
# to keep. The 64-bit build comes later, if ever.
set(AVP_FLAGS_32 ${AVP_WORD_FLAG})   # the name is from when there was only the 32-bit build

# AvP.vcxproj:201: EnableEnhancedInstructionSet StreamingSIMDExtensions2, so the floating point is done in SSE registers, as gcc is told here
# (the x87 unit does its sums in a wider format, and the same sum can then end in another last bit).
set(AVP_FLAGS_SSE2 -msse2 -mfpmath=sse)

# AvP.vcxproj:207 and :98: /J, so a plain char is UNSIGNED. gcc's plain char on x86 is signed, and nothing says so where it matters (a byte over
# 127, a char compared with 128, a char used as an index).
set(AVP_FLAGS_CHAR -funsigned-char)

# The game's sums have to end in the same bits as Windows': no fused multiply-add (gcc fuses a*b+c by default where the CPU has it, and a
# fused result isn't what two separate operations give). AvP.vcxproj:202 is /fp:fast; the closest gcc has that keeps the order of the sums is
# this, with no -ffast-math. The checksum compare says whether that is close enough.
set(AVP_FLAGS_FLOAT -ffp-contract=off)

# AvP.vcxproj:178: the Release game is optimised (Optimization Full), so the game's own objects are optimised here too (added 2026-12-15). Without it
# gcc builds every object unoptimised, and the game runs several times slower than on Windows: Hudson's walking grid on Colony took 7.6 s to build on
# Linux against 1.1 s on Windows. -O2 is gcc's plain level of the same kind. It is speed only: the checksum compare against Windows says whether the
# sums still end in the same bits.
set(AVP_FLAGS_OPTIMISE -O2)

# What the optimiser may assume, kept to what MSVC assumes (added 2026-12-15). gcc's -O2 takes it that a value is never read through a pointer of
# another type (strict aliasing) and that a signed sum never goes past its type's end, and drops or reorders code on those grounds. MSVC's /O2
# assumes neither, and the 1999 code was written and tested under MSVC only, so nothing ever checked it against those two assumptions. These two
# keep gcc to MSVC's meaning, so the optimised game does what the Windows game does with the same code.
set(AVP_FLAGS_MSVC_MEANING -fno-strict-aliasing -fwrapv)

# THE HARDENING IS OURS, NOT THE RUNNER'S (Tao 1; added 2026-12-21 for the AvP port: the flags Open Inteng's CMakeLists.txt has set since 2026-12-20, with fortify at 3).
# - A position-independent program, so its code lands at a new place every run.
# - The stack protector on every function.
# - Fortified library calls, at level 3. The -U comes first, so the level is ours and not a default of the distribution's gcc.
#   Level 3, not the editor's 2: Ubuntu 24.04's gcc-13 already gives 3 by itself at -O2, and 2 would lower it. glibc treats 3 as 2, with a
#   warning, on a gcc older than 12 (features.h), so an old compiler still builds the game.
# - A stack that is not executable.
# - Full RELRO with immediate binding, so the table of library calls can't be written once the program runs.
# They are the family of FFmpeg's own hardened toolchain (--toolchain=hardened, which fortifies at 2).
# Written here, they hold on any compiler and runner. tools/check-elf-hardening.sh reads the BUILT 64-bit program for every one of them, in
# game-build.yml's Linux package job, and with --library the shipped OpenAL Soft (fmt is built into it): both libraries are built by the compiler this build was
# given, with the checks and the linker's settings (not -fPIE and -pie: a shared library is not a program), by cmake/openal_soft.cmake. The 32-bit build gets the same flags. They change no struct's layout. A program only acts differently
# when one of these checks catches a write past its end, and then it stops at once instead of going on with broken memory.
# (AVP_HARDENING_CHECKS and AVP_HARDENING_RELRO are set at the top of this file, before the libraries are built.)
set(AVP_HARDENING_COMPILE -fPIE ${AVP_HARDENING_CHECKS})
set(AVP_HARDENING_LINK -pie ${AVP_HARDENING_RELRO})

# NOT -mms-bitfields and NOT -malign-double: on the whole build they change glibc's own structs as our code sees them (struct stat is 104 bytes
# against the library's 96, with st_size read from the wrong bytes). The Microsoft layout is asked for by name, on the structs the game saves or
# sends (AVP_MS_LAYOUT, once the platform header has it), and the layout asserts say which ones.

# 64-bit file sizes, inode numbers and times on a 32-bit build. Without them glibc's 32-bit off_t and ino_t make stat and readdir fail with
# "Value too large for defined data type" on a disk with big inode numbers (a /mnt/c folder under WSL, a big ext4, xfs or btrfs disk), and a 32-bit
# time_t ends in January 2038. (_TIME_BITS=64 needs _FILE_OFFSET_BITS=64 with it.) Only defines: no other library is involved. MSVC's time_t is
# 64-bit already, so this also makes a time the same size on both.
set(AVP_DEFINES_FILES _FILE_OFFSET_BITS=64 _TIME_BITS=64)

set(AVP_THIRD_PARTY_INCLUDE "" CACHE PATH "Folder with the third-party headers (AL/, enet/, fmt/ ...), until the libraries are built here")

# ---- The portable files ----

# The paths in the lists are from the top of the repository
# The portable files, and the Linux body of each platform interface (avpx/platform/linux/), which the Windows project never names
set(AVP_PORTABLE_FILES ${AVP_SOURCES_PORTABLE} ${AVP_SOURCES_POSIX})
list(TRANSFORM AVP_PORTABLE_FILES PREPEND "${CMAKE_CURRENT_SOURCE_DIR}/")

# A list that names a file that isn't there is wrong, and saying so here is plainer than the compiler's own words for it
foreach(file IN LISTS AVP_PORTABLE_FILES)
	if(NOT EXISTS "${file}")
		message(FATAL_ERROR "cmake/avp_sources.cmake names ${file}, which isn't there")
	endif()
endforeach()

add_library(avp_portable OBJECT ${AVP_PORTABLE_FILES})

# The game's window and input come in two sets (cmake/avp_sources.cmake): none, for avp_headless, and X11 with GLX, for avp_gl. Each is an object library of
# its own, built with the same settings as the rest (avp_apply_game_settings, below), and each program links the one it wants.
foreach(window headless x11)
	string(TOUPPER ${window} WINDOW_NAME)
	set(window_files ${AVP_SOURCES_WINDOW_${WINDOW_NAME}})
	list(TRANSFORM window_files PREPEND "${CMAKE_CURRENT_SOURCE_DIR}/")
	foreach(file IN LISTS window_files)
		if(NOT EXISTS "${file}")
			message(FATAL_ERROR "cmake/avp_sources.cmake names ${file}, which isn't there")
		endif()
	endforeach()
	add_library(avp_window_${window} OBJECT ${window_files})
endforeach()

# The renderers are object libraries of their own too: the one that draws with OpenGL (AVP_SOURCES_RENDERER_GL), which only avp_gl links, and the buffers of
# the one that draws nothing (AVP_SOURCES_RENDERER_NULL), which only avp_headless links
foreach(renderer start gl null)
	string(TOUPPER ${renderer} RENDERER_NAME)
	set(renderer_files ${AVP_SOURCES_RENDERER_${RENDERER_NAME}})
	list(TRANSFORM renderer_files PREPEND "${CMAKE_CURRENT_SOURCE_DIR}/")
	foreach(file IN LISTS renderer_files)
		if(NOT EXISTS "${file}")
			message(FATAL_ERROR "cmake/avp_sources.cmake names ${file}, which isn't there")
		endif()
	endforeach()
	add_library(avp_renderer_${renderer} OBJECT ${renderer_files})
endforeach()

function(avp_apply_game_settings target)
	# The same folders as AvP.vcxproj:184, in the same order
	# avpx/platform/linux/include LAST, after the game's own folders: the Windows names the game still uses outside the platform files (windows.h and the small headers
	# beside it), until each moves behind a platform_*.h function. It has to come last because the game has a header of its own called io.h (avpx/engine/core),
	# and the stand-in io.h in avpx/platform/linux/include would hide it from every file that says #include "io.h" (the frame-time names and textprint are in it).
	target_include_directories(${target} PRIVATE
		avpx/engine/core
		avpx/engine/files
		avpx/engine/film
		avpx/engine/maths
		avpx/engine/memory
		avpx/engine/network
		avpx/engine/sound
		avpx/engine/text
		avpx/engine/world
		avpx/game/alien-paths
		avpx/game/creatures
		avpx/game/effects
		avpx/game/hud
		avpx/game/level-objects
		avpx/game/levels
		avpx/game/main
		avpx/game/menus
		avpx/game/player
		avpx/game/weapons
		avpx/game/weather-water
		avpx/platform/linux
		avpx/platform/shared
		avpx/renderer/opengl
		avpx/renderer/shared
		avpx/testing/hudson
		avpx/testing/support
		dependencies/libbinkdec/include
		dependencies/libsmackerdec/include
		avpx/platform/linux/include
	)

	# OpenAL's own headers, from the unpacked pinned source (cmake/openal_soft.cmake), before any other folder's AL/
	target_include_directories(${target} PRIVATE "${AVP_OPENAL_INCLUDE}")

	if(AVP_THIRD_PARTY_INCLUDE)
		target_include_directories(${target} PRIVATE "${AVP_THIRD_PARTY_INCLUDE}")
	endif()

	# AvP.vcxproj:185: NDEBUG and USE_OPENAL. USE_D3D9 and _WINDOWS are left out: this build has no Direct3D and isn't a Windows program.
	# USE_NULL_RENDERER: the renderer that draws nothing, for the headless game (renderer.h names its pictures and shaders from render_null_handles.h)
	target_compile_definitions(${target} PRIVATE NDEBUG USE_OPENAL USE_NULL_RENDERER ${AVP_DEFINES_FILES})

	target_compile_options(${target} PRIVATE ${AVP_FLAGS_32} ${AVP_FLAGS_SSE2} ${AVP_FLAGS_CHAR} ${AVP_FLAGS_FLOAT} ${AVP_FLAGS_OPTIMISE} ${AVP_FLAGS_MSVC_MEANING} ${AVP_HARDENING_COMPILE})

	# Warnings stay off for now: the errors are what is being read. Turning them on is the step after the errors are gone.
	target_compile_options(${target} PRIVATE -w)
endfunction()

foreach(library avp_portable avp_window_headless avp_window_x11 avp_renderer_start avp_renderer_gl avp_renderer_null)
	avp_apply_game_settings(${library})
endforeach()

# The OpenGL renderer reads OpenGL's names from the Khronos header, GL/glcorearb.h (dependencies/khronos-opengl, the same folder the Windows build uses),
# and finds each function through the window (PlatformGL_ProcAddress): the system's own GL/gl.h is not read by it
target_include_directories(avp_renderer_gl PRIVATE dependencies/khronos-opengl/include)

# ---- The program: everything above, linked. The first goal is a headless run (no window, no sound, no film), so what this still lacks is the list of names ----
# the link reports as undefined: each belongs to a platform step, the null renderer, or a headless stand-in in avpx/platform/linux/.
add_executable(avp_headless)
target_link_libraries(avp_headless PRIVATE avp_portable avp_window_headless avp_renderer_start avp_renderer_null binkdec smackerdec avp_openal pthread dl m)

target_link_options(avp_headless PRIVATE ${AVP_FLAGS_32} ${AVP_HARDENING_LINK})
set_target_properties(avp_headless PROPERTIES LINKER_LANGUAGE CXX)

# avp_gl: the same game with a real window, made with X11 and OpenGL's GLX and nothing else (libX11 and libGL, the system's own; the 32-bit ones, libx11-dev:i386 and
# libgl-dev:i386 on Ubuntu). It is the program that is shown on a screen. avp_headless is not changed by it: not one object of it differs.
add_executable(avp_gl)
target_link_libraries(avp_gl PRIVATE avp_portable avp_window_x11 avp_renderer_start avp_renderer_gl binkdec smackerdec avp_openal X11 GL pthread dl m)
target_link_options(avp_gl PRIVATE ${AVP_FLAGS_32} ${AVP_HARDENING_LINK})
set_target_properties(avp_gl PROPERTIES LINKER_LANGUAGE CXX)

# ---- The two film decoders, built from their own source as static libraries, linked into both programs ----
# libbinkdec and libsmackerdec are vendored source (Barry's decoders; dependencies/*/COPYING). The game's own BinkPlayback.cpp and SmackerPlayback.cpp call them, and
# play the films on Linux too (their sound goes to OpenAL, as on Windows). The two libraries each have classes of the same names (FileStream, BitReader, HuffmanVLC, LogError),
# which a program that links both gets one of: as the Windows game's is. tests/film_decode shows that the pictures and the sound's bytes come out the same either way.
# Their settings are the Windows projects' (dependencies/*/win32/VS2026/*.vcxproj, Release): optimised, SSE floating point, and NO /J, so plain char is signed
# in these libraries on Windows, and here too (no -funsigned-char: unlike the game's own files).
set(AVP_DECODER_FLAGS ${AVP_FLAGS_32} -msse2 -mfpmath=sse -ffp-contract=off -O2 ${AVP_HARDENING_COMPILE})

set(AVP_BINKDEC_SOURCES
	dependencies/libbinkdec/src/avfft.c
	dependencies/libbinkdec/src/BinkAudio.cpp
	dependencies/libbinkdec/src/BinkDecoder.cpp
	dependencies/libbinkdec/src/BinkVideo.cpp
	dependencies/libbinkdec/src/BitReader.cpp
	dependencies/libbinkdec/src/dct.c
	dependencies/libbinkdec/src/dct32.c
	dependencies/libbinkdec/src/fft.c
	dependencies/libbinkdec/src/FileStream.cpp
	dependencies/libbinkdec/src/HuffmanVLC.cpp
	dependencies/libbinkdec/src/LogError.cpp
	dependencies/libbinkdec/src/mdct.c
	dependencies/libbinkdec/src/rdft.c
	dependencies/libbinkdec/src/Util.cpp
)

set(AVP_SMACKERDEC_SOURCES
	dependencies/libsmackerdec/src/BitReader.cpp
	dependencies/libsmackerdec/src/FileStream.cpp
	dependencies/libsmackerdec/src/HuffmanVLC.cpp
	dependencies/libsmackerdec/src/LogError.cpp
	dependencies/libsmackerdec/src/SmackerDecoder.cpp
)

add_library(binkdec STATIC ${AVP_BINKDEC_SOURCES})
target_include_directories(binkdec PRIVATE dependencies/libbinkdec/include)
target_compile_definitions(binkdec PRIVATE NDEBUG ${AVP_DEFINES_FILES})
target_compile_options(binkdec PRIVATE ${AVP_DECODER_FLAGS})

add_library(smackerdec STATIC ${AVP_SMACKERDEC_SOURCES})
target_include_directories(smackerdec PRIVATE dependencies/libsmackerdec/include)
target_compile_definitions(smackerdec PRIVATE NDEBUG ${AVP_DEFINES_FILES})
target_compile_options(smackerdec PRIVATE ${AVP_DECODER_FLAGS})
