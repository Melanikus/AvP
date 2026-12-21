#!/usr/bin/env bash
# check-shipped-library.sh: says what a shared library that the release ships IS, by what is in it, and refuses it when it is not what was meant. Written 2026-12-20 for AVP_OpenInteng, and taken into AvPx 2026-12-21 for the AvP port's Linux package.
#
#   bash tools/check-shipped-library.sh <library> <soname> "<the libraries it may ask for, as a list of words>"
#
# The release's Linux job does this for the program (the game: 64-bit, a run path of $ORIGIN alone, a list of libraries asked for that must be exactly the list). The library that goes in
# the package beside it gets the same here (Tao 3: nothing a build left in it is trusted): a 64-bit shared object; the soname given (the name the program asks for); NO run path at all, so a
# folder of the runner's can never be searched by a program that loads it; and the libraries it asks for are exactly the list given, in any order. A link is read through to the file it points at
# (the build's name for the library is a link to the versioned file). Gives back 0, or 1 and says why; 2 when it is not used right. The test is tools/check-shipped-library-test.sh.
set -u
lib=${1:-}; soname=${2:-}; allowed=${3:-}
[ -n "$lib" ] && [ -n "$soname" ] && [ -n "$allowed" ] || { echo "usage: check-shipped-library.sh <library> <soname> \"<the libraries it may ask for>\"" >&2; exit 2; }
refuse() { echo "refused: $1" >&2; exit 1; }
real=$(readlink -f -- "$lib" 2>/dev/null) || refuse "no file at that place"
[ -f "$real" ] || refuse "no file at that place (a library is a regular file, or a link to one)"
header=$(LC_ALL=C readelf -h -- "$real" 2>/dev/null) || refuse "this is not an ELF file readelf can read"
printf '%s\n' "$header" | grep -q 'Class: *ELF64' || refuse "the library is not 64-bit (readelf's class is not ELF64)"
printf '%s\n' "$header" | grep -q 'Type: *DYN' || refuse "the library is not a shared object (readelf's type is not DYN)"
dynamic=$(LC_ALL=C readelf -d -- "$real" 2>/dev/null) || refuse "the library has no dynamic section"
have=$(printf '%s\n' "$dynamic" | sed -n 's/.*(SONAME).*\[\(.*\)\]/\1/p')
[ "$have" = "$soname" ] || refuse "the library's soname is '$have', not '$soname'"
runpath=$(printf '%s\n' "$dynamic" | sed -n 's/.*(\(RUNPATH\|RPATH\)).*\[\(.*\)\]/\2/p')
[ -z "$runpath" ] || refuse "the library has a run path ('$runpath'): none is allowed, so no folder of the build machine is ever searched"
needed=$(printf '%s\n' "$dynamic" | sed -n 's/.*(NEEDED).*\[\(.*\)\]/\1/p' | LC_ALL=C sort | tr '\n' ' ')
want=$(printf '%s\n' $allowed | LC_ALL=C sort | tr '\n' ' ')
[ "$needed" = "$want" ] || refuse "the library asks for: $needed, and the list says: $want"
echo "checked: $(basename -- "$lib") is a 64-bit shared object, soname $soname, no run path, and asks for $needed"
exit 0
