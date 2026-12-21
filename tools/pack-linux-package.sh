#!/usr/bin/env bash
# pack-linux-package.sh: makes the release's Linux .tar.gz from a folder, the same bytes for the same files on any day. Written 2026-12-20 for AVP_OpenInteng, and taken into AvPx 2026-12-21 for the AvP port's Linux package.
#
#   bash tools/pack-linux-package.sh <folder> <archive.tar.gz> <top folder's name> <time: seconds since 1970>
#
# The folder's files go into the archive under ONE top folder (so unpacking never scatters files in the place the player is in). What makes it the same bytes every time: the names are
# sorted, every entry has user and group 0 (numeric), every entry has the given time (the commit's, never the clock's), the mode of each is rw-r--r-- (rwxr-xr-x when the source file has an
# execute bit; a folder rwxr-xr-x; never a setuid, setgid or sticky bit), the format is ustar, and gzip is told to put no name and no time in its header (-n). It REFUSES a folder holding anything but files and folders,
# a name with a letter outside A-Z a-z 0-9 . _ - , a top folder named with one, no time, and an archive that is there already (nothing is written over).
# The test is tools/pack-linux-package-test.sh.
set -eu
src=${1:-}; out=${2:-}; top=${3:-}; epoch=${4:-}
refuse() { echo "refused: $1" >&2; exit 1; }
[ -n "$src" ] && [ -n "$out" ] && [ -n "$top" ] || { echo "usage: pack-linux-package.sh <folder> <archive.tar.gz> <top folder's name> <time>" >&2; exit 2; }
[ -d "$src" ] || refuse "no folder at that place"
[[ "$epoch" =~ ^[0-9]{9,11}$ ]] || refuse "the time is a number of seconds since 1970 (the commit's), never the clock's"
[[ "$top" =~ ^[A-Za-z0-9._-]+$ ]] || refuse "the top folder's name has a letter outside A-Z a-z 0-9 . _ -"
[ ! -e "$out" ] || refuse "the archive is there already: nothing is written over"
other=$(find "$src" ! -type f ! -type d -print -quit)
[ -z "$other" ] || refuse "the folder holds something that is not a file or a folder (a link, a pipe, a device)"
badname=$(cd "$src" && find . -mindepth 1 | LC_ALL=C grep -v -E '^[A-Za-z0-9._/-]+$' | head -n 1 || true)
[ -z "$badname" ] || refuse "a name has a letter outside A-Z a-z 0-9 . _ - /"
[ -n "$(find "$src" -type f -print -quit)" ] || refuse "the folder holds no file"
# tar takes the source's modes through --mode: group and others lose write, everybody can read, the user can read and write, setuid, setgid and the sticky bit are taken off (a-st); execute stays where the source had it
# tar | gzip: with `set -eu` alone only gzip's answer would count, and a file tar could not put in the archive (ustar holds a name part of at most 100 letters, a path of 255, a file of
# 8 GiB) would be left out while the tool said "made". So the answer of EACH is read (PIPESTATUS), and a failed pack takes its half archive away.
set +e   # the answers of both are read below, whatever they are
LC_ALL=C tar --create --file=- --directory="$src" --sort=name --format=ustar --numeric-owner --owner=0 --group=0 --mtime="@$epoch" --mode='u+rw,go+r,go-w,a-st' --transform="s,^\.,$top," . | gzip -n -9 > "$out"
codes=("${PIPESTATUS[@]}")
set -e
if [ "${codes[0]}" -ne 0 ] || [ "${codes[1]}" -ne 0 ]; then
	rm -f -- "$out"
	refuse "tar or gzip failed (tar $([ "${codes[0]}" -eq 0 ] && echo ok || echo failed), gzip $([ "${codes[1]}" -eq 0 ] && echo ok || echo failed)): a file may not be in the archive, so no package was made"
fi
test -s "$out"
echo "made $out ($(stat -c %s "$out") bytes, sha256 $(sha256sum < "$out" | cut -d' ' -f1))"
