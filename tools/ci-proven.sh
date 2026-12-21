#!/usr/bin/env bash
# ci-proven.sh: WAS THIS EXACT CODE ALREADY PROVEN BY ITS PULL REQUEST? Written 2026-12-21 for the AvP port. The same file is in AvPx and in AVP_OpenInteng.
#
#   bash tools/ci-proven.sh <account/repository> <commit> <branch> <check name>...
#
# Needs the gh program and GH_TOKEN (or gh's own login) with read access to the repository's commits, pull requests and checks. Prints one line and gives back:
#   0  "proven <the pull request's last commit> <its number>"
#   1  "not proven: <why>"            (also for every doubt: GitHub did not answer, an answer was not the shape asked for, a name was not there)
#   2  a wrong way of calling it
# THE USE: on a push to the branch, a first job runs this, and the jobs that only repeat what the pull request's checks already did skip when it says proven. Anything but "proven"
# means everything runs (Tao 1: never skip on doubt). The releases and the pin read the same answer (tools/check-release.ps1, release.yml, tools/check-pin.sh).
#
# WHAT IS PROVEN. All of these, or nothing:
#   1. the commit came from ONE merged pull request into the branch (commits/<commit>/pulls: its merge_commit_sha is this commit);
#   2. the commit's tree is the tree of that pull request's last commit (its head): the code that came into the branch is the code the head had;
#   3. the commit's first parent, the branch as it was before the merge, is the head or in the head's history. This is what makes 2 mean what it says: a pull request's checks run on
#      GitHub's merge of the head with the branch as it was THEN, and if the head holds the branch already, that merge is the head. Without it, equal trees could be luck;
#   4. every check run of the head (the latest of each) is finished, and finished with success or skipped; and each name given here is among them, every answer of that name a success, from
#      GitHub Actions. No name given is refused: a proof of nothing is no proof.
# KNOWN LIMITS, said here so nobody takes this for more than it is: (1) a branch that is FORCE-PUSHED after a pull request's checks ran can make the first parent differ from the base the checks
# merged with; the branch's protection forbids force pushes, and this script cannot see one. (2) WHAT IS NOT PROVEN is anything that depends on WHEN it ran, not on the code: a scan of the libraries
# against today's advisories is never proven by this (the workflows and the release read that one fresh).
set -uo pipefail
no() { echo "not proven: $1"; exit 1; }
[ $# -ge 4 ] || { echo "usage: ci-proven.sh <account/repository> <commit> <branch> <check name>..." >&2; exit 2; }
repo=$1; sha=$2; branch=$3; shift 3
[[ "$repo" =~ ^[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+$ ]] && [[ "$sha" =~ ^[0-9a-f]{40}$ ]] && [[ "$branch" =~ ^[A-Za-z0-9_.-]+$ ]] || { echo "ci-proven: the repository, the commit or the branch is not plain" >&2; exit 2; }
for name in "$@"; do [ -n "$name" ] || { echo "ci-proven: a check name is empty" >&2; exit 2; }; done

# 1. the pull request: exactly one merged one whose merge commit is this commit
prs=$(gh api "repos/$repo/commits/$sha/pulls" --jq ".[] | select(.merged_at != null and .merge_commit_sha == \"$sha\" and .base.ref == \"$branch\") | \"\\(.number) \\(.head.sha)\"") || no "GitHub would not list the pull requests of this commit"
[ -n "$prs" ] || no "no merged pull request of $branch has this commit as its merge"
[ "$(printf '%s\n' "$prs" | wc -l)" -eq 1 ] || no "more than one pull request has this commit as its merge"
number=${prs%% *}; head=${prs#* }
[[ "$number" =~ ^[0-9]+$ ]] && [[ "$head" =~ ^[0-9a-f]{40}$ ]] || no "GitHub's answer about the pull request was not what was asked"

# 2. the same tree
tree=$(gh api "repos/$repo/git/commits/$sha" --jq .tree.sha) || no "GitHub would not give the commit's tree"
headTree=$(gh api "repos/$repo/git/commits/$head" --jq .tree.sha) || no "GitHub would not give the head's tree"
[[ "$tree" =~ ^[0-9a-f]{40}$ ]] && [[ "$headTree" =~ ^[0-9a-f]{40}$ ]] || no "a tree was not what was asked"
[ "$tree" = "$headTree" ] || no "the commit's tree is not the tree of the pull request's last commit"

# 3. the branch as it was before the merge is in the head's history
parent=$(gh api "repos/$repo/commits/$sha" --jq '.parents[0].sha // ""') || no "GitHub would not give the commit's parent"
[[ "$parent" =~ ^[0-9a-f]{40}$ ]] || no "the commit has no parent"

if [ "$parent" != "$head" ]; then
	state=$(gh api "repos/$repo/compare/$parent...$head" --jq .status) || no "GitHub would not compare the parent with the head"
	[ "$state" = "ahead" ] || [ "$state" = "identical" ] || no "the pull request's last commit did not hold the branch as it was before the merge (it is $state)"
fi

# 4. the head's checks
rows=$(gh api --paginate "repos/$repo/commits/$head/check-runs?filter=latest&per_page=100" --jq '.check_runs[] | [.name, .status, (.conclusion // "none"), (.app.slug // "")] | @tsv') || no "GitHub would not give the checks of the pull request's last commit"
[ -n "$rows" ] || no "the pull request's last commit has no checks"
bad=$(printf '%s\n' "$rows" | awk -F '\t' '$2 != "completed" || ($3 != "success" && $3 != "skipped")') || no "the checks could not be read"
[ -z "$bad" ] || no "a check of the pull request's last commit is not finished or did not pass: $(printf '%s\n' "$bad" | head -n 1 | cut -f1-3 | tr '\t' ' ')"

for name in "$@"; do
	answers=$(printf '%s\n' "$rows" | awk -F '\t' -v want="$name" '$1 == want')
	[ -n "$answers" ] || no "'$name' is not among the checks of the pull request's last commit"
	wrong=$(printf '%s\n' "$answers" | awk -F '\t' '$3 != "success" || $4 != "github-actions"')
	[ -z "$wrong" ] || no "'$name' did not pass on the pull request's last commit, or was not GitHub Actions' own"
done

echo "proven $head $number"
