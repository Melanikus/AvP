# tools/compare: did the game do the same thing?

Two small programs for node (no libraries, no install). Each takes two sets of what a run left behind and says, in numbers, whether they
are the same. They are for the steps that move the game from one operating system or one graphics library to another: a step that
should change nothing has to read **zero**, and a step that changes something has to say **what and where**.

| Program | Compares | Made by |
|---|---|---|
| `sim-compare.js` | the simulation: the checksum lines two runs wrote to their logs | `-dev -renderheadless -renderfixedtime -simchecksum=30` |
| `picture-compare.js` | the renderer: the screens two runs saved | `-dev -renderfixedtime -renderscreenat=N` (or `-renderscreenevery=N`) |

Both read only. They write only into the folder named with `--out`. Their words and numbers follow the game's own compare
(`3dc/render_compare.cpp`) so that a line from either can be put beside a line from the game.

## The simulation: `sim-compare.js`

    node tools/compare/sim-compare.js <A> <B> [--out <folder>] [--until <frame>] [--pick only|newest] [--levels-file <file>]
                                             [--has <text>] [--lacks <text>] [--a-has <text>] [--a-lacks <text>]
                                             [--b-has <text>] [--b-lacks <text>] [--require-control] [--no-self-check]

A side is a log file, a run's folder (it holds `avp_log.txt`), or a folder of runs (sub-folders that hold an `avp_log.txt`, and
`*.log` files). Runs are lined up **by level**, then by frame. Per level it says one of:

| Result | Means |
|---|---|
| `SAME` | every line both runs have is the same, and neither lacks a line the other has |
| `DIFFERENT` | some line differs: how many, the **first frame**, and which parts differ there (`positions`, `health`, `behaviour`, `random`, `blocks`) |
| `INCOMPLETE` | what both have is the same, but one run stopped early or skipped lines: not a pass |
| `ONLY-IN-A`, `ONLY-IN-B`, `MISSING` | the level is in one side only, or in neither though `--levels-file` lists it |
| `NO-CHECKSUMS`, `NO-COMMON-FRAMES` | nothing to compare on: never a pass |
| `AMBIGUOUS` | a side has several runs of the level; `--pick newest`, or `--has`/`--lacks` (matched against `exe=` and `arguments=` in the run's `run.txt`), chooses |
| `INVALID` | a log that can't be trusted: a frame twice with different sums, or a line whose `all` isn't what its four parts give |

Then the totals, and one `RESULT:` line. Exit code: `0` only if every level is `SAME`; `1` otherwise; `2` if nothing could be compared
or a side couldn't be read.

**The control.** A comparer that says "same" has shown nothing until it has shown it can say "different". The game's `-simnudge=F`
moves one creature 1 mm at frame F. Compare a plain run with a nudged one: the tool expects `DIFFERENT` with the first frame at F or
after, and says `CONTROL SEEN`. `CONTROL NOT SEEN` and `CONTROL MUDDLED` fail the comparison. `--require-control` also fails a
comparison with no control in it. Without one, the report says so.

## The renderer: `picture-compare.js`

    node tools/compare/picture-compare.js <A> <B> [--route-a <name>] [--route-b <name>] [--out <folder>] [--expect zero|report]

A set is a PNG file, or a folder of `render-screen-f<N>-<route>.png` (or a save folder that has a `pictures` folder). Screens are matched
by frame number; `--route-a old --route-b seam` takes one route from each side, which is how one folder can be both sets. Per screen:

    render compare: frame 120, screen (old vs seam): 12 of 921600 pixels differ, largest difference 17, box x 10-200 y 30-400; pixels drawn: old 1500000, seam 1500012
      how far: 1-2: 3, 3-8: 4, 9-32: 5, 33-128: 0, 129-255: 0; average difference over the whole picture 0.0012 of 255
      difference picture: <out>/render-compare-f120-screen-difference.png

A pixel differs if any of red, green or blue differs (alpha means nothing). In the difference picture a pixel that is the same is the first
picture's at a quarter of its brightness, a pixel that differs is **red**, or **yellow** when it differs by 8 or less in every colour.

It judges nothing. `--expect zero` (the default) exits `0` only if every screen is the same, pixel for pixel: that is what a Direct3D 9
to Direct3D 9 move has to read. `--expect report` exits `0` whenever it could compare: for Direct3D 9 against OpenGL the deviation is the
answer, and the numbers say what it is.

## Windows and Linux

Either program reads a run from either side. From Windows, a Linux run is `\\wsl.localhost\<distribution>\home\...`; from Linux, a
Windows run is `/mnt/c/...`. A log made on Windows (line ends `\r\n`) and one made on Linux (`\n`) read alike.

## What they refuse

A run from another machine is not trusted. Names are read only if they are made of letters, digits, space and `. _ - ( ) + , ' ~ $ @ # = &`
(no `:` stream, no `*`, no device name, no link). A log is read in blocks and a line over 64 KiB is skipped; a log over 1 GiB isn't read.
A picture has to be a whole 8-bit RGB or RGBA PNG without interlacing, with every chunk's checksum right, no more than 16384 pixels on a
side or 40 million in all, and exactly as much picture data as its header says. A refusal is always exit `2` and says why. It is never
read as "no difference".

## Trying them

    node tests/compare/sim-compare-test.js
    node tests/compare/picture-compare-test.js

Each makes its own logs and pictures in a folder under the machine's temporary folder, runs the tool as a program, and checks the exact
words and numbers it says: a deliberate change of one pixel, or of one part of one frame, has to show up where it was made.
