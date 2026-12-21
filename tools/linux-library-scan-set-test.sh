#!/usr/bin/env bash
# linux-library-scan-set-test.sh: tests tools/linux-library-scan-set.sh with a STAND-IN ninja that prints a record of what the compiler read, over a made-up source folder and build folder. Written 2026-12-21 for the AvP port.
# A good build (the positive control: its files come out, as patched, in the folders the scan reads), and one row for each refusal: no Linux backend in the record, the macOS code still in almalloc.cpp, a stale
# record, a name that is not plain, a name that leaves the folder, a file that is a link, a file that is not there, an out folder that is there, no record at all, a version that is not plain.
#   bash tools/linux-library-scan-set-test.sh
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
tool=$here/linux-library-scan-set.sh
t=$(mktemp -d); trap 'rm -rf -- "$t"' EXIT
fails=0
ok() { echo "ok:   $1"; }
bad() { echo "FAIL: $1" >&2; fails=$((fails + 1)); }
# the stand-in: prints $T/record (the case's own text) whatever it is asked
cat > "$t/ninja" <<'N'
#!/usr/bin/env bash
[ -n "${FAKE_NO_RECORD:-}" ] && { echo "ninja: error: loading 'build.ninja': No such file" >&2; exit 1; }
cat "$FAKE_RECORD"
N
chmod +x "$t/ninja"
make_tree() {   # <name>: a third_party folder with a source folder and a build folder
	local d=$t/$1
	mkdir -p "$d/openal-soft-src/alc/backends" "$d/openal-soft-src/common" "$d/openal-soft-src/core" "$d/openal-soft-src/include/AL" "$d/openal-soft-build"
	printf 'int alsa;\n' > "$d/openal-soft-src/alc/backends/alsa.cpp"
	printf '// Modified\n#include "almalloc.h"\n' > "$d/openal-soft-src/common/almalloc.cpp"
	printf 'int mixer;\n' > "$d/openal-soft-src/core/mixer.cpp"
	printf 'int h;\n' > "$d/openal-soft-src/include/AL/al.h"
	printf 'rule x\n' > "$d/openal-soft-build/build.ninja"
	printf '#define HAVE 1\n' > "$d/openal-soft-build/config.h"
	echo "$d"
}
good_record() {   # <third folder>
	cat <<R
CMakeFiles/openal.dir/alc/backends/alsa.cpp.o: #deps 3, deps mtime 1 (VALID)
    ../openal-soft-src/alc/backends/alsa.cpp
    ../openal-soft-src/include/AL/al.h
    /usr/include/stdio.h

CMakeFiles/openal.dir/common/almalloc.cpp.o: #deps 1, deps mtime 1 (VALID)
    $1/openal-soft-src/common/almalloc.cpp

CMakeFiles/openal.dir/core/mixer.cpp.o: #deps 3, deps mtime 1 (VALID)
    ../openal-soft-src/core/mixer.cpp
    config.h
    /usr/include/c++/13/vector

R
}
run() {   # <name> <expect: pass | words> <record text> [VAR=value ...]
	local name=$1 want=$2 record=$3; shift 3
	local d out rc=0
	d=$(make_tree "$name")
	printf '%s' "$record" > "$t/$name.record"
	out=$(env NINJA="$t/ninja" FAKE_RECORD="$t/$name.record" "$@" bash "$tool" "$d" "$t/$name-out" 1.25.2 2>&1) || rc=$?
	LAST_DIR=$d; LAST_OUT=$t/$name-out
	if [ "$want" = pass ]; then [ "$rc" -eq 0 ] && ok "$name" || bad "$name (exit $rc): $out"
	else if [ "$rc" -ne 0 ] && printf '%s' "$out" | grep -qF -- "$want"; then ok "$name"; else bad "$name (exit $rc, wanted '$want'): $out"; fi; fi
}
d=$t/good; run good pass "$(good_record "$t/good")"
set_dir=$LAST_OUT/openal-soft/1.25.2.linux
[ -f "$set_dir/alc/backends/alsa.cpp" ] && [ -f "$set_dir/core/mixer.cpp" ] && [ -f "$set_dir/include/AL/al.h" ] && ok "the Linux backend and the other compiled files are in the set" || bad "the set misses a compiled file"
[ -f "$set_dir/_generated/config.h" ] && ok "a file the build wrote goes to _generated" || bad "config.h is not in _generated"
[ ! -e "$set_dir/stdio.h" ] && grep -q '/usr/include/stdio.h' "$LAST_OUT/SCAN-SET.txt" && ok "a system header is named, not copied" || bad "a system header was copied, or is not named"
cmp -s "$set_dir/alc/backends/alsa.cpp" "$t/good/openal-soft-src/alc/backends/alsa.cpp" && ok "a file is copied byte for byte" || bad "a copied file differs"
run no-linux-backend "alc/backends/alsa.cpp is not in the set" "CMakeFiles/o.o: #deps 1, deps mtime 1 (VALID)
    ../openal-soft-src/core/mixer.cpp

