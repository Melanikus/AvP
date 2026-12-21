<#
Says whether this commit may be released. release.yml runs this before it builds anything, and a refusal stops the whole release.

It refuses unless all of these are true:
- The version is three plain numbers, such as 1.0.0, or an alpha or a beta of a version: its three numbers, then -alpha. or -beta. and
  its number, such as 1.0.0-alpha.0 or 1.0.0-beta.0. It comes from a person typing it into a box, so nothing about it is believed, and
  each wrong way of writing it is refused with its own reason.
- RELEASE-BLOCKERS.md says nothing is in the way.
- tests/assert_limits_allowed.txt marks no assert as not yet safe.
- PLAYTEST.md, the notes testers read, has no line still marked [PENDING].
- Shadows & Shaders is really here, so that an old commit can't be released by mistake.
- It's running from avpx_main, on the very tip of it.
- Every required check passed on this exact commit. A check that was skipped, or never ran, counts as a failure.
- The check that runs only before a release passed on this exact commit, its newest run: a full build and scan of the vcpkg libraries
  ("Build the vcpkg libraries", R-BLD-12). Every take-out list is no longer asked for (the owner, 2026-11-26: "we already ruled take out tests on code we still need to do extensive refactor and code debt are pointless").
- No code scanning alert is open.
- The version hasn't been used.
- A beta's number is the next one: one more than the highest beta of that version, or 0 for its first. A number is never used twice,
  gone back to or skipped (the user's ruling, 2026-11-08). The tags and releases on GitHub say which there are.
- An alpha's number is the next one too, counted the same way among that version's alphas: its first alpha is -alpha.0 (the owner,
  2026-12-01: releases start again from alpha.0).
- An alpha and a beta come before their version, and a version's alphas before its betas: 1.0.0-alpha.0, then its other alphas, then
  1.0.0-beta.0 and its other betas, then 1.0.0. So an alpha or a beta of a version that is already out is refused, and so is an alpha of a
  version that already has a beta.

-WithoutGitHub leaves out everything that has to ask GitHub, for tests/release-test.ps1, which runs with no network. release.yml
never uses it, and that test fails if it ever does. With it, -ExistingTags can stand in for the tags and releases GitHub would list,
names with spaces between, so that test can try an alpha's or a beta's number. -ExistingTags is refused without -WithoutGitHub: a real
release only ever counts what GitHub says.

THE TAG: a version's tag is v and the version, such as v1.0.0, and an alpha's or a beta's too, such as v1.0.0-alpha.0 or v1.0.0-beta.0.
An alpha and a beta are pre-releases. Once the
version is checked, this writes both into the file GitHub gives a step for its outputs, when there is one, so that release.yml's last
job, which runs no code from the repository, uses the same tag without working it out again.

Before 2026-11-08 a beta was named betarelease and its day, such as betarelease20261107, which allowed one a day. That beta is still on
the releases page under its name, and nothing here lets that name through again.
#>
param(
    [Parameter(Mandatory = $true)][AllowEmptyString()][string]$Version,
    [string]$Repository = '',
    [switch]$WithoutGitHub,
    [string]$ExistingTags
)

$ErrorActionPreference = 'Stop'

# Worked out here and not in param(), because older PowerShell doesn't know where the script is until it's finished reading that.
if (-not $Repository)
{
    $Repository = Split-Path -Parent $PSScriptRoot
}

# The checks this commit has to have passed, by the names branch protection and build.yml use. Add a new required check here as well.
$requiredChecks = 'Snyk Code (SAST)', 'Snyk Open Source (SCA)', 'Snyk on the vcpkg libraries', 'Unit tests', 'Build the game', 'Release checks on Ubuntu', 'Tests under the address sanitizer'

# The checks a release asks for on top of those, because they no longer run on every pull request and merge, only before a release.
# - "Take-outs (all lists)" was one, a by-hand run of every take-out list (R-BLD-11, 2026-11-14), until the owner, 2026-11-26: "we already ruled take out tests on code we still need to do extensive refactor and code debt are pointless".
#   The Take-outs workflow stays, by hand only.
# - "Build the vcpkg libraries" runs only when the libraries are scanned in full, which a pull request or a push does only when a library
#   file changed. The owner's ruling R-BLD-12 (2026-11-14): "the release is where all is gated". Asking for it means a full library scan
#   is behind every release.
# RELEASING.md says how to run it on the release's commit. tests/release-test.ps1 proves it is asked for, and the take-outs no longer are.
$beforeReleaseChecks = @('Build the vcpkg libraries')

# What Shadows & Shaders is made of: the shadows, the per-pixel lighting, the relief mapping and the rendering menu. A file being here
# isn't enough for code, because a file can be left behind and not built, so each .cpp has to be in the game's project too.
$shadowsAndShaders = @(
    'avpx/renderer/shared/shadow_volumes.cpp',
    'avpx/renderer/shared/surface_normals.cpp',
    'avpx/renderer/direct3d9/surface_pictures.cpp',
    'avpx/renderer/shared/texture_relief.cpp',
    'avpx/game/menus/view_settings.cpp',
    'avpx/renderer/shared/view_switches.h',
    'avpx/shaders/hlsl/volume.vsh',
    'avpx/shaders/hlsl/surface.vsh',
    'avpx/shaders/hlsl/surface.psh',
    'avpx/shaders/hlsl/lightOne.psh',
    'avpx/shaders/hlsl/reliefMain.vsh',
    'avpx/shaders/hlsl/reliefMain.psh',
    'avpx/shaders/hlsl/reliefMarch.fxh'
)

function Stop-Release([string]$why)
{
    Write-Host "REFUSED: $why"
    exit 1
}

if ($ExistingTags -and -not $WithoutGitHub)
{
    Stop-Release '-ExistingTags is only for tests/release-test.ps1, with -WithoutGitHub. A release counts the tags and releases GitHub has'
}

# --- The version. \z and not $, because $ would let a line break through at the end. [0-9] and not \d, because \d takes digits from
# every alphabet there is. -cmatch, so a capital letter is something else. It becomes a tag and part of a file name, so anything else
# in it could mean something to whatever reads those.
#
# Each number is 0, or digits that don't start with 0, so that one version can't be written two ways (1.0.0 and 01.0.0) and have its
# betas counted twice. The three numbers have at most 6 digits each, and an alpha's or a beta's number at most 4. These three forms are
# written the same, letter for letter, in release.yml and tools/build-and-package.ps1, and tests/release-test.ps1 checks they still are.
# avpx/engine/core/beta_build.h reads an alpha and a beta the same way in C++, for the game.
$isAlpha = $Version -cmatch '^(0|[1-9][0-9]{0,5})\.(0|[1-9][0-9]{0,5})\.(0|[1-9][0-9]{0,5})-alpha\.(0|[1-9][0-9]{0,3})\z'
$isBeta = $Version -cmatch '^(0|[1-9][0-9]{0,5})\.(0|[1-9][0-9]{0,5})\.(0|[1-9][0-9]{0,5})-beta\.(0|[1-9][0-9]{0,3})\z'

# An alpha or a beta is a test release before its version, and a pre-release on GitHub. $kind is which, as its tag writes it, and empty for
# a version itself. $aKind is the same with a or an in front, for the words a refusal says.
$kind = if ($isAlpha) { 'alpha' } elseif ($isBeta) { 'beta' } else { '' }
$aKind = if ($isAlpha) { 'an alpha' } else { 'a beta' }

if (-not $kind -and $Version -cnotmatch '^(0|[1-9][0-9]{0,5})\.(0|[1-9][0-9]{0,5})\.(0|[1-9][0-9]{0,5})\z')
{
    # Refused whatever it is. These only choose which reason to give, so that whoever typed it knows what to change.
    if ($Version -cmatch '^[vV]')
    {
        Stop-Release 'the version is written without a v in front, because the tag adds one: 1.0.0-beta.0 is tagged v1.0.0-beta.0'
    }

    if ($Version -match '^betarelease')
    {
        Stop-Release 'betarelease and a day is the old way of naming a beta, which allowed only one a day. A beta is now its version, -beta. and the next number, such as 1.0.0-beta.0'
    }

    if ($Version -cmatch '^[0-9]+\.[0-9]+\.[0-9]+(-(alpha|beta)\.[0-9]+)?\z')
    {
        if ($Version -cmatch '(^|\.)0[0-9]')
        {
            Stop-Release 'a number in the version starts with 0, such as 01, alpha.01 or beta.01. Each is written with no 0 in front, so that one version, alpha or beta cannot be written two ways and counted twice'
        }

        Stop-Release "a number in the version is too long: each of the three has at most 6 digits, and an alpha's or a beta's number at most 4, so alpha.9999 and beta.9999 are a version's last"
    }

    if ($Version -cmatch '^[0-9]+\.[0-9]+\.[0-9]+-(alpha|beta)\.\z')
    {
        $missing = $Matches[1]
        Stop-Release "the $missing's number is missing after -$missing.: a version's first $missing is -$missing.0"
    }

    Stop-Release 'the version has to be three plain numbers, such as 1.0.0, or an alpha or a beta of a version: its numbers, -alpha. or -beta. and its number, such as 1.0.0-alpha.0 or 1.0.0-beta.0'
}

# The version the alpha or beta leads up to, and its number. The forms above have already made sure of what's on each side of the first -.
$release = if ($kind) { $Version.Substring(0, $Version.IndexOf('-')) } else { $Version }
$kindNumber = if ($kind) { [int]$Version.Substring($Version.LastIndexOf('.') + 1) } else { -1 }

# Its tag, and whether it's a pre-release: see THE TAG at the top. They're only handed on at the end, once everything has passed.
$tag = "v$Version"

# --- Has this tag been used, and is an alpha's or a beta's number the next one? $names is every tag and release there is, with or without
# refs/tags/ in front. Only this version's alphas count towards an alpha's number, and only its betas towards a beta's, and they're counted
# as numbers, so beta.10 comes after beta.9.
function Stop-IfTheNumberIsTaken([string[]]$names)
{
    $names = @($names | ForEach-Object { $_ -creplace '^refs/tags/', '' })

    if ($names -ccontains $tag)
    {
        Stop-Release "$tag has already been used"
    }

    if (-not $kind)
    {
        return
    }

    $parts = $release.Split('.')
    $newer = "$($parts[0]).$($parts[1]).$([int]$parts[2] + 1)-$kind.0"

    # An alpha or a beta comes before the version it leads up to, never after it (PO, for the user, 2026-11-08)
    if ($names -ccontains "v$release")
    {
        Stop-Release "v$release is already released, so $aKind of it would come after it. The next $($kind)s are of a newer version, such as $newer"
    }

    # And a version's alphas come before its betas (the owner, 2026-12-01: releases start again from alpha.0), so once a version has a beta,
    # its alphas are over. Anything that starts like a beta of it counts, even one not written the way a beta is.
    if ($isAlpha)
    {
        $betas = @($names | Where-Object { $_.StartsWith("v$release-beta.", [System.StringComparison]::Ordinal) })

        if ($betas.Count -gt 0)
        {
            Stop-Release "$($betas[0]) is already there, so an alpha of $release would come after its beta. The next alphas are of a newer version, such as $newer"
        }
    }

    $start = "v$release-$kind."
    $highest = -1

    foreach ($name in $names)
    {
        if (-not $name.StartsWith($start, [System.StringComparison]::Ordinal))
        {
            continue
        }

        # One that starts like an alpha or a beta of this version but isn't written the way this script writes them can't be counted. It's
        # refused, rather than guessed at, until someone finds out where it came from.
        $number = $name.Substring($start.Length)

        if ($number -cnotmatch '^(0|[1-9][0-9]{0,3})\z')
        {
            Stop-Release "$name is already there, and it isn't written the way $aKind is, so the next $kind of $release can't be worked out. Find out where it came from first"
        }

        if ([int]$number -gt $highest)
        {
            $highest = [int]$number
        }
    }

    if ($highest -eq 9999)
    {
        Stop-Release "$release-$kind.9999 was the last $kind $release can have, so the next $kind has to be of a new version"
    }

    if ($kindNumber -lt $highest)
    {
        Stop-Release "$aKind's number never goes back: $release-$kind.$highest is already there, so the next is $release-$kind.$($highest + 1)"
    }

    if ($kindNumber -gt $highest + 1)
    {
        if ($highest -lt 0)
        {
            Stop-Release "$aKind's number is never skipped: $release has no $kind yet, so its first is $release-$kind.0"
        }

        Stop-Release "$aKind's number is never skipped: the last $kind of $release is $release-$kind.$highest, so the next is $release-$kind.$($highest + 1)"
    }
}

# --- What's still in the way. Anything at all under the heading counts, however it's written, except the one word that says there's
# nothing. An empty list isn't taken to mean that, because a file cut short by a mistake would look the same.
$blockersFile = Join-Path $Repository 'RELEASE-BLOCKERS.md'

if (-not (Test-Path -LiteralPath $blockersFile))
{
    Stop-Release 'RELEASE-BLOCKERS.md is missing, so nothing says the way is clear'
}

$lines = @(Get-Content -LiteralPath $blockersFile)
$heading = [array]::IndexOf($lines, "## What's in the way")

if ($heading -lt 0)
{
    Stop-Release "RELEASE-BLOCKERS.md has no heading called What's in the way, so it can't be read"
}

$underIt = @($lines | Select-Object -Skip ($heading + 1) | Where-Object { $_.Trim() -ne '' })

if ($underIt.Count -eq 0)
{
    Stop-Release 'RELEASE-BLOCKERS.md has nothing under its heading. If the way really is clear, the line to write is: Nothing.'
}

if (-not ($underIt.Count -eq 1 -and $underIt[0].Trim() -ceq 'Nothing.'))
{
    foreach ($blocker in $underIt)
    {
        Write-Host "In the way: $blocker"
    }

    Stop-Release 'RELEASE-BLOCKERS.md still lists something in the way'
}

# --- Asserts still marked not yet safe. tests/assert_limits_allowed.txt lists every assert on a limit and why it's safe, and a row
# that says NOT SAFE YET is a known hole waiting for its fix. Its header talks about such rows too, so only rows count: lines that
# don't start with #. The match is exact, capitals and all. A missing list is a refusal, because nothing would then say they're safe.
$assertList = Join-Path $Repository 'tests/assert_limits_allowed.txt'

if (-not (Test-Path -LiteralPath $assertList))
{
    Stop-Release 'tests/assert_limits_allowed.txt is missing, so nothing says every assert on a limit is safe'
}

$notYetSafe = @(Get-Content -LiteralPath $assertList | Where-Object { -not $_.TrimStart().StartsWith('#') -and $_.Contains('| NOT SAFE YET') })

if ($notYetSafe.Count -gt 0)
{
    foreach ($row in $notYetSafe)
    {
        Write-Host "Not yet safe: $row"
    }

    Stop-Release 'tests/assert_limits_allowed.txt still marks an assert as not yet safe'
}

# --- The tester notes say what's true. PLAYTEST.md marks a line [PENDING] until what it describes is in, and a release can't ship
# notes that say something will be true later.
$notes = Join-Path $Repository 'PLAYTEST.md'

if (-not (Test-Path -LiteralPath $notes))
{
    Stop-Release 'PLAYTEST.md is missing, and it is what testers read'
}

$pending = @(Get-Content -LiteralPath $notes | Where-Object { $_.Contains('[PENDING') })

if ($pending.Count -gt 0)
{
    foreach ($line in $pending)
    {
        Write-Host "Still pending: $($line.Trim())"
    }

    Stop-Release 'PLAYTEST.md still has a line marked [PENDING]'
}

# --- Shadows & Shaders
$projectFile = Join-Path $Repository 'projects/windows/AvP.vcxproj'
$project = if (Test-Path -LiteralPath $projectFile) { Get-Content -LiteralPath $projectFile -Raw } else { '' }

foreach ($file in $shadowsAndShaders)
{
    if (-not (Test-Path -LiteralPath (Join-Path $Repository $file)))
    {
        Stop-Release "Shadows & Shaders isn't in this commit: $file is missing"
    }

    if ($file.EndsWith('.cpp') -and -not $project.Contains(($file -replace '/', '\')))
    {
        Stop-Release "Shadows & Shaders isn't really in this commit: $file is there, but the game's project doesn't build it"
    }
}

if ($WithoutGitHub)
{
    # Only tests/release-test.ps1 gives these: see the top
    if ($ExistingTags)
    {
        Stop-IfTheNumberIsTaken @($ExistingTags -split ' ' | Where-Object { $_ -ne '' })
    }

    Write-Host 'Everything that can be checked without GitHub is in order.'
    exit 0
}

# --- From here on it's the commit, as GitHub knows it. If GitHub can't be asked, that's a refusal, because not knowing isn't passing.
$commit = $env:GITHUB_SHA
$repositoryName = $env:GITHUB_REPOSITORY

if ($env:GITHUB_REF -cne 'refs/heads/avpx_main')
{
    Stop-Release 'a release can only be started from avpx_main'
}

$tip = gh api "repos/$repositoryName/commits/avpx_main" --jq .sha

if ($LASTEXITCODE -ne 0)
{
    Stop-Release 'GitHub would not say what the tip of avpx_main is'
}

if ($tip -cne $commit)
{
    Stop-Release "this commit is not the tip of avpx_main, which is $tip"
}

# filter=latest because a check run again has an old answer and a new one, and only the new one counts. Every answer with that name has
# to be a pass, and there has to be at least one.
$results = @(gh api --paginate "repos/$repositoryName/commits/$commit/check-runs?filter=latest&per_page=100" --jq '.check_runs[] | .name + "=" + .conclusion')

if ($LASTEXITCODE -ne 0)
{
    Stop-Release 'GitHub would not give the check results of this commit'
}

foreach ($check in $requiredChecks)
{
    $answers = @($results | Where-Object { $_.StartsWith("$check=", [System.StringComparison]::Ordinal) })

    if ($answers.Count -eq 0)
    {
        Stop-Release "'$check' never ran on this commit"
    }

    $notPassed = @($answers | Where-Object { $_ -cne "$check=success" })

    # SKIPPED, BUT PROVEN (added 2026-12-21): a push to avpx_main skips its heavy jobs when the pull request it came from already ran them on this very code (tools/ci-proven.sh: the same
    # tree, the branch as it was before the merge held by the pull request's last commit, every check of that commit a success). Then this commit's answer for the check is "skipped", and the
    # pull request's last commit has the real one: success. ONLY an answer that is skipped, in every run of that name, and only with that proof, is read that way. Anything else, a failure, a
    # cancelled run, a check that never ran, a proof that does not hold or cannot be had, is a refusal as before. The log says where the answer came from.
    # NEVER the library scan: "Snyk on the vcpkg libraries" is the verdict of a scan, and a scan's verdict depends on when it ran, so a skipped answer of it is a refusal here, proof or no proof
    # (it is not skipped by the workflows either: snyk.yml has no first job)
    if ($notPassed.Count -gt 0 -and $check -cne 'Snyk on the vcpkg libraries' -and @($answers | Where-Object { $_ -cne "$check=skipped" }).Count -eq 0)
    {
        $proofLine = (& bash (Join-Path $Repository 'tools/ci-proven.sh') $repositoryName $commit avpx_main $check 2>&1 | Out-String).Trim()

        if ($LASTEXITCODE -eq 0 -and $proofLine -cmatch '^proven ([0-9a-f]{40}) ([0-9]+)\z')
        {
            Write-Host "'$check' was skipped on this commit, which the pull request it came from proved: took its answer from #$($Matches[2])'s last commit $($Matches[1]), where it was a success"
            continue
        }

        Stop-Release "'$check' was skipped on this commit and nothing proves it ran on this code: $proofLine"
    }

    if ($notPassed.Count -gt 0)
    {
        Stop-Release "'$check' did not pass on this commit: $($notPassed[0])"
    }
}

# The checks that run only before a release are read differently. Each run of a workflow is its own set of answers, so this commit can
# also carry answers from runs that didn't need the check: a pull request or a push with no library change skips "Build the vcpkg
# libraries". A skipped answer says nothing either way, so it's left out. A run still going refuses the release. Of the rest, the newest
# has to be a pass, and there has to be at least one. The time GitHub gives is written the same way for every answer (ISO 8601), so
# sorting the text sorts by time.
$timed = @(gh api --paginate "repos/$repositoryName/commits/$commit/check-runs?filter=latest&per_page=100" --jq '.check_runs[] | (.completed_at // "") + "|" + .name + "=" + (.conclusion // "")')

if ($LASTEXITCODE -ne 0)
{
    Stop-Release 'GitHub would not give the check results of this commit'
}

foreach ($check in $beforeReleaseChecks)
{
    $answers = @($timed | Where-Object { $_.Split('|', 2)[1].StartsWith("$check=", [System.StringComparison]::Ordinal) })
    $stillRunning = @($answers | Where-Object { $_.Split('|', 2)[1] -ceq "$check=" })

    if ($stillRunning.Count -gt 0)
    {
        Stop-Release "'$check' is still running on this commit. Wait for it to finish"
    }

    $counted = @($answers | Where-Object { -not $_.EndsWith("$check=skipped", [System.StringComparison]::Ordinal) } | Sort-Object)

    if ($counted.Count -eq 0)
    {
        Stop-Release "'$check' has never run in full on this commit. RELEASING.md says how to run it before a release"
    }

    if (-not $counted[-1].EndsWith("|$check=success", [System.StringComparison]::Ordinal))
    {
        Stop-Release "the newest run of '$check' on this commit did not pass: $($counted[-1])"
    }
}

# Passing the checks on this commit doesn't cover an alert from an earlier one that's still open. Nothing is released while one is.
$alerts = @(gh api --paginate "repos/$repositoryName/code-scanning/alerts?state=open&ref=refs/heads/avpx_main&per_page=100" --jq '.[].number')

if ($LASTEXITCODE -ne 0)
{
    Stop-Release 'GitHub would not say whether any code scanning alert is open'
}

if ($alerts.Count -gt 0)
{
    Stop-Release "$($alerts.Count) code scanning alerts are open"
}

# Every tag starting v and this version, which is the version's own and all its betas', and every release. This job can't see a release
# that's still a draft, and a draft has no tag until it's published: release.yml's last job, which can, refuses a tag a draft already has.
$tags = @(gh api --paginate "repos/$repositoryName/git/matching-refs/tags/v$release" --jq '.[].ref')

if ($LASTEXITCODE -ne 0)
{
    Stop-Release 'GitHub would not say which tags there are'
}

$releases = @(gh api --paginate "repos/$repositoryName/releases?per_page=100" --jq '.[].tag_name')

if ($LASTEXITCODE -ne 0)
{
    Stop-Release 'GitHub would not give the list of releases'
}

Stop-IfTheNumberIsTaken ($tags + $releases)

# For release.yml's last job: the tag, and whether it's a pre-release. Written without a byte-order mark, which GitHub would read as part of
# the first name, whichever PowerShell runs this.
if ($env:GITHUB_OUTPUT)
{
    $noMark = New-Object System.Text.UTF8Encoding $false
    [System.IO.File]::AppendAllText($env:GITHUB_OUTPUT, "tag=$tag`nprerelease=$(if ($kind) { 'true' } else { 'false' })`n", $noMark)
}

Write-Host "$commit may be released as $tag$(if ($kind) { ', a pre-release' })."

# Said outright, because GitHub ends a step by exiting with whatever the last program to run left behind, whatever this script thought.
exit 0
