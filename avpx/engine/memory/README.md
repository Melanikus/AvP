# avpx/engine/memory: asking for memory

This folder is how the game asks the system for memory, and what it does when there is none left. It also holds the pool that
a level's data comes from, which is thrown away in one go when the level ends.

| File | What it does |
|---|---|
| `avpx/engine/memory/our_mem.cpp` | The game's own calls for memory: `AllocMem`, `ReallocMem`, `AllocArrayMem` and `DeallocMem`. If the system has no memory to give, it shows a message saying so and stops the game with an exit code of its own, so a log or a launcher can tell why the game stopped. |
| `avpx/engine/memory/mem3dc.h` | The header through which the code asks for memory. It declares the calls above and the names the game's code writes, `AllocateMem` and `DeallocateMem`. It also holds the switch for the old debug tracker, `DBGMALLOC`, which is off. |
| `avpx/engine/memory/mempool.cpp`, `mempool.h` | The level's memory pool. `PoolAllocateMem` hands out pieces of big blocks (up to 40 blocks of 1 MB each), and `ClearMemoryPool` frees them all at the level's end. It can also say how much of the pool a level has used. |
| `avpx/engine/memory/mem3dcpp.cpp` | The C++ half of the old debug tracker (it followed `new` and `delete`). With `DBGMALLOC` off it compiles to nothing. |
| `avpx/engine/memory/mem3dc.c` | The old debug tracker itself: it kept a record of every piece of memory asked for, with the file and line that asked. No build compiles it today. |

A good file to start with is `avpx/engine/memory/our_mem.cpp`.

## Good to know

- **Running out of memory stops the game in one place.** The comment in `our_mem.cpp` explains why: the game's code uses the
  memory it is given without checking the answer, so handing back "no memory" would make it write to the wrong place. Code
  that asks through `AllocateMem` can therefore count on getting memory, and does not need its own check.
- **Use `AllocateMem` and `DeallocateMem`, not the system's own calls.** That keeps the one stopping place above, and it lets
  the game tell the sound system when memory a sound still points into is about to go.
- **Pool memory is not freed piece by piece.** What comes from `PoolAllocateMem` lives until `ClearMemoryPool`, so it is only
  for things that live exactly as long as the level.
- A request bigger than one pool block, or one made after all 40 blocks are taken, is given memory of its own outside the
  blocks and freed with them. The log says when that happens.
- `mempool.h` can switch the pool off (`USE_LEVEL_MEMORY_POOL`); then `PoolAllocateMem` is simply `AllocateMem`.
- The exit code for "out of memory" is `OUT_OF_MEMORY_EXIT_CODE`, defined at the top of `our_mem.cpp`.
