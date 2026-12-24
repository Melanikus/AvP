# What the Linux build and the Linux package need from the pinned third-party sources, made on Linux itself (written 2026-12-22 by Melanikus for
# the AvP port, for the joint CI: the Linux jobs used to wait for the Windows job to hand them this, about 13 minutes).
#
# Run it as a script, from anywhere:
#   cmake -DAVP_OUT=<folder> -DAVP_LICENCES_OUT=<folder> [-DAVP_FROM=<folder>] [-DAVP_TRIPLET=x86-windows] -P cmake/linux_pinned_inputs.cmake
#
# WHAT IT MAKES. The same three things, in the same shapes, that tools/build-and-package.ps1 -LinuxInputsFolder and the Windows package's licences folder
# hand the Linux jobs, so nothing downstream changes (CMakeLists.txt, tools/make-linux-package.sh and the tests of tests/linux read them as before):
#   <AVP_OUT>/downloads  the pinned archives of OpenAL Soft and fmt, and fmt's patch (cmake/openal_soft.cmake builds them, and checks them again)
#   <AVP_OUT>/include    the headers of the three libraries we patch, as vcpkg installs them after our patches: enet/, mldsa-native/, mlkem-native/
#   <AVP_LICENCES_OUT>   the licence texts the Linux package carries, and OpenAL Soft's source with them (sources/openal-soft), as the Windows package
#                        has them. Only the ones tools/make-linux-package.sh takes; their sources are read from tools/build-and-package.ps1's own list.
# Each file is the Windows job's, byte for byte. That was compared once, file by file, for the commit that made this script.
#
# WHERE THE ARCHIVES COME FROM. Each port's portfile.cmake names the archive (GitHub's archive of a tag of the project) and its SHA512, as vcpkg reads
# them. This script downloads each one from that address, or, with AVP_FROM, takes it from that folder and never reaches the network, and REFUSES any
# whose SHA512 isn't the portfile's: nothing is unpacked before that check. The reading is cmake/pinned_port_reader.cmake's, which cmake/openal_soft.cmake
# uses too, so both read the portfiles one way.
#
# WHAT IT REFUSES. It does what each portfile does to get the headers, and nothing else, so it must know every step of those portfiles. A portfile whose
# steps aren't the ones this script was checked against stops it, in words, with what to do: a new patch form, a new copy step or anything else (the steps'
# SHA-256 is pinned below, per port; comments and the list of patches can change freely). So a change to a portfile stops the Linux jobs instead of letting
# them build against headers the Windows build doesn't have.

cmake_minimum_required(VERSION 3.21)   # file(COPY_FILE)

