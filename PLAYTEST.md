# Playing the tester build

**This is a pre-release for testers, not a release.** It has the security fixes so far and the Custom maps page. **It's single
player only:** online play, and co-op with it, comes in a later release (section 3). Read "Stay safe" before you play, and please send
us your logs.

## What you need
- Windows 10 or 11.
- Your own copy of **Aliens versus Predator Classic 2000** from **Steam**. The game's data isn't in this download, and we
  don't distribute it.

Nothing else needs installing. The parts of Microsoft's Visual C++ runtime the game uses come with it, in `bin`, as Microsoft makes
them and signed by Microsoft, and Windows 10 and 11 have the rest. If Windows ever says a DLL is missing, tell us which one, and don't
download it from any site.

**GOG:** we've never tried a GOG copy, so we can't tell you where its files go. If you try one, tell us what you find.

## 1. Check the download
From the release page, download the zip for your game (`AvPx-<label>-win-x64-DirectX9.zip`, or `AvPx-<label>-win-x64-OpenGL.zip`) and `SHA256SUMS`, into the
same folder. The label is the version, or for an alpha or a beta its name and number, such as `AvPx-alpha0-win-x64-DirectX9.zip` for `1.0.0-alpha.0`, and the
highest number is the newest. An alpha's version ends in `-alpha.` and its number. A version's alphas come
first, then its betas (`-beta.` and a number), then the version itself. The release page also links VirusTotal's report on the zip.

1. **The zip is what the release says.** In PowerShell, in that folder:
   ```powershell
   foreach ($line in Get-Content SHA256SUMS) { $hash, $name = $line -split '  ', 2; if (Test-Path -LiteralPath $name) { if ((Get-FileHash -Algorithm SHA256 -LiteralPath $name).Hash.ToLower() -eq $hash) { "SAME: $name" } else { "DIFFERENT: $name" } } }
   ```
   `DIFFERENT` means don't use it.
2. **GitHub built it, from this repository's release workflow.** With the GitHub CLI (`gh`), signed in with `gh auth login`:
   ```
   gh attestation verify AvPx-<label>-win-x64-DirectX9.zip --repo Melanikus/AvP
   ```
   It should finish by saying the verification succeeded, naming `Melanikus/AvP` and `.github/workflows/release.yml`. If it
   reports a failure or names anything else, don't use the download, and tell us.
3. **Every file inside is whole.** After you've unzipped it (section 2), in PowerShell, in the game folder:
   ```powershell
   Get-Content SHA256SUMS.txt | ForEach-Object {
     $hash, $file = $_ -split '  ', 2
     if ((Get-FileHash -Algorithm SHA256 -LiteralPath $file).Hash.ToLower() -ne $hash) { "DIFFERENT: $file" }
   }
   ```
   Nothing printed means every file matches.

