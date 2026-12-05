# msvc-pin-version.ps1: THE ONE COMPILER's version, for the scripts that set Visual Studio up themselves (win32/msvc-pin.props says why there is
# one, and every project imports that file). Written 2026-11-21 by Melanikus (Frost) for the AvP port, Bishop for the owner.
#
# Dot-source it, then call Get-MsvcPinVersion <the repository's root>: it gives the pinned version (as 14.51.36231), read from
# win32/msvc-pin.props, so the version is written in one place only. Get-MsvcPinBuild <the repository's root> gives the compiler's pinned build
# (as 36263, AvpxMsvcBuild there: Microsoft re-services a toolset under the same folder name, so the folder alone doesn't pin the compiler).
# Get-MsvcPinFolder <Visual Studio's folder> <version> gives that MSVC's folder (VC\Tools\MSVC\<version>) and stops the script if it isn't
# installed, or if its compiler or linker is another build than the pinned one: nothing ever falls back to another compiler.
#
# THE BUILD TOOLS' BYTES (added 2026-12-05 for the AvP port). A signature can be forged one day, so the two build tools we fetch are also
# pinned by SHA-256, which holds even then:
# - Get-MsvcPinFiles and Get-MsvcPinPayloads list THE ONE COMPILER's files and the installer's downloads with their SHA-256s, and
#   Test-MsvcPin compares such a list with its pin file (win32/msvc-pin-files.sha256, win32/msvc-pin-payloads.sha256).
#   tools/install-msvc-pin.ps1 says when each is checked.
# - Install-PinnedVcpkgProgram fetches the vcpkg program and lets it run only if its SHA-256 is the pinned one (it says why it isn't
#   vcpkg's own bootstrap).

function Get-MsvcPinVersion([string]$repository)
{
    $props = Join-Path $repository 'win32/msvc-pin.props'
    $match = [regex]::Match([System.IO.File]::ReadAllText($props), '<AvpxMsvcVersion>([0-9]+\.[0-9]+\.[0-9]+)</AvpxMsvcVersion>')
    if (-not $match.Success) { throw "no AvpxMsvcVersion of the form 14.51.36231 in $props" }
    return $match.Groups[1].Value
}

function Get-MsvcPinBuild([string]$repository)
{
    $props = Join-Path $repository 'win32/msvc-pin.props'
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
        throw "MSVC $version, the one this project builds with (win32/msvc-pin.props), is not installed in $visualStudio. tools/install-msvc-pin.ps1 installs it."
    }
    # The pinned build is read from the msvc-pin.props of the repository this file is in (it is that repository's tools folder), so no caller
    # passes it and none can pass another
    $build = Get-MsvcPinBuild (Split-Path -Parent $PSScriptRoot)
    $have = "compiler build $(Get-MsvcToolBuild $compiler), linker build $(Get-MsvcToolBuild $linker)"
    # On GitHub (GITHUB_ACTIONS "true"), where what ships is built, another build stops the script; on a machine of ours it is a warning, and the
    # script goes on (win32/msvc-pin.props says why: the owner's "enforce on CI, warn locally")
    if ((Get-MsvcToolBuild $compiler) -ne $build -or (Get-MsvcToolBuild $linker) -ne $build)
    {
        if ($env:GITHUB_ACTIONS -ceq 'true')
        {
            throw "MSVC $version in $visualStudio has $have, and this project builds with build $build (win32/msvc-pin.props): Microsoft re-serviced the toolset under the same folder. What ships is built here, so this stops: move the pin on purpose, with a scan."
        }
        Write-Warning "MSVC $version in $visualStudio has $have, not the pinned build $build (win32/msvc-pin.props) that GitHub builds what ships with: this goes on, but its bytes are not the shipped ones. Update Visual Studio's MSVC $version build tools to build $build when you can."
    }
    return $folder
}

# A new name -> SHA-256 list. Its names are compared exactly ("ordinal"), the same on every machine, whatever its language.
function New-MsvcPinList
{
    return ,(New-Object 'System.Collections.Generic.SortedDictionary[string,string]' ([System.StringComparer]::Ordinal))
}

