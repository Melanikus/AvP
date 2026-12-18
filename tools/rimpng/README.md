# rimpng: making hand-made maps for the game

This tool copies the game's pictures out as PNGs, so you can paint or generate maps from them, and turns your finished maps into files the game can read. It only reads what you tell it to, and writes only where you tell it to. Give it copies of the game's files, not the game's own folder.

## Building it

You need Visual Studio with the C++ tools, and nothing else. In PowerShell, from anywhere:

    tools/rimpng/build.ps1

The program lands in `AvP-test-out\rimpng\<this copy's folder name>` next to the repository, a folder of this copy of the repository's own. `tests/rimpng_test.cpp` builds the same code in the automatic checks, so it can't quietly stop building.

## Using it

**Copy the pictures out of the game's fastfiles.** Point it at a folder of copied `.ffl` files:

    rimpng extract <folder of copied .ffl files> <folder for the pictures>

**Turn pictures into PNGs,** one or a whole folder:

    rimpng topng <picture.rim> <picture.png>
    rimpng topng <folder of pictures> <folder for the PNGs>

**Turn a finished map into a file for the game:**

    rimpng tomap <map.png> <name_Normal.rim> [--flip-green] [--flip-both] [--side N]
    rimpng tomap <depth.png> <name_Depth.rim>

It tells you what's wrong if it can't use a file, and it won't write a map the game would refuse.

**Turn a picture into a planet's or a moon's picture** (see below):

    rimpng toplanet <picture.png> <name.dds> [--width N]

**Turn a picture into the sky's cloud picture** (grey on black, square; its edges are joined so it tiles without a seam; 128 x 128 unless asked, and AvPx's own is 256; see sky_maker.h). The game draws it from graphics/AvPx/sky/clouds.rim:

    rimpng tosky <picture.png> <clouds.rim> [--side N]

## What the game reads, and where

Put the map beside the picture it belongs to, with the ending added to its name, loose in the game's folder:

| Picture | Relief map | Depth map |
|---|---|---|
| `graphics/Envrnmts/Derelict/Hive01.rim` | `graphics/Envrnmts/Derelict/Hive01_Normal.rim` | `graphics/Envrnmts/Derelict/Hive01_Depth.rim` |

A picture can have either, both or neither, and each is read on its own. A film has neither, because it changes while it plays.

Both are read while a level loads. They're only read at all if the level is loaded with a lighting that draws maps, or with `-dev`.

**The relief map** says which way each pixel of the surface leans. Red leans to the right of the picture, green to the bottom (the way tools call "DirectX", or "Y-"), and blue faces straight out. A flat pixel is 128, 128, 255. If your image's green means "up" (the way tools call "OpenGL"), use `--flip-green`. `--flip-both` turns every slope round.

**The depth map** says how deep each pixel is. White is the level of the polygon, and black is as deep as the surface goes. It should be grey: the game averages red, green and blue.

`tomap` can also write `name_Normal.dds`, which takes a quarter of the memory, but **the game doesn't read a `.dds` yet**. It notices a `name_Depth.dds` and says so in the log, and doesn't read that either.

## Making a depth map that looks right

The polygon is the top of the carving. Everything sinks in from it and nothing rises above it, so a wall's outline never changes. That means:

- **Make the highest part of the picture white.** Anything darker sits below the wall's surface, so a depth map that's mostly dark makes the whole wall look further back.
- **Make the left and right edges match, and the top and bottom,** where the picture repeats along a wall. A frame or a step at an edge shows at every join, as a real step in the wall.
- **How deep it really is depends on the wall.** The depth is a fraction of the picture's width, so the same map is deeper on a wall where the picture is spread further. In Derelict one picture covers from about 3.6 to 13.7 metres of wall.
- **Decals and shadow edges stay on the flat polygon,** and so do objects standing against the wall. They don't follow the carving.

With `-dev`, these console commands change what you see straight away, at the same spot, with no restart. The tag on the screen shows them. They're for judging a map, and they aren't saved.

- `RELIEFFLIP` swaps which of black and white is the polygon's level.
- `TILTFLIP` swaps bumps and dents in the relief map.
- `RELIEFDEPTH 0.03` sets how deep the deepest part is, as a fraction of the picture's width, from 0 to 0.2. It starts at 0.06.

Look along a wall at a slant: the carving shows least when you look straight at it.

## The rules

- A map is square, a power of two, from 4 to 2048 a side. `--side N` makes one that size. It needn't be the size of its picture.
- A file can be up to 32 MB.
- The most a level's maps can do: try 2,048 files, and spend three times the limit below on reading and unpacking them. A map that's used and a map that's refused cost the same. After that no more are read until the next level.
- All the maps kept can come to 256 MB in all, counting smaller copies, at 4 bytes a pixel. A 1024 x 1024 map takes about 5.6 MB.
- A `.rim` picture has its own limits, which are separate: 8192 on a side and 2048 x 2048 in all, and 256 MB for all the pictures a level opens.

If the game doesn't use a map, `avp_log.txt` says why, in a line that starts `texture relief:`. The log is overwritten every time the game starts, so copy it first.

## A planet's or a moon's picture

A level's star system can give each planet and moon a picture name. The game looks for that body's picture as `graphics/AvPx/planets/<name>.dds`, loose in the game's folder, and nowhere else.

**The game wraps the picture round the body's ball,** as the level editor's Sky Map does, and lights it as a ball: the side facing its star lit, the other dark, the rim dimmer. So the picture is a map of the whole body: longitude across, from 180 degrees west at the left edge round to 180 east at the right, where the two edges meet, and latitude down, the north pole along the top and the south pole along the bottom. A map of a whole world is laid out that way, and it is twice as wide as it is high. The game turns it with the body's day, round its spin axis.

- The name is 1 to 31 of a-z, 0-9 and -, and the file is the name with `.dds` after it, such as `rust-moon.dds`. `toplanet` won't write a file named anything else, because the game would never look for it. Windows' device names (`con`, `nul`, `com1` and so on) can't be names.
- The picture is twice as wide as high, a power of two across, from 4 x 2 to 2048 x 1024. `--width N` makes one N across and N/2 down from any picture, shrinking or stretching it.
- It's written as DXT5 with all its smaller copies, which is what the game reads: about 2.8 MB at 2048 x 1024. `toplanet` reads what it made back with the game's own check, every pixel of every copy, and says how far packing moved any colour of the full-size copy. The smaller copies are seen only from far off, and DXT5 can move their colours further: a block of 4 x 4 in them covers more of the picture than its two colours can follow.
- The PNG can be up to 8192 on a side, at 8 or 16 bits a colour, red, green and blue, with or without alpha, or with a colour list. Alpha isn't used.
- A level looks for 16 planet pictures at most, which is as many bodies as a star system can have, and reads none longer than 2,796,368 bytes. Each one is looked for once a level.

If the game doesn't use a planet's picture, `avp_log.txt` says why, in a line that starts `planet pictures:`, and the body is drawn in its one colour.

## How far this has been tested

The checks on a file are the game's own, in `avpx/engine/files/relief_map_file.h`, and `tests/relief_map_file_test.cpp` and `tests/texture_relief_test.cpp` try to break them. Whether a map looks right on a wall is something only the game can show.

A planet's picture has its checks in `avpx/game/weather-water/planet_picture_file.h`, and `tests/planet_picture_test.cpp` tries to break them and the game's reader. The PNG reader has `tests/png_read_test.cpp`: a file for every reason it refuses one, and thousands of damaged ones.
