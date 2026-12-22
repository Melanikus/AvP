# msvc-pin-version.ps1: THE ONE COMPILER's version, for the scripts that set Visual Studio up themselves (projects/windows/msvc-pin.props says why there is
# one, and every project imports that file). Written 2026-11-21 by Melanikus (Frost) for the AvP port, Bishop for the owner.
#
# Dot-source it, then call Get-MsvcPinVersion <the repository's root>: it gives the pinned version (as 14.51.36231), read from
# projects/windows/msvc-pin.props, so the version is written in one place only. Get-MsvcPinBuild <the repository's root> gives the compiler's pinned build
# (as 36263, AvpxMsvcBuild there: Microsoft re-services a toolset under the same folder name, so the folder alone doesn't pin the compiler).
# Get-MsvcPinFolder <Visual Studio's folder> <version> gives that MSVC's folder (VC\Tools\MSVC\<version>) and stops the script if it isn't
# installed, or if its compiler or linker is another build than the pinned one (the 32-bit ones, Hostx64\x86, and the 64-bit ones, Hostx64\x64, when they are there): nothing ever falls
# back to another compiler.
#
# Install-PinnedVcpkgProgram <vcpkg's folder> fetches the vcpkg program and lets it run only if its SHA-256 is the pinned one and it carries Microsoft's valid
# signature (it says, below, why vcpkg's own bootstrap isn't used: it checks neither). Added 2026-12-21 for the AvP port, from the branch of 2026-12-05.

function Get-MsvcPinVersion([string]$repository)
{
    $props = Join-Path $repository 'projects/windows/msvc-pin.props'
    $match = [regex]::Match([System.IO.File]::ReadAllText($props), '<AvpxMsvcVersion>([0-9]+\.[0-9]+\.[0-9]+)</AvpxMsvcVersion>')
    if (-not $match.Success) { throw "no AvpxMsvcVersion of the form 14.51.36231 in $props" }
    return $match.Groups[1].Value
}

function Get-MsvcPinBuild([string]$repository)
{
    $props = Join-Path $repository 'projects/windows/msvc-pin.props'
    $match = [regex]::Match([System.IO.File]::ReadAllText($props), '<AvpxMsvcBuild>([0-9]+)</AvpxMsvcBuild>')
    if (-not $match.Success) { throw "no AvpxMsvcBuild of the form 36263 in $props" }
    return $match.Groups[1].Value
}

# The build of one program of a toolset: the third number of its file version (cl.exe 19.51.36263.0, link.exe 14.51.36263.0), as Windows reads it
function Get-MsvcToolBuild([string]$program)
{
    return [string](Get-Item -LiteralPath $program).VersionInfo.FileBuildPart
}

function Get-MsvcPinFolder([string]$visualStudio, [string]$version)
{
    $folder = Join-Path $visualStudio "VC\Tools\MSVC\$version"
    $compiler = Join-Path $folder 'bin\Hostx64\x86\cl.exe'
    $linker = Join-Path $folder 'bin\Hostx64\x86\link.exe'
    if (-not (Test-Path -LiteralPath $compiler -PathType Leaf) -or -not (Test-Path -LiteralPath $linker -PathType Leaf))
    {
        throw "MSVC $version, the one this project builds with (projects/windows/msvc-pin.props), is not installed in $visualStudio. tools/install-msvc-pin.ps1 installs it."
    }
    # The pinned build is read from the msvc-pin.props of the repository this file is in (it is that repository's tools folder), so no caller
    # passes it and none can pass another
    $build = Get-MsvcPinBuild (Split-Path -Parent $PSScriptRoot)
    # The 64-bit compiler and linker (Hostx64\x64) build the 64-bit programs (the 64-bit game, the sanitizer's 64-bit run) and vcpkg's own tools. They are one build with the 32-bit
    # ones when Microsoft serves the toolset whole, and nothing here said so: when they are there they are read the same way, so a toolset with two builds in it is caught too
    $programs = @(
        @{ what = 'compiler'; path = $compiler },
        @{ what = 'linker'; path = $linker },
        @{ what = 'x64 compiler'; path = (Join-Path $folder 'bin\Hostx64\x64\cl.exe') },
        @{ what = 'x64 linker'; path = (Join-Path $folder 'bin\Hostx64\x64\link.exe') }
    ) | Where-Object { Test-Path -LiteralPath $_.path -PathType Leaf }
    $have = (@($programs | ForEach-Object { "$($_.what) build $(Get-MsvcToolBuild $_.path)" }) -join ', ')
    # On GitHub (GITHUB_ACTIONS "true"), where what ships is built, another build stops the script; on a machine of ours it is a warning, and the
    # script goes on (projects/windows/msvc-pin.props says why: the owner's "enforce on CI, warn locally")
    if (@($programs | Where-Object { (Get-MsvcToolBuild $_.path) -ne $build }).Count -gt 0)
    {
        if ($env:GITHUB_ACTIONS -ceq 'true')
        {
            throw "MSVC $version in $visualStudio has $have, and this project builds with build $build (projects/windows/msvc-pin.props): Microsoft re-serviced the toolset under the same folder. What ships is built here, so this stops: move the pin on purpose, with a scan."
        }
        Write-Warning "MSVC $version in $visualStudio has $have, not the pinned build $build (projects/windows/msvc-pin.props) that GitHub builds what ships with: this goes on, but its bytes are not the shipped ones. Update Visual Studio's MSVC $version build tools to build $build when you can."
    }
    return $folder
}

