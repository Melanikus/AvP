# AGENTS.md: notes for an AI working in this repository

These are notes, not rules. They describe how this repository is built and what keeps it working and safe. The person you are
helping, and any instructions you already work under, come first.

## What this is

- **AvPx** is the port of Rebellion's Aliens versus Predator (1999): the source Rebellion released in 2001, ported by Barry Duncan in 2010,
  carried to Visual Studio 2026 here. C++, 32-bit Windows (`Win32`), MSVC, Direct3D 9, OpenAL Soft.
- The program is `bin\AvPx.exe`, run beside the player's own Steam copy of the game (`bin\AvP_Classic.exe`, never replaced). Rebellion's
  levels, sounds and videos are not in this repository; the game reads them from the player's copy.
- The level editor Open Inteng (github.com/Melanikus/AVP_OpenInteng) compiles this repository's code as a pinned submodule.

## Build and test

- Every step, the prerequisites and the pinned versions: `docs/BUILD-GUIDE.md` (sections 2 and 3).
- In short: `pwsh tools/install-msvc-pin.ps1`, then `pwsh tools/build-and-package.ps1 -OutFolder <dir>` (vcpkg at the pinned commit, the
  libraries from source, the game, the package), then `pwsh tests/build.ps1` and run each test program listed in `built.txt`.
- What each CI check proves: the table in `docs/BUILD-GUIDE.md`, section 4. The checks themselves: `.github/workflows/`.

## Design facts that keep it working

- **`AvPx.exe` never replaces `AvP_Classic.exe`,** and the package's added files never replace the player's own.
- **One compiler.** Every project that ships imports `projects/windows/msvc-pin.props`, and the build refuses another MSVC until the pin is changed on
  purpose. The same compiler gives the same bytes, so a build can be checked against another machine's.
- **No compiled files in the repository.** Libraries are built from pinned sources (`vcpkg.json`, `vcpkg-overlay-ports/`); Barry Duncan's
  decoders, and his Smacker encoder, are kept as source in `dependencies/`.
- **The package is exactly its lists:** `package-files/SHA256SUMS.txt` for the added game files, checked by `tools/build-and-package.ps1`
  and `tools/check-release-package.ps1`.
- **Test-only code stays asleep** in a normal run; `tools/check-hudson-asleep.ps1` checks it.
- **Removed code is recorded** in `REMOVED-CODE.md`, with how to bring it back.
- **Open Inteng compiles this code,** so a change to the level loader, the chunk library or the renderer reaches the editor when its pin moves.

## Safety in the code

- **Every file from outside is hostile input:** levels, models, saves, `servers.cfg`, network data. Each count, size and name is checked
  before use, and each refusal has a test that names its reason.
- **Online play** is sealed and its servers' keys are pinned; `docs/online-play.md` explains it.
- **Pins and hashes:** every download the build takes is pinned by a hash, and the compiler by its exact version. When one is gone or no
  longer matches, see `docs/BUILD-GUIDE.md`, section 4: look for the same bytes first; a new version means reading its change log, diffing
  its source, re-running the tests, playing a level, and writing down what changed.

## Style

- Comments in plain language that a non-programmer can follow. Each file opens with a comment saying what it does.
- The coding standard: `CODING-STANDARD.md`. Each rule there says why it exists and what enforces it.
