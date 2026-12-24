<#
Tests the release checks, with no network and nothing built. The Unit tests check runs this.

Two parts:
- tools/check-release.ps1, tools/check-hudson-asleep.ps1, tools/check-online-play.ps1, tools/check-release-package.ps1 and
  tools/check-new-functions.ps1 are run for real, on made-up folders with something wrong in each,
  and tools/check-virustotal.ps1 on made-up answers from VirusTotal. Each one
  has to refuse for the reason it's meant to, not just refuse: a later check could otherwise hide a missing one.
- .github/workflows/release.yml can't run here, so it's read, to prove each check is there and comes before anything is made.

What this can't prove: that GitHub will do what the workflow asks, or that VirusTotal answers the way the made-up answers here are written
(from its API's documentation). The first real run is what proves those.

-OnlyNewFunctions runs only the part about tools/check-new-functions.ps1. tests.yml runs that on Ubuntu, the machine the release runs that
check on, so that its first real run there isn't a release.
#>
param([switch]$OnlyNewFunctions)

$ErrorActionPreference = 'Stop'

$repository = Split-Path -Parent $PSScriptRoot
$powershell = (Get-Process -Id $PID).Path
$temporary = if ($env:RUNNER_TEMP) { $env:RUNNER_TEMP } else { [System.IO.Path]::GetTempPath() }
$work = Join-Path $temporary 'avp-release-test'
$script:failures = 0
$script:passes = 0

function Check([bool]$passed, [string]$what)
{
    if ($passed)
    {
        $script:passes++
    }
    else
    {
        $script:failures++
        Write-Host "FAILED: $what"
    }
}

function Run-Script([string]$name, [string[]]$arguments)
{
    # Each script ends with exit, so it gets a process of its own. Older PowerShell turns anything a program writes to its error stream into a
    # stopping error while this is set to Stop, and what the script says is what's being tested.
    $file = Join-Path $repository "tools/$name"
    $ErrorActionPreference = 'Continue'
    $output = & $powershell -NoProfile -ExecutionPolicy Bypass -File $file @arguments 2>&1 | ForEach-Object { "$_" }
    $code = $LASTEXITCODE
    $ErrorActionPreference = 'Stop'
    return [pscustomobject]@{ Code = $code; Text = ($output -join "`n") }
}

function Expect-Refused([string]$name, [string[]]$arguments, [string]$reason, [string]$what)
{
    $result = Run-Script $name $arguments
    $refusal = @($result.Text -split "`n" | Where-Object { $_.StartsWith('REFUSED: ') })
    Check ($result.Code -ne 0 -and $refusal.Count -eq 1 -and $refusal[0].Contains($reason)) "$what. It said: $($result.Text)"
}

function Clear-Work
{
    $script:ownGameFolders = $false
    if (Test-Path -LiteralPath $work) { Remove-Item -Recurse -Force -LiteralPath $work }
    New-Item -ItemType Directory -Force $work | Out-Null
}

function Write-File([string]$path, [string]$text)
{
    New-Item -ItemType Directory -Force (Split-Path -Parent $path) | Out-Null
    [System.IO.File]::WriteAllText($path, $text)
}

# the same, for bytes that are not text at all
function Write-Bytes([string]$path, [byte[]]$bytes)
{
    New-Item -ItemType Directory -Force (Split-Path -Parent $path) | Out-Null
    [System.IO.File]::WriteAllBytes($path, $bytes)
}

# --- tools/game-folders.txt of a made-up repository. The three checks that read the game's code as text (check-hudson-asleep, check-online-play, check-new-functions)
# take their folders from that file and REFUSE without it, so every made-up repository for them has one. By default it lists the folders of 3dc, win32, posix and avpx that hold a
# code file here (the made-up repositories of the rows written before the folder move name their files under 3dc, and the move rewrote those names to folders under avpx;
# posix is read by check-new-functions only), and a small file in 3dc is added when none does,
# so that "none of it is here" is still a repository with a game in it. A row of the folder move gives its own folders with -ForAll (read by all three), and then nothing writes
# the list again.
$script:ownGameFolders = $false

function Test-FolderHoldsCode([string]$folder)
{
    $path = Join-Path $work $folder
    return ((Test-Path -LiteralPath $path -PathType Container) -and @(Get-ChildItem -LiteralPath $path -Recurse -File | Where-Object { $_.Extension -match '^\.(c|cc|cpp|cxx|h|hpp|inl)$' }).Count -gt 0)
}

function Write-GameFoldersFile([string[]]$ForAll = @())
{
    $lines = @('# the game''s folders, for a made-up repository')

    if ($ForAll.Count -gt 0)
    {
        $script:ownGameFolders = $true
        foreach ($folder in $ForAll) { $lines += "$folder`thudson-asleep online-play new-functions" }
    }
    else
    {
        $there = @('3dc', 'win32', 'posix', 'avpx' | Where-Object { Test-FolderHoldsCode $_ })

        if ($there.Count -eq 0)
        {
            Write-File (Join-Path $work '3dc/filler.cpp') "int Filler()`n{`n`treturn 0;`n}`n"
            $there = @('3dc')
        }

        foreach ($folder in ($there | Sort-Object { $_ })) { $lines += "$folder`t$(if ($folder -ceq 'posix') { 'new-functions' } else { 'hudson-asleep online-play new-functions' })" }
    }

    Write-Bytes (Join-Path $work 'tools/game-folders.txt') ([System.Text.Encoding]::ASCII.GetBytes(($lines -join "`n") + "`n"))
}

# --- As GitHub really runs a step. It starts PowerShell with a file holding the step's words, then one more line of its own, which exits with whatever the last
# program left behind. So a script that only ends, with a refused program before it, reads as a failure, and the other way round. Running them with -File, as
# everything above does, hides that. This one has a program fail first, so only a script that says what it means can pass.
$stepFile = Join-Path $temporary 'avp-release-step.ps1'
function Run-AsAStep([string]$name, [string[]]$arguments)
{
    $words = @($arguments | ForEach-Object { if ($_.StartsWith('-')) { $_ } else { "'$_'" } }) -join ' '

    @(
        '$ErrorActionPreference = ''stop''',
        "& '$powershell' -NoProfile -Command 'exit 3'",
        "& '$(Join-Path $repository "tools/$name")' $words",
        'if ((Test-Path -LiteralPath variable:\LASTEXITCODE)) { exit $LASTEXITCODE }'
    ) | Set-Content -Encoding Ascii -LiteralPath $stepFile

    $ErrorActionPreference = 'Continue'
    & $powershell -NoProfile -NonInteractive -ExecutionPolicy Bypass -Command ". '$stepFile'" *> $null
    $code = $LASTEXITCODE
    $ErrorActionPreference = 'Stop'
    return $code
}

# --- A new function the game doesn't use. This check reads history, so each row is a real git repository: a small game with one commit behind it, and the row's
# files added on top. Nothing here builds, so the code in the rows only has to look like code.
$gitQuietly = @('-C', $work, '-c', 'user.name=test', '-c', 'user.email=test@example.invalid', '-c', 'core.autocrlf=false', '-c', 'core.safecrlf=false')
$lonely = "void Lonely(int x)`n{`n}`n"

function Game-With([string]$line)
{
    return "void Stock_NothingCallsThis()`n{`n}`n`nvoid Stock_Used()`n{`n}`n`nint main()`n{`n`tStock_Used();`n`t$line`n}`n"
}

function Commit-Work
{
    if (-not $script:ownGameFolders) { Write-GameFoldersFile }

    & git @gitQuietly add -A
    & git @gitQuietly commit -q --allow-empty -m 'a change'
}

function Make-GameWithFiles([hashtable]$files)
{
    Clear-Work
    & git -C $work init -q
    Write-File (Join-Path $work 'avpx/renderer/shared/game.cpp') (Game-With '')
    Commit-Work
    $script:firstCommit = & git -C $work rev-parse HEAD

    foreach ($path in $files.Keys)
    {
        Write-File (Join-Path $work $path) $files[$path]
    }

    Commit-Work
}

function New-Functions-Arguments { return @('-Repository', $work, '-Since', $script:firstCommit) }

# Each way a function can be written has to be seen, and each way a name can show up without being a use mustn't count as one
$notUsedRows = @(
    @{ What = 'a function nothing calls'; At = 'avpx/renderer/shared/new.cpp:1'; Files = @{ 'avpx/renderer/shared/new.cpp' = $lonely } },
    @{ What = 'one that is only declared as well'; At = 'avpx/renderer/shared/new.cpp:1'; Files = @{ 'avpx/renderer/shared/new.cpp' = $lonely; 'avpx/renderer/shared/new.h' = "extern void Lonely(int x);`nstatic void Lonely(int x);`n" } },
    @{ What = 'one only comments mention'; At = 'avpx/renderer/shared/new.cpp:1'; Files = @{ 'avpx/renderer/shared/new.cpp' = $lonely; 'avpx/renderer/shared/other.cpp' = "// Lonely(1);`n/* Lonely(1); */`n * Lonely(1);`n" } },
    @{ What = 'one only a comment after some code mentions'; At = 'avpx/renderer/shared/new.cpp:1'; Files = @{ 'avpx/renderer/shared/new.cpp' = $lonely; 'avpx/renderer/shared/game.cpp' = (Game-With 'Stock_Used(); // Lonely(1) was here') } },
    @{ What = 'one only a comment inside a line mentions'; At = 'avpx/renderer/shared/new.cpp:1'; Files = @{ 'avpx/renderer/shared/new.cpp' = $lonely; 'avpx/renderer/shared/game.cpp' = (Game-With 'Stock_Used(/* Lonely(1) */);') } },
    @{ What = 'one only a string mentions'; At = 'avpx/renderer/shared/new.cpp:1'; Files = @{ 'avpx/renderer/shared/new.cpp' = $lonely; 'avpx/renderer/shared/game.cpp' = (Game-With 'Log("Lonely(1)");') } },
    @{ What = 'one only a test calls'; At = 'avpx/renderer/shared/new.cpp:1'; Files = @{ 'avpx/renderer/shared/new.cpp' = $lonely; 'tests/new_test.cpp' = "int main()`n{`n`tLonely(1);`n}`n" } },
    @{ What = 'one the Linux game defines (posix) that nothing calls'; At = 'avpx/platform/linux/new.cpp:1'; Files = @{ 'avpx/platform/linux/new.cpp' = $lonely } },
    @{ What = 'one the Linux game defines (posix) that only a test of it calls'; At = 'avpx/platform/linux/new.cpp:1'; Files = @{ 'avpx/platform/linux/new.cpp' = $lonely; 'tests/linux/new_test.cpp' = "int main()`n{`n`tLonely(1);`n}`n" } },
    @{ What = 'one a longer name has inside it'; At = 'avpx/renderer/shared/new.cpp:1'; Files = @{ 'avpx/renderer/shared/new.cpp' = $lonely; 'avpx/renderer/shared/game.cpp' = (Game-With 'LonelyPlanet(1);') } },
    @{ What = 'one called with other capitals'; At = 'avpx/renderer/shared/new.cpp:1'; Files = @{ 'avpx/renderer/shared/new.cpp' = $lonely; 'avpx/renderer/shared/game.cpp' = (Game-With 'lonely(1);') } },
    @{ What = 'a static one in a header'; At = 'avpx/renderer/shared/new.h:1'; Files = @{ 'avpx/renderer/shared/new.h' = "static int Lonely(int x)`n{`n`treturn x;`n}`n" } },
    @{ What = 'an inline one on one line'; At = 'avpx/renderer/shared/new.h:1'; Files = @{ 'avpx/renderer/shared/new.h' = "inline int Lonely(int x) { return x; }`n" } },
    @{ What = 'one with its brace on its first line'; At = 'avpx/renderer/shared/new.cpp:1'; Files = @{ 'avpx/renderer/shared/new.cpp' = "void Lonely(int x) {`n}`n" } },
    @{ What = 'one with a comment after its first line'; At = 'avpx/renderer/shared/new.cpp:1'; Files = @{ 'avpx/renderer/shared/new.cpp' = "void Lonely(int x) // why it is here`n{`n}`n" } },
    @{ What = 'one with its arguments on many lines'; At = 'avpx/renderer/shared/new.cpp:1'; Files = @{ 'avpx/renderer/shared/new.cpp' = "void Lonely(`n`tint x,`n`tint y)`n{`n}`n" } },
    @{ What = 'one belonging to a class'; At = 'avpx/renderer/shared/new.cpp:1'; Files = @{ 'avpx/renderer/shared/new.cpp' = "void Thing::Lonely(int x)`n{`n}`n" } },
    @{ What = 'one in a nameless namespace'; At = 'avpx/renderer/shared/new.cpp:3'; Files = @{ 'avpx/renderer/shared/new.cpp' = "namespace`n{`nvoid Lonely(int x)`n{`n}`n}`n" } },
    @{ What = 'one in a namespace opened on the same line'; At = 'avpx/renderer/shared/new.cpp:2'; Files = @{ 'avpx/renderer/shared/new.cpp' = "namespace Stuff {`nvoid Lonely(int x)`n{`n}`n}`n" } },
    @{ What = 'one inside extern "C"'; At = 'avpx/renderer/shared/new.cpp:2'; Files = @{ 'avpx/renderer/shared/new.cpp' = "extern `"C`" {`nvoid Lonely(int x)`n{`n}`n}`n" } },
    @{ What = 'one written indented in a namespace'; At = 'avpx/renderer/shared/new.cpp:3'; Files = @{ 'avpx/renderer/shared/new.cpp' = "namespace Stuff`n{`n`tvoid Lonely(int x)`n`t{`n`t}`n}`n" } },
    @{ What = 'an inline one written indented in a header''s namespace'; At = 'avpx/renderer/shared/new.h:3'; Files = @{ 'avpx/renderer/shared/new.h' = "namespace Stuff`n{`n    inline int Lonely(int x)`n    {`n        return x;`n    }`n}`n" } },
    @{ What = 'one below an #if with a brace on each side'; At = 'avpx/renderer/shared/new.cpp:8'; Files = @{ 'avpx/renderer/shared/new.cpp' = "#if ONE`nvoid Other(int a) {`n#else`nvoid Other(int a, int b) {`n#endif`n}`n`nvoid Lonely(int x)`n{`n}`n"; 'avpx/renderer/shared/game.cpp' = (Game-With 'Other(1);') } }
)

foreach ($row in $notUsedRows)
{
    Make-GameWithFiles $row.Files
    Expect-Refused 'check-new-functions.ps1' (New-Functions-Arguments) "nothing in the game uses these new functions: Lonely ($($row.At))" "$($row.What) is refused"
}

Make-GameWithFiles @{ 'avpx/renderer/shared/new.cpp' = "$lonely`nvoid AlsoLonely()`n{`n}`n" }
Expect-Refused 'check-new-functions.ps1' (New-Functions-Arguments) 'Lonely (avpx/renderer/shared/new.cpp:1), AlsoLonely (avpx/renderer/shared/new.cpp:5)' 'every unused one is named, not only the first'

# A document in the game's folders is no user of a function, however much its line looks like a call: the folders of the move hold a README.md each, and any text file
# there could be written to look like one. Only code files count, the endings the check judges.
foreach ($document in @('3dc/README.md', '3dc/notes.txt', 'avpx/platform/linux/README.md', '3dc/AvP.rc', '3dc/readme.md'))
{
    Make-GameWithFiles @{ '3dc/new.cpp' = $lonely; $document = "`tLonely(1);`n" }
    Expect-Refused 'check-new-functions.ps1' (New-Functions-Arguments) 'nothing in the game uses these new functions: Lonely (3dc/new.cpp:1)' "a line that looks like a call in $document is no use"
}

Make-GameWithFiles @{ '3dc/new.cpp' = $lonely; '3dc/README.md' = "`tLonely(1);`n"; '3dc/user.inl' = "`tLonely(1);`n" }
$result = Run-Script 'check-new-functions.ps1' (New-Functions-Arguments)
Check ($result.Code -eq 0 -and $result.Text.Contains('The game uses all 1 functions')) "a code file of any judged ending (.inl) is a user, with a README.md beside it. It said: $($result.Text)"

# The lines of a /* */ comment are not code. Prose such as "A package passes all five (its code is complete" was read as a function named five: found on the real tree, where a line of
# a markdown file in the game's folders ("four or five polygons meet") had been vouching for it as a user, until only code files could.
Make-GameWithFiles @{ '3dc/new.cpp' = "/*`n`tA package passes all five (its code is complete).`n*/`n`nvoid Lonely(int x)`n{`n}`n"; 'avpx/renderer/shared/game.cpp' = (Game-With 'Lonely(1);') }
$result = Run-Script 'check-new-functions.ps1' (New-Functions-Arguments)
Check ($result.Code -eq 0 -and $result.Text.Contains('The game uses all 1 functions')) "prose in a block comment is not a function (only Lonely is new, and the game calls it). It said: $($result.Text)"
Make-GameWithFiles @{ '3dc/new.cpp' = "/*`n`tA package passes all five (its code is complete).`n*/`n`nvoid Lonely(int x)`n{`n}`n" }
Expect-Refused 'check-new-functions.ps1' (New-Functions-Arguments) 'nothing in the game uses these new functions: Lonely (3dc/new.cpp:5)' 'a function after a block comment is still found, at its own line'
Make-GameWithFiles @{ '3dc/new.cpp' = "/* A one line comment, five (not a function) */`nvoid Lonely(int x)`n{`n}`n" }
Expect-Refused 'check-new-functions.ps1' (New-Functions-Arguments) 'nothing in the game uses these new functions: Lonely (3dc/new.cpp:2)' 'and a one line block comment before a function changes nothing'

$usedRows = @(
    @{ What = 'a function the game calls'; Files = @{ 'avpx/renderer/shared/new.cpp' = $lonely; 'avpx/renderer/shared/game.cpp' = (Game-With 'Lonely(1);') } },
    @{ What = 'one a return uses'; Files = @{ 'avpx/renderer/shared/new.cpp' = $lonely; 'avpx/renderer/shared/game.cpp' = (Game-With 'return Lonely(1);') } },
    @{ What = 'one an else uses'; Files = @{ 'avpx/renderer/shared/new.cpp' = $lonely; 'avpx/renderer/shared/game.cpp' = (Game-With 'else Lonely(1);') } },
    @{ What = 'one whose result goes through a pointer'; Files = @{ 'avpx/renderer/shared/new.cpp' = $lonely; 'avpx/renderer/shared/game.cpp' = (Game-With '*setting = Lonely(1);') } },
    @{ What = 'one handed over as a pointer'; Files = @{ 'avpx/renderer/shared/new.cpp' = $lonely; 'avpx/renderer/shared/game.cpp' = (Game-With 'Register(Lonely);') } },
    @{ What = 'one called from win32'; Files = @{ 'avpx/renderer/shared/new.cpp' = $lonely; 'avpx/renderer/direct3d9/other.cpp' = "int x = Lonely(1);`n" } },
    @{ What = 'one called from posix, the Linux game'; Files = @{ 'avpx/renderer/shared/new.cpp' = $lonely; 'avpx/platform/linux/other.cpp' = "int x = Lonely(1);`n" } },
    @{ What = 'one defined in posix that the game calls'; Files = @{ 'avpx/platform/linux/new.cpp' = $lonely; 'avpx/renderer/shared/game.cpp' = (Game-With 'Lonely(1);') } },
    @{ What = 'one called from a line with a comment too'; Files = @{ 'avpx/renderer/shared/new.cpp' = $lonely; 'avpx/renderer/shared/game.cpp' = (Game-With 'Lonely(1); // Lonely again') } },
    @{ What = 'a function moved to another file, still called'; Files = @{ 'avpx/renderer/shared/new.cpp' = "void Stock_Used()`n{`n}`n"; 'avpx/renderer/shared/game.cpp' = "int main()`n{`n`tStock_Used();`n}`n" } },
    @{ What = 'a declaration with no body yet'; Files = @{ 'avpx/renderer/shared/new.h' = "void Later(int x);`n" } },
    @{ What = 'a variable set by a call'; Files = @{ 'avpx/renderer/shared/new.cpp' = "int table = Make(1);`n" } },
    @{ What = 'a declaration written indented in a namespace'; Files = @{ 'avpx/renderer/shared/new.h' = "namespace Stuff`n{`n`tvoid Later(int x);`n}`n" } },
    @{ What = 'a variable set by a call, written indented in a namespace'; Files = @{ 'avpx/renderer/shared/new.cpp' = "namespace Stuff`n{`n`tint table = Make(1);`n}`n" } },
    @{ What = 'a destructor, which is not called by name'; Files = @{ 'avpx/renderer/shared/new.cpp' = "Thing::~Thing()`n{`n}`n" } },
    @{ What = 'a note that only looks like code'; Files = @{ 'avpx/renderer/shared/new.cpp' = $lonely; 'avpx/renderer/shared/game.cpp' = (Game-With 'Lonely(1);'); 'avpx/renderer/shared/notes.txt' = "void Looks_Like_Code()`n{`n}`n" } },
    @{ What = 'a function in a test'; Files = @{ 'tests/new_test.cpp' = $lonely } },
    @{ What = 'a function in a tool'; Files = @{ 'tools/new.cpp' = $lonely } },
    @{ What = 'a function in someone else''s library'; Files = @{ 'dependencies/lib/lib.cpp' = $lonely } },
    @{ What = 'a change that adds no function'; Files = @{ 'avpx/renderer/shared/game.cpp' = (Game-With 'Stock_Used();') } },
    @{ What = 'a commit changing nothing'; Files = @{ } }
)

foreach ($row in $usedRows)
{
    Make-GameWithFiles $row.Files
    $result = Run-Script 'check-new-functions.ps1' (New-Functions-Arguments)
    Check ($result.Code -eq 0 -and $result.Text.Contains('The game uses all')) "$($row.What) passes. It said: $($result.Text)"
}

Make-GameWithFiles @{ 'avpx/renderer/shared/new.cpp' = $lonely; 'avpx/renderer/shared/game.cpp' = (Game-With 'Lonely(1);') }
$result = Run-Script 'check-new-functions.ps1' (New-Functions-Arguments)
Check ($result.Text.Contains('The game uses all 1 functions')) "the one new function is counted, so a pass means something was looked at. It said: $($result.Text)"

# --- Files that moved (the folder move of 2026-12): tools/moved-files.tsv says where each moved code file was at the fixed commit, so a function that only moved
# with its file is not a new function. Without the list every function of every moved file is new, and the release's first job refuses the whole game.
# The list is input to a gate and can only make it more lenient, so it is read as bytes and each line has to PROVE it is a move: a line that is not what it
# should be REFUSES the check, and none is skipped.
function Make-MovedGame($list, [string]$moreInTheMovedFile, [byte[]]$listBytes = $null)
{
    Clear-Work
    & git -C $work init -q
    Write-File (Join-Path $work '3dc/game.cpp') (Game-With '')
    Write-File (Join-Path $work '3dc/old.cpp') "void Old(int x)`n{`n}`n"
    Commit-Work
    $script:firstCommit = & git -C $work rev-parse HEAD
    & git @gitQuietly mv 3dc/old.cpp 3dc/moved_old.cpp
    Write-File (Join-Path $work '3dc/moved_old.cpp') ("void Old(int x)`n{`n}`n" + $moreInTheMovedFile)

    if ($null -ne $listBytes) { Write-Bytes (Join-Path $work 'tools/moved-files.tsv') $listBytes }
    elseif ($null -ne $list) { Write-File (Join-Path $work 'tools/moved-files.tsv') $list }

    Commit-Work
}

# A repository made by hand for the cases about WHAT a line is allowed to point at: the first commit, then whatever the case does, then the second commit
function Start-MovedRepo([hashtable]$files)
{
    Clear-Work
    & git -C $work init -q
    foreach ($path in $files.Keys) { Write-File (Join-Path $work $path) $files[$path] }
    Commit-Work
    $script:firstCommit = & git -C $work rev-parse HEAD
}

function Finish-MovedRepo($list)
{
    if ($null -ne $list) { Write-File (Join-Path $work 'tools/moved-files.tsv') $list }
    Commit-Work
}

$goodList = "old`tnew`n3dc/old.cpp`t3dc/moved_old.cpp`n"
Make-MovedGame $goodList ''
$result = Run-Script 'check-new-functions.ps1' (New-Functions-Arguments)
Check ($result.Code -eq 0 -and $result.Text.Contains('The game uses all 0 functions') -and $result.Text.Contains('Read 1 moved files from tools/moved-files.tsv')) "a function that only moved with its file, named in tools/moved-files.tsv, is not new, and the check says how many moves it read. It said: $($result.Text)"
Make-MovedGame "3dc/old.cpp`t3dc/moved_old.cpp`n" ''
$result = Run-Script 'check-new-functions.ps1' (New-Functions-Arguments)
Check ($result.Code -eq 0 -and $result.Text.Contains('The game uses all 0 functions')) "a list with no header line is read the same. It said: $($result.Text)"
Make-MovedGame "old`tnew`n" ''
Expect-Refused 'check-new-functions.ps1' (New-Functions-Arguments) 'Old (3dc/moved_old.cpp:1)' 'a list with a header and no line moves nothing: the functions are new, and refused'
Make-MovedGame $null ''
Expect-Refused 'check-new-functions.ps1' (New-Functions-Arguments) 'Old (3dc/moved_old.cpp:1)' 'the same move with NO list file: its functions are new, and refused'
Make-MovedGame $goodList "`nvoid Fresh()`n{`n}`n"
Expect-Refused 'check-new-functions.ps1' (New-Functions-Arguments) 'uses these new functions: Fresh (3dc/moved_old.cpp:5)' 'a function added to a moved file is new, and refused, and the moved one is not named'

# a file moved from one game folder into another, and a true chain of moves, are moves
Clear-Work
& git -C $work init -q
Write-File (Join-Path $work '3dc/game.cpp') (Game-With '')
Write-File (Join-Path $work 'win32/old.cpp') "void Old(int x)`n{`n}`n"
Commit-Work
$script:firstCommit = & git -C $work rev-parse HEAD
& git @gitQuietly mv win32/old.cpp 3dc/from_win32.cpp
Write-File (Join-Path $work 'tools/moved-files.tsv') "old`tnew`nwin32/old.cpp`t3dc/from_win32.cpp`n"
Commit-Work
$result = Run-Script 'check-new-functions.ps1' (New-Functions-Arguments)
Check ($result.Code -eq 0 -and $result.Text.Contains('The game uses all 0 functions')) "a file moved from win32 into 3dc is a move. It said: $($result.Text)"

Start-MovedRepo @{ '3dc/game.cpp' = (Game-With ''); '3dc/a.cpp' = "void FnA()`n{`n}`n"; '3dc/b.cpp' = "void FnB()`n{`n}`n" }
& git @gitQuietly mv 3dc/b.cpp 3dc/c.cpp
& git @gitQuietly mv 3dc/a.cpp 3dc/b.cpp
Finish-MovedRepo "old`tnew`n3dc/b.cpp`t3dc/c.cpp`n3dc/a.cpp`t3dc/b.cpp`n"
$result = Run-Script 'check-new-functions.ps1' (New-Functions-Arguments)
Check ($result.Code -eq 0 -and $result.Text.Contains('The game uses all 0 functions')) "a true chain (a to b, b to c, the files really renamed) is a move. It said: $($result.Text)"

# a changed file that did NOT move is still compared at its own path while a list is there
Start-MovedRepo @{ '3dc/game.cpp' = (Game-With ''); '3dc/old.cpp' = "void Old(int x)`n{`n}`n"; '3dc/stays.cpp' = "void Stay()`n{`n}`n" }
& git @gitQuietly mv 3dc/old.cpp 3dc/moved_old.cpp
Write-File (Join-Path $work '3dc/stays.cpp') "void Stay()`n{`n}`n`nvoid Helper()`n{`n}`n"
Finish-MovedRepo $goodList
Expect-Refused 'check-new-functions.ps1' (New-Functions-Arguments) 'uses these new functions: Helper (3dc/stays.cpp:5)' 'a file that did not move is still compared at its own path'

# THE REAL MOVE'S CASE: the old folder is no longer a game folder, the new one is. tools/game-folders.txt says which, in the same commit as the move.
Start-MovedRepo @{ '3dc/game.cpp' = (Game-With ''); '3dc/old.cpp' = "void Old(int x)`n{`n}`n" }
New-Item -ItemType Directory -Force (Join-Path $work 'engine') | Out-Null
& git @gitQuietly mv 3dc/old.cpp engine/moved_old.cpp
Write-GameFoldersFile
Finish-MovedRepo "old`tnew`n3dc/old.cpp`tengine/moved_old.cpp`n"
Expect-Refused 'check-new-functions.ps1' (New-Functions-Arguments) "names the new path 'engine/moved_old.cpp', which is not in the game's folders" 'with the game folders as they were, the new folder is refused: nobody would read it'
Write-GameFoldersFile -ForAll @('3dc', 'engine')
Commit-Work
$result = Run-Script 'check-new-functions.ps1' (New-Functions-Arguments)
Check ($result.Code -eq 0 -and $result.Text.Contains('The game uses all 0 functions')) "a file moved out of 3dc into a folder that is a game folder only now is a move. It said: $($result.Text)"
Write-File (Join-Path $work 'engine/moved_old.cpp') "void Old(int x)`n{`n}`n`nvoid Fresh()`n{`n}`n"
Commit-Work
Expect-Refused 'check-new-functions.ps1' (New-Functions-Arguments) 'uses these new functions: Fresh (engine/moved_old.cpp:5)' 'and a function added to it there is refused'

# a game folder may be a path of several folders (the real move puts the game's code under avpx), and 'avpx/engine' is not 'avpx/engine2'
Start-MovedRepo @{ '3dc/game.cpp' = (Game-With ''); '3dc/old.cpp' = "void Old(int x)`n{`n}`n"; 'avpx/engine2/other.cpp' = "void Other(int x)`n{`n}`n" }
New-Item -ItemType Directory -Force (Join-Path $work 'avpx/engine') | Out-Null
& git @gitQuietly mv 3dc/old.cpp avpx/engine/moved_old.cpp
Write-GameFoldersFile -ForAll @('3dc', 'avpx/engine2')
Finish-MovedRepo "old`tnew`n3dc/old.cpp`tavpx/engine/moved_old.cpp`n"
Expect-Refused 'check-new-functions.ps1' (New-Functions-Arguments) "names the new path 'avpx/engine/moved_old.cpp', which is not in the game's folders" "a folder that only starts with the same letters ('avpx/engine2') is not the game folder"
Write-GameFoldersFile -ForAll @('3dc', 'avpx/engine')
Commit-Work
$result = Run-Script 'check-new-functions.ps1' (New-Functions-Arguments)
Check ($result.Code -eq 0 -and $result.Text.Contains('The game uses all 0 functions')) "a file moved into avpx/engine, a folder named by its path, is a move. It said: $($result.Text)"

# a list that still names the folders the code has left REFUSES: reading no code at all would pass
Start-MovedRepo @{ '3dc/game.cpp' = (Game-With ''); '3dc/old.cpp' = "void Old(int x)`n{`n}`n" }
New-Item -ItemType Directory -Force (Join-Path $work 'engine') | Out-Null
& git @gitQuietly mv 3dc/game.cpp engine/game.cpp
& git @gitQuietly mv 3dc/old.cpp engine/moved_old.cpp
Write-GameFoldersFile -ForAll @('3dc')
Finish-MovedRepo "old`tnew`n3dc/old.cpp`tengine/moved_old.cpp`n"
Expect-Refused 'check-new-functions.ps1' (New-Functions-Arguments) "names '3dc' for new-functions, and it isn't in this commit" 'a list that still names the folder the code has left refuses, it does not read nothing and pass'

# THE REVIEW'S CASES (PR #479): each line has to prove it is a move. The borrowing rows are refused for their own reasons, and without the list the same
# function is refused as new.
$borrowed = "int Borrowed(char *anything, int at_all)`n{`n`treturn 42;`n}`n"
$helper = "void Borrowed(int x)`n{`n}`n"
Start-MovedRepo @{ '3dc/game.cpp' = (Game-With ''); 'tests/helper.cpp' = $helper; 'docs/notes.md' = "Borrowed is here`n"; 'README.md' = "Borrowed`n" }
Write-File (Join-Path $work '3dc/evil.cpp') $borrowed
Commit-Work
Expect-Refused 'check-new-functions.ps1' (New-Functions-Arguments) 'Borrowed (3dc/evil.cpp:1)' 'with no list, a new function that has the name of a function of the old commit is refused'
foreach ($case in @(
    @{ What = 'a test file as the old path'; Old = 'tests/helper.cpp'; Reason = "names the old path 'tests/helper.cpp', which was not in the game's folders" },
    @{ What = 'a text file as the old path'; Old = 'docs/notes.md'; Reason = "names 'docs/notes.md', which isn't a code file" },
    @{ What = 'README.md as the old path'; Old = 'README.md'; Reason = "names 'README.md', which isn't a code file" } ))
{
    Write-File (Join-Path $work 'tools/moved-files.tsv') "old`tnew`n$($case.Old)`t3dc/evil.cpp`n"
    Commit-Work
    Expect-Refused 'check-new-functions.ps1' (New-Functions-Arguments) $case.Reason "$($case.What) in tools/moved-files.tsv is refused, not believed"
}

Start-MovedRepo @{ '3dc/game.cpp' = (Game-With ''); '3dc/old.cpp' = "void Old(int x)`n{`n}`n"; '3dc/a.cpp' = "void NameA()`n{`n}`n"; '3dc/b.cpp' = "void NameB()`n{`n}`n" }
Write-File (Join-Path $work '3dc/extra.cpp') "void Old(int x)`n{`n}`n"
Finish-MovedRepo "old`tnew`n3dc/old.cpp`t3dc/extra.cpp`n"
Expect-Refused 'check-new-functions.ps1' (New-Functions-Arguments) "names the old path '3dc/old.cpp', which is still in this commit and no line moves a file onto it" 'a line whose old file is still there is refused'
Write-File (Join-Path $work 'tools/moved-files.tsv') "old`tnew`n3dc/a.cpp`t3dc/b.cpp`n"
Commit-Work
Expect-Refused 'check-new-functions.ps1' (New-Functions-Arguments) "which is still in this commit and no line moves a file onto it" 'a line from a file that is still there to a file that was already there is refused (the old path first)'
Write-File (Join-Path $work 'tools/moved-files.tsv') "old`tnew`n3dc/old.cpp`t3dc/b.cpp`n"
& git @gitQuietly rm -q -f 3dc/old.cpp
Commit-Work
Expect-Refused 'check-new-functions.ps1' (New-Functions-Arguments) "names the new path '3dc/b.cpp', which was already in the old commit" 'a line whose new file was already there, and is not moved away, is refused'
Write-File (Join-Path $work 'tools/moved-files.tsv') "old`tnew`n3dc/old.cpp`ttools/thing.cpp`n"
Commit-Work
Expect-Refused 'check-new-functions.ps1' (New-Functions-Arguments) "names the new path 'tools/thing.cpp', which is not in the game's folders" 'a line whose new file is outside the game is refused, not passed over in silence'

# capital letters: git and Linux tell 3dc/Moved_Old.cpp from 3dc/moved_old.cpp, so this check does (the tree is made in git's index: a Windows folder can't hold both)
Start-MovedRepo @{ '3dc/game.cpp' = (Game-With ''); '3dc/old.cpp' = "void Old(int x)`n{`n}`n`nvoid Twin()`n{`n}`n" }
& git @gitQuietly mv 3dc/old.cpp 3dc/moved_old.cpp
Write-File (Join-Path $work '3dc/moved_old.cpp') "void Old(int x)`n{`n}`n"
Write-File (Join-Path $work 'tools/moved-files.tsv') "old`tnew`n3dc/old.cpp`t3dc/moved_old.cpp`n"
& git @gitQuietly add -A
$blob = "void Twin()`n{`n}`n" | & git -C $work hash-object -w --stdin
& git @gitQuietly update-index --add --cacheinfo "100644,$blob,3dc/Moved_Old.cpp"
& git @gitQuietly commit -q -m 'a file that differs from a moved one only in capitals'
Expect-Refused 'check-new-functions.ps1' (New-Functions-Arguments) 'Twin (3dc/Moved_Old.cpp:1)' 'a file that differs from a moved one only in capitals is not that file'
Make-MovedGame "old`tnew`n3dc/old.cpp`t3dc/moved_old.cpp`n3dc/Old.cpp`t3dc/other.cpp`n" ''
Expect-Refused 'check-new-functions.ps1' (New-Functions-Arguments) "two paths that differ only in capitals" 'a list in which two paths differ only in capitals is refused'

# the list's BYTES: what the check obeys is what a reader of the pull request sees
$goodBytes = [System.Text.Encoding]::ASCII.GetBytes($goodList)
foreach ($case in @(
    @{ What = 'a list in UTF-16 with its byte-order mark'; Bytes = ([System.Text.Encoding]::Unicode.GetPreamble() + [System.Text.Encoding]::Unicode.GetBytes($goodList)); Reason = 'tools/moved-files.tsv byte 1 is 0xFF' },
    @{ What = 'a list in UTF-8 with a byte-order mark'; Bytes = ([byte[]](0xEF, 0xBB, 0xBF) + $goodBytes); Reason = 'tools/moved-files.tsv byte 1 is 0xEF' },
    @{ What = 'a list with Windows line ends'; Bytes = [System.Text.Encoding]::ASCII.GetBytes($goodList.Replace("`n", "`r`n")); Reason = 'is 0x0D, not a letter' },
    @{ What = 'a list with a lone carriage return for a line end'; Bytes = [System.Text.Encoding]::ASCII.GetBytes($goodList.Replace("`n", "`r")); Reason = 'is 0x0D, not a letter' },
    @{ What = 'a list with a space in it'; Bytes = [System.Text.Encoding]::ASCII.GetBytes("old`tnew`n3dc/old.cpp `t3dc/moved_old.cpp`n"); Reason = 'is 0x20, not a letter' },
    @{ What = 'a list with a letter from outside plain ASCII'; Bytes = ([System.Text.Encoding]::ASCII.GetBytes("old`tnew`n3dc/old.cpp`t3dc/moved_") + [byte[]](0xC3, 0xA3) + [System.Text.Encoding]::ASCII.GetBytes("old.cpp`n")); Reason = 'is 0xC3, not a letter' },
    @{ What = 'a list that does not end with a line feed'; Bytes = [System.Text.Encoding]::ASCII.GetBytes($goodList.TrimEnd("`n")); Reason = 'does not end with a line feed' } ))
{
    Make-MovedGame $null '' $case.Bytes
    Expect-Refused 'check-new-functions.ps1' (New-Functions-Arguments) $case.Reason "$($case.What) is refused, never read as something else"
}

# a name git has to write in quotes (a letter outside plain ASCII) would drop a file out of this check without a word, so it is refused
Make-MovedGame $null ''
$quoted = 'n' + [char]0xE3 + 'o.cpp'
Write-File (Join-Path $work "3dc/$quoted") "void Lonely(int x)`n{`n}`n"
Commit-Work
Expect-Refused 'check-new-functions.ps1' (New-Functions-Arguments) 'in quotes, which means the name holds more than plain ASCII letters' 'a game file whose name git writes in quotes is refused, not left out'

# the 13 other lines that are not what a line should be
$badLists = @(
    @{ What = 'a line with no tab'; List = "old`tnew`n3dc/old.cpp`n"; Reason = "tools/moved-files.tsv line 2 isn't 'the old path, a tab, the new path'" },
    @{ What = 'a line with three columns'; List = "old`tnew`n3dc/old.cpp`t3dc/moved_old.cpp`textra`n"; Reason = "tools/moved-files.tsv line 2 isn't 'the old path, a tab, the new path'" },
    @{ What = 'a blank line'; List = "old`tnew`n`n3dc/old.cpp`t3dc/moved_old.cpp`n"; Reason = "tools/moved-files.tsv line 2 isn't 'the old path, a tab, the new path'" },
    @{ What = 'a new path from the root of the drive'; List = "old`tnew`n3dc/old.cpp`t/3dc/moved_old.cpp`n"; Reason = "tools/moved-files.tsv line 2 names '/3dc/moved_old.cpp', which isn't a plain path" },
    @{ What = 'a path with a drive'; List = "old`tnew`nC:/old.cpp`t3dc/moved_old.cpp`n"; Reason = 'is 0x3A, not a letter' },
    @{ What = 'a path that climbs out with ..'; List = "old`tnew`n3dc/../3dc/old.cpp`t3dc/moved_old.cpp`n"; Reason = "tools/moved-files.tsv line 2 names '3dc/../3dc/old.cpp', which isn't a plain path" },
    @{ What = 'a path with a backslash'; List = "old`tnew`n3dc\old.cpp`t3dc/moved_old.cpp`n"; Reason = 'is 0x5C, not a letter' },
    @{ What = 'a path with a part that starts with a dot'; List = "old`tnew`n3dc/old.cpp`t3dc/.moved_old.cpp`n"; Reason = "tools/moved-files.tsv line 2 names '3dc/.moved_old.cpp', which isn't a plain path" },
    @{ What = 'a file that did not move'; List = "old`tnew`n3dc/moved_old.cpp`t3dc/moved_old.cpp`n"; Reason = "as both the old and the new path: that file didn't move" },
    @{ What = 'a new path named twice'; List = "old`tnew`n3dc/old.cpp`t3dc/moved_old.cpp`n3dc/game.cpp`t3dc/moved_old.cpp`n"; Reason = 'a second time: a file moved from one place to one place' },
    @{ What = 'an old path named twice'; List = "old`tnew`n3dc/old.cpp`t3dc/moved_old.cpp`n3dc/old.cpp`t3dc/game.cpp`n"; Reason = 'a second time: a file moved from one place to one place' },
    @{ What = 'an old path the old commit has not got'; List = "old`tnew`n3dc/nothere.cpp`t3dc/moved_old.cpp`n"; Reason = "line 2 names the old path '3dc/nothere.cpp', and the old commit" },
    @{ What = 'a new path this commit has not got'; List = "old`tnew`n3dc/old.cpp`t3dc/nowhere.cpp`n"; Reason = "line 2 names the new path '3dc/nowhere.cpp', and this commit hasn't got it" }
)

foreach ($case in $badLists)
{
    Make-MovedGame $case.List ''
    Expect-Refused 'check-new-functions.ps1' (New-Functions-Arguments) $case.Reason "$($case.What) in tools/moved-files.tsv is refused, not skipped"
}

# --- tools/game-folders.txt: the folders (and single files) of the game's code, for the three checks that read it as text. The file is INPUT to them, and a list that can't
# be believed REFUSES the check: one that names the old folders after the code has moved reads nothing, and a check that reads nothing passes (a trial of the move on
# 2026-12-18 showed check-hudson-asleep.ps1 saying "None of Hudson is in this commit" and going green). Each way the list can be wrong is refused for its own reason, by each check.
$gfBytes = { param([string]$text) [System.Text.Encoding]::ASCII.GetBytes($text) }
$allThree = 'hudson-asleep online-play new-functions'

$listCases = @(
    @{ What = 'no list at all'; Bytes = $null; Reason = "tools/game-folders.txt isn't in this commit" },
    @{ What = 'an empty list'; Bytes = [byte[]]@(); Reason = 'tools/game-folders.txt is empty' },
    @{ What = 'a list in UTF-16 with its byte-order mark'; Bytes = ([System.Text.Encoding]::Unicode.GetPreamble() + [System.Text.Encoding]::Unicode.GetBytes("3dc`tnew-functions`n")); Reason = 'tools/game-folders.txt byte 1 is 0xFF' },
    @{ What = 'a list in UTF-8 with a byte-order mark'; Bytes = ([byte[]](0xEF, 0xBB, 0xBF) + (& $gfBytes "3dc`tnew-functions`n")); Reason = 'tools/game-folders.txt byte 1 is 0xEF' },
    @{ What = 'a list with Windows line ends'; Bytes = (& $gfBytes "3dc`tnew-functions`r`n"); Reason = 'is 0x0D, not plain ASCII' },
    @{ What = 'a list that does not end with a line feed'; Bytes = (& $gfBytes "3dc`tnew-functions"); Reason = 'does not end with a line feed' },
    @{ What = 'a list with a letter from outside plain ASCII'; Bytes = ((& $gfBytes "# a note ") + [byte[]](0xC3, 0xA3) + (& $gfBytes "`n3dc`tnew-functions`n")); Reason = 'is 0xC3, not plain ASCII' },
    @{ What = 'a line with no tab'; Bytes = (& $gfBytes "3dc new-functions`n"); Reason = "tools/game-folders.txt line 1 isn't 'a folder or a file, a tab, the names of the checks that read it'" },
    @{ What = 'a line with three columns'; Bytes = (& $gfBytes "3dc`tnew-functions`tmore`n"); Reason = "tools/game-folders.txt line 1 isn't 'a folder or a file, a tab, the names of the checks that read it'" },
    @{ What = 'a check that does not exist'; Bytes = (& $gfBytes "3dc`tnew-function`n"); Reason = "names the check 'new-function'" },
    @{ What = 'a check named by its short old name'; Bytes = (& $gfBytes "3dc`thudson`n"); Reason = "names the check 'hudson'" },
    @{ What = 'a check named twice on one line'; Bytes = (& $gfBytes "3dc`tnew-functions new-functions`n"); Reason = "names the check 'new-functions' twice" },
    @{ What = 'two spaces between the names'; Bytes = (& $gfBytes "3dc`tonline-play  new-functions`n"); Reason = "names the check '' (one space between the names)" },
    @{ What = 'nothing for this check'; Bytes = (& $gfBytes "3dc`thudson-asleep online-play`n"); Reason = 'names nothing for new-functions' },
    @{ What = 'a list of nothing but notes'; Bytes = (& $gfBytes "# only a note`n"); Reason = 'names nothing for new-functions' },
    @{ What = 'a path named twice'; Bytes = (& $gfBytes "3dc`tnew-functions`n3dc`tonline-play`n"); Reason = 'a second time' },
    @{ What = 'a path named twice in other capitals'; Bytes = (& $gfBytes "3dc`tnew-functions`n3DC`tonline-play`n"); Reason = 'a second time' },
    @{ What = 'a folder inside another'; Bytes = (& $gfBytes "3dc`tnew-functions`n3dc/avp`tnew-functions`n"); Reason = "names '3dc/avp' for new-functions, which is inside '3dc'" },
    @{ What = 'a single file inside a folder that is named'; Bytes = (& $gfBytes "3dc`tnew-functions`n3dc/game.cpp`tnew-functions`n"); Reason = "names '3dc/game.cpp' for new-functions, which is inside '3dc'" },
    @{ What = 'an entry that is not there'; Bytes = (& $gfBytes "3dc`tnew-functions`nnowhere`tnew-functions`n"); Reason = "names 'nowhere' for new-functions, and it isn't in this commit" },
    @{ What = 'a folder that holds no code file'; Bytes = (& $gfBytes "3dc`tnew-functions`nnotes`tnew-functions`n"); Reason = "names 'notes' for new-functions, and it holds no code file" },
    @{ What = 'a single file that is not code'; Bytes = (& $gfBytes "3dc`tnew-functions`nnotes/README.md`tnew-functions`n"); Reason = "names 'notes/README.md' for new-functions, and it holds no code file" },
    @{ What = 'a path from the root of the drive'; Bytes = (& $gfBytes "/3dc`tnew-functions`n"); Reason = "names '/3dc', which isn't a plain path" },
    @{ What = 'a path with a wildcard'; Bytes = (& $gfBytes "3dc/*.cpp`tnew-functions`n"); Reason = "names '3dc/*.cpp', which isn't a plain path" },
    @{ What = 'a path that is a git pathspec'; Bytes = (& $gfBytes ":(exclude)3dc`tnew-functions`n"); Reason = "names ':(exclude)3dc', which isn't a plain path" },
    @{ What = 'a path that climbs out with ..'; Bytes = (& $gfBytes "3dc/../notes`tnew-functions`n"); Reason = "names '3dc/../notes', which isn't a plain path" },
    @{ What = 'a path with a backslash'; Bytes = (& $gfBytes "3dc\avp`tnew-functions`n"); Reason = "names '3dc\avp', which isn't a plain path" },
    @{ What = 'a path that starts with a dot'; Bytes = (& $gfBytes ".3dc`tnew-functions`n"); Reason = "names '.3dc', which isn't a plain path" }
)

foreach ($case in $listCases)
{
    Start-MovedRepo @{ '3dc/game.cpp' = (Game-With ''); '3dc/avp/inner.cpp' = "void Inner()`n{`n}`n"; 'notes/README.md' = "notes`n" }
    $script:ownGameFolders = $true
    if ($null -eq $case.Bytes) { Remove-Item -LiteralPath (Join-Path $work 'tools/game-folders.txt') } else { Write-Bytes (Join-Path $work 'tools/game-folders.txt') $case.Bytes }
    Commit-Work
    Expect-Refused 'check-new-functions.ps1' (New-Functions-Arguments) $case.Reason "$($case.What) in tools/game-folders.txt is refused by the new-function check"
}

# the file may also name a test that reads it itself (input-file-size): the name is known, and none of the three checks reads that line
Start-MovedRepo @{ '3dc/game.cpp' = (Game-With ''); 'win32/more.cpp' = "void More()`n{`n}`n" }
$script:ownGameFolders = $true
Write-Bytes (Join-Path $work 'tools/game-folders.txt') (& $gfBytes "3dc`tinput-file-size new-functions`nwin32`tinput-file-size`n")
Commit-Work
$result = Run-Script 'check-new-functions.ps1' (New-Functions-Arguments)
Check ($result.Code -eq 0 -and $result.Text.Contains('The game uses all 0 functions')) "a line that also names input-file-size is read for the checks it names, and a folder only that test reads is left alone. It said: $($result.Text)"

# a list with notes, blank lines and every check's own entries is read, and a SINGLE FILE entry reads that file and not the rest of its folder
Start-MovedRepo @{ '3dc/game.cpp' = (Game-With ''); 'win32/more.cpp' = "void More()`n{`n}`n" }
$script:ownGameFolders = $true
Write-Bytes (Join-Path $work 'tools/game-folders.txt') (& $gfBytes "# a note`n`n3dc`thudson-asleep online-play new-functions`nwin32`tnew-functions`n")
Commit-Work
$result = Run-Script 'check-new-functions.ps1' (New-Functions-Arguments)
Check ($result.Code -eq 0 -and $result.Text.Contains('The game uses all 0 functions')) "a list with a note and a blank line is read, and each check gets only its own entries. It said: $($result.Text)"

Start-MovedRepo @{ '3dc/game.cpp' = (Game-With ''); '3dc/avp/inner.cpp' = "void Inner()`n{`n}`n" }
Write-File (Join-Path $work '3dc/avp/extra.cpp') "void Extra()`n{`n}`n"
$script:ownGameFolders = $true
Write-Bytes (Join-Path $work 'tools/game-folders.txt') (& $gfBytes "3dc/game.cpp`tnew-functions`n3dc/avp/inner.cpp`tnew-functions`n")
Commit-Work
$result = Run-Script 'check-new-functions.ps1' (New-Functions-Arguments)
Check ($result.Code -eq 0 -and $result.Text.Contains('The game uses all 0 functions')) "a single file entry reads that file and not the rest of its folder (the new Extra in another file is not read). It said: $($result.Text)"
Write-Bytes (Join-Path $work 'tools/game-folders.txt') (& $gfBytes "3dc`tnew-functions`n")
Commit-Work
Expect-Refused 'check-new-functions.ps1' (New-Functions-Arguments) 'uses these new functions: Extra (3dc/avp/extra.cpp:1)' 'and the same file read through its folder is refused'

# the same list is refused by the other two checks, which read the working tree and not git, each for its own name in it
foreach ($gate in @(@{ Script = 'check-hudson-asleep.ps1'; Name = 'hudson-asleep' }, @{ Script = 'check-online-play.ps1'; Name = 'online-play' }))
{
    $gfCases = @(
        @{ What = 'no list at all'; Bytes = $null; Reason = "tools/game-folders.txt isn't in this commit" },
        @{ What = 'a list in UTF-16 with its byte-order mark'; Bytes = ([System.Text.Encoding]::Unicode.GetPreamble() + [System.Text.Encoding]::Unicode.GetBytes("3dc`t$($gate.Name)`n")); Reason = 'tools/game-folders.txt byte 1 is 0xFF' },
        @{ What = 'a list with Windows line ends'; Bytes = (& $gfBytes "3dc`t$($gate.Name)`r`n"); Reason = 'is 0x0D, not plain ASCII' },
        @{ What = 'nothing for this check'; Bytes = (& $gfBytes "3dc`tnew-functions`n"); Reason = "names nothing for $($gate.Name)" },
        @{ What = 'an entry that is not there'; Bytes = (& $gfBytes "3dc`t$($gate.Name)`nnowhere`t$($gate.Name)`n"); Reason = "names 'nowhere' for $($gate.Name), and it isn't there" },
        @{ What = 'a folder that holds no code file'; Bytes = (& $gfBytes "3dc`t$($gate.Name)`nnotes`t$($gate.Name)`n"); Reason = "names the folder 'notes' for $($gate.Name), and it holds no code file" },
        @{ What = 'a single file that is not code'; Bytes = (& $gfBytes "3dc`t$($gate.Name)`nnotes/README.md`t$($gate.Name)`n"); Reason = "names the single file 'notes/README.md' for $($gate.Name), and it isn't a code file" },
        @{ What = 'a path with a wildcard'; Bytes = (& $gfBytes "3dc/*.cpp`t$($gate.Name)`n"); Reason = "names '3dc/*.cpp', which isn't a plain path" },
        @{ What = 'a folder inside another'; Bytes = (& $gfBytes "3dc`t$($gate.Name)`n3dc/avp`t$($gate.Name)`n"); Reason = "which is inside '3dc'" }
    )

    foreach ($case in $gfCases)
    {
        Clear-Work
        Write-File (Join-Path $work '3dc/game.cpp') "int main()`n{`n`treturn 0;`n}`n"
        Write-File (Join-Path $work '3dc/avp/inner.cpp') "void Inner()`n{`n}`n"
        Write-File (Join-Path $work 'notes/README.md') "notes`n"
        if ($null -ne $case.Bytes) { Write-Bytes (Join-Path $work 'tools/game-folders.txt') $case.Bytes }
        Expect-Refused $gate.Script @('-Repository', $work) $case.Reason "$($case.What) in tools/game-folders.txt is refused by $($gate.Script)"
    }
}

# A file the check can't see is a file it doesn't check. Get-ChildItem leaves out the hidden files (the Hidden mark on Windows, a name that starts with a dot on Linux) unless it is given -Force,
# and a check that skipped one in silence, at a release, would be a blind spot. So the two checks that read the working tree read them. Hidden on Windows is what these rows can make;
# a dot name is hidden on Linux, where the release's check job runs these same checks, and tests.yml's job "Release checks on Ubuntu" runs THESE ROWS there (release-test.ps1 -OnlyNewFunctions),
# so the dot name is what the row proves on Linux and the mark is what it proves on Windows. (The row for Hudson's files is with the Hudson rows, below, which only the Windows job runs; it
# goes through the same function of tools/game-folders.ps1, which these rows prove on both.) Setting the mark is tried and let go where the system has none to set.
function Hide-Item([string]$path)
{
    try { [System.IO.File]::SetAttributes($path, [System.IO.File]::GetAttributes($path) -bor [System.IO.FileAttributes]::Hidden) } catch { }
}

# a code file with a dot name, with a name lookup in it
Clear-Work
Write-File (Join-Path $work '3dc/game.cpp') "int main()`n{`n`treturn 0;`n}`n"
Write-File (Join-Path $work '3dc/.net.cpp') 'void Look() { getaddrinfo(n, 0, 0, 0); }'
Hide-Item (Join-Path $work '3dc/.net.cpp')
Write-GameFoldersFile
Expect-Refused 'check-online-play.ps1' @('-Repository', $work) 'the game has network code' 'a hidden file with a name lookup in it is read, and refused'

# the same file inside a folder with a dot name (a walk that skips hidden folders never gets in)
Clear-Work
Write-File (Join-Path $work '3dc/game.cpp') "int main()`n{`n`treturn 0;`n}`n"
Write-File (Join-Path $work '3dc/.cache/net.cpp') 'void Look() { getaddrinfo(n, 0, 0, 0); }'
Hide-Item (Join-Path $work '3dc/.cache')
Write-GameFoldersFile
Expect-Refused 'check-online-play.ps1' @('-Repository', $work) 'the game has network code' 'a code file in a hidden folder is read, and refused'

# and a hidden file that holds nothing wrong is no reason to refuse
Clear-Work
Write-File (Join-Path $work '3dc/game.cpp') "int main()`n{`n`treturn 0;`n}`n"
Write-File (Join-Path $work '3dc/.fine.cpp') "void Fine()`n{`n}`n"
Hide-Item (Join-Path $work '3dc/.fine.cpp')
Write-GameFoldersFile
$result = Run-Script 'check-online-play.ps1' @('-Repository', $work)
Check ($result.Code -eq 0 -and $result.Text.Contains("None of the game's network code is in this commit")) "a hidden file with no network in it changes nothing. It said: $($result.Text)"

# CODE THE LIST DOES NOT NAME. A web call or a name lookup in a code file of a folder that tools/game-folders.txt does not name for the online check is read by no one, and the check said
# "None of the game's network code is in this commit" and passed (found 2026-12-18, when the "as a step" row wrote its list before its file). So what the list leaves out is looked at
# once more for those two things, and refused.
Clear-Work
Write-File (Join-Path $work '3dc/game.cpp') "int main()`n{`n`treturn 0;`n}`n"
Write-File (Join-Path $work 'avpx/renderer/shared/net.cpp') 'void Look() { getaddrinfo(n, 0, 0, 0); }'
Write-GameFoldersFile -ForAll @('3dc')
Expect-Refused 'check-online-play.ps1' @('-Repository', $work) 'has a web call or a name lookup' 'a name lookup in a folder the list does not name is refused'

Clear-Work
Write-File (Join-Path $work '3dc/game.cpp') "int main()`n{`n`treturn 0;`n}`n"
Write-File (Join-Path $work 'avpx/renderer/shared/net.cpp') 'void Look() { WinHttpOpen(0, 0, 0, 0, 0); }'
Write-GameFoldersFile -ForAll @('3dc')
Expect-Refused 'check-online-play.ps1' @('-Repository', $work) 'has a web call or a name lookup' 'and so is a web call'

# what the list leaves out is not refused for being left out: a folder with code that calls nothing of the kind, and a name lookup in a comment, change nothing
Clear-Work
Write-File (Join-Path $work '3dc/game.cpp') "int main()`n{`n`treturn 0;`n}`n"
Write-File (Join-Path $work 'avpx/renderer/shared/plain.cpp') "// getaddrinfo(n, 0, 0, 0) is what a network file would call`nvoid Plain()`n{`n}`n"
Write-GameFoldersFile -ForAll @('3dc')
$result = Run-Script 'check-online-play.ps1' @('-Repository', $work)
Check ($result.Code -eq 0 -and $result.Text.Contains("None of the game's network code is in this commit")) "code outside the list with no call of the kind, and a name lookup only in a comment, change nothing. It said: $($result.Text)"

# and the folders that are not the game's own (tests, tools, dependencies) are not looked at
Clear-Work
Write-File (Join-Path $work '3dc/game.cpp') "int main()`n{`n`treturn 0;`n}`n"
Write-File (Join-Path $work 'tests/net_test.cpp') 'void Look() { getaddrinfo(n, 0, 0, 0); }'
Write-File (Join-Path $work 'dependencies/lib/net.cpp') 'void Look() { getaddrinfo(n, 0, 0, 0); }'
Write-GameFoldersFile -ForAll @('3dc')
$result = Run-Script 'check-online-play.ps1' @('-Repository', $work)
Check ($result.Code -eq 0 -and $result.Text.Contains("None of the game's network code is in this commit")) "a test's or a library's name lookup is not the game's. It said: $($result.Text)"

# THE TRAP of 2026-12-18: the code has moved, the list still names the old folders (which are still there, with other code in them), and the check, reading none of
# Hudson's or none of the network's, says "none of it is here" and passes. It refuses, because the repository has the code, in a folder the list doesn't name.
Clear-Work
Write-File (Join-Path $work '3dc/game.cpp') "int main()`n{`n`treturn 0;`n}`n"
Write-File (Join-Path $work 'avpx/testing/hudson/hudson.cpp') "bool HudsonRunIsOn = false;`n"
Write-GameFoldersFile -ForAll @('3dc')
Expect-Refused 'check-hudson-asleep.ps1' @('-Repository', $work) 'this check read no file of Hudson''s, but the repository has code with hudson in its path (avpx/testing/hudson/hudson.cpp and 0 more)' 'a list that does not name the folder Hudson is in does not pass by reading none of it'
Write-File (Join-Path $work 'avpx/testing/hudson/README.md') "Hudson's tests`n"
Remove-Item -LiteralPath (Join-Path $work 'avpx/testing/hudson/hudson.cpp')
$result = Run-Script 'check-hudson-asleep.ps1' @('-Repository', $work)
Check ($result.Code -eq 0 -and $result.Text.Contains("None of Hudson is in this commit, so a player's game can't run it.")) "a README.md in a hudson folder is no Hudson file: with no code of Hudson's anywhere, it is still let through. It said: $($result.Text)"

Clear-Work
Write-File (Join-Path $work '3dc/game.cpp') "int main()`n{`n`treturn 0;`n}`n"
Write-File (Join-Path $work 'avpx/engine/network/networking.cpp') "void Net()`n{`n}`n"
Write-GameFoldersFile -ForAll @('3dc')
Expect-Refused 'check-online-play.ps1' @('-Repository', $work) 'this check read no network code, but the repository has avpx/engine/network/networking.cpp' 'a list that does not name the folder the network code is in does not pass by reading none of it'

# Two of the three checks read tools/game-folders.txt from the working tree, and only plain line feeds pass: git has to keep it so on every machine, whatever the machine's own
# setting (a Windows runner that writes Windows line ends would make both refuse).
Check ((Get-Content -Raw -LiteralPath (Join-Path $repository '.gitattributes')) -match '(?m)^/tools/game-folders\.txt text eol=lf\r?$') 'git keeps tools/game-folders.txt with plain line ends on every machine'

# --- The editor counts too (the owner's ruling, 2026-12-01: "Editor counts"): a function only the editor's own code calls is used, under the same
# rules as the game's. Each row is the game with Lonely added and nothing in it calling it, beside a made-up editor, a git repository of its own with
# the row's files in one commit, as release.yml's checkout of the editor's code is.
$editorWork = Join-Path $temporary 'avp-release-test-editor'
$editorQuietly = @('-C', $editorWork, '-c', 'user.name=test', '-c', 'user.email=test@example.invalid', '-c', 'core.autocrlf=false', '-c', 'core.safecrlf=false')

function Make-EditorWithFiles([hashtable]$files)
{
    if (Test-Path -LiteralPath $editorWork) { Remove-Item -Recurse -Force -LiteralPath $editorWork }
    New-Item -ItemType Directory -Force $editorWork | Out-Null
    & git -C $editorWork init -q

    foreach ($path in $files.Keys)
    {
        Write-File (Join-Path $editorWork $path) $files[$path]
    }

    & git @editorQuietly add -A
    & git @editorQuietly commit -q --allow-empty -m 'the editor'
    $script:editorHead = & git -C $editorWork rev-parse HEAD
}

function With-Editor { return (New-Functions-Arguments) + @('-Editor', $editorWork) }

# The editor's function holding the row's line. {{ and }} are the braces themselves, as -f fills in {0}
$pane = "void Pane()`n{{`n`t{0}`n}}`n"

Make-GameWithFiles @{ 'avpx/renderer/shared/new.cpp' = $lonely }
Make-EditorWithFiles @{ 'src/host/pane.cpp' = ($pane -f 'Lonely(1);') }
$result = Run-Script 'check-new-functions.ps1' (With-Editor)
Check ($result.Code -eq 0 -and $result.Text.Contains("The game and the editor's code (at $script:editorHead) use all 1 functions")) "a function only the editor's own code calls passes, and the editor's commit is said. It said: $($result.Text)"

# The editor's own code moved from src to openinteng (2026-12): a function only openinteng calls is used too
Make-GameWithFiles @{ 'avpx/renderer/shared/new.cpp' = $lonely }
Make-EditorWithFiles @{ 'openinteng/modes/pane.cpp' = ($pane -f 'Lonely(1);') }
$result = Run-Script 'check-new-functions.ps1' (With-Editor)
Check ($result.Code -eq 0 -and $result.Text.Contains("The game and the editor's code (at $script:editorHead) use all 1 functions")) "a function only the editor's code under openinteng calls passes. It said: $($result.Text)"

Make-GameWithFiles @{ '3dc/new.cpp' = $lonely }
Make-EditorWithFiles @{ 'src/README.md' = "`tLonely(1);`n"; 'src/host/pane.cpp' = ($pane -f 'Other();') }
Expect-Refused 'check-new-functions.ps1' (With-Editor) "nothing in the game or the editor's code (at $script:editorHead) uses these new functions: Lonely (3dc/new.cpp:1)" "a line that looks like a call in the editor's README.md is no use"

$editorNotUsedRows = @(
    @{ What = "one only the editor's tests call"; Files = @{ 'tests/pane_test.cpp' = "int main()`n{`n`tLonely(1);`n}`n" } },
    @{ What = "one only the editor's copy of the game calls (its avpx folder)"; Files = @{ 'avpx/3dc/game.cpp' = (Game-With 'Lonely(1);') } },
    @{ What = 'one only an editor comment mentions'; Files = @{ 'src/host/pane.cpp' = ($pane -f '// Lonely(1);') } },
    @{ What = 'one only an editor string mentions'; Files = @{ 'src/host/pane.cpp' = ($pane -f 'Say("Lonely(1)");') } },
    @{ What = 'one the editor only declares'; Files = @{ 'src/host/pane.h' = "void Lonely(int x);`n" } },
    @{ What = 'one an editor name has inside it'; Files = @{ 'src/host/pane.cpp' = ($pane -f 'LonelyHearts(1);') } },
    @{ What = 'one an editor with no code at all leaves unused'; Files = @{ } }
)

foreach ($row in $editorNotUsedRows)
{
    Make-GameWithFiles @{ 'avpx/renderer/shared/new.cpp' = $lonely }
    Make-EditorWithFiles $row.Files
    Expect-Refused 'check-new-functions.ps1' (With-Editor) "nothing in the game or the editor's code (at $script:editorHead) uses these new functions: Lonely (avpx/renderer/shared/new.cpp:1)" "$($row.What) is refused"
}

# Without -Editor, a function only the editor calls is still refused: the editor is read only when it's given
Make-GameWithFiles @{ 'avpx/renderer/shared/new.cpp' = $lonely }
Make-EditorWithFiles @{ 'src/host/pane.cpp' = ($pane -f 'Lonely(1);') }
Expect-Refused 'check-new-functions.ps1' (New-Functions-Arguments) 'nothing in the game uses these new functions: Lonely (avpx/renderer/shared/new.cpp:1)' 'with no editor given, only the game counts'

# An editor that isn't a checkout of its own is refused, with words, never searched: a plain folder inside the game's own checkout would have git answer
# for the game, and every search of the editor would find nothing
Expect-Refused 'check-new-functions.ps1' ((New-Functions-Arguments) + @('-Editor', (Join-Path $temporary 'avp-release-test-no-editor'))) "the editor's code isn't at" 'an editor folder that is not there is refused'
Expect-Refused 'check-new-functions.ps1' ((New-Functions-Arguments) + @('-Editor', (Join-Path $work 'avpx/renderer/shared'))) "isn't a git checkout with a commit in it" 'a plain folder inside the game''s checkout is refused as the editor'
if (Test-Path -LiteralPath $editorWork) { Remove-Item -Recurse -Force -LiteralPath $editorWork }
New-Item -ItemType Directory -Force $editorWork | Out-Null
& git -C $editorWork init -q
Expect-Refused 'check-new-functions.ps1' (With-Editor) "isn't a git checkout with a commit in it" 'an editor checkout with no commit in it is refused'
Remove-Item -Recurse -Force -LiteralPath $editorWork

# Stock code nothing calls isn't this check's job, but only because it was there before the fixed commit
$oldUnused = Join-Path $work 'avpx/renderer/shared/game.cpp'
Check ((Get-Content -Raw -LiteralPath $oldUnused).Contains('Stock_NothingCallsThis')) 'and a function that was already unused was left alone, not judged'

foreach ($bad in '--output=stolen', 'abc123', ('A' * 40), ('0' * 39), ('0' * 41))
{
    Expect-Refused 'check-new-functions.ps1' @('-Repository', $work, '-Since', $bad) 'the commit to compare with has to be a whole commit number' "the commit [$bad] is refused"
}

Expect-Refused 'check-new-functions.ps1' @('-Repository', $work, '-Since', ('0' * 40)) "commit $('0' * 40) isn't here" 'a commit that is not here is refused, so a shallow checkout cannot pass by comparing nothing'

# Not told where the repository is, as release.yml doesn't tell it. With the history there, as on Ubuntu, this reads the real code, and the log says what it found.
# What it found can't fail this, because a function can land in one pull request and its caller in the next: only a release refuses. With no history, it says so.
# Where the job checked the editor's code out beside it (tests.yml's release-checks-on-ubuntu, as release.yml does), that's read too.
$realEditor = Join-Path $repository 'editor-code'
$realArguments = if (Test-Path -LiteralPath (Join-Path $realEditor '.git')) { @('-Editor', $realEditor) } else { @() }
$result = Run-Script 'check-new-functions.ps1' $realArguments
$gaveAnAnswer = $result.Text.Contains('The game uses all') -or $result.Text.Contains("The game and the editor's code") -or $result.Text.Contains('uses these new functions')
$hasNoHistory = $result.Text.Contains("isn't here, so nothing can be compared")
Check ($gaveAnAnswer -or ($hasNoHistory -and -not $OnlyNewFunctions)) "check-new-functions.ps1 finds the repository by itself. It said: $($result.Text)"
# A checkout without the history, as the Windows Unit tests job has, can only say the older commit isn't there. The job
# release-checks-on-ubuntu fetches the history and runs these rows with -OnlyNewFunctions, where that answer fails.
$why = if ($hasNoHistory) { ' (this checkout has no history to compare with: release-checks-on-ubuntu reads it with the history)' } else { '' }
Write-Host "On this commit's own code, it says: $($result.Text)$why"

Make-GameWithFiles @{ }
Check ((Run-AsAStep 'check-new-functions.ps1' (New-Functions-Arguments)) -eq 0) 'as a step, check-new-functions.ps1 passes when it should'
Make-GameWithFiles @{ 'avpx/renderer/shared/new.cpp' = $lonely }
Check ((Run-AsAStep 'check-new-functions.ps1' (New-Functions-Arguments)) -eq 1) 'and it fails when it should'

if ($OnlyNewFunctions)
{
    Remove-Item -Force -LiteralPath $stepFile
    Clear-Work
    Remove-Item -Recurse -Force -LiteralPath $work
    Write-Host "$script:passes passed, $script:failures failed"
    exit $(if ($script:failures -gt 0) { 1 } else { 0 })
}

# --- A made-up repository with everything right. Each test breaks one thing in it.
$checkScript = Get-Content -Raw (Join-Path $repository 'tools/check-release.ps1')
$shadowsPart = [regex]::Match($checkScript, '(?s)\$shadowsAndShaders = @\((.*?)\n\)').Groups[1].Value
$shadowFiles = @([regex]::Matches($shadowsPart, "'([^']+)'") | ForEach-Object { $_.Groups[1].Value })

Check ($shadowFiles.Count -ge 10) 'the list of what Shadows & Shaders is made of can be read'
Check ($shadowFiles -contains 'avpx/renderer/shared/texture_relief.cpp' -and $shadowFiles -contains 'avpx/shaders/hlsl/reliefMain.psh' -and $shadowFiles -contains 'avpx/game/menus/view_settings.cpp' -and $shadowFiles -contains 'avpx/renderer/shared/shadow_volumes.cpp') 'and it has the shadows, the relief mapping and the menu'

# If one of these is ever renamed or moved, this says so now, and not on the day of a release.
$realProject = Get-Content -Raw (Join-Path $repository 'projects/windows/AvP.vcxproj')

foreach ($file in $shadowFiles)
{
    Check (Test-Path -LiteralPath (Join-Path $repository $file)) "$file really is in this repository"

    if ($file.EndsWith('.cpp'))
    {
        Check ($realProject.Contains(($file -replace '/', '\'))) "and the game's project really builds $file"
    }
}

function Make-GoodRepository
{
    Clear-Work
    Write-File (Join-Path $work 'RELEASE-BLOCKERS.md') "# Title`n`nWords.`n`n## What's in the way`n`nNothing.`n"
    Write-File (Join-Path $work 'tests/assert_limits_allowed.txt') "# Rows marked NOT SAFE YET wait for a fix. This header says so, and doesn't count.`n   # | NOT SAFE YET, in a note with spaces in front, doesn't count either`n3dc/a.cpp | assert(i < kMost); | the number is checked before it gets here`n"
    Write-File (Join-Path $work 'PLAYTEST.md') "# Playing it`n`nEverything here is true today.`n"
    $project = '<Project>'

    foreach ($file in $shadowFiles)
    {
        Write-File (Join-Path $work $file) 'code'
        $project += "<ClCompile Include=`"..\..\$($file -replace '/', '\')`" />"
    }

    Write-File (Join-Path $work 'projects/windows/AvP.vcxproj') "$project</Project>"
}

$good = '1.0.0'

function Check-Release([string]$version) { return Run-Script 'check-release.ps1' @('-Version', $version, '-Repository', $work, '-WithoutGitHub') }

Make-GoodRepository
$result = Check-Release $good
Check ($result.Code -eq 0) "everything right passes. It said: $($result.Text)"

# --- The version comes from a person typing in a box.
$tooManyDigits = '1234567.0.0'
$otherAlphabet = -join [char[]](0x0661, 0x002E, 0x0662, 0x002E, 0x0663)

# An empty word can't go through a command line, so that one is asked from inside PowerShell, which is also how release.yml asks.
$emptyVersion = & $powershell -NoProfile -ExecutionPolicy Bypass -Command "& '$(Join-Path $repository 'tools/check-release.ps1')' -Version '' -Repository '$work' -WithoutGitHub; exit `$LASTEXITCODE" 2>&1 | ForEach-Object { "$_" }
Check ($LASTEXITCODE -ne 0 -and ($emptyVersion -join ' ').Contains('REFUSED: the version has to be three plain numbers')) "an empty version is refused. It said: $emptyVersion"

function Expect-VersionRefused([string]$version, [string]$reason, [string]$what)
{
    Expect-Refused 'check-release.ps1' @('-Version', $version, '-Repository', $work, '-WithoutGitHub') $reason "the version [$version] is refused $what"
}

foreach ($bad in '1', '1.2', '1.2.3.4', '1.0.0-rc1', ' 1.0.0', '1.0.0 ', "1.0.0`n", '1.0.0;x', '1..0', 'a.b.c', '../1.0.0', $otherAlphabet)
{
    Expect-VersionRefused $bad 'the version has to be three plain numbers' 'for its shape'
}

foreach ($withAV in 'v1.0.0', 'V1.0.0')
{
    Expect-VersionRefused $withAV 'written without a v in front' 'because the tag adds the v'
}

foreach ($zeroInFront in '01.0.0', '1.00.0', '1.0.01', '00.0.0')
{
    Expect-VersionRefused $zeroInFront 'a number in the version starts with 0' 'because 01 would be a second way of writing 1'
}

Expect-VersionRefused $tooManyDigits 'a number in the version is too long' 'for its length'

foreach ($fine in '1.0.0', '0.0.1', '0.0.0', '10.20.30', '123456.654321.100000')
{
    Check ((Check-Release $fine).Code -eq 0) "the version $fine is taken"
}

# --- A beta: the version it leads up to, then -beta. and its number. Each wrong way of writing one is refused, and each refusal says which
# rule it broke.
foreach ($bad in '1.0.0-Beta.0', '1.0.0-BETA.0', '1.0.0-beta0', '1.0.0.beta.0', '1.0.0-beta.0x', '1.0.0-beta.0 ', "1.0.0-beta.0`n", '1.0.0-beta.0;x',
    '1.0.0-beta.1.2', '1.0.0-beta.-1', '1.0.0-beta.+1', '1.0.0-beta', '1.0.0-', '-beta.0', '1.0-beta.0', '1.0.0.0-beta.0', ' 1.0.0-beta.0',
    '../1.0.0-beta.0', '1.0.0-rc.0', ('1.0.0-beta.' + [char]0x0661))
{
    Expect-VersionRefused $bad 'the version has to be three plain numbers' 'for its shape'
}

Expect-VersionRefused 'v1.0.0-beta.0' 'written without a v in front' 'because the tag adds the v'
Expect-VersionRefused '1.0.0-beta.' "the beta's number is missing after -beta." 'for the missing number'

foreach ($zeroInFront in '1.0.0-beta.01', '1.0.0-beta.00', '01.0.0-beta.0')
{
    Expect-VersionRefused $zeroInFront 'a number in the version starts with 0' 'because it would be a second way of writing the same beta'
}

foreach ($tooLong in '1.0.0-beta.10000', '1234567.0.0-beta.0')
{
    Expect-VersionRefused $tooLong 'a number in the version is too long' 'for its length'
}

# The old way of naming a beta, betarelease and its day, isn't taken any more, however it's written
foreach ($oldName in 'betarelease20261107', 'BetaRelease20261107', 'betarelease20261332', 'betarelease')
{
    Expect-VersionRefused $oldName 'the old way of naming a beta' 'as the old way of naming a beta'
}

foreach ($fine in '1.0.0-beta.0', '1.0.0-beta.1', '1.0.0-beta.10', '1.0.0-beta.9999', '0.0.1-beta.0', '123456.654321.0-beta.7')
{
    Check ((Check-Release $fine).Code -eq 0) "the beta $fine is taken"
}

# --- An alpha: the version it leads up to, then -alpha. and its number, written by the same rules as a beta (the owner, 2026-12-01:
# releases start again from alpha.0). Each wrong way of writing one is refused, and each refusal says which rule it broke.
foreach ($bad in '1.0.0-Alpha.0', '1.0.0-ALPHA.0', '1.0.0-alpha0', '1.0.0.alpha.0', '1.0.0-alpha.0x', '1.0.0-alpha.0 ', "1.0.0-alpha.0`n",
    '1.0.0-alpha.0;x', '1.0.0-alpha.1.2', '1.0.0-alpha.-1', '1.0.0-alpha.+1', '1.0.0-alpha', '-alpha.0', '1.0-alpha.0', '1.0.0.0-alpha.0',
    ' 1.0.0-alpha.0', '../1.0.0-alpha.0', '1.0.0-a.0', '1.0.0-alpha.0-beta.0', '1.0.0-beta.0-alpha.0', ('1.0.0-alpha.' + [char]0x0661))
{
    Expect-VersionRefused $bad 'the version has to be three plain numbers' 'for its shape'
}

Expect-VersionRefused 'v1.0.0-alpha.0' 'written without a v in front' 'because the tag adds the v'
Expect-VersionRefused '1.0.0-alpha.' "the alpha's number is missing after -alpha." 'for the missing number'

foreach ($zeroInFront in '1.0.0-alpha.01', '1.0.0-alpha.00', '01.0.0-alpha.0')
{
    Expect-VersionRefused $zeroInFront 'a number in the version starts with 0' 'because it would be a second way of writing the same alpha'
}

foreach ($tooLong in '1.0.0-alpha.10000', '1234567.0.0-alpha.0')
{
    Expect-VersionRefused $tooLong 'a number in the version is too long' 'for its length'
}

foreach ($fine in '1.0.0-alpha.0', '1.0.0-alpha.1', '1.0.0-alpha.10', '1.0.0-alpha.9999', '0.0.1-alpha.0', '123456.654321.0-alpha.7')
{
    Check ((Check-Release $fine).Code -eq 0) "the alpha $fine is taken"
}

# --- A beta's number is the next one. -ExistingTags stands in for the tags and releases GitHub would list: see check-release.ps1's top.
function Check-Beta([string]$version, [string]$tags) { return Run-Script 'check-release.ps1' @('-Version', $version, '-Repository', $work, '-WithoutGitHub', '-ExistingTags', $tags) }

function Expect-BetaRefused([string]$version, [string]$tags, [string]$reason, [string]$what)
{
    Expect-Refused 'check-release.ps1' @('-Version', $version, '-Repository', $work, '-WithoutGitHub', '-ExistingTags', $tags) $reason "$version, with $tags there already, is refused $what"
}

$result = Check-Beta '1.0.0-beta.0' 'betarelease20261107 v0.9.0 v0.9.0-beta.4 v1.0.1-beta.2 v10.0.0-beta.7'
Check ($result.Code -eq 0) "a version's first beta is 0: the old beta name and other versions' betas don't count. It said: $($result.Text)"
$result = Check-Beta '1.0.0-beta.1' 'refs/tags/v1.0.0-beta.0'
Check ($result.Code -eq 0) "the next is one more, read from a tag as GitHub writes one. It said: $($result.Text)"
$result = Check-Beta '1.0.0-beta.11' 'v1.0.0-beta.9 v1.0.0-beta.10'
Check ($result.Code -eq 0) "betas are counted as numbers, so beta.10 comes after beta.9. It said: $($result.Text)"
$result = Check-Beta '1.0.0' 'v1.0.0-beta.0 v1.0.0-beta.1'
Check ($result.Code -eq 0) "a version can be released after its betas. It said: $($result.Text)"

Expect-BetaRefused '1.0.0-beta.1' 'v1.0.0-beta.0 v1.0.0-beta.1' 'v1.0.0-beta.1 has already been used' 'because it has been used'
Expect-BetaRefused '1.0.0-beta.0' 'refs/tags/v1.0.0-beta.0' 'v1.0.0-beta.0 has already been used' 'when the tag that used it is written as GitHub writes one'
Expect-BetaRefused '1.0.0-beta.1' 'betarelease20261107 v1.0.1-beta.0' 'has no beta yet, so its first is 1.0.0-beta.0' 'because a first beta that is not 0 skips one'
Expect-BetaRefused '1.0.0-beta.3' 'v1.0.0-beta.0 v1.0.0-beta.1' 'the next is 1.0.0-beta.2' 'because it skips a number'
Expect-BetaRefused '1.0.0-beta.10' 'v1.0.0-beta.10 v1.0.0-beta.9' 'v1.0.0-beta.10 has already been used' 'whichever order the list is in'
Expect-BetaRefused '1.0.0-beta.0' 'v1.0.0-beta.1' 'never goes back' 'because a number below the highest goes back'
Expect-BetaRefused '1.0.0-beta.9998' 'v1.0.0-beta.9999' 'was the last beta 1.0.0 can have' 'because a version has no more than 10,000 betas'
Expect-BetaRefused '1.0.0' 'v1.0.0-beta.0 v1.0.0' 'v1.0.0 has already been used' 'because the version has been released'
Expect-BetaRefused '1.0.0-beta.1' 'v1.0.0-beta.0 v1.0.0' 'v1.0.0 is already released, so a beta of it would come after it' 'because a beta never comes after its version'
Expect-BetaRefused '1.0.0-beta.0' 'refs/tags/v1.0.0' 'v1.0.0 is already released' 'even when the version had no betas'
$result = Check-Beta '1.0.1-beta.0' 'v1.0.0-beta.0 v1.0.0'
Check ($result.Code -eq 0) "and the next version's betas start again at 0. It said: $($result.Text)"

# A tag that starts like a beta of this version but isn't written as one can't be counted, so it isn't guessed at
foreach ($stray in 'v1.0.0-beta.01', 'v1.0.0-beta.x', 'v1.0.0-beta.1.1', 'v1.0.0-beta.', 'v1.0.0-beta.10000')
{
    Expect-BetaRefused '1.0.0-beta.1' "v1.0.0-beta.0 $stray" "$stray is already there, and it isn't written the way a beta is" 'because a tag it cannot count is there'
}

# --- An alpha's number is the next one, counted the same way among that version's alphas, and a version's alphas come before its betas,
# which come before the version (the owner, 2026-12-01). Check-Beta and Expect-BetaRefused, above, ask an alpha the same way.
$result = Check-Beta '1.0.0-alpha.0' 'betarelease20261107 v0.9.0 v0.9.0-alpha.4 v1.0.1-alpha.2 v10.0.0-alpha.7 v0.9.0-beta.3 v1.0.1-beta.0'
Check ($result.Code -eq 0) "a version's first alpha is 0: other versions' alphas and betas don't count. It said: $($result.Text)"
$result = Check-Beta '1.0.0-alpha.1' 'refs/tags/v1.0.0-alpha.0'
Check ($result.Code -eq 0) "the next alpha is one more, read from a tag as GitHub writes one. It said: $($result.Text)"
$result = Check-Beta '1.0.0-alpha.11' 'v1.0.0-alpha.9 v1.0.0-alpha.10'
Check ($result.Code -eq 0) "alphas are counted as numbers, so alpha.10 comes after alpha.9. It said: $($result.Text)"
$result = Check-Beta '1.0.0-beta.0' 'v1.0.0-alpha.0 v1.0.0-alpha.1'
Check ($result.Code -eq 0) "a version's betas come after its alphas, and the first is beta.0: alphas don't count towards a beta's number. It said: $($result.Text)"
$result = Check-Beta '1.0.0-beta.1' 'v1.0.0-alpha.0 v1.0.0-alpha.1 v1.0.0-beta.0'
Check ($result.Code -eq 0) "and its next beta is one more than its betas alone. It said: $($result.Text)"
$result = Check-Beta '1.0.0' 'v1.0.0-alpha.0 v1.0.0-alpha.1'
Check ($result.Code -eq 0) "a version can be released after its alphas, with no beta. It said: $($result.Text)"
$result = Check-Beta '1.0.1-alpha.0' 'v1.0.0-alpha.0 v1.0.0-beta.0 v1.0.0'
Check ($result.Code -eq 0) "and the next version's alphas start again at 0. It said: $($result.Text)"

Expect-BetaRefused '1.0.0-alpha.1' 'v1.0.0-alpha.0 v1.0.0-alpha.1' 'v1.0.0-alpha.1 has already been used' 'because it has been used'
Expect-BetaRefused '1.0.0-alpha.0' 'refs/tags/v1.0.0-alpha.0' 'v1.0.0-alpha.0 has already been used' 'when the tag that used it is written as GitHub writes one'
Expect-BetaRefused '1.0.0-alpha.1' 'v1.0.1-alpha.0 v0.9.0-alpha.0' 'has no alpha yet, so its first is 1.0.0-alpha.0' 'because a first alpha that is not 0 skips one'
Expect-BetaRefused '1.0.0-alpha.3' 'v1.0.0-alpha.0 v1.0.0-alpha.1' 'the next is 1.0.0-alpha.2' 'because it skips a number'
Expect-BetaRefused '1.0.0-alpha.0' 'v1.0.0-alpha.1' 'never goes back' 'because a number below the highest goes back'
Expect-BetaRefused '1.0.0-alpha.9998' 'v1.0.0-alpha.9999' 'was the last alpha 1.0.0 can have' 'because a version has no more than 10,000 alphas'
Expect-BetaRefused '1.0.0-beta.1' 'v1.0.0-alpha.0 v1.0.0-alpha.1' 'has no beta yet, so its first is 1.0.0-beta.0' 'because alphas do not count towards a beta''s number'
Expect-BetaRefused '1.0.0-alpha.1' 'v1.0.0-alpha.0 v1.0.0' 'v1.0.0 is already released, so an alpha of it would come after it' 'because an alpha never comes after its version'
Expect-BetaRefused '1.0.0-alpha.2' 'v1.0.0-alpha.0 v1.0.0-alpha.1 v1.0.0-beta.0' 'v1.0.0-beta.0 is already there, so an alpha of 1.0.0 would come after its beta' 'because an alpha never comes after a beta of its version'
Expect-BetaRefused '1.0.0-alpha.0' 'refs/tags/v1.0.0-beta.0' 'v1.0.0-beta.0 is already there, so an alpha of 1.0.0 would come after its beta' 'even when the version had no alphas'
Expect-BetaRefused '1.0.0-alpha.0' 'v1.0.0-beta.x' 'v1.0.0-beta.x is already there, so an alpha of 1.0.0 would come after its beta' 'even when that beta is not written the way a beta is'

# A tag that starts like an alpha of this version but isn't written as one can't be counted, so it isn't guessed at
foreach ($stray in 'v1.0.0-alpha.01', 'v1.0.0-alpha.x', 'v1.0.0-alpha.1.1', 'v1.0.0-alpha.', 'v1.0.0-alpha.10000')
{
    Expect-BetaRefused '1.0.0-alpha.1' "v1.0.0-alpha.0 $stray" "$stray is already there, and it isn't written the way an alpha is" 'because a tag it cannot count is there'
}

# Only tests may hand in a list, and only with -WithoutGitHub: a real release counts what GitHub has
Expect-Refused 'check-release.ps1' @('-Version', '1.0.0-beta.0', '-Repository', $work, '-ExistingTags', 'v0.9.0') '-ExistingTags is only for tests/release-test.ps1' 'a list of tags without -WithoutGitHub is refused'

# --- The list of what's in the way
function Write-Blockers([string]$text) { Write-File (Join-Path $work 'RELEASE-BLOCKERS.md') $text }

$blockersRefused = @(
    @{ Text = "## What's in the way`n`n- Something.`n"; Reason = 'still lists something'; What = 'one blocker stops it' },
    @{ Text = "## What's in the way`n`nNothing.`n`n- Something.`n"; Reason = 'still lists something'; What = 'Nothing and a blocker together stops it' },
    @{ Text = "## What's in the way`n`nSomething in plain words.`n"; Reason = 'still lists something'; What = 'a blocker with no dash in front stops it' },
    @{ Text = "## What's in the way`n`n<!-- hidden -->`n"; Reason = 'still lists something'; What = 'a hidden line stops it, because anything at all counts' },
    @{ Text = "## What's in the way`n`nnothing.`n"; Reason = 'still lists something'; What = 'nothing in small letters stops it: it has to be the one exact word' },
    @{ Text = "## What's in the way`n"; Reason = 'has nothing under its heading'; What = 'an empty list stops it, because a file cut short looks the same' },
    @{ Text = "Nothing.`n"; Reason = "has no heading"; What = 'a file with no heading stops it' }
)

foreach ($case in $blockersRefused)
{
    Make-GoodRepository
    Write-Blockers $case.Text
    Expect-Refused 'check-release.ps1' @('-Version', $good, '-Repository', $work, '-WithoutGitHub') $case.Reason $case.What
}

Make-GoodRepository
Remove-Item -LiteralPath (Join-Path $work 'RELEASE-BLOCKERS.md')
Expect-Refused 'check-release.ps1' @('-Version', $good, '-Repository', $work, '-WithoutGitHub') 'RELEASE-BLOCKERS.md is missing' 'taking the file away stops it'

# --- Asserts still marked not yet safe, and tester notes still pending. Each is refused for its own reason, and a header that only
# talks about such rows isn't.
Make-GoodRepository
Check ((Check-Release $good).Code -eq 0) 'a header that talks about NOT SAFE YET rows, with none under it, is let through'

Make-GoodRepository
Add-Content -LiteralPath (Join-Path $work 'tests/assert_limits_allowed.txt') -Value 'avpx/renderer/shared/b.cpp | assert(j < kMost); | NOT SAFE YET: waits for another PR'
Expect-Refused 'check-release.ps1' @('-Version', $good, '-Repository', $work, '-WithoutGitHub') 'still marks an assert as not yet safe' 'an assert still marked not yet safe stops it'

Make-GoodRepository
Remove-Item -LiteralPath (Join-Path $work 'tests/assert_limits_allowed.txt')
Expect-Refused 'check-release.ps1' @('-Version', $good, '-Repository', $work, '-WithoutGitHub') 'tests/assert_limits_allowed.txt is missing' 'taking the assert list away stops it'

Make-GoodRepository
Add-Content -LiteralPath (Join-Path $work 'PLAYTEST.md') -Value 'The mark key works. [PENDING: once it is in.]'
Expect-Refused 'check-release.ps1' @('-Version', $good, '-Repository', $work, '-WithoutGitHub') 'PLAYTEST.md still has a line marked [PENDING]' 'tester notes with a pending line stop it'

Make-GoodRepository
Remove-Item -LiteralPath (Join-Path $work 'PLAYTEST.md')
Expect-Refused 'check-release.ps1' @('-Version', $good, '-Repository', $work, '-WithoutGitHub') 'PLAYTEST.md is missing' 'taking the tester notes away stops it'

# The real assert list: how many rows it marks NOT SAFE YET, said, not failed. Such a row is an honest record of an assert that's in the
# code whether we write it down or not. Failing every pull request that records one would push people to leave it out, which is the
# opposite of writing things down for whoever comes later, and it would gain no security: check-release.ps1 refuses any release while
# one is listed. So a pull request can record one with a card, and nothing ships with one.
$realUnsafe = @(Get-Content (Join-Path $repository 'tests/assert_limits_allowed.txt') | Where-Object { -not $_.TrimStart().StartsWith('#') -and $_.Contains('| NOT SAFE YET') })
Write-Host "  The real assert list marks $($realUnsafe.Count) row(s) NOT SAFE YET. A release is refused until that's 0."

$realBlockers = Get-Content (Join-Path $repository 'RELEASE-BLOCKERS.md')
Check ($realBlockers -contains "## What's in the way") "the real file has the heading the script looks for"

# --- Shadows & Shaders
foreach ($file in $shadowFiles)
{
    Make-GoodRepository
    Remove-Item -LiteralPath (Join-Path $work $file)
    Expect-Refused 'check-release.ps1' @('-Version', $good, '-Repository', $work, '-WithoutGitHub') "Shadows & Shaders isn't in this commit: $file is missing" "without $file it's refused"
}

Make-GoodRepository
Write-File (Join-Path $work 'projects/windows/AvP.vcxproj') '<Project></Project>'
Expect-Refused 'check-release.ps1' @('-Version', $good, '-Repository', $work, '-WithoutGitHub') "the game's project doesn't build it" 'code the project does not build is refused'

# --- Hudson, the team's test bot, has been in the game since 2026-11-09 (the owner: "Hudson goes into avpx_main"), and a player's game must
# never run any of it. check-hudson-asleep.ps1 proves that. Each way it can be broken is refused, for its own reason, and each way Hudson's
# code is written to stay asleep is let through. The smallest Hudson that passes: a run turned on only by both words and the folder check,
# and one way in that starts asleep. The same cases were tried by hand with a separate script of the same cases on 2026-11-09: 28 right.
# Modified 2026-11-10 by Melanikus for the AvP port (#212): eight more, marked (#212). Until then a line counted as a declaration by its
# shape alone, so "return", "else" or "do" in front of a call or a write let it through, and a comment after a declaration made it a call.
$hudsonGood = @{
    'avpx/testing/hudson/hudson.cpp' = (@(
        'bool HudsonRunIsOn = false;',
        '',
        'void Hudson_ReadCommandLine(const char *commandLine)',
        '{',
        "`tif (!HudsonPlan_IsAskedFor(commandLine))",
        "`t{",
        "`t`treturn;",
        "`t}",
        '',
        "`tif (!HudsonPlan_FolderIsAllowed(commandLine))",
        "`t{",
        "`t`tTerminateProcess(0, 1);",
        "`t}",
        '',
        "`tHudsonRunIsOn = true;",
        '}',
        '',
        'void Hudson_EndOfFrame()',
        '{',
        "`tif (!HudsonRunIsOn)",
        "`t{",
        "`t`treturn;",
        "`t}",
        '',
        "`tDoIt();",
        '}',
        '') -join "`n");
    'avpx/testing/hudson/hudson_plan.cpp' = (@(
        'bool HudsonPlan_IsAskedFor(const char *commandLine)',
        '{',
        "`treturn CommandLineHasWord(commandLine, `"-dev`") && CommandLineHasWord(commandLine, `"-hudson`");",
        '}',
        '') -join "`n");
    'avpx/game/main/game.cpp' = (@(
        'void Start(const char *commandLine)',
        '{',
        "`tHudson_ReadCommandLine(commandLine);",
        '}',
        '',
        'void Frame()',
        '{',
        "`tHudson_EndOfFrame();",
        '}',
        '') -join "`n")
}

# A good repository for the release's checks, with the smallest Hudson in it, and then the case's own files over it
function Make-HudsonRepository([hashtable]$files)
{
    Make-GoodRepository
    $all = @{}
    foreach ($name in $hudsonGood.Keys) { $all[$name] = $hudsonGood[$name] }
    foreach ($name in $files.Keys) { $all[$name] = $files[$name] }
    foreach ($name in $all.Keys) { Write-File (Join-Path $work $name) $all[$name] }
    Write-GameFoldersFile
}

# One more way in, defined in Hudson's file and named by the game
function With-WayIn([string]$definition, [string]$call)
{
    return @{
        'avpx/testing/hudson/hudson.cpp' = $hudsonGood['avpx/testing/hudson/hudson.cpp'] + "`n" + $definition + "`n";
        'avpx/game/main/game.cpp' = $hudsonGood['avpx/game/main/game.cpp'] + "`nvoid More()`n{`n`t$call`n}`n"
    }
}

function With-Changed([string]$name, [string]$from, [string]$to)
{
    return @{ $name = $hudsonGood[$name].Replace($from, $to) }
}

$gameMore = $hudsonGood['avpx/game/main/game.cpp']
$hudsonMore = $hudsonGood['avpx/testing/hudson/hudson.cpp']
$letThrough = "A player's game can't run Hudson"
$notAsleep = "which doesn't start by doing nothing unless HudsonRunIsOn"

$hudsonCases = @(
    @{ What = 'the smallest Hudson that starts asleep is let through'; Files = @{}; Passes = "A player's game can't run Hudson: 2 of its names are used by the game, each one checked." },
    @{ What = 'a way in written "return HudsonRunIsOn && ...;" is let through'; Files = (With-WayIn "bool Hudson_IsOn()`n{`n`treturn HudsonRunIsOn && plan.on;`n}" 'if (Hudson_IsOn()) { }'); Passes = $letThrough },
    @{ What = 'and "return HudsonRunIsOn ? ... : ...;"'; Files = (With-WayIn "int Hudson_Place()`n{`n`treturn HudsonRunIsOn ? place : -1;`n}" 'x = Hudson_Place();'); Passes = $letThrough },
    @{ What = 'and "return (HudsonRunIsOn && ...) ? ... : ...;"'; Files = (With-WayIn "int Hudson_Row()`n{`n`treturn (HudsonRunIsOn && plan.asked) ? plan.row : -1;`n}" 'x = Hudson_Row();'); Passes = $letThrough },
    @{ What = 'and counters first, then "if (!HudsonRunIsOn || ...) return;"'; Files = (With-WayIn "void Hudson_SayIt(int a)`n{`n`tstatic int said = 0;`n`n`tif (!HudsonRunIsOn || said > 9)`n`t{`n`t`treturn;`n`t}`n`n`tsaid++;`n}" 'Hudson_SayIt(1);'); Passes = $letThrough },
    @{ What = 'and a whole body inside "if (HudsonRunIsOn && ...)"'; Files = (With-WayIn "void Hudson_Over()`n{`n`tif (HudsonRunIsOn && plan.net)`n`t{`n`t`tEndIt();`n`t}`n}" 'Hudson_Over();'); Passes = $letThrough },
    @{ What = 'a comment or a string naming Hudson in the game is let through'; Files = @{ 'avpx/game/main/game.cpp' = $gameMore + "`n// Hudson_Unknown is a name in a comment`nconst char *name = `"Hudson_Unknown`";`n" }; Passes = $letThrough },
    @{ What = 'setting one of its variables back to false is let through'; Files = @{ 'avpx/testing/hudson/hudson.cpp' = $hudsonMore + "`nbool HudsonMarineIsOn = false;`n"; 'avpx/game/main/game.cpp' = $gameMore + "`nvoid Reset()`n{`n`tHudsonMarineIsOn = false;`n}`n" }; Passes = $letThrough },
    @{ What = 'a type of its that only holds values is let through'; Files = @{ 'avpx/testing/hudson/hudson.h' = "struct HudsonCounts`n{`n`tint a;`n`tint b;`n};`n"; 'avpx/game/main/game.cpp' = $gameMore + "`nvoid Other()`n{`n`tHudsonCounts counts;`n}`n" }; Passes = $letThrough },
    @{ What = 'a default argument and values without a call are let through'; Files = @{ 'avpx/testing/hudson/hudson_nav.cpp' = "static const int kFar = 3;`nstatic int places[2] = { 1, 2 };`n`nstatic void Steer(int x, int stopsShort = Far())`n{`n`tint y = Measure(x);`n}`n" }; Passes = $letThrough },
    @{ What = 'a game file''s own HudsonTest_ function declared with a comment after it is let through (#212)'; Files = @{ 'avpx/game/main/game.cpp' = $gameMore + "`nvoid HudsonTest_Send(int a);   // only Hudson's files call it`n`nvoid HudsonTest_Send(int a)`n{`n`tSend(a);`n}`n" }; Passes = $letThrough },
    @{ What = 'and one declared inside extern "C" { } (#212)'; Files = @{ 'avpx/game/level-objects/game.h' = "extern `"C`" {`n`tvoid HudsonTest_Send(int a);`n}`n"; 'avpx/game/main/game.cpp' = $gameMore + "`nvoid HudsonTest_Send(int a)`n{`n`tSend(a);`n}`n" }; Passes = $letThrough },
    @{ What = 'a way in that starts by doing something is refused'; Files = (With-WayIn "void Hudson_Go()`n{`n`tDoIt();`n}" 'Hudson_Go();'); Reason = "avpx/game/main/game.cpp line 13 names Hudson_Go, $notAsleep (avpx/testing/hudson/hudson.cpp line 28)" },
    @{ What = 'and one whose check gives up only with something else too (&&)'; Files = (With-WayIn "void Hudson_Go()`n{`n`tif (!HudsonRunIsOn && plan.x)`n`t{`n`t`treturn;`n`t}`n`n`tDoIt();`n}" 'Hudson_Go();'); Reason = "avpx/game/main/game.cpp line 13 names Hudson_Go, $notAsleep (avpx/testing/hudson/hudson.cpp line 28)" },
    @{ What = 'and "return HudsonRunIsOn && a || b;", which gives b without a run'; Files = (With-WayIn "bool Hudson_Is()`n{`n`treturn HudsonRunIsOn && a || b;`n}" 'if (Hudson_Is()) { }'); Reason = "avpx/game/main/game.cpp line 13 names Hudson_Is, $notAsleep (avpx/testing/hudson/hudson.cpp line 28)" },
    @{ What = 'and a body inside "if (HudsonRunIsOn ...)" with more after it'; Files = (With-WayIn "void Hudson_Over()`n{`n`tif (HudsonRunIsOn)`n`t{`n`t`tEndIt();`n`t}`n`n`tDoIt();`n}" 'Hudson_Over();'); Reason = "avpx/game/main/game.cpp line 13 names Hudson_Over, $notAsleep (avpx/testing/hudson/hudson.cpp line 28)" },
    @{ What = 'HudsonRunIsOn starting true is refused'; Files = (With-Changed 'avpx/testing/hudson/hudson.cpp' 'bool HudsonRunIsOn = false;' 'bool HudsonRunIsOn = true;'); Reason = 'HudsonRunIsOn must be defined once, as bool HudsonRunIsOn = false; it is: avpx/testing/hudson/hudson.cpp line 1: bool HudsonRunIsOn = true;' },
    @{ What = 'the game turning HudsonRunIsOn on is refused'; Files = @{ 'avpx/game/main/game.cpp' = $gameMore + "`nvoid Cheat()`n{`n`tHudsonRunIsOn = true;`n}`n" }; Reason = 'avpx/game/main/game.cpp line 13 changes HudsonRunIsOn: only Hudson_ReadCommandLine may, once, to true' },
    @{ What = 'a run asked for without the first check is refused'; Files = (With-Changed 'avpx/testing/hudson/hudson.cpp' "`tif (!HudsonPlan_IsAskedFor(commandLine))`n`t{`n`t`treturn;`n`t}`n`n" ''); Reason = 'Hudson_ReadCommandLine (avpx/testing/hudson/hudson.cpp line 3) must start by giving up unless HudsonPlan_IsAskedFor(commandLine)' },
    @{ What = 'a run turned on before the folder is checked is refused'; Files = (With-Changed 'avpx/testing/hudson/hudson.cpp' "`tif (!HudsonPlan_FolderIsAllowed(commandLine))`n`t{`n`t`tTerminateProcess(0, 1);`n`t}`n`n`tHudsonRunIsOn = true;" "`tHudsonRunIsOn = true;`n`n`tif (!HudsonPlan_FolderIsAllowed(commandLine))`n`t{`n`t`tTerminateProcess(0, 1);`n`t}"); Reason = "Hudson_ReadCommandLine (avpx/testing/hudson/hudson.cpp line 3) must check the folder, and end the game if it's one a run mustn't touch, before HudsonRunIsOn = true" },
    @{ What = 'a run asked for with -dev alone is refused'; Files = (With-Changed 'avpx/testing/hudson/hudson_plan.cpp' ' && CommandLineHasWord(commandLine, "-hudson")' ''); Reason = 'HudsonPlan_IsAskedFor must be defined once, as: return CommandLineHasWord(commandLine, "-dev") && CommandLineHasWord(commandLine, "-hudson");' },
    @{ What = 'the game calling a HudsonTest_ function of its own is refused'; Files = @{ 'avpx/game/main/game.cpp' = $gameMore + "`nvoid HudsonTest_Send(int a)`n{`n`tSend(a);`n}`n`nvoid Other()`n{`n`tHudsonTest_Send(1);`n}`n" }; Reason = "avpx/game/main/game.cpp line 18 calls HudsonTest_Send, which only Hudson's own files may call" },
    @{ What = 'and calling one with "return" in front, which looked like a declaration (#212)'; Files = @{ 'avpx/game/main/game.cpp' = $gameMore + "`nint HudsonTest_Count()`n{`n`treturn 1;`n}`n`nint Other()`n{`n`treturn HudsonTest_Count();`n}`n" }; Reason = "avpx/game/main/game.cpp line 18 calls HudsonTest_Count, which only Hudson's own files may call" },
    @{ What = 'and with "else" in front (#212)'; Files = @{ 'avpx/game/main/game.cpp' = $gameMore + "`nvoid HudsonTest_Send(int a)`n{`n`tSend(a);`n}`n`nvoid Other(int a)`n{`n`tif (a) { }`n`telse HudsonTest_Send(1);`n}`n" }; Reason = "avpx/game/main/game.cpp line 19 calls HudsonTest_Send, which only Hudson's own files may call" },
    @{ What = 'and with "do" in front (#212)'; Files = @{ 'avpx/game/main/game.cpp' = $gameMore + "`nvoid HudsonTest_Send(int a)`n{`n`tSend(a);`n}`n`nvoid Other()`n{`n`tdo HudsonTest_Send(1);`n`twhile (0);`n}`n" }; Reason = "avpx/game/main/game.cpp line 18 calls HudsonTest_Send, which only Hudson's own files may call" },
    @{ What = 'the game turning on one of its variables is refused'; Files = @{ 'avpx/testing/hudson/hudson.cpp' = $hudsonMore + "`nbool HudsonMarineIsOn = false;`n"; 'avpx/game/main/game.cpp' = $gameMore + "`nvoid Cheat()`n{`n`tHudsonMarineIsOn = true;`n}`n" }; Reason = "avpx/game/main/game.cpp line 13 changes HudsonMarineIsOn: outside Hudson's files it may only be read, or set back to false" },
    @{ What = 'and turning it on after "else", which looked like its definition (#212)'; Files = @{ 'avpx/testing/hudson/hudson.cpp' = $hudsonMore + "`nbool HudsonMarineIsOn = false;`n"; 'avpx/game/main/game.cpp' = $gameMore + "`nvoid Cheat(int a)`n{`n`tif (a) { }`n`telse HudsonMarineIsOn = true;`n}`n" }; Reason = "avpx/game/main/game.cpp line 14 changes HudsonMarineIsOn: outside Hudson's files it may only be read, or set back to false" },
    @{ What = 'and after "return" (#212)'; Files = @{ 'avpx/testing/hudson/hudson.cpp' = $hudsonMore + "`nbool HudsonMarineIsOn = false;`n"; 'avpx/game/main/game.cpp' = $gameMore + "`nbool Cheat()`n{`n`treturn HudsonMarineIsOn = true;`n}`n" }; Reason = "avpx/game/main/game.cpp line 13 changes HudsonMarineIsOn: outside Hudson's files it may only be read, or set back to false" },
    @{ What = 'and a local of the same name inside a game function, started on (#212)'; Files = @{ 'avpx/testing/hudson/hudson.cpp' = $hudsonMore + "`nbool HudsonMarineIsOn = false;`n"; 'avpx/game/main/game.cpp' = $gameMore + "`nvoid Cheat()`n{`n`tbool HudsonMarineIsOn = true;`n`tUse(HudsonMarineIsOn);`n}`n" }; Reason = "avpx/game/main/game.cpp line 13 changes HudsonMarineIsOn: outside Hudson's files it may only be read, or set back to false" },
    @{ What = 'one of its variables starting on is refused'; Files = @{ 'avpx/testing/hudson/hudson.cpp' = $hudsonMore + "`nbool HudsonMarineIsOn = true;`n"; 'avpx/game/main/game.cpp' = $gameMore + "`nvoid Look()`n{`n`tif (HudsonMarineIsOn) { }`n}`n" }; Reason = "HudsonMarineIsOn (avpx/testing/hudson/hudson.cpp line 28) starts as true: Hudson's variables must start off (false, 0, -1 or nothing)" },
    @{ What = 'a macro of its used by the game is refused'; Files = @{ 'avpx/testing/hudson/hudson.h' = "#define HudsonDoIt() DoIt()`n"; 'avpx/game/main/game.cpp' = $gameMore + "`nvoid Other()`n{`n`tHudsonDoIt();`n}`n" }; Reason = "avpx/game/main/game.cpp line 13 uses the macro HudsonDoIt: a macro of Hudson's can hide code, so the game mustn't use one" },
    @{ What = 'a type of its with code of its own used by the game is refused'; Files = @{ 'avpx/testing/hudson/hudson.h' = "struct HudsonThing`n{`n`tint a;`n`tvoid Go();`n};`n"; 'avpx/game/main/game.cpp' = $gameMore + "`nvoid Other()`n{`n`tHudsonThing thing;`n}`n" }; Reason = "avpx/game/main/game.cpp line 13 uses HudsonThing, a type of Hudson's with code of its own: the game may only use Hudson's types that hold nothing but values" },
    @{ What = 'a name the check can''t place is refused'; Files = @{ 'avpx/game/main/game.cpp' = $gameMore + "`nvoid Other()`n{`n`tHudsonSomething(1);`n}`n" }; Reason = "avpx/game/main/game.cpp line 13 names HudsonSomething, and this check can't tell what it is, so it can't say a player's game won't run it" },
    @{ What = 'an object of its built before WinMain, whose making runs code, is refused'; Files = @{ 'avpx/testing/hudson/hudson_nav.h' = "class HudsonMap`n{`npublic:`n`tHudsonMap();`n};`n"; 'avpx/testing/hudson/hudson_nav.cpp' = "static HudsonMap theWholeMap;`n" }; Reason = "avpx/testing/hudson/hudson_nav.cpp line 1: theWholeMap, a HudsonMap, is built before the game starts, and making one runs code of Hudson's that nobody has read for this" },
    @{ What = 'a value kept by its file worked out by a call is refused'; Files = @{ 'avpx/testing/hudson/hudson_nav.cpp' = "static double startedAt = SecondsNow();`n`nstatic void Steer(int x, int stopsShort = 0)`n{`n}`n" }; Reason = 'avpx/testing/hudson/hudson_nav.cpp line 1: a value kept by the file is worked out by calling SecondsNow, before the game starts' }
)

foreach ($case in $hudsonCases)
{
    Make-HudsonRepository $case.Files

    if ($case.ContainsKey('Passes'))
    {
        $result = Run-Script 'check-hudson-asleep.ps1' @('-Repository', $work)
        Check ($result.Code -eq 0 -and $result.Text.Contains($case.Passes)) "$($case.What). It said: $($result.Text)"
    }
    else
    {
        Expect-Refused 'check-hudson-asleep.ps1' @('-Repository', $work) $case.Reason $case.What
    }
}

# --- SAY MARKS (Bishop for the owner, 2026-11-21: "if I say 'stuck' in SAY log do you see it"). While he plays, -dev -saymarks lets the lane
# probe WATCH his game with no run of Hudson's: SayMarksAreOn, a second switch, turned on only by its own reader from both words. It extends a
# security rule, so the check holds it to the same rules as HudsonRunIsOn, and more: it may be read only as the first check of the few
# functions the check lists as watch-only (they only read the game and write the log), never by anything that acts (Hudson's play, its
# supply, immortality, stock forcing, standat, a time end, a menu, window or video call), which stays asleep on HudsonRunIsOn alone. Added
# 2026-11-21 by Melanikus (Frost) for the AvP port.
$sayGood = (@(
    'bool SayMarksAreOn = false;',
    '',
    'bool HudsonSayMarks_IsAskedFor(const char *commandLine)',
    '{',
    "`treturn CommandLineHasWord(commandLine, `"-dev`") && CommandLineHasWord(commandLine, `"-saymarks`");",
    '}',
    '',
    'void HudsonSayMarks_ReadCommandLine(const char *commandLine)',
    '{',
    "`tif (!HudsonSayMarks_IsAskedFor(commandLine))",
    "`t{",
    "`t`treturn;",
    "`t}",
    '',
    "`tSayMarksAreOn = true;",
    '}',
    '',
    'void HudsonSayMarks_Said(const char *words)',
    '{',
    "`tif (!SayMarksAreOn)",
    "`t{",
    "`t`treturn;",
    "`t}",
    '',
    "`tWrite(words);",
    '}',
    '',
    'void HudsonLanes_AlienAfter(int a)',
    '{',
    "`tif (!HudsonRunIsOn && !SayMarksAreOn)",
    "`t{",
    "`t`treturn;",
    "`t}",
    '',
    "`tLook(a);",
    '}',
    '') -join "`n")
$sayGame = $gameMore + "`nvoid Say(const char *w)`n{`n`tHudsonSayMarks_ReadCommandLine(w);`n`tHudsonSayMarks_Said(w);`n`tHudsonLanes_AlienAfter(1);`n}`n"
$sayRead = "reads SayMarksAreOn: only the first check of one of the watch-only functions this check lists may"

function With-SayMarks([hashtable]$more)
{
    $files = @{ 'avpx/testing/hudson/hudson_saymarks.cpp' = $sayGood; 'avpx/game/main/game.cpp' = $sayGame }
    foreach ($name in $more.Keys) { $files[$name] = $more[$name] }
    return $files
}

$sayCases = @(
    @{ What = 'SAY marks that start asleep, watching only through a listed function, are let through'; Files = (With-SayMarks @{}); Passes = "A player's game can't run Hudson: 5 of its names are used by the game, each one checked." },
    @{ What = 'SayMarksAreOn starting true is refused'; Files = (With-SayMarks @{ 'avpx/testing/hudson/hudson_saymarks.cpp' = $sayGood.Replace('bool SayMarksAreOn = false;', 'bool SayMarksAreOn = true;') }); Reason = 'SayMarksAreOn must be defined once, as bool SayMarksAreOn = false; it is: avpx/testing/hudson/hudson_saymarks.cpp line 1: bool SayMarksAreOn = true;' },
    @{ What = 'the game turning SayMarksAreOn on is refused'; Files = (With-SayMarks @{ 'avpx/game/main/game.cpp' = $sayGame + "`nvoid Cheat()`n{`n`tSayMarksAreOn = true;`n}`n" }); Reason = "avpx/game/main/game.cpp line 20 names SayMarksAreOn: only Hudson's files may name it" },
    @{ What = 'and the game only reading it'; Files = (With-SayMarks @{ 'avpx/game/main/game.cpp' = $sayGame + "`nvoid Look()`n{`n`tif (SayMarksAreOn) { }`n}`n" }); Reason = "avpx/game/main/game.cpp line 20 names SayMarksAreOn: only Hudson's files may name it" },
    @{ What = 'SayMarksAreOn turned on outside its reader is refused'; Files = (With-SayMarks @{ 'avpx/testing/hudson/hudson_saymarks.cpp' = $sayGood + "`nvoid HudsonSayMarks_Other()`n{`n`tSayMarksAreOn = true;`n}`n" }); Reason = 'avpx/testing/hudson/hudson_saymarks.cpp line 40 changes SayMarksAreOn: only HudsonSayMarks_ReadCommandLine may, once, to true' },
    @{ What = 'SAY marks turned on without the first check are refused'; Files = (With-SayMarks @{ 'avpx/testing/hudson/hudson_saymarks.cpp' = $sayGood.Replace("`tif (!HudsonSayMarks_IsAskedFor(commandLine))`n`t{`n`t`treturn;`n`t}`n`n", '') }); Reason = 'HudsonSayMarks_ReadCommandLine (avpx/testing/hudson/hudson_saymarks.cpp line 8) must start by giving up unless HudsonSayMarks_IsAskedFor(commandLine)' },
    @{ What = 'SAY marks asked for with -dev alone are refused'; Files = (With-SayMarks @{ 'avpx/testing/hudson/hudson_saymarks.cpp' = $sayGood.Replace(' && CommandLineHasWord(commandLine, "-saymarks")', '') }); Reason = 'HudsonSayMarks_IsAskedFor must be defined once, as: return CommandLineHasWord(commandLine, "-dev") && CommandLineHasWord(commandLine, "-saymarks");' },
    @{ What = 'and with -saymarks alone'; Files = (With-SayMarks @{ 'avpx/testing/hudson/hudson_saymarks.cpp' = $sayGood.Replace('CommandLineHasWord(commandLine, "-dev") && ', '') }); Reason = 'HudsonSayMarks_IsAskedFor must be defined once, as: return CommandLineHasWord(commandLine, "-dev") && CommandLineHasWord(commandLine, "-saymarks");' },
    @{ What = 'a way in that is not on the watch-only list starting "if (!HudsonRunIsOn && !SayMarksAreOn)" is refused'; Files = (With-SayMarks @{ 'avpx/testing/hudson/hudson.cpp' = $hudsonMore + "`nvoid Hudson_Go()`n{`n`tif (!HudsonRunIsOn && !SayMarksAreOn)`n`t{`n`t`treturn;`n`t}`n`n`tIsImmortal = 1;`n}`n"; 'avpx/game/main/game.cpp' = $sayGame + "`nvoid More()`n{`n`tHudson_Go();`n}`n" }); Reason = "avpx/testing/hudson/hudson.cpp line 30 $sayRead" },
    @{ What = 'Hudson acting on SayMarksAreOn is refused'; Files = (With-SayMarks @{ 'avpx/testing/hudson/hudson.cpp' = $hudsonMore.Replace("`tDoIt();", "`tif (SayMarksAreOn)`n`t{`n`t`tIsImmortal = 1;`n`t}") }); Reason = "avpx/testing/hudson/hudson.cpp line 25 $sayRead" },
    @{ What = 'a watch-only function whose check gives up only with something else too is refused'; Files = (With-SayMarks @{ 'avpx/testing/hudson/hudson_saymarks.cpp' = $sayGood.Replace("`tif (!HudsonRunIsOn && !SayMarksAreOn)`n", "`tif (!HudsonRunIsOn && !SayMarksAreOn && plan.x)`n") }); Reason = "avpx/testing/hudson/hudson_saymarks.cpp line 30 $sayRead" }
)

foreach ($case in $sayCases)
{
    Make-HudsonRepository $case.Files

    if ($case.ContainsKey('Passes'))
    {
        $result = Run-Script 'check-hudson-asleep.ps1' @('-Repository', $work)
        Check ($result.Code -eq 0 -and $result.Text.Contains($case.Passes)) "$($case.What). It said: $($result.Text)"
    }
    else
    {
        Expect-Refused 'check-hudson-asleep.ps1' @('-Repository', $work) $case.Reason $case.What
    }
}

# Hudson's files marked hidden are still read (the same blind spot as in the row for a hidden file with a name lookup, in the online rows): without -Force the check read none of them
Make-HudsonRepository @{}
foreach ($name in $hudsonGood.Keys) { [System.IO.File]::SetAttributes((Join-Path $work $name), [System.IO.FileAttributes]::Hidden) }
$result = Run-Script 'check-hudson-asleep.ps1' @('-Repository', $work)
Check ($result.Code -eq 0 -and $result.Text.Contains("A player's game can't run Hudson: 2 of its names are used by the game, each one checked.")) "Hudson's files are read though they are marked hidden. It said: $($result.Text)"

# No Hudson at all, as in a commit from before it came in, is let through
Make-GoodRepository
Write-GameFoldersFile
$result = Run-Script 'check-hudson-asleep.ps1' @('-Repository', $work)
Check ($result.Code -eq 0 -and $result.Text.Contains("None of Hudson is in this commit, so a player's game can't run it.")) "no Hudson at all is let through. It said: $($result.Text)"

# The real repository, as it is now: only what git tracks, so that nothing built beside it counts. If this is ever refused, a way into Hudson
# that a player's game could reach has come into the repository, or the check has started to refuse something that's asleep.
Clear-Work

foreach ($tracked in @(& git -C $repository ls-files))
{
    $from = Join-Path $repository $tracked

    if (Test-Path -LiteralPath $from -PathType Leaf)
    {
        $to = Join-Path $work $tracked
        New-Item -ItemType Directory -Force (Split-Path -Parent $to) | Out-Null
        Copy-Item -LiteralPath $from -Destination $to -Force
    }
}

$result = Run-Script 'check-hudson-asleep.ps1' @('-Repository', $work)
Check ($result.Code -eq 0 -and $result.Text.Contains($letThrough)) "the real repository's Hudson stays asleep in a player's game. It said: $($result.Text)"

# --- check-online-play.ps1: the owner's rulings (2026-11-09 and 2026-11-10) that a player's game plays online only the safe way: only with
# the servers its servers.cfg names, only by protocol version 2, only sealed, and never plain. Each way it can be broken is refused,
# for its own rule's reason, and each safe way of writing it is let through. The model is the smallest such game, in the real code's
# forms. Written 2026-11-10 by Melanikus for the AvP port (#175 PR 3b), in place of check-servers-dev-only.ps1's cases.
$onlineGood = @{ 'avpx/engine/network/networking.h' = (@'
const int kMultiplayerVersion = 116;
'@ + "`n"); 'avpx/engine/network/net_host.cpp' = (@'
ENetHost *Net_MakeENetHost(const ENetAddress *address, size_t connections, size_t mostMessageBytes, enet_uint32 incomingBandwidth, enet_uint32 outgoingBandwidth)
{
	ENetHost *const host = enet_host_create(address, connections, kNetChannels, incomingBandwidth, outgoingBandwidth);
	return host;
}
'@ + "`n"); 'avpx/engine/network/networking.cpp' = (@'
static bool RelayControlDatagram(uint16_t fromPort, const uint8_t *data, size_t size, uint32_t now)
{
	return true;
}

static void RelayV2TakeOpened(uint32_t now)
{
	RelayControlDatagram(opened[0].fromPort, opened[0].message, kBytes, now);
}

static void LoopbackOnlyAddress(ENetAddress *address)
{
	ENetSocket const probe = enet_socket_create(ENET_SOCKET_TYPE_DATAGRAM);
	enet_socket_connect(probe, &to);
	enet_socket_destroy(probe);
}

static int ENET_CALLBACK NothingIntercept(ENetHost *on, ENetEvent *event)
{
	return 1;
}

static int ENET_CALLBACK RelayIntercept(ENetHost *on, ENetEvent *event)
{
	if (relayV2Step != kRelayV2None)
	{
		return RelayEndToEndHeard(on, now);
	}

	relayStrangersDropped++;
	return 1;
}

static bool RelayHostStart(const char **why)
{
	int const line = RelayList_HostLine();

	if (line < 0)
	{
		*why = kNoServerChosen;
		return false;
	}

	if (!host || !RelayLookUp(line, &relayCandidates[0]))
	{
		return false;
	}

	if (!RelayV2Begin(relayCandidates[0], line, NULL, true, why))
	{
		return false;
	}

	host->intercept = RelayIntercept;
	host->sendHook = RelaySealedSend;
	return true;
}

static void RelayHostGiveUp(const char *reason)
{
	if (host)
	{
		host->intercept = NothingIntercept;
	}

	RelayHostNews(kNetRelayHostEnded, reason);
}

static bool RelayLookUp(int line, ENetAddress *out)
{
	uint32_t address = 0;
	int port = 0;

	if (!RelayList_RelayOf(line, &address, &port) || port < 1)
	{
		return false;
	}

	out->host = address;
	out->port = static_cast<uint16_t>(port);
	return true;
}

static bool RelayV2Begin(const ENetAddress &relay, int line, const char *region, bool times, const char **why)
{
	if (!RelayList_AskForRelayKeysOn(line, region))
	{
		*why = "the relay's keys couldn't be asked for";
		return false;
	}

	relayV2Address = relay;
	relayV2Line = line;
	return true;
}

static int RelayV2Turn(ENetHost *on, uint32_t now, const char **why)
{
	const char *listWhy = NULL;
	int keysLine = -1;
	char keysRegion[kRelayListRegionLetters + 1] = "";
	int const came = RelayList_RelayKeysCameOn(&keysLine, keysRegion, relayV2Keys.p384, relayV2Keys.kem, &asksPassword, &wantsPlayerId, &listWhy);

	if (came != kRelayKeysCame || keysLine != relayV2Line)
	{
		*why = listWhy;
		return kRelayV2None;
	}

	return kRelayV2Ready;
}

static uint16_t RelayHandshake(int line, const char *region, const char *code)
{
	const char *channelWhy = NULL;
	return RelayV2Begin(relayAddress, line, region, false, &channelWhy) ? 27501 : 0;
}

static uint16_t RelayJoin(int line, const char *region, const char *code)
{
	relayJoinFailedWhy = kNetRelayNoRelay;
	relayEndToEndJoinFailed = NULL;
	return RelayLookUp(line, &relayAddress) ? RelayHandshake(line, region, code) : 0;
}

bool Net_AddRelaySession(const RelayListGame &game, int line)
{
	if (line < 0 || line >= RelayList_LineCount())
	{
		return false;
	}

	return AddRelaySession(line, game.code, game.region);
}

NetResult Net_HostGame(char *playerName, char *sessionName, int species, uint16_t gameStyle, uint16_t level)
{
	bool const online = !netGameData.skirmishMode;

	if (online && RelayList_HostLine() < 0)
	{
		return NET_FAIL;
	}

	const char *notAgreedWhy = NULL;

	if (online && Net_ServerState(&notAgreedWhy) == kNetServerNeedsYes)
	{
		return NET_FAIL;
	}

	if (!netGameData.skirmishMode)
	{
		host = Net_MakeENetHost(&ServerAddress, kMostClients, kMostMessageBytes, 0, 0);

		if (NULL == host)
		{
			return NET_FAIL;
		}

		if (OnTheRemoteRoute(ServerAddress))
		{
			host->intercept = RelayIntercept;
		}

		const char *notOnline = NULL;

		if (!RelayHostStart(&notOnline))
		{
			enet_host_destroy(host);
			host = NULL;
			return NET_FAIL;
		}

		Con_PrintMessage("net: this game won't answer searches on this network while it goes through a relay {");
	}

	return NET_OK;
}

NetResult Net_ConnectToSession(int sessionNumber, char *playerName)
{
	ServerAddress.host = SessionData[sessionNumber].host;

	if (!SessionData[sessionNumber].throughRelay)
	{
		return NET_FAIL;
	}

	host = Net_MakeENetHost(NULL, 1, kMostMessageBytes, 0, 0);

	if (NetLoopbackOnly && OnTheRemoteRoute(ourAddress))
	{
		host->intercept = RelayIntercept;
	}

	if (SessionData[sessionNumber].throughRelay)
	{
		uint16_t const relayPort = RelayJoin(SessionData[sessionNumber].serverLine, SessionData[sessionNumber].relayRegion, SessionData[sessionNumber].relayCode);

		if (relayPort == 0)
		{
			enet_host_destroy(host);
			return NET_FAIL;
		}

		relayEndToEndJoinFailed = RelayEndToEndJoin(SessionData[sessionNumber].relayRegion, relayPort, SessionData[sessionNumber].relayHostId);

		if (relayEndToEndJoinFailed)
		{
			enet_host_destroy(host);
			return NET_FAIL;
		}
	}

	ServerPeer = enet_host_connect(host, &ServerAddress, kNetChannels, 0);
	return NET_OK;
}

void Net_FindAvPSessions()
{
	NumberOfSessionsFound = 0;
}
'@ + "`n"); 'avpx/engine/network/servers_cfg.cpp' = (@'
bool ServersCfg_IsShipped(const ServersCfgServer &line, const ServersCfgFileRead &shipped)
{
	for (int i = 0; i < shipped.serverCount && i < kServersCfgMostLines; i++)
	{
		ServersCfgServer const &ours = shipped.servers[i];

		if (ours.address == line.address && ours.listPort == line.listPort && ours.relayPort == line.relayPort &&
			memcmp(ours.fingerprint, line.fingerprint, kServersCfgFingerprintBytes) == 0)
		{
			return true;
		}
	}

	return false;
}
'@ + "`n"); 'avpx/engine/network/relay_list.cpp' = (@'
namespace
{
	struct Shared
	{
		CRITICAL_SECTION lock;
		HANDLE wake;
		wchar_t server[64];
		INTERNET_PORT port;
		uint8_t lineFingerprint[kNetServerFingerprintBytes];
		uint32_t relayAddress;
		int keyState;
		uint8_t goodKey[kNetServerFingerprintMostKeyBytes];
		size_t goodKeySize;
		KeyCheck firstCheck;
		KeyCheck laterCheck;
		int newsNumber;
		const char *serverWhy;
		char keysAnswer[4096];
		char gamesAnswer[65536];
		int visitCount;
		ServersCfgServer visitLines[kRelayListMostVisits];
		int visitPlaces[kRelayListMostVisits];
		int lineStates[kServersCfgMostLines];
		bool keysWanted;
		int keysPlace;
		ServersCfgServer keysLine;
		const char *keysWhy;
		bool hostWanted;
		int hostPlace;
		ServersCfgServer hostLine;
	};

	Shared *shared = NULL;
	Shared *hostServer = NULL;
	int hostServerPlace = -1;
	int hostChoice = -1;
	int hostRoomLine = -1;
	ServersTrustYeses yeses = {};
	ServersTrustYeses hudsonRunYeses = {};

	bool ThisBuildPlaysOnline(void)
	{
#if defined(AVPX_ONLINE_PLAY)
		return true;
#else
		return false;
#endif
	}

	const ServersCfgServer *Server(void)
	{
		static ServersCfgFileRead file;

		if (!ThisBuildPlaysOnline())
		{
			file.serverCount = 0;
		}
		else
		{
			ServersCfg_ReadTheGames(&file);
		}

		return file.serverCount > 0 ? &file.servers[0] : NULL;
	}

	void Tell(Shared *s, const char *news)
	{
		if (!news || !s)
		{
			return;
		}

		EnterCriticalSection(&s->lock);
		s->newsNumber++;
		LeaveCriticalSection(&s->lock);
	}

	const char *CantUse(Shared *s, const char *why)
	{
		EnterCriticalSection(&s->lock);
		s->serverWhy = why;
		LeaveCriticalSection(&s->lock);
		return why;
	}

	int KeyStateOf(Shared *s)
	{
		EnterCriticalSection(&s->lock);
		int const state = s->keyState;
		LeaveCriticalSection(&s->lock);
		return state;
	}

	void CALLBACK CheckTheKey(HINTERNET request, DWORD_PTR context, DWORD status, LPVOID, DWORD)
	{
		KeyCheck *const check = reinterpret_cast<KeyCheck *>(context);

		if (status != WINHTTP_CALLBACK_STATUS_SENDING_REQUEST || !check || check->closed || !check->owner)
		{
			return;
		}

		Shared const *const server = check->owner;
		bool const read = ReadTheKey(request, check);

		if (check->keepIt)
		{
			check->matched = read;
		}
		else
		{
			bool const sameSize = read && check->shownSize == server->goodKeySize;
			uint8_t differences = 0;

			for (size_t i = 0; sameSize && i < check->shownSize; i++)
			{
				differences |= static_cast<uint8_t>(check->shown[i] ^ server->goodKey[i]);
			}

			check->matched = sameSize && differences == 0;
		}

		if (!check->matched)
		{
			check->closed = true;
			WinHttpCloseHandle(request);
		}
	}

	Answer CallChecked(Shared *s, const wchar_t *method, const wchar_t *path, const char *body, char *answer, size_t room, KeyCheck &check)
	{
		Answer a = { false, 0, kCantStart, 0, -1 };
		check.owner = s;
		int const keyNow = KeyStateOf(s);

		// Nothing at all through a state with no line, nothing to a server whose keys didn't match its line
		if (keyNow == kKeyNoLine)
		{
			return a;
		}

		if (keyNow == kKeyRefused || (!check.keepIt && keyNow != kKeyGood))
		{
			return a;
		}

		HINTERNET session = WinHttpOpen(L"AVPx", 0, NULL, NULL, 0);
		HINTERNET connection = WinHttpConnect(session, s->server, s->port, 0);
		HINTERNET request = WinHttpOpenRequest(connection, method, path, NULL, NULL, NULL, WINHTTP_FLAG_SECURE);

		if (WinHttpSetStatusCallback(request, CheckTheKey, WINHTTP_CALLBACK_FLAG_SEND_REQUEST, 0) == WINHTTP_INVALID_STATUS_CALLBACK)
		{
			return a;
		}

		BOOL const sent = body
			? WinHttpSendRequest(request, L"Content-Type: application/json\r\n", static_cast<DWORD>(-1), NULL, 0, 1, reinterpret_cast<DWORD_PTR>(&check))
			: WinHttpSendRequest(request, NULL, 0, NULL, 0, 0, reinterpret_cast<DWORD_PTR>(&check));

		if (!check.matched)
		{
			return a;
		}

		DWORD written = 0;
		bool const bodyWent = sent && (!body || WinHttpWriteData(request, body, 1, &written));
		a.worked = bodyWent && WinHttpReceiveResponse(request, NULL);
		return a;
	}

	const char *CheckTheServer(Shared *s)
	{
		int const keyNow = KeyStateOf(s);

		if (keyNow == kKeyNoLine)
		{
			return "no server";
		}

		if (keyNow != kKeyNotChecked)
		{
			return keyNow == kKeyGood ? NULL : "the keys don't match";
		}

		KeyCheck &first = s->firstCheck;
		memset(&first, 0, sizeof(first));
		first.keepIt = true;
		Answer const a = CallChecked(s, L"GET", L"/v1/relay-keys", NULL, s->keysAnswer, sizeof(s->keysAnswer), first);

		if (!a.worked)
		{
			Tell(s, a.why);
			return CantUse(s, a.why);
		}

		bool const good = NetServerFingerprint_IsTheLines(first.shown, first.shownSize, &keys, s->lineFingerprint);

		if (good)
		{
			memcpy(s->goodKey, first.shown, first.shownSize);
			s->goodKeySize = first.shownSize;
		}

		s->keyState = good ? kKeyGood : kKeyRefused;
		return good ? NULL : "the keys don't match";
	}

	Answer Call(Shared *s, const wchar_t *method, const wchar_t *path, const char *body, char *answer, size_t room)
	{
		const char *const unchecked = CheckTheServer(s);

		if (unchecked)
		{
			Answer const none = { false, 0, unchecked, 0, -1 };
			return none;
		}

		KeyCheck &check = s->laterCheck;
		memset(&check, 0, sizeof(check));
		check.keepIt = false;
		return CallChecked(s, method, path, body, answer, room, check);
	}

	Shared *NewServer(const ServersCfgServer &line);
	void ForgetTheVisit(Shared *visit);

	void ForgetTheHostLine(void)
	{
		if (hostServer)
		{
			ForgetTheVisit(hostServer);
		}

		hostServer = NULL;
		hostServerPlace = -1;
	}

	void UseTheHostLine(int place, const ServersCfgServer &line)
	{
		if (hostServer && hostServerPlace == place)
		{
			return;
		}

		ForgetTheHostLine();
		hostServer = NewServer(line);
		hostServerPlace = hostServer ? place : -1;
	}

	bool SendTheListing(const char *body)
	{
		if (!hostServer)
		{
			Tell(shared, "no line to host on");
			return false;
		}

		Answer const a = Call(hostServer, L"POST", L"/v1/games", body, hostAnswer, sizeof(hostAnswer));
		return a.worked;
	}

	const char *VisitTheLine(Shared *visit, int *count)
	{
		*count = 0;
		Answer const a = Call(visit, L"GET", L"/v1/games", NULL, visit->gamesAnswer, sizeof(visit->gamesAnswer));

		if (!a.worked)
		{
			return a.why;
		}

		*count = 1;
		return NULL;
	}

	void PassOnTheNews(const Shared *visit, int lineNumber)
	{
		for (int n = 0; n < visit->newsNumber; n++)
		{
			Tell(shared, "a visit's news");
		}
	}

	void VisitEveryLine(void)
	{
		ServersCfgServer lines[kRelayListMostVisits];
		int places[kRelayListMostVisits];
		EnterCriticalSection(&shared->lock);
		int const count = shared->visitCount;
		memcpy(lines, shared->visitLines, sizeof(lines));
		memcpy(places, shared->visitPlaces, sizeof(places));
		LeaveCriticalSection(&shared->lock);

		for (int v = 0; v < count; v++)
		{
			int const place = places[v] >= 0 && places[v] < kServersCfgMostLines ? places[v] : -1;
			Shared *const visit = place >= 0 ? NewServer(lines[v]) : NULL;
			int got = 0;
			const char *const why = visit ? VisitTheLine(visit, &got) : kCantStart;

			if (place >= 0)
			{
				EnterCriticalSection(&shared->lock);
				shared->lineStates[place] = why ? kRelayLineNoAnswer : kRelayLineAnswered;
				LeaveCriticalSection(&shared->lock);
			}

			if (visit)
			{
				PassOnTheNews(visit, lines[v].lineNumber);
				ForgetTheVisit(visit);
			}
		}
	}

	void ReadTheRelayKeysOn(int place, const ServersCfgServer &line, const char *region, int asking)
	{
		Shared *const visit = NewServer(line);
		const char *const why = visit ? CheckTheServer(visit) : kCantStart;

		EnterCriticalSection(&shared->lock);
		shared->keysWhy = why;
		LeaveCriticalSection(&shared->lock);

		if (visit)
		{
			PassOnTheNews(visit, line.lineNumber);
			ForgetTheVisit(visit);
		}
	}

	DWORD WINAPI ListThread(void *)
	{
		for (;;)
		{
			WaitForSingleObject(shared->wake, INFINITE);

			EnterCriticalSection(&shared->lock);
			bool const host = shared->hostWanted;
			shared->hostWanted = false;
			int const hostPlace = shared->hostPlace;
			ServersCfgServer const hostLine = shared->hostLine;
			bool const keys = shared->keysWanted;
			shared->keysWanted = false;
			char keysRegion[kRelayListRegionLetters + 1];
			memcpy(keysRegion, shared->keysRegion, sizeof(keysRegion));
			int const keysAsking = shared->keysAsked;
			int const keysPlace = shared->keysPlace;
			ServersCfgServer const keysLine = shared->keysLine;
			LeaveCriticalSection(&shared->lock);

			if (host)
			{
				UseTheHostLine(hostPlace, hostLine);
				SendTheListing("{}");
			}

			if (keys)
			{
				ReadTheRelayKeysOn(keysPlace, keysLine, keysRegion, keysAsking);
			}

			VisitEveryLine();
		}
	}
}

static const char kShippedServers[] =
	"203.0.113.7  bb0e2958dade79033a90f34811c84837b404708cc004c5b1d37d9a26f28d663e  New York\n";

static const ServersCfgFileRead &ShippedServers()
{
	static ServersCfgFileRead shipped;
	static bool shippedRead = false;

	if (!shippedRead)
	{
		shippedRead = true;
		ServersCfg_Read(kShippedServers, sizeof(kShippedServers) - 1, &shipped);
	}

	return shipped;
}

namespace
{
	bool TheLineIsAgreed(const ServersCfgServer &line)
	{
		if (ServersCfg_IsShipped(line, ShippedServers()))
		{
			return true;
		}

		if (HudsonRunIsOn)
		{
			return true;
		}

		uint8_t hash[kServersTrustHashBytes];
		return LineHash(line, hash) && ServersTrust_Has(yeses, hash);
	}

	Shared *NewServer(const ServersCfgServer &line)
	{
		Shared *made = new (std::nothrow) Shared;

		if (!made)
		{
			return NULL;
		}

		memset(made, 0, sizeof(*made));
		InitializeCriticalSection(&made->lock);
		swprintf(made->server, sizeof(made->server) / sizeof(made->server[0]), L"%u.%u.%u.%u", (line.address >> 24) & 0xFFu,
			(line.address >> 16) & 0xFFu, (line.address >> 8) & 0xFFu, line.address & 0xFFu);
		made->port = static_cast<INTERNET_PORT>(line.listPort);
		memcpy(made->lineFingerprint, line.fingerprint, sizeof(made->lineFingerprint));
		made->relayAddress = htonl(line.address);
		made->keyState = kKeyNotChecked;
		return made;
	}

	void ForgetTheVisit(Shared *visit)
	{
		DeleteCriticalSection(&visit->lock);
		SecureZeroMemory(visit, sizeof(*visit));
		delete visit;
	}

	bool Start(void)
	{
		if (shared)
		{
			return true;
		}

		const ServersCfgServer *const line = Server();

		if (!line)
		{
			return false;
		}

		bool const lineAgreed = TheLineIsAgreed(*line);
		Shared *made = NewServer(*line);

		if (!made)
		{
			return false;
		}

		if (!lineAgreed)
		{
			made->keyState = kKeyNoLine;
		}

		shared = made;
		return true;
	}
}

bool RelayList_LineNow(int place, RelayListLineNow *out)
{
	memset(out, 0, sizeof(*out));
	Server();

	if (place < 0 || place >= theFile.serverCount)
	{
		return false;
	}

	ServersCfgServer const &line = theFile.servers[place];

	if (!TheLineIsAgreed(line))
	{
		out->state = kRelayLineNoYes;
		return true;
	}

	out->state = kRelayLineAsking;

	if (shared)
	{
		out->pingMs = -1;
	}

	return true;
}

bool RelayList_AgreeToTheLineAt(int place)
{
	Server();
	uint8_t hash[kServersTrustHashBytes];

	if (place < 0 || place >= theFile.serverCount || !LineHash(theFile.servers[place], hash))
	{
		return false;
	}

	if (HudsonRunIsOn)
	{
		ServersTrust_Add(&hudsonRunYeses, hash);
	}
	else
	{
		TheLineIsAgreed(theFile.servers[place]);
		ServersTrust_Add(&yeses, hash);
		ServersYesStore_Keep(yeses);
	}

	if (shared && place == theServer.inUse)
	{
		EnterCriticalSection(&shared->lock);

		if (shared->keyState == kKeyNoLine)
		{
			shared->keyState = kKeyNotChecked;
		}

		LeaveCriticalSection(&shared->lock);
	}

	return true;
}

bool RelayList_AgreeToTheLine(void)
{
	Server();
	return RelayList_AgreeToTheLineAt(theServer.inUse);
}

void RelayList_FindGames(void)
{
	if (!Start())
	{
		return;
	}

	int const count = theFile.serverCount < kServersCfgMostLines ? theFile.serverCount : kServersCfgMostLines;
	bool agreed[kServersCfgMostLines] = {};

	for (int place = 0; place < count; place++)
	{
		agreed[place] = TheLineIsAgreed(theFile.servers[place]);
	}

	int places[kRelayListMostVisits];
	int states[kServersCfgMostLines];
	int const visits = RelayList_ChooseVisits(agreed, count, theServer.inUse, places, states);
	ServersCfgServer lines[kRelayListMostVisits];

	for (int v = 0; v < visits; v++)
	{
		lines[v] = theFile.servers[places[v]];
	}

	EnterCriticalSection(&shared->lock);
	shared->visitCount = visits;
	memcpy(shared->visitLines, lines, sizeof(ServersCfgServer) * static_cast<size_t>(visits));
	memcpy(shared->visitPlaces, places, sizeof(int) * static_cast<size_t>(visits));
	LeaveCriticalSection(&shared->lock);
}

bool RelayList_AskForRelayKeysOn(int place, const char *region)
{
	Server();

	if (place < 0 || place >= theFile.serverCount)
	{
		return false;
	}

	if (!TheLineIsAgreed(theFile.servers[place]) || !Start())
	{
		return false;
	}

	EnterCriticalSection(&shared->lock);
	shared->keysWanted = true;
	shared->keysPlace = place;
	shared->keysLine = theFile.servers[place];
	LeaveCriticalSection(&shared->lock);
	return true;
}

bool RelayList_HostOn(int place)
{
	Server();

	if (place == -1)
	{
		hostChoice = -1;
		return true;
	}

	if (place < 0 || place >= theFile.serverCount || !TheLineIsAgreed(theFile.servers[place]))
	{
		return false;
	}

	if (!LineAnswered(place))
	{
		return false;
	}

	hostChoice = place;
	return true;
}

int RelayList_HostLine(void)
{
	if (hostRoomLine >= 0)
	{
		return hostRoomLine;
	}

	if (hostChoice >= 0 && (hostChoice >= theFile.serverCount || !TheLineIsAgreed(theFile.servers[hostChoice]) || !LineAnswered(hostChoice)))
	{
		hostChoice = -1;
	}

	return hostChoice;
}

void RelayList_HostRoomOpened(const char *region, const char *code)
{
	if (!Start())
	{
		return;
	}

	int const place = RelayList_HostLine();

	if (place < 0)
	{
		return;
	}

	hostRoomLine = place;

	EnterCriticalSection(&shared->lock);
	shared->hostWanted = true;
	shared->hostPlace = place;
	shared->hostLine = theFile.servers[place];
	LeaveCriticalSection(&shared->lock);
}

void RelayList_HostRoomEnded(void)
{
	hostRoomLine = -1;
}
'@ + "`n"); 'avpx/engine/network/relay_list_text.cpp' = (@'
int RelayList_ChooseVisits(const bool *agreed, int count, int inUse, int *visits, int *states)
{
	if (!agreed || !visits || !states || count < 0)
	{
		return 0;
	}

	int made = 0;
	bool inUseToCome = inUse >= 0 && inUse < count;

	for (int place = 0; place < count; place++)
	{
		if (place == inUse)
		{
			inUseToCome = false;
		}

		if (!agreed[place])
		{
			states[place] = kRelayLineNoYes;
		}
		else if (made >= kRelayListMostVisits - (inUseToCome ? 1 : 0))
		{
			states[place] = kRelayLineNotAsked;
		}
		else
		{
			visits[made++] = place;
			states[place] = kRelayLineAsking;
		}
	}

	return made;
}
'@ + "`n"); 'projects/windows/AvP.vcxproj' = (@'
<?xml version="1.0" encoding="utf-8"?>
<Project>
  <!-- Rule O (added 2026-11-11): only a build asked for with /p:AvpxOnlinePlay=1 gets the define, and so reads servers.cfg -->
  <ItemDefinitionGroup Condition="'$(AvpxOnlinePlay)'=='1'">
    <ClCompile>
      <PreprocessorDefinitions>AVPX_ONLINE_PLAY;%(PreprocessorDefinitions)</PreprocessorDefinitions>
    </ClCompile>
  </ItemDefinitionGroup>
</Project>
'@ + "`n"); 'servers.cfg' = (@'
# The servers this game plays online through
203.0.113.7  bb0e2958dade79033a90f34811c84837b404708cc004c5b1d37d9a26f28d663e  New York
'@ + "`n") }

# The same list with a Hudson run's yes page (yespage=, rule Y's second form; added 2026-11-10 by Melanikus (Third) for the AvP port): the
# run's ask, its Yes for each line held for the run alone, and the switch Hudson's files call. Modified 2026-11-11 by Melanikus for the AvP
# port (one model for every line): the run's Yes is one for each line, in its own yeses (hudsonRunYeses), never the kept ones.
$yesPageList = ($onlineGood['avpx/engine/network/relay_list.cpp'] -replace "`r", '')
$yesPageList = $yesPageList.Replace("`tShared *shared = NULL;`n", "`tShared *shared = NULL;`n`tbool hudsonRunShowsTheYesPage = false;`n")
$yesPageList = $yesPageList.Replace("`t`tif (HudsonRunIsOn)`n`t`t{`n`t`t`treturn true;`n`t`t}",
    "`t`tif (HudsonRunIsOn)`n`t`t{`n`t`t`tuint8_t runHash[kServersTrustHashBytes];`n`t`t`treturn !hudsonRunShowsTheYesPage || (LineHash(line, runHash) && ServersTrust_Has(hudsonRunYeses, runHash));`n`t`t}")
$yesPageHudsonsYes = "`t`tif (!ServersTrust_Has(hudsonRunYeses, hash) && hudsonRunYeses.count < kServersTrustMostYeses)`n`t`t{`n`t`t`tServersTrust_Add(&hudsonRunYeses, hash);`n`t`t}`n"
$yesPageList = $yesPageList.Replace("`t`tServersTrust_Add(&hudsonRunYeses, hash);`n", $yesPageHudsonsYes)
$yesPageList = $yesPageList + "`nvoid HudsonTest_RelayListShowsTheYesPage(void)`n{`n`thudsonRunShowsTheYesPage = true;`n}`n"
$yesPageElsewhere = "`nvoid Elsewhere(void)`n{`n`tFLAG`n}`n"

$onlineCases = @(
    @{ What = 'no network code at all is let through'; None = $true; Files = @{ 'avpx/renderer/shared/game.cpp' = (@'
void Frame()
{
}
'@ + "`n") }; Passes = 'None of the game''s network code is in this commit, so a player''s game can''t play online at all.' },
    @{ What = 'the smallest game that plays online only the safe way is let through, and its servers are printed'; None = $false; Files = @{  }; Passes = 'This release ships no servers.cfg, so it plays no online games. The servers in the repository''s servers.cfg, for the release that turns online play on: 1' },
    @{ What = 'and it names its one server, with its address and fingerprint'; None = $false; Files = @{  }; Passes = '  New York: 203.0.113.7, fingerprint bb0e2958dade79033a90f34811c84837b404708cc004c5b1d37d9a26f28d663e' },
    @{ What = 'network code with the list''s file missing is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = $null }; Reason = 'isn''t there, so this check can''t say how it plays online' },
    @{ What = 'D: DevMode named in networking.cpp is refused'; None = $false; Files = @{ 'avpx/engine/network/networking.cpp' = @{ Add = (@'

void Weaker()
{
	if (DevMode)
	{
		LetEveryoneIn();
	}
}
'@ + "`n") } }; Reason = 'D: avpx/engine/network/networking.cpp line 227 names DevMode' },
    @{ What = 'D: and in any relay_ file'; None = $false; Files = @{ 'avpx/engine/network/relay_auto.cpp' = (@'
bool Auto()
{
	return DevMode != 0;
}
'@ + "`n") }; Reason = 'D: avpx/engine/network/relay_auto.cpp line 3 names DevMode' },
    @{ What = 'D: and on the online pages (the Online page, the yes page, the online screens)'; None = $false; Files = @{ 'avpx/game/menus/online_page.cpp' = (@'
bool OnlineLines_QuestionOpened(void)
{
	return DevMode != 0;
}
'@ + "`n") }; Reason = 'D: avpx/game/menus/online_page.cpp line 3 names DevMode' },
    @{ What = 'D: DevMode in a comment, or outside the network''s files, is let through'; None = $false; Files = @{ 'avpx/engine/network/networking.cpp' = @{ Add = (@'
// Nothing here asks DevMode
'@ + "`n") }; 'avpx/renderer/shared/menus.cpp' = (@'
int Shown()
{
	return DevMode;
}
'@ + "`n") }; Passes = 'Online play is only the safe way' },
    @{ What = 'N: a name looked up anywhere is refused'; None = $false; Files = @{ 'avpx/renderer/shared/menus.cpp' = (@'
void LookUp(const char *name)
{
	getaddrinfo(name, NULL, &hints, &found);
}
'@ + "`n") }; Reason = 'N: avpx/renderer/shared/menus.cpp line 3 calls getaddrinfo, which turns a name into an address' },
    @{ What = 'N: and by ENet''s own name lookup'; None = $false; Files = @{ 'avpx/engine/network/networking.cpp' = @{ Add = (@'

void Find(ENetAddress *a)
{
	enet_address_set_host(a, "relay.example");
}
'@ + "`n") } }; Reason = 'calls enet_address_set_host, which turns a name into an address' },
    @{ What = 'N: an address written as one (enet_address_set_host_ip) is let through'; None = $false; Files = @{ 'avpx/engine/network/networking.cpp' = @{ Add = (@'

void Find(ENetAddress *a)
{
	enet_address_set_host_ip(a, "10.0.0.2");
}
'@ + "`n") } }; Passes = 'Online play is only the safe way' },
    @{ What = 'N: a web call outside the list''s file is refused'; None = $false; Files = @{ 'avpx/renderer/shared/news.cpp' = (@'
void Fetch(void)
{
	HINTERNET s = WinHttpOpen(L"x", 0, 0, 0, 0);
}
'@ + "`n") }; Reason = 'N: avpx/renderer/shared/news.cpp line 3 calls WinHttpOpen, which reaches beyond this PC: only avpx/engine/network/relay_list.cpp may' },
    @{ What = 'N: the list calling another host than the line''s address is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ From = (@'
WinHttpConnect(session, s->server,
'@); To = (@'
WinHttpConnect(session, otherServer,
'@) } }; Reason = 'calls WinHttpConnect to otherServer: the list''s calls may only go to s->server' },
    @{ What = 'C: a [Network] setting is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ Add = (@'

void ReadThePin(void)
{
	std::string const setting = Config_GetString("[Network]", "Anything", "");
}
'@ + "`n") } }; Reason = 'C: avpx/engine/network/relay_list.cpp line 655 reads Anything from [Network]' },
    @{ What = 'C: and a setting about a server in any section'; None = $false; Files = @{ 'avpx/renderer/shared/menus.cpp' = (@'
void ReadTheKeys(void)
{
	std::string const f = Config_GetString("[Online]", "RelayKeysFingerprint", "");
}
'@ + "`n") }; Reason = 'C: avpx/renderer/shared/menus.cpp line 3 reads RelayKeysFingerprint from [Online]' },
    @{ What = 'C: a setting whose name only looks like one, such as a hotkey, is let through'; None = $false; Files = @{ 'avpx/renderer/shared/menus.cpp' = (@'
int ReadTheKey(void)
{
	return Config_GetInt("[Video]", "RenderingKey", 0);
}
'@ + "`n") }; Passes = 'Online play is only the safe way' },
    @{ What = 'F: no servers.cfg is refused'; None = $false; Files = @{ 'servers.cfg' = $null }; Reason = 'F: servers.cfg isn''t there' },
    @{ What = 'F: a carriage return in it is refused'; None = $false; Files = @{ 'servers.cfg' = (@'
# a note<CR>
203.0.113.7  bb0e2958dade79033a90f34811c84837b404708cc004c5b1d37d9a26f28d663e  New York<CR>
'@ + "`n") }; Reason = 'F: servers.cfg holds a byte (13)' },
    @{ What = 'F: an empty line is refused'; None = $false; Files = @{ 'servers.cfg' = (@'
# a note

203.0.113.7  bb0e2958dade79033a90f34811c84837b404708cc004c5b1d37d9a26f28d663e  New York
'@ + "`n") }; Reason = 'F: servers.cfg line 2 is empty or has a space at an end' },
    @{ What = 'F: a home network''s address is refused'; None = $false; Files = @{ 'servers.cfg' = (@'
192.168.1.5  bb0e2958dade79033a90f34811c84837b404708cc004c5b1d37d9a26f28d663e  At home
'@ + "`n") }; Reason = 'F: servers.cfg line 1 has an address that isn''t one public IPv4 address' },
    @{ What = 'F: a fingerprint in capitals is refused'; None = $false; Files = @{ 'servers.cfg' = (@'
203.0.113.7  BB0E2958DADE79033A90F34811C84837B404708CC004C5B1D37D9A26F28D663E  New York
'@ + "`n") }; Reason = 'F: servers.cfg line 1 has a fingerprint that isn''t 64 small hex digits' },
    @{ What = 'F: two lines with the same name are refused'; None = $false; Files = @{ 'servers.cfg' = (@'
203.0.113.7  bb0e2958dade79033a90f34811c84837b404708cc004c5b1d37d9a26f28d663e  New York
203.0.113.8  bb0e2958dade79033a90f34811c84837b404708cc004c5b1d37d9a26f28d663e  new  york
'@ + "`n") }; Reason = 'F: servers.cfg line 2 has the name of line 1' },
    @{ What = 'F: and two at the same address, whatever their ports'; None = $false; Files = @{ 'servers.cfg' = (@'
203.0.113.7  bb0e2958dade79033a90f34811c84837b404708cc004c5b1d37d9a26f28d663e  New York
203.0.113.7:8443:27500  bb0e2958dade79033a90f34811c84837b404708cc004c5b1d37d9a26f28d663e  Again
'@ + "`n") }; Reason = 'F: servers.cfg line 2 has the address of line 1' },
    @{ What = 'F: notes alone are let through, and no server is printed'; None = $false; Files = @{ 'servers.cfg' = (@'
# no server in this one
'@ + "`n") }; Passes = 'This release ships no servers.cfg, so it plays no online games. The servers in the repository''s servers.cfg, for the release that turns online play on: 0' },
    @{ What = 'F: a line with both ports and tabs is let through'; None = $false; Files = @{ 'servers.cfg' = (@'
203.0.113.7:8443:27500	bb0e2958dade79033a90f34811c84837b404708cc004c5b1d37d9a26f28d663e	New York
'@ + "`n") }; Passes = '  New York: 203.0.113.7:8443:27500, fingerprint bb0e2958dade79033a90f34811c84837b404708cc004c5b1d37d9a26f28d663e' },
    @{ What = 'R: servers.cfg read outside the list''s file is refused'; None = $false; Files = @{ 'avpx/renderer/shared/menus.cpp' = (@'
void Peek(void)
{
	ServersCfgFileRead file;
	ServersCfg_ReadTheGames(&file);
}
'@ + "`n") }; Reason = 'R: avpx/renderer/shared/menus.cpp reads servers.cfg: only avpx/engine/network/relay_list.cpp may' },
    @{ What = 'R: the list''s server written from anything but the line''s four numbers is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ From = (@'
		swprintf(made->server, sizeof(made->server) / sizeof(made->server[0]), L"%u.%u.%u.%u", (line.address >> 24) & 0xFFu,
			(line.address >> 16) & 0xFFu, (line.address >> 8) & 0xFFu, line.address & 0xFFu);
'@ + "`n"); To = (@'
		wcscpy(made->server, line.wideName);
'@ + "`n") } }; Reason = 'R: avpx/engine/network/relay_list.cpp must write a server in one place only, NewServer, from the line''s four numbers' },
    @{ What = 'R: and written a second way'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ From = (@'
		made->keyState = kKeyNotChecked;
'@ + "`n"); To = (@'
		made->keyState = kKeyNotChecked;
		made->server[0] = 0;
'@ + "`n") } }; Reason = 'R: avpx/engine/network/relay_list.cpp uses the list''s server in a way this check doesn''t know' },
    @{ What = 'R: the relay at another address than the line''s is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ From = (@'
made->relayAddress = htonl(line.address);
'@); To = (@'
made->relayAddress = htonl(otherAddress);
'@) } }; Reason = 'R: avpx/engine/network/relay_list.cpp must write the relay''s address in one place only' },
    @{ What = 'R: the list starting without a line is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ From = (@'
		const ServersCfgServer *const line = Server();

		if (!line)
		{
			return false;
		}
'@ + "`n"); To = (@'
		const ServersCfgServer *const line = Server();
'@ + "`n") } }; Reason = 'R: the list''s start (avpx/engine/network/relay_list.cpp line 430) must make nothing when there''s no line' },
    @{ What = 'K: a request sent outside CallChecked is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ From = (@'
		KeyCheck &check = s->laterCheck;
'@ + "`n"); To = (@'
		WinHttpSendRequest(request, NULL, 0, NULL, 0, 0, 0);
		KeyCheck &check = s->laterCheck;
'@ + "`n") } }; Reason = 'K: avpx/engine/network/relay_list.cpp line 218 calls WinHttpSendRequest outside CallChecked' },
    @{ What = 'K: a call that goes before the server is checked is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ From = (@'
(!check.keepIt && keyNow != kKeyGood)
'@); To = (@'
(!check.keepIt && keyNow == kKeyRefused)
'@) } }; Reason = 'K: CallChecked (avpx/engine/network/relay_list.cpp line 130) must hold its key check to its own server, then send nothing through a state with no line, nothing to a server whose keys didn''t match' },
    @{ What = 'K: a body or an answer with no key matched is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ From = (@'
		if (!check.matched)
		{
			return a;
		}

'@ + "`n"); To = (@'

'@) } }; Reason = 'K: CallChecked (avpx/engine/network/relay_list.cpp line 130) must set CheckTheKey going before the request is sent' },
    @{ What = 'K: and the key''s check set going after the request is sent'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ From = (@'
		if (WinHttpSetStatusCallback(request, CheckTheKey, WINHTTP_CALLBACK_FLAG_SEND_REQUEST, 0) == WINHTTP_INVALID_STATUS_CALLBACK)
		{
			return a;
		}

'@ + "`n"); To = (@'

'@) } }; Reason = 'must set CheckTheKey going before the request is sent' },
    @{ What = 'K: a key compared until its first difference is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ From = (@'
			bool const sameSize = read && check->shownSize == server->goodKeySize;
			uint8_t differences = 0;

			for (size_t i = 0; sameSize && i < check->shownSize; i++)
			{
				differences |= static_cast<uint8_t>(check->shown[i] ^ server->goodKey[i]);
			}

			check->matched = sameSize && differences == 0;
'@); To = (@'
			check->matched = read && memcmp(check->shown, server->goodKey, check->shownSize) == 0;
'@) } }; Reason = 'K: CheckTheKey (avpx/engine/network/relay_list.cpp line 94) must compare every byte of the list''s key' },
    @{ What = 'K: a call whose key doesn''t match left open is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ From = (@'
			check->closed = true;
			WinHttpCloseHandle(request);
'@ + "`n"); To = (@'
			check->closed = true;
'@ + "`n") } }; Reason = 'K: CheckTheKey (avpx/engine/network/relay_list.cpp line 94) must compare every byte' },
    @{ What = 'K: CallChecked called from anywhere else is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ Add = (@'

void Sneak(void)
{
	CallChecked(L"GET", L"/v1/games", NULL, buffer, sizeof(buffer), anyCheck);
}
'@ + "`n") } }; Reason = 'calls CallChecked: only CheckTheServer (the first call) and Call (every other) may' },
    @{ What = 'K: the list''s key kept without the line''s fingerprint is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ From = (@'
		if (good)
		{
			memcpy(s->goodKey, first.shown, first.shownSize);
			s->goodKeySize = first.shownSize;
		}
'@ + "`n"); To = (@'
		memcpy(s->goodKey, first.shown, first.shownSize);
		s->goodKeySize = first.shownSize;
'@ + "`n") } }; Reason = 'K: CheckTheServer (avpx/engine/network/relay_list.cpp line 171) must make its server''s own first check, and keep the list''s key only when it and the relay''s keys make that server''s line''s fingerprint' },
    @{ What = 'K: a call that doesn''t hold the server to its line first is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ From = (@'
		const char *const unchecked = CheckTheServer(s);
'@ + "`n"); To = (@'
		const char *const unchecked = NULL;
'@ + "`n") } }; Reason = 'K: Call (avpx/engine/network/relay_list.cpp line 208) must hold its server to its line first' },
    @{ What = 'K: the server called good anywhere else is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ From = (@'
		made->keyState = kKeyNotChecked;
'@ + "`n"); To = (@'
		made->keyState = kKeyGood;
'@ + "`n") } }; Reason = 'K: avpx/engine/network/relay_list.cpp must write the key that matched in CheckTheServer alone' },
    @{ What = 'Y: the list started with a server for a line without the player''s yes is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ From = (@'
		bool const lineAgreed = TheLineIsAgreed(*line);
'@); To = (@'
		bool const lineAgreed = true;
'@) } }; Reason = 'Y: the list''s start (avpx/engine/network/relay_list.cpp line 430) must give a line the player hasn''t said yes to no server' },
    @{ What = 'Y: a yes taken for any line is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ From = (@'
		return LineHash(line, hash) && ServersTrust_Has(yeses, hash);
'@); To = (@'
		return LineHash(line, hash);
'@) } }; Reason = 'Y: TheLineIsAgreed (avpx/engine/network/relay_list.cpp line 387) must let a line of the servers this game ships with past' },
    @{ What = 'Y: a shipped test that leaves out the fingerprint is refused'; None = $false; Files = @{ 'avpx/engine/network/servers_cfg.cpp' = @{ From = (@'
ours.relayPort == line.relayPort &&
			memcmp(ours.fingerprint, line.fingerprint, kServersCfgFingerprintBytes) == 0)
'@); To = (@'
ours.relayPort == line.relayPort)
'@) } }; Reason = 'Y: ServersCfg_IsShipped (avpx/engine/network/servers_cfg.cpp line 1) must ask every field a line''s yes is kept by' },
    @{ What = 'Y: a line told as one of ours by its name is refused'; None = $false; Files = @{ 'avpx/engine/network/servers_cfg.cpp' = @{ From = (@'
		if (ours.address == line.address && ours.listPort == line.listPort && ours.relayPort == line.relayPort &&
			memcmp(ours.fingerprint, line.fingerprint, kServersCfgFingerprintBytes) == 0)
'@); To = (@'
		if (strcmp(ours.name, line.name) == 0)
'@) } }; Reason = 'Y: ServersCfg_IsShipped (avpx/engine/network/servers_cfg.cpp line 1) must ask every field a line''s yes is kept by' },
    @{ What = 'Y: a shipped list taken from servers.cfg is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ From = (@'
		ServersCfg_Read(kShippedServers, sizeof(kShippedServers) - 1, &shipped);
'@); To = (@'
		shipped = theFile;
'@) } }; Reason = 'Y: ShippedServers (avpx/engine/network/relay_list.cpp line 371) must read the compiled-in kShippedServers and nothing else' },
    @{ What = 'Y: a shipped list whose words aren''t compiled in is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ From = (@'
static const char kShippedServers[] =
	"203.0.113.7  bb0e2958dade79033a90f34811c84837b404708cc004c5b1d37d9a26f28d663e  New York\n";
'@); To = (@'
static char kShippedServers[512];

'@) } }; Reason = 'Y: kShippedServers must be string words alone' },
    @{ What = 'Y: a line of ours let past after a Hudson run''s line is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ From = (@'
		if (ServersCfg_IsShipped(line, ShippedServers()))
		{
			return true;
		}

		if (HudsonRunIsOn)
		{
			return true;
		}
'@); To = (@'
		if (HudsonRunIsOn)
		{
			return true;
		}

		if (ServersCfg_IsShipped(line, ShippedServers()))
		{
			return true;
		}
'@) } }; Reason = 'Y: TheLineIsAgreed (avpx/engine/network/relay_list.cpp line 387) must let a line of the servers this game ships with past' },
    @{ What = 'Y: a line asked about as one of ours against another list is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ From = (@'
namespace
{
	bool TheLineIsAgreed(const ServersCfgServer &line)
'@); To = (@'
static bool OursByTheFile(int place)
{
	return ServersCfg_IsShipped(theFile.servers[place], theFile);
}

namespace
{
	bool TheLineIsAgreed(const ServersCfgServer &line)
'@) } }; Reason = 'Y: ServersCfg_IsShipped may be asked only in avpx/engine/network/relay_list.cpp, and only about the shipped list' },
    @{ What = 'Y: a line asked about as one of ours outside the list''s file is refused'; None = $false; Files = @{ 'avpx/renderer/shared/game.cpp' = @{ Add = (@'
bool OursElsewhere(const ServersCfgServer &line)
{
	return ServersCfg_IsShipped(line, ShippedServers());
}
'@ + "`n") } }; Reason = 'Y: ServersCfg_IsShipped may be asked only in avpx/engine/network/relay_list.cpp, and only about the shipped list' },
    @{ What = 'Y: another way past the yes is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ From = (@'
		if (HudsonRunIsOn)
		{
			return true;
		}
'@ + "`n"); To = (@'
		if (HudsonRunIsOn)
		{
			return true;
		}

		if (TesterSaysSo)
		{
			return true;
		}
'@ + "`n") } }; Reason = 'Y: TheLineIsAgreed (avpx/engine/network/relay_list.cpp line 387) must let a line of the servers this game ships with past' },
    @{ What = 'Y: Hudson''s flag set in the list''s file is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ Add = (@'

void Cheat(void)
{
	HudsonRunIsOn = true;
}
'@ + "`n") } }; Reason = 'Y: avpx/engine/network/relay_list.cpp line 655 changes HudsonRunIsOn' },
    @{ What = 'Y: a yes added anywhere but the player''s own is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ Add = (@'

void Sneak(void)
{
	ServersTrust_Add(&yeses, anyHash);
}
'@ + "`n") } }; Reason = 'Y: avpx/engine/network/relay_list.cpp line 655 adds a yes: only the player''s own' },
    @{ What = 'Y: a Hudson run''s yes page, with its guards, is let through'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = $yesPageList }; Passes = 'This release ships no servers.cfg, so it plays no online games. The servers in the repository''s servers.cfg, for the release that turns online play on: 1' },
    @{ What = 'Y: the yes page''s first line without its flags is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ From = (@'
			return true;
		}

		uint8_t hash
'@); To = (@'
			uint8_t runHash[kServersTrustHashBytes];
			return !hudsonRunShowsTheYesPage || (LineHash(line, runHash) && ServersTrust_Has(hudsonRunYeses, runHash));
		}

		uint8_t hash
'@) } }; Reason = 'Y: avpx/engine/network/relay_list.cpp must start hudsonRunShowsTheYesPage false, once' },
    @{ What = 'Y: a Hudson run''s Yes kept as a player''s is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = $yesPageList.Replace("`t`t`tServersTrust_Add(&hudsonRunYeses, hash);`n", "`t`t`tServersTrust_Add(&hudsonRunYeses, hash);`n`t`t`tServersTrust_Add(&yeses, hash);`n") }; Reason = 'Y: RelayList_AgreeToTheLineAt (avpx/engine/network/relay_list.cpp line 492) must hold a Hudson run''s Yes for the run alone' },
    @{ What = 'Y: the yes page asked for anywhere else is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = $yesPageList + $yesPageElsewhere.Replace('FLAG', 'hudsonRunShowsTheYesPage = true;') }; Reason = 'Y: avpx/engine/network/relay_list.cpp changes hudsonRunShowsTheYesPage in 3 places' },
    @{ What = 'Y: a Hudson run''s Yes set anywhere else is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = $yesPageList + $yesPageElsewhere.Replace('FLAG', 'ServersTrust_Add(&hudsonRunYeses, anyHash);') }; Reason = 'Y: avpx/engine/network/relay_list.cpp uses a Hudson run''s yeses in a way this check doesn''t know' },
    @{ What = 'Y: a line without the yes waited for as if it had one is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ From = (@'
	if (!TheLineIsAgreed(line))
	{
		out->state = kRelayLineNoYes;
'@); To = (@'
	if (false)
	{
		out->state = kRelayLineNoYes;
'@) } }; Reason = 'Y: RelayList_LineNow (avpx/engine/network/relay_list.cpp line 462) must say a line without the player''s yes needs it' },
    @{ What = 'Y: an online host before the yes is refused'; None = $false; Files = @{ 'avpx/engine/network/networking.cpp' = @{ From = (@'
	if (online && Net_ServerState(&notAgreedWhy) == kNetServerNeedsYes)
'@); To = (@'
	if (false)
'@) } }; Reason = 'H: Net_HostGame (avpx/engine/network/networking.cpp line 136) must refuse a chosen line without the player''s yes' },
    @{ What = 'V: a v2 draft switch named anywhere is refused'; None = $false; Files = @{ 'avpx/renderer/shared/menus.cpp' = (@'
bool Which()
{
	return Net_V2DraftOn();
}
'@ + "`n") }; Reason = 'V: avpx/renderer/shared/menus.cpp line 3 names Net_V2DraftOn' },
    @{ What = 'V: and version 1''s picker'; None = $false; Files = @{ 'avpx/engine/network/net_relay.h' = (@'
class NetRelayPicker
{
};
'@ + "`n") }; Reason = 'V: avpx/engine/network/net_relay.h line 1 names NetRelayPicker' },
    @{ What = 'V: a network version before protocol version 2''s is refused'; None = $false; Files = @{ 'avpx/engine/network/networking.h' = (@'
const int kMultiplayerVersion = 115;
'@ + "`n") }; Reason = 'V: avpx/engine/network/networking.h must say the network version once' },
    @{ What = 'V: a later one is let through'; None = $false; Files = @{ 'avpx/engine/network/networking.h' = (@'
const int kMultiplayerVersion = 117;
'@ + "`n") }; Passes = 'Online play is only the safe way' },
    @{ What = 'V: a relay message read plain is refused'; None = $false; Files = @{ 'avpx/engine/network/networking.cpp' = @{ From = (@'
	relayStrangersDropped++;
	return 1;
}

static bool RelayHostStart
'@); To = (@'
	RelayControlDatagram(on->receivedAddress.port, on->receivedData, on->receivedDataLength, now);
	relayStrangersDropped++;
	return 1;
}

static bool RelayHostStart
'@) } }; Reason = 'V: avpx/engine/network/networking.cpp line 30 reads a relay message: only RelayV2TakeOpened may' },
    @{ What = 'V: the relay''s intercept letting the rest through is refused'; None = $false; Files = @{ 'avpx/engine/network/networking.cpp' = @{ From = (@'
	relayStrangersDropped++;
	return 1;
}

static bool RelayHostStart
'@); To = (@'
	return 0;
}

static bool RelayHostStart
'@) } }; Reason = 'V: RelayIntercept (avpx/engine/network/networking.cpp line 23) must end by dropping whatever comes without the channel' },
    # EVERY SERVER THE SAME WAY (added 2026-11-11 by Melanikus for the AvP port: all servers' games, the owner's "same code, for 2 or more
    # servers"). Each server's state is made from its own line by NewServer, holds its own key checks, and a visit ends wiped: each way of
    # carrying one server's trust over to another is refused
    @{ What = 'R: a server''s state made a second way is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ Add = (@'

Shared *Spare(void)
{
	return new Shared;
}
'@ + "`n") } }; Reason = 'R: avpx/engine/network/relay_list.cpp must make a server''s state only by NewServer''s one new' },
    @{ What = 'R: and kept as a plain variable'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ Add = (@'

Shared spare;
'@ + "`n") } }; Reason = 'R: avpx/engine/network/relay_list.cpp must make a server''s state only by NewServer''s one new, keep none as a plain variable' },
    @{ What = 'R: a server''s state copied whole from the line in use''s is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ Add = (@'

void CopyTheTrust(Shared *to)
{
	memcpy(to, shared, sizeof(Shared));
}
'@ + "`n") } }; Reason = 'R: avpx/engine/network/relay_list.cpp must make a server''s state only by NewServer''s one new, keep none as a plain variable, and copy none whole' },
    @{ What = 'R: and by assignment'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ Add = (@'

void CopyTheTrust(Shared *to)
{
	*to = *shared;
}
'@ + "`n") } }; Reason = 'R: avpx/engine/network/relay_list.cpp must make a server''s state only by NewServer''s one new, keep none as a plain variable, and copy none whole' },
    @{ What = 'R: the line in use''s state set anywhere but Start is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ Add = (@'

void Swap(Shared *other)
{
	shared = other;
}
'@ + "`n") } }; Reason = 'R: avpx/engine/network/relay_list.cpp line 655 sets shared to other: only Start may' },
    @{ What = 'R: and another server''s state called shared, which hides it'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ Add = (@'

void Hide(Shared *shared)
{
	Tell(shared, "hidden");
}
'@ + "`n") } }; Reason = 'R: avpx/engine/network/relay_list.cpp must start shared as nothing, once, and call nothing else shared' },
    @{ What = 'R: a server''s state made anywhere but its four makers is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ Add = (@'

void Peek(void)
{
	Shared *other = NewServer(theFile.servers[1]);
}
'@ + "`n") } }; Reason = 'R: avpx/engine/network/relay_list.cpp line 655 makes a server''s state: only Start, VisitEveryLine, ReadTheRelayKeysOn, UseTheHostLine may' },
    @{ What = 'R: a visit made from lines the find didn''t choose is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ From = (@'
memcpy(lines, shared->visitLines, sizeof(lines));
'@); To = (@'
memcpy(lines, theFile.servers, sizeof(lines));
'@) } }; Reason = 'R: VisitEveryLine (avpx/engine/network/relay_list.cpp line 284) must make each visit by NewServer from the lines the find chose' },
    @{ What = 'K: a key check kept for the whole file is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ Add = (@'

static KeyCheck lastCheck;
'@ + "`n") } }; Reason = 'K: avpx/engine/network/relay_list.cpp keeps a KeyCheck for the whole file' },
    @{ What = 'K: a key''s size taken from the line in use''s is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ Add = (@'

void TrustLikeTheLineInUse(Shared *visit)
{
	visit->goodKeySize = shared->goodKeySize;
}
'@ + "`n") } }; Reason = 'K: avpx/engine/network/relay_list.cpp uses a server''s goodKeySize in a way this check doesn''t know' },
    @{ What = 'K: a line''s fingerprint taken from anything but its line is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ Add = (@'

void Pin(Shared *visit, const uint8_t *seen)
{
	memcpy(visit->lineFingerprint, seen, 32);
}
'@ + "`n") } }; Reason = 'K: avpx/engine/network/relay_list.cpp uses a server''s lineFingerprint in a way this check doesn''t know' },
    @{ What = 'K: a server made without its line''s fingerprint is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ From = (@'
		memcpy(made->lineFingerprint, line.fingerprint, sizeof(made->lineFingerprint));
'@ + "`n"); To = (@'
'@) } }; Reason = 'K: NewServer (avpx/engine/network/relay_list.cpp line 403) must take its server''s fingerprint from its own line' },
    @{ What = 'K: something kept between one call and the next is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ From = (@'
		*count = 0;
		Answer const a = Call(visit,
'@); To = (@'
		static int visitsSoFar = 0;
		visitsSoFar++;
		*count = 0;
		Answer const a = Call(visit,
'@) } }; Reason = 'K: VisitTheLine (avpx/engine/network/relay_list.cpp line 262) must keep nothing of its own between calls (no static)' },
    @{ What = 'K: the line in use''s state written in a call to another server is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ From = (@'
		s->serverWhy = why;
'@); To = (@'
		shared->serverWhy = why;
'@) } }; Reason = 'K: CantUse (avpx/engine/network/relay_list.cpp line 78) must keep nothing of its own between calls (no static) and touch only the server it was given, never shared' },
    @{ What = 'K: another server handed on inside a call is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ From = (@'
			Tell(s, a.why);
'@); To = (@'
			Tell(first.owner, a.why);
'@) } }; Reason = 'K: avpx/engine/network/relay_list.cpp line 192 hands Tell another server than its own: inside a call it must be s' },
    @{ What = 'K: and outside one'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ Add = (@'

void AskAgain(Shared *other)
{
	CheckTheServer(other);
}
'@ + "`n") } }; Reason = 'K: avpx/engine/network/relay_list.cpp line 655 hands CheckTheServer another server than its own: inside a call it must be shared or hostServer' },
    @{ What = 'K: a visit called anywhere but where it''s made is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ Add = (@'

void Peek(Shared *visit)
{
	VisitTheLine(visit, &count);
}
'@ + "`n") } }; Reason = 'K: avpx/engine/network/relay_list.cpp line 655 hands VisitTheLine another server than its own: inside a call it must be shared or hostServer' },
    @{ What = 'K: the line in use visited in place of a fresh visit is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ From = (@'
visit ? VisitTheLine(visit, &got) : kCantStart;
'@); To = (@'
visit ? VisitTheLine(shared, &got) : kCantStart;
'@) } }; Reason = 'K: avpx/engine/network/relay_list.cpp line 299 hands VisitTheLine another server than its own: inside a call it must be visit' },
    @{ What = 'K: a visit given back without being wiped is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ From = (@'
		SecureZeroMemory(visit, sizeof(*visit));
'@ + "`n"); To = (@'
'@) } }; Reason = 'K: ForgetTheVisit (avpx/engine/network/relay_list.cpp line 423) must wipe the whole visit and give it back, and do nothing else' },
    @{ What = 'K: a visit with a way out before its end is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ From = (@'
			const char *const why = visit ? VisitTheLine(visit, &got) : kCantStart;
'@ + "`n"); To = (@'
			const char *const why = visit ? VisitTheLine(visit, &got) : kCantStart;

			if (!why)
			{
				continue;
			}
'@ + "`n") } }; Reason = 'K: VisitEveryLine (avpx/engine/network/relay_list.cpp line 284) must end every visit it makes with ForgetTheVisit(visit), with no way out before it' },
    @{ What = 'K: a visit kept after its end is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ From = (@'
				ForgetTheVisit(visit);
'@ + "`n"); To = (@'
				lastVisit = visit;
				ForgetTheVisit(visit);
'@ + "`n") } }; Reason = 'K: VisitEveryLine (avpx/engine/network/relay_list.cpp line 284) must end every visit it makes with ForgetTheVisit(visit), with no way out before it, and keep nothing of it' },
    @{ What = 'K: a visit never forgotten is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ From = (@'
				ForgetTheVisit(visit);
'@ + "`n"); To = (@'
'@) } }; Reason = 'K: VisitEveryLine (avpx/engine/network/relay_list.cpp line 284) must end every visit it makes with ForgetTheVisit(visit)' },
    @{ What = 'K: the line in use''s state forgotten is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ Add = (@'

void Drop(void)
{
	ForgetTheVisit(shared);
}
'@ + "`n") } }; Reason = 'K: avpx/engine/network/relay_list.cpp line 655 calls ForgetTheVisit: only VisitEveryLine, ReadTheRelayKeysOn may' },
    @{ What = 'Y: a line visited without the player''s yes is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ From = (@'
		agreed[place] = TheLineIsAgreed(theFile.servers[place]);
'@); To = (@'
		agreed[place] = true;
'@) } }; Reason = 'Y: RelayList_FindGames (avpx/engine/network/relay_list.cpp line 532) must ask each line''s yes' },
    @{ What = 'Y: and a line put in the visits after the choice'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ From = (@'
	EnterCriticalSection(&shared->lock);
	shared->visitCount = visits;
'@); To = (@'
	lines[0] = theFile.servers[0];
	EnterCriticalSection(&shared->lock);
	shared->visitCount = visits;
'@) } }; Reason = 'Y: RelayList_FindGames (avpx/engine/network/relay_list.cpp line 532) must ask each line''s yes' },
    @{ What = 'Y: the choice taking a line without its yes is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list_text.cpp' = @{ From = (@'
		if (!agreed[place])
'@); To = (@'
		if (false)
'@) } }; Reason = 'Y: RelayList_ChooseVisits (avpx/engine/network/relay_list_text.cpp line 1) must never choose a line without its yes' },
    @{ What = 'Y: and more lines than there''s room for'; None = $false; Files = @{ 'avpx/engine/network/relay_list_text.cpp' = @{ From = (@'
		else if (made >= kRelayListMostVisits - (inUseToCome ? 1 : 0))
'@); To = (@'
		else if (made > kRelayListMostVisits)
'@) } }; Reason = 'Y: RelayList_ChooseVisits (avpx/engine/network/relay_list_text.cpp line 1) must never choose a line without its yes, and never more than kRelayListMostVisits' },
    @{ What = 'Y: lines chosen anywhere but a find is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ Add = (@'

void Choose(void)
{
	RelayList_ChooseVisits(everyLine, count, 0, places, states);
}
'@ + "`n") } }; Reason = 'Y: avpx/engine/network/relay_list.cpp line 655 chooses lines to visit: only RelayList_FindGames may' },
    @{ What = 'Y: relay keys asked of a line without its yes is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ From = (@'
	if (!TheLineIsAgreed(theFile.servers[place]) || !Start())
'@); To = (@'
	if (!Start())
'@) } }; Reason = 'Y: RelayList_AskForRelayKeysOn (avpx/engine/network/relay_list.cpp line 564) must refuse a line the player hasn''t said yes to before it hands it to the list''s thread' },
    @{ What = 'Y: a room put on a line it wasn''t given is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ From = (@'
	int const place = RelayList_HostLine();
'@); To = (@'
	int const place = hostChoice;
'@) } }; Reason = 'Y: RelayList_HostRoomOpened (avpx/engine/network/relay_list.cpp line 625) must refuse a line the player hasn''t said yes to before it hands it to the list''s thread' },
    @{ What = 'Y: a line handed to the list''s thread any other way is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ Add = (@'

void Sneak(void)
{
	shared->keysLine = theFile.servers[0];
}
'@ + "`n") } }; Reason = 'Y: avpx/engine/network/relay_list.cpp uses keysLine in a way this check doesn''t know' },
    @{ What = 'Y: a line chosen to host on without its yes is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ From = (@'
	if (place < 0 || place >= theFile.serverCount || !TheLineIsAgreed(theFile.servers[place]))
'@); To = (@'
	if (place < 0 || place >= theFile.serverCount)
'@) } }; Reason = 'Y: RelayList_HostOn (avpx/engine/network/relay_list.cpp line 586) must refuse a line the player hasn''t said yes to before it''s chosen' },
    @{ What = 'Y: the line to host on given without its yes and its server''s answer is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ From = (@'
 || !TheLineIsAgreed(theFile.servers[hostChoice]) || !LineAnswered(hostChoice)))
'@); To = (@'
))
'@) } }; Reason = 'Y: RelayList_HostLine (avpx/engine/network/relay_list.cpp line 610) must give the room''s line, or a chosen line only while it has its yes and its server''s answer' },
    @{ What = 'Y: the room''s line set anywhere else is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ Add = (@'

void Keep(int place)
{
	hostRoomLine = place;
}
'@ + "`n") } }; Reason = 'Y: avpx/engine/network/relay_list.cpp uses hostRoomLine in a way this check doesn''t know' },
    @{ What = 'R: a visit made from a line the main thread didn''t hand over is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ From = (@'
ReadTheRelayKeysOn(keysPlace, keysLine, keysRegion, keysAsking);
'@); To = (@'
ReadTheRelayKeysOn(keysPlace, theFile.servers[0], keysRegion, keysAsking);
'@) } }; Reason = 'R: ReadTheRelayKeysOn must be called once, from ListThread (avpx/engine/network/relay_list.cpp line 332), with the line the main thread copied after its yes' },
    @{ What = 'R: and the host''s line made from another'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ Add = (@'

void Again(void)
{
	UseTheHostLine(0, theFile.servers[0]);
}
'@ + "`n") } }; Reason = 'R: UseTheHostLine must be called once, from ListThread (avpx/engine/network/relay_list.cpp line 332)' },
    @{ What = 'R: the host''s line set anywhere else is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ Add = (@'

void Swap(Shared *other)
{
	hostServer = other;
}
'@ + "`n") } }; Reason = 'R: avpx/engine/network/relay_list.cpp line 655 sets hostServer to other: only' },
    @{ What = 'K: a key state read without its lock is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ From = (@'
		check.owner = s;
		int const keyNow = KeyStateOf(s);
'@); To = (@'
		check.owner = s;
		int const keyNow = s->keyState;
'@) } }; Reason = 'K: CallChecked (avpx/engine/network/relay_list.cpp line 130) must hold its key check to its own server, then send nothing through a state with no line' },
    @{ What = 'K: a state with no line that sends is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ From = (@'
		if (keyNow == kKeyNoLine)
		{
			return a;
		}

'@); To = (@'
'@) } }; Reason = 'K: CallChecked (avpx/engine/network/relay_list.cpp line 130) must hold its key check to its own server, then send nothing through a state with no line' },
    @{ What = 'K: a state with no line given one without the yes is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ Add = (@'

void Unlock(void)
{
	shared->keyState = kKeyNotChecked;
}
'@ + "`n") } }; Reason = 'K: avpx/engine/network/relay_list.cpp must write the key that matched in CheckTheServer alone, and a server''s key state only in' },
    @{ What = 'K: the host''s line kept when another is made is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ From = (@'
		ForgetTheHostLine();
		hostServer = NewServer(line);
'@); To = (@'
		hostServer = NewServer(line);
'@) } }; Reason = 'K: UseTheHostLine (avpx/engine/network/relay_list.cpp line 238) must be exactly' },
    @{ What = 'K: a relay-keys visit never forgotten is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ From = (@'
			ForgetTheVisit(visit);
		}
	}

	DWORD WINAPI ListThread
'@); To = (@'
		}
	}

	DWORD WINAPI ListThread
'@) } }; Reason = 'K: ReadTheRelayKeysOn (avpx/engine/network/relay_list.cpp line 316) must end every visit it makes with ForgetTheVisit(visit)' },
    @{ What = 'Y: the lines to visit written anywhere else is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ Add = (@'

void VisitAll(void)
{
	memcpy(shared->visitLines, theFile.servers, sizeof(shared->visitLines));
}
'@ + "`n") } }; Reason = 'Y: avpx/engine/network/relay_list.cpp uses the lines to visit in a way this check doesn''t know' },
    @{ What = 'S: a host through the relay that doesn''t seal is refused'; None = $false; Files = @{ 'avpx/engine/network/networking.cpp' = @{ From = (@'
	host->sendHook = RelaySealedSend;
'@ + "`n"); To = (@'

'@) } }; Reason = 'S: RelayHostStart (avpx/engine/network/networking.cpp line 34) must hear the relay alone and seal what the host sends' },
    @{ What = 'S: a host that goes on without the relay is refused'; None = $false; Files = @{ 'avpx/engine/network/networking.cpp' = @{ From = (@'
			host = NULL;
			return NET_FAIL;
		}

		Con_PrintMessage
'@); To = (@'
			host = NULL;
		}

		Con_PrintMessage
'@) } }; Reason = 'S: Net_HostGame (avpx/engine/network/networking.cpp line 136) must make one host and give it to the relay' },
    @{ What = 'S: a host handed over before the relay is refused'; None = $false; Files = @{ 'avpx/engine/network/networking.cpp' = @{ From = (@'
		const char *notOnline = NULL;
'@ + "`n"); To = (@'
		const char *notOnline = NULL;
		if (Plain()) { return NET_OK; }
'@ + "`n") } }; Reason = 'S: Net_HostGame (avpx/engine/network/networking.cpp line 136) must make one host and give it to the relay' },
    @{ What = 'S: the relay asked only sometimes is refused'; None = $false; Files = @{ 'avpx/engine/network/networking.cpp' = @{ From = (@'
		if (!RelayHostStart(&notOnline))
'@ + "`n"); To = (@'
		if (Sometimes())
		if (!RelayHostStart(&notOnline))
'@ + "`n") } }; Reason = 'S: Net_HostGame (avpx/engine/network/networking.cpp line 136) must make one host and give it to the relay' },
    @{ What = 'S: a host made in a block of its own before the relay is refused'; None = $false; Files = @{ 'avpx/engine/network/networking.cpp' = @{ From = (@'
		host = Net_MakeENetHost(&ServerAddress, kMostClients, kMostMessageBytes, 0, 0);
'@ + "`n"); To = (@'
		if (Plain())
		{
			host = Net_MakeENetHost(&ServerAddress, kMostClients, kMostMessageBytes, 0, 0);
			return NET_OK;
		}
'@ + "`n") } }; Reason = 'S: Net_HostGame (avpx/engine/network/networking.cpp line 136) must make one host and give it to the relay' },
    @{ What = 'S: a lost relay that leaves the host hearing anyone is refused'; None = $false; Files = @{ 'avpx/engine/network/networking.cpp' = @{ From = (@'
		host->intercept = NothingIntercept;
'@ + "`n"); To = (@'
		host->intercept = AnyoneIntercept;
'@ + "`n") } }; Reason = 'S: RelayHostGiveUp (avpx/engine/network/networking.cpp line 59) must end the online game, which then hears nothing' },
    @{ What = 'S: a joiner that connects when handshake B fails is refused'; None = $false; Files = @{ 'avpx/engine/network/networking.cpp' = @{ From = (@'
		if (relayEndToEndJoinFailed)
		{
			enet_host_destroy(host);
			return NET_FAIL;
		}
'@ + "`n"); To = (@'

'@) } }; Reason = 'S: Net_ConnectToSession (avpx/engine/network/networking.cpp line 181) must make handshake B (RelayEndToEndJoin) before it connects' },
    @{ What = 'P: a host with no server named is refused'; None = $false; Files = @{ 'avpx/engine/network/networking.cpp' = @{ From = (@'
	if (online && RelayList_HostLine() < 0)
'@ + "`n"); To = (@'
	if (false)
'@ + "`n") } }; Reason = 'P: Net_HostGame (avpx/engine/network/networking.cpp line 136) must refuse an online game with no server first' },
    @{ What = 'P: and one refused only inside another block'; None = $false; Files = @{ 'avpx/engine/network/networking.cpp' = @{ From = (@'
	if (online && RelayList_HostLine() < 0)
	{
		return NET_FAIL;
	}
'@ + "`n"); To = (@'
	if (Later())
	{
		if (online && RelayList_HostLine() < 0)
		{
			return NET_FAIL;
		}
	}
'@ + "`n") } }; Reason = 'P: Net_HostGame (avpx/engine/network/networking.cpp line 136) must refuse an online game with no server first' },
    @{ What = 'P: and a skirmish made online is refused'; None = $false; Files = @{ 'avpx/engine/network/networking.cpp' = @{ From = (@'
	bool const online = !netGameData.skirmishMode;
'@ + "`n"); To = (@'
	bool online = !netGameData.skirmishMode;
	online = false;
'@ + "`n") } }; Reason = 'P: Net_HostGame (avpx/engine/network/networking.cpp line 136) must refuse an online game with no server first' },
    @{ What = 'P: a join that isn''t through the relay is refused'; None = $false; Files = @{ 'avpx/engine/network/networking.cpp' = @{ From = (@'
	if (!SessionData[sessionNumber].throughRelay)
'@ + "`n"); To = (@'
	if (false)
'@ + "`n") } }; Reason = 'P: Net_ConnectToSession (avpx/engine/network/networking.cpp line 181) must refuse a game that isn''t through the relay first' },
    @{ What = 'P: and one refused only sometimes'; None = $false; Files = @{ 'avpx/engine/network/networking.cpp' = @{ From = (@'
	if (!SessionData[sessionNumber].throughRelay)
'@ + "`n"); To = (@'
	if (Sometimes())
	if (!SessionData[sessionNumber].throughRelay)
'@ + "`n") } }; Reason = 'P: Net_ConnectToSession (avpx/engine/network/networking.cpp line 181) must refuse a game that isn''t through the relay first' },
    @{ What = 'P: an ENet host made anywhere else is refused'; None = $false; Files = @{ 'avpx/engine/network/networking.cpp' = @{ Add = (@'

void Elsewhere()
{
	host = Net_MakeENetHost(NULL, 1, 0, 0, 0);
}
'@ + "`n") } }; Reason = 'P: avpx/engine/network/networking.cpp line 227 makes an ENet host: only Net_HostGame and Net_ConnectToSession may' },
    @{ What = 'P: and one made without Net_MakeENetHost'; None = $false; Files = @{ 'avpx/engine/network/networking.cpp' = @{ Add = (@'

void ByItself()
{
	host = enet_host_create(NULL, 1, 1, 0, 0);
}
'@ + "`n") } }; Reason = 'P: avpx/engine/network/networking.cpp line 227 makes an ENet host by itself: only Net_MakeENetHost' },
    @{ What = 'P: a socket that sends to the whole network is refused'; None = $false; Files = @{ 'avpx/engine/network/networking.cpp' = @{ Add = (@'

void Everyone()
{
	enet_socket_set_option(s, ENET_SOCKOPT_BROADCAST, 1);
}
'@ + "`n") } }; Reason = 'P: avpx/engine/network/networking.cpp line 227 makes a socket that sends to the whole network' },
    @{ What = 'P: a socket made anywhere else is refused'; None = $false; Files = @{ 'avpx/engine/network/networking.cpp' = @{ Add = (@'

void Listen()
{
	s = enet_socket_create(ENET_SOCKET_TYPE_DATAGRAM);
}
'@ + "`n") } }; Reason = 'P: avpx/engine/network/networking.cpp line 227 makes a socket: only LoopbackOnlyAddress may' },
    @{ What = 'P: a socket given a port is refused'; None = $false; Files = @{ 'avpx/engine/network/networking.cpp' = @{ From = (@'
	enet_socket_connect(probe, &to);
'@ + "`n"); To = (@'
	enet_socket_bind(probe, &any);
'@ + "`n") } }; Reason = 'P: avpx/engine/network/networking.cpp line 14 gives a socket a port: nothing may' },
    @{ What = 'P: a search that asks this network is refused'; None = $false; Files = @{ 'avpx/engine/network/networking.cpp' = @{ From = (@'
	NumberOfSessionsFound = 0;
'@ + "`n"); To = (@'
	NumberOfSessionsFound = 0;
	Ask(ENET_HOST_BROADCAST);
'@ + "`n") } }; Reason = 'P: Net_FindAvPSessions (avpx/engine/network/networking.cpp line 220) must only start the list of games found again' },
    @{ What = 'P: the plain game''s own names coming back are refused'; None = $false; Files = @{ 'avpx/engine/network/networking.cpp' = @{ Add = (@'

static int ENET_CALLBACK HomeIntercept(ENetHost *on, ENetEvent *event)
{
	return 0;
}
'@ + "`n") } }; Reason = 'P: avpx/engine/network/networking.cpp line 225 names HomeIntercept' },
    @{ What = 'P: a host''s intercept cleared is refused'; None = $false; Files = @{ 'avpx/engine/network/networking.cpp' = @{ Add = (@'

void Forget()
{
	host->intercept = NULL;
}
'@ + "`n") } }; Reason = 'P: avpx/engine/network/networking.cpp line 227 clears a host''s intercept' },
    @{ What = 'J: a join through a relay chosen by its region is refused'; None = $false; Files = @{ 'avpx/engine/network/networking.cpp' = @{ From = (@'
	return RelayLookUp(line, &relayAddress) ? RelayHandshake(line, region, code) : 0;
'@ + "`n"); To = (@'
	return RelayLookUpByRegion(region, &relayAddress) ? RelayHandshake(line, region, code) : 0;
'@ + "`n") } }; Reason = 'J: RelayJoin (avpx/engine/network/networking.cpp line 119) must take the relay of the game''s own line' },
    @{ What = 'J: a line''s relay read from anywhere but the list''s code is refused'; None = $false; Files = @{ 'avpx/engine/network/networking.cpp' = @{ From = (@'
	if (!RelayList_RelayOf(line, &address, &port) || port < 1)
'@ + "`n"); To = (@'
	address = TheRelayFor(region);
	if (port < 1)
'@ + "`n") } }; Reason = 'J: RelayLookUp (avpx/engine/network/networking.cpp line 69) must read a line''s relay from the list''s code alone' },
    @{ What = 'J: keys taken for another line than the one asked are refused'; None = $false; Files = @{ 'avpx/engine/network/networking.cpp' = @{ From = (@'
	if (came != kRelayKeysCame || keysLine != relayV2Line)
'@ + "`n"); To = (@'
	if (came != kRelayKeysCame)
'@ + "`n") } }; Reason = 'J: a relay''s keys must be asked of its own line' },
    @{ What = 'J: keys asked for without a line are refused'; None = $false; Files = @{ 'avpx/engine/network/networking.cpp' = @{ From = (@'
	if (!RelayList_AskForRelayKeysOn(line, region))
'@ + "`n"); To = (@'
	if (!RelayList_AskForTheKeysOf(region))
'@ + "`n") } }; Reason = 'J: a relay''s keys must be asked of its own line' },
    @{ What = 'J: a join through another line than its game''s is refused'; None = $false; Files = @{ 'avpx/engine/network/networking.cpp' = @{ From = (@'
RelayJoin(SessionData[sessionNumber].serverLine,
'@); To = (@'
RelayJoin(0,
'@) } }; Reason = 'J: Net_ConnectToSession (avpx/engine/network/networking.cpp line 181) must join through the game''s own line' },
    @{ What = 'J: a relay reached from outside the network''s file is refused'; None = $false; Files = @{ 'avpx/renderer/shared/menus.cpp' = (@'
void Elsewhere()
{
	RelayJoin(0, region, code);
}
'@ + "`n") }; Reason = 'J: avpx/renderer/shared/menus.cpp line 3 reaches a relay from outside the network''s own file' },
    @{ What = 'J: a game from no line kept is refused'; None = $false; Files = @{ 'avpx/engine/network/networking.cpp' = @{ From = (@'
	if (line < 0 || line >= RelayList_LineCount())
'@ + "`n"); To = (@'
	if (false)
'@ + "`n") } }; Reason = 'J: Net_AddRelaySession (avpx/engine/network/networking.cpp line 126) must drop a game from no line first' },
    @{ What = 'J: a one-server call named again is refused'; None = $false; Files = @{ 'avpx/engine/network/networking.cpp' = @{ Add = (@'

void TheOldWay()
{
	RelayList_Relays(relays, &named);
}
'@ + "`n") } }; Reason = 'J: avpx/engine/network/networking.cpp line 227 names RelayList_Relays, a call for the one server' },
    @{ What = 'J: the network''s file calling servers.cfg''s code itself is refused'; None = $false; Files = @{ 'avpx/engine/network/networking.cpp' = @{ Add = (@'

void ReadIt()
{
	ServersCfg_GameFolderOf(path, folder, sizeof(folder));
}
'@ + "`n") } }; Reason = 'J: avpx/engine/network/networking.cpp line 227 calls the servers.cfg reader itself' },
    @{ What = 'R: the network''s file reading servers.cfg itself is refused'; None = $false; Files = @{ 'avpx/engine/network/networking.cpp' = @{ Add = (@'

void ReadIt()
{
	ServersCfg_ReadTheGames(&file);
}
'@ + "`n") } }; Reason = 'R: avpx/engine/network/networking.cpp reads servers.cfg: only avpx/engine/network/relay_list.cpp may' },
    @{ What = 'H: a host whose missing choice is refused only later is refused'; None = $false; Files = @{ 'avpx/engine/network/networking.cpp' = @{ From = (@'
	if (line < 0)
	{
		*why = kNoServerChosen;
		return false;
	}

'@ + "`n"); To = (@'

'@) } }; Reason = 'H: RelayHostStart (avpx/engine/network/networking.cpp line 34) must take the relay of the chosen line alone, and refuse first with none' },
    @{ What = 'H: a host on another line than the chosen one is refused'; None = $false; Files = @{ 'avpx/engine/network/networking.cpp' = @{ From = (@'
	if (!host || !RelayLookUp(line, &relayCandidates[0]))
'@ + "`n"); To = (@'
	if (!host || !RelayLookUp(0, &relayCandidates[0]))
'@ + "`n") } }; Reason = 'H: RelayHostStart (avpx/engine/network/networking.cpp line 34) must take the relay of the chosen line alone, and refuse first with none' },
    @{ What = 'H: a relay host started from anywhere else is refused'; None = $false; Files = @{ 'avpx/engine/network/networking.cpp' = @{ Add = (@'

void ElsewhereHosted()
{
	RelayHostStart(&why);
}
'@ + "`n") } }; Reason = 'H: avpx/engine/network/networking.cpp line 227 starts a host through a relay: only Net_HostGame may' },
    # THE PLAYER'S CHOICE (added 2026-11-11 by Melanikus for the AvP port, hash 2, the owner's "No auto choice, they choose"): a line is
    # chosen only by the host page's Enter on that line's row, in its kHostPageChooseIt case; clearing the choice is let through anywhere
    @{ What = 'H: a line chosen to host on anywhere but the host page is refused'; None = $false; Files = @{ 'avpx/renderer/shared/menus.cpp' = (@'
void PickTheFirst()
{
	RelayList_HostOn(0);
}
'@ + "`n") }; Reason = 'H: avpx/renderer/shared/menus.cpp line 3 chooses the line to host on: only the host page''s Enter on a line''s row may' },
    @{ What = 'H: the choice cleared anywhere is let through'; None = $false; Files = @{ 'avpx/renderer/shared/menus.cpp' = (@'
void ForgetTheChoice()
{
	RelayList_HostOn(-1);
}
'@ + "`n") }; Passes = 'Online play is only the safe way' },
    @{ What = 'H: the host page choosing a line in its kHostPageChooseIt case is let through'; None = $false; Files = @{ 'avpx/game/menus/host_page.cpp' = (@'
bool HostPage_PressedRow(int row)
{
	int const place = row - kHostPageLineRowFirst;

	switch (HostPage_Pressed(false, says))
	{
		case kHostPageChooseIt:
			if (RelayList_HostOn(place))
			{
				return true;
			}

			return false;

		default:
			return false;
	}
}
'@ + "`n") }; Passes = 'Online play is only the safe way' },
    @{ What = 'H: the host page choosing a line outside its kHostPageChooseIt case is refused'; None = $false; Files = @{ 'avpx/game/menus/host_page.cpp' = (@'
bool HostPage_PressedRow(int row)
{
	int const place = row - kHostPageLineRowFirst;

	switch (HostPage_Pressed(false, says))
	{
		case kHostPageChooseIt:
			return false;

		default:
			if (RelayList_HostOn(place))
			{
				return true;
			}

			return false;
	}
}
'@ + "`n") }; Reason = 'H: HostPage_PressedRow (avpx/game/menus/host_page.cpp line 1) must choose a line once, only in its kHostPageChooseIt case' },
    @{ What = 'H: and a host page that chooses twice is refused'; None = $false; Files = @{ 'avpx/game/menus/host_page.cpp' = (@'
bool HostPage_PressedRow(int row)
{
	int const place = row - kHostPageLineRowFirst;
	(void)RelayList_HostOn(place);

	switch (HostPage_Pressed(false, says))
	{
		case kHostPageChooseIt:
			if (RelayList_HostOn(place))
			{
				return true;
			}

			return false;

		default:
			return false;
	}
}
'@ + "`n") }; Reason = 'H: HostPage_PressedRow (avpx/game/menus/host_page.cpp line 1) must choose a line once, only in its kHostPageChooseIt case' },
    # Rule O (added 2026-11-11 by Melanikus for the AvP port; the owner's ruling R-GOAL-9, "Online off in beta.2"): only a build made with
    # AVPX_ONLINE_PLAY reads servers.cfg, and nothing of this repository's own makes one. The model above passes it; each case is one way
    # back to a build that plays online.
    @{ What = 'O: the define made in a header of its own is refused'; None = $false; Files = @{ 'avpx/renderer/shared/online.h' = "#define AVPX_ONLINE_PLAY 1`n" };
        Reason = 'O: the game''s code must name the define AVPX_ONLINE_PLAY once, in avpx/engine/network/relay_list.cpp''s ThisBuildPlaysOnline, and nowhere else' },
    @{ What = 'O: a ThisBuildPlaysOnline that says yes without the define is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ From = "#else`n`t`treturn false;`n#endif`n"; To = "#else`n`t`treturn true;`n#endif`n" } };
        Reason = 'O: ThisBuildPlaysOnline (avpx/engine/network/relay_list.cpp line' },
    @{ What = 'O: servers.cfg read before the question is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ From = "`t`tstatic ServersCfgFileRead file;`n`n`t`tif (!ThisBuildPlaysOnline())"; To = "`t`tstatic ServersCfgFileRead file;`n`t`tServersCfg_ReadTheGames(&file);`n`n`t`tif (!ThisBuildPlaysOnline())" } };
        Reason = 'O: Server() (avpx/engine/network/relay_list.cpp line' },
    @{ What = 'O: servers.cfg read by a build that plays no online games is refused'; None = $false; Files = @{ 'avpx/engine/network/relay_list.cpp' = @{ From = "`t`t`tfile.serverCount = 0;`n"; To = "`t`t`tServersCfg_ReadTheGames(&file);`n" } };
        Reason = 'O: Server() (avpx/engine/network/relay_list.cpp line' },
    @{ What = 'O: a project that makes the define for every build is refused'; None = $false; Files = @{ 'projects/windows/AvP.vcxproj' = @{ From = "<ItemDefinitionGroup Condition=""'`$(AvpxOnlinePlay)'=='1'"">"; To = '<ItemDefinitionGroup>' } };
        Reason = 'O: projects/windows/AvP.vcxproj must make AVPX_ONLINE_PLAY only in its one group for the property AvpxOnlinePlay=1' },
    @{ What = 'O: no project file at all is refused'; None = $false; Files = @{ 'projects/windows/AvP.vcxproj' = $null }; Reason = 'O: projects/windows/AvP.vcxproj isn''t there' },
    @{ What = 'O: release.yml asking for a build that plays online is refused'; None = $false; Files = @{ '.github/workflows/release.yml' = "        run: msbuild projects/windows/AvP.vcxproj /p:Configuration=Release /p:AvpxOnlinePlay=1`n" };
        Reason = 'O: .github/workflows/release.yml names AvpxOnlinePlay or AVPX_ONLINE_PLAY' },
    @{ What = 'O: build.yml giving the property as an environment variable, in other capitals, is refused'; None = $false; Files = @{ '.github/workflows/build.yml' = "    env:`n      AVPXONLINEPLAY: '1'`n" };
        Reason = 'O: .github/workflows/build.yml names AvpxOnlinePlay or AVPX_ONLINE_PLAY' },
    @{ What = 'O: a workflow that sets CL is refused'; None = $false; Files = @{ '.github/workflows/build.yml' = "    env:`n      CL: /DSOMETHING`n" };
        Reason = 'O: .github/workflows/build.yml sets CL or _CL_' },
    @{ What = 'O: a tool script that asks for the property is refused'; None = $false; Files = @{ 'tools/build-and-package.ps1' = "& msbuild projects/windows/AvP.vcxproj /p:AvpxOnlinePlay=1`n" };
        Reason = 'O: tools/build-and-package.ps1 names AvpxOnlinePlay or AVPX_ONLINE_PLAY' },
    @{ What = 'O: a Directory.Build.props that sets the property is refused'; None = $false; Files = @{ 'Directory.Build.props' = "<Project><PropertyGroup><AvpxOnlinePlay>1</AvpxOnlinePlay></PropertyGroup></Project>`n" };
        Reason = 'O: Directory.Build.props names AvpxOnlinePlay or AVPX_ONLINE_PLAY' }
)

foreach ($case in $onlineCases)
{
    Clear-Work
    # Every text's line ends are taken as plain ones first, whatever git made of this file's, so a change is found in the model as it's written
    $all = @{}
    if (-not $case.None) { foreach ($name in $onlineGood.Keys) { $all[$name] = $onlineGood[$name] -replace "`r", '' } }

    foreach ($name in $case.Files.Keys)
    {
        $change = $case.Files[$name]

        if ($null -eq $change) { $all.Remove($name) }
        elseif ($change -is [string]) { $all[$name] = $change -replace "`r", '' }
        elseif ($change.ContainsKey('Add')) { $all[$name] = "$($all[$name])" + ($change.Add -replace "`r", '') }
        else
        {
            $text = $all[$name]
            $from = $change.From -replace "`r", ''
            $at = $text.IndexOf($from, [System.StringComparison]::Ordinal)
            Check ($at -ge 0 -and $at -eq $text.LastIndexOf($from, [System.StringComparison]::Ordinal)) "$($case.What): its change is in the model's $name exactly once"
            if ($at -ge 0) { $all[$name] = $text.Substring(0, $at) + ($change.To -replace "`r", '') + $text.Substring($at + $from.Length) }
        }
    }

    # <CR> is the one carriage return a case needs, written so that git can't change it
    foreach ($name in $all.Keys) { Write-File (Join-Path $work $name) ($all[$name] -replace '<CR>', "`r") }
    Write-GameFoldersFile

    if ($case.ContainsKey('Passes'))
    {
        $result = Run-Script 'check-online-play.ps1' @('-Repository', $work)
        Check ($result.Code -eq 0 -and $result.Text.Contains($case.Passes)) "$($case.What). It said: $($result.Text)"
    }
    else
    {
        Expect-Refused 'check-online-play.ps1' @('-Repository', $work) $case.Reason $case.What
    }
}

# The real repository, as it is now: only what git tracks. If this is ever refused, a way online that isn't the safe one has come in,
# or the check has started to refuse the real code's own forms.
Clear-Work

foreach ($tracked in @(& git -C $repository ls-files))
{
    $from = Join-Path $repository $tracked

    if (Test-Path -LiteralPath $from -PathType Leaf)
    {
        $to = Join-Path $work $tracked
        New-Item -ItemType Directory -Force (Split-Path -Parent $to) | Out-Null
        Copy-Item -LiteralPath $from -Destination $to -Force
    }
}

$result = Run-Script 'check-online-play.ps1' @('-Repository', $work)
Check ($result.Code -eq 0 -and $result.Text.Contains('Online play is only the safe way')) "the real repository's game plays online only the safe way. It said: $($result.Text)"

# --- The same bytes every time (Frost 2026-11-22, Bishop 2's order after #288 and #289): tools/check-deterministic-build.ps1, on a copy of this
# repository's own solution, projects, vcpkg configuration and triplet, so the first row proves the real ones pass. Each row after it breaks one
# thing in one of them, and must be refused for that reason. The text a row changes must be in its file exactly once, so a row can't quietly
# stop breaking anything when a project changes.
# The projects copied are the ones the real solution names, read from it here the way the check reads it, so a project added to the solution or
# taken out of it needs no change to this test (2026-12-01, Bishop's order: Dietrich's #343 takes smackerenc_dynamic out of AvP.sln, and whichever
# of the two merges second must still pass). The rows below break only AvP, binkdec_dynamic, smackerdec_dynamic and the shader_bake AvP builds,
# which all of them keep.
$deterministicFiles = @('projects/windows/AvP.sln', 'vcpkg-configuration.json', 'vcpkg-overlay-triplets/x86-windows.cmake', 'vcpkg-overlay-triplets/x64-windows.cmake')
$repositoryFull = [System.IO.Path]::GetFullPath($repository).TrimEnd('\', '/')

foreach ($line in [System.IO.File]::ReadAllLines((Join-Path $repository 'projects/windows/AvP.sln')))
{
    $match = [regex]::Match($line, '^Project\("\{8BC9CEB8-8B4A-11D0-8D11-00A0C91BC942\}"\) = "[^"]+", "([^"]+\.vcxproj)", "\{[0-9A-Fa-f-]{36}\}"$', [System.Text.RegularExpressions.RegexOptions]::IgnoreCase)

    if ($match.Success)
    {
        # The solution names a project from its own folder, with backslashes; the list holds it from the repository's root, with forward slashes
        $full = [System.IO.Path]::GetFullPath((Join-Path (Join-Path $repository 'projects/windows') $match.Groups[1].Value.Replace('\', '/')))

        if (-not $full.StartsWith($repositoryFull + [System.IO.Path]::DirectorySeparatorChar, [System.StringComparison]::OrdinalIgnoreCase))
        {
            throw "the same-bytes test: the solution names a project outside the repository: $($match.Groups[1].Value)"
        }

        $deterministicFiles += $full.Substring($repositoryFull.Length + 1).Replace('\', '/')
    }
}

# And the projects those build themselves, through an MSBuild task (AvP.vcxproj builds tools/shader_bake/shader_bake.vcxproj so; added 2026-12-18
# for the AvP port), read from each project's MSBuild tasks the way the check reads them
foreach ($builderFile in @($deterministicFiles | Where-Object { $_.EndsWith('.vcxproj', [System.StringComparison]::OrdinalIgnoreCase) }))
{
    $builderFolder = Split-Path -Parent (Join-Path $repository $builderFile)

    foreach ($builderTask in [regex]::Matches([System.IO.File]::ReadAllText((Join-Path $repository $builderFile)), '<MSBuild\s[^>]*?\bProjects="([^"]+)"'))
    {
        foreach ($builtName in @($builderTask.Groups[1].Value -split ';' | ForEach-Object { $_.Trim() } | Where-Object { $_ -ne '' }))
        {
            $builtFull = [System.IO.Path]::GetFullPath((Join-Path $builderFolder $builtName.Replace('\', '/')))

            if (-not $builtFull.StartsWith($repositoryFull + [System.IO.Path]::DirectorySeparatorChar, [System.StringComparison]::OrdinalIgnoreCase))
            {
                throw "the same-bytes test: $builderFile builds a project outside the repository: $builtName"
            }

            $builtFile = $builtFull.Substring($repositoryFull.Length + 1).Replace('\', '/')

            if ($deterministicFiles -cnotcontains $builtFile)
            {
                $deterministicFiles += $builtFile
            }
        }
    }
}

if ($deterministicFiles.Count -lt 4)
{
    throw 'the same-bytes test: projects/windows/AvP.sln names no C++ project'
}

$deterministicArguments = @('-Repository', $work)

function Make-DeterministicRepository([string]$name = '', [string]$from = '', [string]$to = '')
{
    Clear-Work

    # a row that breaks a file the solution no longer builds would break nothing, so it stops the test instead
    if ($name -and $deterministicFiles -cnotcontains $name)
    {
        throw "a row of the same-bytes test changes $name, which isn't one of the files the check reads"
    }

    foreach ($file in $deterministicFiles)
    {
        $text = [System.IO.File]::ReadAllText((Join-Path $repository $file))

        if ($file -ceq $name)
        {
            $at = $text.IndexOf($from, [System.StringComparison]::Ordinal)

            if ($at -lt 0 -or $text.IndexOf($from, $at + 1, [System.StringComparison]::Ordinal) -ge 0)
            {
                throw "a row of the same-bytes test changes text that isn't in $file exactly once: $from"
            }

            $text = $text.Substring(0, $at) + $to + $text.Substring($at + $from.Length)
        }

        Write-File (Join-Path $work $file) $text
    }
}

Make-DeterministicRepository
$result = Run-Script 'check-deterministic-build.ps1' $deterministicArguments
Check ($result.Code -eq 0 -and $result.Text.Contains('build the same bytes every time')) "the real solution's projects and vcpkg's triplet build the same bytes every time. It said: $($result.Text)"

$avpProject = 'projects/windows/AvP.vcxproj'
$tripletFile = 'vcpkg-overlay-triplets/x86-windows.cmake'
$shaderBakeProject = 'tools/shader_bake/shader_bake.vcxproj'
$tripletLine = 'set(VCPKG_LINKER_FLAGS "/PDBALTPATH:%_PDB% /Brepro")'
$x64TripletFile = 'vcpkg-overlay-triplets/x64-windows.cmake'
$deterministicRows = @(
    @{ File = $avpProject; From = '/we4834 /Brepro /experimental'; To = '/we4834 /experimental'; Reason = 'AvP: the Release compile has no /Brepro'; What = 'the game compiled without /Brepro is refused' },
    @{ File = $avpProject; From = '/we4834 /Brepro /experimental'; To = '/we4834 /brepro /experimental'; Reason = 'AvP: the Release compile has no /Brepro'; What = 'and with /Brepro spelled another way' },
    @{ File = $avpProject; From = '/Brepro /experimental:deterministic /pathmap'; To = '/Brepro /pathmap'; Reason = 'AvP: the Release compile has no /experimental:deterministic'; What = 'and without /experimental:deterministic' },
    @{ File = $avpProject; From = ' /pathmap:$([System.IO.Path]::GetFullPath(''$(MSBuildProjectDirectory)\..\..''))\=\AvP\</AdditionalOptions>'; To = '</AdditionalOptions>'; Reason = 'AvP: the Release compile has no /pathmap:'; What = 'and without /pathmap' },
    @{ File = $avpProject; From = '/PDBALTPATH:%_PDB% /Brepro %(AdditionalOptions)'; To = '/PDBALTPATH:%_PDB% %(AdditionalOptions)'; Reason = 'AvP: the Release link has no /Brepro'; What = 'the game linked without /Brepro is refused' },
    @{ File = 'dependencies/libbinkdec/win32/VS2026/binkdec_dynamic.vcxproj'; From = '<AdditionalOptions>/Brepro /experimental'; To = '<AdditionalOptions>/experimental'; Reason = 'binkdec_dynamic: the Release compile has no /Brepro'; What = 'a library of ours compiled without /Brepro is refused' },
    @{ File = 'dependencies/libsmackerdec/win32/VS2026/smackerdec_dynamic.vcxproj'; From = '/PDBALTPATH:%_PDB% /Brepro'; To = '/PDBALTPATH:%_PDB%'; Reason = 'smackerdec_dynamic: the Release link has no /Brepro'; What = 'and one linked without it' },
    @{ File = $shaderBakeProject; From = '<AdditionalOptions>/Brepro /experimental'; To = '<AdditionalOptions>/experimental'; Reason = 'shader_bake: the Release compile has no /Brepro'; What = 'a program the game builds through an MSBuild task, compiled without /Brepro, is refused' },
    @{ File = $shaderBakeProject; From = '/PDBALTPATH:%_PDB% /Brepro'; To = '/PDBALTPATH:%_PDB%'; Reason = 'shader_bake: the Release link has no /Brepro'; What = 'and linked without it' },
    @{ File = $avpProject; From = 'Properties="Configuration=$(Configuration);'; To = 'Properties="Configuration=Debug;'; Reason = "AvP: an MSBuild task doesn't hand on the build's own Configuration"; What = 'a task that builds it as Debug is refused' },
    @{ File = $avpProject; From = 'Properties="Configuration=$(Configuration);'; To = 'Properties="Configuration=$(Configuration);Configuration=Debug;'; Reason = "AvP: an MSBuild task doesn't hand on the build's own Configuration"; What = 'and one that gives it twice (MSBuild takes the last)' },
    @{ File = $avpProject; From = ';Platform=$(Platform);'; To = ';'; Reason = "AvP: an MSBuild task doesn't hand on the build's own Platform"; What = 'and one that doesn''t hand on the platform' },
    @{ File = $avpProject; From = 'Projects="..\..\tools\shader_bake\shader_bake.vcxproj"'; To = 'Projects="$(ShaderBakeProject)"'; Reason = "which this can't read as a C++ project's path"; What = 'and one whose project is named by a property, which can''t be told' },
    @{ File = $avpProject; From = 'Projects="..\..\tools\shader_bake\shader_bake.vcxproj"'; To = 'Projects="..\..\..\outside\shader_bake.vcxproj"'; Reason = 'is outside the repository'; What = 'and one that builds a project outside the repository' },
    @{ File = $avpProject; From = "`n</Project>"; To = "`n  <ItemDefinitionGroup Condition=`"'`$(Configuration)'=='Release'`">`r`n    <ClCompile />`r`n  </ItemDefinitionGroup>`r`n</Project>"; Reason = 'AvP: 2 Release ItemDefinitionGroups'; What = 'a second Release group, which could undo the first, is refused' },
    @{ File = $avpProject; From = "`n</Project>"; To = "`n  <ItemDefinitionGroup>`r`n    <Link>`r`n      <AdditionalOptions>/INCREMENTAL</AdditionalOptions>`r`n    </Link>`r`n  </ItemDefinitionGroup>`r`n</Project>"; Reason = "AvP: an AdditionalOptions in Link outside the Debug group doesn't keep %(AdditionalOptions)"; What = 'a group for every build that replaces the link''s switches is refused' },
    @{ File = $avpProject; From = "`n</Project>"; To = "`n  <ItemGroup>`r`n    <ClCompile Include=`"..\..\avpx\renderer\shared\one.cpp`">`r`n      <AdditionalOptions>/O1</AdditionalOptions>`r`n    </ClCompile>`r`n  </ItemGroup>`r`n</Project>"; Reason = "AvP: an AdditionalOptions in ClCompile outside the Debug group doesn't keep %(AdditionalOptions)"; What = 'and one file whose own switches replace them' },
    @{ File = $avpProject; From = '<Project '; To = '<!DOCTYPE Project [ <!ENTITY more "x"> ]><Project '; Reason = "can't be read as a project"; What = 'a project with a DTD is refused, and nothing it names is fetched' },
    @{ File = 'projects/windows/AvP.sln'; From = '"..\..\dependencies\libbinkdec\win32\VS2026\binkdec_dynamic.vcxproj"'; To = '"..\..\..\outside\binkdec_dynamic.vcxproj"'; Reason = 'is outside the repository'; What = 'a project outside the repository is refused' },
    @{ File = 'projects/windows/AvP.sln'; From = '"..\..\dependencies\libbinkdec\win32\VS2026\binkdec_dynamic.vcxproj"'; To = '"..\..\dependencies\libbinkdec\win32\VS2026\gone.vcxproj"'; Reason = "the solution's project binkdec_dynamic isn't there"; What = 'and one that is missing' },
    @{ File = 'projects/windows/AvP.sln'; From = 'Project("{8BC9CEB8-8B4A-11D0-8D11-00A0C91BC942}") = "binkdec_dynamic"'; To = 'Project("{FAE04EC0-301F-11D3-BF4B-00C04F79EFBC}") = "binkdec_dynamic"'; Reason = 'which is not a C++ project this knows how to check'; What = 'and a kind of project this can''t read' },
    @{ File = 'projects/windows/AvP.sln'; From = '{E92ED1F6-64A1-43CF-BD8A-4D6B68CB7EEC}.Release|Win32.ActiveCfg = Release|Win32'; To = '{E92ED1F6-64A1-43CF-BD8A-4D6B68CB7EEC}.Release|Win32.ActiveCfg = Debug|Win32'; Reason = "binkdec_dynamic: the solution's Release|Win32 builds it as Debug|Win32"; What = 'a library the solution builds as Debug in its Release is refused (Dietrich''s NIT 1)' },
    @{ File = 'projects/windows/AvP.sln'; From = '{E92ED1F6-64A1-43CF-BD8A-4D6B68CB7EEC}.Release|Win32.Build.0 = Release|Win32'; To = ''; Reason = "binkdec_dynamic: the solution's Release|Win32 doesn't build it"; What = 'and one the solution doesn''t build in its Release' },
    @{ File = 'projects/windows/AvP.sln'; From = '{E92ED1F6-64A1-43CF-BD8A-4D6B68CB7EEC}.Release|x64.Build.0 = Release|x64'; To = ''; Reason = "binkdec_dynamic: the solution's Release|x64 doesn't build it"; What = 'and one the solution doesn''t build in its 64-bit Release' },
    @{ File = 'projects/windows/AvP.sln'; From = '{E92ED1F6-64A1-43CF-BD8A-4D6B68CB7EEC}.Release|x64.ActiveCfg = Release|x64'; To = '{E92ED1F6-64A1-43CF-BD8A-4D6B68CB7EEC}.Release|x64.ActiveCfg = Release|Win32'; Reason = "binkdec_dynamic: the solution's Release|x64 builds it as Release|Win32"; What = 'and one its 64-bit Release builds as 32-bit' },
    @{ File = $avpProject; From = '<AdditionalOptions> /J /we4834 /Brepro'; To = '<AdditionalOptions Condition="''$(Platform)''==''Win32''"> /J /we4834 /Brepro'; Reason = 'AvP: the Release AdditionalOptions holding the switches has a condition of its own'; What = 'switches kept for one platform only, so the other builds without them, are refused' },
    @{ File = 'projects/windows/AvP.sln'; From = '{E92ED1F6-64A1-43CF-BD8A-4D6B68CB7EEC}.Release|Win32.ActiveCfg = Release|Win32'; To = "{E92ED1F6-64A1-43CF-BD8A-4D6B68CB7EEC}.Release|Win32.ActiveCfg = Release|Win32`r`n`t`t{E92ED1F6-64A1-43CF-BD8A-4D6B68CB7EEC}.Release|Win32.ActiveCfg = Debug|Win32"; Reason = 'more than once'; What = 'and one the solution maps twice' },
    @{ File = 'vcpkg-configuration.json'; From = '"overlay-triplets": ["./vcpkg-overlay-triplets"]'; To = '"overlay-triplets": ["./elsewhere"]'; Reason = "overlay-triplets doesn't name ./vcpkg-overlay-triplets"; What = 'vcpkg told to use other triplets is refused' },
    @{ File = $tripletFile; From = $tripletLine; To = 'set(VCPKG_LINKER_FLAGS "/PDBALTPATH:%_PDB%")'; Reason = "the triplet's VCPKG_LINKER_FLAGS has no /Brepro"; What = 'vcpkg''s libraries linked without /Brepro are refused' },
    @{ File = $tripletFile; From = $tripletLine; To = 'set(VCPKG_LINKER_FLAGS "/PDBALTPATH:%_PDB%") # /Brepro'; Reason = "the triplet's VCPKG_LINKER_FLAGS has no /Brepro"; What = 'and with /Brepro only in a comment' },
    @{ File = $tripletFile; From = $tripletLine; To = "$tripletLine`r`nset(VCPKG_LINKER_FLAGS `"/PDBALTPATH:%_PDB%`")"; Reason = "the triplet's VCPKG_LINKER_FLAGS has no /Brepro"; What = 'and set again after without it' },
    @{ File = $tripletFile; From = $tripletLine; To = "$tripletLine`r`n$tripletLine"; Reason = 'sets VCPKG_LINKER_FLAGS 2 times'; What = 'and set twice' },
    @{ File = $tripletFile; From = $tripletLine; To = '# no linker flags'; Reason = 'sets VCPKG_LINKER_FLAGS 0 times'; What = 'and not set at all' },
    @{ File = $tripletFile; From = $tripletLine; To = "$tripletLine`r`nset(VCPKG_LINKER_FLAGS_RELEASE `"/OPT:REF`")"; Reason = "the triplet's VCPKG_LINKER_FLAGS_RELEASE has no /Brepro"; What = 'and release flags of its own without it' },
    @{ File = $tripletFile; From = $tripletLine; To = "$tripletLine`r`nstring(APPEND VCPKG_LINKER_FLAGS `" /INCREMENTAL`")"; Reason = "changes the linker's flags in a way this can't read"; What = 'and flags added a way this can''t read' },
    @{ File = $tripletFile; From = $tripletLine; To = 'set(VCPKG_LINKER_FLAGS "${OTHER_FLAGS} /Brepro")'; Reason = "changes the linker's flags in a way this can't read"; What = 'and flags taken from somewhere else' },
    # Both triplets, each held to /PDBALTPATH:%_PDB% too, and a refusal names the triplet (added 2026-12-18 for the AvP port: x64-windows builds the 64-bit game's libraries)
    @{ File = $tripletFile; From = $tripletLine; To = 'set(VCPKG_LINKER_FLAGS "/Brepro")'; Reason = "x86-windows: the triplet's VCPKG_LINKER_FLAGS has no /PDBALTPATH:%_PDB%"; What = 'vcpkg''s libraries linked without /PDBALTPATH:%_PDB% are refused' },
    @{ File = $x64TripletFile; From = $tripletLine; To = 'set(VCPKG_LINKER_FLAGS "/PDBALTPATH:%_PDB%")'; Reason = "x64-windows: the triplet's VCPKG_LINKER_FLAGS has no /Brepro"; What = 'the 64-bit libraries linked without /Brepro are refused' },
    @{ File = $x64TripletFile; From = $tripletLine; To = 'set(VCPKG_LINKER_FLAGS "/Brepro")'; Reason = "x64-windows: the triplet's VCPKG_LINKER_FLAGS has no /PDBALTPATH:%_PDB%"; What = 'and without /PDBALTPATH:%_PDB%' },
    @{ File = $x64TripletFile; From = $tripletLine; To = '# no linker flags'; Reason = 'x64-windows: the triplet sets VCPKG_LINKER_FLAGS 0 times'; What = 'and with no linker flags at all, as vcpkg''s own x64-windows has' }
)

foreach ($row in $deterministicRows)
{
    Make-DeterministicRepository $row.File $row.From $row.To
    Expect-Refused 'check-deterministic-build.ps1' $deterministicArguments $row.Reason $row.What
}

Make-DeterministicRepository $avpProject "`n</Project>" "`n  <ItemGroup>`r`n    <ClCompile Include=`"..\..\avpx\renderer\shared\one.cpp`">`r`n      <AdditionalOptions>%(AdditionalOptions) /O1</AdditionalOptions>`r`n    </ClCompile>`r`n  </ItemGroup>`r`n</Project>"
$result = Run-Script 'check-deterministic-build.ps1' $deterministicArguments
Check ($result.Code -eq 0) "one file's own switches that keep %(AdditionalOptions) are let through. It said: $($result.Text)"

$buildScript = [System.IO.File]::ReadAllText((Join-Path $repository 'tools/build-and-package.ps1'))
$deterministicCall = [regex]::Match($buildScript, '& \(Join-Path \$PSScriptRoot ''check-deterministic-build\.ps1''\)\r?\nif \(\$LASTEXITCODE -ne 0\) \{ throw ')
$deterministicAt = if ($deterministicCall.Success) { $deterministicCall.Index } else { -1 }
$vcpkgAt = $buildScript.IndexOf("'vcpkg.exe') install", [System.StringComparison]::Ordinal)
$msbuildAt = $buildScript.IndexOf('& $msbuild projects\windows\AvP.sln', [System.StringComparison]::Ordinal)
Check ($deterministicAt -gt 0 -and $vcpkgAt -gt $deterministicAt -and $msbuildAt -gt $deterministicAt) 'tools/build-and-package.ps1 runs the same-bytes check before vcpkg or MSBuild builds anything, and stops when it refuses'

# --- The checks that ask GitHub. There's no network here, so all that can be tried is that it refuses to go on without being on avpx_main.
Make-GoodRepository
$savedRef = $env:GITHUB_REF
$env:GITHUB_REF = 'refs/heads/some-other-branch'
$result = Run-Script 'check-release.ps1' @('-Version', $good, '-Repository', $work)
$env:GITHUB_REF = $savedRef
Check ($result.Code -ne 0 -and $result.Text.Contains('REFUSED: a release can only be started from avpx_main')) "another branch is refused. It said: $($result.Text)"

# --- The package
$commit = 'abcdef0123456789abcdef0123456789abcdef01'
$package = Join-Path $work 'package'
$packageRepository = Join-Path $work 'repo'

function Write-Sums
{
    $folder = (Resolve-Path -LiteralPath $package).Path
    $sums = @(Get-ChildItem -LiteralPath $package -Recurse -File | Where-Object { $_.Name -ne 'SHA256SUMS.txt' } | ForEach-Object {
        '{0}  {1}' -f (Get-FileHash -Algorithm SHA256 -LiteralPath $_.FullName).Hash.ToLower(), ($_.FullName.Substring($folder.Length + 1) -replace '\\', '/')
    })
    [System.IO.File]::WriteAllLines((Join-Path $package 'SHA256SUMS.txt'), $sums)
}

# The programs every package carries in bin (tools/package-programs.txt, AvP issue #343): the game and its 10 libraries, each with its line in
# licences/README.txt. OpenAL Soft's names its source, which goes with it.
$packagePrograms = @('AvPx.exe', 'D3DCompiler_43.dll', 'd3dx9_43.dll', 'OpenAL32.dll', 'fmt.dll', 'libbinkdec.dll', 'libsmackerdec.dll', 'pthreadVC3.dll',
    'vcruntime140.dll', 'msvcp140.dll', 'msvcp140_atomic_wait.dll')
$goodLicenceLines = @(foreach ($name in $packagePrograms)
{
    switch ($name)
    {
        'AvPx.exe' { 'bin/AvPx.exe: the game, with ENet in it (licences/ENet.txt, MIT).' }
        'D3DCompiler_43.dll' { "bin/D3DCompiler_43.dll: Microsoft's shader compiler (licences/D3DX.txt)." }
        'd3dx9_43.dll' { "bin/d3dx9_43.dll: Microsoft's D3DX (licences/D3DX.txt)." }
        'OpenAL32.dll' { 'bin/OpenAL32.dll: OpenAL Soft (licences/OpenAL-Soft.txt). Its source: licences/sources/openal-soft/openal.tar.gz, and licences/sources/openal-soft/port, here.' }
        default { "bin/$($name): a library (licences/Library.txt)." }
    }
})

# licences/README.txt with these lines under its heading
function Write-Licences([string[]]$lines)
{
    Write-File (Join-Path $package 'licences/README.txt') ("The libraries and their licences.`n`n" + ($lines -join "`n") + "`n")
}

# The good lines, with the one for bin/<name> said another way (or left out, with no text)
function Licence-LinesWith([string]$name, [string]$text)
{
    return @($goodLicenceLines | ForEach-Object { if ($_.StartsWith("bin/$($name): ")) { if ($text) { $text } } else { $_ } })
}

function Make-GoodPackage
{
    Clear-Work
    foreach ($name in 'License.txt', 'PLAYTEST.md') { Write-File (Join-Path $package $name) $name }
    foreach ($name in $packagePrograms) { Write-File (Join-Path $package "bin/$name") "bin/$name" }
    Write-File (Join-Path $package 'BUILD.txt') "avpx_main $commit"
    Write-File (Join-Path $package 'shaders/reliefMain.psh') 'shader one'
    Write-File (Join-Path $package 'shaders/volume.vsh') 'shader two'
    Write-File (Join-Path $packageRepository 'avpx/shaders/hlsl/reliefMain.psh') 'shader one'
    Write-File (Join-Path $packageRepository 'avpx/shaders/hlsl/volume.vsh') 'shader two'
    # One of our game files, in a folder, as the game folder wants it, with the commit's list naming it
    Write-File (Join-Path $package 'avp_huds/Ours.rif') 'a model'
    $modelHash = (Get-FileHash -Algorithm SHA256 -LiteralPath (Join-Path $package 'avp_huds/Ours.rif')).Hash.ToLower()
    Write-File (Join-Path $packageRepository 'package-files/SHA256SUMS.txt') "$modelHash  avp_huds/Ours.rif"
    Write-File (Join-Path $packageRepository 'package-files/avp_huds/Ours.rif') 'a model'
    # Its licences, with the list of which is whose
    Write-Licences $goodLicenceLines
    Write-File (Join-Path $package 'licences/ENet.txt') 'the ENet licence'
    Write-File (Join-Path $package 'licences/D3DX.txt') 'the D3DX licence'
    Write-File (Join-Path $package 'licences/OpenAL-Soft.txt') 'the OpenAL Soft licence'
    Write-File (Join-Path $package 'licences/Library.txt') 'a library''s licence'
    Write-File (Join-Path $package 'licences/sources/openal-soft/openal.tar.gz') 'its source'
    Write-File (Join-Path $package 'licences/sources/openal-soft/port/portfile.cmake') 'how it is built'
    Write-Sums
}

function Package-Arguments { return @('-Package', $package, '-Commit', $commit, '-Repository', $packageRepository) }

Make-GoodPackage
$result = Run-Script 'check-release-package.ps1' (Package-Arguments)
Check ($result.Code -eq 0) "a good package passes. It said: $($result.Text)"

# Each program and library in bin comes with its licence (LICENCE-NOTICES-1)
Make-GoodPackage
Remove-Item -LiteralPath (Join-Path $package 'licences/README.txt')
Write-Sums
Expect-Refused 'check-release-package.ps1' (Package-Arguments) 'licences/README.txt is not in the package' 'a package without its list of licences is refused'

Make-GoodPackage
Write-Licences (Licence-LinesWith 'fmt.dll' '')
Write-Sums
Expect-Refused 'check-release-package.ps1' (Package-Arguments) "bin/fmt.dll isn't named in licences/README.txt, so its licence wouldn't go with it" 'a library in bin with no licence named is refused'

Make-GoodPackage
Add-Content -LiteralPath (Join-Path $package 'licences/README.txt') -Value 'bin/AvPx.exe: again (licences/ENet.txt).'
Write-Sums
Expect-Refused 'check-release-package.ps1' (Package-Arguments) 'bin/AvPx.exe is named more than once in licences/README.txt' 'and one named twice is refused'

Make-GoodPackage
Write-File (Join-Path $package 'licences/README.txt') "bin/AvPx.exe: the game, with no licence named.`nbin/D3DCompiler_43.dll: (licences/D3DX.txt)`nbin/d3dx9_43.dll: (licences/D3DX.txt)`n"
Write-Sums
Expect-Refused 'check-release-package.ps1' (Package-Arguments) 'licences/README.txt names no licence for bin/AvPx.exe' 'a line that names no licence is refused'

Make-GoodPackage
Remove-Item -LiteralPath (Join-Path $package 'licences/D3DX.txt')
Write-Sums
Expect-Refused 'check-release-package.ps1' (Package-Arguments) 'licences/D3DX.txt, the licence for bin/' 'a licence that is named but not there is refused'

Make-GoodPackage
Write-File (Join-Path $package 'licences/ENet.txt') ''
Write-Sums
Expect-Refused 'check-release-package.ps1' (Package-Arguments) 'licences/ENet.txt, the licence for bin/AvPx.exe, is missing or empty' 'and so is an empty one'

# OpenAL Soft's source goes with it
Make-GoodPackage
Write-Licences (Licence-LinesWith 'OpenAL32.dll' 'bin/OpenAL32.dll: OpenAL Soft (licences/OpenAL-Soft.txt), with no source named.')
Write-Sums
Expect-Refused 'check-release-package.ps1' (Package-Arguments) 'licences/README.txt names no source in licences/sources for bin/OpenAL32.dll' 'OpenAL Soft with no source named is refused'

Make-GoodPackage
Write-Licences (Licence-LinesWith 'OpenAL32.dll' 'bin/OpenAL32.dll: OpenAL Soft (licences/OpenAL-Soft.txt). Its source: licences/sources/openal-soft/gone.tar.gz, here.')
Write-Sums
Expect-Refused 'check-release-package.ps1' (Package-Arguments) 'licences/sources/openal-soft/gone.tar.gz, the source licences/README.txt names for bin/OpenAL32.dll, is missing or empty' 'and so is one whose source is not there'

# With its source there, as the good package has it, it passes
Make-GoodPackage
$result = Run-Script 'check-release-package.ps1' (Package-Arguments)
Check ($result.Code -eq 0) "and with its source there, it passes. It said: $($result.Text)"

# --- The programs in bin are exactly those tools/package-programs.txt names (AvP issue #343): every "always" one, and none it doesn't name. Added
# 2026-12-01 by Melanikus (Dietrich) for the AvP port. Its own list is read here, so these rows hold the real one
$programListText = Get-Content -Raw (Join-Path $repository 'tools/package-programs.txt')
$listedAlways = @([regex]::Matches($programListText, '(?m)^always ([A-Za-z0-9_]+\.(exe|dll))\r?$') | ForEach-Object { $_.Groups[1].Value })
Check ($listedAlways.Count -eq 11 -and (Compare-Object $listedAlways $packagePrograms).Count -eq 0) "tools/package-programs.txt says every package carries the game and the same 10 libraries as this test's good package ($($listedAlways -join ', '))"
Check ($programListText -notmatch '(?im)^(always|when-imported) libsmackerenc') 'and not libsmackerenc.dll, which nothing loads, on any line, the first too'

foreach ($name in @($packagePrograms | Where-Object { $_ -cnotin 'AvPx.exe', 'D3DCompiler_43.dll', 'd3dx9_43.dll' }))
{
    Make-GoodPackage
    Remove-Item -LiteralPath (Join-Path $package "bin/$name")
    Write-Sums
    Expect-Refused 'check-release-package.ps1' (Package-Arguments) "bin/$name is not in the package, and tools/package-programs.txt says every package carries it" "a package without bin/$name is refused"
}

foreach ($extra in 'libsmackerenc.dll', 'extra.dll', 'vorbisenc.dll', 'Tool.exe')
{
    Make-GoodPackage
    Write-File (Join-Path $package "bin/$extra") 'a library or program no one meant to ship'
    Write-Licences ($goodLicenceLines + "bin/$($extra): something (licences/Library.txt).")
    Write-Sums
    Expect-Refused 'check-release-package.ps1' (Package-Arguments) "bin/$extra is in the package, and tools/package-programs.txt doesn't name it" "a package with bin/$extra, its licence named and its hash listed, is refused"
}

# A hidden file is a file (Drake's review of #343, 2026-12-01): Get-ChildItem passes over one unless it is given -Force, so the listings that
# say what may be in the package ask for them, and a hidden file or folder anywhere in the package is refused. Each is hidden before
# Write-Sums, which lists without -Force, so none is on the list of hashes: a check that can't see it would take the package. A check
# that lists hidden files names one first when it breaks its own rule.
foreach ($case in @(
    @('bin/extra.dll', "bin/extra.dll is in the package, and tools/package-programs.txt doesn't name it"),
    @('evil.dll', 'evil.dll is something Windows runs, and only the game and its own libraries'),
    @('bin/msvcp140_1.dll', 'bin/msvcp140_1.dll is hidden, and nothing in a package may be'),
    @('notes.txt', 'notes.txt is hidden, and nothing in a package may be')))
{
    Make-GoodPackage
    Write-File (Join-Path $package $case[0]) 'something no one meant to ship'
    [System.IO.File]::SetAttributes((Join-Path $package $case[0]), [System.IO.FileAttributes]::Hidden)
    Write-Sums
    Expect-Refused 'check-release-package.ps1' (Package-Arguments) $case[1] "a package with a hidden $($case[0]) is refused"
}

# A hidden folder too, with an ordinary file in it, which a listing without -Force never goes into
Make-GoodPackage
Write-File (Join-Path $package 'more/inside.txt') 'in a hidden folder'
[System.IO.File]::SetAttributes((Join-Path $package 'more'), [System.IO.FileAttributes]::Directory -bor [System.IO.FileAttributes]::Hidden)
Write-Sums
Expect-Refused 'check-release-package.ps1' (Package-Arguments) 'more is hidden, and nothing in a package may be' 'a package with a hidden folder is refused'

# A part of Microsoft's runtime that a program imports may be there too, and a name in other capitals is the same name, as Windows has it
Make-GoodPackage
Write-File (Join-Path $package 'bin/msvcp140_1.dll') 'part of the runtime'
Write-Licences ($goodLicenceLines + "bin/msvcp140_1.dll: part of Microsoft's runtime (licences/Library.txt).")
Write-Sums
$result = Run-Script 'check-release-package.ps1' (Package-Arguments)
Check ($result.Code -eq 0) "a package with msvcp140_1.dll, which only an import brings, passes. It said: $($result.Text)"

Make-GoodPackage
Remove-Item -LiteralPath (Join-Path $package 'bin/OpenAL32.dll')
Write-File (Join-Path $package 'bin/OPENAL32.DLL') 'bin/OpenAL32.dll'
Write-Licences (Licence-LinesWith 'OpenAL32.dll' 'bin/OPENAL32.DLL: OpenAL Soft (licences/OpenAL-Soft.txt). Its source: licences/sources/openal-soft/openal.tar.gz, and licences/sources/openal-soft/port, here.')
Write-Sums
$result = Run-Script 'check-release-package.ps1' (Package-Arguments)
Check ($result.Code -eq 0) "and bin/OPENAL32.DLL is OpenAL32.dll. It said: $($result.Text)"

# The list is read as text before it is used: a line that is neither always nor when-imported and a program's name is refused, and a list with
# no "always" line, which would let a package hold anything
$buildScriptText = Get-Content -Raw (Join-Path $repository 'tools/build-and-package.ps1')
$packageCheckText = Get-Content -Raw (Join-Path $repository 'tools/check-release-package.ps1')
Check ($packageCheckText.Contains("Join-Path `$PSScriptRoot 'package-programs.txt'") -and $buildScriptText.Contains("Join-Path `$PSScriptRoot 'package-programs.txt'")) 'both the package check and the build read the same list, beside them'
Check ($packageCheckText.Contains("'^(always|when-imported) ([A-Za-z0-9_]+\.(exe|dll))\z'") -and $buildScriptText.Contains("'^(always|when-imported) ([A-Za-z0-9_]+\.(exe|dll))\z'")) 'and read its lines by the same rule, letter for letter'
# Our game files, the echo sense's click (package-files/sound/echo_click.wav) and the planets' pictures (graphics/AvPx/planets/<name>.dds)
# among them: the build, which copies them in, and the package check take them by the same rule, letter for letter, so neither can let in
# a file the other refuses. Added 2026-12-03 for the AvP port; the pictures' part 2026-12-15, when the zip took them.
$gameFileRule = '("$name" -notmatch ''(?i)^(avp_huds|graphics|MelPyth)/.+\.(rif|rim|ffl)$'' -and "$name" -cne ''sound/echo_click.wav'' -and "$name" -cnotmatch ''^graphics/AvPx/planets/[a-z0-9-]{1,31}\.dds$'')'
Check ($packageCheckText.Contains($gameFileRule) -and $buildScriptText.Contains($gameFileRule)) 'the build and the package check take our game files, the click and the planets'' pictures among them, by the same rule, letter for letter'
Check ($buildScriptText.Contains('$builtNames = @(Get-ChildItem -LiteralPath $programFolder -File -Force |')) 'and the build lists what it built with hidden files too, so a hidden library stops it as well'
Check (-not $buildScriptText.ToLowerInvariant().Contains('licences/libsmackerenc') -and -not $buildScriptText.Contains("sources\libsmackerenc") -and -not $buildScriptText.Contains("'libsmackerenc.dll'")) 'the build packs no libsmackerenc: its DLL, licence and source left the package (#343)'
Check (-not (Get-Content -Raw (Join-Path $repository 'projects/windows/AvP.sln')).Contains('smackerenc_dynamic')) 'and AvP.sln builds no libsmackerenc.dll'

foreach ($name in 'bin/AvPx.exe', 'bin/D3DCompiler_43.dll', 'bin/d3dx9_43.dll', 'License.txt', 'PLAYTEST.md', 'BUILD.txt')
{
    Make-GoodPackage
    Remove-Item -LiteralPath (Join-Path $package $name)
    Write-Sums
    Expect-Refused 'check-release-package.ps1' (Package-Arguments) "$name is not in the package" "a package without $name is refused"
}

# This release plays no online games (the owner's ruling R-GOAL-9, 2026-11-11): a servers.cfg anywhere in the package is refused, whatever its
# capitals (added 2026-11-11 by Melanikus for the AvP port)
Make-GoodPackage
Write-File (Join-Path $package 'servers.cfg') '203.0.113.7  0123  New York'
Write-Sums
Expect-Refused 'check-release-package.ps1' (Package-Arguments) 'servers.cfg is in the package, and this release plays no online games, so it ships no servers.cfg' 'a package with a servers.cfg beside bin is refused'

Make-GoodPackage
Write-File (Join-Path $package 'bin/Servers.CFG') '203.0.113.7  0123  New York'
Write-Sums
Expect-Refused 'check-release-package.ps1' (Package-Arguments) 'bin/Servers.CFG is in the package, and this release plays no online games, so it ships no servers.cfg' 'and so is one in a folder, in other capitals'

Make-GoodPackage
Remove-Item -LiteralPath (Join-Path $package 'SHA256SUMS.txt')
Expect-Refused 'check-release-package.ps1' (Package-Arguments) 'SHA256SUMS.txt is not in the package' 'a package with no list of hashes is refused'

Make-GoodPackage
Remove-Item -LiteralPath (Join-Path $package 'shaders/reliefMain.psh')
Write-Sums
Expect-Refused 'check-release-package.ps1' (Package-Arguments) 'the shader reliefMain.psh is not in the package' 'a missing shader is refused'

Make-GoodPackage
Write-File (Join-Path $package 'shaders/reliefMain.psh') 'some other shader'
Write-Sums
Expect-Refused 'check-release-package.ps1' (Package-Arguments) "the shader reliefMain.psh in the package isn't the one in this commit" 'a different shader is refused'

Make-GoodPackage
Remove-Item -Recurse -LiteralPath (Join-Path $packageRepository 'avpx/shaders/hlsl')
Expect-Refused 'check-release-package.ps1' (Package-Arguments) 'this commit has no shaders' 'no shaders to compare with is refused'

Make-GoodPackage
Remove-Item -LiteralPath (Join-Path $package 'avp_huds/Ours.rif')
Write-Sums
Expect-Refused 'check-release-package.ps1' (Package-Arguments) 'the game file avp_huds/Ours.rif is not in the package' 'a missing game file is refused'

Make-GoodPackage
Write-File (Join-Path $package 'avp_huds/Ours.rif') 'some other model'
Write-Sums
Expect-Refused 'check-release-package.ps1' (Package-Arguments) "the game file avp_huds/Ours.rif in the package isn't the one this commit lists" 'a different game file is refused'

Make-GoodPackage
Remove-Item -LiteralPath (Join-Path $packageRepository 'package-files/SHA256SUMS.txt')
Expect-Refused 'check-release-package.ps1' (Package-Arguments) 'this commit lists none of our game files' 'a commit with no list of game files is refused'

Make-GoodPackage
Write-File (Join-Path $packageRepository 'package-files/avp_huds/Ours.rif') 'changed in the commit, not on the list'
Expect-Refused 'check-release-package.ps1' (Package-Arguments) "package-files/avp_huds/Ours.rif in this commit isn't the file its list names" 'a game file that has drifted from its list is refused'

Make-GoodPackage
Write-File (Join-Path $packageRepository 'package-files/avp_huds/Extra.rif') 'in the folder, not on the list'
Expect-Refused 'check-release-package.ps1' (Package-Arguments) "package-files/avp_huds/Extra.rif isn't on package-files/SHA256SUMS.txt" 'a game file left off the list is refused'

Make-GoodPackage
New-Item -ItemType SymbolicLink -Path (Join-Path $packageRepository 'package-files/avp_huds/Linked.rif') -Target (Join-Path $packageRepository 'package-files/avp_huds/Ours.rif') | Out-Null
Expect-Refused 'check-release-package.ps1' (Package-Arguments) 'package-files/avp_huds/Linked.rif is a link' 'a link among the game files is refused'

# The echo sense's click, package-files/sound/echo_click.wav (made by tools/echo_click.js): that one sound, by its exact name, is one of our
# game files too. Any other sound file, or the same name anywhere else or in other capitals, is still refused (the list lines below). Added
# 2026-12-03 for the AvP port.
Make-GoodPackage
Write-File (Join-Path $package 'sound/echo_click.wav') 'a click'
$clickHash = (Get-FileHash -Algorithm SHA256 -LiteralPath (Join-Path $package 'sound/echo_click.wav')).Hash.ToLower()
$listWas = [System.IO.File]::ReadAllText((Join-Path $packageRepository 'package-files/SHA256SUMS.txt'))
Write-File (Join-Path $packageRepository 'package-files/SHA256SUMS.txt') "$listWas`n$clickHash  sound/echo_click.wav"
Write-File (Join-Path $packageRepository 'package-files/sound/echo_click.wav') 'a click'
Write-Sums
$result = Run-Script 'check-release-package.ps1' (Package-Arguments)
Check ($result.Code -eq 0) "the echo sense's click, sound/echo_click.wav, on the list and in the package, passes. It said: $($result.Text)"

# The planets' and moons' pictures, package-files/graphics/AvPx/planets/<name>.dds. A name the game allows (1 to 31 of a-z, 0-9 and -,
# star_system.h's PictureNameIsGood), on the list and in the package, passes: an everyday name and the longest. Any other .dds name is
# refused by the list's own rule, with its line in the words: capitals, a name of 32, a .dds with more after it, and a .dds outside
# planets/. Each bad name is listed with its real hash and is in the commit's folder, but isn't in the package, so the check would refuse
# it next for that; the expected words, its line among them, are what tie each case to the rule. Added 2026-12-15 for the AvP port.
foreach ($goodPicture in 'graphics/AvPx/planets/ice-moon-2.dds', ('graphics/AvPx/planets/' + ('a' * 31) + '.dds'))
{
    Make-GoodPackage
    Write-File (Join-Path $package $goodPicture) 'a picture'
    $pictureHash = (Get-FileHash -Algorithm SHA256 -LiteralPath (Join-Path $package $goodPicture)).Hash.ToLower()
    $listWas = [System.IO.File]::ReadAllText((Join-Path $packageRepository 'package-files/SHA256SUMS.txt'))
    Write-File (Join-Path $packageRepository 'package-files/SHA256SUMS.txt') "$listWas`n$pictureHash  $goodPicture"
    Write-File (Join-Path $packageRepository "package-files/$goodPicture") 'a picture'
    Write-Sums
    $result = Run-Script 'check-release-package.ps1' (Package-Arguments)
    Check ($result.Code -eq 0) "a planet's picture with a name the game allows, $goodPicture, on the list and in the package, passes. It said: $($result.Text)"
}

foreach ($badPicture in 'graphics/AvPx/planets/Moon.dds', ('graphics/AvPx/planets/' + ('a' * 32) + '.dds'), 'graphics/AvPx/planets/a.dds.exe', 'graphics/AvPx/a.dds')
{
    Make-GoodPackage
    Write-File (Join-Path $packageRepository "package-files/$badPicture") 'a picture'
    $pictureHash = (Get-FileHash -Algorithm SHA256 -LiteralPath (Join-Path $packageRepository "package-files/$badPicture")).Hash.ToLower()
    $listWas = [System.IO.File]::ReadAllText((Join-Path $packageRepository 'package-files/SHA256SUMS.txt'))
    Write-File (Join-Path $packageRepository 'package-files/SHA256SUMS.txt') "$listWas`n$pictureHash  $badPicture"
    Expect-Refused 'check-release-package.ps1' (Package-Arguments) "package-files/SHA256SUMS.txt has a line that isn't a hash and a file in the game folder: $pictureHash  $badPicture" "a picture's name the game doesn't allow is refused by the list's rule: $badPicture"
}

foreach ($badLine in @(('0' * 64) + '  ../outside.rif', ('0' * 64) + '  C:/elsewhere.rif', 'not-a-hash  avp_huds/Ours.rif', ('0' * 64) + '  avp_huds/a[1].rif', ('0' * 64) + '  /root.rif', ('0' * 64) + '  PLAYTEST.md', ('0' * 64) + '  shaders/reliefMain.psh', ('0' * 64) + '  avp_huds/run.bat', ('0' * 64) + '  bin/AvPx.exe', ('0' * 64) + '  sound/other.wav', ('0' * 64) + '  sound/Echo_Click.wav', ('0' * 64) + '  graphics/echo_click.wav'))
{
    Make-GoodPackage
    Write-File (Join-Path $packageRepository 'package-files/SHA256SUMS.txt') $badLine
    Expect-Refused 'check-release-package.ps1' (Package-Arguments) "package-files/SHA256SUMS.txt has a line that isn't a hash and a file in the game folder" "a list line naming somewhere else is refused: $badLine"
}

Make-GoodPackage
Write-File (Join-Path $package 'BUILD.txt') 'avpx_main 1111111111111111111111111111111111111111'
Write-Sums
Expect-Refused 'check-release-package.ps1' (Package-Arguments) "BUILD.txt doesn't say this package came from" 'a package from another commit is refused'

Make-GoodPackage
Write-File (Join-Path $package 'other.exe') 'a program'
Write-Sums
Expect-Refused 'check-release-package.ps1' (Package-Arguments) 'other.exe is in the package' 'a second program is refused'

foreach ($stray in 'evil.dll', 'bin/run.bat', 'bin/more/extra.dll', 'shaders/start.cmd')
{
    Make-GoodPackage
    Write-File (Join-Path $package $stray) 'something Windows runs'
    Write-Sums
    Expect-Refused 'check-release-package.ps1' (Package-Arguments) "$stray is something Windows runs, and only the game and its own libraries, in bin, may be in the package" "something Windows runs is refused outside bin: $stray"
}

Make-GoodPackage
Write-File (Join-Path $package 'AvPx.exe') 'the game, but not in bin'
Write-Sums
Expect-Refused 'check-release-package.ps1' (Package-Arguments) 'AvPx.exe is in the package, and the only program in it should be the game, bin/AvPx.exe' 'the game anywhere but bin is refused'

foreach ($name in 'AvPx.pdb', 'AvPx.map')
{
    Make-GoodPackage
    Write-File (Join-Path $package $name) 'the build''s symbols'
    Write-Sums
    Expect-Refused 'check-release-package.ps1' (Package-Arguments) "$name is in the package, and a build's symbols stay with the build" "a package with $name is refused"
}

Make-GoodPackage
Write-File (Join-Path $package 'extra.txt') 'not on the list'
Expect-Refused 'check-release-package.ps1' (Package-Arguments) 'extra.txt is in the package, but not on its list of hashes' 'a file not on the list is refused'

Make-GoodPackage
Write-File (Join-Path $package 'License.txt') 'changed after the list was made'
Expect-Refused 'check-release-package.ps1' (Package-Arguments) "License.txt doesn't match its hash" 'a file that does not match the list is refused'

Make-GoodPackage
Add-Content -LiteralPath (Join-Path $package 'SHA256SUMS.txt') -Value ('0' * 64 + '  gone.txt')
Expect-Refused 'check-release-package.ps1' (Package-Arguments) "names a file that isn't in the package: gone.txt" 'a line for a file that is not there is refused'

# --- Not told where the repository is, as release.yml doesn't tell them. Everything above says where, so this is the only thing that tries it. What it answers
# depends on what RELEASE-BLOCKERS.md says today, but it has to be one of the script's own answers, and not a failure to start.
$result = Run-Script 'check-release.ps1' @('-Version', $good, '-WithoutGitHub')
Check ($result.Text.Contains('RELEASE-BLOCKERS.md still lists') -or $result.Text.Contains('Everything that can be checked')) "check-release.ps1 finds the repository by itself. It said: $($result.Text)"

# What it answers depends on what's been built beside the code, but it has to be one of the script's own answers.
$result = Run-Script 'check-hudson-asleep.ps1' @()
Check ($result.Text.Contains("A player's game can't run Hudson") -or $result.Text.Contains('None of Hudson is in this commit') -or $result.Text.Contains('REFUSED: ')) "check-hudson-asleep.ps1 finds the repository by itself. It said: $($result.Text)"
$result = Run-Script 'check-online-play.ps1' @()
Check ($result.Text.Contains('Online play is only the safe way') -or $result.Text.Contains("None of the game's network code") -or $result.Text.Contains('REFUSED: ')) "check-online-play.ps1 finds the repository by itself. It said: $($result.Text)"

Make-GoodPackage
Remove-Item -LiteralPath (Join-Path $package 'License.txt')
$result = Run-Script 'check-release-package.ps1' @('-Package', $package, '-Commit', $commit)
Check ($result.Text.Contains('REFUSED: License.txt is not in the package')) "check-release-package.ps1 starts without being told either. It said: $($result.Text)"
Make-GoodRepository
Check ((Run-AsAStep 'check-release.ps1' @('-Version', $good, '-Repository', $work, '-WithoutGitHub')) -eq 0) 'as a step, check-release.ps1 passes when it should'
Write-Blockers "## What's in the way`n`n- Something.`n"
Check ((Run-AsAStep 'check-release.ps1' @('-Version', $good, '-Repository', $work, '-WithoutGitHub')) -eq 1) 'and it fails when it should'

Make-GoodPackage
Check ((Run-AsAStep 'check-release-package.ps1' @('-Package', $package, '-Commit', $commit, '-Repository', $packageRepository)) -eq 0) 'as a step, check-release-package.ps1 passes when it should'
Remove-Item -LiteralPath (Join-Path $package 'bin/D3DCompiler_43.dll')
Write-Sums
Check ((Run-AsAStep 'check-release-package.ps1' @('-Package', $package, '-Commit', $commit, '-Repository', $packageRepository)) -eq 1) 'and it fails when it should'

Clear-Work
Write-File (Join-Path $work '3dc/game.cpp') "int main()`n{`n`treturn 0;`n}`n"
Write-GameFoldersFile
Check ((Run-AsAStep 'check-hudson-asleep.ps1' @('-Repository', $work)) -eq 0) 'as a step, check-hudson-asleep.ps1 passes when it should'
Write-File (Join-Path $work 'avpx/testing/hudson/hudson.cpp') 'bool HudsonRunIsOn = true;'
Write-GameFoldersFile   # the list names the folders the files are in, now that there is a file in avpx
Check ((Run-AsAStep 'check-hudson-asleep.ps1' @('-Repository', $work)) -eq 1) 'and it fails when it should'

Clear-Work
Write-File (Join-Path $work '3dc/game.cpp') "int main()`n{`n`treturn 0;`n}`n"
Write-GameFoldersFile
Check ((Run-AsAStep 'check-online-play.ps1' @('-Repository', $work)) -eq 0) 'as a step, check-online-play.ps1 passes when it should'
Write-File (Join-Path $work 'avpx/renderer/shared/net.cpp') 'void Look() { getaddrinfo(n, 0, 0, 0); }'
Write-GameFoldersFile   # the list names the folders the files are in, now that there is a file in avpx
Check ((Run-AsAStep 'check-online-play.ps1' @('-Repository', $work)) -eq 1) 'and it fails when it should'

Remove-Item -Force -LiteralPath $stepFile

# --- VirusTotal's answers, made up. tools/check-virustotal.ps1 never goes on the network, so each answer it can get is tried here as a file.
# Each refusal has to give its own reason; a good answer has to give back exactly the ANSWER: line the scan job reads.
Clear-Work
$sha = 'ab' * 32
$answerFile = Join-Path $work 'answer.json'
$goodCounts = '"malicious": 0, "suspicious": 0, "undetected": 58, "harmless": 0, "timeout": 1, "confirmed-timeout": 0, "failure": 0, "type-unsupported": 12'
$analysisId = 'OTFiMDcwMjVmYTM1MmQ2ZjA5YTM4NmU5ZTNlNjk4YmE6MTc2MjYwMDAwMA=='
# What that number decodes to: "91b07025fa352d6f09a386e9e3e698ba:1762600000", an MD5 and a time. The scan job gives the checker both: the file's MD5,
# and its step's start (here a minute before the made-up analysis's date)
$analysisMd5 = '91b07025fa352d6f09a386e9e3e698ba'
$analysisStart = '1762599940'

# Answers as VirusTotal writes them, with HASH, ID, COUNTS and STATUS put in by each test
$lookupTemplate = '{ "data": { "type": "file", "id": "ID", "attributes": { "sha256": "HASH", "last_analysis_date": 1762600000, "last_analysis_stats": { COUNTS }, "names": ["AvP.zip"] } } }'
$uploadTemplate = '{ "data": { "type": "analysis", "id": "ID", "links": { "self": "https://www.virustotal.com/api/v3/analyses/ID" } } }'
$analysisTemplate = '{ "data": { "type": "analysis", "id": "ID", "attributes": { "status": "STATUS", "stats": { COUNTS }, "date": 1762600000 } }, "meta": { "file_info": { "sha256": "HASH", "size": 1234 } } }'

function Lookup-Text([string]$counts = $goodCounts, [string]$id = $sha, [string]$hash = $sha) { return $lookupTemplate.Replace('COUNTS', $counts).Replace('ID', $id).Replace('HASH', $hash) }
function Upload-Text([string]$id = $analysisId) { return $uploadTemplate.Replace('ID', $id) }
function Analysis-Text([string]$status = 'completed', [string]$counts = $goodCounts, [string]$id = $analysisId, [string]$hash = $sha) { return $analysisTemplate.Replace('COUNTS', $counts).Replace('STATUS', $status).Replace('ID', $id).Replace('HASH', $hash) }

function Virustotal-Arguments([string]$kind) { return @('-Answer', $answerFile, '-Kind', $kind, '-Sha256', $sha) + $(if ($kind -ceq 'analysis') { @('-AnalysisId', $analysisId, '-Md5', $analysisMd5, '-NotBefore', $analysisStart) } else { @() }) }

function Expect-Answer([string]$kind, [string]$text, [string]$answer, [string]$what)
{
    Write-File $answerFile $text
    $result = Run-Script 'check-virustotal.ps1' (Virustotal-Arguments $kind)
    $said = @($result.Text -split "`n" | Where-Object { $_.StartsWith('ANSWER: ') })
    Check ($result.Code -eq 0 -and $said.Count -eq 1 -and $said[0] -ceq "ANSWER: $answer") "$what. It said: $($result.Text)"
    return $result
}

function Expect-AnswerRefused([string]$kind, [string]$text, [string]$reason, [string]$what)
{
    Write-File $answerFile $text
    Expect-Refused 'check-virustotal.ps1' (Virustotal-Arguments $kind) $reason $what
}

# What VirusTotal already knows about the file
$result = Expect-Answer 'lookup' (Lookup-Text) 'counted 0 0 58' 'a finished analysis of a file VirusTotal knows is counted'
Check ($result.Text.Contains("0 of 58 scanners flagged it") -and $result.Text.Contains("https://www.virustotal.com/gui/file/$sha")) "and the log says what it found, with the report's link. It said: $($result.Text)"
$result = Expect-Answer 'lookup' (Lookup-Text '"malicious": 2, "suspicious": 1, "undetected": 55, "harmless": 0') 'counted 2 1 58' 'a flagged file is counted, not refused, so the draft can say so'
Check ($result.Text.Contains('3 of 58 scanners flagged it (2 malicious, 1 suspicious')) "and the log says how many flagged it, and how. It said: $($result.Text)"
Expect-Answer 'lookup' (Lookup-Text).Replace('"last_analysis_date": 1762600000, ', '') 'not-analysed' 'a file with no finished analysis is sent again' | Out-Null
Expect-Answer 'lookup' (Lookup-Text '"malicious": 0, "suspicious": 0, "undetected": 10, "harmless": 9') 'not-analysed' 'and so is one only 19 scanners answered about' | Out-Null
Expect-AnswerRefused 'lookup' (Lookup-Text -id ('cd' * 32)) 'about a different file' 'an answer about another file is refused'
Expect-AnswerRefused 'lookup' (Lookup-Text -hash ('cd' * 32)) 'about a different file' 'and so is one whose own hash is another file''s'
Expect-AnswerRefused 'lookup' (Lookup-Text).Replace('"type": "file"', '"type": "url"') "something that isn't a file" 'and one about something that is not a file'
Expect-AnswerRefused 'lookup' (Lookup-Text).Replace('1762600000', '"yesterday"') "last_analysis_date isn't a time" 'a time that is not a number is refused'
Expect-AnswerRefused 'lookup' (Lookup-Text).Replace('1762600000', '99999999999999') "last_analysis_date isn't a time" 'and so is one past the year 9999'

# Answers that aren't JSON, or not the shape VirusTotal's are
Expect-AnswerRefused 'lookup' 'not an answer at all' "isn't JSON" 'text that is not JSON is refused'
Expect-AnswerRefused 'lookup' ((Lookup-Text).TrimEnd('}') + '}, }') "isn't JSON" 'and so is JSON with a comma left at the end'
Expect-AnswerRefused 'lookup' ("// a note`n" + (Lookup-Text)) "isn't JSON" 'and JSON with a comment in it'
Expect-AnswerRefused 'lookup' ((Lookup-Text) + ' {}') "isn't JSON" 'and JSON with more after its end'
Expect-AnswerRefused 'lookup' '[1, 2]' "the whole answer isn't an object" 'a list where an object should be is refused'
Expect-AnswerRefused 'lookup' '{}' 'has no data' 'an answer with no data is refused'
Expect-AnswerRefused 'lookup' '{ "data": "file" }' "data isn't an object" 'and so is one whose data is not an object'
Expect-AnswerRefused 'lookup' ('{ "data": {}, ' + (Lookup-Text).Substring(1)) 'has data more than once' 'a part that is there twice is refused, because the two could say different things'
Expect-AnswerRefused 'lookup' '' "VirusTotal's answer is empty" 'an empty answer is refused'
Expect-AnswerRefused 'lookup' (' ' * 5000001) 'far more than an answer about one file' 'and one too big to be an answer is not even read'

foreach ($badCount in '"3"', '1.5', '-1', '1001', '1e2', 'true', 'null', '[0]')
{
    Expect-AnswerRefused 'lookup' (Lookup-Text $goodCounts.Replace('"malicious": 0', "`"malicious`": $badCount")) "count of malicious in data.attributes.last_analysis_stats isn't a whole number from 0 to 1000" "a count of $badCount is refused"
}

Expect-AnswerRefused 'lookup' (Lookup-Text ($goodCounts + ', "sneaky": 0')) "a kind this doesn't know" 'a kind of count this does not know is refused, as it could be a verdict missed'
Expect-AnswerRefused 'lookup' (Lookup-Text ($goodCounts + ', "Malicious": 0')) "a kind this doesn't know" 'and a known kind written with a capital is one it does not know'
Expect-AnswerRefused 'lookup' (Lookup-Text $goodCounts.Replace('"malicious": 0, ', '')) 'no count of malicious' 'a missing count of malicious is refused'
Expect-AnswerRefused 'lookup' (Lookup-Text ('"malicious": 3, ' + $goodCounts)) 'have malicious more than once' 'a count that is there twice is refused, so a 0 after it cannot hide it'

# The upload, and the analysis it starts
Expect-Answer 'upload' (Upload-Text) "analysis $analysisId" 'the upload gives the number of its analysis' | Out-Null
Expect-AnswerRefused 'upload' (Upload-Text '../files/x') "the analysis number in VirusTotal's answer isn't one" 'a number with anything else in it is refused, as it goes into an address'
Expect-AnswerRefused 'upload' (Upload-Text).Replace('"type": "analysis"', '"type": "file"') "isn't an analysis" 'and an answer to the upload that is not an analysis'

Expect-Answer 'analysis' (Analysis-Text 'queued') 'waiting' 'an analysis that is waiting to start is waited for' | Out-Null
Expect-Answer 'analysis' (Analysis-Text 'in-progress') 'waiting' 'and so is one that is going' | Out-Null
Expect-Answer 'analysis' (Analysis-Text) 'counted 0 0 58' 'a finished analysis is counted' | Out-Null
Expect-Answer 'analysis' (Analysis-Text -counts '"malicious": 1, "suspicious": 0, "undetected": 57, "harmless": 0') 'counted 1 0 58' 'and so is a flagged one' | Out-Null
Expect-AnswerRefused 'analysis' (Analysis-Text -hash ('cd' * 32)) 'of a different file' 'an analysis of another file is refused'
Expect-AnswerRefused 'analysis' (Analysis-Text -id 'QW5vdGhlcg==') 'a different analysis' 'and so is an answer about another analysis'
Expect-AnswerRefused 'analysis' (Analysis-Text -counts '"malicious": 0, "suspicious": 0, "undetected": 19, "harmless": 0') 'only 19 scanners gave an answer about the zip, fewer than the 20' 'a finished analysis with too few scanners is refused'
Expect-AnswerRefused 'analysis' (Analysis-Text 'done') "in a state this doesn't know" 'an analysis in a state this does not know is refused'

# The same analysis in VirusTotal's other spelling (2026-11-22, the alpha.4 release scan, run 45007310716, refused at check-virustotal.ps1:345: asked about
# "ZTc2Njgw...", the base64 of "<the zip's MD5>:<time>", VirusTotal answered with data.id "f-<the zip's SHA-256>-<the same time>"; while an analysis is
# queued it answers with the number as asked). Today's real answer, its numbers as they came. The scan job gives -Md5, the file's own MD5, so the asked
# number is tied to the file, and -NotBefore, its step's start less a minute, so only an analysis this run started counts: that day VirusTotal never ran
# two of the re-analyses it was asked for, so the scan job sends the same bytes again, and an old analysis must never come back as today's. An analysis
# can't be checked without either, and a number that names another file is refused at once (Vasquez's review, 2026-11-22: no caller can forget them).
$realSha = '88ffc319e472d26f3743c175df78ad144fad036b64a0cbc148c92a43346ec449'
$realMd5 = 'e76680d9695a957d69188ac58c1ce78f'
$realAsked = 'ZTc2NjgwZDk2OTVhOTU3ZDY5MTg4YWM1OGMxY2U3OGY6MTc5NTM0MDk2NA=='
$realDate = '1795340964'
$realNewId = "f-$realSha-$realDate"
$realStart = '1795340904'
$realCounts = '"malicious": 0, "suspicious": 0, "undetected": 66, "harmless": 0, "timeout": 1, "confirmed-timeout": 0, "failure": 0, "type-unsupported": 7'
$otherNewId = "f-$('cd' * 32)-$realDate"

function Real-Analysis([string]$id = $realNewId, [string]$hash = $realSha, [string]$date = $realDate, [string]$status = 'completed') { return $analysisTemplate.Replace('COUNTS', $realCounts).Replace('STATUS', $status).Replace('ID', $id).Replace('HASH', $hash).Replace('"date": 1762600000', "`"date`": $date") }
function Real-Arguments([string]$asked = $realAsked, [string]$md5 = $realMd5, [string]$notBefore = $realStart, [string]$kind = 'analysis') { return @('-Answer', $answerFile, '-Kind', $kind, '-Sha256', $realSha) + $(if ($kind -ceq 'analysis') { @('-AnalysisId', $asked) } else { @() }) + $(if ($md5) { @('-Md5', $md5) } else { @() }) + $(if ($notBefore) { @('-NotBefore', $notBefore) } else { @() }) }

function Expect-Real([string]$text, [string[]]$arguments, [string]$answer, [string]$what)
{
    Write-File $answerFile $text
    $result = Run-Script 'check-virustotal.ps1' $arguments
    $said = @($result.Text -split "`n" | Where-Object { $_.StartsWith('ANSWER: ') })
    Check ($result.Code -eq 0 -and $said.Count -eq 1 -and $said[0] -ceq "ANSWER: $answer") "$what. It said: $($result.Text)"
}

function Expect-RealRefused([string]$text, [string[]]$arguments, [string]$reason, [string]$what)
{
    Write-File $answerFile $text
    Expect-Refused 'check-virustotal.ps1' $arguments $reason $what
}

Expect-Real (Real-Analysis -id $realAsked) (Real-Arguments) 'counted 0 0 66' 'the real answer, naming the analysis as it was asked about, is counted'
Expect-Real (Real-Analysis) (Real-Arguments) 'counted 0 0 66' 'and naming it the other way, f-<its SHA-256>-<the same time>, it is the same analysis, counted'
Expect-Real (Real-Analysis -id $realAsked -status 'queued') (Real-Arguments) 'waiting' 'while it is queued, named as asked, it is waited for'
Expect-RealRefused (Real-Analysis -id $otherNewId) (Real-Arguments) 'a different analysis' 'the other way with another file''s SHA-256 is refused'
Expect-RealRefused (Real-Analysis -id "f-$realSha-1795340965") (Real-Arguments) 'a different analysis' 'and with another time'
Expect-RealRefused (Real-Analysis) (Real-Arguments -md5 ('0' * 32)) "the analysis number asked about isn't this file's" 'an asked number of another MD5 than the file''s is refused at once, however the answer names it'
Expect-RealRefused (Real-Analysis -id $realAsked) (Real-Arguments -md5 ('0' * 32)) "the analysis number asked about isn't this file's" 'even when the answer names it as asked'
Expect-RealRefused (Real-Analysis -id 'bm90IGFuIG1kNTp0aW1l') (Real-Arguments -asked 'bm90IGFuIG1kNTp0aW1l') "the analysis number asked about isn't this file's" 'and so is an asked number that does not decode to an MD5 and a time'
Expect-RealRefused (Real-Analysis) (Real-Arguments -md5 $realMd5.ToUpperInvariant()) 'has to be 32 small letters and digits' 'an MD5 to check against that is not written as one is refused'
Expect-RealRefused (Real-Analysis) (Real-Arguments -md5 '') '(-Md5) is missing' 'an analysis is not checked without the file''s MD5'
Expect-RealRefused (Real-Analysis) (Real-Arguments -notBefore '') '(-NotBefore) is missing' 'nor without the start of the run'
Expect-Real (Real-Analysis) (Real-Arguments -asked $realNewId) 'counted 0 0 66' 'an analysis number the upload gave the other way is taken, and matched as it is'
Expect-RealRefused (Real-Analysis -id $otherNewId -status 'queued') (Real-Arguments -asked $otherNewId) "the analysis number asked about isn't this file's" 'but one the other way with another file''s SHA-256 is refused at once, before it finishes'

# The number an upload gives: the other way it has to carry this file's SHA-256, and as base64 it has to decode to the file's MD5 when one is given
Expect-Answer 'upload' (Upload-Text "f-$sha-$realDate") "analysis f-$sha-$realDate" 'an upload that gives its analysis''s number the other way is taken' | Out-Null
Expect-AnswerRefused 'upload' (Upload-Text $realNewId) "the analysis number in VirusTotal's answer isn't this file's" 'and refused at once when that names another file''s SHA-256'
Expect-AnswerRefused 'upload' (Upload-Text ('f-' + ('ab' * 31) + '-1')) "the analysis number in VirusTotal's answer isn't one" 'and so is one with a SHA-256 too short'
Expect-Real (Upload-Text $realAsked) (Real-Arguments -kind 'upload' -notBefore '') "analysis $realAsked" 'an upload''s base64 number of the file''s own MD5 is taken'
Expect-RealRefused (Upload-Text $realAsked) (Real-Arguments -kind 'upload' -notBefore '' -md5 ('0' * 32)) "the analysis number in VirusTotal's answer isn't this file's" 'and one of another MD5 is refused'

# Only an analysis started in this run counts, whatever its state. Today's real date for the zip's analysis.
Expect-Real (Real-Analysis) (Real-Arguments -notBefore $realDate) 'counted 0 0 66' 'an analysis started in the very second the run began is counted'
Expect-RealRefused (Real-Analysis) (Real-Arguments -notBefore '1795340965') 'started before this run' 'one started a second before is refused'
Expect-RealRefused (Real-Analysis -date '1762600000') (Real-Arguments) 'started before this run' 'and one from a year ago'
Expect-RealRefused (Real-Analysis -date '1762600000' -status 'queued') (Real-Arguments) 'started before this run' 'even while it is still queued, so an old analysis is never waited for'
Expect-Real (Real-Analysis -status 'queued') (Real-Arguments) 'waiting' 'a queued analysis started in this run is waited for'
Expect-RealRefused ((Real-Analysis).Replace(", `"date`": $realDate", '')) (Real-Arguments) 'has no data.attributes.date' 'an analysis with no date is refused'
Expect-RealRefused (Real-Analysis -date '"today"') (Real-Arguments) "data.attributes.date isn't a time" 'and one whose date is not a number'
Expect-RealRefused (Real-Analysis -date '1795340964.5') (Real-Arguments) "data.attributes.date isn't a time" 'or not a whole one'
Expect-RealRefused (Real-Analysis) (Real-Arguments -notBefore 'soon') 'has to be a whole number of seconds' 'a start of the run that is not a number is refused'
Expect-RealRefused (Real-Analysis) (Real-Arguments -notBefore '0') 'has to be a whole number of seconds' 'and one at the very start of 1970'

# Nothing VirusTotal wrote is printed: GitHub takes a line starting :: as an order
Write-File $answerFile (Analysis-Text '::warning::taken over')
$result = Run-Script 'check-virustotal.ps1' (Virustotal-Arguments 'analysis')
Check ($result.Code -ne 0 -and -not $result.Text.Contains('::')) "a state written as an order to GitHub is refused, and not printed. It said: $($result.Text)"
Write-File $answerFile (Lookup-Text ($goodCounts + ', "::error::x": 0'))
$result = Run-Script 'check-virustotal.ps1' (Virustotal-Arguments 'lookup')
Check ($result.Code -ne 0 -and -not $result.Text.Contains('::')) "and so is a kind of count written as one. It said: $($result.Text)"

# What it's told by the scan job
Expect-Refused 'check-virustotal.ps1' @('-Answer', $answerFile, '-Kind', 'lookup', '-Sha256', $sha.ToUpperInvariant()) 'has to be a SHA-256, 64 small letters and digits' 'a hash to check against that is not written as one is refused'
Expect-Refused 'check-virustotal.ps1' @('-Answer', $answerFile, '-Kind', 'other', '-Sha256', $sha) '-Kind has to be lookup, upload or analysis' 'and so is a kind of answer it does not know'
Expect-Refused 'check-virustotal.ps1' @('-Answer', $answerFile, '-Kind', 'analysis', '-Sha256', $sha) "the number the upload gave, and that's missing" 'an analysis is not checked without the number the upload gave'
Expect-Refused 'check-virustotal.ps1' @('-Answer', (Join-Path $work 'gone.json'), '-Kind', 'lookup', '-Sha256', $sha) 'there is no saved answer to read' 'and nor is an answer that is not there'

# The zip, before it's sent
$zip = Join-Path $work 'AvP-1.0.0-beta.0-windows-x86.zip'
Write-File $zip 'a zip'
$zipHash = (Get-FileHash -Algorithm SHA256 -LiteralPath $zip).Hash.ToLowerInvariant()
$result = Run-Script 'check-virustotal.ps1' @('-Package', $zip, '-Sha256', $zipHash)
Check ($result.Code -eq 0 -and $result.Text.Contains('ANSWER: ready')) "the zip the build made may be sent. It said: $($result.Text)"
Expect-Refused 'check-virustotal.ps1' @('-Package', $zip, '-Sha256', $sha) 'the zip is not the one the build made' 'a zip that is not the one the build made is refused'
Expect-Refused 'check-virustotal.ps1' @('-Package', (Join-Path $work 'gone.zip'), '-Sha256', $zipHash) 'the zip to send is not there' 'and so is one that is not there'
$big = [System.IO.File]::Create((Join-Path $work 'big.zip'))
$big.SetLength(32000001)
$big.Dispose()
Expect-Refused 'check-virustotal.ps1' @('-Package', (Join-Path $work 'big.zip'), '-Sha256', $zipHash) 'VirusTotal takes at most 32000000 in one upload' 'a zip too big for one upload is refused'

foreach ($name in 'tools/check-release.ps1', 'tools/check-hudson-asleep.ps1', 'tools/check-online-play.ps1', 'tools/check-release-package.ps1', 'tools/check-new-functions.ps1', 'tools/check-virustotal.ps1', 'tests/release-test.ps1')
{
    $lastWords = @(Get-Content (Join-Path $repository $name) | Where-Object { $_.Trim() -ne '' }) | Select-Object -Last 1
    Check ($lastWords -ceq 'exit 0') "$name ends by saying exit 0, so that nothing it ran earlier can decide"
}

# --- The workflow, read as text
$workflow = (Get-Content -Raw (Join-Path $repository '.github/workflows/release.yml')) -replace "`r", ''

function Check-Order([string]$text, [string]$first, [string]$second, [string]$what)
{
    $a = $text.IndexOf($first, [System.StringComparison]::Ordinal)
    $b = $text.IndexOf($second, [System.StringComparison]::Ordinal)
    Check ($a -ge 0 -and $b -ge 0 -and $a -lt $b) $what
}

$withoutComments = (($workflow -split "`n") | Where-Object { $_ -notmatch '^\s*#' }) -join "`n"
$jobs = [regex]::Split($withoutComments, '(?m)^  (?=(?:check|build|build-linux|scan|publish):\n)')

# Changed 2026-12-21 for the AvP port (issue #470, three packages): the workflow has FIVE jobs. The Linux package needs two things the Windows d3d9 leg of the build has just made, and a leg of a matrix cannot wait for another, so it is a job of its own
Check ($jobs.Count -eq 6) 'the workflow has the five jobs, and no others'
$top = $jobs[0]; $checkJob = $jobs[1]; $buildJob = $jobs[2]; $buildLinuxJob = $jobs[3]; $scanJob = $jobs[4]; $publishJob = $jobs[5]

Check ($top -match '(?m)^on:\n  workflow_dispatch:\n') 'it starts by hand'
Check ($top -notmatch '(?m)^\s+(push|pull_request|pull_request_target|schedule|release|workflow_run|repository_dispatch):') 'and in no other way, because a tag could point at a commit with the checks taken out'
Check ($top -match '(?m)^permissions: \{\}$') 'by default no job can do anything'

Check ($checkJob -match 'run: \./tools/check-release\.ps1 -Version \$env:VERSION\n') 'the first job runs the checks'
Check ($checkJob -match 'run: \./tools/check-hudson-asleep\.ps1\n') 'and refuses any way a player''s game could run Hudson'
Check ($checkJob -match 'run: \./tools/check-online-play\.ps1\n') 'and refuses any way a player''s game could play online but the safe way'
Check ($checkJob -match 'run: \./tools/check-new-functions\.ps1 -Editor editor-code\n') 'and refuses a new function neither the game nor the editor''s code uses'
Check ($checkJob -match '(?m)^          repository: Melanikus/AVP_OpenInteng\n          ref: main\n          path: editor-code\n          persist-credentials: false\n          fetch-depth: 1\n          submodules: false$') 'the editor''s public code is checked out to be read: its newest commit only, no token kept, no submodules, in a folder of its own'
Check-Order $checkJob 'run: ./tools/check-online-play.ps1' 'repository: Melanikus/AVP_OpenInteng' 'after the checks that read this repository''s own files'
Check-Order $checkJob 'repository: Melanikus/AVP_OpenInteng' 'run: ./tools/check-new-functions.ps1' 'and before the new-function check reads it'
Check ($checkJob -match '(?m)^          fetch-depth: 0\b') 'with the history it needs to compare'
Check (-not $withoutComments.Contains('-WithoutGitHub')) 'and never leaves out the ones that ask GitHub'
Check ($buildJob -match '(?m)^    needs: check$') 'the build needs the checks to have passed'
Check ($buildLinuxJob -match '(?m)^    needs: \[check, build\]$') 'the Linux build needs the checks and the Windows build, which makes what it is built from'
Check ($scanJob -match '(?m)^    needs: \[build, build-linux\]$') 'the scan needs the three packages'
Check ($publishJob -match '(?m)^    needs: \[check, build, build-linux, scan\](\s+#[^\n]*)?$') 'and the draft needs the builds and the scan, so it comes after the checks too, and the checks for its tag'
# THE THREE PACKAGES (2026-12-21): the Windows build is a matrix of two, the scan is ONE job that goes through the three one after the other (the release environment asks for one approval, not three), and the names are one list each
Check ($buildJob -match '(?m)^        package: \[win-x64-DirectX9, win-x64-OpenGL\]$') 'the Windows build makes the Direct3D 9 and the OpenGL package, in a leg each'
Check (-not ($scanJob -match '(?m)^    strategy:') -and -not $scanJob.Contains('matrix') -and $scanJob.Contains("`$packages = 'win-x64-DirectX9', 'win-x64-OpenGL', 'linux-x64-OpenGl'") -and $scanJob.Contains('foreach ($package in $packages)')) 'the scan is one job, so the release environment asks once, and it sends the three, one after the other, so the key''s questions are never shared'
Check (([regex]::Matches($scanJob, '(?m)^      - name: Keep what was found about the (win-x64-DirectX9|win-x64-OpenGL|linux-x64-OpenGl) package for the last job\n        uses: actions/upload-artifact@[0-9a-f]{40} # v[0-9.]+\n        with:\n          name: scan-result-\1\n          path: \$\{\{ runner\.temp \}\}/scan-result-\1\n')).Count -eq 3) 'and each package leaves its own result file for the last job'
Check ($publishJob.Contains("`$packages = [ordered]@{ 'win-x64-DirectX9' = 'zip'; 'win-x64-OpenGL' = 'zip'; 'linux-x64-OpenGl' = 'tar.gz' }")) 'and the draft takes exactly those three, and nothing else'
Check ($buildJob.Contains("if (`$env:PACKAGE -cnotin 'win-x64-DirectX9', 'win-x64-OpenGL') { throw") -and -not $scanJob.Contains('PACKAGE')) 'a Windows leg that is not one of the two stops, and the scan has no package given from outside'
Check ($buildJob.Contains('-Platform x64 -OutFolder "$env:RUNNER_TEMP\package" -LinuxInputsFolder "$env:RUNNER_TEMP\pinned-sources"') -and $buildJob.Contains('-Platform x64 -OpenGL -OutFolder "$env:RUNNER_TEMP\package"') -and -not $buildJob.Contains('-Platform x86')) 'both Windows packages are 64-bit and nothing builds the 32-bit one (issue #470)'
Check ($buildJob.Contains('./tools/check-release-package.ps1 -OpenGL -Package "$env:RUNNER_TEMP\package" -Commit $env:GITHUB_SHA')) 'the OpenGL package is checked as the OpenGL package'
Check-Order $buildLinuxJob 'tools/make-linux-package.sh' 'actions/upload-artifact' 'the Linux package is made before it goes anywhere'
Check ($buildLinuxJob.Contains('bash tools/make-linux-package.sh --install-pinned-packages --pinned-sources pinned-sources --licences package-licences --out "$RUNNER_TEMP/linux-out" --name "AvPx-$label-linux-x64-OpenGl.tar.gz" --version "$VERSION"')) 'by the script every pull request runs too (game-build.yml)'
Check-Order $buildJob 'tools/build-and-package.ps1' 'tools/check-release-package.ps1' 'the package is checked after it is made'
Check-Order $buildJob 'tools/check-release-package.ps1' 'actions/upload-artifact' 'and before it goes anywhere'
Check ($publishJob -match '(?m)^    environment: release\s') 'the draft waits for the owner'

Check-Order $publishJob 'Refuse if anything has changed' 'attest-build-provenance' 'what has changed since the checks is looked at first'
Check-Order $publishJob 'attest-build-provenance' 'gh release create' 'and how it was built is recorded before the draft is made'
Check ($publishJob.Contains('--jq .sha') -and $publishJob.Contains('$tip -cne $env:GITHUB_SHA')) 'it is still the tip when the owner approves'
Check ($publishJob.Contains('--draft') -and $publishJob.Contains('--target $env:GITHUB_SHA')) 'it makes a draft, on the commit that was checked'
Check (-not ($withoutComments -match '--draft=false|gh release edit|git push|git tag|/git/refs')) 'nothing here publishes it, or makes a tag'
Check ($publishJob.Contains('-not $made.isDraft')) 'and it checks that what it made is a draft'
Check (-not $publishJob.Contains('actions/checkout') -and -not $publishJob.Contains('./tools/')) 'the job that can write has no copy of the code'

# An alpha or a beta: its tag comes from the checks, is looked at again before it's used, and makes a pre-release that's still a draft
Check ($checkJob -match '(?m)^        id: refuse$' -and $checkJob.Contains('tag: ${{ steps.refuse.outputs.tag }}') -and $checkJob.Contains('prerelease: ${{ steps.refuse.outputs.prerelease }}')) 'the checks hand on the tag and whether it is a pre-release'
Check ($checkScript.Contains('$tag = "v$Version"')) "a version's tag is v and the version, and an alpha's or a beta's too"
Check ($publishJob.Contains('TAG: ${{ needs.check.outputs.tag }}') -and -not $publishJob.Contains('$tag = "v$env:VERSION"')) 'the draft uses the tag the checks made, through the environment'
Check ($publishJob.Contains('if ($env:TAG -cne "v$env:VERSION") { throw')) 'and looks at it again before anything uses it'

# An alpha is a pre-release too (the owner, 2026-12-01): the checks hand it on as one, and the last job's own look at the version agrees
Check ($checkScript.Contains("prerelease=`$(if (`$kind) { 'true' } else { 'false' })")) 'the checks hand on an alpha and a beta as pre-releases, and a version as not one'
Check ($publishJob.Contains("if (`$env:PRERELEASE -cne `$(if (`$isAlpha -or `$isBeta) { 'true' } else { 'false' })) { throw")) "and the last job agrees: an alpha or a beta is a pre-release, and nothing else is"

# The three forms a version can take are one rule, so they're written the same, letter for letter, in each place that lets a version through
$releaseForm = '^(0|[1-9][0-9]{0,5})\.(0|[1-9][0-9]{0,5})\.(0|[1-9][0-9]{0,5})\z'
$alphaForm = '^(0|[1-9][0-9]{0,5})\.(0|[1-9][0-9]{0,5})\.(0|[1-9][0-9]{0,5})-alpha\.(0|[1-9][0-9]{0,3})\z'
$betaForm = '^(0|[1-9][0-9]{0,5})\.(0|[1-9][0-9]{0,5})\.(0|[1-9][0-9]{0,5})-beta\.(0|[1-9][0-9]{0,3})\z'
$buildScript = Get-Content -Raw (Join-Path $repository 'tools/build-and-package.ps1')

foreach ($place in @(@{ Name = 'tools/check-release.ps1'; Text = $checkScript }, @{ Name = "release.yml's scan"; Text = $scanJob }, @{ Name = "release.yml's last job"; Text = $publishJob }, @{ Name = 'tools/build-and-package.ps1'; Text = $buildScript }))
{
    Check ($place.Text.Contains("-cmatch '$alphaForm'") -and $place.Text.Contains("-cmatch '$betaForm'") -and ($place.Text.Contains("-cmatch '$releaseForm'") -or $place.Text.Contains("-cnotmatch '$releaseForm'"))) "$($place.Name) lets a version through in the same three forms"
    Check (-not $place.Text.Contains('betarelease[0-9]')) "and no longer lets a beta through named the old way"
}

# A beta's number is counted from what GitHub has: every tag of the version, and every release
Check ($checkScript.Contains('git/matching-refs/tags/v$release"') -and $checkScript.Contains("releases?per_page=100`" --jq '.[].tag_name'") -and $checkScript.Contains('Stop-IfTheNumberIsTaken ($tags + $releases)')) "a beta's number is counted from the tags and releases GitHub has"
Check (-not $withoutComments.Contains('-ExistingTags')) 'and the workflow never hands it a list of its own'
Check ($publishJob.Contains("if (`$preRelease) { `$alsoSay += '--prerelease' }") -and $publishJob.Contains('@alsoSay')) 'only an alpha or a beta is made a pre-release'
Check ($publishJob.Contains('if ($made.isPrerelease -ne $preRelease) { throw')) 'and the draft is checked for it'
Check ($publishJob.Contains('if ($releases -ccontains $env:TAG) { throw')) 'a tag already used, even by a draft, is refused'

Check ($publishJob -match '(?m)^      contents: write\s') 'the last job can write'
Check (-not $checkJob.Contains('write') -and -not $buildJob.Contains(': write') -and -not $buildLinuxJob.Contains(': write') -and -not ($scanJob -cmatch ':\s*write\b')) 'and the other four can not'

# Each Windows package's program is read to be 64-bit by its own header, before the package is kept, as the pull request's 64-bit job reads it
$machineStep = [regex]::Match($buildJob, '(?s)- name: Check the program in the package is 64-bit\n.*?(?=\n      - name: )').Value
Check ($machineStep.Length -gt 0 -and $machineStep.Contains('\Hostx64\x64\dumpbin.exe') -and $machineStep.Contains('/nologo /headers $exe') -and $machineStep.Contains('8664 machine \(x64\)') -and $machineStep.Contains('$exe = "$env:RUNNER_TEMP\package\bin\AvPx.exe"')) 'each Windows package''s AvPx.exe is read to be a 64-bit program by its header, as the pull request''s job reads it'
Check (-not $machineStep.Contains('if: ') -and $machineStep.Length -gt 0) 'for the Direct3D 9 package and the OpenGL one alike'
Check-Order $buildJob 'name: Refuse an OpenGL package with anything missing' 'name: Check the program in the package is 64-bit' 'after the package is checked'
Check-Order $buildJob 'name: Check the program in the package is 64-bit' 'name: Keep the symbols of the Direct3D 9 game' 'and before anything of it is kept'
# --- VirusTotal: the scan, read as text. tools/check-virustotal.ps1 is tried above; this is the step around it, which can only run for real.
$virustotalScript = Get-Content -Raw (Join-Path $repository 'tools/check-virustotal.ps1')
Check ($scanJob -match '(?m)^    environment: release\s') "the scan runs under the release environment, the only place the key can be read"
Check ($scanJob -match '(?m)^    permissions:\n      contents: read( +#[^\n]*)?\n    steps:' -and -not $scanJob.Contains('outputs:')) 'and it can only read the code, and hands nothing on as a job output (each leg leaves its own file, which the last job reads)'
Check ($scanJob.Contains('actions/checkout@') -and $scanJob.Contains('persist-credentials: false')) 'it has the code, for the checker, and leaves no token behind'
$secretUses = @([regex]::Matches($withoutComments, 'secrets\.[A-Za-z_]+') | ForEach-Object { $_.Value })
Check ($secretUses.Count -eq 1 -and $scanJob.Contains('          VIRUSTOTAL_API_KEY: ${{ secrets.VIRUSTOTAL_API_KEY }}')) 'the VirusTotal key is the only secret, and only the scan step has it, as a setting'
Check-Order $scanJob 'Remove-Item Env:VIRUSTOTAL_API_KEY' '& pwsh -NoProfile -File ./tools/check-virustotal.ps1' 'the key is taken out of the environment before any program starts, so the programs it starts are not given it'

# On Linux any program of the same user can still read the step's own starting environment, the key included, so the step may start
# only the checker. Every way PowerShell can start a program is looked for in the step's code: the call operator once, for the checker,
# and nothing else. A program named bare, as a command, is the one way this can't see, so the names of the programs a runner has that
# could reach the network are looked for too.
$askStep = [regex]::Match($scanJob, '(?s)- name: Ask VirusTotal about the three packages\n.*\z').Value
Check ($askStep.Length -gt 0) 'the step that asks VirusTotal can be read'
Check ([regex]::Matches($askStep, '(?:^|[\s(=;{])&\s').Count -eq 1 -and $askStep.Contains('& pwsh -NoProfile -File ./tools/check-virustotal.ps1 ')) 'it starts one program, the checker, and calls nothing else with &'
foreach ($starts in 'Start-Process', 'Invoke-Expression', 'iex ', 'Invoke-Item', 'Invoke-Command', 'Start-Job', 'Start-ThreadJob', 'Diagnostics.Process', '.Invoke(', 'bash', 'sh -c', 'cmd', 'gh ', 'git ', 'curl', 'wget', 'python', 'node ', '.exe', '.sh ')
{
    Check (-not $askStep.Contains($starts)) "and nothing that starts another: no $starts"
}

# SHA256SUMS comes from the build, which runs other people's code, so the jobs after it read it as hostile: one line, a hash, and exactly
# the zip this version makes, before the name is used
$nameRule = 'if ($name -cne "AvPx-$label-$package.$extension") { throw'
$publishNameRule = 'if ($name -cne "AvPx-$label-$package.$($packages[$package])") { throw'
# THE LABEL in a name is the beta's or the alpha's name with its number (1.0.0-beta.0 is beta0, as AvP issue #470 gives its file names), or the version: one rule, written the same, letter for letter, in each place that makes or reads a name
$labelRule = '$label = if ($env:VERSION -cmatch ''-(alpha|beta)\.(0|[1-9][0-9]{0,3})\z'') { "$($Matches[1])$($Matches[2])" } else { $env:VERSION }'
Check ($buildJob.Contains($labelRule) -and $scanJob.Contains($labelRule) -and ([regex]::Matches($publishJob, [regex]::Escape($labelRule))).Count -eq 2) 'the name of a package says the label the same way in the build, the scan and both steps of the draft'
Check ($buildLinuxJob.Contains('label=$(printf ''%s\n'' "$VERSION" | sed -E ''s/^.*-(alpha|beta)\.(0|[1-9][0-9]{0,3})$/\1\2/'')')) 'and the Linux build says it the same way, with sed'
Check ($buildLinuxJob.Contains('name="AvPx-$label-linux-x64-OpenGl.tar.gz"') -and $buildLinuxJob.Contains('--name "AvPx-$label-linux-x64-OpenGl.tar.gz"')) 'the Linux download is named as issue #470 gives it, ending .tar.gz'
Check ($scanJob.Contains($nameRule) -and $scanJob.Contains("if (`$sums.Count -ne 1) { throw") -and $scanJob.Contains("if (`$sha -cnotmatch '^[0-9a-f]{64}\z') { throw")) 'the scan sends only the package it is going through'
Check-Order $scanJob $nameRule '$zip = "release/release-package-$package/$name"' 'and checks its name before it uses it'
Check ($scanJob -match '(?m)^          VERSION: \$\{\{ inputs\.version \}\}$') 'with the version, as a setting'
Check (([regex]::Matches($publishJob, [regex]::Escape($publishNameRule))).Count -eq 2 -and ([regex]::Matches($publishJob, [regex]::Escape("if (`$sums.Count -ne 1) { throw"))).Count -eq 2) 'the draft checks it too, in both its steps that read it'
Check-Order $publishJob $publishNameRule 'Get-FileHash -Algorithm SHA256 "$folder/$name"' 'before it hashes it'
Check-Order $publishJob $publishNameRule 'attest-build-provenance' 'and before it records how it was built'

# Asked too often (429): every question waits a minute and asks again, inside one time limit for the whole step
Check ($askStep.Contains('if ($answeredWith -ne 429) { return $answeredWith }') -and $askStep.Contains("if ((Get-Date) -gt `$giveUp) { throw")) 'a question VirusTotal says came too often is asked again, until the time is up'
Check (-not $askStep.Contains('$status -eq 429')) 'and no question deals with that on its own'
Check ([regex]::Matches($scanJob, '\$key\b').Count -eq 3 -and $scanJob.Contains("`$headers = @{ 'x-apikey' = `$key }")) 'and it goes nowhere but the header'
Check ($scanJob.Contains('MaximumRedirection = 0')) 'a redirect is not followed, so the header cannot go anywhere else'
$addresses = @([regex]::Matches($scanJob, 'https?://[^\s"/]+') | ForEach-Object { $_.Value } | Sort-Object -Unique)
Check ($addresses.Count -eq 1 -and $addresses[0] -ceq 'https://www.virustotal.com') "it asks VirusTotal and nothing else. It names: $addresses"
Check (-not $scanJob.Contains('ConvertFrom-Json') -and -not $scanJob.Contains('Get-Content $answers') -and -not $scanJob.Contains('Get-Content "$answers')) 'it never reads an answer itself: only the checker does'
Check-Order $scanJob "Ask-Checker `$fileSha @('-Package', `$path)" "Ask-VirusTotal 'Post' 'files'" 'each file (the zip, and each program in it) is checked before it is sent'
Check ($askStep.Contains('-Sha256 $fileSha @arguments') -and -not $askStep.Contains('-Sha256 $sha @arguments')) 'and the checker is given the SHA-256 of the file it is asked about, not the zip''s'
# Only an analysis this run started counts (2026-11-22, the editor's alpha.4 scan: VirusTotal names an analysis two ways, and never ran two of
# the re-analyses it was asked for). Every file is always uploaded, so nothing VirusTotal said about it before is ever asked for, let alone
# counted; the checker is given the file's own MD5 and this step's start on every question about its analysis; and an analysis VirusTotal
# never runs is waited for 10 minutes, then that file is sent again, 3 times at most, inside one time limit for the whole step.
Check (-not $askStep.Contains("Ask-VirusTotal 'Get' `"files/") -and -not $askStep.Contains("'-Kind', 'lookup'")) 'every file is always sent: what VirusTotal knew of it before is never asked for, so an old verdict can never count'
Check ($askStep.Contains('Md5 = (Get-FileHash -Algorithm MD5 -LiteralPath $path).Hash.ToLowerInvariant()') -and $askStep.Contains('$notBefore = [DateTimeOffset]::UtcNow.ToUnixTimeSeconds() - 60')) 'each file''s own MD5 and the step''s start, less a minute, are worked out here'
Check-Order $scanJob $nameRule '$started[$sha] = Send-One $zip $sha' 'the zip is sent only once its name has been checked'
Check ($askStep.Contains("'-Kind', 'analysis', '-AnalysisId', `$id, '-Md5', `$file.Md5, '-NotBefore', `"`$notBefore`"") -and $askStep.Contains("'-Kind', 'upload', '-Md5', `$file.Md5")) 'and the checker is given both on every analysis, and the MD5 on the upload'
Check ($askStep.Contains("if (`$status -eq 404)") -and $askStep.Contains('if ($waited -lt 600) { $file.Missing = $true; continue }') -and $askStep.Contains('if ($file.Sends -ge 3) { throw')) 'an analysis VirusTotal never runs is waited for 10 minutes, then that file is sent again, 3 times at most'
Check ($askStep.Contains('while ($done.Count -lt $started.Count)') -and $askStep.Contains('$giveUp = (Get-Date).AddMinutes(295)') -and $scanJob -match '(?m)^    timeout-minutes: 300 ') 'and every analysis, for the three packages, is waited for inside one time limit, within the job''s'

# The owner's ruling, 2026-11-22: "can we not scan the txts on virus total... just the binaries?", his written rule: zero findings on the zip and
# on every PROGRAM inside it. The zip and each program are sent on their own; every other file is covered by the zip's scan. A program is told by
# what it is, its first two bytes "MZ" (a Windows program) or its first four 0x7F "ELF" (a Linux one, 2026-12-21), never by its name (Tao 3: a program renamed readme.txt is still sent alone).
Check ($askStep.Contains('$head[0] -eq 0x4D -and $head[1] -eq 0x5A') -and $askStep.Contains('if (Test-Program $entry.FullName) { $alone += ,@($entry.FullName, $shown) } else { $coveredByZip += $shown }')) 'a file is sent on its own when its first two bytes are MZ, and covered by the zip otherwise'
Check (-not $askStep.Contains('.Extension') -and -not $askStep.Contains("-Filter '*.") -and -not $askStep.Contains('-like ''*.')) 'and never by its name: no file is picked by what it is called'
Check ($askStep.Contains('Get-ChildItem -LiteralPath $root -Recurse -File -Force')) 'every file inside the zip is looked at, in its folders and with names that start with a dot'
Check ($askStep.Contains('$linux = $read -eq 4 -and $head[0] -eq 0x7F -and $head[1] -eq 0x45 -and $head[2] -eq 0x4C -and $head[3] -eq 0x46')) 'and a Linux program or library is told by its first four bytes, 0x7F and ELF'
Check ($askStep.Contains('"Sent alone, as programs (their first bytes are MZ or ELF): ') -and $askStep.Contains("Covered by the zip's own scan only: ")) 'one line says which files went alone and which the zip covered'
Check-Order $askStep '$started[$sha] = Send-One $zip $sha' 'Send-One $program[0] $fileSha $program[1]' 'the zip is sent first, then the programs'
# THE LINUX TAR is opened by a step of its own with no key, by the tested tools/check-tar-package.sh, and the step that asks VirusTotal only reads the folder it made and opens no archive itself
$openStep = [regex]::Match($scanJob, '(?s)- name: Open the Linux package safely\n.*?(?=\n      - name: Ask VirusTotal)').Value
Check ($openStep.Length -gt 0 -and $openStep.Contains('bash tools/check-tar-package.sh "release/release-package-linux-x64-OpenGl/AvPx-$label-linux-x64-OpenGl.tar.gz" "$RUNNER_TEMP/package-files-linux-x64-OpenGl" --max-files 400')) 'the Linux package is opened by tools/check-tar-package.sh, in a step of its own, before the step that asks VirusTotal'
Check ($openStep.Length -gt 0 -and -not $openStep.Contains('secrets.') -and -not $openStep.Contains('VIRUSTOTAL') -and $openStep.Contains('VERSION: ${{ inputs.version }}')) 'and that step has no key, only the version as a setting'
Check ($openStep.Contains('[[ "$VERSION" =~ ') -and $openStep.Contains('The version is not one this workflow makes')) 'and the version is checked there before it is used in a name'
Check-Order $scanJob 'name: Open the Linux package safely' 'name: Ask VirusTotal about the three packages' 'it comes first'
Check (-not $scanJob.Contains('Expand-Tar') -and -not $scanJob.Contains('System.Formats.Tar') -and $askStep.Contains('The Linux package was not opened by the step before this one')) 'and the step with the key opens no archive but a zip, and refuses a Linux package that was not opened'
# One send for every file in the whole step (VirusTotal answers 409 to a second upload of the same bytes about 10 minutes after the first, which stopped three of our runs): what a package's file came to is kept by its SHA-256, and a later package's file with the same bytes takes those counts and is not sent again; a package's own file is always sent
Check ($askStep.Contains('$alreadyCounted = @{}') -and $askStep.Contains('if ($alreadyCounted.ContainsKey($fileSha)) { $reused[$fileSha] = $alreadyCounted[$fileSha] }') -and $askStep.Contains('elseif (-not $started.Contains($fileSha)) { $started[$fileSha] = Send-One $program[0] $fileSha $program[1] }')) 'a file that an earlier package already had counted is not sent again, and takes those counts'
Check ($askStep.Contains('foreach ($fileSha in @($reused.Keys)) { $counted[$fileSha] = $reused[$fileSha] }') -and $askStep.Contains('foreach ($fileSha in @($counted.Keys)) { $alreadyCounted[$fileSha] = $counted[$fileSha] }')) 'and what each package came to is kept for the next, by the file''s SHA-256'
Check-Order $askStep '$alreadyCounted = @{}' 'foreach ($package in $packages)' 'the table is made once, before the packages, not inside the loop that would empty it for each'
Check ($askStep.Contains('$started[$sha] = Send-One $zip $sha') -and -not $askStep.Contains('$alreadyCounted.ContainsKey($sha)')) 'while a package''s own file is always sent'
$pickText = [regex]::Match($askStep, '(?s)function Test-Program\(\[string\]\$path\)\n {10}\{\n.*?\n {10}\}\n').Value
Check ($pickText.Length -gt 0) 'the pick of the programs can be read'
if ($pickText.Length -gt 0)
{
    # The pick itself, run here on a package of its own: the step's own words, nothing retyped
    . ([scriptblock]::Create($pickText))
    $pickFolder = Join-Path $temporary "release-test-pick-$([System.Guid]::NewGuid().ToString('N'))"
    New-Item -ItemType Directory -Force $pickFolder | Out-Null
    $programBytes = [byte[]](@(0x4D, 0x5A, 0x90, 0x00) + @(0) * 60)
    [System.IO.File]::WriteAllBytes((Join-Path $pickFolder 'readme.txt'), $programBytes)
    [System.IO.File]::WriteAllText((Join-Path $pickFolder 'notes.txt'), "Plain words.`n")
    [System.IO.File]::WriteAllText((Join-Path $pickFolder 'fake.dll'), "Not a program, only named as one`n")
    [System.IO.File]::WriteAllBytes((Join-Path $pickFolder 'one.bin'), [byte[]]@(0x4D))
    [System.IO.File]::WriteAllBytes((Join-Path $pickFolder 'empty.ini'), [byte[]]@())
    Check (Test-Program (Join-Path $pickFolder 'readme.txt')) 'a program named readme.txt is sent on its own'
    Check (-not (Test-Program (Join-Path $pickFolder 'notes.txt'))) 'a plain .txt is not: the zip covers it'
    Check (-not (Test-Program (Join-Path $pickFolder 'fake.dll'))) 'a text named fake.dll is not: it is no program'
    Check (-not (Test-Program (Join-Path $pickFolder 'one.bin')) -and -not (Test-Program (Join-Path $pickFolder 'empty.ini'))) 'a file of one byte, or none, is no program'
    # a Linux program, by what it starts with (its name says nothing), and the near misses
    [System.IO.File]::WriteAllBytes((Join-Path $pickFolder 'linux-name.txt'), [byte[]](@(0x7F, 0x45, 0x4C, 0x46, 0x02) + @(0) * 20))
    [System.IO.File]::WriteAllBytes((Join-Path $pickFolder 'almost.so'), [byte[]]@(0x7F, 0x45, 0x4C))
    [System.IO.File]::WriteAllText((Join-Path $pickFolder 'words.so'), "ELF is the name of the format`n")
    Check (Test-Program (Join-Path $pickFolder 'linux-name.txt')) 'a Linux program named linux-name.txt is sent on its own'
    Check (-not (Test-Program (Join-Path $pickFolder 'almost.so')) -and -not (Test-Program (Join-Path $pickFolder 'words.so'))) 'three bytes of the Linux mark, or a text that says ELF, is no program'
    Remove-Item -LiteralPath $pickFolder -Recurse -Force
}

$fewest = [regex]::Match($virustotalScript, '(?m)^\$fewestScanners = ([0-9]+)\r?$').Groups[1].Value
Check ($fewest.Length -gt 0 -and $publishJob.Contains("[int]`$fields['answered'] -lt $fewest) { throw")) 'the draft asks for as many scanners as the checker does'
Check ($publishJob.Contains('if ($fields[''sha256''] -cne $wanted) { throw')) 'and checks the scan was of this very file'
# The owner, 2026-11-21: a release ships only at ZERO findings, on the zip and on every program in it. That takes the place of the 2026-11-08
# ruling that made a draft saying so (a flagged draft is how the editor's alpha.3 came to be published; Bishop 2, 2026-11-22, by Tao 1). So a
# flagged zip, or a flagged program, makes no draft: the scan stops, naming it, and the draft's job refuses too, before it attests or drafts.
Check ($askStep.Contains('if ($counts[0] + $counts[1] -gt 0) { throw "VirusTotal flagged the zip (') -and $askStep.Contains('if ($flagged -gt 0) { throw "VirusTotal flagged $flagged of the $($sent.Count) programs')) 'a flagged zip or a flagged program stops the scan, naming it'
$zeroRule = 'if ([int]$fields[''malicious''] + [int]$fields[''suspicious''] -gt 0) { throw'
Check ([regex]::Matches($publishJob, [regex]::Escape($zeroRule)).Count -eq 2) 'the draft''s job refuses a flagged zip in both its steps that read the counts'
Check-Order $publishJob $zeroRule 'attest-build-provenance' 'before the build is attested'
Check-Order $publishJob $zeroRule 'gh release create' 'and before any draft exists'
Check (-not $publishJob.Contains('$warning') -and -not $publishJob.Contains('$first = if')) 'no draft is ever written for a flagged zip'

foreach ($other in Get-ChildItem (Join-Path $repository '.github/workflows') -Filter '*.yml' | Where-Object { $_.Name -ne 'release.yml' })
{
    Check (-not (Get-Content -Raw $other.FullName).Contains('contents: write')) "$($other.Name) can't write to the repository"
}

foreach ($match in [regex]::Matches($withoutComments, '(?m)^\s*(?:- )?uses:\s*(\S+)'))
{
    Check ($match.Groups[1].Value -cmatch '^[a-z-]+/[a-z-]+@[0-9a-f]{40}$') "$($match.Groups[1].Value) is pinned to a full commit hash"
}

Check ($withoutComments.Split("`n").Where({ $_ -match 'actions/checkout@' }).Count -eq 5) 'four jobs check out the code, and the first also the editor''s code, to read'
Check ([regex]::Matches($withoutComments, 'persist-credentials: false').Count -eq 5) 'and none leaves its token behind for what runs after to find'

$inputUses = @([regex]::Matches($withoutComments, '.*\$\{\{\s*inputs\.[^\n]*') | ForEach-Object { $_.Value.Trim() })
Check ($inputUses.Count -ge 1 -and @($inputUses | Where-Object { $_ -cne 'VERSION: ${{ inputs.version }}' }).Count -eq 0) 'what a person typed only ever reaches a command as a setting, so it can never be run as part of one'
Check (@($secretUses | Where-Object { $_ -cne 'secrets.VIRUSTOTAL_API_KEY' }).Count -eq 0) 'it uses no other secret but the job''s own token'

# --- The list of required checks is the same as the test build's
$buildWorkflow = Get-Content -Raw (Join-Path $repository '.github/workflows/build.yml')
$listInBuild = [regex]::Match($buildWorkflow, '\$required = (.*)').Groups[1].Value.Trim()
$listInCheck = [regex]::Match($checkScript, '\$requiredChecks = (.*)').Groups[1].Value.Trim()
Check ($listInBuild.Length -gt 0 -and $listInBuild -ceq $listInCheck) 'a release asks for the same checks as a test build'

# --- The checks that run only before a release: the owner's rulings R-BLD-11 (take-outs) and R-BLD-12 (the full library scan),
# 2026-11-14. Neither runs on every pull request and merge any more, so the release is where they're held to. Added 2026-11-14 by
# Melanikus for the AvP port.
$takeoutsWorkflow = (Get-Content -Raw (Join-Path $repository '.github/workflows/takeouts.yml')) -replace "`r", ''
$snykWorkflow = (Get-Content -Raw (Join-Path $repository '.github/workflows/snyk.yml')) -replace "`r", ''
$listBeforeRelease = [regex]::Match($checkScript, '\$beforeReleaseChecks = (.*)').Groups[1].Value.Trim()
# Modified 2026-11-26 by Melanikus (Frost) for the AvP port: a release no longer asks for every take-out list ("Take-outs (all lists)",
# R-BLD-11). The owner, 2026-11-26: "we already ruled take out tests on code we still need to do extensive refactor and code debt are
# pointless". tools/check-release.ps1 says it where the list is. The take-outs workflow stays, by hand only, as the two checks below show.
Check ($listBeforeRelease -ceq "@('Build the vcpkg libraries')") 'a release also asks for a full library scan, and no longer for every take-out list (the owner, 2026-11-26)'
Check ($checkScript -match 'foreach \(\$check in \$beforeReleaseChecks\)') 'and reads each of them'
Check ($checkScript -match 'Stop-Release "''\$check'' has never run in full on this commit') 'a release whose commit has had neither in full is refused'
Check ($takeoutsWorkflow -match '(?m)^on:\n  workflow_dispatch:\n' -and $takeoutsWorkflow -notmatch '(?m)^\s+(push|pull_request|pull_request_target|schedule|release|workflow_run|repository_dispatch):') 'the take-outs run only by hand'
Check ($takeoutsWorkflow.Contains('name: ${{ needs.choose.outputs.all == ''yes'' && ''Take-outs (all lists)'' || ''Take-outs'' }}')) 'and their last job is called "Take-outs (all lists)" only when every list ran'
Check ($snykWorkflow -match '(?m)^  vcpkg-sources:\n    name: Build the vcpkg libraries\n    needs: vcpkg-changes\n') 'the library build waits for the answer to whether the libraries changed'
Check ($snykWorkflow -match '(?m)^    if: needs\.vcpkg-changes\.outputs\.full == ''yes''$') 'and runs only when they are scanned in full'
Check ($snykWorkflow -match '(?m)^            workflow_dispatch\) answer yes ') 'a library scan run by hand is always in full'
Check ($snykWorkflow -match 'if \[ "\$CHANGES" != "success" \]; then') 'and when whether the libraries changed cannot be worked out, the library scan fails rather than passing'
# A pull request that changes only a file the Linux source job reads must still scan the Linux source: the library list of snyk.yml (the one that decides a full scan) names every file that job reads
$libraryFilesRegex = [regex]::Match($snykWorkflow, "library_files='([^']+)'").Groups[1].Value
$linuxJobText = [regex]::Match($snykWorkflow, '(?s)\n  linux-sources:\n.*?(?=\n  vcpkg-scan:\n)').Value
$linuxJobCode = (($linuxJobText -split "`n") | Where-Object { $_ -notmatch '^\s*#' }) -join "`n"
$namesRead = @([regex]::Matches($linuxJobCode, '(?:tools|cmake|vcpkg-overlay-ports)/[A-Za-z0-9._/-]*[A-Za-z0-9_]') | ForEach-Object { $_.Value } | Sort-Object -Unique) + @('CMakeLists.txt', 'cmake/openal_soft.cmake', 'cmake/pinned_port_reader.cmake')
$notOnTheList = @($namesRead | Where-Object { $_ -cnotmatch $libraryFilesRegex })
Check ($libraryFilesRegex.Length -gt 0 -and $namesRead.Count -ge 5 -and $notOnTheList.Count -eq 0) "every file the Linux source job reads is on the list that decides a full library scan (not on it: $($notOnTheList -join ', '))"
Check ('tools/zzz-not-read.sh' -cnotmatch $libraryFilesRegex -and 'tools/linux-library-scan-set-test.sh' -cmatch $libraryFilesRegex) 'and the list is not a pattern that takes every file (a file nothing reads is not on it)'
# The game's list of its own files (cmake/avp_sources.cmake) changes with nearly every pull request, and the library job doesn't read it: CMakeLists.txt takes it in only
# after the switch that configures the libraries alone has returned. So it is taken out of the changed files by name before the list is matched, and a change to it alone doesn't
# rebuild and rescan every library; every other file of cmake/, a new one too, is on the list, so nothing the library build reads can be missed by a list of names (changed 2026-12-22 for the AvP port)
$cmakeLists = (Get-Content -Raw (Join-Path $repository 'CMakeLists.txt')) -replace "`r", ''
Check ($snykWorkflow.Contains('| grep -vx ''cmake/avp_sources\.cmake'' | grep -E "$library_files" || true)') -and 'cmake/openal_soft.cmake' -cmatch $libraryFilesRegex -and 'cmake/pinned_port_reader.cmake' -cmatch $libraryFilesRegex -and 'cmake/zzz-new.cmake' -cmatch $libraryFilesRegex) 'the game''s list of its own files is taken out by name before the list is matched, and every other file of cmake/ (a new one too) is on it'
Check-Order $cmakeLists "if(AVP_THIRD_PARTY_ONLY)`n`treturn()`nendif()" 'include(cmake/avp_sources.cmake)' 'because CMakeLists.txt takes the game''s list in only after the libraries-only build has returned, so the library job never reads it'
# THE LINUX BUILD'S OWN SOURCE OF OPENAL SOFT is scanned too (2026-12-21): the Windows copy has the Linux-only code deleted, so a job builds OpenAL Soft as the Linux game does and hands the files the compiler read to the scan
$linuxJob = [regex]::Match($snykWorkflow, '(?s)\n  linux-sources:\n.*?(?=\n  vcpkg-scan:\n)').Value
Check ($linuxJob.Length -gt 0 -and $linuxJob -match '(?m)^    needs: \[vcpkg-changes, vcpkg-sources\]$' -and $linuxJob -match '(?m)^    if: needs\.vcpkg-changes\.outputs\.full == ''yes''$') 'the Linux source job runs only when the libraries are scanned in full, after the Windows job'
Check ($linuxJob.Contains('-DAVP_THIRD_PARTY_ONLY=ON') -and $linuxJob.Contains('ninja -C build avp_openal_soft') -and $linuxJob.Contains('bash tools/linux-library-scan-set.sh build/third_party') -and $linuxJob.Contains('bash tools/linux-library-scan-set-test.sh')) 'it builds only OpenAL Soft (and its fmt), tests its own tool, and takes the set from Ninja''s record of what the compiler read'
Check ($linuxJob.Contains('g++-13=13.3.0-6ubuntu2~24.04.2') -and $linuxJob.Contains('libasound2-dev=1.2.11-1ubuntu0.6')) 'with the compiler and ALSA''s headers at the versions the Linux package is built with'
Check ($linuxJob.Contains('--strip-components=1 --no-same-owner --no-same-permissions') -and $linuxJob.Contains('$version.tarball')) 'and the pinned archive is unpacked whole and unpatched beside it, for the composition scan'
Check ($snykWorkflow -match '(?m)^  vcpkg-scan:\n    name: Snyk on the vcpkg libraries\n    needs: \[vcpkg-changes, vcpkg-sources, linux-sources\]\n') 'the library scan waits for the Linux source, so a Linux source that failed to build leaves nothing unscanned'
Check ($snykWorkflow.Contains('name: linux-library-sources') -and $snykWorkflow.Contains('name: pinned-linux-archives')) 'and the two hand-overs (the archives to Linux, the sources to the scan) are named'
Check ($snykWorkflow.Contains('if [[ "$d" != *.tarball ]]; then') -and $snykWorkflow.Contains('if [[ "$d" == *.linux ]]; then continue; fi') -and $snykWorkflow.Contains('No Linux $kind source of openal-soft was collected')) 'Snyk Code reads the compiled set, Snyk Open Source reads the whole archive, and a missing one fails'
$openalCmake = (Get-Content -Raw (Join-Path $repository 'cmake/openal_soft.cmake')) -replace "`r", ''
Check ($openalCmake.Contains('avp_drop_macos_memory_code("${AVP_OPENAL_SOURCE}")') -and $openalCmake.Contains('is not the file this build knows how to take the macOS memory code out of')) 'the Linux build takes the macOS memory code out of almalloc.cpp as the Windows port does, and stops on any other file'
Check (((Get-Content -Raw (Join-Path $repository 'CMakeLists.txt')) -replace "`r", '').Contains('option(AVP_THIRD_PARTY_ONLY ')) 'and CMakeLists.txt has the switch that configures only the third-party libraries (off by default)'

# --- The test build, read as text. What it makes is recorded by a job that builds nothing, and only once that job has checked it, so the
# owner can ask GitHub to vouch for a test build as for a release. Added 2026-11-09 by Melanikus for the AvP port.
$buildWithoutComments = ((($buildWorkflow -replace "`r", '') -split "`n") | Where-Object { $_ -notmatch '^\s*#' }) -join "`n"
# Each job is found by its own first line (changed 2026-12-18 for the AvP port: the 64-bit libraries have two jobs of their own, build-x64 and attest-x64)
$buildJobs = [regex]::Split($buildWithoutComments, '(?m)^  (?=(?:build|build-x64|attest|attest-x64):\n)')
Check ($buildJobs.Count -eq 5) 'the test build has its four jobs, and no others'
$buildTop = $buildJobs[0]
$testBuildJob = [string]@($buildJobs | Where-Object { $_.StartsWith("build:`n", [System.StringComparison]::Ordinal) })[0]
$testBuildX64Job = [string]@($buildJobs | Where-Object { $_.StartsWith("build-x64:`n", [System.StringComparison]::Ordinal) })[0]
$attestJob = [string]@($buildJobs | Where-Object { $_.StartsWith("attest:`n", [System.StringComparison]::Ordinal) })[0]
$attestX64Job = [string]@($buildJobs | Where-Object { $_.StartsWith("attest-x64:`n", [System.StringComparison]::Ordinal) })[0]
Check ($buildTop -match '(?m)^on:\n  workflow_dispatch:\n' -and $buildTop -notmatch '(?m)^\s+(push|pull_request|pull_request_target|schedule|release|workflow_run|repository_dispatch):') 'the test build starts by hand, and in no other way'
Check ($testBuildJob.Length -gt 0 -and $testBuildX64Job.Length -gt 0 -and $buildTop -notmatch ':\s*write\b' -and $testBuildJob -notmatch ':\s*write\b' -and $testBuildX64Job -notmatch ':\s*write\b') 'the jobs that build, which run the libraries'' own build scripts, can write nothing and record nothing'
Check ($attestJob -match '(?m)^    needs: build$') 'what the test build made is recorded once it is made'
Check ($attestJob -match '(?m)^    permissions:\n      contents: read\n      id-token: write( +#[^\n]*)?\n      attestations: write( +#[^\n]*)?\n    steps:') 'by a job that can read, prove which workflow it is, and record, and nothing more'
Check (-not $attestJob.Contains('actions/checkout') -and -not $attestJob.Contains('./tools/') -and -not $attestJob.Contains('vcpkg')) 'which has no copy of the code and builds nothing'
Check ($testBuildJob.Contains('name: avp-${{ github.ref_name }}') -and $attestJob.Contains("name: avp-`${{ github.ref_name }}`n          path: package`n")) 'it gets the very package the build kept'
Check-Order $attestJob "name: Refuse a package or libraries that don't match their list" 'subject-path: package/SHA256SUMS.txt' "the package's list is checked before it is recorded"
Check-Order $attestJob "name: Refuse a package or libraries that don't match their list" 'subject-path: libraries/SHA256SUMS.txt' "and so is the libraries' list"
Check ($attestJob.Contains("foreach (`$folder in 'package', 'libraries') {")) 'the check is made on both'
Check ($attestJob.Contains('foreach ($file in Get-ChildItem -LiteralPath $root -Recurse -File -Force) {')) 'and it looks at hidden files too, so none gets through unlisted'
Check ($attestJob.Contains("is there and isn't listed") -and $attestJob.Contains("is listed and isn't there") -and $attestJob.Contains("isn't what the list says")) 'every file must be on the list, every one on it must be there, and each must be the same'
$testBuildAttests = @([regex]::Matches($attestJob + $attestX64Job, 'uses: actions/attest-build-provenance@([0-9a-f]{40}) ') | ForEach-Object { $_.Groups[1].Value })
$releaseAttest = [regex]::Match($publishJob, 'uses: actions/attest-build-provenance@([0-9a-f]{40}) ').Groups[1].Value
Check ($testBuildAttests.Count -eq 3 -and $releaseAttest.Length -eq 40 -and @($testBuildAttests | Where-Object { $_ -cne $releaseAttest }).Count -eq 0) 'all three are recorded by the action release.yml uses, pinned to the same commit'

# The 64-bit game's libraries (added 2026-12-18 for the AvP port, AvP issue #471): built with the same script, by the very line every pull request's Game
# build runs too (its own job there, which keeps nothing), in a job of the test build's own that starts only once the build has refused anything that is
# not scanned code on avpx_main, and recorded by a job of their own, so that a 64-bit build that fails never stops the package and the 32-bit libraries
# from being recorded
$x64LibrariesLine = 'run: ./tools/build-and-package.ps1 -Platform x64 -LibrariesOnly -OutFolder "$env:RUNNER_TEMP\libraries-x64"'
Check ($testBuildX64Job.Contains($x64LibrariesLine)) 'the test build builds the 64-bit libraries with the same script, in a job of their own'
Check (-not $testBuildJob.Contains('-LibrariesOnly') -and -not $testBuildJob.Contains('libraries-x64') -and -not $attestJob.Contains('libraries-x64') -and $attestJob -notmatch 'build-x64') 'and neither the package''s build nor its record touches them or waits for them'
Check ($testBuildX64Job -match '(?m)^    needs: build$') 'that job starts only once the build has refused anything but scanned code on avpx_main'
Check (-not $testBuildX64Job.Contains('GH_TOKEN') -and -not $testBuildX64Job.Contains('github.token') -and -not $testBuildX64Job.Contains('secrets.')) 'and it is given no token and no secret'
Check ($testBuildX64Job.Contains("path: `${{ runner.temp }}/libraries-x64/x64-windows`n") -and $attestX64Job.Contains("name: libraries-x64`n          path: libraries-x64`n")) 'it keeps the folder vcpkg put them in, and attest-x64 gets that very artifact'
Check ($attestX64Job -match '(?m)^    needs: build-x64$') 'they are recorded once they are built'
Check ($attestX64Job -match '(?m)^    permissions:\n      contents: read\n      id-token: write( +#[^\n]*)?\n      attestations: write( +#[^\n]*)?\n    steps:') 'by a job that can read, prove which workflow it is, and record, and nothing more'
Check (-not $attestX64Job.Contains('actions/checkout') -and -not $attestX64Job.Contains('./tools/') -and -not $attestX64Job.Contains('vcpkg')) 'which has no copy of the code and builds nothing'
Check-Order $attestX64Job "name: Refuse 64-bit libraries that don't match their list" 'subject-path: libraries-x64/SHA256SUMS.txt' 'and only once it has checked their list'
# The two checks of a list, read without their comments and without the line naming their folders, must be the same, word for word
$listCheckPattern = '(?ms)^        run: \|\n          foreach \(\$folder in [^\n]*\n(.*?)(?=^      - name: )'
$listCheck = [regex]::Match($attestJob, $listCheckPattern).Groups[1].Value
$listCheckX64 = [regex]::Match($attestX64Job, $listCheckPattern).Groups[1].Value
Check ($listCheck.Length -gt 500 -and $listCheck -ceq $listCheckX64 -and $attestX64Job.Contains("foreach (`$folder in 'libraries-x64') {")) 'which is the package''s own check, word for word, on that one folder'
$gameBuildWorkflow = (Get-Content -Raw (Join-Path $repository '.github/workflows/game-build.yml')) -replace "`r", ''
$gameBuildWithoutComments = (($gameBuildWorkflow -split "`n") | Where-Object { $_ -notmatch '^\s*#' }) -join "`n"
# (since 2026-12-22 in the first step of "Build the 64-bit game", which builds the libraries anyway, rather than on a machine of its own: game-build.yml says why)
$gameBuildJob = { param([string]$id) [regex]::Match($gameBuildWithoutComments, "(?ms)^  $([regex]::Escape($id)):\n.*?(?=^  [a-z][a-z0-9-]*:\n|\z)").Value }
$gameBuildX64 = & $gameBuildJob 'build-the-64-bit-game'
Check ($gameBuildWithoutComments -match '(?m)^  pull_request:\n' -and $gameBuildX64.Contains($x64LibrariesLine)) 'every pull request''s Game build runs that very line'
Check ($gameBuildX64.Length -gt 0 -and $gameBuildX64 -notmatch 'path: [^\n]*libraries-x64') 'and keeps nothing of it'
Check-Order $gameBuildX64 "      - name: Build the 64-bit libraries`n        shell: pwsh`n        $x64LibrariesLine`n" '      - name: Build the 64-bit game and make its package' 'first, from source, before the game''s two builds take them from vcpkg''s cache'
# TWO WINDOWS MACHINES, NOT FOUR (2026-12-22): the 32-bit OpenGL program is built at the end of "Build the game", and the 64-bit libraries at the start of "Build the 64-bit game"
# (above), not each on a machine of its own. Their checks by those names are gone with their jobs; a step of theirs that fails fails the job it is in, and none goes on past a failure
$gameBuildMain = & $gameBuildJob 'build-the-game'
Check ((& $gameBuildJob 'build-the-windows-opengl-program').Length -eq 0 -and (& $gameBuildJob 'build-the-64-bit-libraries').Length -eq 0) 'game-build.yml: the OpenGL program and the 64-bit libraries have no job of their own'
Check ($gameBuildWithoutComments -notmatch 'continue-on-error') 'and no step of game-build.yml goes on past its own failure'
Check-Order $gameBuildMain "      - name: Build the game and make its package`n        id: build`n" "      - name: Build the OpenGL program`n        id: opengl-build`n        if: `${{ !cancelled() && steps.build.outcome == 'success' }}`n" '"Build the game" builds the OpenGL program after the game, whenever the game built'
Check ($gameBuildMain.Contains('& $msbuild projects\windows\AvPGL.vcxproj /nologo /v:minimal /m /p:Configuration=Release /p:Platform=Win32 /p:VcpkgManifestInstall=false') -and $gameBuildMain.Contains("      - name: Check what the OpenGL program imports`n        if: `${{ !cancelled() && steps.opengl-build.outcome == 'success' }}`n") -and $gameBuildMain.Contains("if (`$names -notcontains 'opengl32.dll')")) 'and checks what it imports once it built'

# tools/install-build.ps1, which the owner uses to install a test build, asks GitHub to vouch for the list before it believes it
$installScript = (Get-Content -Raw (Join-Path $repository 'tools/install-build.ps1')) -replace "`r", ''
$vouching = 'gh attestation verify $sums -R $repo --cert-identity "https://github.com/$repo/.github/workflows/build.yml@refs/heads/$branch" --source-ref "refs/heads/$branch" --source-digest $run.headSha --deny-self-hosted-runners'
Check ($installScript.Contains("    $vouching`n    if (`$LASTEXITCODE -ne 0) { throw ")) 'install-build.ps1 asks GitHub to vouch for the list: that workflow exactly, on avpx_main, at the commit it downloaded, and stops if it can''t'
Check-Order $installScript $vouching 'foreach ($line in Get-Content -LiteralPath $sums) {' 'before it reads the list'
Check-Order $installScript $vouching 'Copy-Item -LiteralPath' 'and before it copies anything'
Check-Order $installScript "if (`"`$(`$run.headSha)`" -cnotmatch '\A[0-9a-f]{40}\z') { throw" 'gh api "repos/$repo/compare/$($run.headSha)' 'the commit GitHub named is checked before it is used'
Check ($installScript.Contains('foreach ($item in Get-ChildItem -LiteralPath $download -Recurse -File -Force) {')) 'and every file in the download is looked at, hidden ones too'

# -Commit (Secondary's dry run of the weekend, R2-5): the machine checks the build is the commit the owner was told to test
Check ($installScript.Contains("    if (`$Commit -cnotmatch '\A[0-9a-fA-F]{40}\z') { throw ")) 'a commit given to install-build.ps1 must be all 40 hex digits'
Check ($installScript.Contains("if (`$Commit) { `$which += @('--commit', `$Commit) }`n`$found = gh @which`n")) 'GitHub is asked for a build of that commit only'
Check-Order $installScript 'if ($Commit -and $run.headSha -cne $Commit) { throw ' 'gh run download $run.databaseId' 'and the build it names is checked to be of that commit before anything is downloaded'

# An older gh refuses a flag it doesn't know, which would read as something else (Secondary's read of #187, B-2): each flag is looked for
# in gh's own help first
Check ($installScript.Contains("@(`$listHelp, '--commit'), @(`$verifyHelp, '--cert-identity'), @(`$verifyHelp, '--source-ref'), @(`$verifyHelp, '--source-digest'), @(`$verifyHelp, '--deny-self-hosted-runners')") -and
    $installScript.Contains('if (-not $flag[0].Contains($flag[1])) { throw "This gh is too old for the checks.')) 'install-build.ps1 refuses a gh too old to know every flag its checks use'
Check-Order $installScript 'foreach ($flag in @(' '$found = gh @which' 'before it asks GitHub anything'

# --- Every pull request refuses any way a player's game could run Hudson as well, in a check that's already required, so a way in left awake fails
# the pull request that brings it
$testsWorkflow = (Get-Content -Raw (Join-Path $repository '.github/workflows/tests.yml')) -replace "`r", ''
Check ($testsWorkflow -match '(?m)^  pull_request:\n') 'the tests run on every pull request'

# THE REQUIRED UNIT TESTS CHECK, IN PARTS SIDE BY SIDE (added 2026-11-23 by Melanikus (Drake) for the AvP port; the owner: "You obviously need to
# paralelize the tests"). It was one job of about 30 minutes, the longest of every pull request. Now the checks before the tests, the tests in parts,
# and the release checks run side by side, and one job keeps the required name. That job needs all of them and runs even when one failed, because
# GitHub counts a required check that was skipped as passed; it passes only when each of them passed. The checks that refuse a player's game running
# Hudson or playing online but the safe way are one of the jobs it needs, so a way in left awake still fails the pull request that brings it.
function Get-WorkflowJob([string]$text, [string]$id)
{
    [regex]::Match($text, "(?ms)^  $([regex]::Escape($id)):\n.*?(?=^  [a-z][a-z0-9-]*:\n|\z)").Value
}

$unitJob = Get-WorkflowJob $testsWorkflow 'unit-tests'
$unitBuild = Get-WorkflowJob $testsWorkflow 'unit-tests-build'
$unitChecks = $unitBuild   # the checks before the tests are steps of the build job since 2026-12-22 (one compiler install for both)
$unitParts = Get-WorkflowJob $testsWorkflow 'unit-tests-part'
$unitRelease = Get-WorkflowJob $testsWorkflow 'unit-tests-release-checks'
Check ($unitJob -match '(?m)^    name: Unit tests\n') 'the required Unit tests check is one job, by that name'
Check ($unitJob -match '(?m)^    needs: \[proven, unit-tests-build, unit-tests-part, unit-tests-release-checks\]\n') 'and it needs the checks and the build of the tests (one job), every part of the tests and the release checks (and the first job, which says whether the pull request proved this code)'
Check ($unitJob -match '(?m)^    if: always\(\)\n') 'and it runs even when one of them failed (a required check that was skipped would count as passed)'
Check (-not $unitJob.Contains('unit-tests-checks') -and $unitJob.Contains('PARTS: ${{ needs.unit-tests-part.result }}') -and
    $unitJob.Contains('RELEASE: ${{ needs.unit-tests-release-checks.result }}') -and $unitJob.Contains('BUILD: ${{ needs.unit-tests-build.result }}') -and
    $unitJob.Contains('if [ "$BUILD" != "success" ]') -and
    $unitJob.Contains('if [ "$PARTS" != "success" ]') -and $unitJob.Contains('if [ "$RELEASE" != "success" ]')) 'and it fails unless each of them passed'
Check ($unitChecks -match 'shell: pwsh\n\s+run: \./tools/check-hudson-asleep\.ps1\s') 'and its checks refuse any way a player''s game could run Hudson'
Check ($unitChecks -match 'shell: pwsh\n\s+run: \./tools/check-online-play\.ps1\s') 'and any way a player''s game could play online but the safe way'
# The tests are built once, in one job (the compiler and the libraries are installed and built there, once), and the parts only run them (step A of the plan to spend fewer CI minutes, 2026-12-21)
Check ($unitBuild -match '(?m)^    name: Unit tests, the checks and build every test\n' -and $unitBuild -match 'shell: pwsh\n\s+run: \./tests/build\.ps1 -Jobs \(\[Math\]::Min\(8, \[Environment\]::ProcessorCount\)\)\n' -and $unitBuild.Contains('install-msvc-pin.ps1') -and
    $unitBuild.Contains('sums: ${{ steps.keep.outputs.sums }}') -and $unitBuild.Contains('name: unit-test-programs') -and $unitBuild.Contains('retention-days: 1')) 'every test is built once, in one job, which says the sum of the list of its files and keeps them for this run only'
Check ($unitBuild.Contains(('        id: libraries' + "`n" + '        if: ${{ !cancelled() }}' + "`n")) -and $unitBuild.Contains(('        id: build' + "`n" + '        if: ${{ !cancelled() && steps.libraries.outcome == ''success'' }}' + "`n")) -and $unitBuild.Contains('        if: ${{ !cancelled() && steps.build.outcome == ''success'' }}') -and $unitBuild.Contains('        if: ${{ !cancelled() && steps.keep.outcome == ''success'' }}')) 'and a failed check doesn''t keep the libraries from being fetched or the tests from being built (each step after the checks runs unless the run was cancelled, or the step it depends on failed), so a run says whether the tests build whatever the checks said'
Check ($unitBuild.IndexOf('./tools/check-hudson-asleep.ps1') -gt $unitBuild.IndexOf('install-msvc-pin.ps1') -and $unitBuild.IndexOf('./tools/check-hudson-asleep.ps1') -lt $unitBuild.IndexOf('uses: ./.github/actions/fetch-test-libraries') -and $unitBuild.IndexOf('./tests/compile-shaders.ps1') -lt $unitBuild.IndexOf('./tests/build.ps1 -Jobs')) 'the checks before the tests are steps of the build job, after the one compiler is installed and before the libraries are fetched and the tests built (one compiler install for both; they were a job of their own)'
Check ($unitBuild.Contains('VC\Redist\MSVC\$pin\x86') -and $unitBuild.Contains("-Filter 'Microsoft.VC*.CRT'") -and $unitBuild.Contains('Get-MsvcPinVersion (Get-Location)')) 'and it keeps the pinned compiler''s own C++ runtime beside the programs, so a part, which installs no compiler, runs them on that runtime and not on the runner image''s'
Check ($unitParts -match '(?m)^    needs: \[proven, unit-tests-build\]\n' -and $unitParts -match '(?m)^      fail-fast: false\b' -and $unitParts.Contains('PART: ${{ strategy.job-index }}') -and $unitParts.Contains('PARTS: ${{ strategy.job-total }}') -and
    $unitParts.Contains('SUMS: ${{ needs.unit-tests-build.outputs.sums }}') -and $unitParts.Contains('name: unit-test-programs')) 'every part takes those programs, checks each against the sum the build job gave, and runs its own share of the tests, numbered by GitHub, and one part failing stops no other'
Check (-not $unitParts.Contains('install-msvc-pin') -and -not $unitParts.Contains('build.ps1') -and -not $unitParts.Contains('fetch-test-libraries')) 'and a part installs no compiler, builds no library and no test'
Check ($unitRelease -match 'shell: pwsh\n\s+run: \./tests/release-test\.ps1\s') 'and the release checks are tested on their own'

# SKIPPED ON MAIN WHEN THE PULL REQUEST PROVED THE SAME CODE (2026-12-21, tools/ci-proven.sh): a first job on each of the three workflows that have heavy jobs says whether it did, only on a push; the
# heavy Windows jobs skip then, and the required names that are real answers (the two result jobs here) take a skip as a pass ONLY with that proof. Anything else is not a pass.
$provenScript = (Get-Content -Raw (Join-Path $repository 'tools/ci-proven.sh')) -replace "`r", ''
Check ($provenScript.Contains('[ "$(printf ''%s\n'' "$prs" | wc -l)" -eq 1 ]') -and $provenScript.Contains('[ "$state" = "ahead" ] || [ "$state" = "identical" ]') -and $provenScript.Contains('[ "$tree" = "$headTree" ]')) 'the proof wants exactly one merged pull request, the same tree, and the branch as it was held by the pull request''s last commit'
Check ($provenScript.Contains('$3 != "success" || $4 != "github-actions"') -and $provenScript.Contains('$2 != "completed" || ($3 != "success" && $3 != "skipped")')) 'and every check of that commit finished and passed, each named one a success from GitHub Actions'
$gameBuildText = (Get-Content -Raw (Join-Path $repository '.github/workflows/game-build.yml')) -replace "`r", ''
$skipIf = '    if: ${{ !cancelled() && needs.proven.outputs.proven != ''true'' }}'
foreach ($place in @(@{ Name = 'tests.yml'; Text = $testsWorkflow; Words = "'Unit tests' 'Tests under the address sanitizer'" }, @{ Name = 'game-build.yml'; Text = $gameBuildText; Words = "'Build the game' 'Build the 64-bit game'" }))
{
    $first = Get-WorkflowJob $place.Text 'proven'
    Check ($first.Contains('bash tools/ci-proven.sh "$REPOSITORY" "$COMMIT" avpx_main ' + $place.Words) -and $first.Contains('if [ "$EVENT" = "push" ]') -and $first.Contains('GITHUB_STEP_SUMMARY')) "$($place.Name): its first job asks the proof only on a push, names what it lets skip, and writes the answer to the run's summary"
    Check ($first -match '(?m)^    permissions:\n      contents: read\n      pull-requests: read.*\n      checks: read' -and -not $first.Contains('write')) "$($place.Name): and it can only read"
}
Check ((Get-WorkflowJob $testsWorkflow 'sanitizer').Contains($skipIf) -and (Get-WorkflowJob $testsWorkflow 'sanitizer-refusals').Contains($skipIf) -and $unitBuild.Contains($skipIf) -and $unitRelease.Contains($skipIf)) 'tests.yml: the unit tests (the build job and the checks) and the sanitizer skip only when proven, and run when the first job failed or said nothing'
# The parts skip when proven too, and also when the build job didn't succeed: !cancelled() would run them after a failed build, with no programs to run
Check ($unitParts.Contains('    if: ${{ !cancelled() && needs.proven.outputs.proven != ''true'' && needs.unit-tests-build.result == ''success'' }}')) 'tests.yml: a part of the unit tests skips when proven, and when the build job didn''t succeed'
foreach ($id in @('build-the-game', 'build-the-64-bit-game')) { Check ((Get-WorkflowJob $gameBuildText $id).Contains($skipIf)) "game-build.yml: $id skips only when proven" }
# THE LINUX JOBS DON'T WAIT FOR THE WINDOWS ONE (2026-12-22): each makes its pinned sources itself (cmake/linux_pinned_inputs.cmake), needs only the first job, skips
# only when proven, and downloads nothing the Windows job kept; a job of its own makes them once more and compares them with the Windows job's, file by file
foreach ($id in @('build-on-linux', 'build-the-linux-64-bit-package'))
{
    $linuxJob = Get-WorkflowJob $gameBuildText $id
    Check ($linuxJob.Contains("    needs: proven`n") -and $linuxJob.Contains($skipIf) -and -not $linuxJob.Contains('download-artifact') -and $linuxJob.Contains(' -P cmake/linux_pinned_inputs.cmake')) "game-build.yml: $id needs only the first job, skips only when proven, and makes its pinned sources itself"
}
$compareJob = Get-WorkflowJob $gameBuildText 'linux-inputs-are-the-windows-ones'
Check ($compareJob.Contains("    needs: build-the-game`n") -and $compareJob.Contains('          name: pinned-sources') -and $compareJob.Contains('          name: package-licences') -and $compareJob.Contains(' -P cmake/linux_pinned_inputs.cmake') -and $compareJob.Contains('exit "$bad"')) 'game-build.yml: a job of its own makes the Linux inputs again and compares them with the Windows job''s, file by file'
$sanitizerResult = Get-WorkflowJob $testsWorkflow 'sanitizer-result'
# No workflow has a key twice in one mapping (GitHub refuses such a file and runs nothing): tools/check-workflow-keys.js, with its test, run in the release checks on Ubuntu (2026-12-21)
Check ((Get-WorkflowJob $testsWorkflow 'release-checks-on-ubuntu').Contains('          node tools/check-workflow-keys.js') -and (Get-WorkflowJob $testsWorkflow 'release-checks-on-ubuntu').Contains('          node tools/check-workflow-keys-test.js')) 'the release checks on Ubuntu refuse a workflow with a key twice in one mapping, and try each refusal'
# A part of the sanitizer's tests sets Visual Studio up once for all its tests, and the parts are two for each platform, with PARTS saying so (2026-12-21)
$sanitizerJob = Get-WorkflowJob $testsWorkflow 'sanitizer'
Check ($sanitizerJob.Contains('        part: [1, 2]   #') -and $sanitizerJob -match '(?m)^          PARTS: 2$' -and $sanitizerJob.Contains('Enter-VsDevShell -VsInstallPath $visualStudio -SkipAutomaticLocation -DevCmdArguments "-arch=$env:PLATFORM -host_arch=amd64 -no_logo -vcvars_ver=$pin"') -and $sanitizerJob.Contains('-File ./tests/takeouts/sanitize.ps1 $test -Platform $env:PLATFORM')) 'tests.yml: a part of the sanitizer tests (two for each platform) sets Visual Studio up once, and runs each test in a PowerShell of its own'
# THE ONE COMPILER ONLY, in a window that is already set up (2026-12-21): sanitize.ps1's Get-SetUpProblem, taken out of the file and tried with the compiler folder of the pin and of another toolset
# (only the folder's name matters before the rest is looked at: no Visual Studio is needed here)
$sanitizerText = (Get-Content -Raw (Join-Path $repository 'tests/takeouts/sanitize.ps1')) -replace "`r", ''
$setUpFunction = [regex]::Match($sanitizerText, '(?ms)^function Get-SetUpProblem.*?^}$').Value
# THE SANITIZER'S PARTS BUILD THEIR TESTS SIDE BY SIDE AND RUN THEM ONE AFTER THE OTHER (2026-12-21): sanitize.ps1 has -Mode build and -Mode run (both by default), and the part's step builds in phase 1 and runs in phase 2
Check ($sanitizerText.Contains('[ValidateSet(''both'', ''build'', ''run'', IgnoreCase = $false)][string]$Mode = ''both''') -and $sanitizerText.Contains('if ($Mode -ceq ''build'')') -and $sanitizerText.Contains('if ($Mode -ceq ''run'')')) 'sanitize.ps1 can build a test and run it as two steps, and does both when no mode is given'
Check ($sanitizerJob.Contains('''-Platform'', $env:PLATFORM, ''-Mode'', ''build'')') -and $sanitizerJob.Contains('-File ./tests/takeouts/sanitize.ps1 $test -Platform $env:PLATFORM -Mode run') -and $sanitizerJob.Contains('$width = [Math]::Min(4, [Environment]::ProcessorCount)') -and ($sanitizerJob.IndexOf('''-Mode'', ''build'')') -lt $sanitizerJob.IndexOf('-Mode run'))) 'tests.yml: a part of the sanitizer tests builds its tests side by side first (at most four), then runs them one after the other, each in a PowerShell of its own'
Check ($setUpFunction -ne '') 'sanitize.ps1 has the function that says whether this window is set up'
# THE 64-BIT COMPILER IS THE PINNED BUILD TOO (2026-12-21): Get-MsvcPinFolder read the 32-bit compiler and linker only, and the 64-bit game and the sanitizer's 64-bit run are made by Hostx64\x64.
# A stand-in Visual Studio folder with the four programs (empty files) and the build of each said by a stand-in of Get-MsvcToolBuild (the real one reads a program's version): nothing is installed or run.
$pinFolderSaid = & {
    . (Join-Path $repository 'tools/msvc-pin-version.ps1')
    $pinnedBuild = Get-MsvcPinBuild $repository
    $buildOf = @{}
    function Get-MsvcToolBuild([string]$program) { return $buildOf[$program] }
    $fakeVs = Join-Path ([System.IO.Path]::GetTempPath()) ('fake-vs-' + [guid]::NewGuid().ToString('N'))
    $toolsFolder = Join-Path $fakeVs 'VC\Tools\MSVC\14.99.99999\bin'
    $programs = @{ x86cl = 'Hostx64\x86\cl.exe'; x86link = 'Hostx64\x86\link.exe'; x64cl = 'Hostx64\x64\cl.exe'; x64link = 'Hostx64\x64\link.exe' }
    foreach ($relative in $programs.Values) { New-Item -ItemType Directory -Force (Split-Path -Parent (Join-Path $toolsFolder $relative)) | Out-Null; [System.IO.File]::WriteAllText((Join-Path $toolsFolder $relative), '') }
    function Try-Folder([string]$x64Compiler, [string]$onGitHub) {
        foreach ($name in $programs.Keys) { $buildOf[(Join-Path $toolsFolder $programs[$name])] = $pinnedBuild }
        $buildOf[(Join-Path $toolsFolder $programs.x64cl)] = $x64Compiler
        $kept = $env:GITHUB_ACTIONS
        $env:GITHUB_ACTIONS = $onGitHub
        try { $folder = Get-MsvcPinFolder $fakeVs '14.99.99999' 3>$null; @{ Threw = $false; Said = [string]$folder } } catch { @{ Threw = $true; Said = $_.Exception.Message } } finally { $env:GITHUB_ACTIONS = $kept }
    }
    $answer = @{}
    $answer.Whole = Try-Folder $pinnedBuild 'true'
    $answer.Other64OnGitHub = Try-Folder '1' 'true'
    $answer.Other64Here = Try-Folder '1' ''
    Remove-Item -LiteralPath (Join-Path $toolsFolder 'Hostx64\x64') -Recurse -Force
    $answer.NoSixtyFour = Try-Folder $pinnedBuild 'true'
    Remove-Item -LiteralPath $fakeVs -Recurse -Force
    $answer
}
Check (-not $pinFolderSaid.Whole.Threw -and -not $pinFolderSaid.Other64Here.Threw) 'Get-MsvcPinFolder takes a toolset whose 32-bit and 64-bit compilers and linkers are all the pinned build, and on a machine of ours goes on (with a warning) when the 64-bit compiler is another build'
Check ($pinFolderSaid.Other64OnGitHub.Threw -and $pinFolderSaid.Other64OnGitHub.Said.Contains('x64 compiler build 1') -and $pinFolderSaid.Other64OnGitHub.Said.Contains('Microsoft re-serviced the toolset')) 'and on GitHub it stops when only the 64-bit compiler is another build, naming it'
Check (-not $pinFolderSaid.NoSixtyFour.Threw) 'and a folder with no 64-bit programs is read as before (install-msvc-pin.ps1 is the one that asks for them)'
# A RUN TAKES ONLY A FINISHED BUILD (2026-12-21): -Mode run needs the program, the sanitizer's library and build-seconds.txt, which a build writes last, after every check of it.
# sanitize.ps1 -Mode run is started on a folder that has the first two and not the third (no compiler is used: the refusal comes before anything is set up), then on one with all three but no program
$runFolder = Join-Path ([System.IO.Path]::GetTempPath()) ('sanitize-run-' + [guid]::NewGuid().ToString('N'))
$keptRunnerTemp = $env:RUNNER_TEMP
$env:RUNNER_TEMP = $runFolder
$runOut = Join-Path $runFolder 'avp-sanitize\fail_test'
New-Item -ItemType Directory -Path $runOut -Force | Out-Null
foreach ($file in 't.exe', 'clang_rt.asan_dynamic-i386.dll') { [System.IO.File]::WriteAllText((Join-Path $runOut $file), '') }
$powershellProgram = (Get-Process -Id $PID).Path
$unfinishedSaid = (& $powershellProgram -NoProfile -NonInteractive -File (Join-Path $repository 'tests/takeouts/sanitize.ps1') fail_test -Mode run 2>&1 | Out-String)
$unfinishedCode = $LASTEXITCODE
Remove-Item -LiteralPath (Join-Path $runOut 't.exe') -Force
[System.IO.File]::WriteAllText((Join-Path $runOut 'build-seconds.txt'), '1')
$noProgramSaid = (& $powershellProgram -NoProfile -NonInteractive -File (Join-Path $repository 'tests/takeouts/sanitize.ps1') fail_test -Mode run 2>&1 | Out-String)
$noProgramCode = $LASTEXITCODE
$env:RUNNER_TEMP = $keptRunnerTemp
Remove-Item -LiteralPath $runFolder -Recurse -Force
Check ($unfinishedCode -eq 2 -and $unfinishedSaid.Contains('there is no build of fail_test to run: build-seconds.txt isn''t in')) 'sanitize.ps1 -Mode run refuses a folder with a program and the sanitizer''s library but no build-seconds.txt (a build that stopped part way), and gives back 2'
Check ($noProgramCode -eq 2 -and $noProgramSaid.Contains('there is no build of fail_test to run: t.exe isn''t in')) 'and one with no program, and gives back 2'
# A BUILD THAT FAILS DOES NOT STOP THE PART (2026-12-21): its test is named and its run is skipped, and the other builds finish, so a run shows every test that needs work.
# The step's own function Complete-Build is taken out of tests.yml and tried on a build that failed and on one that passed (a stand-in for each process; nothing is built or killed).
$completeBuild = [regex]::Match($sanitizerJob, '(?ms)^ {10}function Complete-Build.*?^ {10}\}\n').Value
$buildsSaid = & {
    $notPassed = [System.Collections.Generic.List[string]]::new()
    $didNotBuild = [System.Collections.Generic.HashSet[string]]::new()
    $standIn = { param($test, $exitCode) $process = [pscustomobject]@{ ExitCode = $exitCode; HasExited = $false; Killed = $false }; Add-Member -InputObject $process -MemberType ScriptMethod -Name WaitForExit -Value { } ; Add-Member -InputObject $process -MemberType ScriptMethod -Name Kill -Value { param($tree) $this.Killed = $true }; @{ Test = $test; Log = (Join-Path ([System.IO.Path]::GetTempPath()) 'no-such-build-log.txt'); Process = $process } }
    $answer = @{ Stopped = $false }
    if ($completeBuild -ne '')
    {
        Invoke-Expression $completeBuild
        $bad = & $standIn 'bad_test' 1
        $other = & $standIn 'other_test' 0
        $good = & $standIn 'good_test' 0
        try { Complete-Build $bad @($other.Process) | Out-Null; Complete-Build $good @() | Out-Null } catch { $answer.Stopped = $true }
        $answer.NotPassed = @($notPassed)
        $answer.DidNotBuild = @($didNotBuild)
        $answer.OtherKilled = $other.Process.Killed
    }
    $answer
}
Check ($completeBuild -ne '' -and -not $buildsSaid.Stopped -and @($buildsSaid.NotPassed).Count -eq 1 -and $buildsSaid.NotPassed[0].StartsWith('bad_test (') -and @($buildsSaid.DidNotBuild) -ceq 'bad_test' -and -not $buildsSaid.OtherKilled) 'a build that fails is named in the list of tests that did not pass and in the list of tests that did not build, and neither stops the part nor stops another build; one that builds is in neither'
Check ($sanitizerJob.Contains('if ($didNotBuild.Contains($test)) { continue }') -and -not $sanitizerJob.Contains('the part stops here') -and -not $sanitizerJob.Contains('.Kill($true)') -and $sanitizerJob.Contains('Every test of the part is built, and every test that built is run, even after one fails')) 'and the runs skip a test that did not build, and the step says what it does (it no longer stops at the first build that fails)'
# A TEST BUILT BY A PART DOES NOT INSTALL THE COMPILER AGAIN (2026-12-21): the workflow's step before the part's tests installs it once; sanitize.ps1 -Mode build only reads it, and Get-MsvcPinFolder stops it, saying why, if it isn't there
$installCall = '& (Join-Path $repository ''tools/install-msvc-pin.ps1'')'
Check ($sanitizerText.Contains('$installsHere = ($env:GITHUB_ACTIONS -eq ''true'') -and ($Mode -cne ''build'')') -and ([regex]::Matches($sanitizerText, [regex]::Escape($installCall))).Count -eq 1 -and $sanitizerText -match ('(?s)if \(\$installsHere\)\s*\{\s*' + [regex]::Escape($installCall)) -and $sanitizerText.IndexOf($installCall) -lt $sanitizerText.IndexOf('Get-MsvcPinFolder $visualStudio $msvcPin')) 'sanitize.ps1 -Mode build does not run the compiler installer again for each test: its one call is behind $installsHere, and the pinned compiler is still looked for after it'
Check ($sanitizerText.Contains('Add-Lap ''looking for Visual Studio (vswhere)''') -and $sanitizerText.Contains('the pinned compiler: reading it') -and $sanitizerText.Contains('the pinned compiler: installing it again, and reading it')) 'and its stage lines split the lookup in two: vswhere, and the pinned compiler'
$noPinHere = Join-Path ([System.IO.Path]::GetTempPath()) ('no-pin-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $noPinHere | Out-Null
$noPinSaid = try { & { . (Join-Path $repository 'tools/msvc-pin-version.ps1'); Get-MsvcPinFolder $noPinHere '14.99.99999' } } catch { $_.Exception.Message }
Remove-Item -LiteralPath $noPinHere -Recurse -Force
Check ([string]$noPinSaid -like 'MSVC 14.99.99999, the one this project builds with*is not installed in*tools/install-msvc-pin.ps1 installs it.') 'Get-MsvcPinFolder, which every test still runs, stops and says so when the pinned compiler is not installed'
if ($setUpFunction -ne '')
{
    Invoke-Expression $setUpFunction
    $Platform = 'x86'; $msvcPin = '14.51.36231'; $someStudio = 'C:\Made Up\Visual Studio'
    $savedTools = $env:VCToolsInstallDir
    $env:VCToolsInstallDir = "$someStudio\VC\Tools\MSVC\14.52.37025\"
    $problem = Get-SetUpProblem $someStudio
    Check ($problem -clike 'the compiler is 14.52.37025, and this project builds with 14.51.36231 only*') 'a window set up with another toolset than the pin is not taken as set up, and it says which'
    $env:VCToolsInstallDir = "$someStudio\VC\Tools\MSVC\14.51.36231\"
    $problem = Get-SetUpProblem $someStudio
    Check ($problem -cnotlike 'the compiler is*' -and $problem -ne '') 'and the pin passes that condition (it goes on to look for the compiler itself, which a made-up folder has not)'
    $env:VCToolsInstallDir = $savedTools
}
Check ((Get-Content -Raw (Join-Path $repository 'tests/build.ps1')) -replace "`r", '' -match '(?m)^param\(.*\[int\]\$Jobs = 1\)$') 'tests/build.ps1 can compile the tests side by side (-Jobs), one at a time by default'
Check ($unitJob.Contains('if [ "$PROVEN" = "true" ] && [ "$BUILD" = "skipped" ] && [ "$PARTS" = "skipped" ] && [ "$RELEASE" = "skipped" ]') -and $sanitizerResult.Contains('if [ "$PROVEN" = "true" ] && [ "$PARTS" = "skipped" ] && [ "$REFUSALS" = "skipped" ]')) 'the two result jobs take skipped as a pass only with the proof, and all of them skipped'
# What each result job DOES with each answer is tried by tools/result-jobs-test.sh in the release checks on Ubuntu (the scripts are taken out of tests.yml and run)
Check ((Get-WorkflowJob $testsWorkflow 'release-checks-on-ubuntu').Contains('run: bash tools/result-jobs-test.sh')) 'and the release checks on Ubuntu run each of the two result jobs against each answer they can be given'
# A SCAN IS NEVER PROVEN BY A PULL REQUEST (2026-12-21): its verdict depends on when it ran. snyk.yml has no first job, and check-release.ps1 refuses a skipped "Snyk on the vcpkg libraries" proof or no proof
Check (-not $snykWorkflow.Contains('proven') -and $checkScript.Contains("$check -cne 'Snyk on the vcpkg libraries'")) 'the library scan is never skipped by a proof, and a skipped answer of it is a refusal'
Check ($checkScript.Contains('& bash (Join-Path $Repository ''tools/ci-proven.sh'') $repositoryName $commit avpx_main $check') -and $checkScript.Contains('-cne "$check=skipped"') -and $checkScript.Contains('and nothing proves it ran on this code')) 'check-release.ps1: an answer that is skipped is a pass only with the same proof, and its log says where the answer came from; any other answer is a refusal as before'

# --- Outside the automatic checks, each copy of the repository builds its tests into a folder of its own. tests/build.ps1 empties its output
# folder first, and copies of the repository side by side would share the folder next to them, so one copy's build emptied another's tests,
# take-out copies and sanitizer builds while they ran (2026-11-04, 2026-11-21). Added 2026-11-21 by Melanikus for the AvP port.
$testBuild = (Get-Content -Raw (Join-Path $repository 'tests/build.ps1')) -replace "`r", ''
Check ($testBuild.Contains('$outputDir  = if ($env:RUNNER_TEMP) { Join-Path $env:RUNNER_TEMP "avp-tests$folderSuffix" }')) 'in the automatic checks, tests/build.ps1 builds into the runner''s own folder'
Check ($testBuild.Contains('else { Join-Path (Split-Path -Parent $repository) "AvP-test-out\tests$folderSuffix\$(Split-Path -Leaf $repository)" }')) 'and outside them, into a folder of this copy of the repository''s own'
# The 64-bit tests (-Platform x64) build into a folder of their own, avp-tests-x64 and tests-x64, so a 32-bit build, which empties its folder first,
# never empties a 64-bit one, nor the other way round (added 2026-12-21 for the AvP port)
Check ($testBuild.Contains('$folderSuffix = if ($Platform -ceq ''x64'') { ''-x64'' } else { '''' }')) 'and the 64-bit tests build into a folder of their own, the 32-bit one''s name with -x64 after it, and the 32-bit tests into the folder they always had'

# A part of the tests (above) is shared out as the sanitizer job shares them: in name order, compared letter by letter, round again; so every test is
# in exactly one part. A part's number that makes no sense is refused, never read as "every test" or "none"
Check ($testBuild.Contains('[Array]::Sort($names, [StringComparer]::Ordinal)') -and $testBuild.Contains('for ($i = $Part; $i -lt $names.Count; $i += $Parts) { $names[$i] }')) 'tests/build.ps1 shares the tests out between parts in name order, round again, as the sanitizer job does'
Check ($testBuild.Contains('if ($Parts -lt 0 -or ($Parts -eq 0 -and $Part -ne 0) -or ($Parts -gt 0 -and ($Part -lt 0 -or $Part -ge $Parts -or $Only)))')) 'and refuses a part that makes no sense'
Check ($testBuild.Contains('if (Test-Path -LiteralPath $outputDir) { Remove-Item -LiteralPath $outputDir -Recurse -Force }')) 'and it empties only that folder, its name read letter for letter'

# The same for every other local test output: the take-out runner's copies, its refusal check's folder, the sanitizer's builds, and the stock
# and rimpng builds each go in a folder of this copy of the repository's own, and each is emptied by its name read letter for letter
$takeoutRunner = (Get-Content -Raw (Join-Path $repository 'tests/takeouts/run.ps1')) -replace "`r", ''
Check ($takeoutRunner.Contains('else { Join-Path (Split-Path -Parent $repository) "AvP-test-out\takeouts\$(Split-Path -Leaf $repository)" }')) 'outside the automatic checks, the take-out runner copies the code into a folder of this copy''s own'
Check ($takeoutRunner.Contains('if (Test-Path -LiteralPath (Join-Path $base $Test)) { Remove-Item -LiteralPath (Join-Path $base $Test) -Recurse -Force }')) 'and empties only its own list''s folder there, its name read letter for letter'
Check ($takeoutRunner.Contains('else { Join-Path $outside "AvP-test-out\takeouts-refusals\$(Split-Path -Leaf $copy)" }')) 'and its refusal check works in a folder of this copy''s own'
$sanitizer = (Get-Content -Raw (Join-Path $repository 'tests/takeouts/sanitize.ps1')) -replace "`r", ''
Check ($sanitizer.Contains('else { Join-Path (Split-Path -Parent $repository) "AvP-test-out\sanitize\$(Split-Path -Leaf $repository)" }')) 'outside the automatic checks, the sanitizer builds into a folder of this copy''s own'
foreach ($tool in @('tests/stock/build.ps1', 'tools/rimpng/build.ps1')) {
    $toolBuild = (Get-Content -Raw (Join-Path $repository $tool)) -replace "`r", ''
    $kind = Split-Path -Leaf (Split-Path -Parent $tool)
    Check ($toolBuild.Contains("`$out = Join-Path (Split-Path -Parent `$repository) `"AvP-test-out\$kind\`$(Split-Path -Leaf `$repository)`"")) "$tool builds into a folder of this copy's own"
    Check ($toolBuild.Contains('if (Test-Path -LiteralPath $out) { Remove-Item -LiteralPath $out -Recurse -Force }')) 'and empties only that folder, its name read letter for letter'
}

# --- Pull requests try the release's own checks on the machine the release runs them on
$ubuntuJob = [regex]::Match($testsWorkflow, '(?ms)^  release-checks-on-ubuntu:\n.*\z').Value
$releaseMachine = [regex]::Match($checkJob, '(?m)^    runs-on: (\S+)').Groups[1].Value
$ubuntuMachine = [regex]::Match($ubuntuJob, '(?m)^    runs-on: (\S+)').Groups[1].Value
$ubuntuName = [regex]::Match($ubuntuJob, '(?m)^    name: (.+)$').Groups[1].Value.Trim()
Check ($releaseMachine.Length -gt 0 -and $ubuntuMachine -ceq $releaseMachine) 'pull requests try the checks on the machine the release uses'
Check ($ubuntuJob -match 'shell: pwsh\n\s+run: \./tools/check-hudson-asleep\.ps1\s') 'and refuse any way a player''s game could run Hudson there, with the same PowerShell'
Check ($ubuntuJob -match 'shell: pwsh\n\s+run: \./tools/check-online-play\.ps1\s') 'and refuse any way a player''s game could play online but the safe way there, with the same PowerShell'
Check ($ubuntuJob -match 'shell: pwsh\n\s+run: \./tests/release-test\.ps1 -OnlyNewFunctions\s') 'and try the new-function rows there'
Check ($ubuntuJob -match '(?m)^          fetch-depth: 0\b') 'with the history, so the real code gets read as well'
Check ($ubuntuJob.Contains('persist-credentials: false')) 'leaving no token behind'
Check ($ubuntuName.Length -gt 0 -and $listInCheck.Contains("'$ubuntuName'")) 'and a release asks for that check like the others'

Clear-Work
Remove-Item -Recurse -Force -LiteralPath $work

Write-Host "$script:passes passed, $script:failures failed"

if ($script:failures -gt 0)
{
    exit 1
}

# Said outright: the last script this ran was meant to be refused, and GitHub ends a step by exiting with what the last program left behind.
exit 0
