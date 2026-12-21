# OpenAL Soft for the Linux build, made from the SAME pinned source the Windows build uses (written 2026-12-15 by Melanikus for the AvP port).
#
# WHAT IT DOES. The Windows build gets OpenAL Soft from vcpkg-overlay-ports/openal-soft: a pinned download (portfile.cmake: the version, and the
# SHA512 of the archive), our patches (the files beside the portfile, in the order the portfile names them), and the library's own fmt, which
# vcpkg-overlay-ports/fmt pins and patches the same way. This file reads those two portfiles, so the Linux build can't drift from them: it takes
# the archives from a folder on disk, refuses any whose SHA512 isn't the portfile's, unpacks them, applies the same patches in the same order, and
# builds both for 32-bit Linux (-m32, as the game) in the build folder: fmt as a static library, OpenAL Soft as a shared library, which is what the
# Windows build ships too (OpenAL32.dll; the library's own licence, the LGPL, wants it replaceable).
#
# ONLY THE ALSA BACKEND. The one sound system the Linux game plays through is ALSA (decided 2026-12-15: ALSA only, and no PulseAudio, PipeWire or other layer on top of it). OpenAL Soft
# loads libasound.so.2 when it starts (its own dlopen), so the library has no link-time need of it. The library's two backends that aren't a sound
# system, "null" (which plays nothing, and is only used if asked for by name) and "loopback", are always built in. Nothing else is on: not
# PulseAudio, not PipeWire, not JACK, not OSS, not the wave-file writer the Windows portfile turns on.
#
# THE ARCHIVES ARE NOT DOWNLOADED HERE. The build never reaches the network. It looks for the two archives and the one patch file the fmt portfile
# downloads (their names are in the error below, if one is missing) in these folders, in this order, and uses the first folder that has all of them:
#   1. AVP_DOWNLOADS (a CMake option: -DAVP_DOWNLOADS=<folder>)
#   2. the environment variable VCPKG_DOWNLOADS (vcpkg's own name for its downloads folder)
#   3. ~/.cache/vcpkg/downloads (where vcpkg keeps them on Linux)
#   4. /mnt/c/Users/*/AppData/Local/vcpkg/downloads (where vcpkg keeps them on Windows, as WSL sees it)
# When none has them, the error names each file, its SHA512 and the address the portfile downloads it from. A file whose SHA512 is wrong stops the
# configure, whoever put it there.

include(ExternalProject)

set(AVP_DOWNLOADS "" CACHE PATH "Folder with the pinned source archives of vcpkg-overlay-ports (OpenAL Soft, fmt), as vcpkg's own downloads folder")

set(AVP_OPENAL_PORT "${CMAKE_CURRENT_SOURCE_DIR}/vcpkg-overlay-ports/openal-soft")
set(AVP_FMT_PORT "${CMAKE_CURRENT_SOURCE_DIR}/vcpkg-overlay-ports/fmt")
set(AVP_THIRD_PARTY_BUILD "${CMAKE_BINARY_DIR}/third_party")

# ---- Reading a portfile ----

# The text of a portfile, from the first occurrence of <marker> on (the marker names the block the number belongs to)
function(avp_text_from file marker out)
	file(READ "${file}" text)
	string(FIND "${text}" "${marker}" at)
	if(at EQUAL -1)
		message(FATAL_ERROR "${file} has no \"${marker}\", which cmake/openal_soft.cmake reads the pinned source from")
	endif()
	string(SUBSTRING "${text}" ${at} -1 rest)
	set(${out} "${rest}" PARENT_SCOPE)
endfunction()

# The first "SHA512 <128 hex digits>" after <marker>
function(avp_sha512_after file marker out)
	avp_text_from("${file}" "${marker}" rest)
	if(NOT rest MATCHES "SHA512[ \t\r\n]+([0-9a-f]+)")
		message(FATAL_ERROR "${file} has no SHA512 after \"${marker}\"")
	endif()
	set(hash "${CMAKE_MATCH_1}")
	string(LENGTH "${hash}" length)
	if(NOT length EQUAL 128)
		message(FATAL_ERROR "${file}: the SHA512 after \"${marker}\" has ${length} digits, not 128")
	endif()
	set(${out} "${hash}" PARENT_SCOPE)
