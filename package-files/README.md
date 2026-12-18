# Our game files

The pictures, models and sounds the game needs that aren't part of the player's own copy of Aliens versus Predator. They're laid
out here the way the game folder wants them, so a tester pastes the package into their game folder and each lands where the game
looks for it. Written 2026-11-07 by Melanikus for the AvP port.

**What goes in the package is exactly what `SHA256SUMS.txt` lists,** each with its SHA-256. `tools/build-and-package.ps1` checks
every file against its line before copying it in, and refuses a file here that isn't listed. `tools/check-release-package.ps1`
refuses a package that hasn't got every listed file, byte for byte, and a commit whose folder doesn't hold exactly its list, or holds a
link. So a file can't change without its line changing too, and that line shows in the pull request that changes it. `.gitattributes` stops git changing a line ending in any of them.

**None of them replaces a file of the player's own game.** The player's `avp_huds\marwep.rif` stays theirs: without
`MelPyth_MarWep.rif`, the guns it holds come from that file instead.

## Where they came from

They're from **MelPyth M5**, by Melanikus and **Astro_Muppet** (Mupp), who was its coder. Every RIF and 3D model in M5 was made by hand
by Melanikus in 3ds Max R3, as its modeller and animator.

**Melanikus's files, unchanged** (their hashes match the M5 files Melanikus gave us):

- `avp_huds/MelPyth_MarHUD.RIF`, `avp_huds/Staff_Hud.RIF`, `avp_huds/StaffPickup.RIF`
- 15 pictures in `graphics/MelPyth/HUDs/Marine/`. `SYMBOLS.RIM` is in capitals, as the game asks for it.

**Ours, made from Melanikus's files** by the tools on the co-op branch:

- `avp_huds/MelPyth_MarWep.rif`: the pulse rifle with its counter, the cudgel and the pistols.
- `avp_huds/ShotgunPickup.rif`: Melanikus's file, without `girl.rim` and its 6 polygons, by Melanikus's ruling.
- `MelPyth/fastfile/common.ffl`: only the 4 new sounds from M5. The game's own sounds come from the player's copy.

**Made here from plain sums**, with nothing recorded or taken from anywhere else:

- `sound/echo_click.wav`: the Alien's click in the echo sense (`avpx/game/player/echo_sense.h`), made by `node tools/echo_click.js`,
  the same bytes every time (its SHA-256 is its line in `SHA256SUMS.txt`). It's the one sound file the package checks take, by that
  exact name. Added 2026-12-03 for the AvP port.

## How they were checked

Every file here is read by the game as data from outside the code, so each went through the game's own loaders before it came in:

- The 5 model files through the real level loader (`stock_load_test`), plain and with the address sanitizer: all 5 load
  (58,889 chunks). Ten damaged copies of `MelPyth_MarWep.rif` were all refused first, with no crash and nothing from the sanitizer.
- `common.ffl` through the game's real sound loading (`LoadNewWeaponSounds` and `ExtractWavFile`): all 4 sounds load, and four
  damaged copies were refused with the right reasons.
- The 15 pictures are byte for byte the ones that passed the same loader.
- `sound/echo_click.wav` through the game's real sound loading for a level's own sound files (`GetSound`, whose WAV reader checks every
  size before it's used, `wav_chunks.h`): it loads and plays as the Alien's click in the echo-sense builds tried on 2026-12-03. No
  damaged copies were tried: it's made by our own script, and the reader is the one every level's sounds go through.

Not covered by those: the loaders don't build the models' moving parts, and nothing has been seen in the game from this folder yet.

## The planets' and moons' pictures, and the sky's clouds

Added 2026-12-14 for the AvP port. About 7.4 MB in all.

- `graphics/AvPx/planets/`: the 42 pictures a planet or a moon of a level's star system can wear. Each is 512 x 256, DXT5, and
  wraps once round its ball. The game's own list of them is `kShippedNames` in `avpx/game/weather-water/star_picture_nearest.h`: a level only picks one
  of those names, and never gives a path.
- `graphics/AvPx/sky/clouds.rim`: the sky's cloud picture, 256 x 256, grey on black. AvPx draws it instead of the game's own
  `cloudy.RIM`, which is Rebellion's and can't be shipped.

**Where they came from.** Planet and cloud pictures: made with Meshy AI (meshy.ai, its nano-banana-2 model) for AvPx, from words
alone: no picture of Rebellion's, or of anyone else's, was sent to it. Then our tools made each into what the game reads (below).

| Files | Made | What was asked for |
|---|---|---|
| `p1.dds` | 2026-12-12 | Melanikus's own picture from Meshy's website, from his own words: an invented ocean world |
| `p2.dds` to `p5.dds` | 2026-12-12 | Ours: a desert world as Mars, a frozen Earth, a gas giant as Jupiter, an ice giant as Neptune |
| `m1.dds` to `m4.dds` | 2026-12-12 | Ours: moons as our Moon, Europa, Io and Ganymede |
| `ice-volcanic`, `methane-oceans`, `iron-moon`, `streaked-ice`, each `-1` to `-4` | 2026-12-14 | Ours: four kinds of world |
| `sulphur-venus`, `eyeball-world`, `carbon-tar`, each `-1` to `-4`, and `salt-flats-1` to `-3` | 2026-12-14 | Ours: four more kinds. The eyeball worlds are turned so the middle of the charred half is the picture's middle column |
| `c1.dds`, `c4.dds` | 2026-12-14 | Ours: how cloudy each place is, grey on black (c1 thick overcast, c4 wispy). Every air in the game wears c1 |
| `sky/clouds.rim` | 2026-12-14 | Ours: a tile of wispy clouds, grey on black. Melanikus picked it from eight |

**Our tools.** A script of ours joined each Meshy picture's left and right edges, so the wrap has no seam, and scaled it to twice as
wide as high. Then `tools/rimpng` made what the game reads, and read it back through the game's own reader before keeping it:

- `rimpng toplanet <picture.png> <name.dds> --width 512` for each planet's and moon's picture. Packing moved a colour by at most 16
  to 134 out of 255, depending on the picture.
- `rimpng tosky <picture.png> clouds.rim --side 256` for the clouds. Joining the edges moved a pixel by at most 22 out of 255.

**How they were checked.** The game takes a planet's picture only by a name on its own list, and only from this one folder. It checks
the file before it uses it (`avpx/game/weather-water/planet_picture_file.h`): its size before a byte is read, then DXT5, twice as wide as high, a size
between 4 x 2 and 2048 x 1024, every smaller copy, and exactly as long as its heading says. These 43 files are byte for byte the
copies in Melanikus's own game folder (compared 2026-12-14).