**A test build instead of a release** (the owner's Build workflow, kept for 30 days as the artifact `avp-avpx_main`):
`tools\install-build.ps1` downloads the newest one, or with `-Commit <all 40 digits>` only a build of that commit, and makes all
these checks itself. When you've been told which commit to test, give it. To check one by hand, unzip it into a new,
empty folder. There is no zip hash to compare, so step 1 is skipped. Step 2 is made on the list of hashes inside it instead, with
the commit you expect (all 40 digits) in place of `<commit>`:
```
gh attestation verify SHA256SUMS.txt --repo Melanikus/AvP --cert-identity https://github.com/Melanikus/AvP/.github/workflows/build.yml@refs/heads/avpx_main --source-ref refs/heads/avpx_main --source-digest <commit> --deny-self-hosted-runners
```
Without `--source-digest`, any older build of avpx_main would pass too. Then step 3, in that folder. Also check that it holds no file
the list doesn't name: a release's record covers its whole zip, but here only the list is recorded. Last, `BUILD.txt` (which is on
the list) must say `avpx_main` and that same commit.

## 2. Where to unzip (Steam)
Your **game folder** is `steamapps\common\Aliens versus Predator Classic`, inside your Steam library. It holds `bin`,
`avp_rifs`, `avp_huds` and the rest. The zip is laid out the same way.

1. **Unzip everything into the game folder.** When Windows asks, say yes to replacing files and merging folders.
   - `bin\AvPx.exe` goes beside Steam's own `bin\AvP_Classic.exe`, which it never replaces, and the game's DLLs go beside it in `bin`.
     None of them is one of Steam's own files: Rebellion's game uses only `binkw32.dll`, `SMACKW32.DLL` and `steam_api.dll` from `bin`, and
     the zip has none of those. A file Windows asks to replace there is one an earlier AvPx left.
     Steam's Play still starts Rebellion's game. To start AvPx, double-click `bin\AvPx.exe`, or make a shortcut to it: started from
     `bin`, it finds the game folder above it by itself, and the first lines of its log name the folder it used. A shortcut's **Start in**
     no longer chooses the data: started from a game folder's `bin`, AvPx always reads that game folder, so to try a second copy of the
     data, put a copy of `bin` in that copy's own folder.
   - `shaders` goes in the game folder itself, beside `bin`: AvPx reads its shaders, like its levels, from the game folder.
   - The M5 guns' files go into `avp_huds`, `MelPyth` and `graphics`. They're new files: none of them replaces one of
     Steam's, and your own `marwep.rif` is left as it is.

   | Folder | What the zip puts there |
   |---|---|
   | `bin` | `AvPx.exe` and the game's DLLs |
   | `shaders` | the shaders |
   | `avp_huds` | `MelPyth_MarHUD.RIF`, `MelPyth_MarWep.rif`, `ShotgunPickup.rif`, `Staff_Hud.RIF`, `StaffPickup.RIF` |
   | `MelPyth\fastfile` | `common.ffl`, the new guns' sounds |
   | `graphics\MelPyth\HUDs\Marine` | the 15 pictures (`.rim`) |
   | the game folder itself | `PLAYTEST.md` (this guide), `License.txt`, `BUILD.txt` and `SHA256SUMS.txt` |
   | `licences` | each library's own licence, `README.txt`, which says which is whose and where the source of the ones under the GNU licences is, and in `licences\sources` the source of OpenAL Soft |

   `bin\d3dx9_43.dll` and `bin\D3DCompiler_43.dll` are Microsoft's D3DX. Using them means accepting Microsoft's licence terms for
   them, in `licences\D3DX.txt`.

   `MelPyth_MarWep.rif` holds the M5 versions of the pulse rifle, with its ammo counter, and of the pistols. With it the game
   draws those guns from it; without it, from your own `marwep.rif`, as before.
2. **Start AvPx:** double-click `bin\AvPx.exe`, or your shortcut to it. Steam's **Play** starts Rebellion's game, not AvPx.
3. **To undo it,** delete the files the zip added (the table above): none of them is one of Steam's, and the original game doesn't
   use them.
   - **Steam's Verify integrity of game files** (the game's **Properties**, **Installed Files**) checks only the files Steam installs,
     and none of the zip's files is one of those, so it leaves AvPx as it is. It puts back any of Steam's own files that were changed,
     such as a level you edited: copy your edited levels first.
   - **If an earlier test build of ours was put over `bin\AvP_Classic.exe`,** verifying brings Rebellion's exe back.

## 3. Online play comes in a later release
This alpha plays no online games. It ships no `servers.cfg`, the file that names the servers a game plays online through, so the
game has no server to reach, and it reaches none. The **Online** row on the Multiplayer page says so. Co-op campaigns and the other
multiplayer games come back with online play, in a later release.

This build doesn't read one either: a `servers.cfg` added by hand changes nothing, whatever the command line.

## 4. What we'd like you to try
- **Floor is lava: the aliens climb walls and ceilings to reach you.** It's on from the start, with no setting on any menu.
  Please try aliens reaching you, then the same spot with 1999's aliens: open the console (the key under Esc, left of 1) and
  type `FLOORISLAVA OFF`. `FLOORISLAVA ON` brings floor is lava back, and `FLOORISLAVA` on its own switches it. It counts from the
  next level you start, a restart keeps what the level started with, and it's on again every time you start the game. Press F2
  where an alien gets stuck or does something odd.
- **The shoulder lamp's look, `LAMPLOOK 0` to `3`,** in the console, for this run only and in single player only:
  - `0`: the real light;
  - `1`: the real light and the painted spot, as built;
  - `2`: the painted spot only;
  - `3`: the real light and the painted lamp at full.
  Please try the lamp in a dark room with each.
