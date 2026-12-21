#!/usr/bin/env bash
# pack-linux-package-test.sh: the test of tools/pack-linux-package.sh, which makes the release's Linux .tar.gz so that the same folder gives the same bytes on any day, in any order, on any machine
# (the Windows zip's own rebuild check has its twin here). It makes folders of its own under the temporary folder and deletes them after: the same files made in two orders at two times pack to
# the same SHA-256; every entry has user and group 0/0 and the given time; the program keeps its execute bit; no entry is writable by group or others; one top folder; and it REFUSES a folder holding a
# link or a name with a letter outside A-Z a-z 0-9 . _ - or no time. Run it from anywhere: bash tools/pack-linux-package-test.sh. Gives back 0 when every check passed. Written 2026-12-20 for AVP_OpenInteng, and taken into AvPx 2026-12-21 for the AvP port's Linux package.
set -u
HERE=$(cd "$(dirname "$0")" && pwd)
PACK="$HERE/pack-linux-package.sh"
failed=0
ok() { echo "  ok  $1"; }
bad() { echo "  FAILED  $1"; failed=$((failed + 1)); }
work=$(mktemp -d "${TMPDIR:-/tmp}/pack-linux-package-test.XXXXXX") || exit 2
trap 'rm -rf -- "$work"' EXIT
[ -f "$PACK" ] || { bad "tools/pack-linux-package.sh is not there"; echo "SOME CHECKS FAILED ($failed)"; exit 1; }

epoch=1766200000   # a fixed time (read back below in UTC, whatever this machine's zone is)
when=$(date -u -d "@$epoch" +'%Y-%m-%d %H:%M')
# the same package made twice, in another order, at another time, with other modes on the source files
mk_a() { mkdir -p "$1/licences"; printf 'program\n' > "$1/AvPx"; chmod 755 "$1/AvPx"; printf 'lib\n' > "$1/libopenal.so.1"; printf 'a\n' > "$1/License.txt"; printf 'b\n' > "$1/licences/README.txt"; }
mk_b() { mkdir -p "$1/licences"; printf 'b\n' > "$1/licences/README.txt"; printf 'a\n' > "$1/License.txt"; printf 'lib\n' > "$1/libopenal.so.1"; chmod 664 "$1/libopenal.so.1"; printf 'program\n' > "$1/AvPx"; chmod 775 "$1/AvPx"; touch -d '2020-01-01' "$1/License.txt"; }
mk_a "$work/one"; sleep 1; mk_b "$work/two"
bash "$PACK" "$work/one" "$work/one.tar.gz" AvPx "$epoch" > /dev/null 2>&1; code1=$?
bash "$PACK" "$work/two" "$work/two.tar.gz" AvPx "$epoch" > /dev/null 2>&1; code2=$?
[ "$code1" -eq 0 ] && [ "$code2" -eq 0 ] && ok "a package of the files is made (exit 0 twice)" || bad "the pack did not run: exit $code1 and $code2"
[ -f "$work/one.tar.gz" ] && [ "$(sha256sum < "$work/one.tar.gz")" = "$(sha256sum < "$work/two.tar.gz")" ] && ok "the same files made in another order, at another time, with other source modes: the SAME SHA-256" || bad "the two archives differ"

list=$(TZ=UTC LC_ALL=C tar --list --verbose --gzip --file="$work/one.tar.gz" 2>&1)
[ "$(printf '%s\n' "$list" | grep -c ' 0/0 ')" -eq "$(printf '%s\n' "$list" | wc -l)" ] && ok "every entry has user and group 0/0" || bad "an entry has another user or group: $(printf '%s' "$list" | head -n 2 | tr '\n' ' ')"
[ "$(printf '%s\n' "$list" | grep -c "$when")" -eq "$(printf '%s\n' "$list" | wc -l)" ] && ok "every entry has the given time ($when UTC)" || bad "an entry has another time"
printf '%s\n' "$list" | grep -q '^-rwxr-xr-x .* AvPx/AvPx$' && ok "the program is rwxr-xr-x" || bad "the program's mode is not rwxr-xr-x"
printf '%s\n' "$list" | grep -q '^-rw-r--r-- .* AvPx/libopenal.so.1$' && ok "the library is rw-r--r-- whatever its source mode was" || bad "the library's mode is not rw-r--r--"
[ "$(printf '%s\n' "$list" | awk '{print $NF}' | grep -vc '^AvPx')" -eq 0 ] && ok "every name is under the one top folder AvPx" || bad "a name is outside the top folder"
[ "$(printf '%s\n' "$list" | awk '{print $NF}' | LC_ALL=C sort | tr '\n' ' ')" = "$(printf '%s\n' "$list" | awk '{print $NF}' | tr '\n' ' ')" ] && ok "the entries are in sorted order" || bad "the entries are not sorted"
# gzip -n: no name or time in the header (bytes 4 to 8 are the time, 0 when -n)
[ "$(head -c 8 "$work/one.tar.gz" | tail -c 4 | od -An -tx1 | tr -d ' \n')" = "00000000" ] && ok "the gzip header holds no time or name" || bad "the gzip header holds a time"
# the packed archive passes the safe unpack
if bash "$HERE/check-tar-package.sh" "$work/one.tar.gz" "$work/unpacked" > /dev/null 2>&1; then ok "the archive passes tools/check-tar-package.sh (the scan job's way in)"; else bad "the archive does not pass check-tar-package.sh"; fi

