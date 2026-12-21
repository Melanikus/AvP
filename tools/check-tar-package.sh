#!/usr/bin/env bash
# check-tar-package.sh: opens a release's .tar.gz SAFELY, for the scan job. Written 2026-12-20 for AVP_OpenInteng, and taken into AvPx 2026-12-21 for the AvP port's Linux package.
#
#   bash tools/check-tar-package.sh <archive.tar.gz> <destination folder, that does not exist yet> [--max-files N] [--max-bytes N] [--max-entries N]
#
# The archive came out of another job, so it is HOSTILE INPUT (Tao 3): the whole list of what it holds is read and checked BEFORE anything is extracted, and nothing is extracted unless
# every entry passes: only regular files and folders (no symbolic link, hard link, pipe, device or other kind), a name of letters A-Z a-z, digits and . _ - / only (so no space, no new line,
# no letter that could change a line of a report), no name that starts with /, no folder named .. , no empty or . part, one top folder that every name is under (the package unpacks into
# one folder, as tar's good manners say), no name twice, at most N files (default 200) and M bytes in all (default 500 MB, from the sizes the list gives, so a bomb that packs small is refused
# before it is opened), and at most E entries, files and FOLDERS together (default 1,000: every folder is an inode and a line of the list, and only the list's first E + 1 lines are ever
# kept, so a million empty folders cannot fill the disk or the memory before a limit acts). The extraction then runs with no user, group or permission taken from the archive, and the folder is read again: a file or folder is all it may hold.
# Gives back 0 and lists the files (name, size), or 1 and says why. The destination is made only when the archive passed.
set -u
archive=${1:-}; dest=${2:-}
[ -n "$archive" ] && [ -n "$dest" ] || { echo "usage: check-tar-package.sh <archive.tar.gz> <destination folder> [--max-files N] [--max-bytes N]" >&2; exit 2; }
shift 2
maxFiles=200; maxBytes=500000000; maxEntries=1000
while [ $# -gt 0 ]; do
	case "$1" in
		--max-files) maxFiles=${2:-}; shift 2 ;;
		--max-bytes) maxBytes=${2:-}; shift 2 ;;
		--max-entries) maxEntries=${2:-}; shift 2 ;;
		*) echo "refused: unknown word $1" >&2; exit 2 ;;
	esac
done
case "$maxFiles$maxBytes$maxEntries" in *[!0-9]*|"") echo "refused: a limit is not a whole number" >&2; exit 2 ;; esac
# A limit of more than 18 digits is refused when it is given: bash's arithmetic is 64 bits and WRAPS without an error, and a sum that stays under a limit of 18 digits
# (below 10^18) can never reach 2^63 (about 9.2 x 10^18).
[ "${#maxFiles}" -le 18 ] && [ "${#maxBytes}" -le 18 ] && [ "${#maxEntries}" -le 18 ] || { echo "refused: a limit has more than 18 digits" >&2; exit 2; }
refuse() { echo "refused: $1" >&2; exit 1; }
[ -f "$archive" ] || refuse "no archive at that place"
[ ! -e "$dest" ] || refuse "the destination folder is there already"

# the list: one line a name, as the archive stores it (verbose: type and mode, user and group, size, date, time, name)
list=$(mktemp) || exit 2
trap 'rm -f -- "$list"' EXIT
gzip -t -- "$archive" 2>/dev/null || refuse "this is not a gzip archive"
# Only the first maxEntries + 1 lines of the list are kept: head ends the pipe when it has them, and tar's own answer is then NOT to be read (how it ends depends on who started this: it dies of
# SIGPIPE, 141, when SIGPIPE is left as it is, and ends with exit 2 and "Broken pipe" when the caller ignores SIGPIPE, as GitHub's runner does for every step). So the number of lines is looked at
# FIRST: more than the limit is a refusal for the entries whatever tar said; and when the list is whole (head never cut it), tar's answer must be 0 or the archive is no archive tar can read.
# A list of millions of lines is never written whole to the disk or read whole into the memory of this script.
LC_ALL=C tar --list --verbose --gzip --file="$archive" 2>/dev/null | head -n "$((maxEntries + 1))" > "$list"
tarCode=${PIPESTATUS[0]}
[ "$(wc -l < "$list")" -le "$maxEntries" ] || refuse "more entries (files and folders together) than the limit of $maxEntries"
[ "$tarCode" -eq 0 ] || refuse "this is not a tar archive tar can read"
[ -s "$list" ] || refuse "the archive holds nothing"

