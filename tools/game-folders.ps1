<#
Reads tools/game-folders.txt, the one file that says where the game's own code is, for the three checks that read that code as text:
check-hudson-asleep.ps1, check-online-play.ps1 and check-new-functions.ps1. They run this with a dot, ". ./game-folders.ps1", before they read a
single file, and each asks for its own entries (the names of the checks, as the file spells them: hudson-asleep, online-play, new-functions; a test that uses the same folders, input-file-size, has its name here too).

The file has one line for each folder (or single file) of the game's code: its path, a tab, and the names of the checks that read it, with one space between
the names. A check reads a folder with everything under it. Lines that start with # are notes. The folder move writes the file from the move table, as the
smallest list of new folders and files that holds exactly the code each check read before the move.

Why it's a file and not a list written into each check: the folder move changes where the code is, and a check whose list still names the old folders reads
NOTHING and, with nothing to refuse, passes. That was found on 2026-12-18 on a trial of the move: check-hudson-asleep.ps1 printed "None of Hudson is in this
commit" and went green. So a list that can't be believed REFUSES the check, never reads nothing in silence:
- the file isn't there, or holds anything but plain ASCII, or ends without a line feed;
- a line isn't "a path, a tab, the names", or names a check there isn't, or a path that isn't plain (letters, digits, _ . - between /), or names a path twice;
- a check has no entry, or an entry inside another entry of its own (the code would be read twice);
- (Test-GameFoldersOnDisk, and the same in check-new-functions.ps1 through git) an entry isn't there, a folder holds no code file, or a single file isn't code.

It needs the check's own Stop-Check, which prints "REFUSED: <why>" and ends the check with 1. This file defines no way to stop of its own.
#>

$gameFoldersFile = 'tools/game-folders.txt'
# input-file-size is the name the test of the limits on the size of a file the game reads (tests/input_file_size_test.cpp) puts on the lines of the folders it uses; the three checks above do nothing with that name
$gameFoldersChecks = @('hudson-asleep', 'online-play', 'new-functions', 'input-file-size')
$gameFoldersPlainPath = [regex]'\A[A-Za-z0-9_][A-Za-z0-9_.-]*(/[A-Za-z0-9_][A-Za-z0-9_.-]*)*\z'

# The entries (folders and single files) of one check, from the bytes of the file. $check is hudson-asleep, online-play or new-functions.
function Get-GameFoldersOf([byte[]]$bytes, [string]$check)
{
    if ($null -eq $bytes -or $bytes.Length -eq 0)
    {
        Stop-Check "$gameFoldersFile is empty: nothing says where the game's code is, so $check would read none of it"
    }

    # Only plain ASCII: what this check obeys has to be what a person reading the pull request sees (no byte-order mark, no UTF-16, no hidden letter, no carriage return)
    for ($i = 0; $i -lt $bytes.Length; $i++)
    {
        $b = $bytes[$i]

        if ($b -ne 9 -and $b -ne 10 -and ($b -lt 32 -or $b -gt 126))
        {
            Stop-Check ("$gameFoldersFile byte {0} is 0x{1:X2}, not plain ASCII (a letter, a digit, a mark, a space, a tab or a line feed): the file is plain text with line feeds for line ends" -f ($i + 1), $b)
        }
    }

    if ($bytes[$bytes.Length - 1] -ne 10)
    {
        Stop-Check "$gameFoldersFile does not end with a line feed"
    }

    $text = [System.Text.Encoding]::ASCII.GetString($bytes)
    $lines = $text.Substring(0, $text.Length - 1).Split("`n")
    $seen = New-Object 'System.Collections.Generic.HashSet[string]' ([System.StringComparer]::OrdinalIgnoreCase)     # the entries, capitals not counting
    $entries = New-Object 'System.Collections.Generic.List[string]'

    for ($n = 0; $n -lt $lines.Length; $n++)
    {
        $line = $lines[$n]
        $number = $n + 1

        if ($line -eq '' -or $line.StartsWith('#'))
        {
            continue
        }

        $columns = $line.Split("`t")

        if ($columns.Length -ne 2)
        {
            Stop-Check "$gameFoldersFile line $number isn't 'a folder or a file, a tab, the names of the checks that read it'"
        }

        $entry = $columns[0]
        $names = $columns[1].Split(' ')

        if (-not $gameFoldersPlainPath.IsMatch($entry))
        {
            Stop-Check "$gameFoldersFile line $number names '$entry', which isn't a plain path (parts of letters, digits, _ . - between /, none starting with a dot)"
        }

        $named = New-Object 'System.Collections.Generic.HashSet[string]'

        foreach ($name in $names)
        {
            if ($gameFoldersChecks -cnotcontains $name)
            {
                Stop-Check "$gameFoldersFile line $number names the check '$name' (one space between the names), and there are only $($gameFoldersChecks -join ', ')"
            }

            if (-not $named.Add($name))
            {
                Stop-Check "$gameFoldersFile line $number names the check '$name' twice"
            }
        }

        if (-not $seen.Add($entry))
        {
            Stop-Check "$gameFoldersFile line $number names '$entry' a second time (or a path that differs from one above only in capitals)"
        }

        if ($named.Contains($check))
        {
            $entries.Add($entry)
        }
    }

    if ($entries.Count -eq 0)
    {
        Stop-Check "$gameFoldersFile names nothing for $check, so it would read none of the game's code"
    }

    # An entry inside another of the same check would be read twice
    foreach ($outer in $entries)
    {
        foreach ($inner in $entries)
        {
            if ($inner.StartsWith($outer + '/', [System.StringComparison]::Ordinal))
            {
                Stop-Check "$gameFoldersFile names '$inner' for $check, which is inside '$outer', also named: its code would be read twice"
            }
        }
    }

    return ,$entries.ToArray()
}

