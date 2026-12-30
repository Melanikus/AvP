<#
Tries a finished package the way a tester's machine would use it, then shows that the checks would catch something going wrong. game-build.yml
runs this on every pull request. It goes online for nothing, and it never changes the package it's given: it works on copies.

A check that has only ever passed doesn't show much, and the file that matters most here is one nothing links to, so losing it gives no error
anywhere else. So each check runs on the whole package, and then on a copy with one thing wrong, where it has to refuse for the reason it's
meant to. A later check could otherwise hide a missing one.

Build the package and tests/package_test.cpp first, then:
    tests/try-package.ps1 -Package <folder> -TestProgram <folder>\package_test.exe
For the 64-bit game's package, built by tests/build.ps1 -Platform x64 and tools/build-and-package.ps1 -Platform x64, add -Platform x64. Without it this is the 32-bit game's
try, and every command it runs is what it has always been.

WHAT IT CAN'T SHOW: that the game itself starts on a clean Windows. It compiles one small shader, and needs no graphics card. RELEASE-BLOCKERS.md
keeps that as a job for a person.
#>
param(
    [Parameter(Mandatory = $true)][string]$Package,
    [Parameter(Mandatory = $true)][string]$TestProgram,
    # The Windows the package is for, as tools/build-and-package.ps1's -Platform: x86 (every release so far) or x64
    [ValidateSet('x86', 'x64', IgnoreCase = $false)][string]$Platform = 'x86'
)

$ErrorActionPreference = 'Stop'

$repository = Split-Path -Parent $PSScriptRoot
$checkImports = Join-Path $repository 'tools/check-package-imports.ps1'
$powershell = (Get-Process -Id $PID).Path

# What changes with the Windows the package is for: the words a 32-bit and a 64-bit package are tried with. For x86 every one is what it was.
# check-package-imports.ps1 is given -Platform only for x64 (its own default is x86), so a 32-bit try runs the very command line it always has.
$importsPlatform = if ($Platform -ceq 'x64') { @('-Platform', 'x64') } else { @() }
$windowsLibraries = if ($Platform -ceq 'x64') { Join-Path $env:windir 'System32' } else { Join-Path $env:windir 'SysWOW64' }    # where a program of this size finds Windows' own libraries
$vcpkgFolder = "$Platform-windows"                                                                                       # vcpkg's folder for the libraries of this package
$microsoftsMachine = if ($Platform -ceq 'x64') { 'amd64ret\bin\amd64\binkdec.amd64.pdb' } else { 'x86ret\bin\i386\binkdec.i386.pdb' }   # the kind of folder in a Microsoft symbol file's name

# Not the temp folder on a person's machine: antivirus programs distrust new programs that appear there.
$workParent = if ($env:RUNNER_TEMP) { $env:RUNNER_TEMP } else { Split-Path -Parent $repository }
$work = Join-Path $workParent 'AvP-package-try'

$script:failures = 0
$script:passes = 0

function Check([bool]$passed, [string]$what, [string]$said)
{
    if ($passed)
    {
        $script:passes++
        Write-Host "  ok  $what"
    }
    else
    {
        $script:failures++
        Write-Host "  FAILED  $what. It said: $said"
    }
}

# A new copy of the package with the test program beside it, with nothing else left from the last try
function New-Copy
{
    if (Test-Path -LiteralPath $work) { Remove-Item -Recurse -Force -LiteralPath $work }
    Copy-Item -Recurse -LiteralPath $Package $work
    Copy-Item -LiteralPath $TestProgram $work
}

# Older PowerShell turns anything a program writes to its error stream into a stopping error while this is set to Stop, and what's said is what's being tested.
function Run-Test([string]$word = '--here')
{
    $ErrorActionPreference = 'Continue'
    $output = & (Join-Path $work 'package_test.exe') $word 2>&1 | ForEach-Object { "$_" }
    $code = $LASTEXITCODE
    $ErrorActionPreference = 'Stop'
    return [pscustomobject]@{ Code = $code; Text = ($output -join "`n") }
}

