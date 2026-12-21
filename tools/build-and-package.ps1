<#
Builds the game from a clean copy of the repository and makes the package a tester gets. Nothing else builds it this way.

There is one script so that there's one way of doing it: every pull request runs this (game-build.yml), and the owner's test build
runs this too (build.yml). So a pull request proves the very steps a test build will take, before anything is merged. Without this,
the first time those steps ran would be after the merge.

It fetches vcpkg at the commit vcpkg.json names, so the libraries can't drift, and builds them from their source if there's no copy
of them already saved on the machine. The first build on a clean machine takes a while.

What it leaves in -OutFolder: the program, its libraries, the shaders, the notes, each library's licence, and a list of every file's hash.

WHAT GOES ON THE NETWORK, so that nobody is surprised when security software asks: git fetches vcpkg from github.com. vcpkg's bootstrap
then runs its own scripts\tls12-download.exe to fetch vcpkg.exe from github.com. And vcpkg.exe fetches each library's source and the
tools to build it. The programs are all Microsoft's own, and vcpkg's list is at the commit vcpkg.json names, but on your
own machine they'll look like unknown programs going online.

-UseVcpkgAt is for trying this on your own machine with a vcpkg you already have, such as the one inside Visual Studio. It skips the
first two of those, not the third. The checks don't use it: they always fetch the pinned one.

