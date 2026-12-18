# avpx/game/hud: what is drawn over the view, and the console

This folder holds two things. The first is the HUD (heads-up display): the health, ammunition, gunsight, motion tracker and
messages drawn over the player's view. The second is the console: a line where the player types commands and changes settings
while the game runs.

| File | What it does |
|---|---|
| `avpx/game/hud/hud.cpp` | The HUD of each species, worked out every frame (`MaintainHUD`): health and armour, ammunition, the motion tracker, gunsights, and the weapon held in front of the view. |
| `avpx/game/hud/d3d_hud.cpp` | Draws what `hud.cpp` works out: digits, bars, the motion tracker's disc and blips, the gunsight. It also loads the pictures the HUD needs. |
| `avpx/game/hud/hud_scale.h` | How big the HUD is drawn, from the screen's height and the size the player chose in the menus. |
| `avpx/game/hud/text_in_gadget.cpp` | The console's typing line on the screen. When Enter is pressed it hands the line to `cheat_codes.cpp`, which runs it as a console variable or a console command. |
| `avpx/game/hud/console_command.cpp` | What a console command is: made with a name and a help line, found by name, and run. |
| `avpx/game/hud/console_variable.cpp` | What a console variable is: a named value with a smallest and a largest, changed by typing. |
| `avpx/game/hud/game_commands.cpp` | The list of the game's own console commands, each with its help line. Read this to see what can be typed. |
| `avpx/game/hud/gamevars.cpp` | The game's own console variables. `cconvars.cpp` holds more of them, with commands used while tuning creatures and weapons. |
| `avpx/game/hud/console_value.h` | Turns a typed number into a variable's value safely: the range is checked first, so no number can overflow. |
| `avpx/game/hud/text_input.cpp` | The line being typed: its cursor, its history of earlier lines, and finishing a half-typed name. |
| `avpx/game/hud/text_report_gadget.cpp` | The area of the screen where messages and chat lines appear. Lines wait in a queue, and the queue has a limit, because chat can arrive as fast as anyone sends it. |
| `avpx/game/hud/davehook.cpp` | Starts the daemons, the gadgets and the console's variables and commands (`DAVEHOOK_Init`), and runs the daemons once a frame (`DAVEHOOK_Maintain`). |
| `avpx/game/hud/messagehistory.cpp` | Keeps the messages a level has shown, with the time of each, so they can be shown again and saved. |

## Good to know

- **Words used here.** A "gadget" is one piece of the on-screen text machinery, such as the message area or the typing line;
  `gadget.h` is its base and `hud_gadget.cpp`, `root_gadget.cpp`, `text_in_gadget.cpp` and `alien_hud_gadget.cpp` build on it.
  A "daemon" (`daemon.cpp`) is a small object that is updated every frame while it is switched on; `teletype.cpp`, which types
  a message out letter by letter, uses one.
- **`d3d_hud.cpp` is not Direct3D only.** In spite of its name it includes no Direct3D header; it draws through
  `avpx/renderer/shared/renderer.h`.
- **Typed text is input from outside.** A number typed at the console goes through `console_value.h` before it is used. Keep
  new variables on that path.
- **Who gets the keys.** `iofocus.cpp` says whether key presses go to the game's controls or to the typing line.
- **More of the console.** `console_bind.cpp` ties a key to a line of console text, `console_batch.cpp` runs a file of console
  lines, `text_expansion.cpp` swaps a short word for a longer text, and `consolelog.cpp` copies the console's text to a log file.
- **Rules kept apart for tests.** `hud_scale.h`, `hud_rounds_number.h` (how the rounds number climbs after a reload) and
  `coop_in_game.h` (the lines a player is told in a co-op game) hold only rules. Tests such as `tests/hud_scale_test.cpp` and
  `tests/coop_in_game_test.cpp` try them.
- **`console.cpp` holds only the game's log lines.** `Con_PrintError`, `Con_PrintMessage` and `Con_PrintDebugMessage` write to
  the game's log. They are what is left of a second console, newer than the 1999 one in the files above, that was never
  finished and never shown; it was removed on 2026-12-18 (REMOVED-CODE.md).
- **`command.hpp` is not used.** No file includes it.
- **Older names in the comments.** The first comment in many files gives an older, shorter name of the file, and the date
  in 1997 or 1998 when it was made.