# The files of THE ONE COMPILER that a build reads, and the runtime DLLs the package carries to players, each with its SHA-256. The names
# are paths inside Visual Studio's folder, with / between folders, as VC/Tools/MSVC/14.51.36231/bin/Hostx64/x86/cl.exe. Only these
# folders, because Visual Studio puts what other components add (ARM64, ATL and MFC, the Spectre libraries) in folders of their own,
# and those can come and go with the machine's image without changing anything we build with.
function Get-MsvcPinFiles([string]$visualStudio, [string]$version)
{
    $root = $visualStudio.TrimEnd('\')
    $folders = @(
        "VC\Tools\MSVC\$version\bin\Hostx64\x86",   # the compiler and linker the game and its libraries are built with
        "VC\Tools\MSVC\$version\bin\Hostx64\x64",   # the compiler vcpkg builds its own build-time tools with (its host triplet, x64-windows)
        "VC\Tools\MSVC\$version\include",
        "VC\Tools\MSVC\$version\lib\x86",
        "VC\Tools\MSVC\$version\lib\x64"
    )
    # The runtime DLLs the package carries come from here (tools/build-and-package.ps1, the same folder)
    $runtime = @(Get-ChildItem -Directory -LiteralPath (Join-Path $root "VC\Redist\MSVC\$version\x86") -Filter 'Microsoft.VC*.CRT' -ErrorAction SilentlyContinue)
    if ($runtime.Count -ne 1) { throw "MSVC $version has no single runtime folder VC\Redist\MSVC\$version\x86\Microsoft.VC*.CRT in $root" }
    $folders += "VC\Redist\MSVC\$version\x86\$($runtime[0].Name)"

    $list = New-MsvcPinList
    foreach ($folder in $folders)
    {
        $path = Join-Path $root $folder
        if (-not (Test-Path -LiteralPath $path -PathType Container)) { throw "MSVC $version has no folder $path" }
        foreach ($file in Get-ChildItem -LiteralPath $path -Recurse -File -Force)
        {
            $name = $file.FullName.Substring($root.Length + 1).Replace('\', '/')
            $list[$name] = (Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash.ToLowerInvariant()
        }
    }
    return ,$list
}

# What the Visual Studio Installer downloads to install the pinned toolset's component, as this machine's catalog of Visual Studio says
# (catalog.json, already read). That's every package of the toolset itself (Microsoft.VC.<toolset>.*) the component needs, through its
# dependencies, for an x86 or x64 machine in English. The installer checks each file it downloads against the SHA-256 the catalog gives
# for it, so the same list here means the same bytes there. Names: "<package> <version> <file>". Packages the component shares with the
# rest of Visual Studio (as the MSBuild files) aren't in it: they are already on a machine that has Visual Studio, and they change with it.
function Get-MsvcPinPayloads($catalog, [string]$componentId, [string]$toolset)
{
    # Visual Studio's package names don't mind upper or lower case (a dependency can say Hostx86 for HostX86), and @{} doesn't either
    $byName = @{}
    foreach ($package in $catalog.packages)
    {
        if (-not $byName.ContainsKey($package.id)) { $byName[$package.id] = New-Object System.Collections.Generic.List[object] }
        $byName[$package.id].Add($package)
    }
    $fits = { param($p) (-not $p.chip -or $p.chip -in 'x86', 'x64', 'neutral') -and (-not $p.language -or $p.language -in 'neutral', 'en-US') }

    $list = New-MsvcPinList
    $seen = @{}
    $waiting = New-Object System.Collections.Generic.Queue[object]
    if (-not $byName.ContainsKey($componentId)) { throw "the catalog has no $componentId" }
    foreach ($package in $byName[$componentId]) { $waiting.Enqueue($package) }
    $ours = "^Microsoft\.VC\.$([regex]::Escape($toolset))\."
    while ($waiting.Count -gt 0)
    {
        $package = $waiting.Dequeue()
        if (-not (& $fits $package)) { continue }
        $key = "$($package.id)|$($package.chip)|$($package.language)"
        if ($seen.ContainsKey($key)) { continue }
        $seen[$key] = $true

        if ($package.id -match $ours)
        {
            foreach ($payload in @($package.payloads))
            {
                if (-not $payload) { continue }
                # A file the catalog gives no SHA-256 for is one the installer couldn't check: it can never match a pin
                $sha256 = if ($payload.sha256) { "$($payload.sha256)".ToLowerInvariant() } else { 'none' }
                $list["$($package.id) $($package.version) $($payload.fileName)"] = $sha256
            }
        }
        if ($package.dependencies)
        {
            foreach ($dependency in $package.dependencies.PSObject.Properties)
            {
                if (-not $byName.ContainsKey($dependency.Name)) { continue }
                # A dependency can name the machine kind it's for (its "chip"); then only that one is followed
                $chip = if ($dependency.Value -is [string]) { $null } else { $dependency.Value.chip }
                foreach ($next in $byName[$dependency.Name])
                {
                    if ($chip -and $next.chip -and $next.chip -ne $chip) { continue }
                    $waiting.Enqueue($next)
                }
            }
        }
    }
    return ,$list
}

# A pin file: one line "<sha256>  <name>" per entry (64 lower-case hex digits, two spaces, the name). Blank lines and lines starting with
# # are left out, so the file can say what it is and how it's moved.
function Read-MsvcPinFile([string]$pinFile)
{
    $pinned = New-MsvcPinList
    if (-not (Test-Path -LiteralPath $pinFile -PathType Leaf)) { throw "there is no pin file $pinFile" }
    foreach ($line in [System.IO.File]::ReadAllLines($pinFile))
    {
        if ($line.Trim().Length -eq 0 -or $line.StartsWith('#')) { continue }
        $match = [regex]::Match($line, '^([0-9a-f]{64})  (\S.*)$')
        if (-not $match.Success) { throw "$pinFile has a line that isn't `"<sha256>  <name>`": $line" }
        if ($pinned.ContainsKey($match.Groups[2].Value)) { throw "$pinFile names $($match.Groups[2].Value) twice" }
        $pinned[$match.Groups[2].Value] = $match.Groups[1].Value
    }
    return ,$pinned
}

# True when the list made here is exactly the pin file's: the same names, each with the same SHA-256. If not, it says what differs and
# gives false. With -PrintList (on GitHub) it then prints the whole list as it is here, in the pin file's own form between two marker
# lines. A pin is never moved from that alone: it's moved on purpose, after a second source has given the same list.
function Test-MsvcPin([string]$pinFile, $here, [string]$what, [switch]$PrintList)
{
    $pinned = Read-MsvcPinFile $pinFile
    $differences = New-Object System.Collections.Generic.List[string]
    foreach ($name in $pinned.Keys)
    {
        if (-not $here.ContainsKey($name)) { $differences.Add("pinned, and not here: $name") }
        elseif ($here[$name] -cne $pinned[$name]) { $differences.Add("not the pinned bytes: $name (pinned $($pinned[$name]), here $($here[$name]))") }
    }
    foreach ($name in $here.Keys)
    {
        if (-not $pinned.ContainsKey($name)) { $differences.Add("here, and not pinned: $name") }
    }
    if ($differences.Count -eq 0) { return $true }

    Write-Host "$what are not the pin ($($pinFile): $($pinned.Count) pinned, $($here.Count) here, $($differences.Count) differences)"
    if ($pinned.Count -gt 0)
    {
        foreach ($difference in ($differences | Select-Object -First 40)) { Write-Host "  $difference" }
        if ($differences.Count -gt 40) { Write-Host "  ... and $($differences.Count - 40) more" }
    }
    if ($PrintList)
    {
        Write-Host "----- BEGIN $what, here, in the form of $(Split-Path -Leaf $pinFile) -----"
        foreach ($name in $here.Keys) { Write-Host "$($here[$name])  $name" }
        Write-Host "----- END -----"
    }
    return $false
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