# The test program is taken away first, because it's not part of a package and the check would ask where its libraries come from.
function Run-Imports
{
    Remove-Item -LiteralPath (Join-Path $work 'package_test.exe')
    $ErrorActionPreference = 'Continue'
    $output = & $powershell -NoProfile -ExecutionPolicy Bypass -File $checkImports -Package $work @importsPlatform 2>&1 | ForEach-Object { "$_" }
    $code = $LASTEXITCODE
    $ErrorActionPreference = 'Stop'
    return [pscustomobject]@{ Code = $code; Text = ($output -join "`n") }
}

function Expect-Passes($result, [string]$said, [string]$what)
{
    Check ($result.Code -eq 0 -and $result.Text.Contains($said)) $what $result.Text
}

function Expect-Refused($result, [string]$reason, [string]$what)
{
    Check ($result.Code -ne 0 -and $result.Text.Contains($reason)) $what $result.Text
}

Write-Host 'Which of these this machine has makes no difference to what follows, because the test tells Windows not to look there:'
foreach ($name in 'D3DCompiler_43.dll', 'd3dx9_43.dll')
{
    Write-Host ('  {0} in {1}: {2}' -f $name, [Environment]::SystemDirectory, (Test-Path (Join-Path ([Environment]::SystemDirectory) $name)))
    Write-Host ('  {0} in {1}: {2}' -f $name, "$env:windir\SysWOW64", (Test-Path (Join-Path "$env:windir\SysWOW64" $name)))
}