# For the checks that read the working tree (hudson-asleep, online-play): each entry is there, a folder holds a code file, a single file is one.
# Every walk of a folder here has -Force: without it Get-ChildItem leaves out the hidden files (the Hidden mark on Windows, a name that starts with a dot on Linux), and a check that
# skipped a code file in silence would be a blind spot.
function Test-GameFoldersOnDisk([string]$repository, [string[]]$entries, [string]$check)
{
    foreach ($entry in $entries)
    {
        $path = Join-Path $repository $entry

        if (Test-Path -LiteralPath $path -PathType Container)
        {
            $codeFiles = @(Get-ChildItem -LiteralPath $path -Recurse -File -Force | Where-Object { $_.Extension -match '^\.(c|cc|cpp|cxx|h|hpp|inl)$' })

            if ($codeFiles.Count -eq 0)
            {
                Stop-Check "$gameFoldersFile names the folder '$entry' for $check, and it holds no code file: a list that no longer matches the code would read none of it"
            }
        }
        elseif (Test-Path -LiteralPath $path -PathType Leaf)
        {
            if ((Get-Item -LiteralPath $path -Force).Extension -notmatch '^\.(c|cc|cpp|cxx|h|hpp|inl)$')
            {
                Stop-Check "$gameFoldersFile names the single file '$entry' for $check, and it isn't a code file"
            }
        }
        else
        {
            Stop-Check "$gameFoldersFile names '$entry' for $check, and it isn't there: a list that no longer matches the code would read none of it"
        }
    }
}

# Whether a path is one of the entries, or is inside one of them (an entry's name and a slash, so that 'avpx/game' is not 'avpx/game2')
function Test-InGameEntries([string]$path, [string[]]$entries)
{
    foreach ($entry in $entries)
    {
        if ($path -ceq $entry -or $path.StartsWith($entry + '/', [System.StringComparison]::Ordinal)) { return $true }
    }

    return $false
}

# The code files of the entries, for the checks that read the working tree: a folder with everything under it, or the single file
function Get-GameCodeFiles([string]$repository, [string[]]$entries)
{
    $found = New-Object 'System.Collections.Generic.List[object]'

    foreach ($entry in $entries)
    {
        $path = Join-Path $repository $entry

        if (Test-Path -LiteralPath $path -PathType Container)
        {
            foreach ($file in @(Get-ChildItem -LiteralPath $path -Recurse -File -Force | Where-Object { $_.Extension -match '^\.(c|cc|cpp|cxx|h|hpp|inl)$' })) { $found.Add($file) }
        }
        else
        {
            $found.Add((Get-Item -LiteralPath $path -Force))
        }
    }

    return ,$found.ToArray()
}

# For a check that finds nothing to read and would say so and pass: the code files ANYWHERE in the repository whose path matches $pattern (a regular expression
# on the path, with / for folders), leaving out the places that are not the game's own code (.git, tests, tools, dependencies, the library overlays, the
# documents). If there are any, the check has been reading the wrong folders, and "there is none of it here" is not true.
function Find-CodeFilesAnywhere([string]$repository, [string]$pattern)
{
    $notTheGame = @('.git', 'tests', 'tools', 'dependencies', 'vcpkg-overlay-ports', 'vcpkg-overlay-triplets', 'docs', 'images', 'notices')
    $found = New-Object 'System.Collections.Generic.List[string]'

    foreach ($top in @(Get-ChildItem -LiteralPath $repository -Force))
    {
        if ($notTheGame -contains $top.Name) { continue }

        $files = if ($top.PSIsContainer) { @(Get-ChildItem -LiteralPath $top.FullName -Recurse -File -Force) } else { @($top) }

        foreach ($file in $files)
        {
            if ($file.Extension -notmatch '^\.(c|cc|cpp|cxx|h|hpp|inl)$') { continue }

            $relative = $file.FullName.Substring($repository.Length).TrimStart('\', '/') -replace '\\', '/'

            if ($relative -match $pattern) { $found.Add($relative) }
        }
    }

    return ,$found.ToArray()
}
