# avpx/game/hud: what is drawn over the view, and the console

This folder holds two things. The first is the HUD (heads-up display): the health, ammunition, gunsight, motion tracker and
messages drawn over the player's view. The second is the console: a line where the player types commands and changes settings
while the game runs.

There are 69 code files here. A good place to start is `MaintainHUD` in `avpx/game/hud/hud.cpp`, then `DAVEHOOK_Init` in `avpx/game/hud/davehook.cpp`.

## How it runs

**The HUD.** Each frame `MaintainHUD` (`avpx/game/hud/hud.cpp`) works out what the player's species needs: the marine's health and armour, rounds and magazines, the motion tracker with its blips, and the weapon held in front of the view with its sights; the predator's columns of health and field charge, its threat display and its targeting sight; the alien's health bar, claws and teeth. It draws through `avpx/game/hud/d3d_hud.cpp`, which puts quads on the renderer's lists (`avpx/renderer/shared/renderer.h`) and loads the HUD's pictures, in spite of its name. How big everything is drawn comes from the screen's height and the HUD size the player chose (`HUD_FollowTheScreen`, with the rules in `avpx/game/hud/hud_scale.h`).

**Messages.** `NewOnScreenMessage` (`avpx/game/hud/hud.cpp`) hands text to the HUD gadget, which gives it to the message area (`avpx/game/hud/text_report_gadget.cpp`). The area cuts it into lines, types each line out letter by letter (`avpx/game/hud/teletype.cpp`), keeps at most 64 waiting, scrolls into view and scrolls away again a few seconds after the last line.

**The console.** `DAVEHOOK_Init` (`avpx/game/hud/davehook.cpp`) starts the daemons and the gadgets and makes the console's own variables and commands; right after it, the game's start-up (`avpx/game/main/game.cpp`) makes the game's own, from `avpx/game/hud/gamevars.cpp`, `avpx/game/hud/cconvars.cpp` and `avpx/game/hud/game_commands.cpp`. Keys typed in the window wait in a queue (`avpx/game/hud/reentrant_queue.cpp`) until `DAVEHOOK_Maintain` runs once a frame and hands them to the HUD gadget, but only while the keys are going to the typing line (`avpx/game/hud/iofocus.cpp`). The typing line (`avpx/game/hud/text_in_gadget.cpp`, `avpx/game/hud/text_input.cpp`) takes the keys, keeps a history and finishes half-typed names; at Enter `ProcessAnyCheatCodes` (`avpx/game/hud/cheat_codes.cpp`) tries what was typed as a variable (`avpx/game/hud/console_variable.cpp`), a command (`avpx/game/hud/console_command.cpp`), a command about text expansions (`avpx/game/hud/text_expansion.cpp`), a command about key bindings (`avpx/game/hud/console_bind.cpp`) and last a few commands of its own. (A short word is swapped for its longer text as the player types a space.) A number typed in goes through `avpx/game/hud/console_value.h` first, so that no number can overflow a variable.

```
MaintainHUD (hud.cpp), each frame
   |  works out the species' HUD: digits, ammo, motion tracker, sights, weapon
   v
d3d_hud.cpp: quads on the renderer's lists, at the size hud_scale.h gives

NewOnScreenMessage -> HUD gadget -> text_report_gadget.cpp -> teletype.cpp: lines typed out, then scrolled away

keys typed in the window -> reentrant_queue.cpp -> DAVEHOOK_Maintain, once a frame
   |  only while iofocus.cpp says the keys go to the typing line
   v
text_in_gadget.cpp / text_input.cpp: the typing line
   | Enter: ProcessAnyCheatCodes (cheat_codes.cpp)
   v
console_variable.cpp, console_command.cpp, text_expansion.cpp, console_bind.cpp
   made by davehook.cpp (the console's own) and, when a game starts, by gamevars.cpp,
   cconvars.cpp and game_commands.cpp (the game's own)
```

## The files

