# avpx/game/menus: everything before and between levels

This folder holds the "front end": the menu pages the player moves through before a game starts, the intro, the loading screen,
the player's saved profile, and the pages for playing with others over the network.

| File | What it does |
|---|---|
| `avpx/game/menus/menus.h` | Declares the menu system: the list of every page, the kinds of row a page can have, and what a network game's description holds. Read this first. |
| `avpx/game/menus/menus.cpp` | The menus themselves: showing a page, moving between rows and pages, what each kind of row does when a key is pressed, and the credits. The largest file here. |
| `avpx/game/menus/menu_data.cpp` | The contents of every page as tables: each row, its text, and the value it changes. |
| `avpx/game/menus/menu_gfx.cpp` | Loads the menus' pictures and fonts and draws text and pictures with them. |
| `avpx/game/menus/intro.cpp` | What plays when the game starts: the copyright screen, the film of logos, the title screens, and the start of the menu music. |
| `avpx/game/menus/progress_bar.cpp` | The loading screen and its bar between levels. |
| `avpx/game/menus/user_profile.cpp` | Player profiles: each player's saved options, keys and finished levels, listed, loaded and saved. |
| `avpx/game/menus/view_settings.cpp` | The rendering page (lighting, shadows, lamp options, HUD size) and the settings it keeps in the settings file. |
| `avpx/game/menus/mp_config.cpp` | Saves a set of multiplayer game settings under a name and loads it back. |
| `avpx/game/menus/coop_menu.cpp` | The pages of the co-op campaign: the host's page, where the game is chosen, and the joiner's, which shows the same rows. |
| `avpx/game/menus/online_page.cpp` | The Online page: one row for every server named in `servers.cfg`, and what the player does about each. |
| `avpx/game/menus/host_page.cpp` | The host page: where a player who starts a game chooses which server it is hosted on. |
| `avpx/game/menus/server_yes_page.cpp` | The yes page: the player sees where a server line goes and says yes before anything at all is sent to it. |

## Good to know

- **Pages are data.** To change what a page shows, look for its table in `menu_data.cpp`; to change what a kind of row does,
  look in `menus.cpp`.
- **The menus are laid out on a grid 640 wide and 480 high** and scaled to the screen. `menu_shape.h` says how they keep their
  shape on a wide screen, and `menu_fit.h` how a page with many rows fits above the help line.
- **Files named `..._rules.h` hold a page's rules with nothing of the game in them,** so a test can try every case:
  `online_page_rules.h`, `host_page_rules.h`, `server_yes_rules.h`, `host_wait_rules.h`. `tests/online_page_test.cpp` is one
  such test. The `.cpp` beside each is the part that draws and reads keys.
- **Nothing is sent to a server before the player's yes.** `servers.cfg` is a file anyone can be told to replace, so
  `server_yes_page.h` explains the rule and the page that keeps it. Do not add a path round that page.
- **An address is not shown on screen.** `address_box.h` draws the join page's address as dots unless the Tab key is held, so
  a shared picture of the screen does not show where the host is.
- **Names from the network are made safe before they are drawn.** `online_screens.cpp` holds that and the other sums of the
  online screens and draws nothing; `online_screens_page.cpp` is the part that draws.
- **A profile file is read as hostile input.** `profile_checks.h` limits what a profile may say; `view_settings_start.h` says
  what a new settings file, or one from an earlier build, starts with.
- **Other files.** `cheatmodes.cpp` holds the cheat-mode options and which species and levels each allows,
  `detaillevels.cpp` the detail settings of effects, `view_keys.cpp` the keys of the rendering page, `credits_roll.h` the rule
  for when the credits stop early, and `OnScreenKeyboard.cpp` a keyboard drawn on screen for typing without a real one.
- **`OnScreenKeyboard.cpp` carries its own copyright and licence notice** at its top. Keep it with the file.
