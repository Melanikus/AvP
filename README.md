# AvP

**AvPx**: Aliens versus Predator (1999), built with Visual Studio 2026.

It's based on Barry Duncan's DirectX 9 port of the game. Thanks to Barry and his team for rescuing the game from abandonware status, and
for re-implementing its videos with open-source decoders (the original source had them disabled, as they used RAD's proprietary Bink and
Smacker code). Barry's page, http://homepage.eircom.net/~duncandsl/avp/, is gone; the Wayback Machine (web.archive.org) keeps it.

**Aliens versus Predator was created by Rebellion, who own it.** Its source code is copyright (c) 1999-2000 Rebellion, may not be used for
commercial purposes, and comes with Rebellion's credit and licence: see `License.txt`.

## Building it

From a clean copy, in PowerShell 7 (`pwsh`), with Visual Studio 2026 and its C++ tools installed:

```
git clone https://github.com/Melanikus/AvP.git
cd AvP
pwsh tools/install-msvc-pin.ps1
pwsh tools/build-and-package.ps1 -OutFolder <a folder>
```

The first build takes a while: vcpkg builds every library from its pinned source. No `.lib` or `.dll` is kept in this repository. Barry
Duncan's decoders are in `dependencies/` as source. The game itself is `bin\AvPx.exe`, run beside Steam's own `bin\AvP_Classic.exe`, which
it never replaces.

`docs/BUILD-GUIDE.md` has every step, what is pinned, and what to do when a tool or a library has moved on.

## Pull requests

A pull request into `avpx_main` runs three checks from `.github/workflows`: Game build, Tests and Snyk (the security scans). Take-outs
is run by hand: it breaks one thing at a time in a copy of the code and checks that the tests notice. If it fails, `tests/takeouts/README.md`,
under "When the Take-outs check fails", says what to do.

## Where to read next

- `docs/BUILD-GUIDE.md`: how to build this years from now, what's pinned, and what each check proves.
- `AGENTS.md`: notes for an AI working in this repository.
- `PLAYTEST.md`: playing a test build. `docs/online-play.md`: how online play works.
- `CODING-STANDARD.md`: how code is written here, and why. `REMOVED-CODE.md`: what was removed, and how to bring it back.
- `License.txt`: Rebellion's terms and the notices of the code that came after.
