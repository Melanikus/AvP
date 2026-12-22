# Reading the pinned sources of vcpkg-overlay-ports, for the builds that don't run vcpkg (written 2026-12-15 by Melanikus for the AvP port, in
# cmake/openal_soft.cmake; moved here 2026-12-22 so cmake/linux_pinned_inputs.cmake reads the portfiles with the same functions, and the two can't
# read them two ways).
#
# The Windows build gets its libraries from vcpkg, which reads each port's portfile.cmake: where the source archive comes from, the SHA512 it must
# have, and our patches, in order. The Linux build runs no vcpkg. It reads the same portfiles with these functions, refuses any archive whose SHA512
# isn't the portfile's, and applies the same patches the same way (git apply, ignoring white space, as vcpkg does).
#
# Every function here stops the configure, in words, when a portfile isn't what it can read: it never guesses.

# The text of a portfile, from the first occurrence of <marker> on (the marker names the block the number belongs to)
function(avp_text_from file marker out)
	file(READ "${file}" text)
	string(FIND "${text}" "${marker}" at)
	if(at EQUAL -1)
		message(FATAL_ERROR "${file} has no \"${marker}\", which cmake/pinned_port_reader.cmake reads the pinned source from")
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

function(avp_check_sha512 file expected)
	file(SHA512 "${file}" actual)
	if(NOT actual STREQUAL expected)
		message(FATAL_ERROR "${file} has SHA512 ${actual}, and the pinned source says ${expected}. It is not used.")
	endif()
endfunction()

# Unpack <archive> into <dir> and apply <patches> (full paths, in order), unless <dir> already holds exactly this: its stamp says which archive and
# which patches (by SHA512) it was made from. A <dir> made from anything else is thrown away and made again.
function(avp_prepare_source archive dir patches)
	find_program(AVP_GIT git REQUIRED)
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
