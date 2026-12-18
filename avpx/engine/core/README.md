# avpx/engine/core: small things everything else uses

These are the pieces nearly every other file leans on: the header that brings in the engine's main names, the frame clock,
general containers (a list and a hash table), objects that count who is using them, and the code that says which build is
running and stops the game when one of its checks on itself fails.

| File | What it does |
|---|---|
| `avpx/engine/core/3dc.h` | Seven lines that include the engine's main headers in the right order: `system.h`, `equates.h`, the platform header, the shape and structure headers and the file helpers. Most engine and game files start by including it. |
| `avpx/engine/core/system.h` | Engine-wide constants: `TRUE` and `FALSE`, whether this is a debug build, fixed-point "one" (`ONE_FIXED`, 65536), the nearest and farthest view distances, and angles (`deg90` is 1024). |
| `avpx/engine/core/equates.h` | Limits and named numbers the engine uses, such as how many lights one object can have. |
| `avpx/engine/core/io.cpp`, `io.h` | Starts and stops the system (`InitialiseSystem`, `ExitSystem`), keeps the frame clock (`FrameCounterHandler` sets `NormalFrameTime`), and prints debug text on the screen (`textprint`, `PrintDebuggingText`). |
| `avpx/engine/core/frame_time.h` | One rule: a frame never counts as shorter than one part in 65536 of a second, because the game divides by a frame's length. |
| `avpx/engine/core/list_tem.hpp`, `list_tem.cpp` | `List<T>`, a doubly linked list (each entry knows the one before and after it) that can hold any type. The `.cpp` holds the messages of its checks. |
| `avpx/engine/core/hash_tem.hpp` | `HashTable<T>`, a table that finds an entry quickly from a number worked out of it. Only `avpx/engine/files/chunk.cpp` uses it. |
| `avpx/engine/core/refobj.hpp`, `refobj.cpp` | The base class of reference-counted objects: an object counts how many users hold it and deletes itself when the last one lets go. Also `RefHolder`, which lets go automatically. |
| `avpx/engine/core/reflist.hpp`, `reflist.cpp` | A list of pointers to reference-counted objects, built on `list_tem.hpp`. |
| `avpx/engine/core/fail.h`, `fail.cpp` | Writes a failed self-check to the log as an error, then ends the game. The checks in the list and reference-count templates call it. |
| `avpx/engine/core/ourasert.h` | The assert macros (`GLOBALASSERT`, `LOCALASSERT`): a line that stops a debug build when something that must be true is not. |
| `avpx/engine/core/build_identity.h`, `build_identity.cpp`, `beta_build.h` | The lines at the top of the log that say which build wrote it: version, commit, the program file's size and MD5 fingerprint, and the system. `beta_build.h` decides whether a version's text names an alpha or a beta. |

## Good to know

- `NormalFrameTime` (declared in `avpx/engine/core/io.h`) is how long the last frame took, where 65536 is one second. Code all
  over the game multiplies and divides by it so that things move at the same speed at any frame rate.
- The checks inside `list_tem.hpp`, `refobj.hpp` and `reflist.hpp` exist only in a build made for finding bugs (one without
  `NDEBUG`). A release build leaves them out, so it never calls `fail`.
- A file sets `UseLocalAssert` to `TRUE` or `FALSE` just before it includes `ourasert.h`; that switches its own
  `LOCALASSERT` lines on or off. What happens when an assert fires is in `avpx/engine/files/dxlog.cpp`.
- `build_identity.cpp` reads the version from `build_version.h`, a file the build script `tools/build-and-package.ps1` writes
  and the repository does not hold. A build made any other way says in its log that its version is not known.
- `system.h` is a list of constants. It is not the header of `avpx/game/levels/system.cpp`, which only shares its name.
- `avpx/engine/core/heap_tem.hpp` is an ordered-heap template that no file includes today.
