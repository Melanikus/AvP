<#
Checks that every program and library the game's package is built from is built the same way every time: the same commit built twice must give
the same bytes, so that what VirusTotal scanned and what a player downloads can be shown to be the very same files. tools/build-and-package.ps1
runs this before it builds anything, so every pull request's Game build runs it, and so does every test build and every release.

WHY: a compiler and a linker put the clock and the folder they ran in into what they make, unless told not to. Measured on 2026-11-22 (AvPx
#288 and #289, Frost): the same commit built twice on GitHub gave a different AvP_Classic.exe, libbinkdec.dll, fmt.dll and openal32.dll, each
time; with the switches below, the same files, byte for byte. This check is what keeps a later change from quietly taking a switch out again.

WHAT IT ASKS, of each project the game's solution (projects/windows/AvP.sln) builds:
- the Release compile has /Brepro (no clock in the objects), /experimental:deterministic (the compiler refuses or warns about anything that
  would make its output differ, such as __DATE__) and /pathmap:<folder>=<name> (the build's own folder isn't written in). The Release settings are
  one group, Condition="'$(Configuration)'=='Release'", which Win32 and x64 both build with (x64 added 2026-12-18 for the AvP port), so the two can't
  drift apart;
- the Release link has /Brepro (the program's time stamp and its .pdb's identity come from its contents, not the clock);
- any other AdditionalOptions in the project keeps the ones above (it holds %(AdditionalOptions)), so nothing elsewhere replaces them;
- the solution builds it, when the solution is built as Release|Win32 or Release|x64 (build-and-package.ps1 builds one of them), and as its own
  Release of that platform: the solution's ProjectConfigurationPlatforms has <its id>.Release|Win32.ActiveCfg and .Build.0 = Release|Win32, and
  <its id>.Release|x64.ActiveCfg and .Build.0 = Release|x64, each once. A project the solution
  mapped to Debug|Win32 would build without the switches above (Dietrich's NIT 1, 2026-12-01).
The same is asked of each project one of those builds itself, through an MSBuild task (added 2026-12-18 for the AvP port: AvP.vcxproj builds
tools/shader_bake/shader_bake.vcxproj so, and runs it to bake the shaders into the game), but for the solution's part: instead, the task must
hand it the build's own Configuration and Platform, each once, and name it by a plain path inside the repository.
And of the libraries vcpkg builds for it: vcpkg-configuration.json uses our triplets folder, and each of our two triplets links with /Brepro and
/PDBALTPATH:%_PDB% (VCPKG_LINKER_FLAGS; /PDBALTPATH:%_PDB% keeps the folder a library was built in out of it): x86-windows, the 32-bit game's
libraries, and x64-windows, the 64-bit game's and vcpkg's own build-time tools' (both triplets, and /PDBALTPATH, added 2026-12-18 for the AvP port).
The switches must be written exactly so: the compiler doesn't promise to read another spelling the same way.

WHAT IT CAN'T SEE: a switch added or taken away some other way, such as by a .props file a project imports, a Directory.Build file, or MSBuild's
command line. The proof that the bytes really are the same is two builds of one commit (the Game build run twice: its log lists every file's
hash). Goes online for nothing.
#>
param([string]$Repository = '')

$ErrorActionPreference = 'Stop'

# Worked out here and not in param(), because older PowerShell doesn't know where the script is until it's finished reading that
if (-not $Repository)
{
    $Repository = Split-Path -Parent $PSScriptRoot
}

function Refuse([string]$why)
{
    Write-Host "REFUSED: $why"
    exit 1
}

$root = [System.IO.Path]::GetFullPath($Repository).TrimEnd('\', '/')
$msbuildSpace = 'http://schemas.microsoft.com/developer/msbuild/2003'
$releaseCondition = "'`$(Configuration)'=='Release'"
$platforms = @('Win32', 'x64')
$debugCondition = "'`$(Configuration)|`$(Platform)'=='Debug|Win32'"

# A path inside the repository, or refused: a solution names its projects, and a name that leads out of the repository is not one of ours
function Inside-Repository([string]$path, [string]$what)
{
    $full = [System.IO.Path]::GetFullPath($path)

    if (-not $full.StartsWith($root + [System.IO.Path]::DirectorySeparatorChar, [System.StringComparison]::OrdinalIgnoreCase))
    {
        Refuse "$what is outside the repository: $full"
    }

    if (-not (Test-Path -LiteralPath $full -PathType Leaf))
    {
        Refuse "$what isn't there: $full"
    }

    return $full
}

# A project file, read as XML that may name no other file: no DTD, nothing fetched (a project is code from a pull request, so it is read as hostile)
function Read-Project([string]$path)
{
    $settings = New-Object System.Xml.XmlReaderSettings
    $settings.DtdProcessing = [System.Xml.DtdProcessing]::Prohibit
    $settings.XmlResolver = $null
    $reader = [System.Xml.XmlReader]::Create($path, $settings)

    try
    {
        $document = New-Object System.Xml.XmlDocument
        $document.XmlResolver = $null
        $document.Load($reader)
        return $document
    }
    catch
    {
        Refuse "$path can't be read as a project: $($_.Exception.Message)"
    }
    finally
    {
        $reader.Dispose()
    }
}

# The words of an AdditionalOptions, split where MSBuild splits them for the compiler: at spaces
function Words-Of($element)
{
    return @(([string]$element.InnerText).Trim() -split '\s+' | Where-Object { $_ -ne '' })
}

# One project: its Release compile and link (Win32 and x64 alike), and every other AdditionalOptions in it
function Check-Project([string]$path, [string]$name)
{
    $document = Read-Project $path
    $space = New-Object System.Xml.XmlNamespaceManager($document.NameTable)
    $space.AddNamespace('m', $msbuildSpace)

    if ($document.DocumentElement.LocalName -cne 'Project' -or $document.DocumentElement.NamespaceURI -cne $msbuildSpace)
    {
        Refuse "${name}: $path is not an MSBuild project"
    }

    $releases = @($document.SelectNodes('/m:Project/m:ItemDefinitionGroup', $space) | Where-Object { ($_.GetAttribute('Condition') -replace '\s', '') -ceq $releaseCondition })

    if ($releases.Count -ne 1)
    {
        Refuse "${name}: $($releases.Count) Release ItemDefinitionGroups, where there must be exactly 1"
    }

    $release = $releases[0]
    $compile = @($release.SelectNodes('m:ClCompile/m:AdditionalOptions', $space))
    $link = @($release.SelectNodes('m:Link/m:AdditionalOptions', $space))

    if ($compile.Count -ne 1)
    {
        Refuse "${name}: the Release compile has $($compile.Count) AdditionalOptions, where there must be exactly 1 (holding /Brepro /experimental:deterministic /pathmap:)"
    }

    if ($link.Count -ne 1)
    {
        Refuse "${name}: the Release link has $($link.Count) AdditionalOptions, where there must be exactly 1 (holding /Brepro)"
    }

    # The switches are for every platform: a condition on them, or on the compile or link that holds them, could leave one platform without them
    foreach ($element in @($compile[0], $compile[0].ParentNode, $link[0], $link[0].ParentNode))
    {
        if ($element.HasAttribute('Condition'))
        {
            Refuse "${name}: the Release $($element.LocalName) holding the switches has a condition of its own, so a platform could build without them: $($element.GetAttribute('Condition'))"
        }
    }

    $compileWords = Words-Of $compile[0]
    $linkWords = Words-Of $link[0]

    foreach ($wanted in @('/Brepro', '/experimental:deterministic'))
    {
        if (-not ($compileWords -ccontains $wanted))
        {
            Refuse "${name}: the Release compile has no $wanted"
        }
    }

    if (@($compileWords | Where-Object { $_.StartsWith('/pathmap:', [System.StringComparison]::Ordinal) -and $_.Length -gt '/pathmap:'.Length }).Count -eq 0)
    {
        Refuse "${name}: the Release compile has no /pathmap:<folder>=<name>"
    }

    if (-not ($linkWords -ccontains '/Brepro'))
    {
        Refuse "${name}: the Release link has no /Brepro"
    }

    # Every other AdditionalOptions: in the Debug group it can't touch Release; anywhere else it must keep what came before it, or it would replace it
    foreach ($other in @($document.SelectNodes('//m:AdditionalOptions', $space)))
    {
        if ([object]::ReferenceEquals($other, $compile[0]) -or [object]::ReferenceEquals($other, $link[0]))
        {
            continue
        }

        $group = $other.ParentNode

        while ($group -and $group.LocalName -cne 'ItemDefinitionGroup' -and $group.LocalName -cne 'Project')
        {
            $group = $group.ParentNode
        }

        $inDebug = $group -and $group.LocalName -ceq 'ItemDefinitionGroup' -and (($group.GetAttribute('Condition') -replace '\s', '') -ceq $debugCondition)

        if (-not $inDebug -and -not ([string]$other.InnerText).Contains('%(AdditionalOptions)'))
        {
            Refuse "${name}: an AdditionalOptions in $($other.ParentNode.LocalName) outside the Debug group doesn't keep %(AdditionalOptions), so it would replace the Release switches: $($other.InnerText)"
        }
    }
}

# ---- The game's solution: every C++ project it builds (a solution folder, which builds nothing, is passed over; anything else is refused)
$solution = Inside-Repository (Join-Path $root 'projects/windows/AvP.sln') 'the solution projects/windows/AvP.sln'
$cppProject = '{8BC9CEB8-8B4A-11D0-8D11-00A0C91BC942}'
$solutionFolder = '{2150E333-8FDC-42A3-9474-1A3956D46DE8}'
$projects = @()

foreach ($line in [System.IO.File]::ReadAllLines($solution))
{
    if (-not $line.StartsWith('Project(', [System.StringComparison]::Ordinal))
    {
        continue
    }

    $match = [regex]::Match($line, '^Project\("(\{[0-9A-Fa-f-]{36}\})"\) = "([^"]+)", "([^"]+)", "(\{[0-9A-Fa-f-]{36}\})"$')

    if (-not $match.Success)
    {
        Refuse "a project line in the solution this can't read: $line"
    }

    $kind = $match.Groups[1].Value.ToUpperInvariant()

    if ($kind -ceq $solutionFolder)
    {
        continue
    }

    if ($kind -cne $cppProject -or -not $match.Groups[3].Value.EndsWith('.vcxproj', [System.StringComparison]::OrdinalIgnoreCase))
    {
        Refuse "the solution builds $($match.Groups[2].Value) ($($match.Groups[3].Value)), which is not a C++ project this knows how to check"
    }

    $projects += [pscustomobject]@{ Name = $match.Groups[2].Value; Id = $match.Groups[4].Value.ToUpperInvariant(); Path = (Inside-Repository (Join-Path (Split-Path -Parent $solution) $match.Groups[3].Value) "the solution's project $($match.Groups[2].Value)") }
}

if ($projects.Count -eq 0)
{
    Refuse 'the solution names no C++ project'
}

# ---- The projects a project of the solution builds itself, through MSBuild's own MSBuild task (added 2026-12-18 for the AvP port). AvP.vcxproj
# builds tools/shader_bake/shader_bake.vcxproj that way before it compiles, and runs it to bake the shaders into the game. The solution never
# names it, so until then nothing held it to the switches, and two builds of the same commit gave two shader_bake.exe. Each such project is held
# to them as the solution's are. Its task must hand it the build's own Configuration and Platform, each once (when a property is given twice,
# MSBuild takes the last), so a Release build of the game builds it as Release. A task whose projects can't be read as plain paths (a property,
# an item, a wildcard) is refused, because what it builds can't be told.
$builtByProjects = @()

foreach ($project in $projects)
{
    $document = Read-Project $project.Path
    $space = New-Object System.Xml.XmlNamespaceManager($document.NameTable)
    $space.AddNamespace('m', $msbuildSpace)

    foreach ($task in @($document.SelectNodes('//m:MSBuild', $space)))
    {
        $given = @(([string]$task.GetAttribute('Properties')) -split ';' | ForEach-Object { $_.Trim() } | Where-Object { $_ -ne '' })

        foreach ($property in @('Configuration', 'Platform'))
        {
            $settings = @($given | Where-Object { $_.StartsWith("$property=", [System.StringComparison]::OrdinalIgnoreCase) })

            if ($settings.Count -ne 1 -or $settings[0] -cne "$property=`$($property)")
            {
                Refuse "$($project.Name): an MSBuild task doesn't hand on the build's own $property, once, so what it builds could build without the switches: $($task.GetAttribute('Properties'))"
            }
        }

        foreach ($named in @(([string]$task.GetAttribute('Projects')) -split ';' | ForEach-Object { $_.Trim() } | Where-Object { $_ -ne '' }))
        {
            if ($named -match '[$@%*?]' -or -not $named.EndsWith('.vcxproj', [System.StringComparison]::OrdinalIgnoreCase))
            {
                Refuse "$($project.Name): an MSBuild task builds $named, which this can't read as a C++ project's path"
            }

            $path = Inside-Repository (Join-Path (Split-Path -Parent $project.Path) $named) "the project $named, which $($project.Name) builds"
            $builtByProjects += [pscustomobject]@{ Name = [System.IO.Path]::GetFileNameWithoutExtension($path); Path = $path }
        }
    }
}

# ---- What the solution builds each project as, when the solution is built as Release|Win32 or Release|x64. The solution maps its own configuration to each project's,
# in its ProjectConfigurationPlatforms section: a project mapped to Debug|Win32, which the switches below don't cover, would build without them and
# still pass the checks below (Dietrich's NIT 1 on f8013cc5, 2026-12-01). So each C++ project must be built (.Build.0) as Release|Win32
# (.ActiveCfg) when the solution is, and as Release|x64 when the solution is, each said exactly once, in the solution's one such section.
$mapped = @{}
$sections = 0
$inSection = $false

foreach ($line in [System.IO.File]::ReadAllLines($solution))
{
    $said = $line.Trim()

    if ($said -ceq 'GlobalSection(ProjectConfigurationPlatforms) = postSolution')
    {
        $sections++
        $inSection = $true
        continue
    }

    if ($said -ceq 'EndGlobalSection')
    {
        $inSection = $false
        continue
    }

    if (-not $inSection)
    {
        continue
    }

    $match = [regex]::Match($said, '^(\{[0-9A-Fa-f-]{36}\})\.Release\|(Win32|x64)\.(ActiveCfg|Build\.0) = (.*)$')

    if ($match.Success)
    {
        $key = $match.Groups[1].Value.ToUpperInvariant() + ' ' + $match.Groups[2].Value + ' ' + $match.Groups[3].Value

        if ($mapped.ContainsKey($key))
        {
            Refuse "the solution says $($match.Groups[1].Value).Release|$($match.Groups[2].Value).$($match.Groups[3].Value) more than once, so which one counts can't be told"
        }

        $mapped[$key] = $match.Groups[4].Value
    }
}

if ($sections -ne 1)
{
    Refuse "the solution has $sections ProjectConfigurationPlatforms sections, where there must be exactly 1"
}

foreach ($project in $projects)
{
    foreach ($platform in $platforms)
    {
        $as = $mapped[$project.Id + ' ' + $platform + ' ActiveCfg']
        $built = $mapped[$project.Id + ' ' + $platform + ' Build.0']

        if ($as -cne "Release|$platform")
        {
            if ($as) { Refuse "$($project.Name): the solution's Release|$platform builds it as $as, where it must be Release|$platform" }
            Refuse "$($project.Name): the solution's Release|$platform names no configuration for it"
        }

        if ($built -cne "Release|$platform")
        {
            if ($built) { Refuse "$($project.Name): the solution's Release|$platform builds it as $built, where it must be Release|$platform" }
            Refuse "$($project.Name): the solution's Release|$platform doesn't build it"
        }
    }
}

foreach ($project in $projects)
{
    Check-Project $project.Path $project.Name
}

foreach ($project in $builtByProjects)
{
    Check-Project $project.Path $project.Name
}

# ---- vcpkg's libraries: our triplets folder is the one vcpkg uses, and each of our two triplets links with /Brepro and /PDBALTPATH:%_PDB%
$configurationPath = Inside-Repository (Join-Path $root 'vcpkg-configuration.json') 'vcpkg-configuration.json'

try
{
    $configuration = [System.IO.File]::ReadAllText($configurationPath) | ConvertFrom-Json
}
catch
{
    Refuse "vcpkg-configuration.json can't be read as JSON: $($_.Exception.Message)"
}

$overlays = @($configuration.'overlay-triplets' | ForEach-Object { ([string]$_).Replace('\', '/').TrimEnd('/') })

if (-not ($overlays -ccontains './vcpkg-overlay-triplets'))
{
    Refuse "vcpkg-configuration.json's overlay-triplets doesn't name ./vcpkg-overlay-triplets, so vcpkg wouldn't use our triplet: $($overlays -join ', ')"
}

# x86-windows builds the 32-bit game's libraries, and x64-windows the 64-bit game's and vcpkg's own build-time tools (it is vcpkg's host triplet
# too). Each refusal starts with the triplet's name. (The loop, and /PDBALTPATH:%_PDB%, added 2026-12-18 for the AvP port.)
foreach ($tripletName in 'x86-windows', 'x64-windows')
{
    $triplet = Inside-Repository (Join-Path $root "vcpkg-overlay-triplets/$tripletName.cmake") "the triplet vcpkg-overlay-triplets/$tripletName.cmake"
    $linkerSets = 0

    foreach ($line in [System.IO.File]::ReadAllLines($triplet))
    {
        # what a line says, without its comment: CMake's comments start at a # that isn't inside quotes
        $said = ''
        $quoted = $false

        foreach ($letter in $line.ToCharArray())
        {
            if ($letter -eq '"') { $quoted = -not $quoted }
            if ($letter -eq '#' -and -not $quoted) { break }
            $said += $letter
        }

        if (-not $said.Contains('VCPKG_LINKER_FLAGS'))
        {
            continue
        }

        $match = [regex]::Match($said.Trim(), '^set\(\s*(VCPKG_LINKER_FLAGS(_RELEASE|_DEBUG)?)\s+"([^"$]*)"\s*\)$')

        if (-not $match.Success)
        {
            Refuse "${tripletName}: the triplet changes the linker's flags in a way this can't read: $($line.Trim())"
        }

        if ($match.Groups[2].Value -ceq '_DEBUG')
        {
            continue
        }

        $words = @($match.Groups[3].Value -split '\s+')

        if (-not ($words -ccontains '/Brepro'))
        {
            Refuse "${tripletName}: the triplet's $($match.Groups[1].Value) has no /Brepro: $($line.Trim())"
        }

        if ($match.Groups[1].Value -ceq 'VCPKG_LINKER_FLAGS')
        {
            # The flags every library is linked with, release and debug alike, so this one names the .pdb only by its name
            if (-not ($words -ccontains '/PDBALTPATH:%_PDB%'))
            {
                Refuse "${tripletName}: the triplet's VCPKG_LINKER_FLAGS has no /PDBALTPATH:%_PDB%: $($line.Trim())"
            }

            $linkerSets++
        }
    }

    if ($linkerSets -ne 1)
    {
        Refuse "${tripletName}: the triplet sets VCPKG_LINKER_FLAGS $linkerSets times, where it must be exactly once (with /Brepro and /PDBALTPATH:%_PDB%)"
    }
}

Write-Host "check-deterministic-build: $($projects.Count + $builtByProjects.Count) projects ($(((@($projects) + @($builtByProjects)) | ForEach-Object { $_.Name }) -join ', ')) and vcpkg's x86-windows and x64-windows libraries build the same bytes every time (/Brepro, /experimental:deterministic, /pathmap)"
exit 0