- **The shoulder lamp's light, as numbers,** in the console, for this run only and in single player only. Each one on its own says
  what it is now. The number in brackets is what the game starts with:
  - `LAMPSTRENGTH`: how strong the real light is, from 0.1 to 4 (2.2);
  - `LAMPHALFDISTANCE`: how far away its light has fallen to half, in millimetres, from 1000 to 20000 (5000);
  - `LAMPCONE`: how wide it is, inside then outside, as in `LAMPCONE 0.90 0.86` (0.98 0.94). Smaller is wider, and outside has to be 0.01 or
    more below inside;
  - `LAMPSPILL`: the faint spill around its beam, from 0 to 0.5 (0.05);
  - `LAMPSHOULDER`: where the painted cone starts on the screen, across then down, each from -0.5 to 1.5 (1 -0.1);
  - `LAMPSPOTHALFDISTANCE`: how the painted spot's light falls away with distance: 0 for no fall (as built, 0), or 1000 to 20000
    millimetres.

  The first four need the lamp to be a real light (a Per-pixel or Relief map choice of Rendering, and Shadows on), and they change
  the other marines' lamps too. Please tell us the numbers you like best, in a dark room and in a lit one.
- **Try the Custom maps** page, on the Single player page.
- **Press F2 whenever something looks weird.** The screen says "Mark 1 saved" (then 2, 3 and so on). The game saves a picture of
  that moment as `mark-1.png` beside the log, and adds a line to the log: the time, the level, where you were and which way you
  faced, your species, health and weapon, and in a network game each connection's round trip. No names or addresses. It marks
  at most once a second, and keeps the newest 20 pictures. Tell us the mark's number when you describe what you saw.
  If you've given F2 to one of your controls, F2 does that instead and marks nothing.
- **The M5 guns:**
  - **As a marine:** open the console and type `GIVEALLWEAPONS`, in capitals. (The console is the key under Esc, left of 1, on
    every keyboard layout.) It gives every marine
    gun: the shotgun, the sniper rifle, the revolver, the M79 and the rest. It's the only way to get the sniper rifle for now,
    since no level places one yet.
- **The console's test commands are on in this alpha,** typed in capitals, and using them doesn't stop you saving, unlocking levels
  or finishing a campaign. Among them: `GIVEALLWEAPONS`, `GOD` (can't be killed), `GIMME_CHARGE` (a Predator's field charge),
  `SHOWFPS`, `SHOWPOLYCOUNT`, `LIGHT`, `WIREFRAMEMODE 0` to `3` and `MOTIONTRACKERSPEED`. `MARINEBOT`, `PREDOBOT`, `XENOBORG`,
  `ALIENBOT`, `PREDALIENBOT` and `PRAETORIANBOT` make an enemy in front of you in single player. A network game refuses all six,
  and `TIMESCALE`, because each would change everyone's game.
- **Send the log folder** when you're done, as below.

## 5. Logs: please send them
They're in `Documents\My Games\Aliens versus Predator`.

- **`avp_log.txt` is this run.** `avp_log.1.txt` to `avp_log.5.txt` are the five runs before it, newest first.
- **After a crash,** start the game again, then send `avp_log.1.txt`: that's the run that crashed. Two kinds of crash end the game
  before it can write anything, so a log with no crash line can still be a crash. Tell us what happened when you send it.
- **A map that won't load,** or one that loads with something left out, also writes `<map name>_errorlog.txt` beside the map. If
  the game can't write in that folder, the file goes in `Documents\My Games\Aliens versus Predator` instead, and the log says where.
- **What to send:** the log, and what you did.

**A log is safe to post as it is.** It never holds your Windows user name, your computer's or network's name, or any network address
or port: those are written as `<user>`, `<computer>`, `<address>` and so on. It does hold:
- at the top, the game's version, the build it came from and your Windows version;
- after a crash, what kind of crash it was and where in the program, as numbers. Nothing from memory, and nothing about your machine;
- times: how long a load or a join took, round trips, the time of day;
- **names you type:** your game profile's name, in the line that says when the game can't make that profile's save file path,
  and the name you give a set of Skirmish settings, in a line that says the name wasn't used or the settings couldn't be saved.
  If you don't want a name of yours in a posted log, use one you're happy to show.

If your Windows user name is also an ordinary word, such as "admin", that word is left out everywhere in the log, so a line may read
oddly. That's on purpose: it leaves out too much rather than too little.

## Stay safe
- **Only load your own saves and maps,** or maps from people you trust.
- **Your antivirus may warn about the build:** it's new and unsigned. Don't run a build your antivirus blocks, and don't turn
  your antivirus off. Tell us instead.
- **The security scans have limits.** Microsoft's D3DX library and its shader compiler come as binaries, so they can't be
  scanned.

## Found a problem?
Open an issue on GitHub with what you did, and attach your log.

**If it's a security bug,** don't open a public issue. On the repository's page, open the **Security** tab and choose
**Report a vulnerability**. Only the maintainers see what you send there.
