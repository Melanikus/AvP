# rif_mutate and rif_load: levels broken on purpose, and the game's own code reading them (#229)

A custom map can come from anyone, so the game has to read a damaged or hostile level file safely (AvP Tao 3). These two tools try it:

- **rif_mutate** makes broken copies of a level, each with one thing wrong and named by what. `rif_mutate.h` says how.
- **rif_load** reads each copy with the game's own code, built with the address sanitizer. It runs the Custom maps page's read (the list,
  the size and sum, the picture) and the game's loader (`File_Chunk`). It writes one verdict a copy: accepted, refused, stopped or timeout,
  and whether the sanitizer reported anything.

The other half of #229 plays the copies in the game itself, for the level's set-up, through Hudson's `custommap=` (Frost's part). The
owner chose this pair on 2026-11-27 ("Unit-level sanitizer + plain game"), because no sanitizer build of the whole game starts on his PC
since 2026-11-11.

## Building them

From the repository's root, in a Visual Studio x86 command prompt (32-bit, as the game is):

    cl /nologo @tools\rif_mutate\rif_mutate.args /Fe:<a folder>\rif_mutate.exe /Fo:<a folder>\
    cl /nologo @tools\rif_mutate\rif_load.args   /Fe:<a folder>\rif_load.exe   /Fo:<a folder>\

`tests/rif_mutate_test.cpp` builds rif_mutate's header in the automatic tests.

## Using them

    rif_mutate <a level .rif> <a folder for the copies> [<seed number> [<numbers tried in each kind of chunk>]]
    rif_load <that folder> <a verdict file>

rif_mutate writes the copies and `rif_mutate_list.txt`, one line a copy, separated by tabs: the copy's name, the seed level, the family,
and the change in plain words. The families are size, drop, double, swap, move, number, string and package.

rif_load needs the sanitizer's runtime on PATH: the pinned MSVC's `bin\Hostx64\x86` folder. It reads each copy in a process of its own,
one at a time, for at most 60 seconds each. It writes two files:

- **the verdict file:** the name, the verdict, the loader's own words, and clean or report;
- **`<verdict file>.full.tsv`:** the same with the seed, the family, the change and the menu's read.

A copy with a sanitizer report, a crash or a timeout gets its whole output kept beside the verdicts. Each of those is a bug: it gets a
check in the game, a test and a row, as #229 says.

## Only copies of our own

Feed these only copies of the game's own levels, or maps their makers allow. Keep the copies out of the game's own folders: Frost's queue
copies the ones it plays into a test game's `avp_rifs\Custom`.
