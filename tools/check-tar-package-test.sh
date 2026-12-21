#!/usr/bin/env bash
# check-tar-package-test.sh: the test of tools/check-tar-package.sh, which opens a release's .tar.gz safely (Tao 3: the archive is what came out of another job, so it is read as hostile
# input: nothing is extracted before its whole list is checked). It makes archives of its own in a new folder under the temporary folder, and deletes them after: a good one, and one
# archive for each way an archive can go wrong (a name that starts with / or holds .., a symbolic link, a hard link, a pipe, a device, a name with a space or a newline or a letter outside
# A-Z a-z 0-9 . _ -, two top folders, a file at the top with no folder, the same name twice, too many files, too much size).
# Run it from anywhere: bash tools/check-tar-package-test.sh. It gives back 0 when every check passed. Written 2026-12-20 for AVP_OpenInteng, and taken into AvPx 2026-12-21 for the AvP port's Linux package.
set -u
HERE=$(cd "$(dirname "$0")" && pwd)
CHECK="$HERE/check-tar-package.sh"
failed=0
ok() { echo "  ok  $1"; }
bad() { echo "  FAILED  $1"; failed=$((failed + 1)); }
work=$(mktemp -d "${TMPDIR:-/tmp}/check-tar-package-test.XXXXXX") || exit 2
trap 'rm -rf -- "$work"' EXIT

[ -f "$CHECK" ] || { bad "tools/check-tar-package.sh is not there"; echo "SOME CHECKS FAILED ($failed)"; exit 1; }

# a good package: one top folder, a program, a library, a licence in a folder
mk_good() {
	local d=$1
	mkdir -p "$d/top/licences"
	printf 'program\n' > "$d/top/AvPx"; chmod 755 "$d/top/AvPx"
	printf 'library\n' > "$d/top/libopenal.so.1"
	printf 'licence\n' > "$d/top/licences/README.txt"
	printf 'licence two\n' > "$d/top/License.txt"
}
# refuses NAME ARCHIVE WORDS: the check must refuse the archive, say WORDS, and extract nothing
refuses() {
	local what=$1 archive=$2 words=$3 dest="$work/dest-$RANDOM"
	local said code
	said=$(bash "$CHECK" "$archive" "$dest" 2>&1); code=$?
	if [ "$code" -ne 0 ] && printf '%s' "$said" | grep -qi -- "$words" && [ ! -e "$dest" ]; then ok "$what: refused ($words), nothing extracted"
	else bad "$what: exit $code, said: $(printf '%s' "$said" | head -n 2 | tr '\n' ' ')"; fi
}

# the good one passes and extracts exactly its files
mk_good "$work/g"
tar --create --gzip --file="$work/good.tar.gz" --directory="$work/g" top
dest="$work/dest-good"
if said=$(bash "$CHECK" "$work/good.tar.gz" "$dest" 2>&1) && [ "$(find "$dest" -type f | wc -l)" -eq 4 ] && [ -z "$(find "$dest" ! -type f ! -type d)" ]; then ok "a good package passes and its 4 files are extracted, files and folders only"
else bad "a good package: $(printf '%s' "$said" | head -n 3 | tr '\n' ' ')"; fi

# a file with nothing in it (a package can hold one: an empty marker file): the archive passes, and the file is made, empty. The scan job opens the Linux package with this check, and a
# reader that took such a file for one with no data once stopped at it
mk_good "$work/e"; : > "$work/e/top/empty.txt"
tar --create --gzip --file="$work/empty.tar.gz" --directory="$work/e" top
if said=$(bash "$CHECK" "$work/empty.tar.gz" "$work/dest-empty" 2>&1) && [ -f "$work/dest-empty/top/empty.txt" ] && [ ! -s "$work/dest-empty/top/empty.txt" ] && [ "$(find "$work/dest-empty" -type f | wc -l)" -eq 5 ]; then ok "a package with an empty file in it passes, and the file is made empty"; else bad "a package with an empty file in it: said: $(printf '%s' "$said" | head -n 2 | tr '\n' ' ')"; fi
[ -x "$dest/top/AvPx" ] && ok "the program keeps its execute bit" || bad "the program lost its execute bit"
[ ! -e "$work/dest-good-2" ] && said=$(bash "$CHECK" "$work/good.tar.gz" "$dest" 2>&1) ; [ $? -ne 0 ] && ok "a destination that is there already is refused" || bad "a destination that is there already was taken"

