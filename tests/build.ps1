# Builds every test in this folder. Written 2026-11-03 by Melanikus for the AvP port.
#
# This script only builds. Each test becomes a small program in the output folder; running them is a separate step.
# Two automatic checks use it: the one that runs the tests, and CodeQL, which reads code by watching it being compiled.
# That's why it compiles from scratch every time and leaves nothing behind in the repository.
#
# ADDING A TEST: a test is a pair of files with the same name. name.cpp is the test, and name.args is a list of what the
# compiler needs, one or more to a line: settings, folders to search and every source file, the game's real ones
# included. Paths start from the top of the repository. Copy tests/rebeccas_test.args, whose settings are the game's own.
# Nothing else needs changing. A test that needs stand-ins for parts of the game keeps them in tests/name_stubs/, and
# lists that folder in its .args with /Itests/name_stubs, ahead of the game's folders. That order is enough for a stand-in of a library's
# header, but not for one of the game's own headers: the compiler looks first in the folder of the file that asks, so the game's own header
# is taken whenever it sits there. Such a stand-in is named with #pragma include_alias, as tests/net_start_test_stubs/net_start_stand_ins.h
# does, and this script checks, by the compiler's own list of the files it opened, that each one was taken (added 2026-12-18 for the AvP
# port; Get-StandIns, below, says how).
#
# The .args file comes last on the compiler's line, so it can end with /link and settings for the linker.
# Run it from anywhere, in PowerShell:  tests/build.ps1
# To build only one test:  tests/build.ps1 -Only name
# To build only part 0 of 4 (counted from 0), the share a machine runs:  tests/build.ps1 -Part 0 -Parts 4
# To build for 64-bit Windows:  tests/build.ps1 -Platform x64 (x86, the 32-bit game's, when it isn't given: the command lines are then exactly what they were)
# The programs land in $env:RUNNER_TEMP\avp-tests. Outside the automatic checks, they land in AvP-test-out\tests\<this copy's folder name>,
# next to the repository: a folder of this copy's own, so a build here never empties another copy's (modified 2026-11-21, below). Not the
# temp folder: antivirus programs distrust new programs that appear there.
#
# If anything fails, this script stops with a non-zero exit code, and the automatic check fails with it.
#
# Modified 2026-11-08 by Melanikus for the AvP port:
#   every test asks for the C runtime as DLLs (/MD), the same as the game, and one whose settings say anything else is refused, with the
#   reason (STATIC-UNDO-1). For a day the tests were built with the runtime inside them (/MT, STATIC-1). That's undone: Bitdefender flagged
#   the game built that way (#111), and the user ruled static linking out (#125)
#   every test is built with the standard library's own bounds checks, and the guard that refuses to compile one without them, and a test
#   whose settings leave either out, or turn the checks off again, is refused with the reason (STL-HARDEN-1, #140)
#
# Modified 2026-11-21 by Melanikus for the AvP port:
#   outside the automatic checks, each copy of the repository (each worktree) builds into a folder of its own, AvP-test-out\tests\<its folder's
#   name>. This empties its output folder first, and copies side by side shared the AvP-test-out next to them, so a build in one emptied
#   another's tests, take-out copies and sanitizer builds while they ran (2026-11-04, 2026-11-21). The tests\ part keeps the name apart from
#   the folders the take-outs and the sanitizer use there. It is emptied by -LiteralPath, so a [ in a copy's name can never make it empty
#   another copy's folder that the name would match as a pattern.
#
# Modified 2026-11-23 by Melanikus (Drake) for the AvP port (the owner: "You obviously need to paralelize the tests"):
#   -Part and -Parts build one part of the tests, so the Unit tests check runs its parts side by side (.github/workflows/tests.yml). They are
#   shared out as the sanitizer job shares them: in name order, compared letter by letter, the first test to part 0, the second to part 1, and so
#   on, round again, so every test is in exactly one part and a new one joins a part with no change anywhere. A part's number that makes no sense is
#   refused, never read as "every test" or "none". The names of the tests built are written to built.txt beside them, one to a line, so the step
#   that runs them runs exactly those.
#
# Modified 2026-12-21 for the AvP port: the Unit tests check builds every test once, in one job, and its four parts only run them (they install no
#   compiler and build no library: .github/workflows/tests.yml, unit-tests-build, which since 2026-12-22 also holds the checks before the tests). -Part and -Parts stay for a machine that wants just one share.
#
# Modified 2026-12-18 for the AvP port:
#   a test that stands in for some of the game's own headers with #pragma include_alias is compiled with the compiler's own list of every file
#   it opened, and the build fails if one of them has a stand-in's name and isn't that stand-in, or if a stand-in was opened by nothing
#   (Get-StandIns and Test-StandInsTaken, below). Until then net_start_test checked it itself, by reading the #include lines of the files it
#   compiles; reading files named in other files that way was a path a scanner can't follow, and the compiler's list is what really happened.
#
# Modified 2026-12-21 for the AvP port (AvP issue #471, AvPx CI):
#   -Platform x86|x64 (x86 when it isn't given). x86 is what every test has always been, and its command lines are the same word for word. x64 sets the compiler up for
#   64-bit programs (-arch=x64), builds into its own output folder (avp-tests-x64 in the runner's temp folder, AvP-test-out\tests-x64\<this copy's folder name> elsewhere,
#   so a 32-bit build's folder is never emptied by a 64-bit one) and reads the libraries of vcpkg's x64-windows folder where a test's .args names x86-windows: it writes a
#   copy of the .args with that one word changed into the test's own output folder, and the compiler is given the copy. The copy, like the .args, is checked as the rules
#   above say (the checks read the .args itself).