endfunction()

# The "version" of a port's vcpkg.json
function(avp_port_version port_dir out)
	file(READ "${port_dir}/vcpkg.json" json)
	string(JSON version GET "${json}" "version")
	set(${out} "${version}" PARENT_SCOPE)
endfunction()

# The patch files a portfile's vcpkg_from_github names, in its order: every word that ends in .patch between PATCHES and the first line that is
# only a closing bracket, with the lines that are comments skipped (a comment can name a patch too)
function(avp_patches_of file out)
	avp_text_from("${file}" "PATCHES" rest)
	string(FIND "${rest}" "\n)" close)
	if(close EQUAL -1)
		message(FATAL_ERROR "${file}: the PATCHES list has no closing bracket")
	endif()
	string(SUBSTRING "${rest}" 0 ${close} block)
	string(REPLACE "\r" "" block "${block}")
	string(REPLACE "\n" ";" lines "${block}")
	set(patches "")
	foreach(line IN LISTS lines)
		string(STRIP "${line}" line)
		if(line MATCHES "^#" OR line STREQUAL "")
			continue()
		endif()
		if(line MATCHES "([A-Za-z0-9_.-]+\\.patch)")
			list(APPEND patches "${CMAKE_MATCH_1}")
		endif()
	endforeach()
	set(${out} "${patches}" PARENT_SCOPE)
endfunction()

# ---- Finding and checking the archives ----

set(AVP_DOWNLOAD_PLACES "")
if(AVP_DOWNLOADS)
	list(APPEND AVP_DOWNLOAD_PLACES "${AVP_DOWNLOADS}")
endif()
if(DEFINED ENV{VCPKG_DOWNLOADS})
	list(APPEND AVP_DOWNLOAD_PLACES "$ENV{VCPKG_DOWNLOADS}")
endif()
if(DEFINED ENV{HOME})
	list(APPEND AVP_DOWNLOAD_PLACES "$ENV{HOME}/.cache/vcpkg/downloads")
endif()
file(GLOB AVP_WSL_DOWNLOAD_PLACES "/mnt/c/Users/*/AppData/Local/vcpkg/downloads")
list(APPEND AVP_DOWNLOAD_PLACES ${AVP_WSL_DOWNLOAD_PLACES})

avp_port_version("${AVP_OPENAL_PORT}" AVP_OPENAL_VERSION)
avp_port_version("${AVP_FMT_PORT}" AVP_FMT_VERSION)

avp_sha512_after("${AVP_OPENAL_PORT}/portfile.cmake" "REPO kcat/openal-soft" AVP_OPENAL_SHA512)
avp_sha512_after("${AVP_FMT_PORT}/portfile.cmake" "REPO fmtlib/fmt" AVP_FMT_SHA512)
avp_sha512_after("${AVP_FMT_PORT}/portfile.cmake" "vcpkg_download_distfile(FMT_BACKPORT_4813_PATCH" AVP_FMT_PATCH_SHA512)

# The names vcpkg gives what it downloads: <owner>-<repo>-<ref>.tar.gz for vcpkg_from_github, and the portfile's FILENAME for a distfile
avp_text_from("${AVP_FMT_PORT}/portfile.cmake" "vcpkg_download_distfile(FMT_BACKPORT_4813_PATCH" AVP_FMT_DISTFILE_BLOCK)
if(NOT AVP_FMT_DISTFILE_BLOCK MATCHES "FILENAME[ \t]+([A-Za-z0-9_.-]+)")
	message(FATAL_ERROR "${AVP_FMT_PORT}/portfile.cmake: the patch it downloads has no FILENAME")
