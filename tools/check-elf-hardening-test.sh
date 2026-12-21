#!/usr/bin/env bash
# check-elf-hardening-test.sh: the test of tools/check-elf-hardening.sh, which reads a built Linux PROGRAM and says whether it really has the hardening the release asks for (Tao 1): a
# position-independent executable, full RELRO (a GNU_RELRO segment AND immediate binding), a stack that is not executable, the stack protector, and fortified library calls. It makes small
# programs with the runner's gcc, in a new folder under the temporary folder, and deletes them after: a good one, and one built without each of the five, a plain text file, a library
# (not a program), and a name that is not there. Run it from anywhere: bash tools/check-elf-hardening-test.sh. It gives back 0 when every check passed. Written 2026-12-20 for AVP_OpenInteng, and taken into AvPx 2026-12-21 for the AvP port's Linux package.
set -u
HERE=$(cd "$(dirname "$0")" && pwd)
CHECK="$HERE/check-elf-hardening.sh"
failed=0
ok() { echo "  ok  $1"; }
bad() { echo "  FAILED  $1"; failed=$((failed + 1)); }
work=$(mktemp -d "${TMPDIR:-/tmp}/check-elf-hardening-test.XXXXXX") || exit 2
trap 'rm -rf -- "$work"' EXIT
[ -f "$CHECK" ] || { bad "tools/check-elf-hardening.sh is not there"; echo "SOME CHECKS FAILED ($failed)"; exit 1; }
command -v gcc > /dev/null || { bad "gcc is not here, so the test cannot make a program"; echo "SOME CHECKS FAILED ($failed)"; exit 1; }

# a program that copies a string into a buffer of known size (so a fortified build calls __strcpy_chk) and has an array that the stack protector guards
cat > "$work/p.c" <<'C'
#include <stdio.h>
#include <string.h>
int main(int argc, char **argv)
{
	char buffer[64];
	strcpy(buffer, argc > 1 ? argv[1] : "none");
	printf("%s\n", buffer);
	return 0;
}
C
GOOD="-O2 -fPIE -pie -fstack-protector-all -U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=2 -Wl,-z,relro,-z,now -Wl,-z,noexecstack"
mk() { local name=$1; shift; gcc "$@" -o "$work/$name" "$work/p.c" 2> "$work/gcc.err" || { bad "gcc could not make $name: $(head -n 2 "$work/gcc.err" | tr '\n' ' ')"; return 1; }; }
says() { # says WHAT WANT WORDS ARGS...
	local what=$1 want=$2 words=$3; shift 3
	local said code
	said=$(bash "$CHECK" "$@" 2>&1); code=$?
	if [ "$code" -eq "$want" ] && { [ -z "$words" ] || printf '%s' "$said" | grep -qi -- "$words"; }; then ok "$what"
	else bad "$what: exit $code (wanted $want), said: $(printf '%s' "$said" | head -n 2 | tr '\n' ' ')"; fi
}

mk good $GOOD && says "a program with all five: passes" 0 "" "$work/good"
mk nopie -O2 -fno-pie -no-pie -fstack-protector-all -U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=2 -Wl,-z,relro,-z,now -Wl,-z,noexecstack && says "not position-independent: refused" 1 "position-independent" "$work/nopie"
mk norelro -O2 -fPIE -pie -fstack-protector-all -U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=2 -Wl,-z,norelro -Wl,-z,now -Wl,-z,noexecstack && says "no RELRO segment: refused" 1 "relro" "$work/norelro"
mk lazy -O2 -fPIE -pie -fstack-protector-all -U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=2 -Wl,-z,relro,-z,lazy -Wl,-z,noexecstack && says "lazy binding (RELRO but not BIND_NOW): refused" 1 "now\|bind" "$work/lazy"
mk execstack -O2 -fPIE -pie -fstack-protector-all -U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=2 -Wl,-z,relro,-z,now -Wl,-z,execstack && says "an executable stack: refused" 1 "stack is executable\|executable" "$work/execstack"
mk nossp -O2 -fPIE -pie -fno-stack-protector -U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=2 -Wl,-z,relro,-z,now -Wl,-z,noexecstack && says "no stack protector: refused" 1 "stack protector" "$work/nossp"
mk nofortify -O2 -fPIE -pie -fstack-protector-all -U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=0 -Wl,-z,relro,-z,now -Wl,-z,noexecstack && says "no fortified calls: refused" 1 "fortif" "$work/nofortify"
printf 'this is not a program\n' > "$work/text"
says "a plain text file: refused" 1 "elf" "$work/text"
printf 'int half(int x) { return x / 2; }\n' > "$work/l.c"; gcc -shared -fPIC -o "$work/libx.so" "$work/l.c" 2> /dev/null
says "a shared library (not a program): refused" 1 "program\|interpreter\|position" "$work/libx.so"
says "a name that is not there: refused" 1 "no file" "$work/nothere"
says "no arguments: says how it is used, exit 2" 2 "usage"

if [ "$failed" -ne 0 ]; then echo "SOME CHECKS FAILED ($failed)"; exit 1; fi
echo "All checks passed"
exit 0