param([string]$Only = '', [int]$Part = 0, [int]$Parts = 0, [ValidateSet('x86', 'x64', IgnoreCase = $false)][string]$Platform = 'x86', [int]$Jobs = 1)

$ErrorActionPreference = 'Stop'

# Any error at all that stops this script ends up here, so the exit code always tells the truth
trap { Write-Host "Could not build the tests: $_"; exit 1 }

# How many tests are compiled side by side: 1 (the default) is one after the other, as it has always been. Refused first, as a part's number is
if ($Jobs -lt 1 -or $Jobs -gt 16)
{
    Write-Host "A number of jobs is from 1 to 16 (asked for $Jobs)"
    exit 1
}

# A part's number that makes no sense is refused first, before any folder is emptied or anything is set up
if ($Parts -lt 0 -or ($Parts -eq 0 -and $Part -ne 0) -or ($Parts -gt 0 -and ($Part -lt 0 -or $Part -ge $Parts -or $Only)))
{
    Write-Host "A part is a number from 0 to one less than -Parts, -Parts is at least 1, and -Only goes without them (asked for part $Part of $Parts, -Only '$Only')"
    exit 1
}

$repository = Split-Path -Parent $PSScriptRoot
# The 32-bit tests keep the folder they have always had; the 64-bit ones have a folder of their own beside it (see the note at the top)
$folderSuffix = if ($Platform -ceq 'x64') { '-x64' } else { '' }
$outputDir  = if ($env:RUNNER_TEMP) { Join-Path $env:RUNNER_TEMP "avp-tests$folderSuffix" } else { Join-Path (Split-Path -Parent $repository) "AvP-test-out\tests$folderSuffix\$(Split-Path -Leaf $repository)" }

# Start from an empty folder, so nothing old can be mistaken for a new build
if (Test-Path -LiteralPath $outputDir) { Remove-Item -LiteralPath $outputDir -Recurse -Force }
New-Item -ItemType Directory -Force $outputDir | Out-Null

# The compiler isn't on the path until Visual Studio has been set up, so find Visual Studio
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$visualStudio = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $visualStudio) { Write-Error 'Visual Studio with the C++ tools was not found' }