endif()
set(AVP_FMT_PATCH_FILE "${CMAKE_MATCH_1}")
set(AVP_OPENAL_ARCHIVE_FILE "kcat-openal-soft-${AVP_OPENAL_VERSION}.tar.gz")
set(AVP_FMT_ARCHIVE_FILE "fmtlib-fmt-${AVP_FMT_VERSION}.tar.gz")

set(AVP_DOWNLOADS_FOUND "")
foreach(place IN LISTS AVP_DOWNLOAD_PLACES)
	if(EXISTS "${place}/${AVP_OPENAL_ARCHIVE_FILE}" AND EXISTS "${place}/${AVP_FMT_ARCHIVE_FILE}" AND EXISTS "${place}/${AVP_FMT_PATCH_FILE}")
		set(AVP_DOWNLOADS_FOUND "${place}")
		break()
	endif()
endforeach()

if(NOT AVP_DOWNLOADS_FOUND)
	string(REPLACE ";" "\n    " places "${AVP_DOWNLOAD_PLACES}")
	message(FATAL_ERROR
		"The Linux build needs the pinned sources of OpenAL Soft and fmt, and does not download them. Put these three files in one folder and name it\n"
		"with -DAVP_DOWNLOADS=<folder> (they are what vcpkg downloads for the Windows build):\n"
		"  ${AVP_OPENAL_ARCHIVE_FILE}  SHA512 ${AVP_OPENAL_SHA512}\n"
		"    from https://github.com/kcat/openal-soft/archive/${AVP_OPENAL_VERSION}.tar.gz\n"
		"  ${AVP_FMT_ARCHIVE_FILE}  SHA512 ${AVP_FMT_SHA512}\n"
		"    from https://github.com/fmtlib/fmt/archive/${AVP_FMT_VERSION}.tar.gz\n"
		"  ${AVP_FMT_PATCH_FILE}  SHA512 ${AVP_FMT_PATCH_SHA512}\n"
		"    from https://github.com/fmtlib/fmt/commit/588b3a0f8f6a8bcf2a959cae882d5b2703e86737.patch?full_index=1\n"
		"They were looked for in:\n    ${places}")
endif()

function(avp_check_sha512 file expected)
	file(SHA512 "${file}" actual)
	if(NOT actual STREQUAL expected)
		message(FATAL_ERROR "${file} has SHA512 ${actual}, and the pinned source says ${expected}. It is not used.")
	endif()
endfunction()

avp_check_sha512("${AVP_DOWNLOADS_FOUND}/${AVP_OPENAL_ARCHIVE_FILE}" "${AVP_OPENAL_SHA512}")
avp_check_sha512("${AVP_DOWNLOADS_FOUND}/${AVP_FMT_ARCHIVE_FILE}" "${AVP_FMT_SHA512}")
avp_check_sha512("${AVP_DOWNLOADS_FOUND}/${AVP_FMT_PATCH_FILE}" "${AVP_FMT_PATCH_SHA512}")
message(STATUS "OpenAL Soft ${AVP_OPENAL_VERSION} and fmt ${AVP_FMT_VERSION}: pinned archives found in ${AVP_DOWNLOADS_FOUND}, SHA512 checked")

# ---- Unpacking and patching ----

find_program(AVP_GIT git REQUIRED)