# --- The shader compiler, in the package and out of it
New-Copy
$result = Run-Test
Expect-Passes $result "The package's own compiler compiled a shader" 'the whole package compiles a shader with its own compiler'
Check ($result.Text.Contains("D3DCompiler_43.dll came from $((Resolve-Path -LiteralPath $work).Path)\")) 'and the compiler it used is the one in the package' $result.Text
Write-Host $result.Text

New-Copy
Remove-Item -LiteralPath (Join-Path $work 'D3DCompiler_43.dll')
$result = Run-Test
Expect-Refused $result "D3DX couldn't compile a small shader" 'with no compiler in the package, no shader compiles'
Write-Host $result.Text

New-Copy
Remove-Item -LiteralPath (Join-Path $work 'd3dx9_43.dll')
Expect-Refused (Run-Test) "d3dx9_43.dll isn't in the package" 'with no D3DX in the package, that is said by name'

# The word that asks for all this has to be the right one. A test that ran its easy part on a mistyped word would pass while checking nothing.
New-Copy
Expect-Refused (Run-Test '--her') 'the only thing this takes is --here' 'a word it does not know is refused'

# --- Every library the package links to
New-Copy
$whole = Run-Imports
Expect-Passes $whole 'Every library the package links to is accounted for' 'the whole package accounts for every library'

# The game reads the relay server's list over HTTPS with Windows' own WinHTTP (relay_list.cpp), so winhttp.dll has to be one of Windows'
# libraries it's taken from, not one the package carries or misses (added 2026-11-09)
Check ($whole.Code -eq 0 -and $whole.Text -match "Taken from Windows itself: [^\r\n]*\bwinhttp\.dll\b" -and -not (Test-Path -LiteralPath (Join-Path $work 'winhttp.dll'))) `
    "the game's HTTPS library, winhttp.dll, is taken from Windows itself, and the package carries no copy" $whole.Text

New-Copy
Remove-Item -LiteralPath (Join-Path $work 'libbinkdec.dll')
Expect-Refused (Run-Imports) 'needs libbinkdec.dll' 'with a library taken out, that library is named'

New-Copy
Remove-Item -LiteralPath (Join-Path $work 'd3dx9_43.dll')
Expect-Refused (Run-Imports) 'AvPx.exe needs d3dx9_43.dll' "with D3DX taken out, it's named, whatever this machine has"

# --- Microsoft's two files, which we can't build from source, so all we can check is Microsoft's signature on them
New-Copy
$file = Join-Path $work 'D3DCompiler_43.dll'
$bytes = [System.IO.File]::ReadAllBytes($file)
$bytes[$bytes.Length / 2] = $bytes[$bytes.Length / 2] -bxor 1
[System.IO.File]::WriteAllBytes($file, $bytes)
Expect-Refused (Run-Imports) "D3DCompiler_43.dll doesn't carry Microsoft's signature" 'one changed bit in the compiler is refused'

New-Copy
Copy-Item -Force -LiteralPath (Join-Path $work 'libbinkdec.dll') (Join-Path $work 'd3dx9_43.dll')
Expect-Refused (Run-Imports) "d3dx9_43.dll doesn't carry Microsoft's signature" "another library under D3DX's name is refused"

New-Copy
Remove-Item -LiteralPath (Join-Path $work 'D3DCompiler_43.dll')
Expect-Refused (Run-Imports) "D3DCompiler_43.dll isn't in the package" 'the check that reads what links to what notices the compiler too, though nothing links to it'

# --- Microsoft's Visual C++ runtime, which the package carries beside the game (card STATIC-UNDO-1, #125): only the DLLs it needs, each the very
# copy in Visual Studio's redistributable folder, signed by Microsoft. Each way of getting that wrong is tried by itself. The extra files tried
# here are Microsoft's own, from Visual Studio's copy of the runtime and from Windows, as a stray one would be.
New-Copy
Expect-Passes (Run-Imports) "Microsoft's runtime is only the" 'the whole package carries only the runtime it needs, each one checked'

New-Copy
Remove-Item -LiteralPath (Join-Path $work 'vcruntime140.dll')
Expect-Refused (Run-Imports) 'needs vcruntime140.dll' "with the runtime's vcruntime140.dll taken out, it's named, whatever this machine has"

New-Copy
$file = Join-Path $work 'vcruntime140.dll'
$bytes = [System.IO.File]::ReadAllBytes($file)
$bytes[$bytes.Length / 2] = $bytes[$bytes.Length / 2] -bxor 1
[System.IO.File]::WriteAllBytes($file, $bytes)
Expect-Refused (Run-Imports) "vcruntime140.dll doesn't carry Microsoft's signature" 'one changed bit in the runtime is refused'

New-Copy
Copy-Item -Force -LiteralPath (Join-Path $work 'libbinkdec.dll') (Join-Path $work 'vcruntime140.dll')
Expect-Refused (Run-Imports) "vcruntime140.dll doesn't carry Microsoft's signature" "another library under the runtime's name is refused"

# Signed by Microsoft, and not Visual Studio's copy: the check doesn't stop at the signature
New-Copy
Copy-Item -Force -LiteralPath (Join-Path $work 'D3DCompiler_43.dll') (Join-Path $work 'msvcp140.dll')
Expect-Refused (Run-Imports) "msvcp140.dll isn't the copy in Visual Studio's redistributable folder" "another file Microsoft signed, under the runtime's name, is refused"

$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$visualStudio = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
# THE ONE COMPILER's runtime (projects/windows/msvc-pin.props), the copy the package carries (tools/build-and-package.ps1), not the newest this machine has
. (Join-Path $repository 'tools/msvc-pin-version.ps1')
$msvcPin = Get-MsvcPinVersion $repository
$runtimeFolder = Get-ChildItem -Directory (Join-Path $visualStudio "VC\Redist\MSVC\$msvcPin\$Platform\Microsoft.VC*.CRT") | Select-Object -Last 1
if (-not $runtimeFolder) { throw "Visual Studio's copy of Microsoft's runtime for MSVC $msvcPin (VC\Redist\MSVC\$msvcPin\$Platform) wasn't found, so the runtime's rows can't be tried" }

# A piece the package may carry, but which nothing in it needs
$unneeded = @('msvcp140_codecvt_ids.dll', 'msvcp140_2.dll', 'msvcp140_1.dll' | Where-Object { -not (Test-Path -LiteralPath (Join-Path $Package $_)) }) | Select-Object -First 1
if (-not $unneeded) { throw "every piece of the runtime the package may carry is in it, so none is left to try as one nothing needs" }
New-Copy
Copy-Item -LiteralPath (Join-Path $runtimeFolder.FullName $unneeded) $work
Expect-Refused (Run-Imports) "the package carries $unneeded, and nothing in it needs it" 'a piece of the runtime that nothing needs is refused'

New-Copy
Copy-Item -LiteralPath (Join-Path $runtimeFolder.FullName 'concrt140.dll') $work
Expect-Refused (Run-Imports) "the package carries concrt140.dll, which isn't one of the runtime DLLs it may carry" "a piece of the runtime that isn't on the list is refused, though it's Microsoft's"

New-Copy
Copy-Item -LiteralPath (Join-Path $windowsLibraries 'ucrtbase.dll') $work
Expect-Refused (Run-Imports) "the package carries ucrtbase.dll, which isn't one of the runtime DLLs it may carry" "Windows' own C runtime in the package is refused: Windows 10 and 11 use theirs"

New-Copy
Copy-Item -LiteralPath (Join-Path $work 'vcruntime140.dll') (Join-Path $work 'vcruntime140d.dll')
Expect-Refused (Run-Imports) "the package carries vcruntime140d.dll, which isn't one of the runtime DLLs it may carry" 'a debug runtime, which no player has, is refused by its name'

# --- No folder of the machine that built it. A copy of a library with one put after its end, which nothing else here notices: the end of the file isn't
# part of what Windows loads, and this library isn't signed. First as plain text, then as UTF-16, the way a program keeps a wide string, then UTF-16 starting
# on an odd byte, and last a /home/ folder from another system, which doesn't count on its own, so it has to pass.
function Add-ToTheEnd([string]$name, [byte[]]$more)
{
    $file = Join-Path $work $name
    $bytes = [System.IO.File]::ReadAllBytes($file)
    [System.IO.File]::WriteAllBytes($file, [byte[]]($bytes + $more))
}

$folder = 'C:\Users\someone\source\AvP\3dc\utilities.cpp'

New-Copy
Add-ToTheEnd 'libsmackerdec.dll' ([System.Text.Encoding]::ASCII.GetBytes("$folder`0"))
Expect-Refused (Run-Imports) 'libsmackerdec.dll, as plain text, names a folder: C:\Users\someone' 'a library naming the folder it was built in, as plain text, is refused'

New-Copy
Add-ToTheEnd 'libsmackerdec.dll' ([System.Text.Encoding]::Unicode.GetBytes("$folder`0"))
Expect-Refused (Run-Imports) 'libsmackerdec.dll, as UTF-16' 'and as UTF-16'

New-Copy
Add-ToTheEnd 'libsmackerdec.dll' ([byte[]](@(0x41) + [System.Text.Encoding]::Unicode.GetBytes("$folder`0")))
Expect-Refused (Run-Imports) 'names a folder: C:\Users\someone' 'and as UTF-16 starting on an odd byte'

New-Copy
Add-ToTheEnd 'AvPx.exe' ([System.Text.Encoding]::ASCII.GetBytes("D:\a\AvP\AvP\vcpkg_installed\$vcpkgFolder\bin\ogg.pdb`0"))
Expect-Refused (Run-Imports) 'AvPx.exe, as plain text, names a folder: D:\a\AvP' "the game naming a .pdb in a build runner's folder is refused"

# Microsoft's runtime DLLs are left out of this, but only once proven Microsoft's own, byte for byte Visual Studio's copy (card STATIC-UNDO-1).
# So a library of ours naming a folder is still refused, Microsoft's build machine's kind of folder included, and a runtime DLL with one put on
# its end is refused by the proof before it's read at all.
New-Copy
Add-ToTheEnd 'libbinkdec.dll' ([System.Text.Encoding]::ASCII.GetBytes("D:\a\_work\1\s\binaries\$microsoftsMachine`0"))
Expect-Refused (Run-Imports) 'libbinkdec.dll, as plain text, names a folder: D:\a\_work' "a library of ours naming a folder is refused, even one like Microsoft's build machine's"

New-Copy
Add-ToTheEnd 'vcruntime140.dll' ([System.Text.Encoding]::ASCII.GetBytes("$folder`0"))
$result = Run-Imports
$caughtByTheProof = $result.Text.Contains("vcruntime140.dll doesn't carry Microsoft's signature") -or $result.Text.Contains("vcruntime140.dll isn't the copy in Visual Studio's redistributable folder")
Check ($result.Code -ne 0 -and $caughtByTheProof -and -not $result.Text.Contains('names a folder')) "a runtime DLL with a folder put on its end is refused as not Microsoft's own copy, before the folders are read" $result.Text

New-Copy
Add-ToTheEnd 'libsmackerdec.dll' ([System.Text.Encoding]::ASCII.GetBytes("see https://github.com/Melanikus/AvP and ogg.pdb`0"))
Expect-Passes (Run-Imports) 'none names a folder on the machine that built it' "a web address, and a .pdb's name with no folder, aren't refused"

# THE TWO ADDRESS TABLES ARE NOT READ, AND NOTHING ELSE IS LEFT OUT (check-package-imports.ps1, Clear-AddressTables; 2026-12-29). The bytes a 64-bit program's
# exception table once held that read as UTF-16 "j:\c\" (a function from 0x5C003A to 0x5C0063, its unwinding at 0x6A9270), with a space before them so
# they match on their own: written into the game's .rdata, a section that is read, they are refused; written into its exception table (the section .pdata,
# found here by its name, where the check finds it by the header's directory) they are not. A 32-bit program has no exception table, so that row is the
# 64-bit try's alone. Each row writes over the copy's bytes, never adds to them
function Get-Section([string]$name, [string]$section)
{
    $bytes = [System.IO.File]::ReadAllBytes((Join-Path $work $name))
    $pe = [BitConverter]::ToInt32($bytes, 0x3C)
    $count = [BitConverter]::ToUInt16($bytes, $pe + 6)
    $table = $pe + 24 + [BitConverter]::ToUInt16($bytes, $pe + 20)

    for ($i = 0; $i -lt $count; $i++) {
        $at = $table + 40 * $i
        if ([System.Text.Encoding]::ASCII.GetString($bytes, $at, 8).TrimEnd([char]0) -eq $section) {
            return @{ At = [long][BitConverter]::ToUInt32($bytes, $at + 20); Size = [long][BitConverter]::ToUInt32($bytes, $at + 16) }
        }
    }

    throw "$name has no section $section"
}

function Write-Over([string]$name, [long]$at, [byte[]]$more)
{
    $file = Join-Path $work $name
    $bytes = [System.IO.File]::ReadAllBytes($file)
    [Array]::Copy($more, 0, $bytes, $at, $more.Length)
    [System.IO.File]::WriteAllBytes($file, $bytes)
}

$addressesThatRead = [byte[]](0x20, 0, 0x6A, 0, 0x3A, 0, 0x5C, 0, 0x63, 0, 0x5C, 0)

New-Copy
Write-Over 'AvPx.exe' ((Get-Section 'AvPx.exe' '.rdata').At + 64) $addressesThatRead
Expect-Refused (Run-Imports) 'AvPx.exe, as UTF-16, names a folder: j:\c\' 'the bytes that read as "j:\c\", written into a section that is read (.rdata), are refused'

if ($Platform -eq 'x64') {
    New-Copy
    Write-Over 'AvPx.exe' ((Get-Section 'AvPx.exe' '.pdata').At + 64) $addressesThatRead
    Expect-Passes (Run-Imports) 'none names a folder on the machine that built it' 'and the same bytes in the exception table, which holds only addresses, are not'
}

if (Test-Path -LiteralPath $work) { Remove-Item -Recurse -Force -LiteralPath $work }

Write-Host "$($script:passes) passed, $($script:failures) failed"

# Said outright, because GitHub ends a step by exiting with whatever the last program to run left behind, and the last one here was meant to refuse.
if ($script:failures -gt 0) { exit 1 }
exit 0
