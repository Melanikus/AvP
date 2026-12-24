# Building AvPx, years from now

Technical notes for whoever builds this next, and for the AI doing the work. Written 2026-12-02.

**The goal:** a working, safe build of the game that still runs 10 or 20 years from now, after the tools and libraries used here have
moved on or are gone.

**History, in one line:** Rebellion made Aliens versus Predator in 1999 and released its source code in 2001. Barry Duncan ported it to
modern Windows in 2010. AvPx carried that port to Visual Studio 2026 in 2026.

Nothing here is a rule. It's what worked, and why.

## 1. What you are building

- **AvPx** is that port: C++, a 32-bit Windows program (`Win32`), built with Microsoft's C++ compiler (MSVC), drawing with Direct3D 9,
  playing sound through OpenAL Soft and videos through Barry Duncan's Smacker and Bink decoders.
- **It runs beside the game you own.** The program is `bin\AvPx.exe`, next to Steam's own `bin\AvP_Classic.exe`, which it never replaces.
  It reads the player's own copy of the game for Rebellion's levels, sounds and videos; none of those are in this repository.
- **The package also adds files the player's copy lacks** (pictures, models, sounds), from `package-files/`, each listed with its SHA-256
  in `package-files/SHA256SUMS.txt`. None of them replaces a file of the player's own game.
- **Licences:** Rebellion's terms for the game's code (non-commercial use, with their credit kept) and the notices of the code that came
  after are in `License.txt`. Barry Duncan's decoders and his Smacker encoder carry their `COPYING` files in `dependencies/`. The
  libraries vcpkg builds carry their own licences, and `notices/` holds the rest the package ships with.

## 2. What was pinned, as of 2026-12-02 (`avpx_main` at 519feb4f)

Everything the build takes from outside is pinned by an exact version and a hash, the compiler by its exact version. These files are the
source of truth; this table is only their summary.