# Unpack <archive> into <dir> and apply <patches> (full paths, in order), unless <dir> already holds exactly this: its stamp says which archive and
# which patches (by SHA512) it was made from. A <dir> made from anything else is thrown away and made again.
function(avp_prepare_source archive dir patches)
	set(stamp_text "${archive}\n")
	file(SHA512 "${archive}" archive_hash)
	string(APPEND stamp_text "${archive_hash}\n")
	foreach(patch IN LISTS patches)
		file(SHA512 "${patch}" patch_hash)
		string(APPEND stamp_text "${patch} ${patch_hash}\n")
	endforeach()

	set(stamp "${dir}.stamp")
	if(EXISTS "${stamp}")
		file(READ "${stamp}" old_stamp)
	else()
		set(old_stamp "")
	endif()
	if(old_stamp STREQUAL stamp_text AND IS_DIRECTORY "${dir}")
		return()
	endif()

	file(REMOVE_RECURSE "${dir}" "${dir}.unpack")
	file(REMOVE "${stamp}")
	file(ARCHIVE_EXTRACT INPUT "${archive}" DESTINATION "${dir}.unpack")
	file(GLOB top "${dir}.unpack/*")
	list(LENGTH top top_count)
	if(NOT top_count EQUAL 1 OR NOT IS_DIRECTORY "${top}")
		message(FATAL_ERROR "${archive} does not unpack to one folder")
	endif()
	file(RENAME "${top}" "${dir}")
	file(REMOVE_RECURSE "${dir}.unpack")

	# Like vcpkg: git apply, ignoring white space. The folder is made a git repository of its own for the length of this, so the patches are read
	# against it and never against whatever repository the build folder happens to sit in; the repository is thrown away afterwards.
	execute_process(COMMAND "${AVP_GIT}" init -q WORKING_DIRECTORY "${dir}" RESULT_VARIABLE init_result)
	if(NOT init_result EQUAL 0)
		message(FATAL_ERROR "git init failed in ${dir}")
	endif()
	foreach(patch IN LISTS patches)
		execute_process(COMMAND "${AVP_GIT}" apply --ignore-whitespace --whitespace=nowarn "${patch}"
			WORKING_DIRECTORY "${dir}" RESULT_VARIABLE apply_result ERROR_VARIABLE apply_errors)
		if(NOT apply_result EQUAL 0)
			message(FATAL_ERROR "${patch} does not apply to ${archive}:\n${apply_errors}")
		endif()
	endforeach()
	file(REMOVE_RECURSE "${dir}/.git")
	file(WRITE "${stamp}" "${stamp_text}")
endfunction()

avp_patches_of("${AVP_OPENAL_PORT}/portfile.cmake" AVP_OPENAL_PATCH_NAMES)
set(AVP_OPENAL_PATCHES "")
foreach(name IN LISTS AVP_OPENAL_PATCH_NAMES)
	if(NOT EXISTS "${AVP_OPENAL_PORT}/${name}")
		message(FATAL_ERROR "${AVP_OPENAL_PORT}/portfile.cmake names the patch ${name}, which is not there")
	endif()
	list(APPEND AVP_OPENAL_PATCHES "${AVP_OPENAL_PORT}/${name}")
endforeach()
if(NOT AVP_OPENAL_PATCHES)
	message(FATAL_ERROR "${AVP_OPENAL_PORT}/portfile.cmake names no patches: reading it went wrong")
endif()

set(AVP_OPENAL_SOURCE "${AVP_THIRD_PARTY_BUILD}/openal-soft-src")
set(AVP_FMT_SOURCE "${AVP_THIRD_PARTY_BUILD}/fmt-src")
avp_prepare_source("${AVP_DOWNLOADS_FOUND}/${AVP_OPENAL_ARCHIVE_FILE}" "${AVP_OPENAL_SOURCE}" "${AVP_OPENAL_PATCHES}")

# THE MACOS MEMORY CODE IS TAKEN OUT OF common/almalloc.cpp, as the Windows port takes it out (vcpkg-overlay-ports/openal-soft/portfile.cmake, 2026-11-03): all of that file is the memory functions for macOS before 10.13,
# inside #if defined(__APPLE__), so on Linux it compiles to nothing, and the file is kept (the source list names it) without that code. The object file is the same with it or without it. What it
# changes is what the library scan reads (the Linux build's own source: .github/workflows/snyk.yml): code that no build compiles is not left in it, as it is not left in the Windows copy. Any other
# file than upstream's (or this one) stops the configure, so this never writes over code it was not made for. Idempotent: the prepared folder is kept between configures.
function(avp_drop_macos_memory_code dir)
	set(wanted "// Modified 2026-12-21 by Melanikus for the AvP port:\n//   removed the memory functions for macOS before 10.13, which were all this file held. Linux never\n//   compiled them.\n\n#include \"almalloc.h\"\n")
	set(file "${dir}/common/almalloc.cpp")
	if(NOT EXISTS "${file}")
		message(FATAL_ERROR "${file} is not there")
	endif()
	file(READ "${file}" now)
	if(now STREQUAL wanted)
		return()
	endif()
	if(NOT now MATCHES "^[ \t\r\n]*#include \"almalloc\\.h\"[ \t\r\n]*#if defined\\(__APPLE__\\)")
		message(FATAL_ERROR "${file} is not the file this build knows how to take the macOS memory code out of (it must start with #include \"almalloc.h\" and #if defined(__APPLE__))")
	endif()
	file(WRITE "${file}" "${wanted}")