-Platform is the Windows the game is built for: x86 (32-bit, every release so far, and what this builds when it isn't given) or x64
(64-bit, AvP issue #471; added 2026-12-18 for the AvP port). It chooses vcpkg's triplet (x86-windows or x64-windows), the solution's
platform (Win32 or x64) and Microsoft's runtime folder (x86 or x64); everything else is the same.

-LibrariesOnly builds vcpkg's libraries and nothing of the game (added 2026-12-18 for the AvP port): the test build (build.yml) keeps the 64-bit
game's libraries so, for a machine that can't build them (RELEASING.md, "Building on a machine without vcpkg"), and every pull request's Game build
runs the same line. They go into -OutFolder, which is then vcpkg's install folder (they land in <-OutFolder>\<triplet>), and not into the
repository's vcpkg_installed, so nothing this does can touch the libraries a game build in the same run was made with. A list of every file's
hash, SHA256SUMS.txt, is written beside them.

-OpenGL makes the package of the game that draws with OpenGL (added 2026-12-21 for the AvP port, for the beta's Windows OpenGL download): the
same build of the libraries and of AvP.sln, then projects/windows/AvPGL.vcxproj, whose AvPxGL.exe goes into bin as AvPx.exe, so a player
starts the same name whichever download they took. Its bin is held to tools/package-programs-opengl.txt, which has no D3DX: OpenGL is part
of Windows, and nothing in that package uses Microsoft's d3dx9_43.dll or D3DCompiler_43.dll, so they and their licence stay out. Its
shaders folder holds the OpenGL shaders only (shaders/glsl), the ones that program reads. Everything else is the Direct3D package's.

-LinuxInputsFolder <folder> also leaves there what the Linux build needs from this one (added 2026-12-21 for the AvP port): in <folder>\downloads
the three pinned archives vcpkg downloaded and checked (OpenAL Soft, fmt and fmt's patch; cmake/openal_soft.cmake checks each one's SHA-512
against the portfiles again), and in <folder>\include the headers of the three libraries we patch, as they are after our patches (ENet,
ML-DSA, ML-KEM). Archives and headers only: nothing compiled.
#>
param(
    [Parameter(Mandatory = $true)][string]$OutFolder,
    [string]$UseVcpkgAt = '',
    [ValidateSet('x86', 'x64', IgnoreCase = $false)][string]$Platform = 'x86',
    [switch]$LibrariesOnly,
    [switch]$OpenGL,
    [string]$LinuxInputsFolder = ''
)

$ErrorActionPreference = 'Stop'

# -LibrariesOnly builds no game, so there is no package for -OpenGL to change and no headers yet for -LinuxInputsFolder to take
if ($LibrariesOnly -and ($OpenGL -or $LinuxInputsFolder)) { throw '-LibrariesOnly builds no game: it takes neither -OpenGL nor -LinuxInputsFolder' }

# The Linux build's inputs never go into the package: a folder inside -OutFolder (or -OutFolder itself) would put them in it and in its list of hashes
if ($LinuxInputsFolder) {
    $packageFull = [System.IO.Path]::GetFullPath($OutFolder).TrimEnd('\', '/')
    $linuxFull = [System.IO.Path]::GetFullPath($LinuxInputsFolder).TrimEnd('\', '/')
    if ($linuxFull -ieq $packageFull -or $linuxFull.StartsWith($packageFull + '\', [System.StringComparison]::OrdinalIgnoreCase) -or $linuxFull.StartsWith($packageFull + '/', [System.StringComparison]::OrdinalIgnoreCase)) {
        throw "-LinuxInputsFolder $LinuxInputsFolder is inside the package's folder, -OutFolder ${OutFolder}, so give it a folder of its own"
    }
}

$repository = Split-Path -Parent $PSScriptRoot
Set-Location $repository

# The platform's names in each tool: vcpkg's triplet, and MSBuild's platform, which calls x86 Win32 (it is also the name of the output folder)
$triplet = "$Platform-windows"
$msbuildPlatform = if ($Platform -ceq 'x86') { 'Win32' } else { 'x64' }

# --- THE ONE COMPILER (projects/windows/msvc-pin.props says why: alpha.3 shipped what a newer runner compiler made, never what had been scanned). On GitHub's
# runner it is installed here, from Microsoft's own installer (tools/install-msvc-pin.ps1); on anyone else's machine it is only checked, and the
# build stops if it is missing: this script never changes the Visual Studio of a machine it doesn't own. The libraries (vcpkg's triplet), the
# game and its DLLs (each project imports msvc-pin.props) and the runtime DLLs below all come from that one MSVC.
. (Join-Path $PSScriptRoot 'msvc-pin-version.ps1')
$msvcPin = Get-MsvcPinVersion $repository
$pinArguments = if ($env:GITHUB_ACTIONS -eq 'true') { @() } else { @('-ListOnly') }
& (Join-Path $PSScriptRoot 'install-msvc-pin.ps1') @pinArguments
if ($LASTEXITCODE -ne 0) { throw "MSVC $msvcPin, the one this project builds with, isn't on this machine (tools/install-msvc-pin.ps1 said why, above)" }

# --- THE SAME BYTES EVERY TIME (Frost 2026-11-22, Bishop 2's order after AvPx #288 and #289): before anything is built, every project the game's
# solution builds, and vcpkg's triplet, must still have the switches that make one commit build to the same files twice, so what VirusTotal scanned
# is what a player gets (tools/check-deterministic-build.ps1 says what it asks and why).
& (Join-Path $PSScriptRoot 'check-deterministic-build.ps1')
if ($LASTEXITCODE -ne 0) { throw "a project or the triplet lost a switch that makes the build the same every time (tools/check-deterministic-build.ps1 said which, above)" }

# --- vcpkg, at the manifest's baseline. bootstrap-vcpkg fetches vcpkg.exe from GitHub over HTTPS and runs it: it checks no hash and no signature.
$baseline = (Get-Content vcpkg.json -Raw | ConvertFrom-Json).'builtin-baseline'
# It goes to git, so it has to be a commit's full hash first: a value starting with a dash would be read by git as an option (BASELINE-1, added 2026-11-07)
if ("$baseline" -cnotmatch '^[0-9a-f]{40}$') { throw "vcpkg.json's builtin-baseline isn't a commit's full hash: $baseline" }
$temporary = if ($env:RUNNER_TEMP) { $env:RUNNER_TEMP } else { [System.IO.Path]::GetTempPath() }
$vcpkgRoot = if ($UseVcpkgAt) { $UseVcpkgAt } else { Join-Path $temporary 'vcpkg' }

if (-not $UseVcpkgAt) {
    git init -q $vcpkgRoot
    git -C $vcpkgRoot fetch -q --depth 1 https://github.com/microsoft/vcpkg.git $baseline
    git -C $vcpkgRoot checkout -q FETCH_HEAD
    if ((git -C $vcpkgRoot rev-parse HEAD) -cne $baseline) { throw 'vcpkg is not at the manifest baseline' }

    # The likeliest step to fail on a machine that guards its network, so it says what happened in plain words. Older PowerShell treats
    # the error text bootstrap prints as a failure of its own, which is why this asks both ways.
    $bootstrapFailed = $false
    try {
        & (Join-Path $vcpkgRoot 'bootstrap-vcpkg.bat') -disableMetrics
        $bootstrapFailed = $LASTEXITCODE -ne 0
    }
    catch {
        $bootstrapFailed = $true
    }

    if ($bootstrapFailed -or -not (Test-Path (Join-Path $vcpkgRoot 'vcpkg.exe'))) {
        throw "vcpkg could not be set up, so nothing was built. Its bootstrap uses scripts\tls12-download.exe to fetch vcpkg.exe from github.com, and that download failed or was blocked. Don't retry this blindly: see what stopped it. On your own machine, -UseVcpkgAt can use a vcpkg you already have."
    }
}

# The game's project file looks here for vcpkg
$env:VCPKG_ROOT = $vcpkgRoot

# --- Which commit this is, for the log a tester sends us. The code carries on if this file isn't there, and it's never committed.
$commit = (git rev-parse --short HEAD)
Set-Content -Encoding Ascii -Path 'avpx\engine\core\build_commit.h' -Value "#define AVP_BUILD_COMMIT `"$commit`""

# --- The libraries, with vcpkg run here and not from inside the build. MSBuild reads everything vcpkg prints, and fails the build if a line
# looks like an error, even when vcpkg recovers. On the first run on a runner, one download mirror failed, vcpkg got the file from another and
# finished with success, and the build still stopped. vcpkg's own answer is the one that counts.
# With -LibrariesOnly they go into -OutFolder instead of vcpkg_installed, where the game's project looks for them (the top of this file says why).
$installRoot = if ($LibrariesOnly) { $OutFolder } else { Join-Path $repository 'vcpkg_installed' }
& (Join-Path $vcpkgRoot 'vcpkg.exe') install --triplet $triplet --x-install-root="$installRoot" --x-wait-for-lock --disable-metrics
if ($LASTEXITCODE -ne 0) { throw 'The libraries did not build' }

# --- -LibrariesOnly stops here, with the libraries in <-OutFolder>\<triplet> and the list of every file's hash beside them, SHA256SUMS.txt,
# made as the test build makes the 32-bit libraries' list (build.yml), so a copy downloaded later can be checked file by file.
if ($LibrariesOnly)
{
    $libraries = Join-Path $installRoot $triplet
    if (-not (Test-Path -LiteralPath $libraries -PathType Container)) { throw "vcpkg said the libraries were built, and $libraries isn't there" }
    $libraries = (Resolve-Path -LiteralPath $libraries).Path
    $list = Join-Path $libraries 'SHA256SUMS.txt'
    # The hashes are worked out first and written after: writing the list while the folder is being read would make it hash its own half-written file
    $hashes = @(Get-ChildItem -LiteralPath $libraries -Recurse -File | Where-Object { $_.FullName -ne $list } | Sort-Object FullName | ForEach-Object {
        '{0}  {1}' -f (Get-FileHash -Algorithm SHA256 -LiteralPath $_.FullName).Hash.ToLower(), $_.FullName.Substring($libraries.Length + 1).Replace('\', '/')
    })
    if ($hashes.Count -eq 0) { throw "$libraries holds no files" }
    $hashes | Out-File -Encoding ascii -LiteralPath $list
    Get-Content -LiteralPath $list
    'The list itself: ' + (Get-FileHash -Algorithm SHA256 -LiteralPath $list).Hash.ToLower()
    exit 0
}

# --- The game. The libraries are already there, in the folder the project looks in, so the project doesn't need to install them again.
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$msbuild = & $vswhere -latest -products * -requires Microsoft.Component.MSBuild -find 'MSBuild\**\Bin\MSBuild.exe' | Select-Object -First 1
if (-not $msbuild) { throw 'MSBuild was not found' }

# --- Which build this is, for the top of the game's log (avpx/engine/core/build_identity.cpp). The release workflow gives a version in VERSION; every
# other build is a test build. Only what tools/check-release.ps1 lets through is written, in the same three forms, letter for letter:
# three numbers with dots between, such as 1.0.0, or an alpha or a beta, those and -alpha. or -beta. and its number, such as 1.0.0-alpha.0
# or 1.0.0-beta.0. So nothing in it can break the C++ it goes into. Never four numbers: the log leaves out anything that looks like a
# network address (log_files.h).
$commit = (git rev-parse HEAD).Trim()
if ($commit -cnotmatch '^[0-9a-f]{40}$') { throw "The commit doesn't look like one: $commit" }
$version = if ($env:VERSION -and ($env:VERSION -cmatch '^(0|[1-9][0-9]{0,5})\.(0|[1-9][0-9]{0,5})\.(0|[1-9][0-9]{0,5})\z' -or $env:VERSION -cmatch '^(0|[1-9][0-9]{0,5})\.(0|[1-9][0-9]{0,5})\.(0|[1-9][0-9]{0,5})-alpha\.(0|[1-9][0-9]{0,3})\z' -or $env:VERSION -cmatch '^(0|[1-9][0-9]{0,5})\.(0|[1-9][0-9]{0,5})\.(0|[1-9][0-9]{0,5})-beta\.(0|[1-9][0-9]{0,3})\z')) { $env:VERSION } else { 'a test build, not a release' }
@(
    '// Written by tools/build-and-package.ps1 for this build. Not in the repository.'
    "#define AVP_RELEASE_VERSION `"$version`""
    "#define AVP_RELEASE_COMMIT `"$commit`""
) | Out-File -Encoding ascii 'avpx\engine\core\build_version.h'

& $msbuild projects\windows\AvP.sln /nologo /v:minimal /m /p:Configuration=Release /p:Platform=$msbuildPlatform /p:VcpkgManifestInstall=false
if ($LASTEXITCODE -ne 0) { throw 'The game did not build' }

# The OpenGL program, with -OpenGL: from the same libraries and the same film libraries AvP.sln has just built, into its own folder (ReleaseGL)
if ($OpenGL) {
    & $msbuild projects\windows\AvPGL.vcxproj /nologo /v:minimal /m /p:Configuration=Release /p:Platform=$msbuildPlatform /p:VcpkgManifestInstall=false
    if ($LASTEXITCODE -ne 0) { throw 'The OpenGL program did not build' }
}

# --- The package: only what the game needs, plus a hash of every file so anyone can check their copy
New-Item -ItemType Directory -Force $OutFolder | Out-Null
$release = "projects\windows\$msbuildPlatform\Release"

# The package is laid out as the game folder is, so a tester unzips it over theirs. The game goes in bin as AvPx.exe, BESIDE Steam's own
# bin\AvP_Classic.exe, which it never replaces (the owner, 2026-11-29: "From this release of AvPx onwards our exe is AvPx.exe, we don't
# overwrite AvP_Classic.exe"), with its libraries beside it: Windows looks for a library in the program's own folder first, and D3DX
# looks there for D3DCompiler_43.dll. The shaders go at the top: the game reads them from the
# folder Steam starts it in, which is the game folder. Steam's "Verify integrity of game files" puts its own back. (2026-11-07.)
$programFolder = Join-Path $OutFolder 'bin'
New-Item -ItemType Directory -Force $programFolder | Out-Null
if ($OpenGL) {
    # The OpenGL program, named AvPx.exe, and every library of the build's folder but Microsoft's D3DX, which nothing in this package uses. Only those
    # two are left out, by name, so a library nobody expected still stops the build below, as it does the Direct3D package's.
    Copy-Item (Join-Path "projects\windows\$msbuildPlatform\ReleaseGL" 'AvPxGL.exe') (Join-Path $programFolder 'AvPx.exe')
    $direct3dOnly = 'd3dx9_43.dll', 'D3DCompiler_43.dll'
    Get-ChildItem -LiteralPath $release -File -Filter '*.dll' | Where-Object { $direct3dOnly -notcontains $_.Name } | Copy-Item -Destination $programFolder
}
else {
    Copy-Item (Join-Path $release 'AvPx.exe') (Join-Path $programFolder 'AvPx.exe')
    Copy-Item (Join-Path $release '*.dll') $programFolder
}

# --- Microsoft's C++ runtime, beside the game, so a tester installs nothing (card STATIC-UNDO-1, #125). The game and its libraries are built
# with /MD, so they take Microsoft's C and C++ runtime from DLLs. Windows 10 and 11 have the C part, the Universal C runtime, as part of
# themselves. They don't have the C++ part, vcruntime140.dll (and vcruntime140_1.dll for a 64-bit program) and the C++ standard library's
# msvcp140*.dll, so those are copied here, unchanged,
# from the redistributable folder of the Visual Studio that has just built the game: Microsoft lets a program carry them (licences/README.txt).
# Only what something in bin asks for is copied, and then what those ask for in turn, until nothing new is asked for.
# tools/check-package-imports.ps1 then refuses any that isn't on its list, isn't needed, isn't that very file, or isn't signed by Microsoft.
$visualStudio = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
$dumpbin = Get-Item -LiteralPath (Join-Path (Get-MsvcPinFolder $visualStudio $msvcPin) 'bin\Hostx64\x86\dumpbin.exe') -ErrorAction SilentlyContinue
if (-not $dumpbin) { throw "dumpbin was not found in MSVC $msvcPin" }

# Where Visual Studio keeps them: VC\Redist\MSVC\<version>\<x86 or x64>\Microsoft.VC<toolset>.CRT, at THE ONE COMPILER's version (msvc-pin.props): the
# runtime that goes with the compiler that built the game, not the newest one this machine has (Microsoft.VCRedistVersion.default.txt names
# that, which on GitHub's runner was 14.52's). tools/check-package-imports.ps1 finds it the same way, in the same lines.
$redistVersion = $msvcPin
$runtimeFolders = @(Get-ChildItem -Directory -LiteralPath (Join-Path $visualStudio "VC\Redist\MSVC\$redistVersion\$Platform") -Filter 'Microsoft.VC*.CRT')
if ($runtimeFolders.Count -ne 1) { throw "Visual Studio's redistributable folder for $redistVersion doesn't have exactly one Microsoft.VC*.CRT folder for $Platform" }
$runtimeFolder = $runtimeFolders[0].FullName

do {
    $copiedThisTime = 0

    foreach ($binary in @(Get-ChildItem -LiteralPath $programFolder -File | Where-Object { $_.Extension -in '.exe', '.dll' })) {
        $output = & $dumpbin.FullName /nologo /dependents $binary.FullName
        if ($LASTEXITCODE -ne 0) { throw "dumpbin could not read $($binary.Name)" }

        # The names are the only indented lines ending in .dll, as tools/check-package-imports.ps1 reads them. Only the runtime's C++ parts.
        foreach ($name in @($output | Where-Object { $_ -match '^\s+\S+\.dll\s*$' } | ForEach-Object { $_.Trim().ToLowerInvariant() })) {
            if ($name -notmatch '^(vcruntime|msvcp|concrt|vccorlib)[0-9a-z_]*\.dll$') { continue }
            if (Test-Path -LiteralPath (Join-Path $programFolder $name)) { continue }

            $from = Join-Path $runtimeFolder $name
            if (-not (Test-Path -LiteralPath $from -PathType Leaf)) { throw "$($binary.Name) needs $name, and it isn't in Visual Studio's redistributable folder, $runtimeFolder" }
            Copy-Item -LiteralPath $from -Destination (Join-Path $programFolder $name)
            "Microsoft's runtime: $name, because $($binary.Name) needs it, from $runtimeFolder"
            $copiedThisTime++
        }
    }
} while ($copiedThisTime -gt 0)

# --- The programs in bin are exactly those tools/package-programs.txt names (AvP issue #343, added 2026-12-01 by Melanikus (Dietrich) for
# the AvP port): every "always" one, and none it doesn't name. The build's Release folder can hold a library nothing here asked for (one a
# local build left, or a project added to AvP.sln), and *.dll above copies it all, so the build stops here rather than ship it.
# tools/check-release-package.ps1 holds a finished package to the same list. The listing asks for hidden files too (-Force), which
# Get-ChildItem otherwise leaves out. The OpenGL package (-OpenGL) is held to its own list, tools/package-programs-opengl.txt, in the same way.
$alwaysInBin = @()
$whenImportedInBin = @()
$programList = if ($OpenGL) { Join-Path $PSScriptRoot 'package-programs-opengl.txt' } else { Join-Path $PSScriptRoot 'package-programs.txt' }
$programListName = 'tools/' + (Split-Path -Leaf $programList)

foreach ($line in @(Get-Content -LiteralPath $programList)) {
    if ($line -match '^\s*(#|$)') { continue }
    if ($line -cnotmatch '^(always|when-imported) ([A-Za-z0-9_]+\.(exe|dll))\z') { throw "$programListName has a line that is neither always nor when-imported and a program's name: $line" }
    if ($Matches[1] -ceq 'always') { $alwaysInBin += $Matches[2] } else { $whenImportedInBin += $Matches[2] }
}

if ($alwaysInBin.Count -eq 0) { throw "$programListName names no program every package carries" }

$builtNames = @(Get-ChildItem -LiteralPath $programFolder -File -Force | Where-Object { $_.Extension -in '.exe', '.dll' } | ForEach-Object { $_.Name })

foreach ($name in $alwaysInBin) {
    if (@($builtNames | Where-Object { $_ -ieq $name }).Count -eq 0) { throw "bin\$name was not built or copied, and $programListName says every package carries it" }
}

foreach ($name in $builtNames) {
    if (@(($alwaysInBin + $whenImportedInBin) | Where-Object { $_ -ieq $name }).Count -eq 0) { throw "bin\$name would go in the package, and $programListName doesn't name it: build only what ships, or name it there" }
}

# The package's shader folder has the game's shape: the Direct3D 9 shaders in it, the OpenGL ones in its glsl folder (with its own folders).
# The repository keeps them in avpx/shaders/hlsl/ and avpx/shaders/glsl/: only their shader files are copied, so a note kept beside them stays out.
# The OpenGL package (-OpenGL) has the OpenGL ones only: its program reads nothing else.
$packageShaders = Join-Path $OutFolder 'shaders'
New-Item -ItemType Directory -Force -Path $packageShaders | Out-Null
if (-not $OpenGL) {
    Get-ChildItem -LiteralPath 'avpx/shaders/hlsl' -File | Where-Object { $_.Extension -in '.vsh', '.psh', '.fxh' } | Copy-Item -Destination $packageShaders
}
$glslFrom = (Resolve-Path -LiteralPath 'avpx/shaders/glsl').Path
foreach ($shader in @(Get-ChildItem -LiteralPath $glslFrom -Recurse -File | Where-Object { $_.Extension -in '.glsl', '.glslh' })) {
    $to = Join-Path (Join-Path $packageShaders 'glsl') $shader.FullName.Substring($glslFrom.Length + 1)
    New-Item -ItemType Directory -Force -Path (Split-Path -Parent $to) | Out-Null
    Copy-Item -LiteralPath $shader.FullName -Destination $to
}
Copy-Item PLAYTEST.md, License.txt $OutFolder

# No servers.cfg goes in the package: this release plays no online games (the owner's ruling R-GOAL-9, 2026-11-11: "Online off in
# beta.2", "These are all MP which we already postponed"). The game looks for the file only beside bin (avpx/engine/network/servers_cfg_file.h), and
# with none it has no server, so it reaches none: its list starts only for a servers.cfg line (tools/check-online-play.ps1, rule R).
# The servers.cfg at the repository's root stays there, still held to its rules, for the release that turns online play on: that
# release copies it here again. Until then tools/check-release-package.ps1 refuses a package with one. Modified 2026-11-11 by Melanikus
# for the AvP port (the copy was added 2026-11-10, #175).

# --- Each library's own licence, in the folder licences, copied from the very files the build used. licences/README.txt names each
# program and library in bin, says what it is and which licences go with it, and, for the ones under the GNU licences, where their
# source is. The libraries ask for this: a copy of a program has to come with their notices. The build stops if something in bin
# isn't known here, or if a licence copied here isn't named for anything in bin, so neither a new library nor a moved one can go out
# without its licence. (LICENCE-NOTICES-1, the user's ruling, 2026-11-08: fixed before the first release.)
$installed = "vcpkg_installed\$triplet\share"
$licences = [ordered]@{
    'ENet.txt'          = "$installed\enet\copyright"
    'SipHash.txt'       = 'vcpkg-overlay-ports\enet\siphash\LICENSE_CC0'
    'OpenAL-Soft.txt'   = "$installed\openal-soft\copyright"
    'fmt.txt'           = "$installed\fmt\copyright"
    'PThreads4W.txt'    = "$installed\pthreads\copyright"
    'PThreads4W-NOTICE.txt'       = "$installed\pthreads\NOTICE"         # installed by our port, for the Apache License's 4(d)
    'PThreads4W-CONTRIBUTORS.txt' = "$installed\pthreads\CONTRIBUTORS"   # which its NOTICE names
    'libbinkdec.txt'    = 'dependencies\libbinkdec\COPYING'
    'LGPL-2.1.txt'      = 'dependencies\libbinkdec\COPYING'   # the GNU Lesser GPL 2.1, the version this project takes OpenAL Soft under
    'libsmackerdec.txt' = 'dependencies\libsmackerdec\COPYING'
    'D3DX.txt'          = "$installed\dxsdk-d3dx\copyright"
    'Microsoft-VC-Runtime.txt' = 'notices\Microsoft-VC-Runtime.txt'   # ours: what the files are, and where Microsoft's terms are
}

# The OpenGL package carries no D3DX, so no D3DX licence either: a licence copied for nothing in bin stops the build below
if ($OpenGL) { $licences.Remove('D3DX.txt') }

$licenceFolder = Join-Path $OutFolder 'licences'
New-Item -ItemType Directory -Force $licenceFolder | Out-Null

foreach ($name in $licences.Keys) {
    $from = $licences[$name]
    if (-not (Test-Path -LiteralPath $from -PathType Leaf) -or (Get-Item -LiteralPath $from).Length -eq 0) { throw "$from, the licence for licences/$name, isn't there" }
    Copy-Item -LiteralPath $from -Destination (Join-Path $licenceFolder $name)
}

# Where OpenAL Soft's source is. vcpkg's record of what it built (vcpkg.spdx.json) names the place its source came from, and at which
# version, checked for its shape before it's written down. It's built from this project's own port, vcpkg-overlay-ports/openal-soft,
# which changes it, so that folder, at this commit, is the rest of its source.
$record = Get-Content -LiteralPath "$installed\openal-soft\vcpkg.spdx.json" -Raw | ConvertFrom-Json
$places = @($record.packages | ForEach-Object { "$($_.downloadLocation)" })
$openalSource = @($places | Where-Object { $_ -cmatch '^git\+https://github\.com/kcat/openal-soft@[0-9A-Za-z._-]+$' })
if ($openalSource.Count -ne 1) { throw "vcpkg's record of OpenAL Soft doesn't say where its source came from: $($places -join ', ')" }
$openalVersion = $openalSource[0].Split('@')[1]

# OpenAL Soft's source goes with it, in licences/sources/openal-soft, because it isn't all in this repository: upstream's archive, the very
# file vcpkg downloaded and checked against the SHA-512 our port names, and our port and triplet, which change it and say how it's built.
# vcpkg keeps its downloads in its own folder, or where VCPKG_DOWNLOADS says, or, for the copy inside Visual Studio, in the user's own.
$openalPortFolder = 'vcpkg-overlay-ports\openal-soft'
$portText = [System.IO.File]::ReadAllText((Join-Path $openalPortFolder 'portfile.cmake'))
$portSums = @([regex]::Matches($portText, '(?m)^\s*SHA512\s+([0-9a-f]{128})\s*$') | ForEach-Object { $_.Groups[1].Value })
if ($portSums.Count -ne 1) { throw "vcpkg-overlay-ports/openal-soft/portfile.cmake doesn't name one SHA-512 for OpenAL Soft's source" }
$downloadFolders = @($env:VCPKG_DOWNLOADS, (Join-Path $vcpkgRoot 'downloads'), $(if ($env:LOCALAPPDATA) { Join-Path $env:LOCALAPPDATA 'vcpkg\downloads' })) | Where-Object { $_ -and (Test-Path -LiteralPath $_ -PathType Container) }
$openalArchives = @($downloadFolders | ForEach-Object { Get-ChildItem -LiteralPath $_ -File -Filter 'kcat-openal-soft-*.tar.gz' } | Where-Object { (Get-FileHash -Algorithm SHA512 -LiteralPath $_.FullName).Hash.ToLower() -ceq $portSums[0] } | Select-Object -First 1)
if ($openalArchives.Count -ne 1) { throw "OpenAL Soft's source archive, with the SHA-512 our port names, isn't in vcpkg's downloads ($($downloadFolders -join ', ')). vcpkg only downloads it when it builds OpenAL Soft, not when it reuses a build it kept, so build once with nothing kept" }
$openalArchive = $openalArchives[0].Name
$openalSourceFolder = Join-Path $licenceFolder 'sources\openal-soft'
New-Item -ItemType Directory -Force (Join-Path $openalSourceFolder 'port') | Out-Null
Copy-Item -LiteralPath $openalArchives[0].FullName -Destination (Join-Path $openalSourceFolder $openalArchive)
Copy-Item -Path (Join-Path $openalPortFolder '*') -Destination (Join-Path $openalSourceFolder 'port') -Recurse
Copy-Item -LiteralPath "vcpkg-overlay-triplets\$triplet.cmake" -Destination (Join-Path $openalSourceFolder "port\triplet-$triplet.cmake")

# (Removed 2026-12-01 by Melanikus (Dietrich) for the AvP port, AvP issue #343: libsmackerenc's source in licences/sources/libsmackerenc, and
# with it the encoder's DLL, its licence and its line below. 03d16d8c put them here on 2026-11-18 for Open Inteng's package to take, but Open
# Inteng has built the encoder into its own program since its alpha.4, and nothing loads the DLL. The owner, 2026-12-01: "Ship beta.3 as
# built, remove in beta.4", which is alpha.1 now. The encoder's own folder, dependencies/libsmackerenc, stays: tests/smacker_encoder_test and
# Open Inteng build from its source.)

# Where this repository is, so our own changes to OpenAL Soft, and our two film libraries, can be found at the very commit this package
# was built from
$here = if ($env:GITHUB_SERVER_URL -and $env:GITHUB_REPOSITORY) { "$env:GITHUB_SERVER_URL/$env:GITHUB_REPOSITORY" } else { 'https://github.com/Melanikus/AvP' }

$whatEachIs = @{
    'avpx.exe'    = "the game. Rebellion's and Barry Duncan's terms for it are in License.txt, at the top. Built into it: ENet (licences/ENet.txt, MIT), changed by this project's own patches, which are in its source in vcpkg-overlay-ports/enet, and the reference SipHash that one of them adds (licences/SipHash.txt, CC0)."
    'openal32.dll'       = "OpenAL Soft $openalVersion (licences/OpenAL-Soft.txt: the GNU Library General Public License, version 2, and then the licences of some of its parts). It may be used under version 2 or any later version, and this project uses it under the GNU Lesser General Public License, version 2.1 (licences/LGPL-2.1.txt). Its source is here with it: upstream's, as vcpkg downloaded and checked it, in licences/sources/openal-soft/$openalArchive, and this project's own changes to it and the settings it's built with in licences/sources/openal-soft/port, which are also at $here/tree/$commit/vcpkg-overlay-ports/openal-soft. You may put your own build of OpenAL Soft in its place."
    'fmt.dll'            = 'fmt, which OpenAL Soft uses (licences/fmt.txt, MIT).'
    'pthreadvc3.dll'     = 'PThreads4W, built by this project''s own port in vcpkg-overlay-ports/pthreads (licences/PThreads4W.txt, the Apache License 2.0, with its notice in licences/PThreads4W-NOTICE.txt and the contributors that names in licences/PThreads4W-CONTRIBUTORS.txt).'
    'libbinkdec.dll'     = "libbinkdec, Barry Duncan's player for Bink films (licences/libbinkdec.txt, the GNU Lesser General Public License). Its source: $here/tree/$commit/dependencies/libbinkdec. You may put your own build of it in its place."
    'libsmackerdec.dll'  = "libsmackerdec, Barry Duncan's player for Smacker films (licences/libsmackerdec.txt, the GNU Lesser General Public License). Its source: $here/tree/$commit/dependencies/libsmackerdec. You may put your own build of it in its place."
    'd3dx9_43.dll'       = "Microsoft's D3DX (licences/D3DX.txt, Microsoft's licence terms for it). Using this file means accepting those terms."
    'd3dcompiler_43.dll' = "Microsoft's D3DX shader compiler (licences/D3DX.txt, Microsoft's licence terms for it). Using this file means accepting those terms."
}

# Microsoft's Visual C++ runtime, copied above: the same words for each piece, with the version it came from
foreach ($name in 'vcruntime140.dll', 'vcruntime140_1.dll', 'msvcp140.dll', 'msvcp140_1.dll', 'msvcp140_2.dll', 'msvcp140_atomic_wait.dll', 'msvcp140_codecvt_ids.dll') {
    $whatEachIs[$name] = "part of Microsoft's Visual C++ runtime, $redistVersion, copied unchanged and with Microsoft's signature from the redistributable folder of the Visual Studio that built the game (licences/Microsoft-VC-Runtime.txt, which says where Microsoft's terms for it are)."
}

$aboutLines = @(foreach ($binary in @(Get-ChildItem -LiteralPath $programFolder -File | Where-Object { $_.Extension -in '.exe', '.dll' } | Sort-Object Name)) {
    $about = $whatEachIs[$binary.Name.ToLowerInvariant()]
    if (-not $about) { throw "bin\$($binary.Name) is in the package, and its licence isn't known here. Add it to the licences above, from the file the build used" }
    "bin/$($binary.Name): $about"
})

foreach ($name in $licences.Keys) {
    if (@($aboutLines | Where-Object { $_.Contains("licences/$name") }).Count -eq 0) { throw "licences/$name is copied, and nothing in bin names it. If its library is now inside another one, name it on that one's line" }
}

$readme = @(
    "The libraries this game is built with, and each one's licence. Each file in this folder is that library's own licence, copied from the"
    'files the build used. Each line below names a program or library in bin, says what it is and which licences go with it, and, for the'
    'ones under the GNU licences, where their source is.'
    ''
) + $aboutLines
[System.IO.File]::WriteAllLines((Join-Path $licenceFolder 'README.txt'), [string[]]$readme)

# Our game files, laid out as the game folder wants them (package-files/README.md). package-files/SHA256SUMS.txt lists each one with its
# hash, and only those go in. Each is checked against its line before it's copied, so a file changed without its line stops the build,
# and a file in the folder that isn't on the list stops it too, rather than being left out without a word. (Added 2026-11-07.)
$gameFiles = @(Get-Content -LiteralPath 'package-files\SHA256SUMS.txt' | Where-Object { $_ })
if ($gameFiles.Count -eq 0) { throw 'package-files/SHA256SUMS.txt lists no game files' }
$listedNames = @{}

foreach ($line in $gameFiles) {
    $hash, $name = $line -split '  ', 2

    # A line names a plain file inside the folder: parts of letters, digits, _ . - and spaces, between /, each starting with a letter,
    # a digit or _. So no drive, no root, no way out with .., and nothing PowerShell would read as a wildcard. And it's one of the game
    # files' own kinds (.rif, .rim, .ffl) in one of their own folders, or the echo sense's click, sound/echo_click.wav, by that exact name
    # and no other sound (added 2026-12-03 for the AvP port), or a planet's or a moon's picture, graphics/AvPx/planets/<name>.dds, with a
    # name the game allows (1 to 31 of a-z, 0-9 and -: star_system.h's PictureNameIsGood) and no .dds anywhere else (added 2026-12-14 for
    # the AvP port), so a line can't name the notes, a shader or the program and have it written over, since the game files are copied in last.
    if ($hash -cnotmatch '^[0-9a-f]{64}$' -or "$name" -cnotmatch '^[A-Za-z0-9_][A-Za-z0-9_ .-]*(/[A-Za-z0-9_][A-Za-z0-9_ .-]*)*$' -or ("$name" -notmatch '(?i)^(avp_huds|graphics|MelPyth)/.+\.(rif|rim|ffl)$' -and "$name" -cne 'sound/echo_click.wav' -and "$name" -cnotmatch '^graphics/AvPx/planets/[a-z0-9-]{1,31}\.dds$')) {
        throw "package-files/SHA256SUMS.txt has a line that isn't a hash and a file in the folder: $line"
    }

    $from = Join-Path 'package-files' $name

    if (-not (Test-Path -LiteralPath $from -PathType Leaf)) { throw "package-files/SHA256SUMS.txt lists $name, and it isn't in package-files" }
    if ((Get-FileHash -Algorithm SHA256 -LiteralPath $from).Hash.ToLower() -cne $hash) { throw "package-files/$name isn't the file package-files/SHA256SUMS.txt lists" }

    $to = Join-Path $OutFolder $name
    New-Item -ItemType Directory -Force (Split-Path -Parent $to) | Out-Null
    Copy-Item -LiteralPath $from -Destination $to
    $listedNames[($name -replace '\\', '/').ToLower()] = $true
}

# git keeps every one of them as a plain file. A link (mode 120000) would be followed, to whatever it points at.
# If git can't answer, or answers with less than the folder has to hold (every listed file, and its 3 notes), that's a stop too, not a
# pass: an empty answer would otherwise look like a folder with nothing wrong in it.
$entries = @(git ls-files -s -- package-files)
if ($LASTEXITCODE -ne 0) { throw "git couldn't list package-files (exit $LASTEXITCODE)" }
if ($entries.Count -lt $gameFiles.Count + 3) { throw "git lists $($entries.Count) entries in package-files, and it has to hold $($gameFiles.Count) game files and 3 notes" }

foreach ($entry in $entries) {
    if ($entry -cnotmatch '^100644 ') { throw "package-files has something git doesn't keep as a plain file: $entry" }
}

$folder = (Resolve-Path -LiteralPath 'package-files').Path

foreach ($file in @(Get-ChildItem -LiteralPath 'package-files' -Recurse -File)) {
    $name = $file.FullName.Substring($folder.Length + 1) -replace '\\', '/'

    if ($name -cin 'README.md', 'SHA256SUMS.txt', '.gitattributes') { continue }
    if (-not $listedNames.ContainsKey($name.ToLower())) { throw "package-files/$name isn't on package-files/SHA256SUMS.txt, so it wouldn't go in the package" }
}

if (-not (Test-Path (Join-Path $programFolder 'AvPx.exe'))) { throw 'the game was not built, so there is no bin\AvPx.exe' }

# Nothing links to this one: D3DX loads it by name while the game is running, so losing it would give no error here. Without it the game
# can't compile its shaders on a Windows that doesn't already have it. The OpenGL program compiles its shaders with OpenGL, and has no D3DX.
if (-not $OpenGL -and -not (Test-Path (Join-Path $programFolder 'D3DCompiler_43.dll'))) { throw 'D3DCompiler_43.dll is not in the package''s bin' }

# The program and its libraries are all in bin, so that's the folder whose links are read. The OpenGL package's are read as that program's.
if ($OpenGL) {
    & (Join-Path $PSScriptRoot 'check-package-imports.ps1') -Package $programFolder -Platform $Platform -OpenGL
}
else {
    & (Join-Path $PSScriptRoot 'check-package-imports.ps1') -Package $programFolder -Platform $Platform
}

# What the Linux build needs from this one, with -LinuxInputsFolder (the top of this file says what). Each archive is found once, in vcpkg's downloads
# (the same folders OpenAL Soft's source is looked for in above): none, or more than one, stops the build rather than hand the Linux build a guess.
if ($LinuxInputsFolder) {
    $linuxDownloads = Join-Path $LinuxInputsFolder 'downloads'
    $linuxInclude = Join-Path $LinuxInputsFolder 'include'
    New-Item -ItemType Directory -Force $linuxDownloads, $linuxInclude | Out-Null
    foreach ($pattern in 'kcat-openal-soft-*.tar.gz', 'fmtlib-fmt-*.tar.gz', 'fmt-backport-*.patch') {
        # The same file in two of those folders is one file: they are told apart by name and SHA-256
        $found = @($downloadFolders | ForEach-Object { Get-ChildItem -LiteralPath $_ -File -Filter $pattern } | Group-Object { $_.Name + ' ' + (Get-FileHash -Algorithm SHA256 -LiteralPath $_.FullName).Hash })
        if ($found.Count -ne 1) { throw "vcpkg's downloads ($($downloadFolders -join ', ')) hold $($found.Count) different files named $pattern, and the Linux build needs exactly one" }
        Copy-Item -LiteralPath $found[0].Group[0].FullName -Destination $linuxDownloads
    }
    foreach ($name in 'enet', 'mldsa-native', 'mlkem-native') {
        $from = Join-Path $repository "vcpkg_installed\$triplet\include\$name"
        if (-not (Test-Path -LiteralPath $from -PathType Container)) { throw "$from isn't there: the Linux build includes <$name/...>" }
        Copy-Item -Recurse -LiteralPath $from -Destination (Join-Path $linuxInclude $name)
    }
    $linuxRoot = (Resolve-Path -LiteralPath $LinuxInputsFolder).Path
    Get-ChildItem -Recurse -File $linuxRoot | ForEach-Object { 'for the Linux build: {0}  {1} bytes' -f $_.FullName.Substring($linuxRoot.Length + 1), $_.Length }
}

"$env:GITHUB_REF_NAME $(git rev-parse HEAD)" | Out-File -Encoding ascii (Join-Path $OutFolder 'BUILD.txt')

Push-Location $OutFolder
# The hashes are worked out first and written after. Writing the list while the folder is being read would make it hash its own
# half-written file, and that fails with a sharing violation.
$hashes = Get-ChildItem -Recurse -File | Resolve-Path -Relative | ForEach-Object {
    '{0}  {1}' -f (Get-FileHash -Algorithm SHA256 -LiteralPath $_).Hash.ToLower(), ($_ -replace '^\.\\', '' -replace '\\', '/')
}
$hashes | Out-File -Encoding ascii SHA256SUMS.txt
Pop-Location

Get-Content (Join-Path $OutFolder 'SHA256SUMS.txt')
