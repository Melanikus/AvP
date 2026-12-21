#!/usr/bin/env bash
# check-elf-hardening.sh: reads a built Linux PROGRAM and refuses it unless it really has the hardening the release asks for. Written 2026-12-20 for AVP_OpenInteng, and taken into AvPx 2026-12-21 for the AvP port's Linux package.
#
#   bash tools/check-elf-hardening.sh <program>
#   bash tools/check-elf-hardening.sh --library <shared library>     (the package's libopenal.so.1)
#
# What is read, by what is IN the file (Tao 1; nothing the build says about itself is trusted): (1) a position-independent executable (the file's type is DYN and it has an interpreter: a shared
# library is DYN without one); (2) full RELRO: a GNU_RELRO segment AND immediate binding (BIND_NOW in the dynamic flags): RELRO alone leaves the function table writable until it is used;
# (3) a stack that is not executable: a GNU_STACK segment whose flags have no E; (4) the stack protector: the program imports __stack_chk_fail; (5) fortified library calls: it imports at least one
# __..._chk function (__memcpy_chk, __strcpy_chk ...). The flags that make them are set by CMakeLists.txt (the same family as FFmpeg's hardened toolchain: -D_FORTIFY_SOURCE=3 here, a stack
# protector, -Wl,-z,relro,-z,now), so that no runner's default decides; this reads the result. Gives back 0, or 1 and says what is missing (all of it at once); 2 when it is not used right.
# WITH --library the same reading is made of a SHARED LIBRARY, except the first test: a library is not a program, so instead of (1) it is a shared object (type DYN) with NO interpreter, and has no text
# relocation (TEXTREL: code that has to be rewritten when it is loaded is not position-independent). RELRO with BIND_NOW, a stack without E, the stack protector and fortified calls are asked of it as of a program.
# The test is tools/check-elf-hardening-test.sh.
set -u
mode=program
if [ "${1:-}" = "--library" ]; then mode=library; shift; fi
prog=${1:-}
[ -n "$prog" ] && [ $# -eq 1 ] || { echo "usage: check-elf-hardening.sh <program>   or   check-elf-hardening.sh --library <shared library>" >&2; exit 2; }
what=program; [ "$mode" = library ] && what=library
refuse() { echo "refused: $1" >&2; exit 1; }
[ -f "$prog" ] || refuse "no file at that place"
header=$(LC_ALL=C readelf -h -W -- "$prog" 2>/dev/null) || refuse "this is not an ELF file readelf can read"
printf '%s\n' "$header" | grep -q 'Class: *ELF64' || refuse "the $what is not 64-bit (not ELF64)"
segments=$(LC_ALL=C readelf -l -W -- "$prog" 2>/dev/null) || refuse "readelf could not read the program headers"
dynamic=$(LC_ALL=C readelf -d -W -- "$prog" 2>/dev/null) || dynamic=""
symbols=$(LC_ALL=C readelf --dyn-syms -W -- "$prog" 2>/dev/null) || symbols=""
missing=""
if [ "$mode" = library ]; then
	if ! printf '%s\n' "$header" | grep -q 'Type: *DYN' || printf '%s\n' "$segments" | grep -q 'INTERP'; then
		missing="$missing not a shared library (type DYN with no interpreter);"
	fi
	printf '%s\n' "$dynamic" | grep -q 'TEXTREL' && missing="$missing text relocations (TEXTREL), so its code is not position-independent;"
elif ! printf '%s\n' "$header" | grep -q 'Type: *DYN' || ! printf '%s\n' "$segments" | grep -q 'INTERP'; then
	missing="$missing not a position-independent executable (type DYN with an interpreter);"
fi
printf '%s\n' "$segments" | grep -q 'GNU_RELRO' || missing="$missing no RELRO segment (GNU_RELRO);"
printf '%s\n' "$dynamic" | grep -Eq '\((FLAGS|FLAGS_1)\).*(BIND_NOW|NOW)' || missing="$missing no immediate binding (BIND_NOW), so RELRO is not full;"
stackline=$(printf '%s\n' "$segments" | grep 'GNU_STACK' | head -n 1)
if [ -z "$stackline" ]; then missing="$missing no GNU_STACK segment, so the stack may be executable;"
elif printf '%s\n' "$stackline" | grep -Eq ' RWE | R E | RWE$'; then missing="$missing the stack is executable (GNU_STACK has E);"; fi
printf '%s\n' "$symbols" | grep -q '__stack_chk_fail' || missing="$missing no stack protector (__stack_chk_fail is not imported);"
printf '%s\n' "$symbols" | grep -Eq ' __[A-Za-z0-9_]+_chk(@| |$)' || missing="$missing no fortified library call (no __..._chk function is imported);"
[ -z "$missing" ] || refuse "the $what lacks:$missing"
if [ "$mode" = library ]; then
	echo "checked: $(basename -- "$prog") is a shared library with full RELRO, a non-executable stack, the stack protector and fortified calls"
else
	echo "checked: $(basename -- "$prog") is a position-independent executable with full RELRO, a non-executable stack, the stack protector and fortified calls"
fi
exit 0