files=0; bytes=0; top=""
declare -A seen
while IFS= read -r line; do
	# a line of the list: "-rwxr-xr-x 0/0 1234 2026-12-20 00:00 top/name"; the name follows the 5th field. Any other shape of line is refused (a name with a new line breaks into one).
	if [[ ! "$line" =~ ^([-dlhbcps])([rwxsStT-]{9})\ +([0-9]+|[A-Za-z0-9_.-]+)/([0-9]+|[A-Za-z0-9_.-]+)\ +([0-9]+)\ +([0-9]{4}-[0-9]{2}-[0-9]{2})\ +([0-9]{2}:[0-9]{2})\ (.*)$ ]]; then
		refuse "a line of the archive's list is not one the check reads: its name may hold a new line or a letter outside A-Z a-z 0-9 . _ - /"
	fi
	kind=${BASH_REMATCH[1]}; size=${BASH_REMATCH[5]}; name=${BASH_REMATCH[8]}
	case "$kind" in -|d) ;; l|h) refuse "an entry is a symbolic or hard link ($kind): a package holds files and folders only" ;; *) refuse "an entry is not a file or a folder (type $kind): a package holds files and folders only" ;; esac
	[[ "$name" =~ ^[A-Za-z0-9._/-]+$ ]] || refuse "a name holds a letter outside A-Z a-z 0-9 . _ - /"
	[[ "$name" != /* ]] || refuse "an absolute name (starts with /)"
	[ "${#name}" -le 200 ] || refuse "a name is over 200 letters"
	trimmed=${name%/}
	IFS=/ read -r -a parts <<< "$trimmed"
	[ "${#parts[@]}" -le 8 ] || refuse "a name is more than 8 folders deep"
	for p in "${parts[@]}"; do
		case "$p" in ""|.|..) refuse "a name has an empty, . or .. part ($name)" ;; esac
	done
	[ -z "$top" ] && top=${parts[0]}
	[ "${parts[0]}" = "$top" ] || refuse "the archive has more than one top folder ($top and ${parts[0]}): a package unpacks into one"
	if [ "$kind" = "-" ]; then
		[ "${#parts[@]}" -ge 2 ] || refuse "a file at the top with no folder ($name)"
	fi
	[ -z "${seen[$trimmed]+x}" ] || refuse "the name $trimmed is in the archive twice"
	seen[$trimmed]=1
	if [ "$kind" = "-" ]; then
		# THE SUM NEVER WRAPS: a size of more than 18 digits is more than any limit allowed above, and one member over the limit is refused on its own before it is added, so the
		# sum stays under twice the limit (under 2 x 10^18, inside 63 bits). The size is read as a decimal (10#): a leading 0 would make bash read it as octal.
		[ "${#size}" -le 18 ] || refuse "more bytes than the limit of $maxBytes: a member's size has more than 18 digits (the sizes the list gives)"
		[ "$((10#$size))" -le "$maxBytes" ] || refuse "more bytes than the limit of $maxBytes: one member is bigger than all of it (the sizes the list gives)"
		files=$((files + 1)); bytes=$((bytes + 10#$size))
		[ "$files" -le "$maxFiles" ] || refuse "more files than the limit of $maxFiles"
		[ "$bytes" -le "$maxBytes" ] || refuse "more bytes than the limit of $maxBytes (the sizes the list gives)"
	fi
done < "$list"
[ "$files" -ge 1 ] || refuse "the archive holds no file"

mkdir -p -- "$dest" || exit 2
LC_ALL=C tar --extract --gzip --file="$archive" --directory="$dest" --no-same-owner --no-same-permissions --no-overwrite-dir 2>/dev/null || { rm -rf -- "$dest"; refuse "tar could not extract the archive"; }
# the folder is read again: nothing but files and folders, as many files as the list said
extra=$(find "$dest" ! -type f ! -type d -print -quit)
[ -z "$extra" ] || { rm -rf -- "$dest"; refuse "the extracted folder holds something that is not a file or a folder"; }
found=$(find "$dest" -type f | wc -l)
[ "$found" -eq "$files" ] || { rm -rf -- "$dest"; refuse "the extracted folder holds $found files and the list said $files"; }
# an execute bit that a program had is kept (no permission was taken from the archive, so the program's is put back from the list)
while IFS= read -r line; do
	if [[ "$line" =~ ^-([rwx-]{2})x ]]; then
		name=${line#*[0-9]:[0-9][0-9] }
		chmod u+x -- "$dest/$name"
	fi
done < "$list"
echo "checked and extracted: $files files, $bytes bytes, top folder $top"
find "$dest" -type f -printf '%P\t%s\n' | LC_ALL=C sort
exit 0