| File | What it does |
|---|---|
| `avpx/game/hud/hud.cpp` | The HUD of each species, worked out every frame (`MaintainHUD`): health and armour, ammunition, the motion tracker, gunsights, and the weapon held in front of the view; also the predator's zoom and the alien's teeth. |
| `avpx/game/hud/huddefs.h` | The names the HUD's code shares: the digits of each species' HUD, the gunsight shapes, the motion tracker's blip and its numbers. |
| `avpx/game/hud/hud_gfx.h` | The names of the HUD's pictures, fonts and resolutions, and the shape of a font's description. |
| `avpx/game/hud/hud_layout.h` | Where the marine's rounds, magazines and ammunition words go on the screen, and their colours. |
| `avpx/game/hud/hud_rounds_number.h` | How the number of rounds shown climbs to the real number after a reload, at any frame rate. Holds only a rule, which `tests/weapon_pulse_counter_test.cpp` tries. |
| `avpx/game/hud/hud_scale.cpp`, `avpx/game/hud/hud_scale.h` | How big the HUD is drawn, from the screen's height and the size the player chose in the menus, and where the alien's health bar goes. Hold only rules, which `tests/hud_scale_test.cpp` tries. |
| `avpx/game/hud/d3d_hud.cpp`, `avpx/game/hud/d3d_hud.h` | Draws what `hud.cpp` works out: digits, bars, the motion tracker's disc and blips, the gunsight. It also loads the pictures the HUD, the sky's clouds and the stock water need. Not Direct3D only: it draws through `avpx/renderer/shared/renderer.h`. |
| `avpx/game/hud/status_panel.h` | Declares calls for a status panel that was never finished; nothing defines them. |
| `avpx/game/hud/showcmds.h` | The switches for each kind of debugging text (frame rate, coordinates and so on). |
| `avpx/game/hud/gadget.cpp`, `avpx/game/hud/gadget.h` | The base of the on-screen text machinery: a gadget draws itself, clipped, at a place and a transparency; also the calls that start, draw and end all the gadgets. |
| `avpx/game/hud/root_gadget.cpp`, `avpx/game/hud/root_gadget.hpp` | The gadget at the top, which draws the HUD gadget over the whole screen. |
| `avpx/game/hud/hud_gadget.cpp`, `avpx/game/hud/hud_gadget.hpp` | The base of the HUD gadget: the messages and keys it takes. |
| `avpx/game/hud/alien_hud_gadget.cpp`, `avpx/game/hud/alien_hud_gadget.hpp` | The HUD gadget that is made for every species, in spite of its name: it holds the message area and the typing line. |
| `avpx/game/hud/text_report_gadget.cpp`, `avpx/game/hud/text_report_gadget.hpp` | The area of the screen where messages and chat lines appear. Lines wait in a queue, and the queue has a limit, because chat can arrive as fast as anyone sends it. |
| `avpx/game/hud/teletype.cpp`, `avpx/game/hud/teletype.hpp` | One line of a message, typed out letter by letter with a cursor. |
| `avpx/game/hud/text_in_gadget.cpp`, `avpx/game/hud/text_in_gadget.hpp` | The console's typing line on the screen: draws it, and takes the keys for it. When Enter is pressed it hands the line to `cheat_codes.cpp`. |
| `avpx/game/hud/text_input.cpp`, `avpx/game/hud/text_input.hpp` | The line being typed: its cursor, its history of earlier lines, and finishing a half-typed name. |
| `avpx/game/hud/text_expansion.cpp`, `avpx/game/hud/text_expansion.hpp` | Swaps a short word typed at the console for a longer text. |
| `avpx/game/hud/iofocus.cpp`, `avpx/game/hud/iofocus.h` | Says whether key presses go to the game's controls or to the typing line, and switches between them. |
| `avpx/game/hud/reentrant_queue.cpp`, `avpx/game/hud/reentrant_queue.h` | The queue where the window procedure leaves the keys that were typed, until the main loop is ready for them. |
| `avpx/game/hud/davehook.cpp`, `avpx/game/hud/davehook.h` | Starts the daemons, the gadgets and the console's variables and commands (`DAVEHOOK_Init`), and runs the daemons and the keys once a frame (`DAVEHOOK_Maintain`). |
| `avpx/game/hud/daemon.cpp`, `avpx/game/hud/daemon.h` | A daemon: a small object that is updated every frame while it is switched on. |
| `avpx/game/hud/trig666.cpp`, `avpx/game/hud/trig666.hpp` | Daemons that go off at regular intervals, or once after a countdown. |
| `avpx/game/hud/coord_strategies.cpp`, `avpx/game/hud/coord_strategies.hpp` | Coordinates that move by themselves as daemons: at a speed, back and forth between two places, or towards a target. The gadgets scroll and fade with them. |
| `avpx/game/hud/r2pos666.cpp`, `avpx/game/hud/r2pos666.hpp` | A daemon that holds a place on the screen as whole numbers and as fixed point. |
| `avpx/game/hud/messagehistory.cpp` | Keeps the messages a level has shown, with the time of each, so they can be shown again and saved. |
| `avpx/game/hud/cheat_codes.cpp` | Takes a line typed at the console (`ProcessAnyCheatCodes`) and runs it as a variable, a command, an expansion or a key binding, or as one of a few commands of its own. |
| `avpx/game/hud/console_symbol.cpp`, `avpx/game/hud/console_symbol.hpp` | A name known to the console, the base of a variable or a command. |
| `avpx/game/hud/console_command.cpp`, `avpx/game/hud/console_command.hpp` | What a console command is: made with a name and a help line, found by name, and run. |
| `avpx/game/hud/console_variable.cpp`, `avpx/game/hud/console_variable.hpp` | What a console variable is: a named value with a smallest and a largest, changed by typing. |
| `avpx/game/hud/console_value.h` | Turns a typed number into a variable's value safely: the range is checked first, so no number can overflow. |
| `avpx/game/hud/console_bind.cpp`, `avpx/game/hud/console_bind.hpp` | Ties a key to a line of console text, and saves the bindings to a file. |
| `avpx/game/hud/console_batch.cpp`, `avpx/game/hud/console_batch.hpp` | Runs a file of console lines. |
| `avpx/game/hud/consolelog.cpp`, `avpx/game/hud/consolelog.hpp` | The calls that were to copy the console's text to a log file; their code is switched off, so they do nothing. |
| `avpx/game/hud/console.cpp`, `avpx/game/hud/console.h` | Only the game's log lines: `Con_PrintError`, `Con_PrintMessage` and `Con_PrintDebugMessage` write to the game's log. They are what is left of a second console that was never finished or shown, removed on 2026-12-18. |
| `avpx/game/hud/command.hpp` | A base class for commands that nothing includes. |
| `avpx/game/hud/game_commands.cpp` | The list of the game's own console commands, each with its help line. Read this to see what can be typed. |
| `avpx/game/hud/gamevars.cpp` | The game's own console variables. `cconvars.cpp` holds more of them. |
| `avpx/game/hud/cconvars.cpp` | More console variables, and the commands used while tuning creatures and weapons. |
| `avpx/game/hud/module_commands.cpp`, `avpx/game/hud/module_commands.hpp` | The console's commands that find a module by its name and move the player into it. |
| `avpx/game/hud/coop_in_game.h` | The lines a player is told in a co-op game. Holds only rules, which `tests/coop_in_game_test.cpp` tries. |
| `avpx/game/hud/version.cpp`, `avpx/game/hud/version.h` | Shows the game's version on the screen. |

## Good to know

- **Words used here.** A "gadget" is one piece of the on-screen text machinery, such as the message area or the typing line. A "daemon" is a small object that is updated every frame while it is switched on; the scrolling and fading are daemons.
- **Typed text is input from outside.** A number typed at the console goes through `console_value.h` before it is used, and a name typed in is matched against the console's lists. Keep new variables on that path.
- **Switched-off code.** `consolelog.cpp` and a few other pieces are kept under `#if 0`. Their comments say so.
- **Older names in the comments.** The first comment in many files gives an older, shorter name of the file, and the date in 1997 or 1998 when it was made.
