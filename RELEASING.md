# Making a release

Written for someone who has never done this and can't ask anyone. If you've just found this project, years from now, this should be enough.

## What a release is

A release is a zip of the game's program, its libraries, its shaders and its notes, with a list of hashes, on the GitHub Releases page.
It doesn't include the game's data: players bring their own copy of the game.

A release is different from a test build. A test build is kept for 30 days for people to try (`.github/workflows/build.yml`, and
`PLAYTEST.md`). A release is meant to stay, and it's a promise that we know of no open security hole in it.

## Before you start

Read `RELEASE-BLOCKERS.md`. If anything is listed there, the workflow will refuse, and it's right to: fix those things first.

Then run the check that only runs before a release, on the commit you'll release: the tip of `avpx_main`. The release refuses
without a pass of it on that exact commit (`tools/check-release.ps1`):
- **The take-out lists are no longer asked for** (the owner, 2026-11-26: "we already ruled take out tests on code we still need to do extensive refactor and code debt are pointless"). The **Take-outs** workflow stays, by hand only, for
  anyone who wants a list run.
- **A full scan of the vcpkg libraries:** Actions, **Snyk**, Run workflow, on `avpx_main`. Run by hand, it always builds and scans the
  libraries in full; its "Build the vcpkg libraries" job has to pass. The owner's ruling R-BLD-12 (2026-11-14): "the release is where
  all is gated". A pull request or a merge scans the libraries in full only when a library file changed, so this is where a new
  advisory against a library we already pin is caught.

## Making one

1. On GitHub, go to **Actions**, then **Release**, then **Run workflow**. Leave the branch on `avpx_main`, and type a version: three plain
   numbers, such as `1.0.0`, or for an alpha or a beta of a version, those, then `-alpha.` or `-beta.` and its number, such as
   `1.0.0-alpha.0` or `1.0.0-beta.0`.
   - A version's tag is `v` and its numbers, such as `v1.0.0`, and its downloads are `AvPx-1.0.0-win-x64-DirectX9.zip`, `AvPx-1.0.0-win-x64-OpenGL.zip` and `AvPx-1.0.0-linux-x64-OpenGl.tar.gz`.
   - An alpha's or a beta's tag is `v` and its version too, such as `v1.0.0-alpha.0` or `v1.0.0-beta.0`. Its downloads are
     named by the alpha's or the beta's name and number, `AvPx-alpha0-win-x64-DirectX9.zip` or `AvPx-beta0-win-x64-DirectX9.zip` (and the same with `OpenGL`, and the Linux one), and it's marked as a pre-release.
   - **The order is a version's alphas, then its betas, then the version** (the owner, 2026-12-01: releases start again from alpha.0):
     `1.0.0-alpha.0`, `1.0.0-alpha.1` and so on, then `1.0.0-beta.0`, `1.0.0-beta.1` and so on, then `1.0.0`. A version can skip its
     alphas or its betas, but never go back: once it has a beta, the check refuses an alpha of it, and once `v1.0.0` is out, it refuses
     an alpha or a beta of it. The next ones are of a newer version, such as `1.0.1-alpha.0` or `1.1.0-alpha.0`.
   - **An alpha's or a beta's number is the next one.** A version's first alpha is `-alpha.0`, then `-alpha.1`, and so on, as many in a day
     as you need, and its betas are counted the same way on their own, from `-beta.0`. The check reads the tags and releases already on
     GitHub, and refuses a number that's been used, one below the highest, or one that skips ahead (the user's ruling, 2026-11-08).
   - A draft you delete doesn't count, so its number is free again. A draft that's still waiting holds its number: the run refuses to make
     a second one, so publish or delete it before the next alpha or beta.
   - Nothing else is taken: no `v` in front (the tag adds it), no `0` in front of a number (`1`, not `01`, so one version can't be written
     two ways), at most 6 digits in each of the three numbers and 4 in an alpha's or a beta's, so `-alpha.9999` and `-beta.9999` are a
     version's last. Each wrong way is refused with its own reason.
   - The first beta was named `betarelease` and its day, `betarelease20261107`, which allowed one a day. That name isn't taken any more.
     The one published that way stays as it is.
