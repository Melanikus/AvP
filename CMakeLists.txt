# The Linux build of the game (written 2026-12-15 by Melanikus for the AvP port). Windows keeps Visual Studio's build
# (win32/VS2026/AvP.sln) until this one matches it; this file never builds the Windows game.
#
# WHAT IT BUILDS TODAY. A 32-bit Linux build of the game's portable files, one object each, nothing linked yet: the first thing it is for is the
# list of what gcc still refuses (platform names, Windows types, code only MSVC accepts), so each of those can be answered one at a time.
# cmake/avp_sources.cmake says which compile units of AvP.vcxproj are built here and which wait for their step; tests/cmake_sources_test
# holds that list to the project, so a file added to the Windows build can't be forgotten here.
#
# HOW TO RUN IT (Ubuntu 24.04, gcc 13 with multilib, cmake, ninja):
#   cmake -S . -B ~/avp-build -G Ninja
#   ninja -C ~/avp-build -k 0 2> ~/avp-build/errors.txt     # -k 0: go on after an error, so the whole list of them is there
# The third-party headers (OpenAL, ENet, fmt ...) are the libraries' own source, built and scanned by us (the project's rule: nothing precompiled);
# until that build exists here, point at their headers with -DAVP_THIRD_PARTY_INCLUDE=<folder> to see what the compile says.

cmake_minimum_required(VERSION 3.20)

project(AvPx LANGUAGES C CXX)

if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
	message(FATAL_ERROR "This file builds the game on Linux only. Windows is built with win32/VS2026/AvP.sln.")
endif()

include(cmake/avp_sources.cmake)

# ---- The settings. Each one that changes what the code MEANS (not only how fast it runs) says which line of AvP.vcxproj it matches. ----

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS ON)

# 32-bit first: the Windows game is 32-bit x86, and its files and saves are the bytes of its structs, so the same layout is the first thing
# to keep. The 64-bit build comes later, if ever.
set(AVP_FLAGS_32 -m32)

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
# The portable files, and the Linux body of each platform interface (posix/), which the Windows project never names
# THE WINDOW. By default the game is headless: it has no window, and no key is down (posix/platform_window_posix.cpp, posix/platform_input_headless.cpp).
# -DAVP_WINDOW_X11=ON builds the game with a real window instead, made with X11 and OpenGL's GLX and nothing else (libX11 and libGL, the system's own): the
# window and its events (platform_window_x11.cpp), the game's side of it (platform_window_x11_game.cpp: hWndMain, the message pump, the mouse's movement) and
# the keyboard and mouse (platform_input_x11.cpp). Written 2026-12-15 for the AvP port (GL sub-MVP 1). The headless build is exactly what it was with the
# option off.
option(AVP_WINDOW_X11 "Build the game's window with X11 and GLX (libX11 and libGL) in place of the headless window and input" OFF)

if(AVP_WINDOW_X11)
	list(REMOVE_ITEM AVP_SOURCES_POSIX posix/platform_window_posix.cpp posix/platform_input_headless.cpp)
	list(APPEND AVP_SOURCES_POSIX posix/platform_input_x11.cpp posix/platform_window_x11.cpp posix/platform_window_x11_game.cpp)
endif()

set(AVP_PORTABLE_FILES ${AVP_SOURCES_PORTABLE} ${AVP_SOURCES_POSIX})
list(TRANSFORM AVP_PORTABLE_FILES PREPEND "${CMAKE_CURRENT_SOURCE_DIR}/")

# A list that names a file that isn't there is wrong, and saying so here is plainer than the compiler's own words for it
foreach(file IN LISTS AVP_PORTABLE_FILES)
	if(NOT EXISTS "${file}")
		message(FATAL_ERROR "cmake/avp_sources.cmake names ${file}, which isn't there")
	endif()
endforeach()

add_library(avp_portable OBJECT ${AVP_PORTABLE_FILES})

# The same folders as AvP.vcxproj:184, in the same order
# posix/include LAST, after the game's own folders: the Windows names the game still uses outside the platform files (windows.h and the small headers
# beside it), until each moves behind a platform_*.h function. It has to come last because the game has a header of its own called io.h (3dc/win95),
# and the stand-in io.h in posix/include would hide it from every file that says #include "io.h" (the frame-time names and textprint are in it).
target_include_directories(avp_portable PRIVATE
	3dc
	3dc/video
	3dc/avp
	3dc/avp/support
	3dc/avp/win95
	3dc/avp/win95/frontend
	3dc/avp/win95/gadgets
	3dc/include
	3dc/win95
	win32
	dependencies/libbinkdec/include
	dependencies/libsmackerdec/include
	posix/include
)

if(AVP_THIRD_PARTY_INCLUDE)
	target_include_directories(avp_portable PRIVATE "${AVP_THIRD_PARTY_INCLUDE}")
endif()

# AvP.vcxproj:185: NDEBUG and USE_OPENAL. USE_D3D9 and _WINDOWS are left out: this build has no Direct3D and isn't a Windows program.
# USE_NULL_RENDERER: the renderer that draws nothing, for the headless game (renderer.h names its pictures and shaders from render_null_handles.h)
target_compile_definitions(avp_portable PRIVATE NDEBUG USE_OPENAL USE_NULL_RENDERER ${AVP_DEFINES_FILES})

target_compile_options(avp_portable PRIVATE ${AVP_FLAGS_32} ${AVP_FLAGS_SSE2} ${AVP_FLAGS_CHAR} ${AVP_FLAGS_FLOAT})

# Warnings stay off for now: the errors are what is being read. Turning them on is the step after the errors are gone.
target_compile_options(avp_portable PRIVATE -w)

# ---- The program: everything above, linked. The first goal is a headless run (no window, no sound, no film), so what this still lacks is the list of names ----
# the link reports as undefined: each belongs to a platform step, the null renderer, or a headless stand-in in posix/.
add_executable(avp_headless)
target_link_libraries(avp_headless PRIVATE avp_portable pthread dl m)

if(AVP_WINDOW_X11)
	# the 32-bit libX11 and libGL (libx11-dev:i386 and libgl-dev:i386 on Ubuntu); the linker finds them for -m32
	target_link_libraries(avp_headless PRIVATE X11 GL)
endif()
target_link_options(avp_headless PRIVATE ${AVP_FLAGS_32})
set_target_properties(avp_headless PROPERTIES LINKER_LANGUAGE CXX)

# ---- The two film decoders, built from their own source as static libraries, linked into nothing yet ----
# libbinkdec and libsmackerdec are vendored source (Barry's decoders; dependencies/*/COPYING). The game's own BinkPlayback.cpp and SmackerPlayback.cpp, which
# call them, are not built on Linux yet: a headless run has no film (posix/headless_media_posix.cpp). So these two libraries only show that the decoders build.
# Their settings are the Windows projects' (dependencies/*/win32/VS2026/*.vcxproj, Release): optimised, SSE floating point, and NO /J, so plain char is signed
# in these libraries on Windows, and here too (no -funsigned-char: unlike the game's own files).
set(AVP_DECODER_FLAGS ${AVP_FLAGS_32} -msse2 -mfpmath=sse -ffp-contract=off -O2)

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
