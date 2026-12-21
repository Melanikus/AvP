<#
Says whether a finished package is fit to be a release. release.yml runs this after tools/build-and-package.ps1, on what that made, and
every pull request does too (game-build.yml), so a change to the package is tried before a release depends on it.

The build has already passed if we get here, so this looks for what a build wouldn't notice:
- A file the game only asks for while it's running. The game compiles its shaders from text files every time it starts, using
  D3DCompiler_43.dll, and nothing links to that file, so the build can't tell if it's gone. Without it, on a Windows that doesn't
  already have one, no shader would compile and the game wouldn't start.
- Shaders that aren't the ones in this commit, or that aren't there at all.
- A package from another commit, or with a list of hashes that doesn't match it.
- A program in it that isn't the game.
- A program or library in bin that tools/package-programs.txt doesn't name, or one it says every package carries missing. A library no
  program imports would go unnoticed by tools/check-package-imports.ps1 either way (AvP issue #343).
- One of our game files missing, or not the one this commit lists (package-files/SHA256SUMS.txt).
- A program or library without its licence beside it (licences/README.txt says which is whose).
- A servers.cfg, anywhere in it: this release plays no online games (added 2026-11-11, the owner's ruling R-GOAL-9).
- A hidden file or folder anywhere in it: Explorer and PowerShell's own listings pass over one unless asked, so it could go out
  unseen (Drake's review of #343, 2026-12-01).

-OpenGL checks the package of the game that draws with OpenGL (tools/build-and-package.ps1 -OpenGL; added 2026-12-21 for the AvP port), by the
same rules, with three of its own: bin is held to tools/package-programs-opengl.txt, which has no D3DX; every OpenGL shader in this commit
(avpx/shaders/glsl) has to be in shaders/glsl, byte for byte; and no Direct3D shader may be in it, since its program reads none.
#>
param(
    [Parameter(Mandatory = $true)][string]$Package,
    [Parameter(Mandatory = $true)][string]$Commit,
    [string]$Repository = '',
    [switch]$OpenGL
)

$ErrorActionPreference = 'Stop'

# Worked out here and not in param(), because older PowerShell doesn't know where the script is until it's finished reading that.
if (-not $Repository)
{
    $Repository = Split-Path -Parent $PSScriptRoot
}

function Stop-Release([string]$why)
{
    Write-Host "REFUSED: $why"
    exit 1
}

# The package is laid out as the game folder is: the game in bin as AvPx.exe, beside Steam's own AvP_Classic.exe, never over it (the owner,
# 2026-11-29), with the libraries it needs
# there too, and the notes at the top. The OpenGL package has no D3DX.
$neededFiles = if ($OpenGL) { @('bin/AvPx.exe', 'License.txt', 'PLAYTEST.md', 'BUILD.txt', 'SHA256SUMS.txt') } else { @('bin/AvPx.exe', 'bin/D3DCompiler_43.dll', 'bin/d3dx9_43.dll', 'License.txt', 'PLAYTEST.md', 'BUILD.txt', 'SHA256SUMS.txt') }

foreach ($needed in $neededFiles)
{
    if (-not (Test-Path -LiteralPath (Join-Path $Package $needed)))
    {
        Stop-Release "$needed is not in the package"
    }
}

# THE PROGRAMS bin CARRIES: exactly the ones tools/package-programs.txt names, beside this script (AvP issue #343, added 2026-12-01 by
# Melanikus (Dietrich) for the AvP port). Every "always" one has to be there, and nothing may be there that the list doesn't name.
# tools/check-package-imports.ps1 already finds a library a program imports that is missing; this finds a library nobody imports, which
# could otherwise come or go unseen: libsmackerenc.dll did, until it left the package. Names are compared in any capitals, as Windows does.
# The listing asks for hidden files too (-Force): without it Get-ChildItem leaves them out, and a hidden library would pass unseen.
# The OpenGL package (-OpenGL) is held to its own list, tools/package-programs-opengl.txt, in the same way.
$programList = if ($OpenGL) { Join-Path $PSScriptRoot 'package-programs-opengl.txt' } else { Join-Path $PSScriptRoot 'package-programs.txt' }
$programListName = 'tools/' + (Split-Path -Leaf $programList)

if (-not (Test-Path -LiteralPath $programList -PathType Leaf))
{
    Stop-Release "$programListName is missing, so nothing says which programs the package carries"
}

$always = @()
$whenImported = @()

foreach ($line in @(Get-Content -LiteralPath $programList))
{
    if ($line -match '^\s*(#|$)')
    {
        continue
    }

    if ($line -cnotmatch '^(always|when-imported) ([A-Za-z0-9_]+\.(exe|dll))\z')
    {
        Stop-Release "$programListName has a line that is neither always nor when-imported and a program's name: $line"
    }

    if ($Matches[1] -ceq 'always') { $always += $Matches[2] } else { $whenImported += $Matches[2] }
}

if ($always.Count -eq 0)
{
    Stop-Release "$programListName names no program every package carries, so a package could hold anything"
}

$inBin = @(Get-ChildItem -LiteralPath (Join-Path $Package 'bin') -File -Force | Where-Object { $_.Extension -in '.exe', '.dll' } | ForEach-Object { $_.Name })

foreach ($name in $always)
{
    if (@($inBin | Where-Object { $_ -ieq $name }).Count -eq 0)
    {
        Stop-Release "bin/$name is not in the package, and $programListName says every package carries it"
    }
}

foreach ($name in $inBin)
{
    if (@(($always + $whenImported) | Where-Object { $_ -ieq $name }).Count -eq 0)
    {
        Stop-Release "bin/$name is in the package, and $programListName doesn't name it: only the programs it names may go out"
    }
}

# No servers.cfg, in any folder and with any capitals: this release plays no online games (the owner's ruling R-GOAL-9, 2026-11-11:
# "Online off in beta.2"). The game looks for its servers beside bin, and with no servers.cfg there it reaches no server at all
# (tools/build-and-package.ps1 says more). The release that turns online play on takes this out, and needs servers.cfg at the top
# again, as it was from 2026-11-10 (#175). Modified 2026-11-11 by Melanikus for the AvP port.
$serversFiles = @(Get-ChildItem -LiteralPath $Package -Recurse -Force | Where-Object { $_.Name -ieq 'servers.cfg' })

if ($serversFiles.Count -gt 0)
{
    Stop-Release "$($serversFiles[0].FullName.Substring((Resolve-Path -LiteralPath $Package).Path.TrimEnd('\', '/').Length + 1) -replace '\\', '/') is in the package, and this release plays no online games, so it ships no servers.cfg"
}

# A build's symbols and map (.pdb, .map) name the place of a crash. They stay with the build, and a player never needs them.
$symbols = @(Get-ChildItem -LiteralPath $Package -Recurse -File | Where-Object { $_.Extension -eq '.pdb' -or $_.Extension -eq '.map' })

if ($symbols.Count -gt 0)
{
    Stop-Release "$($symbols[0].Name) is in the package, and a build's symbols stay with the build"
}

# The only program is the game, at bin/AvPx.exe. One with that name anywhere else, or any other, is refused.
$packageRoot = (Resolve-Path -LiteralPath $Package).Path.TrimEnd('\', '/')
$programs = @(Get-ChildItem -LiteralPath $Package -Recurse -File -Filter '*.exe' | Where-Object { ($_.FullName.Substring($packageRoot.Length + 1) -replace '\\', '/') -cne 'bin/AvPx.exe' })

if ($programs.Count -gt 0)
{
    Stop-Release "$($programs[0].FullName.Substring($packageRoot.Length + 1) -replace '\\', '/') is in the package, and the only program in it should be the game, bin/AvPx.exe"
}

# Nothing else Windows runs may be anywhere in the package but the game's own libraries, directly in bin beside it. The package's top
# is the game folder, the folder the game starts in, and Windows looks for a library there too. Hidden files are listed too (-Force).
$runnable = '.exe', '.dll', '.com', '.scr', '.bat', '.cmd', '.ps1', '.vbs', '.js', '.msi', '.lnk', '.cpl', '.ocx', '.sys'
$runnableOutsideBin = @(Get-ChildItem -LiteralPath $Package -Recurse -File -Force | Where-Object {
    $relative = $_.FullName.Substring($packageRoot.Length + 1) -replace '\\', '/'
    ($runnable -contains $_.Extension.ToLowerInvariant()) -and $relative -cne 'bin/AvPx.exe' -and $relative -notmatch '^bin/[^/]+\.dll$'
})

if ($runnableOutsideBin.Count -gt 0)
{
    Stop-Release "$($runnableOutsideBin[0].FullName.Substring($packageRoot.Length + 1) -replace '\\', '/') is something Windows runs, and only the game and its own libraries, in bin, may be in the package"
}

# Nothing in the package is hidden. Explorer, and Get-ChildItem unless it is given -Force, pass over a hidden file or folder, so one
# could go out unseen by a player and by any check that lists without -Force: the list of hashes and the licences below, and
# tools/check-package-imports.ps1. A package has no reason to hold one. The two listings above that say what may be in it at all (the
# programs in bin, and anything Windows runs outside bin) list hidden files too, so they name one first when it breaks their own rule.
# (Drake's review of #343, 2026-12-01, added by Melanikus (Dietrich) for the AvP port.)
$hidden = @(Get-ChildItem -LiteralPath $Package -Recurse -Force | Where-Object { $_.Attributes -band [System.IO.FileAttributes]::Hidden })

if ($hidden.Count -gt 0)
{
    Stop-Release "$($hidden[0].FullName.Substring($packageRoot.Length + 1) -replace '\\', '/') is hidden, and nothing in a package may be: Explorer and a listing without -Force pass over it"
}

if (-not (Get-Content -LiteralPath (Join-Path $Package 'BUILD.txt') -Raw).Contains($Commit))
{
    Stop-Release "BUILD.txt doesn't say this package came from $Commit"
}

# Every shader in this commit, byte for byte. A count of none is a refusal, or a wrong folder would pass.
# The OpenGL package: every OpenGL shader of this commit (avpx/shaders/glsl, with its folders) in shaders/glsl, byte for byte, and no Direct3D
# shader anywhere in shaders, since its program reads none
if ($OpenGL)
{
    $glslFolder = Join-Path $Repository 'avpx/shaders/glsl'
    $glslShaders = @(if (Test-Path -LiteralPath $glslFolder) { Get-ChildItem -LiteralPath $glslFolder -Recurse -File | Where-Object { $_.Extension -in '.glsl', '.glslh' } })

    if ($glslShaders.Count -eq 0)
    {
        Stop-Release 'this commit has no OpenGL shaders'
    }

    $glslRoot = (Resolve-Path -LiteralPath $glslFolder).Path.TrimEnd('\', '/')

    foreach ($shader in $glslShaders)
    {
        $relative = $shader.FullName.Substring($glslRoot.Length + 1) -replace '\\', '/'
        $inPackage = Join-Path $Package "shaders/glsl/$relative"

        if (-not (Test-Path -LiteralPath $inPackage -PathType Leaf))
        {
            Stop-Release "the OpenGL shader $relative is not in the package"
        }

        if ((Get-FileHash -Algorithm SHA256 -LiteralPath $inPackage).Hash -cne (Get-FileHash -Algorithm SHA256 -LiteralPath $shader.FullName).Hash)
        {
            Stop-Release "the OpenGL shader $relative in the package isn't the one in this commit"
        }
    }

    $direct3dShaders = @(if (Test-Path -LiteralPath (Join-Path $Package 'shaders')) { Get-ChildItem -LiteralPath (Join-Path $Package 'shaders') -Recurse -File -Force | Where-Object { $_.Extension -in '.vsh', '.psh', '.fxh' } })

    if ($direct3dShaders.Count -gt 0)
    {
        Stop-Release "the Direct3D shader $($direct3dShaders[0].Name) is in the OpenGL package, whose program reads none"
    }
}

$shaderFolder = Join-Path $Repository 'avpx/shaders/hlsl'
$shaders = @(if (-not $OpenGL -and (Test-Path -LiteralPath $shaderFolder)) { Get-ChildItem -LiteralPath $shaderFolder -File | Where-Object { $_.Extension -in '.vsh', '.psh', '.fxh' } })

if (-not $OpenGL -and $shaders.Count -eq 0)
{
    Stop-Release 'this commit has no shaders'
}

foreach ($shader in $shaders)
{
    $inPackage = Join-Path (Join-Path $Package 'shaders') $shader.Name

    if (-not (Test-Path -LiteralPath $inPackage))
    {
        Stop-Release "the shader $($shader.Name) is not in the package"
    }

    if ((Get-FileHash -Algorithm SHA256 -LiteralPath $inPackage).Hash -cne (Get-FileHash -Algorithm SHA256 -LiteralPath $shader.FullName).Hash)
    {
        Stop-Release "the shader $($shader.Name) in the package isn't the one in this commit"
    }
}

# Our game files: the pictures, models and sounds the game needs that aren't the player's own copy of the game (package-files/README.md).
# package-files/SHA256SUMS.txt in this commit lists each one with its hash, and every one has to be in the package, byte for byte. A
# list with nothing on it is a refusal, or a wrong folder would pass. (Added 2026-11-07.)
$gameFilesList = Join-Path $Repository 'package-files/SHA256SUMS.txt'
$gameFiles = @(if (Test-Path -LiteralPath $gameFilesList) { Get-Content -LiteralPath $gameFilesList | Where-Object { $_ } })

if ($gameFiles.Count -eq 0)
{
    Stop-Release 'this commit lists none of our game files (package-files/SHA256SUMS.txt)'
}

$listedGameFiles = @{}

foreach ($line in $gameFiles)
{
    $hash, $name = $line -split '  ', 2

    # A line names a plain file inside the game folder: parts of letters, digits, _ . - and spaces, between /, each starting with a
    # letter, a digit or _. So no drive, no root, no way out with .., and nothing PowerShell would read as a wildcard. And it's one of the
    # game files' own kinds (.rif, .rim, .ffl) in one of their own folders (avp_huds, graphics, MelPyth), or the echo sense's click,
    # sound/echo_click.wav, by that exact name and no other sound (added 2026-12-03 for the AvP port), or a planet's or a moon's picture,
    # graphics/AvPx/planets/<name>.dds, with a name the game allows (1 to 31 of a-z, 0-9 and -) and no .dds anywhere else (added
    # 2026-12-14 for the AvP port), so it can't stand for the notes, a shader or the program.
    if ($hash -cnotmatch '^[0-9a-f]{64}$' -or "$name" -cnotmatch '^[A-Za-z0-9_][A-Za-z0-9_ .-]*(/[A-Za-z0-9_][A-Za-z0-9_ .-]*)*$' -or ("$name" -notmatch '(?i)^(avp_huds|graphics|MelPyth)/.+\.(rif|rim|ffl)$' -and "$name" -cne 'sound/echo_click.wav' -and "$name" -cnotmatch '^graphics/AvPx/planets/[a-z0-9-]{1,31}\.dds$'))
    {
        Stop-Release "package-files/SHA256SUMS.txt has a line that isn't a hash and a file in the game folder: $line"
    }

    # The commit's own copy has to be the file the list names, so the list and the folder can't drift apart
    $inCommit = Join-Path (Join-Path $Repository 'package-files') $name

    if (-not (Test-Path -LiteralPath $inCommit -PathType Leaf) -or (Get-FileHash -Algorithm SHA256 -LiteralPath $inCommit).Hash.ToLower() -cne $hash)
    {
        Stop-Release "package-files/$name in this commit isn't the file its list names"
    }

    $listedGameFiles[$name.ToLower()] = $true
    $inPackage = Join-Path $Package $name

    if (-not (Test-Path -LiteralPath $inPackage -PathType Leaf))
    {
        Stop-Release "the game file $name is not in the package"
    }

    if ((Get-FileHash -Algorithm SHA256 -LiteralPath $inPackage).Hash.ToLower() -cne $hash)
    {
        Stop-Release "the game file $name in the package isn't the one this commit lists"
    }
}

# Nothing else is in the commit's folder, apart from its notes, and nothing in it is a link, which would be followed to wherever it
# points
$gameFolder = Join-Path $Repository 'package-files'
$gameFolderPath = (Resolve-Path -LiteralPath $gameFolder).Path.TrimEnd('\', '/')

foreach ($item in @(Get-ChildItem -LiteralPath $gameFolder -Recurse -Force))
{
    $name = $item.FullName.Substring($gameFolderPath.Length + 1) -replace '\\', '/'

    if ($item.Attributes -band [System.IO.FileAttributes]::ReparsePoint)
    {
        Stop-Release "package-files/$name is a link, and every game file has to be a plain file"
    }

    if (-not $item.PSIsContainer -and $name -cnotin 'README.md', 'SHA256SUMS.txt', '.gitattributes' -and -not $listedGameFiles.ContainsKey($name.ToLower()))
    {
        Stop-Release "package-files/$name isn't on package-files/SHA256SUMS.txt"
    }
}

# THE PICTURES THE GAME ASKS FOR (added 2026-12-14 for the AvP port). The list above says what goes in, but not that it is everything the
# game reads, so a picture left off the list with its file would still pass. Here the game's own code says: every name in kShippedNames
# (avpx/game/weather-water/star_picture_nearest.h) has to be on the list as graphics/AvPx/planets/<name>.dds, every such picture on the list has to be one of
# those names, and the sky's clouds, kSkyCloudsFile (avpx/game/hud/d3d_hud.h), has to be on the list too. The list's own check above has
# then already found each one in the package, byte for byte. A commit whose game has no star system yet has no kShippedNames, and then
# nothing is asked of it, which is said below. A header that is there but can't be read as a plain list of names is a refusal, never a pass.
$shippedHeader = Join-Path $Repository 'avpx/game/weather-water/star_picture_nearest.h'
$listedPictures = @($listedGameFiles.Keys | Where-Object { $_ -like 'graphics/avpx/planets/*' })

if (Test-Path -LiteralPath $shippedHeader -PathType Leaf)
{
    $shippedNames = @()
    $inList = $false

    foreach ($sourceLine in @(Get-Content -LiteralPath $shippedHeader))
    {
        $code = ($sourceLine -replace '//.*$', '').Trim()

        if (-not $inList)
        {
            $inList = $code -cmatch '\bkShippedNames\[\]\s*=\s*$'
            continue
        }

        if ($code -ceq '' -or $code -ceq '{') { continue }
        if ($code -ceq '};') { $inList = $false; break }
        if ($code -cnotmatch '^"([a-z0-9-]{1,31})",?$') { Stop-Release "avpx/game/weather-water/star_picture_nearest.h's kShippedNames has a line this check can't read: $code" }

        $shippedNames += $Matches[1]
    }

    if ($inList -or $shippedNames.Count -eq 0)
    {
        Stop-Release "avpx/game/weather-water/star_picture_nearest.h's kShippedNames couldn't be read: no names, or no end"
    }

    foreach ($shipped in $shippedNames)
    {
        if (-not $listedGameFiles.ContainsKey("graphics/avpx/planets/$shipped.dds"))
        {
            Stop-Release "the game asks for graphics/AvPx/planets/$shipped.dds (kShippedNames), and package-files/SHA256SUMS.txt doesn't list it"
        }
    }

    foreach ($picture in $listedPictures)
    {
        if ($shippedNames -cnotcontains ($picture -replace '^graphics/avpx/planets/', '' -replace '\.dds$', ''))
        {
            Stop-Release "package-files/$picture is listed, and the game never asks for it (it isn't in kShippedNames)"
        }
    }

    Write-Host "The game's pictures: all $($shippedNames.Count) of kShippedNames are listed, and in the package"
}
else
{
    Write-Host "The game's pictures: this commit has no avpx/game/weather-water/star_picture_nearest.h (no star system yet), so no planet picture is asked for; $($listedPictures.Count) are listed"
}

$hudHeader = Join-Path $Repository 'avpx/game/hud/d3d_hud.h'
$cloudsLine = @(if (Test-Path -LiteralPath $hudHeader -PathType Leaf) { Get-Content -LiteralPath $hudHeader | Where-Object { $_ -cmatch '\bkSkyCloudsFile\[\]' } })
$cloudsName = '\bkSkyCloudsFile\[\]\s*=\s*"(graphics/AvPx/sky/[A-Za-z0-9_-]+\.rim)";'

if ($cloudsLine.Count -gt 1 -or ($cloudsLine.Count -eq 1 -and $cloudsLine[0] -cnotmatch $cloudsName))
{
    Stop-Release "avpx/game/hud/d3d_hud.h's kSkyCloudsFile couldn't be read as one file name"
}

if ($cloudsLine.Count -eq 1)
{
    $clouds = [regex]::Match($cloudsLine[0], $cloudsName).Groups[1].Value

    if (-not $listedGameFiles.ContainsKey($clouds.ToLower()))
    {
        Stop-Release "the game asks for $clouds (kSkyCloudsFile), and package-files/SHA256SUMS.txt doesn't list it"
    }

    Write-Host "The sky's clouds: $clouds is listed, and in the package"
}
else
{
    Write-Host "The sky's clouds: this commit's game names no kSkyCloudsFile, so no cloud picture is asked for"
}

# The list of hashes is what someone checks their copy against, so every file has to be on it, and every line has to be right.
$packageFolder = (Resolve-Path -LiteralPath $Package).Path.TrimEnd('\', '/')
$listed = @{}

foreach ($line in @(Get-Content -LiteralPath (Join-Path $Package 'SHA256SUMS.txt')))
{
    $hash, $name = $line -split '  ', 2
    $listed[$name] = $hash
}

foreach ($file in @(Get-ChildItem -LiteralPath $Package -Recurse -File))
{
    $name = $file.FullName.Substring($packageFolder.Length + 1) -replace '\\', '/'

    if ($name -ceq 'SHA256SUMS.txt')
    {
        continue
    }

    if (-not $listed.ContainsKey($name))
    {
        Stop-Release "$name is in the package, but not on its list of hashes"
    }

    if ((Get-FileHash -Algorithm SHA256 -LiteralPath $file.FullName).Hash.ToLower() -cne $listed[$name])
    {
        Stop-Release "$name doesn't match its hash on the list"
    }

    $listed.Remove($name)
}

if ($listed.Count -gt 0)
{
    Stop-Release "the list of hashes names a file that isn't in the package: $(@($listed.Keys)[0])"
}

# Each program and library in bin comes with its licence. licences/README.txt names each one once, at the start of a line, with the
# licences in licences that go with it, and each of those has to be there and not empty. So no library can go out without its licence.
# (LICENCE-NOTICES-1, added 2026-11-08.)
$licenceList = Join-Path $Package 'licences/README.txt'

if (-not (Test-Path -LiteralPath $licenceList -PathType Leaf))
{
    Stop-Release 'licences/README.txt is not in the package'
}

$licenceLines = @(Get-Content -LiteralPath $licenceList)

foreach ($binary in @(Get-ChildItem -LiteralPath (Join-Path $Package 'bin') -File | Where-Object { $_.Extension -in '.exe', '.dll' } | Sort-Object Name))
{
    $line = @($licenceLines | Where-Object { $_.StartsWith("bin/$($binary.Name): ", [System.StringComparison]::OrdinalIgnoreCase) })

    if ($line.Count -eq 0)
    {
        Stop-Release "bin/$($binary.Name) isn't named in licences/README.txt, so its licence wouldn't go with it"
    }

    if ($line.Count -gt 1)
    {
        Stop-Release "bin/$($binary.Name) is named more than once in licences/README.txt"
    }

    $licenceFiles = @([regex]::Matches($line[0], 'licences/[A-Za-z0-9_-][A-Za-z0-9_.-]*\.txt') | ForEach-Object { $_.Value })

    if ($licenceFiles.Count -eq 0)
    {
        Stop-Release "licences/README.txt names no licence for bin/$($binary.Name)"
    }

    foreach ($licence in $licenceFiles)
    {
        $licencePath = Join-Path $Package $licence

        if (-not (Test-Path -LiteralPath $licencePath -PathType Leaf) -or (Get-Item -LiteralPath $licencePath).Length -eq 0)
        {
            Stop-Release "$licence, the licence for bin/$($binary.Name), is missing or empty"
        }
    }

    # A source the line says is in the package has to be there. OpenAL Soft's isn't all in this repository, so its line has to name one.
    $sources = @([regex]::Matches($line[0], 'licences/sources/[A-Za-z0-9_-][A-Za-z0-9_./-]*[A-Za-z0-9_-]') | ForEach-Object { $_.Value })

    if ($binary.Name -ieq 'OpenAL32.dll' -and $sources.Count -eq 0)
    {
        Stop-Release "licences/README.txt names no source in licences/sources for bin/OpenAL32.dll, and its source isn't all in this repository"
    }

    foreach ($source in $sources)
    {
        $sourcePath = Join-Path $Package $source
        $there = -not $source.Contains('..') -and (((Test-Path -LiteralPath $sourcePath -PathType Leaf) -and (Get-Item -LiteralPath $sourcePath).Length -gt 0) -or
            ((Test-Path -LiteralPath $sourcePath -PathType Container) -and @(Get-ChildItem -LiteralPath $sourcePath -Recurse -File).Count -gt 0))

        if (-not $there)
        {
            Stop-Release "$source, the source licences/README.txt names for bin/$($binary.Name), is missing or empty"
        }
    }
}

Write-Host 'The package has everything it should, and it matches this commit.'

# Said outright, because GitHub ends a step by exiting with whatever the last program to run left behind, whatever this script thought.
exit 0