| What | Pinned to | Where the pin lives |
|---|---|---|
| The compiler (MSVC) | toolset folder 14.51.36231, compiler build 36263 (the third number of `cl.exe`'s and `link.exe`'s version) | `projects/windows/msvc-pin.props`, installed by `tools/install-msvc-pin.ps1` |
| Visual Studio | 2026, with "Desktop development with C++" | `projects/windows/AvP.sln` |
| vcpkg (the library builder) | commit `afa249f12f52ed8a3b919f195495ba8b330288d1` | `vcpkg.json`, `builtin-baseline` |
| OpenAL Soft (sound) | 1.25.2, source by SHA-512 | `vcpkg-overlay-ports/openal-soft/` |
| fmt (text formatting) | 12.2.0, source by SHA-512 | `vcpkg-overlay-ports/fmt/` |
| ENet (network) | 1.3.18, source by SHA-512 | `vcpkg-overlay-ports/enet/` |
| pthreads (threads) | 3.0.0, source by SHA-512 | `vcpkg-overlay-ports/pthreads/` |
| mlkem-native, mldsa-native (online encryption) | 2.0.0 each, source by SHA-512 | `vcpkg-overlay-ports/` |
| D3DX9 (Microsoft's DirectX 9 helper library) | the version vcpkg's baseline gives (`dxsdk-d3dx`) | `vcpkg.json` |
| libsmackerdec, libbinkdec (Barry Duncan's video decoders) | kept as source | `dependencies/` |
| The package's own game files | each by SHA-256 | `package-files/SHA256SUMS.txt` |
| Each CI step's outside action | a full commit hash, with its version in a comment | `.github/workflows/*.yml` |

## 3. Building it, step by step

**What the machine needs:** Windows, Git, Visual Studio 2026 with "Desktop development with C++", PowerShell 7 (`pwsh`), and a network
connection the first time (vcpkg downloads each library's source).

1. **Get the code:** `git clone https://github.com/Melanikus/AvP.git`, branch `avpx_main`.
2. **Install the pinned compiler:** `pwsh tools/install-msvc-pin.ps1`. The build stops, saying why, if a different compiler is used: the
   same compiler makes the same bytes, so two builds of one commit can be compared.
3. **Build the game and its package:** `pwsh tools/build-and-package.ps1 -OutFolder <a folder>`. It fetches vcpkg at the pinned commit,
   builds the libraries from source, builds the game, and leaves the program, its libraries, the shaders, the notes, each library's licence
   and a list of every file's SHA-256 in `<a folder>`. It's the same script every pull request runs. `-UseVcpkgAt <path>` uses a vcpkg you
   already have (it still downloads the libraries' sources). The first build on a clean machine takes a while.
   - Or, from a Visual Studio developer prompt: `msbuild projects\windows\AvP.sln /p:Configuration=Release /p:Platform=Win32`. The program and
     its DLLs land in `projects\windows\Win32\Release`.
4. **Check the package:** `pwsh tools/check-release-package.ps1 -Package <a folder> -Commit <the commit>`.
5. **Run the unit tests:** `pwsh tests/build.ps1` builds each test (a `tests/*.cpp` and its `.args` file) into a small program that returns
   0 only if every check in it passed. `built.txt` in the output folder lists them; run each. `tests/build.ps1 -Only <name>` builds one.
   The shaders are checked by `pwsh tests/compile-shaders.ps1`.
6. **Play it:** copy the package into a COPY of your game's folder (so `bin\AvPx.exe` sits beside `bin\AvP_Classic.exe`), start
   `bin\AvPx.exe`, and play a level. `PLAYTEST.md` has the tester's version of these steps. The game's log is
   `Documents\My Games\Aliens versus Predator\avp_log.txt`.

**Building with no network for vcpkg:** build the libraries once on a machine that can (step 3 leaves them in `vcpkg_installed\x86-windows`),
keep a SHA-256 list of every file, check the list before using them, and build against them with
`/p:VcpkgManifestInstall=false /p:VcpkgApplocalDeps=false "/p:VcpkgInstalledDir=<folder>\vcpkg_installed\\"`. Build them again whenever the
vcpkg commit, an overlay port or the triplet changes. `RELEASING.md` has the version the project used, through GitHub's artifacts.

**Reading a crash:** the log's crash lines name each place as a program and a distance into it (`AvPx.exe+1A2B3C`). Look it up in the
`AvPx.map` from the same build: the distance is from the program's start, and the map's `Rva+Base` column adds the preferred load
address its header gives, so add that address first.

## 4. When a pin no longer works (for you, and for your AI)

Some downloads will be gone, moved or changed. A hash check is the only thing that tells you the code you got is the code that was built
and checked, so a mismatch is a question worth answering rather than a step to skip. How you answer it is up to you and the person you're
helping.

**A download is gone** (a library's release, vcpkg's commit, a CI action):
1. Look for the SAME version elsewhere: the project's own archive, a mirror, a distribution's source package, a software heritage archive.
2. Check its hash against the one pinned here. The same hash means the same bytes: carry on.
3. If you can't find the same bytes, you're choosing a NEW version. It goes best done on purpose, by the steps below. If you build with
   "whatever is there now", say so, so the people who use your build know what's in it.

**A hash doesn't match:** find out why before you build. A file that changed under the same name can be an honest re-release or someone's
tampering, and the hash alone can't tell you which. Diff the two sources (the files, not the archives); the differences you can't explain
are the ones worth a closer look.

**Moving to a newer version of a library:**
1. Read its change log and security notices between the pinned version and the new one.
2. Diff the source, especially whatever reads files, network data or input.
3. Update the version and hash in `vcpkg-overlay-ports/<name>/`, build, and run the unit tests.
4. Play a level, and try what the library does (sound for OpenAL Soft, online play for ENet and the encryption libraries).
5. Write down what changed and why, next to the pin.

**The compiler is gone:** use the closest MSVC that still builds 32-bit Windows programs, and change `projects/windows/msvc-pin.props` on purpose (the
build refuses any other compiler until you do). A new compiler makes different bytes; prove the result with the unit tests and a level played.

**A scanning service is gone** (the project used Snyk for its code and libraries, VirusTotal for its released programs): what they proved
was no known flaw pattern in the code, no known-vulnerable library on release day, and zero antivirus findings on what was shipped.
Whatever does the same in your time will serve.

**Direct3D 9 is gone:** a translation layer from Direct3D 9 to a newer graphics API is the likely road; porting the renderer
(`avpx/renderer/shared/d3d_render.cpp` and its neighbours) is the other.

**What each CI check proved**, so you can prove the same thing another way if its tool is gone:

| Check (workflow: job) | What it proved |
|---|---|
| `game-build.yml`: Build the game | `tools/build-and-package.ps1` builds the game and its package from a clean copy, `tools/check-release-package.ps1` checks the package, and the package's programs are tried. The same job builds the Windows OpenGL program and checks what it imports. |
| `game-build.yml`: Build the 64-bit game | The 64-bit libraries, then the 64-bit game and its package, built and checked the same way. |
| `game-build.yml`: The Linux build's pinned sources are the Windows build's | The Linux builds fetch their own pinned archives (`cmake/linux_pinned_inputs.cmake`, each SHA-512-checked against its portfile before it is unpacked), and what they make is byte for byte what the Windows build has. |
| `tests.yml`: Unit tests (the checks and the build of every test in one job, then the parts), the release checks | Every unit test passes; the test-only code stays asleep in a normal run (`tools/check-hudson-asleep.ps1`); the online-play rules hold (`tools/check-online-play.ps1`); the shaders compile. |
| `tests.yml`: Tests under the address sanitizer | The tests pass again with every memory access checked. |
| `snyk.yml`: Snyk Code, Snyk Open Source, the vcpkg libraries | No finding in the code, no known-vulnerable library, and the libraries scanned whenever they change. |
| `takeouts.yml`: Take-outs (by hand) | Breaks one guarded rule at a time in a copy of the code, and checks that a test notices. |
| `build.yml`: Make a test build (by hand) | Builds the package from `avpx_main` and records how, so a downloaded copy can be checked against it. |
| `release.yml`: check, build, scan, draft (by hand) | The commit may be released; the package; zero VirusTotal findings on the zip and every program in it; then a draft release, published by hand. |

## 5. Safety in the code

How the code protects its players, so a change can keep it that way.

- **Level files, models and saves are hostile input.** The loader checks every count, size and name before use and refuses what breaks its
  rules. Damaged-file tests and the address sanitizer cover the loader. If you change the reader, those checks are worth keeping.
- **Online play** uses a sealed protocol, servers with pinned keys, and a `servers.cfg` that is read as hostile. `docs/online-play.md`
  explains it.
- **The game never replaces the player's files.** It runs as `AvPx.exe` beside Rebellion's program, and its added files sit beside theirs.
- **Test-only code** (the test bot and its hooks) does nothing in a normal run; `tools/check-hudson-asleep.ps1` checks that.

## 6. How it's laid out

- `avpx/`: the game's own code, in 5 folders: `avpx/engine/`: what the game is built on (`core/`, `files/`, `film/`, `maths/`, `memory/`,
  `network/`, `sound/`, `text/`, `world/`); `avpx/game/`: the game itself (`alien-paths/`, `creatures/`, `effects/`, `hud/`,
  `level-objects/`, `levels/`, `main/`, `menus/`, `player/`, `weapons/`, `weather-water/`); `avpx/platform/`: the layer that talks to the
  operating system (`linux/`, `shared/`, `windows/`); `avpx/renderer/`: the drawing code (`direct3d9/`, `none/`, `opengl/`, `shared/`);
  `avpx/testing/`: the test bot and other code that is only for tests (`hudson/`, `support/`). `avpx/game/alien-paths/ALIEN-WAYS.md`
  explains how the aliens find their way over walls and ceilings.
- `projects/windows/`: the project files. `dependencies/`: Barry Duncan's decoders, and his Smacker encoder (which the level editor builds,
  not the game), as source. `vcpkg-overlay-ports/`: the pinned libraries.
- `avpx/shaders/hlsl/`: the Direct3D 9 shaders, and `avpx/shaders/glsl/`: the OpenGL ones (the package puts both in the game's own shader
  folder). `package-files/`: the game files the package adds. `notices/`: licences the package ships with.
- `tests/`: the unit tests and their build script. `tools/`: the build, package and check scripts, each saying what it does at its top.
- `REMOVED-CODE.md`: what was taken out of the 1999 code, and how to bring it back. `RELEASING.md`: how a release was made.

## 7. Traps

- **A decimal comma.** Windows set to a language with a decimal comma prints `0,54`. A script that prints numbers needs a fixed culture.
- **Line endings.** Some tools quietly turn Windows line endings into Unix ones. Check after any scripted edit.
- **One Direct3D 9 program at full screen takes the device.** A second Direct3D program can't start its renderer meanwhile.
- **The game keeps only its last six logs.** `avp_log.txt` is this run's; each start moves the others along: `avp_log.1.txt` is the run
  before, up to `avp_log.5.txt`, and the oldest goes. Copy a log to keep it longer.
- **Antivirus programs may flag programs you build yourself** (test programs and small tools especially). Building in a folder the
  antivirus is told about helps; only your own builds go in it, never a download.

## 8. Words

| Word | Meaning |
|---|---|
| RIF | A level file (`.rif`), built of named chunks. |
| Module | A room or area of a level. |
| Strategy | An object's behaviour: a door, a switch, a generator. |
| Alien ways | The paths aliens take over floors, walls and ceilings ("floor is lava": aliens prefer walls and ceilings). |
| Stock | Exactly the files Steam's copy of the game holds. |
| Hudson | The test bot: a marine that plays levels by itself, asleep in a normal run. |
| Package | What a player unzips into their game folder: `bin\AvPx.exe`, its libraries, shaders and the added files. |
