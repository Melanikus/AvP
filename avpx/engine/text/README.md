# avpx/engine/text: words, strings and fonts

This folder holds the words the game shows (loaded from the language file), the classes and helpers the code uses to hold and
handle text, and the fonts that text is drawn with. A "string" is the programmer's word for a piece of text.

| File | What it does |
|---|---|
| `avpx/engine/text/language.cpp`, `language.h` | Loads the language file, `language.txt`, unpacks it if it is packed, and splits it into the game's text strings (`InitTextStrings`); `GetTextString` gives one back by its number. It also holds, in English, the strings the game added that a stock language file does not have. The file itself is read by `LoadTextFileWithSize`, which is in `avpx/game/player/platsup.cpp`. |
| `avpx/engine/text/langenum.h` | The number of every text string, as one long list of names (`TEXTSTRING_ID`). The code asks for a string by one of these names. |
| `avpx/engine/text/string_table.cpp`, `string_table.hpp` | `StringTable`: the language's strings again, as string objects (below) instead of plain text. |
| `avpx/engine/text/scstring.cpp`, `scstring.hpp` | `SCString`, a string object that is shared by counting its users, and that can measure itself in a font (`CalcSize`). The console and the on-screen message code in `avpx/game/hud/` pass these around. |
| `avpx/engine/text/avp_string.cpp`, `avp_string.hpp` | `String`, a second, simpler string class. The level loading code is its main user. |
| `avpx/engine/text/strutil.cpp`, `strutil.h` | Carefully specified versions of the C library's string functions, such as copying, written for the game's character type. |
| `avpx/engine/text/wrap_string.cpp`, `wrap_string.hpp` | Word wrapping: takes a string, a font and a width, and gives back a list of strings that each fit the width. |
| `avpx/engine/text/index_font.cpp`, `index_font.hpp`, `projfont.h` | The 1999 fonts. The game has a fixed list of fonts (`projfont.h`), each reached by its number, and `IndexedFont` draws strings with them. |
| `avpx/engine/text/Fonts.cpp`, `Fonts.h`, `font_cells.h` | The newer fonts (small, big and console). A font is a picture with a grid of letters plus a small `.dat` file of sizes; `Font_Load` reads both and `Font_DrawText` draws with them through the renderer. `font_cells.h` checks the sizes from the `.dat` file. |
| `avpx/engine/text/font_checks.h` | Where each letter sits in a font picture laid out as a fixed grid of 16 letters a row, and whether a picture is big enough to hold them. The menu drawing code in `avpx/game/menus/menu_gfx.cpp` uses it. |
| `avpx/engine/text/command_line_word.h` | Reads the switches on the program's command line as whole words, so that asking for `-dev` does not also say yes to `-developer`. |
| `avpx/engine/text/projtext.h` | One line that matters: the game's character type, `ProjChar`, is a plain `char`. |

A good file to start with is `avpx/engine/text/language.cpp`.

## Good to know

- **Do not edit `langenum.h` by guesswork.** A string's number is its place in the language file, so the list and the file
  have to match. The strings the game added sit at the end of the list, and their English text is in `language.cpp`; a check
  in that file stops the build if the two fall out of step.
- **There are three kinds of string here**: plain C text, `String` (`avp_string.hpp`) and `SCString` (`scstring.hpp`). They
  are separate classes: one cannot be passed where another is expected. `SCString` is built on the reference-counted base
  class in `avpx/engine/core/refobj.hpp`.
- **And two sets of fonts**: the indexed fonts of 1999 (`index_font.cpp`) and the newer picture-and-`.dat` fonts
  (`Fonts.cpp`).
- The language file comes with the player's copy of the game, so it is read as input from outside. A packed one is
  unpacked by the checked unpacker in `avpx/engine/files/huffman.cpp`, and a file cut short gives empty strings, not a crash.
- `Fonts.cpp` looks letters up as numbers from 0 to 255 and stops the build if the compiler setting that makes a plain `char`
  unsigned is ever removed. Its top comment explains why.
- The command line also comes from outside the game: `command_line_word.h` assumes nothing about it, not even that it exists.