# refusals
mk_a "$work/l"; ln -s AvPx "$work/l/link"
bash "$PACK" "$work/l" "$work/l.tar.gz" AvPx "$epoch" > /dev/null 2>&1 && bad "a folder with a symbolic link was packed" || ok "a folder with a symbolic link is refused"
mk_a "$work/s"; printf 'x\n' > "$work/s/two words.txt"
bash "$PACK" "$work/s" "$work/s.tar.gz" AvPx "$epoch" > /dev/null 2>&1 && bad "a name with a space was packed" || ok "a name with a space is refused"
mk_a "$work/n"
bash "$PACK" "$work/n" "$work/n.tar.gz" AvPx "" > /dev/null 2>&1 && bad "a pack with no time was made" || ok "no time given: refused (the archive's time is never the clock's)"
bash "$PACK" "$work/n" "$work/n.tar.gz" "bad top" "$epoch" > /dev/null 2>&1 && bad "a top folder with a space was used" || ok "a top folder name with a space is refused"
mk_a "$work/o"; bash "$PACK" "$work/o" "$work/o.tar.gz" AvPx "$epoch" > /dev/null 2>&1; bash "$PACK" "$work/o" "$work/o.tar.gz" AvPx "$epoch" > /dev/null 2>&1 && bad "an archive that is there was written over" || ok "an archive that is there already is not written over"

# ---- a tar that fails must stop the pack: the pipe is tar | gzip, and without pipefail only gzip's answer counted, so a file tar could not put in the archive (ustar holds a name part of at
# most 100 letters) was left out and the tool still said "made". The package must not be made, and no half archive left behind.
mk_a "$work/long"; longname=$(printf 'a%.0s' $(seq 1 120)); printf 'x\n' > "$work/long/$longname.txt"
said=$(bash "$PACK" "$work/long" "$work/long.tar.gz" AvPx "$epoch" 2>&1); code=$?
if [ "$code" -ne 0 ] && ! printf '%s' "$said" | grep -q '^made ' && [ ! -e "$work/long.tar.gz" ]; then ok "a file tar cannot put in the archive (a name part of 120 letters): refused, not made, no half archive left"; else bad "a file tar could not hold: exit $code, archive there: $([ -e "$work/long.tar.gz" ] && echo yes || echo no), said: $(printf '%s' "$said" | head -n 2 | tr '\n' ' ')"; fi
printf '%s' "$said" | grep -qi "tar" && ok "the words name tar as the one that failed" || bad "the words do not say tar failed: $(printf '%s' "$said" | head -n 2 | tr '\n' ' ')"

# ---- the header promises every mode is rw-r--r-- or rwxr-xr-x: a source file with setuid, setgid or the sticky bit must not carry it into the archive (tar's --mode only added and removed
# the bits it was told to)
mk_a "$work/sx"; chmod 6755 "$work/sx/AvPx"; chmod 1644 "$work/sx/License.txt"
bash "$PACK" "$work/sx" "$work/sx.tar.gz" AvPx "$epoch" > /dev/null 2>&1
sxlist=$(LC_ALL=C tar --list --verbose --gzip --file="$work/sx.tar.gz" 2>&1)
printf '%s\n' "$sxlist" | grep -q '^-rwxr-xr-x .* AvPx/AvPx$' && printf '%s\n' "$sxlist" | grep -q '^-rw-r--r-- .* AvPx/License.txt$' && ok "a program with setuid and setgid, and a file with the sticky bit, are packed as rwxr-xr-x and rw-r--r--" || bad "a special bit went into the archive: $(printf '%s' "$sxlist" | grep 'AvPx\|License' | tr '\n' ' ')"

if [ "$failed" -ne 0 ]; then echo "SOME CHECKS FAILED ($failed)"; exit 1; fi
echo "All checks passed"
exit 0