# Visual Studio's own PowerShell module sets the compiler up in this window, the way its setup batch file does in a command window, so nothing has to be written to disk to run it.
# The antivirus distrusts a script that writes another to run, and took one of ours. The setup looks for vswhere on the path, so that goes on first. -arch=x86 builds 32-bit programs,
# the same as the game, and -arch=x64 (with -Platform x64) 64-bit ones.
$env:PATH = "$(Split-Path -Parent $vswhere);$env:PATH"
Import-Module (Join-Path $visualStudio 'Common7\Tools\Microsoft.VisualStudio.DevShell.dll')
# THE ONE COMPILER (projects/windows/msvc-pin.props): the tests are built with the same MSVC as the game (-vcvars_ver). On GitHub's runner it is installed
# first, from Microsoft's own installer (tools/install-msvc-pin.ps1, as tools/build-and-package.ps1 does); anywhere else, the tests stop if it isn't there.
. (Join-Path $repository 'tools/msvc-pin-version.ps1')
$msvcPin = Get-MsvcPinVersion $repository
if ($env:GITHUB_ACTIONS -eq 'true')
{
    & (Join-Path $repository 'tools/install-msvc-pin.ps1')
    if ($LASTEXITCODE -ne 0) { Write-Error "MSVC $msvcPin could not be installed (tools/install-msvc-pin.ps1 said why, above)" }
}
Get-MsvcPinFolder $visualStudio $msvcPin | Out-Null
Enter-VsDevShell -VsInstallPath $visualStudio -SkipAutomaticLocation -DevCmdArguments "-arch=$Platform -host_arch=amd64 -no_logo -vcvars_ver=$msvcPin" | Out-Null

# Runs one of the compiler's programs in a folder and gives back its exit code. What it says goes in a file, and anything it says as an error in that file's .errors. It's started this way,
# and not by its name on its own, because Windows PowerShell takes anything a program writes as an error as the script failing.
function Invoke-Tool([string]$program, [string]$arguments, [string]$folder, [string]$saysTo)
{
    $found = (Get-Command $program -CommandType Application -ErrorAction Stop | Select-Object -First 1).Source
    $started = @{ FilePath = $found; WorkingDirectory = $folder; NoNewWindow = $true; PassThru = $true; RedirectStandardOutput = $saysTo; RedirectStandardError = "$saysTo.errors" }

    # Start-Process refuses an empty list of arguments, and a program run on its own has none
    if ($arguments) { $started.ArgumentList = $arguments }

    $process = Start-Process @started
    $handle = $process.Handle    # without asking for this, Windows PowerShell can't read the exit code afterwards
    $process.WaitForExit()
    return $process.ExitCode
}

# Starts one of the compiler's programs in a folder, as Invoke-Tool does, and gives back the process without waiting for it. What it says goes in the file saysTo, and anything it says as
# an error in saysTo.errors. Its handle is taken at once, because without it Windows PowerShell can't read the exit code afterwards.
function Start-Tool([string]$program, [string]$arguments, [string]$folder, [string]$saysTo)
{
    $found = (Get-Command $program -CommandType Application -ErrorAction Stop | Select-Object -First 1).Source
    $started = @{ FilePath = $found; WorkingDirectory = $folder; NoNewWindow = $true; PassThru = $true; RedirectStandardOutput = $saysTo; RedirectStandardError = "$saysTo.errors" }
    if ($arguments) { $started.ArgumentList = $arguments }

    $process = Start-Process @started
    $null = $process.Handle
    return $process
}

# THE STAND-INS FOR THE GAME'S OWN HEADERS (added 2026-12-18 for the AvP port). A test names such a stand-in with a line like
#     #pragma include_alias("module.h", "net_start_stand_in_for/module.h")
# in a header of its tests/<test>_stubs folder that every file it compiles reads first (/FI). The compiler then takes the stand-in for that name
# before it looks anywhere, so the game's own module.h is never read, wherever it is. But a file that asks for the same header by another name
# (with a folder in front, say) isn't sent to the stand-in, and the game's own header is then taken without a sound: the test still builds, and
# can pass. So such a test is compiled with the compiler's own list of every file it opened, and checked by it (Test-StandInsTaken, below).

