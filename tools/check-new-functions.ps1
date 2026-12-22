<#
Says whether every function added to the game since a fixed commit is used by the game. release.yml runs this before it builds anything,
and a refusal stops the whole release.

Why: dead code goes (AvP Tao #2). A function nothing calls has never really been tried, and nobody reading it can tell what it's for. It's
easy to leave one behind, when its caller is taken out, or when it was only written for a tool that doesn't ship.

What counts as used: its name as a whole word on any other line of the game's own code (the folders that tools/game-folders.txt names on the lines that say new-functions), unless that line only declares
it or only mentions it in a comment or a string. Only code files (.c .cc .cpp .h .hpp .inl) count: a README.md or any other document in those
folders is no user, however much one of its lines looks like a call. Tests don't count, because a test of something the game never does proves nothing.

CHANGED 2026-12-18: posix (avpx/platform/linux since the folders were moved) is the game's own code now. It is the Linux game's folder (the operating-system layer, the X11 window and the Linux
sound and film code), and the Linux game ships. Until then only 3dc and win32 were read, so a function that only the Linux game calls was
called unused (found by running this on the tree before the first release that carries the Linux work: four HudsonFilmRaw functions, used by
avpx/platform/linux/hudson_film_raw_posix.cpp, were refused). It works both ways: a function added in posix is now judged like any other, and needs a user
in the game's own code or in the editor's. The folder's tests are in tests, which still doesn't count.

The editor counts too (the owner's ruling, 2026-12-01: "Editor counts"). Open Inteng builds the game's code into itself and calls it, so a
function only the editor calls is used. Given -Editor, a git checkout of the editor's code, the same rules are applied to the editor's own
code, its openinteng folder (src before the editor's code moved there in 2026-12), at that checkout's newest commit. The editor's tests don't count, the same as the game's, and nor does its avpx
folder, which is this game again. release.yml checks the editor's public code out for this, read only.

Why from a fixed commit: the 1999 code has plenty of unused functions of its own, and those are a job of their own. This stops any more
joining them. It runs at a release and not on each pull request, because a function can land in one pull request and its caller in the next.

What it sees: a function written at the top level of a file, or inside a namespace or an extern "C" block, whether its first line starts
at the very start of the line or after spaces or tabs (a function inside a namespace is usually written indented: until 2026-12-06 those
were never looked at, so every function in a namespace such as sun_light.h's SunSums passed unseen).

What it can't see, because it reads the text and compiles nothing:
- functions made by macros, and functions written inside a class or a struct (their braces put them inside something, as a function's
  own body is);
- a function with the same name as something else that's in use, which looks used;
- a function only it calls, or only another unused function calls. That second one shows up once the first has gone.
#>
param(
    [string]$Repository = '',
    [string]$Since = '38d2c5a8a0dfd8a61221bb5a518f29f47c63ae15',   # the commit from before the folder move: tools/moved-files.tsv names the files by their paths at it, so when this moves to a commit after the move the list goes
    [string]$Editor = ''
)

$ErrorActionPreference = 'Stop'

# Worked out here and not in param(), because older PowerShell doesn't know where the script is until it's finished reading that.
if (-not $Repository)
{
    $Repository = Split-Path -Parent $PSScriptRoot
}

# The game's own code is $GameFolders, the folders tools/game-folders.txt names for this check in this commit (read below; posix, the Linux game's folder, added
# 2026-12-18: see the top). dependencies isn't here: those are other people's libraries, and they keep functions we don't happen to call.

# The editor's own code: openinteng, where it has lived since 2026-12, and src, where it lived before (an older checkout still counts; a folder a
# checkout doesn't have is simply found empty). Its tests don't count, and its avpx folder is this game again. Kept as a list: @ on a single word
# would hand git its letters, each as a folder of its own, and the search would find nothing.
$editorFolders = @('openinteng', 'src')

function Stop-Check([string]$why)
{
    Write-Host "REFUSED: $why"
    exit 1
}

# \z and not $, because $ would let a line break through at the end. Only a whole commit number, because this goes to git, which would
# take anything starting with a dash for an option.
if ($Since -cnotmatch '^[0-9a-f]{40}\z')
{
    Stop-Check 'the commit to compare with has to be a whole commit number'
}

function Ask-Git([string[]]$words)
{
    $answer = @(& git -C $Repository @words)

    if ($LASTEXITCODE -ne 0)
    {
        Stop-Check "git gave no answer to: git $($words -join ' ')"
    }

    return ,$answer
}

# How a function starts, in the way this code writes one: at the start of a line, after any spaces or tabs (one inside a namespace is
# written indented), outside any braces but a namespace's or an extern "C" block's, a type, a name and an opening bracket. The type is
# optional because a constructor has none.
$typeAndName = '^\s*(?:[\w:<>,\*&\s]+?[\s\*&])?((?:\w+::)?~?\w+)\s*\('
$startOfAFunction = [regex]($typeAndName + '[^;]*$')
$functionOnOneLine = [regex]($typeAndName + '[^;{]*\)\s*(?:const)?\s*\{.*\}\s*;?\s*(?://.*)?$')

# The end of the part before the body, which may have a comment after it. The group is the brace, if the body opens on this line.
$endOfTheStart = [regex]'\)\s*(?:const)?\s*(\{)?\s*(?://.*|/\*.*\*/\s*)?$'

# A line starting with one of these, after any spaces or tabs, isn't a function, though it can look like one
$startsWithAWord = [regex]'^\s*[A-Za-z_]'
$neverAFunction = [regex]'^\s*(#|typedef|struct\s+\w+\s*;|class\s+\w+\s*;)'
$notNames = 'if', 'for', 'while', 'switch', 'return', 'else', 'do', 'sizeof', 'case', 'catch', 'defined'

# Braces that wrap whole functions, and so don't put what's inside them "inside a function"
$wrapper = [regex]'^\s*(namespace(\s+\w+)?|extern\s+"C")\s*\{?\s*$'
$braces = [char[]]'{}'

function Get-NameOfFunctionAt([string[]]$lines, [int]$n)
{
    $line = $lines[$n]
    $oneLine = $functionOnOneLine.Match($line)
    $start = if ($oneLine.Success) { $oneLine } else { $startOfAFunction.Match($line) }

    if (-not $start.Success -or $notNames -ccontains $start.Groups[1].Value)
    {
        return ''
    }

    if (-not $oneLine.Success)
    {
        # Its brackets may close on a later line, when the arguments are written one to a line. Eight lines is more than this code uses.
        $end = $n

        while ($end -lt $n + 8 -and $end + 1 -lt $lines.Count -and -not $endOfTheStart.IsMatch($lines[$end]) -and -not $lines[$end].TrimEnd().EndsWith(';'))
        {
            $end++
        }

        $close = $endOfTheStart.Match($lines[$end])
        $next = if ($end + 1 -lt $lines.Count) { $lines[$end + 1].Trim() } else { '' }

        # With no body after it, it's only a declaration
        if (-not $close.Success -or -not ($close.Groups[1].Success -or $next.StartsWith('{')))
        {
            return ''
        }
    }

    # What's left is the name people call it by. A destructor isn't called by name, so it isn't judged.
    $name = $start.Groups[1].Value -replace '^\w+::', ''
    return $(if ($name.StartsWith('~')) { '' } else { $name })
}

# The functions some text defines, each with the line it starts on
function Get-Functions([string[]]$lines)
{
    $found = New-Object 'System.Collections.Generic.Dictionary[string,int]'
    $depth = 0
    $inComment = $false

    for ($n = 0; $n -lt $lines.Count; $n++)
    {
        $line = $lines[$n]

        # The lines of a /* */ comment are not code (prose such as "passes all five (" in huffman.cpp was read as a function named five, and a line of a markdown file
        # in the game's folders counted as its user). A comment that opens and closes on one line is no problem: the line's own words are looked at as always.
        if ($inComment)
        {
            if ($line.Contains('*/')) { $inComment = $false }
            continue
        }

        if ($line.TrimStart().StartsWith('/*') -and -not $line.Contains('*/'))
        {
            $inComment = $true
            continue
        }

        if ($depth -eq 0 -and $line.Contains('(') -and $startsWithAWord.IsMatch($line) -and -not $neverAFunction.IsMatch($line) -and -not $line.Split('(')[0].Contains('='))
        {
            $name = Get-NameOfFunctionAt $lines $n

            if ($name)
            {
                $found[$name] = $n + 1
            }
        }

        if ($line.IndexOfAny($braces) -lt 0)
        {
            continue
        }

        $opensAWrapper = $wrapper.IsMatch($line) -or ($n -gt 0 -and $line.Trim() -ceq '{' -and $wrapper.IsMatch($lines[$n - 1]))

        if (-not $opensAWrapper)
        {
            # Braces in strings and comments don't count
            $plain = ($line -replace '"(\\.|[^"\\])*"', '""') -replace "'(\\.|[^'\\])*'", "''" -replace '//.*$', ''
            $depth += [regex]::Matches($plain, '\{').Count - [regex]::Matches($plain, '\}').Count
        }

        # A brace at the very start of a line ends something at the top level. Saying so means an #if with a brace on each side of it can't
        # leave the count wrong for the rest of the file, which would hide every function below it.
        if ($depth -lt 0 -or $line.StartsWith('}'))
        {
            $depth = 0
        }
    }

    return ,$found
}

$commentLine = [regex]'^(//|/\*|\*(\s|/|$))'

# The files the check judges, and the only files that can USE a function: a README.md or any other document in the game's folders is not a user, however much one of
# its lines looks like a call. (git grep gives every text file there.)
$codeFileEnding = [regex]'(?i)\.(c|cc|cpp|h|hpp|inl)\z'

# Whether one of git grep's lines ("HEAD:path:line:text") uses the function, by the rules at the top. The line the function starts on
# ($path, $lineNumber) is skipped; for the editor's code there's none to skip, so $path is ''.
function Test-AnyLineUses([string[]]$hits, [string]$name, [string]$path, [int]$lineNumber)
{
    $word = [regex]('\b' + $name + '\b')
    $declaration = [regex]('^(extern\s+|static\s+|inline\s+)*[\w:<>,\*&\s]+[\s\*&]' + $name + '\s*\([^)]*\)\s*;')

    foreach ($hit in $hits)
    {
        $parts = [regex]::Match($hit, '^[^:]+:([^:]+):(\d+):(.*)$')
        $text = $parts.Groups[3].Value.Trim()

        if (-not $codeFileEnding.IsMatch($parts.Groups[1].Value))
        {
            continue
        }

        if (($parts.Groups[1].Value -ceq $path -and [int]$parts.Groups[2].Value -eq $lineNumber) -or $commentLine.IsMatch($text))
        {
            continue
        }

        # The same line with its strings and comments gone. The name has to be in what's left.
        $code = (($text -replace '"(\\.|[^"\\])*"', '""') -replace '/\*.*?\*/', '') -replace '//.*$', ''

        if (-not $word.IsMatch($code))
        {
            continue
        }

        # "return Fire(x);" has the shape of a declaration, with "return" for its type, but it's a call
        $beforeTheName = $code.Substring(0, $word.Match($code).Index)

        if ($declaration.IsMatch($code) -and $beforeTheName -cnotmatch '\b(return|else|case)\b')
        {
            continue
        }

        return $true
    }

    return $false
}

function Test-GameUses([string]$name, [string]$path, [int]$lineNumber)
{
    # git says 1 when nothing was found, which is an answer. Anything higher isn't.
    $hits = @(& git -C $Repository grep -n -w -I -e $name HEAD '--' @GameFolders)

    if ($LASTEXITCODE -gt 1)
    {
        Stop-Check "git could not search for $name"
    }

    return (Test-AnyLineUses $hits $name $path $lineNumber)
}

function Test-EditorUses([string]$name)
{
    $hits = @(& git -C $Editor grep -n -w -I -e $name HEAD '--' @editorFolders)

    if ($LASTEXITCODE -gt 1)
    {
        Stop-Check "git could not search the editor's code for $name"
    }

    return (Test-AnyLineUses $hits $name '' 0)
}

# Given an editor, it has to be a git checkout of its own with a commit in it. A plain folder inside another checkout would have git
# answer for that other one, and every search of the editor would find nothing there, so a function the editor really calls would be
# called unused, with no word on why. Its newest commit is said, so the log shows which editor code was read.
$editorCommit = ''

if ($Editor)
{
    if (-not (Test-Path -LiteralPath $Editor -PathType Container))
    {
        Stop-Check "the editor's code isn't at $Editor"
    }

    $editorCommit = @(& git -C $Editor rev-parse --verify 'HEAD^{commit}')

    if ($LASTEXITCODE -ne 0 -or -not (Test-Path -LiteralPath (Join-Path $Editor '.git')) -or $editorCommit.Count -ne 1 -or $editorCommit[0] -cnotmatch '^[0-9a-f]{40}\z')
    {
        Stop-Check "the editor's code at $Editor isn't a git checkout with a commit in it"
    }

    $editorCommit = $editorCommit[0]
}

# Without this, a checkout with no history would look like one with nothing new in it
& git -C $Repository cat-file -e "$Since^{commit}"

if ($LASTEXITCODE -ne 0)
{
    Stop-Check "commit $Since isn't here, so nothing can be compared with it"
}

# FILES THAT MOVED (the folder move of 2026-12): tools/moved-files.tsv, one line "old path, a tab, new path" for each CODE file the move renamed, is read from
# this commit when it is there. The tree at $Since has each such file under its OLD path, so a function that only moved with its file is not a new function:
# without the list every function of every moved file would be new, and the release's first job would refuse the whole game.
#
# THE LIST IS INPUT, and it can only make this check more lenient, so each line has to PROVE it is a move, or the check REFUSES (no line is ever passed
# over: a line that did nothing would be a line nobody can read the meaning of, and one that reaches the wrong file hides a new function):
#   1. its old path is no longer in this commit, unless another line names it as its new path (a chain or a swap);
#   2. its new path was not in the old commit, unless another line names it as its old path;
#   3. its old path is in a folder that was the game's at $Since: the fixed list just below, never a folder the list itself names;
#   4. its new path is in one of today's game folders ($GameFolders);
#   5. both paths are code files (the endings the check judges);
#   and both paths are plain (parts of letters, digits, _ . - between /, none starting with a dot) and differ from each other.
# The paths are compared as git compares them: capital letters count (Dictionary and HashSet below, never @{}), and a list in which two paths differ only
# in capitals is refused outright, because a Windows folder can't hold both and Linux, where the release runs, can. The list is read as BYTES, so that
# what is obeyed is what a reader of the pull request sees: only letters, digits, _ . - / a tab and a line feed are allowed, and the last byte is a line feed.
$oldGameFolders = @('3dc', 'win32', 'posix')   # the game's folders at $Since, fixed in this script

# Whether a path is one of the entries or inside one of them (the folder's name and a slash, so that 'game' is not 'game2')
function Test-InFolders([string]$path, [string[]]$folders)
{
    foreach ($folder in $folders)
    {
        if ($path -ceq $folder -or $path.StartsWith($folder + '/', [System.StringComparison]::Ordinal)) { return $true }
    }
    return $false
}
$movedFrom = New-Object 'System.Collections.Generic.Dictionary[string,string]'   # new path -> old path
$movedAt = New-Object 'System.Collections.Generic.Dictionary[string,int]'        # old path -> its line
$moveNumber = New-Object 'System.Collections.Generic.Dictionary[string,int]'     # new path -> its line

# A blob of this commit as the bytes it is. (git's own output through PowerShell's text reading would drop a byte-order mark, read UTF-16 and end a line at a
# lone carriage return.)
function Get-BlobBytes([string]$name)
{
    $info = New-Object System.Diagnostics.ProcessStartInfo
    $info.FileName = 'git'
    $info.Arguments = '-C "' + $Repository + '" cat-file blob "HEAD:' + $name + '"'
    $info.UseShellExecute = $false
    $info.RedirectStandardOutput = $true
    $process = [System.Diagnostics.Process]::Start($info)
    $memory = New-Object System.IO.MemoryStream
    $process.StandardOutput.BaseStream.CopyTo($memory)
    $process.WaitForExit()

    if ($process.ExitCode -ne 0)
    {
        Stop-Check "git could not read $name of this commit as it is"
    }

    return ,$memory.ToArray()
}

# The game's folders for this check, from tools/game-folders.txt of this commit (it is also a git pathspec, so tools/game-folders.ps1 lets nothing but a plain path
# of folders through: no wildcard, no ':(...)', no '..'). A list that is missing, or names a folder that is not there or holds no code file, REFUSES the check:
# reading no code at all would pass it. (ls-tree, not cat-file -e: git's message about a missing file is an error to Windows PowerShell 5.1 under -ErrorAction Stop
# when the call is hidden, and an empty list is an answer)
. (Join-Path $PSScriptRoot 'game-folders.ps1')

if ((Ask-Git @('ls-tree', '--name-only', 'HEAD', '--', $gameFoldersFile)).Count -eq 0)
{
    Stop-Check "$gameFoldersFile isn't in this commit: nothing says where the game's code is, so this check would read none of it"
}

$GameFolders = Get-GameFoldersOf (Get-BlobBytes $gameFoldersFile) 'new-functions'

foreach ($folder in $GameFolders)
{
    # a folder gives every file under it, a single file gives itself
    $thereNow = Ask-Git @('ls-tree', '-r', '--name-only', 'HEAD', '--', $folder)

    if ($thereNow.Count -eq 0)
    {
        Stop-Check "$gameFoldersFile names '$folder' for new-functions, and it isn't in this commit: a list that no longer matches the code would read none of it"
    }

    if (@($thereNow | Where-Object { $codeFileEnding.IsMatch($_) }).Count -eq 0)
    {
        Stop-Check "$gameFoldersFile names '$folder' for new-functions, and it holds no code file: a list that no longer matches the code would read none of it"
    }
}

if ((Ask-Git @('ls-tree', '--name-only', 'HEAD', '--', 'tools/moved-files.tsv')).Count -gt 0)
{
    $bytes = Get-BlobBytes 'tools/moved-files.tsv'

    for ($at = 0; $at -lt $bytes.Length; $at++)
    {
        $b = [int]$bytes[$at]
        $plainByte = ($b -ge 0x30 -and $b -le 0x39) -or ($b -ge 0x41 -and $b -le 0x5A) -or ($b -ge 0x61 -and $b -le 0x7A) -or $b -eq 0x5F -or $b -eq 0x2E -or $b -eq 0x2D -or $b -eq 0x2F -or $b -eq 0x09 -or $b -eq 0x0A

        if (-not $plainByte)
        {
            Stop-Check "tools/moved-files.tsv byte $($at + 1) is 0x$($b.ToString('X2')), not a letter, a digit, _ . - / a tab or a line feed: the list is plain text with plain line ends, so that what this check obeys is what a reader of the pull request sees"
        }
    }

    if ($bytes.Length -gt 0 -and $bytes[$bytes.Length - 1] -ne 0x0A)
    {
        Stop-Check 'tools/moved-files.tsv does not end with a line feed'
    }

    $listText = [System.Text.Encoding]::ASCII.GetString($bytes)
    $listLines = if ($listText.Length -eq 0) { @() } else { $listText.Substring(0, $listText.Length - 1).Split("`n") }
    $plainPart = [regex]'\A[A-Za-z0-9_][A-Za-z0-9_.-]*\z'
    $namedInTheList = New-Object 'System.Collections.Generic.Dictionary[string,string]' ([System.StringComparer]::OrdinalIgnoreCase)   # lower-cased path -> the path as written
    $number = 0

    foreach ($line in $listLines)
    {
        $number++

        if ($number -eq 1 -and $line -ceq "old`tnew")
        {
            continue
        }

        $columns = $line -split "`t"

        if ($columns.Count -ne 2)
        {
            Stop-Check "tools/moved-files.tsv line $number isn't 'the old path, a tab, the new path': $line"
        }

        $old = $columns[0]
        $new = $columns[1]

        foreach ($name in $columns)
        {
            foreach ($part in ($name -split '/'))
            {
                if ($part -cnotmatch $plainPart)
                {
                    Stop-Check "tools/moved-files.tsv line $number names '$name', which isn't a plain path inside the repository (parts of letters, digits, _ . - between /, none starting with a dot)"
                }
            }

            if ($namedInTheList.ContainsKey($name) -and $namedInTheList[$name] -cne $name)
            {
                Stop-Check "tools/moved-files.tsv line $number names '$name', and another line names '$($namedInTheList[$name])': two paths that differ only in capitals"
            }

            $namedInTheList[$name] = $name

            if (-not $codeFileEnding.IsMatch($name))
            {
                Stop-Check "tools/moved-files.tsv line $number names '$name', which isn't a code file (.c .cc .cpp .h .hpp .inl): the list holds the code files that moved, and a line about another file does nothing here"
            }
        }

        if ($old -ceq $new)
        {
            Stop-Check "tools/moved-files.tsv line $number names '$old' as both the old and the new path: that file didn't move"
        }

        if (-not (Test-InFolders $old $oldGameFolders))
        {
            Stop-Check "tools/moved-files.tsv line $number names the old path '$old', which was not in the game's folders ($($oldGameFolders -join ', ')) at $Since"
        }

        if (-not (Test-InFolders $new $GameFolders))
        {
            Stop-Check "tools/moved-files.tsv line $number names the new path '$new', which is not in the game's folders ($($GameFolders -join ', ')): a moved file there would be read by nobody"
        }

        if ($movedFrom.ContainsKey($new) -or $movedAt.ContainsKey($old))
        {
            Stop-Check "tools/moved-files.tsv line $number names '$old' or '$new' a second time: a file moved from one place to one place"
        }

        $movedFrom[$new] = $old
        $movedAt[$old] = $number
        $moveNumber[$new] = $number
    }
}

# A name git had to put in quotes (a letter outside plain ASCII, a quote, a tab) would not match the endings below and would drop out of this check without a word
function Test-PlainNames([string[]]$names, [string]$what)
{
    foreach ($name in $names)
    {
        if ($name.StartsWith('"'))
        {
            Stop-Check "git writes $what $name in quotes, which means the name holds more than plain ASCII letters: a game file's name is plain, so this check cannot read it"
        }
    }
}

# The folders the files were in at $Since, and are in now: the game's old folders, today's, and nothing the list says
$folderSet = New-Object 'System.Collections.Generic.HashSet[string]'
foreach ($folder in (@($oldGameFolders) + @($GameFolders))) { [void]$folderSet.Add($folder) }
$oldFolders = @($folderSet)

$wasThere = New-Object 'System.Collections.Generic.HashSet[string]'
$wasList = Ask-Git (@('ls-tree', '-r', '--name-only', $Since, '--') + $oldFolders)
Test-PlainNames $wasList 'a file of the old commit,'

foreach ($path in $wasList)
{
    [void]$wasThere.Add($path)
}

# Every line has to be true of the two commits, as a MOVE is: the old path was in the old commit and is gone from this one (unless another line moved a file onto
# it), and the new path is in this commit and was not in the old one (unless another line moved the file that was there away)
if ($movedFrom.Count -gt 0)
{
    $isThere = New-Object 'System.Collections.Generic.HashSet[string]'
    $nowList = Ask-Git (@('ls-tree', '-r', '--name-only', 'HEAD', '--') + $oldFolders)
    Test-PlainNames $nowList 'a file of this commit,'

    foreach ($path in $nowList)
    {
        [void]$isThere.Add($path)
    }

    foreach ($new in (@($movedFrom.Keys) | Sort-Object { $moveNumber[$_] }))
    {
        $old = $movedFrom[$new]
        $line = $movedAt[$old]

        if (-not $wasThere.Contains($old))
        {
            Stop-Check "tools/moved-files.tsv line $line names the old path '$old', and the old commit $Since hasn't got it"
        }

        if (-not $isThere.Contains($new))
        {
            Stop-Check "tools/moved-files.tsv line $line names the new path '$new', and this commit hasn't got it"
        }

        if ($isThere.Contains($old) -and -not $movedFrom.ContainsKey($old))
        {
            Stop-Check "tools/moved-files.tsv line $line names the old path '$old', which is still in this commit and no line moves a file onto it: that file didn't move"
        }

        if ($wasThere.Contains($new) -and -not $movedAt.ContainsKey($new))
        {
            Stop-Check "tools/moved-files.tsv line $line names the new path '$new', which was already in the old commit $Since and no line moves it away: that file wasn't moved there"
        }
    }
}

$changedList = Ask-Git (@('diff', '--name-only', '--no-renames', '--diff-filter=d', $Since, 'HEAD', '--') + $GameFolders)
Test-PlainNames $changedList 'a changed file'
$changed = $changedList | Where-Object { $_ -match '\.(c|cc|cpp|h|hpp|inl)$' }
$newFunctions = 0
$notUsed = New-Object 'System.Collections.Generic.List[string]'

foreach ($path in $changed)
{
    $source = if ($movedFrom.ContainsKey($path)) { $movedFrom[$path] } else { $path }
    $before = if ($wasThere.Contains($source)) { Get-Functions (Ask-Git @('show', "${Since}:$source")) } else { $null }
    $after = Get-Functions (Ask-Git @('show', "HEAD:$path"))

    foreach ($function in $after.GetEnumerator())
    {
        if ($null -eq $before -or -not $before.ContainsKey($function.Key))
        {
            $newFunctions++

            if (-not (Test-GameUses $function.Key $path $function.Value) -and -not ($Editor -and (Test-EditorUses $function.Key)))
            {
                $notUsed.Add("$($function.Key) ($($path):$($function.Value))")
            }
        }
    }
}

if ($notUsed.Count -gt 0)
{
    $who = if ($Editor) { "the game or the editor's code (at $editorCommit)" } else { 'the game' }
    Stop-Check "nothing in $who uses these new functions: $($notUsed -join ', ')"
}

if ($Editor)
{
    Write-Host "The game and the editor's code (at $editorCommit) use all $newFunctions functions added since $Since."
}
else
{
    Write-Host "The game uses all $newFunctions functions added since $Since."
}

if ($movedFrom.Count -gt 0)
{
    Write-Host "Read $($movedFrom.Count) moved files from tools/moved-files.tsv, each one a move."
}

# Said outright, because GitHub ends a step by exiting with whatever the last program to run left behind, whatever this script thought.
exit 0