# THE VCPKG PROGRAM, pinned by its SHA-256. vcpkg's own bootstrap (bootstrap-vcpkg.bat, then scripts\bootstrap.ps1, read at the baseline
# afa249f1 on 2026-12-05) fetches vcpkg.exe with scripts\tls12-download.exe, a program vcpkg carries precompiled, checks nothing at all
# (no hash, no signature), and runs what it fetched at once (vcpkg.exe version). So none of our builds runs it any more. This does its
# job without any program of vcpkg's:
#   1. It reads which release the baseline asks for (scripts\vcpkg-tool-metadata.txt, VCPKG_TOOL_RELEASE_TAG), at the commit git checked.
#   2. It fetches that release's vcpkg.exe from GitHub into a folder of its own.
#   3. It lets it run only if its SHA-256 is the one pinned below for that release AND it carries Microsoft's valid signature.
#   4. It then does what the bootstrap did after the fetch: vcpkg.exe goes in vcpkg's root, telemetry is turned off
#      (vcpkg.disable-metrics; every caller asked for that), and the program runs once to say its version.
# A baseline that asks for another release stops here until that release is pinned on purpose.
# HOW A RELEASE IS PINNED: from two sources that agree. One is GitHub's digest of the release's file (gh api
# repos/microsoft/vcpkg-tool/releases/tags/<release>, its asset vcpkg.exe). The other is the SHA-256 a CI run prints for the copy it
# fetched. vcpkg-tool-metadata.txt carries SHA-512s for vcpkg's other builds (macOS, Linux), never for vcpkg.exe.
function Install-PinnedVcpkgProgram([string]$vcpkgRoot)
{
    $pins = @{
        # 6,836,024 bytes: GitHub's digest of the release's vcpkg.exe, read 2026-12-05 (the CI run's own SHA-256 is the second source)
        '2026-10-29' = '191ee64b0887af80aad3eff6c5e888ab733d3ef2182885ed4747b4574c201834'
    }
    $metadata = Join-Path $vcpkgRoot 'scripts\vcpkg-tool-metadata.txt'
    # The release goes into an address, so it must be a date and nothing else
    $match = [regex]::Match([System.IO.File]::ReadAllText($metadata), '(?m)^VCPKG_TOOL_RELEASE_TAG=([0-9]{4}-[0-9]{2}-[0-9]{2})\r?$')
    if (-not $match.Success) { throw "$metadata names no vcpkg release of the form 2026-10-29 (VCPKG_TOOL_RELEASE_TAG)" }
    $release = $match.Groups[1].Value
    if (-not $pins.ContainsKey($release))
    {
        throw "vcpkg's baseline asks for the vcpkg program of release $release, which has no pinned SHA-256 (tools/msvc-pin-version.ps1, Install-PinnedVcpkgProgram): pin it on purpose, from two sources, as that function says"
    }

    $program = Join-Path $vcpkgRoot 'vcpkg.exe'
    $folder = Join-Path $vcpkgRoot 'fetched-vcpkg-program'
    $fetched = Join-Path $folder 'vcpkg.exe'
    Remove-Item -LiteralPath $program -Force -ErrorAction SilentlyContinue
    Remove-Item -LiteralPath $folder -Recurse -Force -ErrorAction SilentlyContinue
    New-Item -ItemType Directory -Path $folder | Out-Null

    # Older PowerShell may not offer TLS 1.2 by itself, and GitHub takes nothing older. A progress bar slows its downloads down a lot.
    [System.Net.ServicePointManager]::SecurityProtocol = [System.Net.ServicePointManager]::SecurityProtocol -bor [System.Net.SecurityProtocolType]::Tls12
    $ProgressPreference = 'SilentlyContinue'
    $address = "https://github.com/microsoft/vcpkg-tool/releases/download/$release/vcpkg.exe"
    Invoke-WebRequest -UseBasicParsing -Uri $address -OutFile $fetched

    $sha256 = (Get-FileHash -LiteralPath $fetched -Algorithm SHA256).Hash.ToLowerInvariant()
    Write-Host "vcpkg program, release ${release}: $((Get-Item -LiteralPath $fetched).Length) bytes from $address, SHA-256 $sha256"
    if ($sha256 -cne $pins[$release])
    {
        Remove-Item -LiteralPath $folder -Recurse -Force
        throw "the vcpkg program fetched for release $release isn't the pinned one (its SHA-256 is $sha256, the pin $($pins[$release])), so it's never run"
    }
    $signature = Get-AuthenticodeSignature -LiteralPath $fetched
    if ($signature.Status -ne 'Valid' -or $signature.SignerCertificate.Subject -notmatch '(^|, )O=Microsoft Corporation(,|$)')
    {
        Remove-Item -LiteralPath $folder -Recurse -Force
        throw "the vcpkg program fetched for release $release has the pinned SHA-256 but not Microsoft's valid signature (signature $($signature.Status), signer $($signature.SignerCertificate.Subject)), so it's never run"
    }
    Move-Item -LiteralPath $fetched -Destination $program
    Remove-Item -LiteralPath $folder -Recurse -Force

    Set-Content -LiteralPath (Join-Path $vcpkgRoot 'vcpkg.disable-metrics') -Value '' -Force
    & $program version --disable-metrics
    if ($LASTEXITCODE -ne 0) { throw "the vcpkg program of release $release didn't run (its version answered $LASTEXITCODE)" }
}