2. The first job checks whether this commit may be released. If it refuses, the last lines of its log say why, starting `REFUSED:`.
   `tools/check-release.ps1`, `tools/check-hudson-asleep.ps1`, `tools/check-online-play.ps1` and `tools/check-new-functions.ps1` are the full list of what it checks. Nothing has been
   built or published at this point.
3. The second job builds the game and checks the package. `tools/check-release-package.ps1` is the list of what it looks for. The first
   build on a clean machine takes a while, because the libraries are built from source.
4. The third job sends the zip to VirusTotal, which runs about 70 virus scanners on a file, and every program inside the zip on its own (a
   program is a file whose first two bytes are "MZ", whatever its name; every other file is covered by the zip's own scan), and waits for
   their answers. One line of its log says which files went alone and which the zip covered. It waits for you first: GitHub shows
   **Review deployments**, because the VirusTotal key is kept in the `release` environment. Approve it.
   - If an answer can't be trusted (not the shape VirusTotal's answers are, about another file, or from fewer than 20 scanners), the run stops
     there, red, and no draft is made. Its log says why, starting `REFUSED:`. `tools/check-virustotal.ps1` is the list of what it checks.
   - If any scanner flags the zip or a program, the run stops there, red, and no draft is made: a release ships only at zero findings, on
     the zip and on every program in it (the owner, 2026-11-21; it takes the place of the 2026-11-08 ruling that made a draft saying so).
     The log names what was flagged. Leave the flagged part out or fix it, and run again.
5. The fourth job waits for you too. Approve it, and it makes a draft release. Its text says what VirusTotal found, with the link to the
   report. It checks the zip's counts again first, and makes no draft if any scanner flagged it.
   - **Approve it within a day of the build.** The package the build made is kept for one day (`retention-days: 1` in `release.yml`), and
     this job downloads it after you approve. A day later it's gone, and the job stops with no draft. Nothing is harmed: start the run
     again.
6. Go to **Releases** and open the draft. Nobody without write access can see it. Check the commit it names, write what changed, and try the
   zip if you can.
   - **For an alpha or a beta, the text gives the install steps first, then a short list of what's fixed or added** (the user's ruling,
     2026-11-08, for a beta; an alpha is read the same way since releases started again from alpha.0, 2026-12-01).
     The install steps are the ones in `PLAYTEST.md`, which testers also get inside the zip.
7. Press **Publish release**. That's the moment it's public, and GitHub makes the tag then. If you've turned on immutable releases, as below,
   it can't be changed after that, so a mistake means a new version number.

If you decide against it, delete the draft. Nothing else was made, so the version number is still free. VirusTotal keeps the zip it was
sent: anyone with VirusTotal's paid access can download it. It's a build of open-source code, so that gives away nothing that isn't public.

## What it can't prove

The checks run on GitHub's machines, and their own machine may have a copy of a file a player's doesn't. Nothing here starts the game
itself on a clean Windows, so a person has to. `RELEASE-BLOCKERS.md` lists that until someone has done it the first time. Do it again for
each release, with the zip from the draft, before you press Publish.

## When Microsoft fixes its C runtime