include("${CMAKE_CURRENT_LIST_DIR}/pinned_port_reader.cmake")
get_filename_component(AVP_ROOT "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
set(AVP_PORTS "${AVP_ROOT}/vcpkg-overlay-ports")

if(NOT AVP_OUT OR NOT AVP_LICENCES_OUT)
	message(FATAL_ERROR "usage: cmake -DAVP_OUT=<folder> -DAVP_LICENCES_OUT=<folder> [-DAVP_FROM=<folder>] [-DAVP_TRIPLET=x86-windows] -P cmake/linux_pinned_inputs.cmake")
endif()
# The Windows triplet whose file goes with OpenAL Soft's source in the licences (build-and-package.ps1 copies the one it built with; game-build.yml's
# Windows package is the 32-bit one)
if(NOT AVP_TRIPLET)
	set(AVP_TRIPLET "x86-windows")
endif()
if(NOT AVP_TRIPLET MATCHES "^[a-z0-9-]+$" OR NOT EXISTS "${AVP_ROOT}/vcpkg-overlay-triplets/${AVP_TRIPLET}.cmake")
	message(FATAL_ERROR "AVP_TRIPLET ${AVP_TRIPLET} names no file in vcpkg-overlay-triplets")
endif()
get_filename_component(AVP_OUT "${AVP_OUT}" ABSOLUTE)
get_filename_component(AVP_LICENCES_OUT "${AVP_LICENCES_OUT}" ABSOLUTE)
set(AVP_WORK "${AVP_OUT}.work")

# The folders are made new each time: nothing left from an earlier run can stay in them
file(REMOVE_RECURSE "${AVP_OUT}" "${AVP_LICENCES_OUT}" "${AVP_WORK}")
file(MAKE_DIRECTORY "${AVP_OUT}/downloads" "${AVP_OUT}/include" "${AVP_LICENCES_OUT}" "${AVP_WORK}/archives")

# ---- The steps of each portfile this script knows ----

# The SHA-256 of a portfile's steps: its text without the comment lines and without its vcpkg_from_github( ... ) block (which this script reads: the
# archive, its SHA512 and the patches), every run of white space made one space. Pinned per port: what each one does was read, and this script does
# the same for the headers and the licences.
set(AVP_KNOWN_STEPS_enet "abbc4d2bcd6bbd015aa74d5ca164fd52fb80f9a7fa11e58a75295eec5947ff8c")
set(AVP_KNOWN_STEPS_mldsa-native "4ce2aba8faa37304cb2697706c48644c4ee0a7306301711f654733aac203d7db")
set(AVP_KNOWN_STEPS_mlkem-native "420d6a26e97d78e0eb1ac1b5457a863b9e83797f15c20ca52e32ecf0675a9b9a")

function(avp_portfile_steps file out)
	file(READ "${file}" text)
	string(REPLACE "\r" "" text "${text}")
	string(REGEX REPLACE "(^|\n)[ \t]*[#][^\n]*" "\\1" text "${text}")
	string(FIND "${text}" "vcpkg_from_github(" from)
	if(from EQUAL -1)
		message(FATAL_ERROR "${file} has no vcpkg_from_github(, which is where this script reads its archive from")
	endif()
	string(SUBSTRING "${text}" ${from} -1 rest)
	string(FIND "${rest}" "\n)" close)
	if(close EQUAL -1)
		message(FATAL_ERROR "${file}: its vcpkg_from_github( has no closing bracket on a line of its own")
	endif()
	string(SUBSTRING "${text}" 0 ${from} before)
	math(EXPR after_at "${from} + ${close} + 2")
	string(SUBSTRING "${text}" ${after_at} -1 after)
	string(REGEX REPLACE "[ \t\n]+" " " steps "${before} ${after}")
	string(STRIP "${steps}" steps)
	set(${out} "${steps}" PARENT_SCOPE)
endfunction()

function(avp_check_steps port)
	avp_portfile_steps("${AVP_PORTS}/${port}/portfile.cmake" steps)
	string(SHA256 hash "${steps}")
	if(NOT hash STREQUAL "${AVP_KNOWN_STEPS_${port}}")
		message(FATAL_ERROR "vcpkg-overlay-ports/${port}/portfile.cmake has steps this script was not checked against (their SHA-256 is ${hash}; "
			"cmake/linux_pinned_inputs.cmake knows ${AVP_KNOWN_STEPS_${port}}). Read what changed in the portfile, make this script do the same to the "
			"headers and licences it makes, compare them with the Windows job's once, and then put the new SHA-256 in AVP_KNOWN_STEPS_${port}. The steps, as read:\n${steps}")
	endif()
endfunction()

# Every patch of a portfile's vcpkg_from_github, in its order, as full paths; a line of the PATCHES list that is not one plain file name stops it,
# because avp_patches_of would skip it (fmt's "${FMT_BACKPORT_4813_PATCH}" is such a line, and is read on its own, below)
function(avp_plain_patches port out)
	set(file "${AVP_PORTS}/${port}/portfile.cmake")
	avp_text_from("${file}" "vcpkg_from_github(" block)
	string(FIND "${block}" "\n)" close)
	string(SUBSTRING "${block}" 0 ${close} block)
	set(patches "")
	if(block MATCHES "PATCHES")
		avp_patches_of("${file}" names)
		avp_text_from("${file}" "PATCHES" list_text)
		string(FIND "${list_text}" "\n)" list_close)
		string(SUBSTRING "${list_text}" 0 ${list_close} list_text)
		string(REPLACE "\r" "" list_text "${list_text}")
		string(REPLACE "\n" ";" lines "${list_text}")
		list(REMOVE_AT lines 0)
		foreach(line IN LISTS lines)
			string(STRIP "${line}" line)
			if(line STREQUAL "" OR line MATCHES "^#")
				continue()
			endif()
			if(NOT line MATCHES "^[A-Za-z0-9_.-]+\\.patch$")
				message(FATAL_ERROR "${file}: the patch ${line} is not a plain file name beside the portfile, which is the only form this script reads")
			endif()
		endforeach()
		foreach(name IN LISTS names)
			if(NOT EXISTS "${AVP_PORTS}/${port}/${name}")
				message(FATAL_ERROR "${file} names the patch ${name}, which is not there")
			endif()
			list(APPEND patches "${AVP_PORTS}/${port}/${name}")
		endforeach()
	endif()
	set(${out} "${patches}" PARENT_SCOPE)
endfunction()

# ---- The archives ----

# A port's GitHub archive: its file name as vcpkg names it (<owner>-<repo>-<ref>.tar.gz), its address and its SHA512, from the portfile and vcpkg.json
function(avp_github_archive port out_name out_url out_sha512)
	set(file "${AVP_PORTS}/${port}/portfile.cmake")
	avp_text_from("${file}" "vcpkg_from_github(" block)
	string(FIND "${block}" "\n)" close)
	string(SUBSTRING "${block}" 0 ${close} block)
	if(NOT block MATCHES "REPO[ \t]+\"?([A-Za-z0-9_.-]+)/([A-Za-z0-9_.-]+)\"?[ \t\r]*\n")
		message(FATAL_ERROR "${file}: its REPO is not of the form owner/project")
	endif()
	set(owner "${CMAKE_MATCH_1}")
	set(project "${CMAKE_MATCH_2}")
	if(NOT block MATCHES "REF[ \t]+(\"v\\$\\{VERSION\\}\"|\"\\$\\{VERSION\\}\"|\\$\\{VERSION\\})[ \t\r]*\n")
		message(FATAL_ERROR "${file}: its REF is not \${VERSION}, \"\${VERSION}\" or \"v\${VERSION}\", the forms this script reads")
	endif()
	set(ref_form "${CMAKE_MATCH_1}")
	avp_port_version("${AVP_PORTS}/${port}" version)
	if(ref_form MATCHES "^\"v")
		set(ref "v${version}")
	else()
		set(ref "${version}")
	endif()
	if(NOT ref MATCHES "^[A-Za-z0-9._-]+$")
		message(FATAL_ERROR "vcpkg-overlay-ports/${port}/vcpkg.json: the version \"${version}\" is not a plain tag name")
	endif()
	avp_sha512_after("${file}" "vcpkg_from_github(" sha512)
	set(${out_name} "${owner}-${project}-${ref}.tar.gz" PARENT_SCOPE)
	set(${out_url} "https://github.com/${owner}/${project}/archive/${ref}.tar.gz" PARENT_SCOPE)
	set(${out_sha512} "${sha512}" PARENT_SCOPE)
endfunction()

# Put <name> in <folder>: from AVP_FROM, or downloaded from <url>. Either way its SHA512 is checked before anything reads it, and a wrong one is deleted.
function(avp_fetch name url sha512 folder)
	set(to "${folder}/${name}")
	if(AVP_FROM)
		if(NOT EXISTS "${AVP_FROM}/${name}")
			message(FATAL_ERROR "${AVP_FROM} has no ${name} (SHA512 ${sha512}, from ${url})")
		endif()
		file(COPY_FILE "${AVP_FROM}/${name}" "${to}")
	else()
		file(DOWNLOAD "${url}" "${to}" TLS_VERIFY ON STATUS status)
		list(GET status 0 code)
		if(NOT code EQUAL 0)
			file(REMOVE "${to}")
			message(FATAL_ERROR "${url} could not be downloaded: ${status}")
		endif()
	endif()
	file(SHA512 "${to}" actual)
	if(NOT actual STREQUAL sha512)
		file(REMOVE "${to}")
		message(FATAL_ERROR "${name} has SHA512 ${actual}, and the pinned source says ${sha512}. It is not used.")
	endif()
	message(STATUS "${name}: SHA512 checked against the portfile")
endfunction()

# OpenAL Soft and fmt, and fmt's patch, into downloads/ (the three files cmake/openal_soft.cmake looks for)
avp_github_archive(openal-soft AVP_OPENAL_NAME AVP_OPENAL_URL AVP_OPENAL_SHA512)
avp_fetch("${AVP_OPENAL_NAME}" "${AVP_OPENAL_URL}" "${AVP_OPENAL_SHA512}" "${AVP_OUT}/downloads")
avp_github_archive(fmt AVP_FMT_NAME AVP_FMT_URL AVP_FMT_SHA512)
avp_fetch("${AVP_FMT_NAME}" "${AVP_FMT_URL}" "${AVP_FMT_SHA512}" "${AVP_OUT}/downloads")
set(AVP_FMT_PORTFILE "${AVP_PORTS}/fmt/portfile.cmake")
avp_text_from("${AVP_FMT_PORTFILE}" "vcpkg_download_distfile(FMT_BACKPORT_4813_PATCH" AVP_FMT_DISTFILE)
string(FIND "${AVP_FMT_DISTFILE}" "\n)" AVP_CLOSE)
string(SUBSTRING "${AVP_FMT_DISTFILE}" 0 ${AVP_CLOSE} AVP_FMT_DISTFILE)
if(NOT AVP_FMT_DISTFILE MATCHES "URLS[ \t]+(https://github\\.com/fmtlib/fmt/commit/[0-9a-f]+\\.patch\\?full_index=1)[ \t\r]*\n")
	message(FATAL_ERROR "${AVP_FMT_PORTFILE}: the patch it downloads is not from one address of the form https://github.com/fmtlib/fmt/commit/<commit>.patch?full_index=1")
endif()
set(AVP_FMT_PATCH_URL "${CMAKE_MATCH_1}")
if(NOT AVP_FMT_DISTFILE MATCHES "FILENAME[ \t]+([A-Za-z0-9_.-]+\\.patch)[ \t\r]*\n")
	message(FATAL_ERROR "${AVP_FMT_PORTFILE}: the patch it downloads has no FILENAME")
endif()
set(AVP_FMT_PATCH_NAME "${CMAKE_MATCH_1}")
avp_sha512_after("${AVP_FMT_PORTFILE}" "vcpkg_download_distfile(FMT_BACKPORT_4813_PATCH" AVP_FMT_PATCH_SHA512)
avp_fetch("${AVP_FMT_PATCH_NAME}" "${AVP_FMT_PATCH_URL}" "${AVP_FMT_PATCH_SHA512}" "${AVP_OUT}/downloads")

# ---- The headers of the three libraries we patch ----

# ENet: its archive with our patches in the portfile's order, and then what its own CMakeLists.txt installs into include/: the folder include/, whole
# (install(DIRECTORY include/ DESTINATION include)). Anything else of that file put into include/ stops this.
avp_check_steps(enet)
avp_github_archive(enet AVP_NAME AVP_URL AVP_SHA512)
avp_fetch("${AVP_NAME}" "${AVP_URL}" "${AVP_SHA512}" "${AVP_WORK}/archives")
avp_plain_patches(enet AVP_PATCHES)
avp_prepare_source("${AVP_WORK}/archives/${AVP_NAME}" "${AVP_WORK}/enet" "${AVP_PATCHES}")
file(READ "${AVP_WORK}/enet/CMakeLists.txt" AVP_TEXT)
string(REGEX REPLACE "[ \t\r\n]+" " " AVP_TEXT "${AVP_TEXT}")
string(REGEX MATCHALL "DESTINATION include[^ )]*" AVP_INTO_INCLUDE "${AVP_TEXT}")
string(FIND "${AVP_TEXT}" "install(DIRECTORY include/ DESTINATION include)" AVP_AT)
if(NOT AVP_INTO_INCLUDE STREQUAL "DESTINATION include" OR AVP_AT EQUAL -1)
	message(FATAL_ERROR "ENet's CMakeLists.txt, after our patches, installs into include/ something else than its folder include/ (${AVP_INTO_INCLUDE}): this script copies only that")
endif()
file(GLOB AVP_TOP RELATIVE "${AVP_WORK}/enet/include" "${AVP_WORK}/enet/include/*")
if(NOT AVP_TOP STREQUAL "enet")
	message(FATAL_ERROR "ENet's include/ holds ${AVP_TOP}, not the one folder enet/")
endif()
file(COPY "${AVP_WORK}/enet/include/enet" DESTINATION "${AVP_OUT}/include")

# ML-DSA and ML-KEM: their archives (no patches), with our CMakeLists.txt and avpx/ copied in as the portfile copies them, and then the files that
# CMakeLists.txt's one install(FILES ... DESTINATION include/<port>) names
foreach(port IN ITEMS mldsa-native mlkem-native)
	avp_check_steps(${port})
	avp_github_archive(${port} AVP_NAME AVP_URL AVP_SHA512)
	avp_fetch("${AVP_NAME}" "${AVP_URL}" "${AVP_SHA512}" "${AVP_WORK}/archives")
	avp_plain_patches(${port} AVP_PATCHES)
	avp_prepare_source("${AVP_WORK}/archives/${AVP_NAME}" "${AVP_WORK}/${port}" "${AVP_PATCHES}")
	file(COPY "${AVP_PORTS}/${port}/CMakeLists.txt" "${AVP_PORTS}/${port}/avpx" DESTINATION "${AVP_WORK}/${port}")
	file(READ "${AVP_WORK}/${port}/CMakeLists.txt" AVP_TEXT)
	string(REGEX REPLACE "(^|\n)[ \t]*[#][^\n]*" "\\1" AVP_TEXT "${AVP_TEXT}")
	string(REGEX REPLACE "[ \t\r\n]+" " " AVP_TEXT "${AVP_TEXT}")
	string(REGEX MATCHALL "DESTINATION include[^ )]*" AVP_INTO_INCLUDE "${AVP_TEXT}")
	if(NOT AVP_INTO_INCLUDE STREQUAL "DESTINATION include/${port}"
		OR NOT AVP_TEXT MATCHES "install\\(FILES ([A-Za-z0-9_./ -]+) DESTINATION include/${port}\\)")
		message(FATAL_ERROR "vcpkg-overlay-ports/${port}/CMakeLists.txt does not install its headers by one install(FILES <files> DESTINATION include/${port}), the form this script reads (${AVP_INTO_INCLUDE})")
	endif()
	string(STRIP "${CMAKE_MATCH_1}" AVP_FILES)
	string(REPLACE " " ";" AVP_FILES "${AVP_FILES}")
	file(MAKE_DIRECTORY "${AVP_OUT}/include/${port}")
	foreach(name IN LISTS AVP_FILES)
		if(name MATCHES "\\.\\." OR NOT EXISTS "${AVP_WORK}/${port}/${name}" OR IS_DIRECTORY "${AVP_WORK}/${port}/${name}")
			message(FATAL_ERROR "vcpkg-overlay-ports/${port}/CMakeLists.txt installs ${name}, which is not a file of its source")
		endif()
		file(COPY "${AVP_WORK}/${port}/${name}" DESTINATION "${AVP_OUT}/include/${port}")
	endforeach()
endforeach()

# ---- The licences the Linux package carries ----

# A port's copyright file, made as vcpkg_install_copyright makes it from the portfile's FILE_LIST (each "${SOURCE_PATH}/<file>" of the port's prepared
# source): one file is copied as it is; several are put one after the other, each as "<file name>:", an empty line, its text and two line ends, and the
# Windows build's copy of that has Windows line ends (CR LF) on every line, so this one has them too (compared byte for byte with the Windows package's).
function(avp_copyright port source out_file)
	set(file "${AVP_PORTS}/${port}/portfile.cmake")
	avp_text_from("${file}" "vcpkg_install_copyright(" block)
	string(FIND "${block}" ")" close)
	string(SUBSTRING "${block}" 0 ${close} block)
	string(REGEX REPLACE "[ \t\r\n]+" " " block "${block}")
	if(NOT block MATCHES "^vcpkg_install_copyright\\( ?FILE_LIST(( \"\\$\\{SOURCE_PATH\\}/[A-Za-z0-9_./-]+\")+) ?$")
		message(FATAL_ERROR "${file}: its vcpkg_install_copyright is not FILE_LIST \"\${SOURCE_PATH}/<file>\" ..., the form this script reads")
	endif()
	string(REGEX MATCHALL "\\$\\{SOURCE_PATH\\}/[A-Za-z0-9_./-]+" items "${CMAKE_MATCH_1}")
	list(LENGTH items count)
	set(text "")
	foreach(item IN LISTS items)
		string(REPLACE "\${SOURCE_PATH}/" "" relative "${item}")
		if(relative MATCHES "\\.\\." OR NOT EXISTS "${source}/${relative}")
			message(FATAL_ERROR "${file}: its licence file ${relative} is not in the source")
		endif()
		if(count EQUAL 1)
			file(COPY_FILE "${source}/${relative}" "${out_file}")
			return()
		endif()
		file(READ "${source}/${relative}" content)
		string(FIND "${content}" "\r" carriage)
		if(NOT carriage EQUAL -1)
			message(FATAL_ERROR "${source}/${relative} has CR line ends, which this script would double: it reads only LF text")
		endif()
		get_filename_component(name "${relative}" NAME)
		string(APPEND text "${name}:\n\n${content}\n\n")
	endforeach()
	string(REPLACE "\n" "\r\n" text "${text}")
	file(WRITE "${out_file}" "${text}")
endfunction()

# The sources the copyrights are read from, prepared as cmake/openal_soft.cmake prepares them (OpenAL Soft with its patches, fmt with its one)
avp_plain_patches(openal-soft AVP_PATCHES)
avp_prepare_source("${AVP_OUT}/downloads/${AVP_OPENAL_NAME}" "${AVP_WORK}/openal-soft" "${AVP_PATCHES}")
avp_prepare_source("${AVP_OUT}/downloads/${AVP_FMT_NAME}" "${AVP_WORK}/fmt" "${AVP_OUT}/downloads/${AVP_FMT_PATCH_NAME}")

# Which file each licence is, from tools/build-and-package.ps1's own list (its lines '<name>.txt' = '<file>' or "$installed\<port>\copyright"), so the
# two packages can't take a licence from two places. Only the ones tools/make-linux-package.sh takes.
file(STRINGS "${AVP_ROOT}/tools/build-and-package.ps1" AVP_MAP REGEX "^    '[A-Za-z0-9.-]+\\.txt' += ")
foreach(name IN ITEMS OpenAL-Soft.txt LGPL-2.1.txt fmt.txt libbinkdec.txt libsmackerdec.txt ENet.txt SipHash.txt)
	set(from "")
	foreach(line IN LISTS AVP_MAP)
		if(line MATCHES "^    '([A-Za-z0-9.-]+)' += ([^ #]+)" AND CMAKE_MATCH_1 STREQUAL name)
			set(from "${CMAKE_MATCH_2}")
		endif()
	endforeach()
	if(from MATCHES "^\"\\$installed\\\\([a-z-]+)\\\\copyright\"$")
		set(port "${CMAKE_MATCH_1}")
		if(NOT IS_DIRECTORY "${AVP_WORK}/${port}")
			message(FATAL_ERROR "tools/build-and-package.ps1 takes ${name} from vcpkg's copyright of ${port}, a port this script does not prepare")
		endif()
		avp_copyright(${port} "${AVP_WORK}/${port}" "${AVP_LICENCES_OUT}/${name}")
	elseif(from MATCHES "^'([A-Za-z0-9_.\\\\-]+)'$")
		string(REPLACE "\\" "/" relative "${CMAKE_MATCH_1}")
		if(relative MATCHES "\\.\\." OR NOT EXISTS "${AVP_ROOT}/${relative}")
			message(FATAL_ERROR "tools/build-and-package.ps1 takes ${name} from ${relative}, which is not there")
		endif()
		file(COPY_FILE "${AVP_ROOT}/${relative}" "${AVP_LICENCES_OUT}/${name}")
	else()
		message(FATAL_ERROR "tools/build-and-package.ps1's list of licences has no line for ${name} of a form this script reads (${from})")
	endif()
endforeach()

# OpenAL Soft's source, as the Windows package carries it (build-and-package.ps1): upstream's archive, and our port and the triplet it was built with
set(AVP_OPENAL_SOURCES "${AVP_LICENCES_OUT}/sources/openal-soft")
file(MAKE_DIRECTORY "${AVP_OPENAL_SOURCES}/port")
file(COPY_FILE "${AVP_OUT}/downloads/${AVP_OPENAL_NAME}" "${AVP_OPENAL_SOURCES}/${AVP_OPENAL_NAME}")
file(GLOB AVP_PORT_FILES "${AVP_PORTS}/openal-soft/*")
file(COPY ${AVP_PORT_FILES} DESTINATION "${AVP_OPENAL_SOURCES}/port")
file(COPY_FILE "${AVP_ROOT}/vcpkg-overlay-triplets/${AVP_TRIPLET}.cmake" "${AVP_OPENAL_SOURCES}/port/triplet-${AVP_TRIPLET}.cmake")

# ---- What was made, with each file's SHA-256, for the log (and to compare with the Windows job's) ----

file(REMOVE_RECURSE "${AVP_WORK}")
foreach(top IN ITEMS "${AVP_OUT}" "${AVP_LICENCES_OUT}")
	file(GLOB_RECURSE AVP_MADE RELATIVE "${top}" "${top}/*")
	list(SORT AVP_MADE)
	foreach(made IN LISTS AVP_MADE)
		file(SHA256 "${top}/${made}" hash)
		file(SIZE "${top}/${made}" size)
		message(STATUS "${hash}  ${top}/${made}  ${size} bytes")
	endforeach()
endforeach()