# Reads the stand-ins a test names: the #pragma include_alias lines of the headers directly in tests/<test>_stubs. Gives back, for each name the
# lines send somewhere, its Name as the lines ask for it (module.h, enet/enet.h) and its Path, the stand-in's full path. A test without such lines
# gets nothing back. Anything this can't read plainly stops the build, saying why, so a stand-in can never drop out of the check unseen: a line it
# can't read, a stand-in that isn't there, or a file in a stand-ins' folder that no line sends anything to.
function Get-StandIns([string]$testName)
{
    $stubs = Join-Path $PSScriptRoot "${testName}_stubs"
    if (-not (Test-Path -LiteralPath $stubs -PathType Container)) { return }

    $targets = @{}    # each name a line sends somewhere, and where it sends it
    $folders = @{}    # the folders the stand-ins are in, each with a line that names it

    foreach ($header in @(Get-ChildItem -LiteralPath $stubs -Filter '*.h' -File))
    {
        $number = 0

        foreach ($line in [System.IO.File]::ReadAllLines($header.FullName))
        {
            $number++
            $where = "tests/${testName}_stubs/$($header.Name):$number"

            # Only a line that is the #pragma itself is read: one that only speaks of it, in a comment, isn't
            if ($line -notmatch '^\s*#\s*pragma\s+include_alias\b') { continue }

            # Exactly the two shapes the compiler takes, each written one way only: both names in quotes, or both in angle brackets
            $found = [regex]::Match($line, '^#pragma include_alias\((?:"(?<name>[^"<>]+)", "(?<target>[^"<>]+)"|<(?<name>[^"<>]+)>, <(?<target>[^"<>]+)>)\)$')
            if (-not $found.Success) { throw "$where names a stand-in in a way this script doesn't read: $line" }

            $name = $found.Groups['name'].Value
            $target = $found.Groups['target'].Value

            # Both are plain paths: parts of letters, digits, _, - and . split by /, none of them . or .. And the stand-in has the same name as
            # what it stands in for, in a folder of stand-ins, so the name of a file the compiler opened says which stand-in it should have been
            foreach ($path in $name, $target)
            {
                $parts = @($path -split '/')

                if ($path -cnotmatch '^[A-Za-z0-9_.-]+(/[A-Za-z0-9_.-]+)*$' -or $parts -ccontains '.' -or $parts -ccontains '..')
                {
                    throw "$where names `"$path`", which isn't a plain path inside tests/${testName}_stubs: $line"
                }
            }

            if (-not $target.EndsWith("/$name", [StringComparison]::Ordinal))
            {
                throw "$where sends `"$name`" to `"$target`", which isn't that same name in a folder of stand-ins: $line"
            }

            if ($targets.ContainsKey($name) -and $targets[$name] -cne $target)
            {
                throw "$where sends `"$name`" to `"$target`", but another line sends it to `"$($targets[$name])`""
            }

            $targets[$name] = $target
            $folders[$target.Substring(0, $target.Length - $name.Length - 1)] = $where
        }
    }

    foreach ($name in @($targets.Keys | Sort-Object))
    {
        $path = [System.IO.Path]::GetFullPath((Join-Path $stubs $targets[$name]))
        if (-not (Test-Path -LiteralPath $path -PathType Leaf)) { throw "tests/${testName}_stubs sends `"$name`" to $($targets[$name]), and there's no such file" }

        [pscustomobject]@{ Name = $name; Path = $path }
    }

    # Each file in a folder of stand-ins is sent something by a line. One that isn't would be passed by, and the game's own header taken in its
    # place, so the build stops instead
    foreach ($folder in @($folders.Keys))
    {
        $inside = [System.IO.Path]::GetFullPath((Join-Path $stubs $folder))

        foreach ($file in @(Get-ChildItem -LiteralPath $inside -Recurse -File))
        {
            $stoodIn = "$folder/" + $file.FullName.Substring($inside.Length + 1).Replace('\', '/')

            if (@($targets.Values) -cnotcontains $stoodIn)
            {
                throw "tests/${testName}_stubs/$stoodIn is a stand-in that no #pragma include_alias sends anything to, so the game's own header would be taken in its place: name it in a line, or take it away"
            }
        }
    }
}

# Reads the compiler's own lists of what it opened and gives back what is wrong, one line for each, or nothing. cl writes the lists when it's asked
# with /sourceDependencies <folder>: one JSON file for each file it compiles, as Microsoft documents them: Version, then Data.Source, the file
# compiled, and Data.Includes, the full path of each file it opened for it. They hold no words of any language, so they read the same on every
# machine (the words /showIncludes prints are the compiler's language's: Portuguese on a Brazilian machine). Each file the test compiles must
# have exactly one list. A file opened by a stand-in's name must be that very stand-in, and each stand-in must have been opened by at least one
# file. The lists are read strictly: a list that isn't there, or isn't exactly that, is a failure, never "nothing opened".
function Test-StandInsTaken([string]$testName, [string]$settings, [string]$listFolder, [object[]]$standIns)
{
    $wrong = [System.Collections.Generic.List[string]]::new()

    # The files the test compiles: each word of its settings that isn't a switch and ends in .c or .cpp, as a full path
    $sources = @(@($settings -split '\s+') | Where-Object { $_ -cnotmatch '^[/-]' -and $_ -match '\.(c|cpp)$' } | ForEach-Object { [System.IO.Path]::GetFullPath((Join-Path $repository $_)) })
    if (@($sources | Sort-Object -Unique).Count -ne $sources.Count) { $wrong.Add("$testName.args lists a file to compile twice") }

    $listed = @{}    # each file compiled, and the name of its list
    $opened = @{}    # each stand-in, and how many times it was opened

    foreach ($standIn in $standIns) { $opened[$standIn.Path] = 0 }

    foreach ($list in @(Get-ChildItem -LiteralPath $listFolder -File))
    {
        try
        {
            $read = [System.IO.File]::ReadAllText($list.FullName) | ConvertFrom-Json
            $source = $read.Data.Source
            $includes = $read.Data.Includes

            if ($read.Version -isnot [string] -or $read.Version -cnotmatch '^1\.[0-9]+$')
            {
                $wrong.Add("the compiler's list $($list.Name) is of version '$($read.Version)', and this script reads 1.x only")
                continue
            }

            if ($source -isnot [string] -or $includes -isnot [System.Array] -or $includes.Count -eq 0)
            {
                $wrong.Add("the compiler's list $($list.Name) doesn't hold the file compiled (Data.Source) and the files opened for it (Data.Includes)")
                continue
            }

            $compiled = @($sources | Where-Object { [string]::Equals($_, $source, [StringComparison]::OrdinalIgnoreCase) })

            if ($compiled.Count -ne 1 -or $listed.ContainsKey($source))
            {
                $wrong.Add("the compiler's list $($list.Name) is for $source, which isn't one of the files $testName.args compiles, or has a list already")
                continue
            }

            $listed[$source] = $list.Name

            foreach ($include in $includes)
            {
                if ($include -isnot [string] -or -not [System.IO.Path]::IsPathRooted($include))
                {
                    $wrong.Add("the compiler's list $($list.Name) holds '$include', which isn't a full path")
                    continue
                }

                $file = [System.IO.Path]::GetFullPath($include)

                foreach ($standIn in $standIns)
                {
                    if (-not $file.EndsWith('\' + $standIn.Name.Replace('/', '\'), [StringComparison]::OrdinalIgnoreCase)) { continue }

                    if ([string]::Equals($file, $standIn.Path, [StringComparison]::OrdinalIgnoreCase)) { $opened[$standIn.Path]++ }
                    else { $wrong.Add("$($compiled[0]) opened $file, which has the name `"$($standIn.Name)`" but isn't its stand-in, $($standIn.Path): the game's own header was taken") }
                }
            }
        }
        catch
        {
            $wrong.Add("the compiler's list $($list.Name) couldn't be read: $($_.Exception.Message)")
        }
    }

    foreach ($source in $sources)
    {
        if (-not $listed.ContainsKey($source)) { $wrong.Add("the compiler left no list of what it opened for $source, so it can't be checked") }
    }

    foreach ($standIn in $standIns)
    {
        if ($opened[$standIn.Path] -eq 0) { $wrong.Add("no file of $testName opened the stand-in $($standIn.Path): a #pragma include_alias sends `"$($standIn.Name)`" to it, and nothing asks for that") }
    }

    if ($wrong.Count -eq 0)
    {
        $times = ($opened.Values | Measure-Object -Sum).Sum
        Write-Host "${testName}: the compiler's own lists of the $($sources.Count) files it compiled show each of the $($standIns.Count) stand-ins taken, $times times in all, and no other file by their names"
    }

    return $wrong
}

$tests = @(Get-ChildItem -Path (Join-Path $PSScriptRoot '*.args') | Where-Object { -not $Only -or $_.BaseName -ceq $Only })

if ($Parts -gt 0)
{
    $names = [string[]]@($tests | ForEach-Object { $_.BaseName })
    [Array]::Sort($names, [StringComparer]::Ordinal)
    $mine = @(for ($i = $Part; $i -lt $names.Count; $i += $Parts) { $names[$i] })
    Write-Host "Part $($Part + 1) of ${Parts}: $($mine.Count) of the $($names.Count) tests: $($mine -join ', ')"
    $tests = @($tests | Where-Object { $mine -ccontains $_.BaseName })
}

if ($tests.Count -eq 0) { Write-Error 'No tests found to build' }

# EVERY TEST IS CHECKED AND MADE READY FIRST, then compiled (2026-12-21, so that tests can be compiled side by side: -Jobs). A refusal of any test's settings stops the build before any test is
# compiled, with the same words as before.
$prepared = [System.Collections.Generic.List[object]]::new()

foreach ($test in $tests)
{
    # STATIC-UNDO-1: a test is built the way the game is, with the C runtime as DLLs (/MD), so it runs the runtime the game runs. Not with the
    # runtime inside it (/MT), and not with the debug runtime (/MDd, /MTd), which no player has. The game's own settings are in
    # projects/windows/AvP.vcxproj. It's checked before anything is built, so the reason is plain, and a test copied from an older branch, still
    # on /MT, is caught here instead of passing on a runtime the game doesn't use.
    $settings = [System.IO.File]::ReadAllText($test.FullName)

    if ($settings -cmatch '(^|\s)[/-](MT|MTd|MDd)(?=\s|$)')
    {
        Write-Host "$($test.Name) asks for the C runtime as /$($Matches[2]). Every test is built with /MD, the C runtime as DLLs, the same as the game (STATIC-UNDO-1)"
        exit 1
    }

    if ($settings -cnotmatch '(^|\s)[/-]MD(?=\s|$)')
    {
        Write-Host "$($test.Name) doesn't ask for /MD. Every test is built with /MD, the C runtime as DLLs, the same as the game (STATIC-UNDO-1)"
        exit 1
    }

    # STL-HARDEN-1 (#140): every test is built with the standard library's own bounds checks (/D_MSVC_STL_HARDENING=1). With them, looking
    # past the end of a std::vector or another of its containers stops the test at once. Without them, it reads whatever is in memory there,
    # and a check can pass by luck. tests/every_test/every_test.h, which every C++ file of a test reads first (/Itests/every_test
    # /FIevery_test.h), refuses to compile if they're off. A setting that turns them off again, or a part of them, is refused here too.
    if ($settings -cnotmatch '(^|\s)[/-]D_MSVC_STL_HARDENING=1(?=\s|$)')
    {
        Write-Host "$($test.Name) doesn't ask for /D_MSVC_STL_HARDENING=1. Every test is built with the standard library's bounds checks (STL-HARDEN-1, #140)"
        exit 1
    }

    $offAgain = @([regex]::Matches($settings, '(^|\s)([/-][DU]_MSVC_STL_HARDENING\S*)') | Where-Object { $_.Groups[2].Value.Substring(1) -cne 'D_MSVC_STL_HARDENING=1' })

    if ($offAgain.Count -gt 0)
    {
        Write-Host "$($test.Name) asks for $($offAgain[0].Groups[2].Value), which could turn the standard library's bounds checks, or a part of them, off again. Every test is built with just /D_MSVC_STL_HARDENING=1 (STL-HARDEN-1, #140)"
        exit 1
    }

    if ($settings -cnotmatch '(^|\s)[/-]Itests/every_test(?=\s|$)' -or $settings -cnotmatch '(^|\s)[/-]FIevery_test\.h(?=\s|$)')
    {
        Write-Host "$($test.Name) doesn't ask for /Itests/every_test /FIevery_test.h, the guard that refuses to compile a test without the standard library's bounds checks (STL-HARDEN-1, #140)"
        exit 1
    }

    $objectDir = Join-Path $outputDir ($test.BaseName + '_objects')
    New-Item -ItemType Directory -Force $objectDir | Out-Null

    # A test that stands in for some of the game's own headers is compiled with the compiler's own list of every file it opened, in a folder of
    # its own, and checked by that list once it's built (Get-StandIns, above)
    $standIns = @(Get-StandIns $test.BaseName)
    $listFolder = Join-Path $outputDir ($test.BaseName + '_opened')
    $listing = ''

    if ($standIns.Count -gt 0)
    {
        New-Item -ItemType Directory -Force $listFolder | Out-Null
        $listing = "/sourceDependencies `"$listFolder`" "
    }

    # The settings the compiler is given: the test's own .args file, and for a 64-bit build a copy of it with vcpkg's x86-windows folder named x64-windows (the only word
    # in any test's settings that says which Windows it is for), written beside the test's objects
    $argsFile = $test.FullName

    if ($Platform -ceq 'x64')
    {
        $argsFile = Join-Path $outputDir ($test.BaseName + '_x64.args')
        [System.IO.File]::WriteAllText($argsFile, $settings.Replace('vcpkg_installed/x86-windows/', 'vcpkg_installed/x64-windows/'))
    }

    $saysTo = Join-Path $outputDir ($test.BaseName + '_build.txt')
    $prepared.Add([pscustomobject]@{
        Test = $test; Settings = $settings; StandIns = $standIns; ListFolder = $listFolder; SaysTo = $saysTo
        Arguments = "/nologo `"/Fe:$outputDir\$($test.BaseName).exe`" `"/Fo:$objectDir/`" $listing`"@$argsFile`""
    })
}

# What one finished compile means: what the compiler said goes on the screen (so that the automatic check's log has it), a compile that failed stops the build, and so does a stand-in the
# compiler's own list doesn't show taken. They are looked at in the order of the tests, so a log reads the same whatever -Jobs is.
function Complete-Build($item, $process, $stillRunning)
{
    $process.WaitForExit()
    $exitCode = $process.ExitCode
    $test = $item.Test

    Get-Content -LiteralPath $item.SaysTo, "$($item.SaysTo).errors" -ErrorAction SilentlyContinue

    $failed = $exitCode -ne 0
    $wrong = @()

    if (-not $failed -and $item.StandIns.Count -gt 0) { $wrong = @(Test-StandInsTaken $test.BaseName $item.Settings $item.ListFolder $item.StandIns) }

    if ($failed -or $wrong.Count -gt 0)
    {
        # The others still compiling are stopped: the build has failed
        foreach ($other in $stillRunning) { try { if (-not $other.HasExited) { $other.Kill($true) } } catch { try { $other.Kill() } catch { } } }

        if ($failed)
        {
            Write-Host "Could not build $($test.Name)"
        }
        else
        {
            $wrong | ForEach-Object { Write-Host $_ }
            Write-Host "Could not build $($test.Name): the compiler's own lists of what it opened don't show each of its stand-ins taken in place of the game's own header (above)"
        }

        exit 1
    }
}

# The compiles, -Jobs of them at a time, each in its own folders and files (its objects, its program, its lists and what it said), so none touches another's. The one that was started first
# is looked at first; while -Jobs are running, no other is started. With -Jobs 1 this is one after the other, as it always was.
$running = [System.Collections.Generic.List[object]]::new()

foreach ($item in $prepared)
{
    while ($running.Count -ge $Jobs)
    {
        $oldest = $running[0]
        $running.RemoveAt(0)
        Complete-Build $oldest.Item $oldest.Process @($running | ForEach-Object { $_.Process })
    }

    $running.Add(@{ Item = $item; Process = (Start-Tool 'cl.exe' $item.Arguments $repository $item.SaysTo) })
}

while ($running.Count -gt 0)
{
    $oldest = $running[0]
    $running.RemoveAt(0)
    Complete-Build $oldest.Item $oldest.Process @($running | ForEach-Object { $_.Process })
}

# The names of the tests built, one to a line, for the step that runs them (it runs exactly these, and fails on one with no program)
[System.IO.File]::WriteAllLines((Join-Path $outputDir 'built.txt'), [string[]]@($tests | ForEach-Object { $_.BaseName }))

Write-Host "Built $($tests.Count) test(s) into $outputDir"
exit 0