The game and every library built for it take Microsoft's C and C++ runtime from Microsoft's own DLLs: the /MD switch, and
`vcpkg-overlay-triplets/x86-windows.cmake`. (It was built into them for a day, as /MT, until Bitdefender flagged the game built that way and the
user ruled it out: issue #111, card STATIC-UNDO-1, #125.) The runtime has two parts, and Microsoft fixes them in two different ways:

- **The Universal C runtime** (`ucrtbase.dll`) is part of Windows 10 and 11, so Windows Update fixes it, and the release has nothing to do.
- **The C++ part**, `vcruntime140.dll` and the C++ standard library's `msvcp140*.dll`, goes out in the release, beside the game in `bin`, so that
  a tester installs nothing. `tools/build-and-package.ps1` copies it from the redistributable folder of the Visual Studio that built the
  game, and `licences/README.txt` in the package names its version. Windows looks in the game's own folder first, so those copies are the
  ones the game uses, and Windows Update can't fix them: it only fixes the copies Microsoft installed itself.

So when Microsoft announces a security fix in the Visual C++ runtime (vcruntime, the C++ standard library, or the start-up code that every
program built with it carries inside itself), our release still has the hole until we build again with a Visual Studio that has the fix.
So:

1. Update GitHub's runner image, or the pinned Visual Studio version, to one with the fixed runtime.
2. Make a new release from the same commit, or a newer one, and publish it.
3. Say in the release notes which Microsoft fix it carries.

Until that new release is out, the old one counts as having an open hole, and `RELEASE-BLOCKERS.md` says so (AvP Tao #1).

## Building on a machine without vcpkg

The game's libraries are normally built by vcpkg from our pinned ports, as part of the build. A machine where vcpkg can't download sources
can't do that, so it takes the libraries GitHub built, once, and checks them before using them:

1. The owner starts **Build** by hand (Actions, "Run workflow", on avpx_main). It builds only scanned code on avpx_main, and it keeps the
   libraries it built as the artifact **libraries**, for a week. The run's log lists a SHA-256 for every file ("List the libraries'
   hashes"), the hash of that list ("The list itself: ..."), and the artifact's own hash ("Say the libraries' artifact hash"). It also records
   how the list was made, so that GitHub can vouch for it later ("Record how the libraries were built").
2. Whoever is allowed to go online downloads it: `gh run download <run number> --repo Melanikus/AvP -n libraries -D
   <folder>\vcpkg_installed\x86-windows`.
3. Before anything uses it, check it. If any of these fails, delete it all and don't use it.
   - `gh attestation verify <folder>\vcpkg_installed\x86-windows\SHA256SUMS.txt --repo Melanikus/AvP` must say the list was made by
     this repository's Build workflow.
   - The list's own hash must be the run log's "The list itself".
   - Every file must have the hash the list gives it, with no file missing and none extra.
4. Build against it with `/p:VcpkgManifestInstall=false /p:VcpkgApplocalDeps=false "/p:VcpkgInstalledDir=<folder>\vcpkg_installed\\"`.
5. It's never committed. Fetch it again when `vcpkg.json`'s baseline, an overlay port or the triplet changes, because then it's no longer
   what the game is built against.

The 64-bit game's libraries (x64-windows, AvP issue #471; added 2026-12-18 for the AvP port) come the same way, from the same run, as the
artifact **libraries-x64**. Its log lines are "Build the 64-bit libraries" (every file's hash, and "The list itself"), "Say the 64-bit
libraries' artifact hash" and "Record how the 64-bit libraries were built". Download it with `-n libraries-x64 -D
<folder>\vcpkg_installed\x64-windows`, check it as in step 3, and build the x64 platform with the same `VcpkgInstalledDir`.

## How someone checks a copy they downloaded

- `SHA256SUMS` beside the zip has the zip's hash, and `SHA256SUMS.txt` inside the zip has the hash of every file in it.
- `gh attestation verify <the zip> --repo Melanikus/AvP` asks GitHub whether that file really came out of this repository's workflow.
- `BUILD.txt` inside the zip names the commit.
- A test build (Build workflow, artifact `avp-avpx_main`) has no zip hash of its own. Instead, Build records how the package's
  `SHA256SUMS.txt` was made ("Record how the package was built"), once a job that builds nothing has checked every file against it.
  `gh attestation verify SHA256SUMS.txt --repo Melanikus/AvP --cert-identity
  https://github.com/Melanikus/AvP/.github/workflows/build.yml@refs/heads/avpx_main --source-ref refs/heads/avpx_main --source-digest <commit> --deny-self-hosted-runners`
  asks GitHub whether that list came out of Build, on avpx_main, at that commit (all 40 digits), on GitHub's own machines. Without
  `--source-digest`, any older build of avpx_main would pass too. Then every file must have the hash the list gives it, with none
  missing and none extra, and `BUILD.txt` must say `avpx_main` and that commit. `tools/install-build.ps1` does all of it, with the
  commit of the run it downloaded.

## Reading a crash a tester sends

After a crash, the log's crash lines name each place as a program and a distance into it, such as `AvPx.exe+1A2B3C`. Look it up
in the `AvPx.map` kept with that build: it's the same program. The build makes `AvPx.exe`, and the package carries it as
`bin\AvPx.exe`, beside Steam's own `bin\AvP_Classic.exe`, which it never replaces (the owner, 2026-11-29: "From this release of AvPx
onwards our exe is AvPx.exe, we don't overwrite AvP_Classic.exe"). A crash from a build before beta.3 names `AvP_Classic.exe`: the
same program, renamed in those packages. A release keeps its map and symbols in its workflow run's
**release-symbols** artifact, and a test build in its **symbols** artifact. They're never in the package.

## What has to be set up on GitHub

The workflow file can't set these up for itself, and each of them is something a commit can't remove. If this project ever moves, set them up
again before the first release.

- **An environment called `release`,** under Settings, Environments. Add the owner as a required reviewer, so that the last two jobs wait for
  them. Leave "Prevent self-review" off, because the owner is also who starts the run. Under deployment branches, allow only `avpx_main`.
  **Turn "Allow administrators to bypass configured protection rules" off.** With it on, an admin could run the scan, which holds the
  VirusTotal key, and the last job, which can write to the repository, without the review these rules are there for.
- **The secret `VIRUSTOTAL_API_KEY`, in the `release` environment** (not the repository's own secrets), so that only a job under that
  environment can read it: the scan job. It's a VirusTotal account's API key; a free one allows 4 questions a minute and 500 a day, and a
  release asks a few dozen. GitHub never shows a secret again once it's saved, but anyone who can change the environment can replace it,
  so keep that to the owner.
- **A ruleset for tags matching `v*`,** that stops them being created, moved or deleted by anyone but a repository admin. The workflow never
  makes a tag. The owner's press of Publish does.
- **Immutable releases,** under Settings, General, so that nothing can be swapped in after a release is published.
- **Actions defaults,** under Settings, Actions, General: workflows get read-only access unless they ask for more, they can't approve pull
  requests, and actions have to be pinned to a full commit hash.

## Why it's built this way

- **Started by hand from `avpx_main`, not by pushing a tag.** A workflow comes from the commit it runs on, so a tag could point at a commit with
  the checks taken out.
- **A list of blockers in the repository.** A machine can't know what we know is wrong, so we write it down where the machine can read it. A
  pull request that takes a line out is a visible decision.
- **Four jobs.** Building runs a great deal of other people's code, from the libraries' own build scripts. That job can't write to anything.
  The scan reads answers from outside, VirusTotal's, so it can't write either, and it's the only job with the VirusTotal key. The job that
  can write has no copy of the code and no build tools, and reads nothing from outside but the numbers the scan checked.
- **A draft.** So a person reads it before anyone else can see it.
- **AvPx's own drawing never flushes the main list mid-frame.** AvPx's water, waterfalls and rain ask the main list for room, and with none
  leave a shape out for that frame, counted in their log line. On 2026-11-29 the water's mid-frame flush drew the level's walls before the
  shadow and lamp pass (Derelict: 300 early flushes per 300 frames, then 0). The game's own writers keep their "make room first" by
  flushing. `tests/render_list_test.cpp` holds which rule each writer follows.
