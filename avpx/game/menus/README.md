# avpx/game/menus: everything before and between levels

This folder holds the "front end": the menu pages the player moves through before a game starts and while it is paused, the intro,
the loading screen, the player's saved profile, and the pages for playing with others over the network.

There are 45 code files here. A good place to start is `AvP_MainMenus` in `avpx/game/menus/menus.cpp`, then `AvP_UpdateMenus`
in the same file, then the page tables in `avpx/game/menus/menu_data.cpp`.

## How it runs

**The menus' loop.** The game's main loop (`avpx/game/main/winmain.cpp`) calls `AvP_MainMenus` when the game starts and after every
level. It decides which page comes first (the profile page, the levels page after a finished level, a co-op campaign's last word),
starts the menus' pictures (`menu_gfx.cpp`), music and background film, plays the intro once (`intro.cpp`), and then runs one frame
at a time: the backdrop, the keys read, `AvP_UpdateMenus`, the frame shown. It returns when the player starts a level or the game is
to end. In a level, Esc calls `AvP_TriggerInGameMenus`, and `AvP_InGameMenus` runs the same pages over the darkened game.

**A frame of a page.** `AvP_UpdateMenus` first lets the pages that change while they are up do their work (the custom maps found,
the co-op pages, the Online page's lines, a join under way, the games found), then draws the page (`RenderMenu`, or a page's own
drawing for save slots, levels, profiles and keys), then acts on the keys (`ActUponUsersInput`). A key that selects, or pushes a row
left or right, goes to `InteractWithMenuElement`, which does what that kind of row does: opens a page (`SetupNewMenu`), starts
typing, moves a slider, starts a level, hosts or joins a game, loads or saves.

**Pages are tables.** Every page is a list of rows in `menu_data.cpp`, each row a kind (`AVPMENU_ELEMENT_ID` in `menus.h`), its words,
and the variable it changes. A few pages are written as they open (the Multiplayer page's rows, the key set-up page, the host and
Online pages' rows, one for each `servers.cfg` line).

**Playing online.** The Online page (`online_page.cpp`) shows every server line and where it stands; the yes page
(`server_yes_page.cpp`) asks the player before anything is sent to a server; the host page (`host_page.cpp`) is where a host chooses
the server; the games page and the joining screens are `online_screens_page.cpp`, with their sums and words in `online_screens.cpp`.
The co-op campaign has pages of its own (`coop_menu.cpp`).

**Starting a level.** The level's briefing is set (`SetBriefingTextForEpisode` or `SetBriefingTextForMultiplayer`), its opening film
plays, and the loading screen (`progress_bar.cpp`) shows the bar while the level loads, then waits for a key.

```
winmain.cpp: AvP_MainMenus (menus.cpp)           Esc in a level: AvP_InGameMenus
   |  intro.cpp once, pictures and fonts (menu_gfx.cpp), music, film       |
   v                                                                      v
each frame: AvP_UpdateMenus  <---------------------------------------------
   |-- pages that change while up: custom maps, co-op (coop_menu.cpp),
   |   Online (online_page.cpp), join, games found (online_screens_page.cpp)
   |-- RenderMenu / RenderMenuElement: the page's rows, from menu_data.cpp
   |-- ActUponUsersInput -> InteractWithMenuElement -> SetupNewMenu (another page)
   |                                 |-> start a level, host, join, load, save
   v
level chosen: briefing, opening film, progress_bar.cpp while it loads
profiles (user_profile.cpp), configurations (mp_config.cpp), rendering page (view_settings.cpp)
```

## The files

| File | What it does |
|---|---|
| `avpx/game/menus/menus.h` | The menu system's types: every page (`AVPMENU_ID`), the kinds of row, a row, a page, the menus' state, a network game's description and a save slot. Read this first. |
| `avpx/game/menus/menus.cpp` | The menus themselves: the main and in-game loops, a frame of a page, opening a page, drawing it, what each kind of row does, the briefing, the credits, the save slots, and the test runs' ways through the pages. The largest file here. |
| `avpx/game/menus/menu_data.cpp` | Every page as a table of rows (each row's kind, words and the variable it changes), the table of all pages, and the pages written at run time (key set-up, Multiplayer). |
| `avpx/game/menus/menu_data.h` | The multiplayer choices the pages change (name, species, sidearm, style, level) and the call that writes the Multiplayer page's rows. |
| `avpx/game/menus/menu_gfx.cpp` | Loads the menus' pictures and big font, and draws text in the big and small fonts and the menus' pictures. |
| `avpx/game/menus/menu_gfx.hpp` | The menus' pictures, the font record, where a text is placed, and the drawing calls. |
| `avpx/game/menus/menu_fit.h` | How a page with many rows (the Single Player page) is fitted above the help line: a smaller gap above each row. |
| `avpx/game/menus/menu_shape.h` | How the menus keep their shape on a screen wider than 4:3, with the starfield the full width. |
| `avpx/game/menus/intro.cpp` | The intro: the copyright screen, the logos film, the publisher's words, "presents" and the title, once; a demo's splash and winner screens. |
| `avpx/game/menus/intro.h` | The intro's calls. |
| `avpx/game/menus/progress_bar.cpp` | The loading screen: the bar as the level loads, then "press any key", with a co-op campaign's lines, waiting for everyone. |
| `avpx/game/menus/progress_bar.h` | The loading screen's three calls. |
| `avpx/game/menus/user_profile.cpp` | Player profiles: found in User_Profiles, loaded as hostile input, listed by when they were used, saved and deleted, and their settings put into use. |
| `avpx/game/menus/user_profile.h` | A profile as its file holds it, the difficulties and cheats, and the profile calls. |
| `avpx/game/menus/profile_checks.h` | What a profile file may say: the limits on its levels and cheats, the cheat sliders' stepping, and a date's text. |
| `avpx/game/menus/mp_config.cpp` | Saved multiplayer configurations and addresses: found, loaded with every text held to its buffer, saved and deleted; the level rows' names, stock and custom. |
| `avpx/game/menus/mp_config.h` | The configuration and level-name calls. |
| `avpx/game/menus/cheatmodes.cpp` | The cheats page: which species and levels each cheat allows, and the sliders moved on to what the profile has earned. |
| `avpx/game/menus/detaillevels.cpp` | The detail page's choices put into use: decals, coronas, explosions, characters' and particles' detail. |
| `avpx/game/menus/detaillevels.h` | The detail records and calls. |
| `avpx/game/menus/OnScreenKeyboard.cpp` | A keyboard drawn on screen for typing with a pad. It is switched off: its set-up and drawing return at once. |
| `avpx/game/menus/OnScreenKeyboard.h` | The on-screen keyboard's calls. |
| `avpx/game/menus/address_box.h` | The join page's address box: drawn as dots unless Tab is held, so a shared picture of the screen does not show the address. |
| `avpx/game/menus/credits_roll.h` | When the credits roll stops early: any key pressed this frame, each looked at on its own. |
| `avpx/game/menus/view_settings.cpp` | The rendering page of the menus and the settings it keeps in the settings file: the lighting, the shadows, the lamps, the HUD's size and the three keys. |
| `avpx/game/menus/view_settings.h` | What the rendering page offers the game: the page's values, the HUD size, and each line's key. |
| `avpx/game/menus/view_settings_start.h` | How the world is drawn when the game starts: what a new settings file gets, and the one-time change for a file from an earlier build. |
| `avpx/game/menus/view_keys.cpp` | The rules for which key each line of the rendering page may have, and how the keys in the settings file are read. |
| `avpx/game/menus/view_keys.h` | The records and calls of those key rules. |
| `avpx/game/menus/coop_menu.cpp` | The pages of the co-op campaign: the host's, where the game is chosen while others gather, the joiner's, which shows the same rows, and the page for a player the game has ended for. |
| `avpx/game/menus/coop_menu.h` | What those pages offer the menus: opening, a frame, Start, Remove, leaving, the level's name and picture. |
| `avpx/game/menus/online_page.cpp` | The Online page: a row for every servers.cfg line, with its Password row when the server asks for one, drawn and pressed the same way for each line. |
| `avpx/game/menus/online_page.h` | What the Online page offers the menus: opening, its frames, a press, and its drawing. |
| `avpx/game/menus/online_page_rules.h` | The Online page's layout, words and decisions with nothing of the game in them: which lines show, what each row says, what Enter does, the Password field's line. |
| `avpx/game/menus/host_page.cpp` | The host page: the servers a host may host on, each with its round trip, games, players and region, and the choice, which only the player makes. |
| `avpx/game/menus/host_page.h` | What the host page offers the menus: opening, its frames, a press, its drawing, and the calls a test run uses. |
| `avpx/game/menus/host_page_rules.h` | The host page's layout and decisions with nothing of the game in them: the columns, which lines show, what a row says, what Enter does, and the players added up safely. |
| `avpx/game/menus/host_wait_rules.h` | A host's wait for the server before it can host, which gives up after 30 seconds, and the line a failed host shows. |
| `avpx/game/menus/server_yes_page.cpp` | The yes page: where the player says yes or no to using one servers.cfg line's server, before anything is sent to it. |
| `avpx/game/menus/server_yes_page.h` | What the yes page offers the menus: opening it for a line, its rows, and its drawing. |
| `avpx/game/menus/server_yes_rules.h` | The yes page's rules and layout with nothing of the game in them: what each row means, the address and key lines, and where each part goes. |
| `avpx/game/menus/online_screens_page.cpp` | Draws the online-play screens: the games page (a fetching screen, then the list with its Search box, Refresh row and a row for each game), the joining screens, the host's "asks to join" lines, and the lines kept up in play; and the `-dev` helpers that show them with no network or nobody at the keyboard. |
| `avpx/game/menus/online_screens_page.h` | What the games page and the joining and host screens offer the menus: the page's frames, rows and drawing, the check code's help lines, and the in-play lines. |
| `avpx/game/menus/online_screens.cpp` | The online screens' sums and fixed words with nothing drawn: the spinning tail's corners, names from the network made safe, text cut to a width, the games page's rows kept steady across refreshes, the search, and each screen's words. |
| `avpx/game/menus/online_screens.h` | The records and calls of those sums and words (the tail's pieces, a game's key and row, the list of fixed words), and where the check code's help lines go. |

## Good to know

- **Pages are data.** To change what a page shows, look for its table in `menu_data.cpp`; to change what a kind of row does,
  look in `InteractWithMenuElement` and `RenderMenuElement` in `menus.cpp`.
- **The menus are laid out on a grid 640 wide and 480 high** and scaled to the screen. `menu_shape.h` says how they keep their
  shape on a wide screen, and `menu_fit.h` how a page with many rows fits above the help line.
- **Files named `..._rules.h` hold a page's rules with nothing of the game in them,** so a test can try every case:
  `online_page_rules.h`, `host_page_rules.h`, `server_yes_rules.h`, `host_wait_rules.h`. `tests/online_page_test.cpp` is one
  such test. The `.cpp` beside each is the part that draws and reads keys.
- **Nothing is sent to a server before the player's yes.** `servers.cfg` is a file anyone can be told to replace, so
  `server_yes_page.h` explains the rule and the page that keeps it. Do not add a path round that page.
- **An address is not shown on screen** (`address_box.h`).
- **Names from the network are made safe before they are drawn.** `online_screens.cpp` holds that and the other sums of the
  online screens and draws nothing; `online_screens_page.cpp` is the part that draws.
- **Files the player can change are read as hostile input:** a profile (`profile_checks.h`, `user_profile.cpp`), a saved
  configuration or address (`mp_config.cpp`), a save slot's header (`GetHeaderInfoForSaveSlot` in `menus.cpp`). Each length and
  number from them is held to its buffer or its list before it is used.
- **`OnScreenKeyboard.cpp` carries its own copyright and licence notice** at its top. Keep it with the file.
