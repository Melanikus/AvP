<#
Proves that none of Hudson's code runs unless a run was asked for. Hudson is the team's test bot: it plays the game for our tests, and a run of it is
asked for on the command line, with -dev and -hudson. Written 2026-11-09 by Melanikus for the AvP port.
It doesn't forbid anyone, a player too, from asking for a run. (Reworded 2026-12-18: this said it was whether a player's game could ever run
Hudson, which read as if a player may not ask. No rule below changed.)

WHAT CHANGED, AND WHY. Until 2026-11-09 Hudson was kept out of the game altogether, and tools/check-no-hudson.ps1 refused any commit
with any of its code. That day the owner ruled the other way: "Hudson goes into avpx_main", "I want avpx_main to support the hudson
bot", with its tests started by -dev words, and runnable from the Steam copy. So Hudson's code is in the game now. What has to stay
true is what the old check was for: a player's game must never run any of it. This check replaces the old one, in the same places
(every pull request's Unit tests, and a release), and proves that instead.

HOW IT KNOWS. Hudson's code is any code file with "hudson" in its path, in the folders and files tools/game-folders.txt names for this check (hudson-asleep). Everything else in them is the game's. A run is on only
when HudsonRunIsOn is true, so this checks:
1. HudsonRunIsOn starts false, and only one line anywhere makes it true: the one in Hudson_ReadCommandLine.
2. Hudson_ReadCommandLine does nothing unless the command line asks for a run, and ends the game before that line if the copy is
   in a folder a run mustn't touch.
3. A run is asked for only with both words: HudsonPlan_IsAskedFor is exactly the line that says so.
4. Every one of Hudson's functions the game names starts by doing nothing unless HudsonRunIsOn. Whoever calls it, from wherever,
   with no run it does nothing. The few that don't are listed below, each with why.
5. Hudson's functions written in the game's own files (HudsonTest_) are called only from Hudson's files.
6. Hudson's variables the game reads start off, and the game never turns them on: outside Hudson's files they're only read, or set
   back to how they start.
7. Nothing of Hudson's runs before the game starts: no object of Hudson's built before WinMain has code of its own to run, unless
   it's listed below, each with why, and no value kept by Hudson's files is worked out by calling something.
8. Nothing else of Hudson's is named by the game: no macro, and no type with code of its own.
Anything it can't place is refused, with the file and the line, so that it fails closed: a new kind of way in is read by a person
before it's let through.

It reads the code as text, with the comments taken out, and so it doesn't follow every way C++ can be written. That's why it's
strict about the forms it lets through: code written another way is refused, never guessed at.

A LINE THAT LOOKS LIKE A DECLARATION. Rules 5 and 6 let a declaration through, and a definition of one of Hudson's variables. Such a line
has to have a declaration's form AND be outside every function's body. Modified 2026-11-10 by Melanikus for the AvP port (#212): until
then the form alone was enough, so "return", "else" or "do" in front of a call or a write gave it that form, and it was let through, the
check failing open. And a comment after a declaration kept its first "/", so the line no longer ended in ";" and was refused as a call.

SAY MARKS, A SECOND SWITCH (added 2026-11-21 by Melanikus (Frost) for the AvP port; Bishop for the owner: "if I say 'stuck' in SAY log do you
see it"). With -dev -saymarks the lane probe WATCHES a game he plays himself, with no run of Hudson's: it reads the near aliens and writes its
log, and nothing else. Its switch, SayMarksAreOn, is held to rules 1 to 3 the same way (it starts false, only HudsonSayMarks_ReadCommandLine
makes it true, once, and only when HudsonSayMarks_IsAskedFor finds both words), only Hudson's files may name it, and it may be read only in
the first check of the few functions listed in $watchOnly, each read by a person: they only read the game and write the log. Everything
that acts (Hudson's play, its supply, immortality, stock forcing, standat, a time end, a menu, window or video call) can't read it, so it
stays asleep on HudsonRunIsOn alone, with or without SAY marks.
#>
param(
    [string]$Repository = ''
)

$ErrorActionPreference = 'Stop'

# Worked out here and not in param(), because older PowerShell doesn't know where the script is until it's finished reading that.
if (-not $Repository)
{
    $Repository = Split-Path -Parent $PSScriptRoot
}

$Repository = (Resolve-Path -LiteralPath $Repository).Path

function Stop-Check([string]$why)
{
    Write-Host "REFUSED: $why"
    exit 1
}

# The ones of Hudson's functions the game names that don't start by checking HudsonRunIsOn, and why each is safe without it. A new one
# only comes in here once a person has read it.
$noCheckNeeded = @{
    'Hudson_ReadCommandLine' = 'it is what turns a run on, and rules 1 to 3 check it on its own';
    'HudsonVision_Count'     = 'it only adds up the pictures it is handed, in hudson_vision.cpp, which includes nothing of the game''s';
    'HudsonVision_ScreenAt'  = 'it only reads the pixels it is handed, in hudson_vision.cpp, which includes nothing of the game''s';
    'HudsonSayMarks_ReadCommandLine' = 'it is what turns SAY marks on, and the SAY-marks rules check it on its own, as rules 1 to 3 check Hudson_ReadCommandLine'
}

# SAY marks (see above): the functions the game names that may start by giving up unless HudsonRunIsOn OR SayMarksAreOn, because each only
# reads the game and writes the probe's log, and why. Test-StartsWatching says which first checks they may have. A new one only comes in
# here once a person has read it, and everything it calls.
$watchOnly = @{
    'HudsonLanes_AlienBefore'   = 'notes what a near alien''s own code is about to read (its state, target, route); it changes nothing of the alien''s or the game''s';
    'HudsonLanes_Searched'      = 'notes what an NPC''s waypoint search found; it changes nothing';
    'HudsonLanes_HuntWent'      = 'notes which way an alien''s Hunt went; it changes nothing';
    'HudsonLanes_AlienAfter'    = 'writes the A line of what a near alien did (into the 3 seconds kept for a mark, with SAY marks); it changes nothing of the alien''s or the game''s';
    'HudsonSayMarks_EndOfFrame' = 'keeps the watch''s frame count and time, notes a new level, and opens its log once; it moves, keeps or changes nothing of the game';
    'HudsonSayMarks_Said'       = 'writes a MARK line of his words (printable, 250 at most, as data) and the aliens near him; it changes nothing of the game'
}

# Objects of Hudson's built before WinMain whose constructors are Hudson's code, and why each is safe. A new one only comes in here once a
# person has read its constructor.
$builtBeforeTheGame = @{
    'avpx/testing/hudson/hudson_nav.cpp theMap'  = 'HudsonNavGraph() only calls Clear(), which sets its numbers back and empties its lists';
    'avpx/testing/hudson/hudson_nav.cpp theGrid' = 'HudsonGrid() only keeps its limits and calls Clear(), which sets its numbers back and empties its lists';
    # doorwalls=yes (Frost 2026-11-20): the grid built beside the one in use; the same HudsonGrid() as theGrid, read again 2026-11-21 (hudson_grid.cpp 160-163)
    'avpx/testing/hudson/hudson_nav.cpp nextGrid' = 'the same HudsonGrid() as theGrid: it only keeps its limits and calls Clear(), which sets its numbers back and empties its lists'
}

# ---- Reading the code

# The game's folders are in tools/game-folders.txt, and a list that no longer matches the code REFUSES this check: reading no code at all would pass it.
. (Join-Path $PSScriptRoot 'game-folders.ps1')
$listPath = Join-Path $Repository $gameFoldersFile

if (-not (Test-Path -LiteralPath $listPath -PathType Leaf))
{
    Stop-Check "$gameFoldersFile isn't in this commit: nothing says where the game's code is, so this check would read none of it"
}

$gameFolders = Get-GameFoldersOf ([System.IO.File]::ReadAllBytes($listPath)) 'hudson-asleep'
Test-GameFoldersOnDisk $Repository $gameFolders 'hudson-asleep'
$sourceFiles = Get-GameCodeFiles $Repository $gameFolders

# One pass finds every comment, string and character in the order they come, so that a // inside a string isn't taken for a comment, and
# a quote inside a comment isn't taken for a string. Each is kept as spaces the same size, with its line ends, so line numbers stay true.
# In what the rules read, a string or a character keeps its first quote, so that something is still there where it was; a comment goes
# altogether. (Modified 2026-11-10 by Melanikus for the AvP port, #212: a comment used to keep its first /, so a declaration with a comment
# after it no longer ended in ";", and rule 5 refused it as a call.)
$commentOrString = [regex]'//[^\n]*|/\*[\s\S]*?\*/|"(?:\\.|[^"\\\n])*"|''(?:\\.|[^''\\\n])*'''
$blankComments = [System.Text.RegularExpressions.MatchEvaluator]{ param($m) if ($m.Value.StartsWith('/')) { $m.Value -replace '[^\n]', ' ' } else { $m.Value } }
$blankAll = [System.Text.RegularExpressions.MatchEvaluator]{ param($m) if ($m.Value.StartsWith('/')) { $m.Value -replace '[^\n]', ' ' } else { $m.Value.Substring(0, 1) + ($m.Value.Substring(1) -replace '[^\n]', ' ') } }

$code = @{}         # each file's code with comments and strings blanked: what the rules read
$withWords = @{}    # the same with the strings kept, for the one rule that reads words (rule 3)
$hudsonFile = @{}   # whether a file is Hudson's

foreach ($file in $sourceFiles)
{
    $relative = $file.FullName.Substring($Repository.Length).TrimStart('\', '/') -replace '\\', '/'
    $text = [System.IO.File]::ReadAllText($file.FullName) -replace "`r", ''
    $withWords[$relative] = $commentOrString.Replace($text, $blankComments)
    $code[$relative] = $commentOrString.Replace($text, $blankAll)
    $hudsonFile[$relative] = $relative -match 'hudson'
}

function Get-LineNumber([string]$text, [int]$at)
{
    return ($text.Substring(0, $at).Split("`n")).Count
}

# The body of a function or block, given where its { is: up to the } that closes it. The code read has no comments or strings, so every
# brace in it is a real one.
function Get-Block([string]$text, [int]$open)
{
    $depth = 0

    for ($i = $open; $i -lt $text.Length; $i++)
    {
        if ($text[$i] -eq '{') { $depth++ }
        elseif ($text[$i] -eq '}')
        {
            $depth--
            if ($depth -eq 0) { return $text.Substring($open + 1, $i - $open - 1) }
        }
    }

    return $null
}

# What's left of a file once every function's body is taken out (every { that comes after a ")", with "const" or "noexcept" between, or
# after a constructor's list of members): declarations, types, and the values kept by the file, which are what's built before WinMain.
# Line ends are kept, so line numbers stay true. Rule 7 reads it, and rules 5 and 6 ask Test-OutsideFunctions, below. (Modified
# 2026-11-10 by Melanikus for the AvP port, #212: moved up from rule 7's part, unchanged, because rules 5 and 6 come before it.)
function Get-OutsideFunctions([string]$text)
{
    $out = New-Object System.Text.StringBuilder $text
    $body = [regex]'\)\s*(?:const\s*|noexcept\s*|override\s*)*\{'

    $at = 0

    while ($true)
    {
        $m = $body.Match($out.ToString(), $at)
        if (-not $m.Success) { break }

        $open = $m.Index + $m.Length - 1
        $inside = Get-Block $out.ToString() $open

        if ($null -eq $inside) { break }

        for ($i = $open + 1; $i -le $open + $inside.Length; $i++)
        {
            if ($out[$i] -ne "`n") { $out[$i] = ' ' }
        }

        $at = $open + 1
    }

    return (($out.ToString().Split("`n") | ForEach-Object { if ($_ -match '^\s*#') { '' } else { $_ } }) -join "`n")
}

# Each game file's lines with every function's body taken out, worked out the first time rule 5 or 6 asks about that file
$outsideLines = @{}

# Whether a line of a file names this outside every function's body, where a declaration or a definition can be and a call or a write
# can't. Rules 5 and 6 ask it as well as the declaration's form, because the form alone can be fooled: "return", "else" or "do" in front of
# a call or a write gives it a declaration's shape (Modified 2026-11-10 by Melanikus for the AvP port, #212: until then those were let
# through).
function Test-OutsideFunctions([string]$relative, [int]$line, [string]$name)
{
    if (-not $outsideLines.ContainsKey($relative))
    {
        $outsideLines[$relative] = (Get-OutsideFunctions $code[$relative]).Split("`n")
    }

    $lines = $outsideLines[$relative]

    return $line -ge 1 -and $line -le $lines.Count -and $lines[$line - 1] -match ('\b' + [regex]::Escape($name) + '\b')
}

# Every definition of a function by this name, in any file: a type before the name, the arguments, then its body
function Get-Definitions([string]$name)
{
    $found = @()
    $pattern = [regex]('(?m)^[A-Za-z_][\w:<>,\*&\s]*?[\s\*&](?:\w+::)?' + [regex]::Escape($name) + '\s*\([^;{]*?\)\s*(?:const\s*)?\{')

    foreach ($relative in $code.Keys)
    {
        foreach ($m in $pattern.Matches($code[$relative]))
        {
            $body = Get-Block $code[$relative] ($m.Index + $m.Length - 1)
            $found += [pscustomobject]@{ File = $relative; Line = (Get-LineNumber $code[$relative] $m.Index); Body = $body; WithWords = (Get-Block $withWords[$relative] ($m.Index + $m.Length - 1)) }
        }
    }

    return $found
}

# Whether a body starts by doing nothing unless HudsonRunIsOn, in one of the three forms Hudson's code uses. It may first declare
# variables kept between calls (static, given a plain value, no call), because those do nothing.
function Test-StartsAsleep([string]$body)
{
    $rest = ($body -replace '\s+', ' ').Trim()

    while ($rest -match '^static [^;{}()]*; ?(.*)$')
    {
        $rest = $Matches[1]
    }

    # 1. "if (!HudsonRunIsOn) return ...;", or the same with more after ||, which can only add more ways to give up
    if ($rest -match '^if \(!HudsonRunIsOn(?: \|\| [^{};]*)?\) (?:return\b[^;{}]*;|\{ ?(?:[^{};]*; ?)*?return\b[^;{}]*; ?\})')
    {
        return $true
    }

    # 2. the whole body is "return HudsonRunIsOn && ...;", "return (HudsonRunIsOn && ...) ? ... : ...;" or "return HudsonRunIsOn ? ... : ...;",
    # with no || or ? after the && that could give a value without a run
    if ($rest -match '^return HudsonRunIsOn && ([^;]*); ?$' -and $Matches[1] -notmatch '\|\||\?') { return $true }
    if ($rest -match '^return \(HudsonRunIsOn && ([^;()]*)\) \? [^;]*; ?$' -and $Matches[1] -notmatch '\|\||\?') { return $true }
    if ($rest -match '^return HudsonRunIsOn \? [^;]*; ?$') { return $true }

    # 3. the whole body is one "if (HudsonRunIsOn && ...) { ... }", with no || in its question and nothing after it
    if ($rest -match '^if \(HudsonRunIsOn((?: && [^{}]*)?)\) \{' -and $Matches[1] -notmatch '\|\|')
    {
        $open = $rest.IndexOf('{')
        $inside = Get-Block $rest $open

        if ($null -ne $inside -and ($rest.Substring($open + $inside.Length + 2).Trim()) -eq '')
        {
            return $true
        }
    }

    return $false
}

# SAY marks: whether a body starts by doing nothing unless a run of Hudson's OR SAY marks is on, or unless SAY marks are on, in rule 4's
# first form: "if ((!HudsonRunIsOn && !SayMarksAreOn) ...) return", the same without the brackets (C reads && before ||, so it means the
# same), or "if (!SayMarksAreOn ...) return", each with more after || only, which can only add more ways to give up. Only the functions in
# $watchOnly may start this way.
function Test-StartsWatching([string]$body)
{
    $rest = ($body -replace '\s+', ' ').Trim()

    while ($rest -match '^static [^;{}()]*; ?(.*)$')
    {
        $rest = $Matches[1]
    }

    return ($rest -match '^if \((?:\(!HudsonRunIsOn && !SayMarksAreOn\)|!HudsonRunIsOn && !SayMarksAreOn|!SayMarksAreOn)(?: \|\| [^{};]*)?\) (?:return\b[^;{}]*;|\{ ?(?:[^{};]*; ?)*?return\b[^;{}]*; ?\})')
}

# ---- What the game names of Hudson's

$hudsonName = [regex]'\bHudson[A-Za-z0-9_]*'
$named = @{}   # name -> where the game names it, outside Hudson's files

foreach ($relative in $code.Keys)
{
    if ($hudsonFile[$relative]) { continue }

    $lineNumber = 0

    foreach ($line in $code[$relative].Split("`n"))
    {
        $lineNumber++

        foreach ($m in $hudsonName.Matches($line))
        {
            if (-not $named.ContainsKey($m.Value)) { $named[$m.Value] = @() }
            $named[$m.Value] += [pscustomobject]@{ File = $relative; Line = $lineNumber; Text = $line.Trim() }
        }
    }
}

$anyHudsonFile = @($hudsonFile.Keys | Where-Object { $hudsonFile[$_] }).Count -gt 0

if (-not $anyHudsonFile -and $named.Count -eq 0)
{
    # "None of it is here" is only true if it is not somewhere this check did not look: a list of folders that no longer matches the code reads nothing, and says this
    $elsewhere = Find-CodeFilesAnywhere $Repository 'hudson'

    if ($elsewhere.Count -gt 0)
    {
        Stop-Check "this check read no file of Hudson's, but the repository has code with hudson in its path ($($elsewhere[0]) and $($elsewhere.Count - 1) more): $gameFoldersFile does not name the folders it is in"
    }
    Write-Host "None of Hudson is in this commit, so a player's game can't run it."
    exit 0
}

# ---- Rules 1 and 2: HudsonRunIsOn starts false, and only Hudson_ReadCommandLine makes it true, after it's been asked and the folder checked

$starts = @()
$changes = @()

foreach ($relative in $code.Keys)
{
    $text = $code[$relative]

    foreach ($m in ([regex]'(?m)^\s*bool HudsonRunIsOn\b[^;]*;').Matches($text)) { $starts += [pscustomobject]@{ File = $relative; Line = (Get-LineNumber $text $m.Index); Text = $m.Value.Trim() } }

    foreach ($m in ([regex]'\bHudsonRunIsOn\s*(?:=(?!=)|\+\+|--|[-+*/|&^]=)|(?:\+\+|--)\s*HudsonRunIsOn\b|&\s*HudsonRunIsOn\b').Matches($text))
    {
        $before = $text.Substring([Math]::Max(0, $m.Index - 1), 1)
        if ($m.Value.StartsWith('&') -and $before -eq '&') { continue }   # && HudsonRunIsOn reads it
        $lineStart = $text.LastIndexOf("`n", [Math]::Max(0, $m.Index - 1)) + 1
        $lineText = $text.Substring($lineStart, $text.IndexOf("`n", $m.Index) - $lineStart).Trim()
        if ($lineText -match '^bool HudsonRunIsOn\b') { continue }        # the definition, checked above
        $changes += [pscustomobject]@{ File = $relative; Line = (Get-LineNumber $text $m.Index); Text = $lineText }
    }
}

if ($starts.Count -ne 1 -or $starts[0].Text -ne 'bool HudsonRunIsOn = false;')
{
    Stop-Check "HudsonRunIsOn must be defined once, as bool HudsonRunIsOn = false; it is: $(($starts | ForEach-Object { "$($_.File) line $($_.Line): $($_.Text)" }) -join '; ')"
}

$turnsItOn = @(Get-Definitions 'Hudson_ReadCommandLine')

if ($turnsItOn.Count -ne 1)
{
    Stop-Check "Hudson_ReadCommandLine must be defined exactly once; it's defined $($turnsItOn.Count) times"
}

$reading = ($turnsItOn[0].Body -replace '\s+', ' ').Trim()

foreach ($change in $changes)
{
    if ($change.Text -ne 'HudsonRunIsOn = true;' -or $change.File -ne $turnsItOn[0].File)
    {
        Stop-Check "$($change.File) line $($change.Line) changes HudsonRunIsOn: only Hudson_ReadCommandLine may, once, to true"
    }
}

if ($changes.Count -ne 1 -or -not $reading.Contains('HudsonRunIsOn = true;'))
{
    Stop-Check "HudsonRunIsOn must be made true exactly once, in Hudson_ReadCommandLine; it's changed $($changes.Count) times"
}

if ($reading -notmatch '^if \(!HudsonPlan_IsAskedFor\(commandLine\)\) \{ return; \}')
{
    Stop-Check "Hudson_ReadCommandLine ($($turnsItOn[0].File) line $($turnsItOn[0].Line)) must start by giving up unless HudsonPlan_IsAskedFor(commandLine)"
}

$folderCheck = $reading.IndexOf('HudsonPlan_FolderIsAllowed(')
$ending = $reading.IndexOf('TerminateProcess(')
$turnedOn = $reading.IndexOf('HudsonRunIsOn = true;')

if ($folderCheck -lt 0 -or $ending -lt $folderCheck -or $turnedOn -lt $ending)
{
    Stop-Check "Hudson_ReadCommandLine ($($turnsItOn[0].File) line $($turnsItOn[0].Line)) must check the folder, and end the game if it's one a run mustn't touch, before HudsonRunIsOn = true"
}

# ---- Rule 3: both words, every time

$asking = @(Get-Definitions 'HudsonPlan_IsAskedFor')

if ($asking.Count -ne 1 -or (($asking[0].WithWords -replace '\s+', ' ').Trim()) -ne 'return CommandLineHasWord(commandLine, "-dev") && CommandLineHasWord(commandLine, "-hudson");')
{
    Stop-Check 'HudsonPlan_IsAskedFor must be defined once, as: return CommandLineHasWord(commandLine, "-dev") && CommandLineHasWord(commandLine, "-hudson");'
}

# ---- SAY marks: a second switch, SayMarksAreOn, held to rules 1 to 3 the same way, and read only where a watch-only function gives up
# (Bishop for the owner, 2026-11-21: "if I say 'stuck' in SAY log do you see it". Added 2026-11-21 by Melanikus (Frost) for the AvP port.)
# -dev -saymarks lets the lane probe WATCH a game he plays himself, with no run of Hudson's: it reads the near aliens and writes its log,
# and does nothing else. So:
#   a. only Hudson's files may name SayMarksAreOn;
#   b. it starts false, defined once (a header may declare it extern);
#   c. only HudsonSayMarks_ReadCommandLine makes it true, once, after giving up unless HudsonSayMarks_IsAskedFor(commandLine);
#   d. HudsonSayMarks_IsAskedFor is exactly the line that asks for both words, -dev and -saymarks;
#   e. anywhere else it may be read only in the first check of a function in $watchOnly (each read by a person: it only reads the game
#      and writes the log), in one of the two forms Test-StartsWatching knows. Everything that acts (Hudson's play, its supply, immortality,
#      stock forcing, standat, a time end, a menu, window or video call) can't read it, so it stays asleep on HudsonRunIsOn alone.
# No folder check, unlike a run: the watch writes only its own log into the game's save folder, as the game's own log does, and changes
# nothing in the game or the folder it runs from.

$sayName = [regex]'\bSayMarksAreOn\b'
$sayAt = @()   # every place SayMarksAreOn is named: file, index, line, the line's text

foreach ($relative in $code.Keys)
{
    $text = $code[$relative]

    foreach ($m in $sayName.Matches($text))
    {
        $lineStart = $text.LastIndexOf("`n", [Math]::Max(0, $m.Index - 1)) + 1
        $lineEnd = $text.IndexOf("`n", $m.Index)
        if ($lineEnd -lt 0) { $lineEnd = $text.Length }
        $sayAt += [pscustomobject]@{ File = $relative; Index = $m.Index; Line = (Get-LineNumber $text $m.Index); Text = $text.Substring($lineStart, $lineEnd - $lineStart).Trim() }
    }
}

$sayReaders = @(Get-Definitions 'HudsonSayMarks_ReadCommandLine')

if ($sayAt.Count -gt 0 -or $sayReaders.Count -gt 0)
{
    # a. only Hudson's files name it
    foreach ($at in $sayAt)
    {
        if (-not $hudsonFile[$at.File])
        {
            Stop-Check "$($at.File) line $($at.Line) names SayMarksAreOn: only Hudson's files may name it"
        }
    }

    # b. it starts false, defined once
    $sayStarts = @($sayAt | Where-Object { $_.Text -match '^bool SayMarksAreOn\b' })

    if ($sayStarts.Count -ne 1 -or $sayStarts[0].Text -ne 'bool SayMarksAreOn = false;')
    {
        Stop-Check "SayMarksAreOn must be defined once, as bool SayMarksAreOn = false; it is: $(($sayStarts | ForEach-Object { "$($_.File) line $($_.Line): $($_.Text)" }) -join '; ')"
    }

    # c. only its reader makes it true, once, after giving up unless asked; the reader's body is found by place, so a change anywhere else is named
    if ($sayReaders.Count -ne 1)
    {
        Stop-Check "HudsonSayMarks_ReadCommandLine must be defined exactly once; it's defined $($sayReaders.Count) times"
    }

    $readerPattern = [regex]('(?m)^[A-Za-z_][\w:<>,\*&\s]*?[\s\*&]HudsonSayMarks_ReadCommandLine\s*\([^;{]*?\)\s*\{')
    $readerMatch = $readerPattern.Match($code[$sayReaders[0].File])
    $readerFrom = $readerMatch.Index + $readerMatch.Length
    $readerTo = $readerFrom + $sayReaders[0].Body.Length
    $sayChanges = @()

    foreach ($at in $sayAt)
    {
        $after = $code[$at.File].Substring($at.Index + 'SayMarksAreOn'.Length)
        $before = $code[$at.File].Substring(0, $at.Index)

        if ($after -match '^\s*(?:=(?!=)|\+\+|--|[-+*/|&^]=)' -or $before -match '(?:\+\+|--)\s*$' -or ($before -match '&\s*$' -and $before -notmatch '&&\s*$'))
        {
            if ($at.Text -match '^bool SayMarksAreOn\b') { continue }   # the definition, checked above

            if ($at.File -ne $sayReaders[0].File -or $at.Index -lt $readerFrom -or $at.Index -gt $readerTo -or $at.Text -ne 'SayMarksAreOn = true;')
            {
                Stop-Check "$($at.File) line $($at.Line) changes SayMarksAreOn: only HudsonSayMarks_ReadCommandLine may, once, to true"
            }

            $sayChanges += $at
        }
    }

    $sayReading = ($sayReaders[0].Body -replace '\s+', ' ').Trim()

    if ($sayChanges.Count -ne 1)
    {
        Stop-Check "SayMarksAreOn must be made true exactly once, in HudsonSayMarks_ReadCommandLine; it's changed $($sayChanges.Count) times"
    }

    if ($sayReading -notmatch '^if \(!HudsonSayMarks_IsAskedFor\(commandLine\)\) \{ return; \}')
    {
        Stop-Check "HudsonSayMarks_ReadCommandLine ($($sayReaders[0].File) line $($sayReaders[0].Line)) must start by giving up unless HudsonSayMarks_IsAskedFor(commandLine)"
    }

    # d. both words, every time
    $sayAsking = @(Get-Definitions 'HudsonSayMarks_IsAskedFor')

    if ($sayAsking.Count -ne 1 -or (($sayAsking[0].WithWords -replace '\s+', ' ').Trim()) -ne 'return CommandLineHasWord(commandLine, "-dev") && CommandLineHasWord(commandLine, "-saymarks");')
    {
        Stop-Check 'HudsonSayMarks_IsAskedFor must be defined once, as: return CommandLineHasWord(commandLine, "-dev") && CommandLineHasWord(commandLine, "-saymarks");'
    }

    # e. read only in the first check of a watch-only function: from its { up to its first return, in a body Test-StartsWatching lets through
    $allowed = @{}

    foreach ($name in $watchOnly.Keys)
    {
        $pattern = [regex]('(?m)^[A-Za-z_][\w:<>,\*&\s]*?[\s\*&](?:\w+::)?' + [regex]::Escape($name) + '\s*\([^;{]*?\)\s*(?:const\s*)?\{')

        foreach ($relative in $code.Keys)
        {
            if (-not $hudsonFile[$relative]) { continue }

            foreach ($m in $pattern.Matches($code[$relative]))
            {
                $from = $m.Index + $m.Length
                $body = Get-Block $code[$relative] ($from - 1)

                if ($null -eq $body -or -not (Test-StartsWatching $body)) { continue }

                $firstReturn = $body.IndexOf('return')
                $allowed["$relative|$from|$($from + $firstReturn)"] = $true
            }
        }
    }

    foreach ($at in $sayAt)
    {
        if ($at.Text -match '^bool SayMarksAreOn\b' -or $at.Text -eq 'extern bool SayMarksAreOn;' -or $sayChanges -contains $at) { continue }

        $inACheck = $false

        foreach ($key in $allowed.Keys)
        {
            $parts = $key.Split('|')

            if ($parts[0] -eq $at.File -and $at.Index -ge [int]$parts[1] -and $at.Index -lt [int]$parts[2]) { $inACheck = $true }
        }

        if (-not $inACheck)
        {
            Stop-Check "$($at.File) line $($at.Line) reads SayMarksAreOn: only the first check of one of the watch-only functions this check lists may"
        }
    }
}

# ---- Rules 4 to 8: each name the game uses, by what it is

foreach ($name in @($named.Keys | Sort-Object))
{
    $where = $named[$name]
    $first = $where[0]
    $definitions = @(Get-Definitions $name)

    if ($definitions.Count -gt 0)
    {
        $inHudson = @($definitions | Where-Object { $hudsonFile[$_.File] })
        $inTheGame = @($definitions | Where-Object { -not $hudsonFile[$_.File] })

        # Rule 4: Hudson's function, named by the game
        foreach ($definition in $inHudson)
        {
            if ($noCheckNeeded.ContainsKey($name)) { continue }
            if ($watchOnly.ContainsKey($name) -and (Test-StartsWatching $definition.Body)) { continue }   # SAY marks: a listed watch-only function

            if (-not (Test-StartsAsleep $definition.Body))
            {
                Stop-Check "$($first.File) line $($first.Line) names $name, which doesn't start by doing nothing unless HudsonRunIsOn ($($definition.File) line $($definition.Line))"
            }
        }

        # Rule 5: one of Hudson's written in the game's own files: nothing of the game's may call it
        foreach ($definition in $inTheGame)
        {
            foreach ($use in $where)
            {
                $isItsDefinition = $use.File -eq $definition.File -and $use.Line -eq $definition.Line
                # A declaration has its form and is outside every function's body (#212: "return" or "else" in front of a call gave it the form)
                $isADeclaration = $use.Text -match ('^(?:extern\s+)?[A-Za-z_][\w:<>,\*&\s]*?[\s\*&]' + [regex]::Escape($name) + '\s*\([^)]*\)\s*;$') -and (Test-OutsideFunctions $use.File $use.Line $name)

                if (-not $isItsDefinition -and -not $isADeclaration)
                {
                    Stop-Check "$($use.File) line $($use.Line) calls $name, which only Hudson's own files may call"
                }
            }
        }

        continue
    }

    if (@($code.Keys | Where-Object { $code[$_] -match ('#\s*define\s+' + [regex]::Escape($name) + '\b') }).Count -gt 0)
    {
        Stop-Check "$($first.File) line $($first.Line) uses the macro ${name}: a macro of Hudson's can hide code, so the game mustn't use one"
    }

    # Rule 6: one of Hudson's variables
    $variable = $null

    foreach ($relative in $code.Keys)
    {
        $m = ([regex]('(?m)^(?:static\s+)?(?:const\s+)?(?:bool|char|short|int|unsigned|unsigned int|long|DWORD|LONG|float|double)\s+' + [regex]::Escape($name) + '\s*(?:=\s*([^;]+?))?\s*;')).Match($code[$relative])
        if ($m.Success) { $variable = [pscustomobject]@{ File = $relative; Line = (Get-LineNumber $code[$relative] $m.Index); Start = $(if ($m.Groups[1].Success) { $m.Groups[1].Value.Trim() } else { '0' }) }; break }
    }

    if ($null -ne $variable)
    {
        if ($variable.Start -notin @('false', '0', '-1', 'NULL', 'nullptr'))
        {
            Stop-Check "$name ($($variable.File) line $($variable.Line)) starts as $($variable.Start): Hudson's variables must start off (false, 0, -1 or nothing)"
        }

        foreach ($use in $where)
        {
            $text = $use.Text

            # Its definition or a declaration: in that form, and outside every function's body (#212: "else" or "return" in front of a write
            # gave it the form, and a local of the same name inside a function is a write)
            if (($text -match ('^(?:static\s+)?(?:const\s+)?\w[\w\s]*\s' + [regex]::Escape($name) + '\s*(?:=[^;]*)?;$') -or $text -match ('^extern\s')) -and (Test-OutsideFunctions $use.File $use.Line $name)) { continue }

            $writes = [regex]::Matches($text, ('\b' + [regex]::Escape($name) + '\s*(=(?!=)\s*([^;,)]+)|\+\+|--|[-+*/|&^]=)|(?:\+\+|--)\s*' + [regex]::Escape($name) + '\b|(?<!&)&\s*' + [regex]::Escape($name) + '\b'))

            foreach ($write in $writes)
            {
                if ($write.Groups[2].Success -and $write.Groups[2].Value.Trim() -eq $variable.Start) { continue }   # set back to how it starts
                Stop-Check "$($use.File) line $($use.Line) changes ${name}: outside Hudson's files it may only be read, or set back to $($variable.Start)"
            }
        }

        continue
    }

    # Rule 8: a type of Hudson's, which the game may use only if it has no code of its own
    $typeBody = $null

    foreach ($relative in $code.Keys)
    {
        $m = ([regex]('(?m)^\s*(?:struct|class)\s+' + [regex]::Escape($name) + '\s*(?::[^{;]*)?\{')).Match($code[$relative])
        if ($m.Success) { $typeBody = Get-Block $code[$relative] ($m.Index + $m.Length - 1); break }
    }

    if ($null -ne $typeBody)
    {
        if ($typeBody.Contains('('))
        {
            Stop-Check "$($first.File) line $($first.Line) uses $name, a type of Hudson's with code of its own: the game may only use Hudson's types that hold nothing but values"
        }

        continue
    }

    Stop-Check "$($first.File) line $($first.Line) names $name, and this check can't tell what it is, so it can't say a player's game won't run it"
}

# The vision sums run without a check (rule 4's list), which is safe only while their file has nothing of the game's in it
$visionFile = 'avpx/testing/hudson/hudson_vision.cpp'

if ($code.ContainsKey($visionFile))
{
    foreach ($line in $withWords[$visionFile].Split("`n"))
    {
        if ($line -match '^\s*#\s*include\s*(.*)$' -and $Matches[1].Trim() -notmatch '^("hudson_vision\.h"|<[a-z]+\.h>)$')
        {
            Stop-Check "$visionFile includes $($Matches[1].Trim()): its sums run without a check only while it includes nothing of the game's"
        }
    }
}

# ---- Rule 7: nothing of Hudson's runs before the game starts (it reads Get-OutsideFunctions, above)

# Each of Hudson's types, and whether it's only values: an enum, or a struct or class with no function, no constructor and no value of
# its own given in it (any of those is code that runs when one is made)
$hudsonTypes = @{}

foreach ($relative in @($code.Keys | Where-Object { $hudsonFile[$_] }))
{
    foreach ($m in ([regex]'(?m)^\s*(struct|class|enum(?:\s+class)?)\s+(Hudson\w+)\s*(?::[^{;]*)?\{').Matches($code[$relative]))
    {
        $typeBody = Get-Block $code[$relative] ($m.Index + $m.Length - 1)
        $hudsonTypes[$m.Groups[2].Value] = $m.Groups[1].Value.StartsWith('enum') -or -not ($typeBody -match '[(=]')
    }
}

foreach ($relative in @($code.Keys | Where-Object { $hudsonFile[$_] -and $_ -match '\.(c|cc|cpp|cxx)$' }))
{
    $outside = Get-OutsideFunctions $code[$relative]
    $lines = $outside.Split("`n")
    $depth = 0

    for ($n = 0; $n -lt $lines.Count; $n++)
    {
        $line = $lines[$n]

        # An object of one of Hudson's types, kept by the file, outside every type: built before WinMain
        if ($depth -eq 0 -and $line -match '^(?:static\s+)?(?:const\s+)?(Hudson\w+)\s+(\w+)\s*(;|=|\(|\{|\[)')
        {
            $type = $Matches[1]
            $object = $Matches[2]

            if ($hudsonTypes.ContainsKey($type) -and -not $hudsonTypes[$type] -and -not $builtBeforeTheGame.ContainsKey("$relative $object"))
            {
                Stop-Check "$relative line $($n + 1): $object, a $type, is built before the game starts, and making one runs code of Hudson's that nobody has read for this"
            }
        }

        $opensAWrapper = $line -match '^\s*(namespace(\s+\w+)?|extern\s+"\s*")\s*\{?\s*$' -or ($n -gt 0 -and $line.Trim() -eq '{' -and $lines[$n - 1] -match '^\s*(namespace(\s+\w+)?|extern\s+"\s*")\s*$')

        if (-not $opensAWrapper)
        {
            $depth += ([regex]::Matches($line, '\{')).Count - ([regex]::Matches($line, '\}')).Count
        }

        if ($depth -lt 0) { $depth = 0 }
    }

    # A value kept by the file and worked out by calling something, which runs before WinMain. Each "=" outside every bracket and every
    # brace (a namespace's don't count) starts one, up to its ";", and that is read for a name and a bracket. An "=" inside brackets is a
    # function's default argument, and one inside a type's braces is that type's (a type with one isn't only values, above). sizeof,
    # alignof and decltype only measure, and run nothing.
    $brackets = 0
    $braces = New-Object System.Collections.Generic.Stack[bool]   # for each open brace: whether it counts (a namespace's doesn't)
    $counting = 0
    $valueStart = -1

    for ($i = 0; $i -lt $outside.Length; $i++)
    {
        $c = $outside[$i]

        if ($c -eq '(') { $brackets++ }
        elseif ($c -eq ')') { if ($brackets -gt 0) { $brackets-- } }
        elseif ($c -eq '{')
        {
            $lineStart = $outside.LastIndexOf("`n", [Math]::Max(0, $i - 1)) + 1
            $before = $outside.Substring($lineStart, $i - $lineStart)
            if ($i -gt 0 -and $before.Trim() -eq '') { $previous = $outside.LastIndexOf("`n", [Math]::Max(0, $lineStart - 2)) + 1; $before = $outside.Substring($previous, $lineStart - $previous) }
            $isAWrapper = $before -match '^\s*(namespace(\s+\w+)?|extern\s+"\s*")\s*$'
            $braces.Push(-not $isAWrapper)
            if (-not $isAWrapper) { $counting++ }
        }
        elseif ($c -eq '}')
        {
            if ($braces.Count -gt 0 -and $braces.Pop()) { $counting-- }
        }
        elseif ($c -eq '=' -and $brackets -eq 0 -and $counting -eq 0 -and $valueStart -lt 0)
        {
            $previousChar = if ($i -gt 0) { $outside[$i - 1] } else { ' ' }
            $nextChar = if ($i + 1 -lt $outside.Length) { $outside[$i + 1] } else { ' ' }
            if ('=!<>+-*/%&|^'.IndexOf($previousChar) -lt 0 -and $nextChar -ne '=') { $valueStart = $i + 1 }
        }
        elseif ($c -eq ';' -and $brackets -eq 0 -and $counting -eq 0 -and $valueStart -ge 0)
        {
            $value = $outside.Substring($valueStart, $i - $valueStart)

            if ($value -match '\b(?!sizeof\b|alignof\b|decltype\b)([A-Za-z_]\w*)\s*\(')
            {
                Stop-Check "$relative line $(Get-LineNumber $outside $valueStart): a value kept by the file is worked out by calling $($Matches[1]), before the game starts"
            }

            $valueStart = -1
        }
    }
}

Write-Host "A player's game can't run Hudson: $($named.Count) of its names are used by the game, each one checked."

# Said outright, because GitHub ends a step by exiting with whatever the last program to run left behind, whatever this script thought.
exit 0