"
d=$(make_tree macos-code-left); printf 'CMakeFiles/o.o: #deps 2, deps mtime 1 (VALID)\n    ../openal-soft-src/alc/backends/alsa.cpp\n    ../openal-soft-src/common/almalloc.cpp\n\n' > "$t/macos-code-left.record"
printf '#include "almalloc.h"\n#if defined(__APPLE__)\n#endif\n' > "$t/macos-code-left/openal-soft-src/common/almalloc.cpp"
rc=0; out=$(env NINJA="$t/ninja" FAKE_RECORD="$t/macos-code-left.record" bash "$tool" "$t/macos-code-left" "$t/macos-code-left-out2" 1.25.2 2>&1) || rc=$?
[ "$rc" -ne 0 ] && printf '%s' "$out" | grep -qF "still holds the macOS code" && ok "macos-code-left (the file really holds it)" || bad "the macOS code left in almalloc.cpp was accepted (exit $rc): $out"
run stale-record "stale" "CMakeFiles/o.o: #deps 1, deps mtime 1 (STALE)
    ../openal-soft-src/alc/backends/alsa.cpp

"
run name-not-plain "is not plain" "CMakeFiles/o.o: #deps 1, deps mtime 1 (VALID)
    ../openal-soft-src/alc/backends/alsa.cpp
    ../openal-soft-src/core/a b.cpp

"
mkdir -p "$t/outside"; echo x > "$t/outside/leak.h"
run leaves-the-folders "the record names" "CMakeFiles/o.o: #deps 1, deps mtime 1 (VALID)
    ../openal-soft-src/alc/backends/alsa.cpp
    ../../nothing-here.h

"
d=$(make_tree link-case); ln -s "$t/outside/leak.h" "$d/openal-soft-src/core/linked.h"
printf 'CMakeFiles/o.o: #deps 2, deps mtime 1 (VALID)\n    ../openal-soft-src/alc/backends/alsa.cpp\n    ../openal-soft-src/core/linked.h\n\n' > "$t/link-case.record"
rc=0; out=$(env NINJA="$t/ninja" FAKE_RECORD="$t/link-case.record" bash "$tool" "$d" "$t/link-case-out" 1.25.2 2>&1) || rc=$?
[ "$rc" -ne 0 ] && printf '%s' "$out" | grep -qF "not a plain file" && ok "a file that is a link is refused" || bad "a link was copied (exit $rc): $out"
# a name outside the folders that reaches a file of the source through a link on the way (a folder link elsewhere pointing into the source)
d=$(make_tree viaLink); mkdir -p "$t/elsewhere"; ln -s "$d/openal-soft-src/core" "$t/elsewhere/in"
printf 'CMakeFiles/o.o: #deps 2, deps mtime 1 (VALID)\n    ../openal-soft-src/alc/backends/alsa.cpp\n    %s/elsewhere/in/mixer.cpp\n\n' "$t" > "$t/viaLink.record"
rc=0; out=$(env NINJA="$t/ninja" FAKE_RECORD="$t/viaLink.record" bash "$tool" "$d" "$t/viaLink-out" 1.25.2 2>&1) || rc=$?
[ "$rc" -ne 0 ] && printf '%s' "$out" | grep -qF "through a link" && ok "a name outside the folders that reaches the source through a link is refused, not taken for a system header" || bad "a name reaching the source through a link was accepted (exit $rc): $out"
d=$(make_tree there); mkdir -p "$t/there-out"; printf 'CMakeFiles/o.o: #deps 1, deps mtime 1 (VALID)\n    ../openal-soft-src/alc/backends/alsa.cpp\n\n' > "$t/there.record"
rc=0; out=$(env NINJA="$t/ninja" FAKE_RECORD="$t/there.record" bash "$tool" "$d" "$t/there-out" 1.25.2 2>&1) || rc=$?
[ "$rc" -ne 0 ] && printf '%s' "$out" | grep -qF "is there already" && ok "an out folder that is there is refused" || bad "an existing out folder was accepted (exit $rc): $out"
run no-record "ninja could not read" "" FAKE_NO_RECORD=1
run empty-record "no record of what the compiler read" "nothing here
"
d=$(make_tree badver); printf 'x' > "$t/badver.record"; rc=0; out=$(env NINJA="$t/ninja" FAKE_RECORD="$t/badver.record" bash "$tool" "$d" "$t/badver-out" '1.25.2; rm' 2>&1) || rc=$?
[ "$rc" -ne 0 ] && printf '%s' "$out" | grep -qF "is not plain" && ok "a version that is not plain is refused" || bad "a bad version was accepted (exit $rc): $out"
if [ "$fails" -ne 0 ]; then echo "linux-library-scan-set-test: $fails FAILED" >&2; exit 1; fi
echo "linux-library-scan-set-test: all passed"