endfunction()
avp_drop_macos_memory_code("${AVP_OPENAL_SOURCE}")
avp_prepare_source("${AVP_DOWNLOADS_FOUND}/${AVP_FMT_ARCHIVE_FILE}" "${AVP_FMT_SOURCE}" "${AVP_DOWNLOADS_FOUND}/${AVP_FMT_PATCH_FILE}")

# ---- Building them: -m32 (-m64 with AVP_64BIT), Release, in a build folder of their own each (their own CMake runs, with these settings and no others) ----

set(AVP_THIRD_PARTY_INSTALL "${AVP_THIRD_PARTY_BUILD}/install")

# THE COMPILER AND THE HARDENING OF THE TWO LIBRARIES (Tao 1). Each of them is its own CMake run, which is given NO compiler by ExternalProject (it would take the system's c++, whichever that is on the machine),
# so the compilers this build was given are passed on, and with them the hardening of CMakeLists.txt that fits a shared library (AVP_HARDENING_CHECKS: the stack protector and fortified calls; AVP_HARDENING_RELRO:
# full RELRO and a stack that is not executable). They are written here and not left to the distribution's defaults, as the programs' are; tools/check-elf-hardening.sh --library reads the built libopenal.so.1
# for every one of them. A list inside CMAKE_ARGS would be split into several arguments, so each is joined with spaces first.
string(JOIN " " AVP_LIBRARY_FLAGS ${AVP_WORD_FLAG} ${AVP_HARDENING_CHECKS})
string(JOIN " " AVP_LIBRARY_LINK_FLAGS ${AVP_HARDENING_RELRO})

# fmt: the library OpenAL Soft's patched build (001-devendor-fmt.patch) asks for. The settings are the portfile's.
ExternalProject_Add(avp_fmt
	SOURCE_DIR "${AVP_FMT_SOURCE}"
	BINARY_DIR "${AVP_THIRD_PARTY_BUILD}/fmt-build"
	INSTALL_DIR "${AVP_THIRD_PARTY_INSTALL}"
	CMAKE_GENERATOR "${CMAKE_GENERATOR}"
	CMAKE_ARGS
		-DCMAKE_BUILD_TYPE=Release
		-DCMAKE_C_COMPILER=${CMAKE_C_COMPILER}
		-DCMAKE_CXX_COMPILER=${CMAKE_CXX_COMPILER}
		"-DCMAKE_C_FLAGS=${AVP_LIBRARY_FLAGS}"
		"-DCMAKE_CXX_FLAGS=${AVP_LIBRARY_FLAGS}"
		"-DCMAKE_SHARED_LINKER_FLAGS=${AVP_LIBRARY_LINK_FLAGS}"
		-DCMAKE_POSITION_INDEPENDENT_CODE=ON
		-DCMAKE_INSTALL_PREFIX=${AVP_THIRD_PARTY_INSTALL}
		-DCMAKE_INSTALL_LIBDIR=lib
		-DFMT_CMAKE_DIR=share/fmt
		-DFMT_TEST=OFF
		-DFMT_FUZZ=OFF
		-DFMT_DOC=OFF
		-DFMT_MODULE=OFF
	BUILD_BYPRODUCTS "${AVP_THIRD_PARTY_INSTALL}/lib/libfmt.a"
)

