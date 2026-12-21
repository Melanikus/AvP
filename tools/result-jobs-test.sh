#!/usr/bin/env bash
# result-jobs-test.sh: tries the two result jobs of tests.yml ("Unit tests" and "Tests under the address sanitizer") against each answer the jobs
# before them can give. Written 2026-12-21 for the AvP port.
#
# Those two jobs are required checks, and a skipped job counts as passed for GitHub, so what they do with "skipped" is the whole gate: a push to the main
# branch skips the heavy jobs only when its pull request proved the same code (tools/ci-proven.sh), and then the result jobs must pass; in any other case a
# skipped, failed or missing job must fail them. This takes each result job's own script out of tests.yml (the step "Say how it went"), runs it with
# the answers set the way GitHub sets them, and says whether it passed or failed, against what each case should give. Needs bash and awk only.
#
# Run it from the top of the repository:  bash tools/result-jobs-test.sh
set -u

workflow=".github/workflows/tests.yml"
[ -f "$workflow" ] || { echo "result-jobs-test: $workflow isn't here (run this from the top of the repository)"; exit 2; }

failures=0
cases=0

# The script of a job's step "Say how it went": its run: block, taken out of the workflow and moved left
script_of() {
  awk -v job="  $1:" '
    { sub(/\r$/, "") }
    $0 == job { inJob = 1; next }
    inJob && /^  [a-z][a-z0-9-]*:$/ { exit }
    inJob && /^        run: \|$/ { inRun = 1; next }
    inJob && inRun {
      if ($0 ~ /^          / || $0 == "") { sub(/^          /, ""); print; next }
      exit
    }' "$workflow"
}

# try <job> <expected: pass|fail> <what> then the answers as NAME=value words
try() {
  local job="$1" expected="$2" what="$3"
  shift 3
  local script code want
  script=$(script_of "$job")
  if [ -z "$script" ]; then echo "FAILED  $job: its script isn't in $workflow"; failures=$((failures + 1)); return; fi
  cases=$((cases + 1))
  printf '%s\n' "$script" > "$tmp/script.sh"
  env -i PATH="$PATH" "$@" bash "$tmp/script.sh" > "$tmp/said.txt" 2>&1
  code=$?
  if [ "$expected" = "pass" ]; then want=0; else want=1; fi
  if [ "$code" -eq "$want" ]; then
    echo "ok      $job: $what -> $expected"
  else
    echo "FAILED  $job: $what -> exit $code, wanted $expected"
    sed 's/^/          /' "$tmp/said.txt"
    failures=$((failures + 1))
  fi
}

tmp=$(mktemp -d) || exit 2
trap 'rm -r -- "$tmp"' EXIT

# "Unit tests": CHECKS, BUILD, PARTS, RELEASE and PROVEN
u=unit-tests
try $u pass "every job passed, nothing proven" CHECKS=success BUILD=success PARTS=success RELEASE=success PROVEN=false
try $u pass "proven by the pull request and every job skipped" CHECKS=skipped BUILD=skipped PARTS=skipped RELEASE=skipped PROVEN=true
try $u fail "skipped, but nothing proven (the first job said no)" CHECKS=skipped BUILD=skipped PARTS=skipped RELEASE=skipped PROVEN=false
try $u fail "skipped, and the first job gave no answer" CHECKS=skipped BUILD=skipped PARTS=skipped RELEASE=skipped PROVEN=
try $u fail "proven, but the build job failed" CHECKS=skipped BUILD=failure PARTS=skipped RELEASE=skipped PROVEN=true
try $u fail "proven, but only some jobs skipped (the build job passed)" CHECKS=skipped BUILD=success PARTS=skipped RELEASE=skipped PROVEN=true
try $u fail "the build job failed (the parts skipped for it)" CHECKS=success BUILD=failure PARTS=skipped RELEASE=success PROVEN=false
try $u fail "the build job was skipped and nothing proven" CHECKS=success BUILD=skipped PARTS=skipped RELEASE=success PROVEN=false
try $u fail "a part failed" CHECKS=success BUILD=success PARTS=failure RELEASE=success PROVEN=false
try $u fail "the checks failed" CHECKS=failure BUILD=success PARTS=success RELEASE=success PROVEN=false
try $u fail "the release checks failed" CHECKS=success BUILD=success PARTS=success RELEASE=failure PROVEN=false
try $u fail "the run was cancelled" CHECKS=cancelled BUILD=cancelled PARTS=cancelled RELEASE=cancelled PROVEN=false

# "Tests under the address sanitizer": PARTS (the sanitizer's parts), REFUSALS and PROVEN
s=sanitizer-result
try $s pass "every job passed, nothing proven" PARTS=success REFUSALS=success PROVEN=false
try $s pass "proven by the pull request and every job skipped" PARTS=skipped REFUSALS=skipped PROVEN=true
try $s fail "skipped, but nothing proven" PARTS=skipped REFUSALS=skipped PROVEN=false
try $s fail "skipped, and the first job gave no answer" PARTS=skipped REFUSALS=skipped PROVEN=
try $s fail "proven, but a part failed" PARTS=failure REFUSALS=skipped PROVEN=true
try $s fail "a part failed" PARTS=failure REFUSALS=success PROVEN=false
try $s fail "a refusal check failed" PARTS=success REFUSALS=failure PROVEN=false

echo "result-jobs-test: $cases cases, $failures failed"
[ "$failures" -eq 0 ]