# a name that starts with /
mk_good "$work/a"; (cd "$work/a" && tar --create --gzip -P --file="$work/absolute.tar.gz" --transform='s,^top/,/tmp/check-tar-evil-,' top)
refuses "a name starting with /" "$work/absolute.tar.gz" "absolute\|starts with /"
# a name with ..
mk_good "$work/b"; (cd "$work/b" && tar --create --gzip --file="$work/dotdot.tar.gz" --transform='s,^top/,top/../../,' top)
refuses "a name holding .." "$work/dotdot.tar.gz" "\.\."
# a symbolic link
mk_good "$work/c"; ln -s /etc/passwd "$work/c/top/link"; tar --create --gzip --file="$work/symlink.tar.gz" --directory="$work/c" top
refuses "a symbolic link" "$work/symlink.tar.gz" "link"
# a hard link
mk_good "$work/d"; ln "$work/d/top/License.txt" "$work/d/top/License-again.txt"; tar --create --gzip --file="$work/hardlink.tar.gz" --directory="$work/d" top
refuses "a hard link" "$work/hardlink.tar.gz" "link"
# a pipe
mk_good "$work/e"; mkfifo "$work/e/top/pipe"; tar --create --gzip --file="$work/pipe.tar.gz" --directory="$work/e" top
refuses "a pipe" "$work/pipe.tar.gz" "not a file or a folder\|pipe\|type"
# a name with a space
mk_good "$work/f"; printf 'x\n' > "$work/f/top/two words.txt"; tar --create --gzip --file="$work/space.tar.gz" --directory="$work/f" top
refuses "a name with a space" "$work/space.tar.gz" "letter"
# a name with a newline
mk_good "$work/g2"; printf 'x\n' > "$work/g2/top/$(printf 'new\nline.txt')"; tar --create --gzip --file="$work/newline.tar.gz" --directory="$work/g2" top
refuses "a name with a new line" "$work/newline.tar.gz" "letter\|line"
# a letter outside the allowed
mk_good "$work/h"; printf 'x\n' > "$work/h/top/caf$(printf '\xc3\xa9').txt"; tar --create --gzip --file="$work/accent.tar.gz" --directory="$work/h" top
refuses "a name with a letter outside A-Z a-z 0-9 . _ -" "$work/accent.tar.gz" "letter"
# two top folders
mk_good "$work/i"; mkdir "$work/i/other"; printf 'x\n' > "$work/i/other/x.txt"; tar --create --gzip --file="$work/two-tops.tar.gz" --directory="$work/i" top other
refuses "two top folders" "$work/two-tops.tar.gz" "top"
# a file at the top, with no folder
mk_good "$work/j"; printf 'x\n' > "$work/j/loose.txt"; tar --create --gzip --file="$work/loose.tar.gz" --directory="$work/j" top loose.txt
refuses "a file at the top with no folder" "$work/loose.tar.gz" "top"
# the same name twice
mk_good "$work/k"; tar --create --file="$work/dup.tar" --directory="$work/k" top; tar --append --file="$work/dup.tar" --directory="$work/k" top/License.txt; gzip -n -c "$work/dup.tar" > "$work/dup.tar.gz"
refuses "the same name twice" "$work/dup.tar.gz" "twice\|duplicate"
# too many files
mk_good "$work/l"; for n in $(seq 1 60); do printf 'x\n' > "$work/l/top/f$n.txt"; done; tar --create --gzip --file="$work/many.tar.gz" --directory="$work/l" top
said=$(bash "$CHECK" "$work/many.tar.gz" "$work/dest-many" --max-files 50 2>&1); code=$?
if [ "$code" -ne 0 ] && printf '%s' "$said" | grep -qi "files" && [ ! -e "$work/dest-many" ]; then ok "more files than the limit: refused, nothing extracted"; else bad "more files than the limit: exit $code"; fi
# too much size: a sparse file of 3 GiB compresses to almost nothing
mk_good "$work/m"; truncate -s 3G "$work/m/top/big.bin"; tar --create --sparse --gzip --file="$work/big.tar.gz" --directory="$work/m" top
said=$(bash "$CHECK" "$work/big.tar.gz" "$work/dest-big" --max-bytes 1000000000 2>&1); code=$?
if [ "$code" -ne 0 ] && printf '%s' "$said" | grep -qi "bytes\|size" && [ ! -e "$work/dest-big" ]; then ok "a bomb that is small packed and 3 GiB unpacked: refused by its listed size, nothing extracted"; else bad "a size bomb: exit $code, said: $(printf '%s' "$said" | head -n 2 | tr '\n' ' ')"; fi
# not an archive at all
printf 'this is no archive\n' > "$work/text.tar.gz"
refuses "a file that is no archive" "$work/text.tar.gz" "archive\|gzip\|not"