# OpenAL Soft: the portfile's settings, with ALSA the only sound system on (see the top of this file). LIBTYPE=SHARED as the Windows build's DLL.
set(AVP_OPENAL_LIBRARY "${AVP_THIRD_PARTY_INSTALL}/lib/libopenal.so")
ExternalProject_Add(avp_openal_soft
	SOURCE_DIR "${AVP_OPENAL_SOURCE}"
	BINARY_DIR "${AVP_THIRD_PARTY_BUILD}/openal-soft-build"
	INSTALL_DIR "${AVP_THIRD_PARTY_INSTALL}"
	CMAKE_GENERATOR "${CMAKE_GENERATOR}"
	DEPENDS avp_fmt
	CMAKE_ARGS
		-DCMAKE_BUILD_TYPE=Release
		-DCMAKE_C_COMPILER=${CMAKE_C_COMPILER}
		-DCMAKE_CXX_COMPILER=${CMAKE_CXX_COMPILER}
		"-DCMAKE_C_FLAGS=${AVP_LIBRARY_FLAGS}"
		"-DCMAKE_CXX_FLAGS=${AVP_LIBRARY_FLAGS}"
		"-DCMAKE_SHARED_LINKER_FLAGS=${AVP_LIBRARY_LINK_FLAGS}"
		-DCMAKE_PREFIX_PATH=${AVP_THIRD_PARTY_INSTALL}
		-DCMAKE_INSTALL_PREFIX=${AVP_THIRD_PARTY_INSTALL}
		-DCMAKE_INSTALL_LIBDIR=lib
		-DLIBTYPE=SHARED
		-DALSOFT_ENABLE_MODULES=OFF
		-DALSOFT_CPUEXT_NEON=OFF
		-DALSOFT_EXAMPLES=OFF
		-DALSOFT_INSTALL_AMBDEC_PRESETS=OFF
		-DALSOFT_INSTALL_CONFIG=OFF
		-DALSOFT_INSTALL_HRTF_DATA=OFF
		-DALSOFT_NO_CONFIG_UTIL=ON
		-DALSOFT_TESTS=OFF
		-DALSOFT_UPDATE_BUILD_VERSION=OFF
		-DALSOFT_UTILS=OFF
		-DALSOFT_BUILD_ROUTER=OFF
		-DALSOFT_RTKIT=OFF
		-DALSOFT_BACKEND_ALSA=ON
		-DALSOFT_REQUIRE_ALSA=ON
		-DALSOFT_BACKEND_OSS=OFF
		-DALSOFT_BACKEND_SOLARIS=OFF
		-DALSOFT_BACKEND_SNDIO=OFF
		-DALSOFT_BACKEND_PIPEWIRE=OFF
		-DALSOFT_BACKEND_PULSEAUDIO=OFF
		-DALSOFT_BACKEND_JACK=OFF
		-DALSOFT_BACKEND_OBOE=OFF
		-DALSOFT_BACKEND_OPENSL=OFF
		-DALSOFT_BACKEND_PORTAUDIO=OFF
		-DALSOFT_BACKEND_SDL2=OFF
		-DALSOFT_BACKEND_SDL3=OFF
		-DALSOFT_BACKEND_WAVE=OFF
	BUILD_BYPRODUCTS "${AVP_OPENAL_LIBRARY}"
)

# What the game's programs link: the shared library, and the library's own headers (AL/al.h, alc.h, alext.h, efx.h: the ones the Windows build
# compiles against, because they come from this same source). The headers are read from the unpacked source, so a compile needs no wait for the build.
add_library(avp_openal SHARED IMPORTED GLOBAL)
set_target_properties(avp_openal PROPERTIES IMPORTED_LOCATION "${AVP_OPENAL_LIBRARY}" IMPORTED_SONAME "libopenal.so.1")
add_dependencies(avp_openal avp_openal_soft)
set(AVP_OPENAL_INCLUDE "${AVP_OPENAL_SOURCE}/include")
