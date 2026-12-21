#!/usr/bin/env bash
# ci-proven-test.sh: tests tools/ci-proven.sh with a STAND-IN gh that gives back, for each address, the text in a file (what GitHub's answer comes to after the --jq that the script asks for). Written 2026-12-21 for the AvP port.
# One run where it all holds (the positive control), then one for each way the proof must fail. What this does NOT try is the --jq text itself (the stand-in does not read it): the first real run on GitHub does, and
# the scratch merge says so (tools/ci-proven.sh's use).
#   bash tools/ci-proven-test.sh
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
check=$here/ci-proven.sh
t=$(mktemp -d); trap 'rm -rf -- "$t"' EXIT
fails=0
ok() { echo "ok:   $1"; }
bad() { echo "FAIL: $1" >&2; fails=$((fails + 1)); }
R=account/repo; B=the-branch
S=1111111111111111111111111111111111111111; H=2222222222222222222222222222222222222222; P=3333333333333333333333333333333333333333
TS=4444444444444444444444444444444444444444; TH=5555555555555555555555555555555555555555
# the stand-in: the address after "api" (and --paginate) picks a file; no file is an answer GitHub did not give; FAKE_BROKEN=<file name part> makes that one fail
mkdir -p "$t/bin"
cat > "$t/bin/gh" <<'G'
#!/usr/bin/env bash
[ "$1" = api ] || exit 9
shift
[ "${1:-}" = "--paginate" ] && shift
path=$1
key=$(printf '%s' "$path" | sed 's#[^A-Za-z0-9]#_#g')
[ -n "${FAKE_BROKEN:-}" ] && case "$key" in *"$FAKE_BROKEN"*) echo "gh: HTTP 502" >&2; exit 1 ;; esac
[ -f "$FAKE_DIR/$key" ] || { echo "gh: no answer for $path" >&2; exit 1; }
cat "$FAKE_DIR/$key"
G
chmod +x "$t/bin/gh"
key() { printf '%s' "$1" | sed 's#[^A-Za-z0-9]#_#g'; }
# a world in which everything holds
world() {
	rm -rf "$t/fake"; mkdir "$t/fake"
	printf '7 %s\n' "$H" > "$t/fake/$(key "repos/$R/commits/$S/pulls")"
	printf '%s\n' "$TS" > "$t/fake/$(key "repos/$R/git/commits/$S")"
	printf '%s\n' "$TS" > "$t/fake/$(key "repos/$R/git/commits/$H")"
	printf '%s\n' "$P" > "$t/fake/$(key "repos/$R/commits/$S")"
	printf 'ahead\n' > "$t/fake/$(key "repos/$R/compare/$P...$H")"
	printf 'Unit tests\tcompleted\tsuccess\tgithub-actions\nBuild the game\tcompleted\tsuccess\tgithub-actions\nA part\tcompleted\tskipped\tgithub-actions\n' > "$t/fake/$(key "repos/$R/commits/$H/check-runs?filter=latest&per_page=100")"
}
# run <name> <expected exit> <words in the answer> [names...]
run() {
	local name=$1 want=$2 words=$3; shift 3
	local out rc=0
	out=$(PATH="$t/bin:$PATH" FAKE_DIR="$t/fake" bash "$check" "$R" "$S" "$B" "$@" 2>&1) || rc=$?
	if [ "$rc" -eq "$want" ] && printf '%s' "$out" | grep -qF -- "$words"; then ok "$name"; else bad "$name (exit $rc, wanted $want and '$words'): $out"; fi
}
names=("Unit tests" "Build the game")
world; run "everything holds: proven, with the head and the number" 0 "proven $H 7" "${names[@]}"
world; printf '%s\n' "$TH" > "$t/fake/$(key "repos/$R/git/commits/$H")"; run "another tree: not proven" 1 "not the tree" "${names[@]}"
world; : > "$t/fake/$(key "repos/$R/commits/$S/pulls")"; run "no merged pull request (a push straight to the branch): not proven" 1 "no merged pull request" "${names[@]}"
world; printf '7 %s\n8 %s\n' "$H" "$H" > "$t/fake/$(key "repos/$R/commits/$S/pulls")"; run "two pull requests with this merge: not proven" 1 "more than one" "${names[@]}"
world; printf 'diverged\n' > "$t/fake/$(key "repos/$R/compare/$P...$H")"; run "a head that did not hold the branch as it was: not proven" 1 "did not hold the branch" "${names[@]}"
world; printf 'behind\n' > "$t/fake/$(key "repos/$R/compare/$P...$H")"; run "a head behind the branch: not proven" 1 "(it is behind)" "${names[@]}"
world; printf 'identical\n' > "$t/fake/$(key "repos/$R/compare/$P...$H")"; run "a head the same as the parent: proven" 0 "proven" "${names[@]}"
world; printf '%s\n' "$H" > "$t/fake/$(key "repos/$R/commits/$S")"; run "a fast-forward (the parent is the head): proven without a comparison" 0 "proven" "${names[@]}"
world; printf 'Unit tests\tcompleted\tfailure\tgithub-actions\nBuild the game\tcompleted\tsuccess\tgithub-actions\n' > "$t/fake/$(key "repos/$R/commits/$H/check-runs?filter=latest&per_page=100")"; run "a check that failed: not proven" 1 "did not pass" "${names[@]}"
world; printf 'Unit tests\tcompleted\tsuccess\tgithub-actions\nBuild the game\tin_progress\tnone\tgithub-actions\n' > "$t/fake/$(key "repos/$R/commits/$H/check-runs?filter=latest&per_page=100")"; run "a check still going: not proven" 1 "not finished" "${names[@]}"
world; printf 'Unit tests\tcompleted\tsuccess\tgithub-actions\nA\tcompleted\tcancelled\tgithub-actions\n' > "$t/fake/$(key "repos/$R/commits/$H/check-runs?filter=latest&per_page=100")"; run "a check cancelled: not proven" 1 "did not pass" "${names[@]}"
world; printf 'Unit tests\tcompleted\tsuccess\tgithub-actions\n' > "$t/fake/$(key "repos/$R/commits/$H/check-runs?filter=latest&per_page=100")"; run "a named check that is not there: not proven" 1 "'Build the game' is not among" "${names[@]}"
world; printf 'Unit tests\tcompleted\tsuccess\tgithub-actions\nBuild the game\tcompleted\tskipped\tgithub-actions\n' > "$t/fake/$(key "repos/$R/commits/$H/check-runs?filter=latest&per_page=100")"; run "a named check that was only skipped on the head: not proven" 1 "'Build the game' did not pass" "${names[@]}"
world; printf 'Unit tests\tcompleted\tsuccess\tgithub-actions\nBuild the game\tcompleted\tsuccess\tsome-other-app\n' > "$t/fake/$(key "repos/$R/commits/$H/check-runs?filter=latest&per_page=100")"; run "a named check that is not GitHub Actions' own: not proven" 1 "was not GitHub Actions" "${names[@]}"
world; : > "$t/fake/$(key "repos/$R/commits/$H/check-runs?filter=latest&per_page=100")"; run "a head with no checks: not proven" 1 "has no checks" "${names[@]}"
world; rm "$t/fake/$(key "repos/$R/commits/$S/pulls")"; run "GitHub gives no answer for the pull requests: not proven" 1 "would not list" "${names[@]}"
rc=0; out=$(PATH="$t/bin:$PATH" FAKE_DIR="$t/fake" FAKE_BROKEN="pulls" bash "$check" "$R" "$S" "$B" "${names[@]}" 2>&1) || rc=$?
[ "$rc" -eq 1 ] && printf '%s' "$out" | grep -qF "would not list" && ok "GitHub failing on the pull requests: not proven, no crash" || bad "a failing GitHub: exit $rc: $out"
world; FAKE_BROKEN="check_runs" rc=0; out=$(PATH="$t/bin:$PATH" FAKE_DIR="$t/fake" FAKE_BROKEN="check_runs" bash "$check" "$R" "$S" "$B" "${names[@]}" 2>&1) || rc=$?
[ "$rc" -eq 1 ] && printf '%s' "$out" | grep -qF "would not give the checks" && ok "GitHub failing on the checks: not proven" || bad "a failing GitHub on the checks: exit $rc: $out"
world; run "no check name given: a wrong call, and nothing is proven" 2 "usage"
world; rc=0; out=$(PATH="$t/bin:$PATH" FAKE_DIR="$t/fake" bash "$check" "$R; x" "$S" "$B" "${names[@]}" 2>&1) || rc=$?
[ "$rc" -eq 2 ] && ok "a repository that is not plain is refused" || bad "an odd repository was taken (exit $rc)"
world; rc=0; out=$(PATH="$t/bin:$PATH" FAKE_DIR="$t/fake" bash "$check" "$R" "abc" "$B" "${names[@]}" 2>&1) || rc=$?
[ "$rc" -eq 2 ] && ok "a commit that is not 40 hex letters is refused" || bad "an odd commit was taken (exit $rc)"
if [ "$fails" -ne 0 ]; then echo "ci-proven-test: $fails FAILED" >&2; exit 1; fi
echo "ci-proven-test: all passed"