# ---- the byte sum must not wrap (Tao 3): tar itself will not make an archive whose list claims a member of 2^63 - 1 bytes, so the bytes are written here by hand. The archive is a few hundred
# bytes: the folder top/, a file top/a.txt of one byte, and a sparse file top/big.bin (the pax 1.0 sparse form) that claims the biggest size a file can have and holds nothing (all hole).
# `tar --list --verbose` gives that size as the member's size, which is what the check adds up. In bash's 64-bit arithmetic 1 + (2^63 - 1) wraps to a NEGATIVE number, and a negative sum is
# under every limit.
strsum() { local s=$1 i t=0 c; for ((i = 0; i < ${#s}; i++)); do printf -v c '%d' "'${s:i:1}"; t=$((t + c)); done; echo "$t"; }
zeros() { head -c "$1" /dev/zero; }
# tar_header NAME SIZE TYPE: one 512-byte ustar header on stdout (type 0 a file, 5 a folder, x a pax extended header)
tar_header() {
	local name=$1 size=$2 type=$3 mode=0000644 sizef sum sumf
	[ "$type" = 5 ] && mode=0000755
	printf -v sizef '%011o' "$size"
	sum=$(( $(strsum "$name") + $(strsum "$mode") + $(strsum 0000000) * 2 + $(strsum "$sizef") + $(strsum 00000000000) + 256 + $(strsum "$type") + $(strsum ustar) + $(strsum 00) ))
	printf -v sumf '%06o' "$sum"
	printf '%s' "$name"; zeros $((100 - ${#name}))
	printf '%s\0' "$mode"; printf '0000000\0'; printf '0000000\0'
	printf '%s\0' "$sizef"; printf '00000000000\0'
	printf '%s\0 ' "$sumf"
	printf '%s' "$type"; zeros 100
	printf 'ustar\0'; printf '00'; zeros 247
}
# a pax record is "<length> <keyword>=<value>\n", the length counting the whole record, its own digits too
pax_record() { local body=" $1=$2"$'\n' len; len=$(( ${#body} + 1 )); while [ $(( ${#len} + ${#body} )) -ne "$len" ]; do len=$(( ${#len} + ${#body} )); done; printf '%s%s' "$len" "$body"; }
# make_claiming_tar ARCHIVE BYTES: the archive described above, the big file claiming BYTES
make_claiming_tar() {
	local archive=$1 claims=$2 pax="$work/pax-$RANDOM" n r
	{ pax_record GNU.sparse.major 1; pax_record GNU.sparse.minor 0; pax_record GNU.sparse.name top/big.bin; pax_record GNU.sparse.realsize "$claims"; } > "$pax"
	n=$(stat -c %s "$pax"); r=$((n % 512))
	{
		tar_header top/ 0 5
		tar_header top/a.txt 1 0; printf x; zeros 511
		tar_header PaxHeaders/big.bin "$n" x; cat "$pax"; [ "$r" -eq 0 ] || zeros $((512 - r))
		tar_header top/GNUSparseFile.0/big.bin 512 0; printf '0\n'; zeros 510
		zeros 1024
	} | gzip -n > "$archive"
	rm -f -- "$pax"
}
make_claiming_tar "$work/claims-max.tar.gz" 9223372036854775807
tar_says=$(LC_ALL=C tar --list --verbose --gzip --file="$work/claims-max.tar.gz" 2>&1)
printf '%s' "$tar_says" | grep -q ' 9223372036854775807 .*top/big.bin' && ok "the made archive lists a member of 9223372036854775807 bytes (the maker works: the next case means something)" || bad "the made archive is not what the next case needs: $(printf '%s' "$tar_says" | head -n 2 | tr '\n' ' ')"
refuses "a member that claims 2^63 - 1 bytes, after a 1-byte file (the byte sum would wrap negative)" "$work/claims-max.tar.gz" "more bytes\|limit"
make_claiming_tar "$work/claims-big.tar.gz" 9000000000000000000
refuses "a member that claims 9 x 10^18 bytes" "$work/claims-big.tar.gz" "more bytes\|limit"
# a limit that is itself too big for the sum to stay inside 64 bits is refused when it is given, not used
said=$(bash "$CHECK" "$work/good.tar.gz" "$work/dest-biglimit" --max-bytes 9223372036854775807 2>&1); code=$?
if [ "$code" -ne 0 ] && [ ! -e "$work/dest-biglimit" ]; then ok "a byte limit of 2^63 - 1 is refused (no sum could stay under it)"; else bad "a byte limit of 2^63 - 1 was taken: exit $code"; fi
# a size field of more than 18 digits is not a number the sum can hold
said=$(bash "$CHECK" "$work/claims-max.tar.gz" "$work/dest-wrap-with-room" --max-bytes 999999999999999999 2>&1); code=$?
if [ "$code" -ne 0 ] && [ ! -e "$work/dest-wrap-with-room" ]; then ok "with the biggest limit allowed (18 digits) the 2^63 - 1 member is still refused"; else bad "the 2^63 - 1 member passed an 18-digit limit: exit $code"; fi

# ---- folders count too (Tao 3): a file and thousands of EMPTY folders gave files=1 and bytes small, so every limit was met, while each folder is an inode on the runner's disk, a line of the
# list and a place in the checker's memory. The number of entries (files and folders together) is limited.
mk_good "$work/q"; mkdir -p "$work/q/top/many"; for n in $(seq 1 1500); do mkdir "$work/q/top/many/d$n"; done
tar --create --gzip --file="$work/folders.tar.gz" --directory="$work/q" top
refuses "1,500 empty folders and four files (the default limit of entries is 1,000)" "$work/folders.tar.gz" "more entries\|entries"
said=$(bash "$CHECK" "$work/folders.tar.gz" "$work/dest-folders-ok" --max-entries 2000 2>&1); code=$?
if [ "$code" -eq 0 ] && [ -d "$work/dest-folders-ok/top/many/d1500" ]; then ok "the same archive passes when the limit of entries is raised to 2,000 (the limit, not the folders, was the reason)"; else bad "the 1,500 folders did not pass a limit of 2,000: exit $code, said: $(printf '%s' "$said" | head -n 2 | tr '\n' ' ')"; fi
said=$(bash "$CHECK" "$work/good.tar.gz" "$work/dest-entries-word" --max-entries 3 2>&1); code=$?
if [ "$code" -ne 0 ] && printf '%s' "$said" | grep -qi "more entries" && [ ! -e "$work/dest-entries-word" ]; then ok "a good package of 4 files and 2 folders is refused under a limit of 3 entries"; else bad "the entry limit of 3 was not kept: exit $code"; fi
said=$(bash "$CHECK" "$work/good.tar.gz" "$work/dest-entries-bad" --max-entries 1x 2>&1); code=$?
if [ "$code" -ne 0 ] && printf '%s' "$said" | grep -qi "whole number" && [ ! -e "$work/dest-entries-bad" ]; then ok "a limit of entries that is not a whole number is refused"; else bad "a bad entries limit was taken"; fi

# ---- the checker is started by programs that IGNORE SIGPIPE (GitHub's runner starts every step's shell that way; an ignored signal is inherited by everything it starts). tar, with its output cut off by
# `head` once the limit of entries is passed, then does not die of SIGPIPE (exit 141): it gets "Broken pipe" and ends with exit 2. A checker that took only 0 and 141 for a good listing said "this is not
# a tar archive tar can read" for an archive that was only too long. So the limit cases run again here with SIGPIPE ignored.
ignoring() { ( trap '' PIPE; bash "$@" ); }
said=$(ignoring "$CHECK" "$work/folders.tar.gz" "$work/dest-folders-ign" 2>&1); code=$?
if [ "$code" -ne 0 ] && printf '%s' "$said" | grep -qi "more entries" && [ ! -e "$work/dest-folders-ign" ]; then ok "1,500 empty folders with SIGPIPE ignored: refused for the entries, nothing extracted"; else bad "1,500 folders with SIGPIPE ignored: exit $code, said: $(printf '%s' "$said" | head -n 2 | tr '\n' ' ')"; fi
said=$(ignoring "$CHECK" "$work/good.tar.gz" "$work/dest-entries-ign" --max-entries 3 2>&1); code=$?
if [ "$code" -ne 0 ] && printf '%s' "$said" | grep -qi "more entries" && [ ! -e "$work/dest-entries-ign" ]; then ok "a limit of 3 entries with SIGPIPE ignored: refused for the entries"; else bad "limit 3 with SIGPIPE ignored: exit $code, said: $(printf '%s' "$said" | head -n 2 | tr '\n' ' ')"; fi
said=$(ignoring "$CHECK" "$work/good.tar.gz" "$work/dest-good-ign" 2>&1); code=$?
if [ "$code" -eq 0 ] && [ -f "$work/dest-good-ign/top/License.txt" ]; then ok "a good package with SIGPIPE ignored: passes and is extracted"; else bad "a good package with SIGPIPE ignored: exit $code, said: $(printf '%s' "$said" | head -n 2 | tr '\n' ' ')"; fi
said=$(ignoring "$CHECK" "$work/text.tar.gz" "$work/dest-text-ign" 2>&1); code=$?
if [ "$code" -ne 0 ] && printf '%s' "$said" | grep -qi "archive\|gzip\|not" && [ ! -e "$work/dest-text-ign" ]; then ok "a file that is no archive, with SIGPIPE ignored: still refused as no archive"; else bad "no archive with SIGPIPE ignored: exit $code"; fi

if [ "$failed" -ne 0 ]; then echo "SOME CHECKS FAILED ($failed)"; exit 1; fi
echo "All checks passed"
exit 0
