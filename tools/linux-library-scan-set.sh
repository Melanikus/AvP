#!/usr/bin/env bash
# linux-library-scan-set.sh: THE SOURCE THE LINUX BUILD OF OPENAL SOFT COMPILED, for the library scan. Written 2026-12-21 for the AvP port.
#
#   bash tools/linux-library-scan-set.sh <the build's third_party folder> <a new folder for the scan set> <OpenAL Soft's version>
#
# WHY. The libraries job of .github/workflows/snyk.yml scans the copy of each library that the WINDOWS build is made from, and the portfile of OpenAL Soft deletes from that copy what only other systems
# compile: the ALSA backend the Linux build is made of is not in it. Code that is compiled and shipped and read by no scan is a blind spot (Tao 1). This reads what the LINUX compile read.
#
# HOW. cmake/openal_soft.cmake builds OpenAL Soft with CMake and Ninja in <third_party>/openal-soft-build, from the source it prepared in <third_party>/openal-soft-src. Ninja keeps, for each object, the list of
# the files the compiler read (the dependency files of the compiler, put into its own record: `ninja -t deps` prints it). Every file of that list that lies in the prepared source is copied, as the build read it
# (patched), to <out>/openal-soft/<version>.linux/<path>; every file the build itself wrote (config.h and the like) that was read goes to <out>/openal-soft/<version>.linux/_generated/<path>; system headers are
# named in SCAN-SET.txt and not copied (not ours). The scanner then reads exactly the code that was compiled.
# REFUSES, in words: a build that is not finished (no record, or a record marked stale), a name that is not plain or leaves the folders, a link, a file that is not plain, a set with no file of the Linux
# backend (alc/backends/alsa.cpp: then it is not the Linux set), a common/almalloc.cpp that still holds the macOS code (the build was made without the dead-code step), an out folder that is there already.
# Set NINJA=<program> to use another ninja than the one on the path (the test does).
set -euo pipefail
refuse() { echo "refused: $1" >&2; exit 1; }
[ $# -eq 3 ] || { echo "usage: bash tools/linux-library-scan-set.sh <third_party folder> <new scan-set folder> <version>" >&2; exit 2; }
third=$1; out=$2; version=$3
[[ "$version" =~ ^[0-9]+\.[0-9]+(\.[0-9]+)?$ ]] || refuse "the version '$version' is not plain (digits and dots)"
case "$third" in /*) ;; *) third=$PWD/$third ;; esac
case "$out" in /*) ;; *) out=$PWD/$out ;; esac
build=$third/openal-soft-build; src=$third/openal-soft-src
[ -d "$build" ] && [ ! -L "$build" ] && [ -f "$build/build.ninja" ] || refuse "$build is not a Ninja build folder (no build.ninja)"
[ -d "$src" ] && [ ! -L "$src" ] || refuse "no source folder $src"
[ ! -e "$out" ] || refuse "the scan-set folder $out is there already (it must be new)"
build=$(cd "$build" && pwd -P); src=$(cd "$src" && pwd -P)
ninja=${NINJA:-ninja}
record=$(mktemp); sys=$(mktemp); trap 'rm -f -- "$record" "$sys"' EXIT
"$ninja" -C "$build" -t deps > "$record" || refuse "ninja could not read the build's record of what the compiler read"
grep -q ': #deps ' "$record" || refuse "the build has no record of what the compiler read (was it built?)"
! grep -q '(STALE)' "$record" || refuse "the record of one object is marked stale: the build is not finished, or the files changed after it"
dest="$out/openal-soft/$version.linux"
mkdir -p -- "$dest"
dest=$(cd "$dest" && pwd -P)
copied=0; units=$(grep -c ': #deps ' "$record" || true)

copy_one() {   # <kind: source|generated> <path under that root>
	local kind=$1 rel=$2 from to
	[[ "$rel" =~ ^[A-Za-z0-9._+/-]+$ ]] && [[ "$rel" != /* && "$rel" != *..* && "$rel" != ./* ]] || refuse "a file name the compiler read is not plain or leaves the folder: ${rel:0:80}"
	if [ "$kind" = source ]; then from=$src/$rel; to=$dest/$rel; else from=$build/$rel; to=$dest/_generated/$rel; fi
	[ -e "$to" ] && return 0
	[ -f "$from" ] && [ ! -L "$from" ] || refuse "the compiler read $rel, and it is not a plain file of the ${kind} folder"
	mkdir -p -- "$(dirname "$to")"
	cp -- "$from" "$to"
	copied=$((copied + 1))
}

cd "$build"   # the names in the record are relative to the build folder
while IFS= read -r line; do
	case "$line" in
		"    "*) ;;
		*) continue ;;
	esac
	dep=${line#    }
	[[ "$dep" =~ ^[A-Za-z0-9._+/-]+$ ]] || refuse "a name in the record is not plain: ${dep:0:60}"
	# the place as the compiler wrote it, with . and .. worked out and NO link followed: a link inside the source that points elsewhere is a file of the source, and is refused by copy_one, never taken for a system header
	place=$(realpath -m -s -- "$dep")
	case "$place" in
		"$src"/*) copy_one source "${place#$src/}" ;;
		"$build"/*) copy_one generated "${place#$build/}" ;;
		*)
			real=$(realpath -e -- "$dep" 2>/dev/null) || refuse "the record names $dep, which is not there"
			# a name that is outside the source and the build as the compiler wrote it, but whose real place is INSIDE one of them, reaches the source through a link: it is no system header, and is refused
			case "$real" in
				"$src"/*|"$build"/*) refuse "the record names $dep, which reaches a file of the source or the build through a link" ;;
			esac
			printf '%s\n' "$real" >> "$sys" ;;
	esac
done < "$record"
[ "$units" -gt 0 ] && [ "$copied" -gt 0 ] || refuse "the record named no file of the source"
[ -f "$dest/alc/backends/alsa.cpp" ] || refuse "the Linux backend alc/backends/alsa.cpp is not in the set: this is not what the Linux build compiled"
! grep -q '__APPLE__' "$dest/common/almalloc.cpp" 2>/dev/null || refuse "common/almalloc.cpp still holds the macOS code: the build was made without the dead-code step of cmake/openal_soft.cmake"
{
	echo "OpenAL Soft $version, as the Linux build compiled it"
	echo "objects whose record was read: $units"
	echo "files of source copied: $(find "$dest" -type f ! -path "$dest/_generated/*" | wc -l)"
	echo "files the build wrote, copied to _generated: $(find "$dest/_generated" -type f 2>/dev/null | wc -l)"
	echo "system headers named by the compiler and NOT copied (not ours): $(LC_ALL=C sort -u "$sys" | wc -l)"
	echo
	echo "files and their SHA-256:"
	( cd "$dest" && find . -type f | LC_ALL=C sort | while IFS= read -r f; do printf '  %s  %s\n' "$(sha256sum < "$f" | cut -d' ' -f1)" "${f#./}"; done )
	echo
	echo "system headers not copied:"
	LC_ALL=C sort -u "$sys" | sed 's/^/  /'
} > "$out/SCAN-SET.txt"
echo "scan set made in $out: $units objects; $(find "$dest" -type f | wc -l) files"
