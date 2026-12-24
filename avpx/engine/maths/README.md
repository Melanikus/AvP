# avpx/engine/maths: the game's sums

This folder holds the maths the rest of the game calls: vectors (a direction or a place as three numbers), matrices (a turn
written as nine numbers), angles, and random numbers. The 1999 code does nearly all of it in whole numbers, called fixed
point: 65536 stands for 1.0, and a full circle is 4096 steps, looked up in tables.

| File | What it does |
|---|---|
| `avpx/engine/maths/maths.cpp` | The main set: dot and cross products, distances, copying and adding vectors, multiplying matrices, turning a vector by a matrix, Euler angles (three turns) to a matrix and back, `ArcSin`, `ArcCos` and `ArcTan`, and whether a point is inside a polygon. |
| `avpx/engine/maths/mathline.cpp`, `inline.h` | The fixed-point basics: `MUL_FIXED` and `DIV_FIXED` multiply and divide two fixed-point numbers, plus 64-bit helpers and a whole-number square root. `inline.h` declares them, and holds `min` and `max`. |
| `avpx/engine/maths/plspecfn.cpp` | More vector maths: `Normalise` (keep a direction, make its length one), `Magnitude` (a vector's length), `RotVect`, and comparisons of 64-bit numbers. |
| `avpx/engine/maths/tables.cpp`, `tables.h` | The tables: sine and cosine with 4096 entries each, arcsine and arccosine, and a 256-entry arctangent. Almost all of this long file is numbers. |
| `avpx/engine/maths/circle_tables.h`, `arctan_index.h` | Safe ways into those tables: any angle is wrapped round the circle before it is looked up, and the arctangent's place in its table is worked out in 64 bits, so no number can read outside a table. |
| `avpx/engine/maths/normalise.h` | The sums behind `Normalise`, made safe for a vector of no length (0, 0, 0): it stays a vector of nothing and is never divided by zero. |
| `avpx/engine/maths/real_numbers.h` | Tells a real number from "not a number" (NaN) and from infinity by looking at its bits (`IsRealNumber`, `IsNaN`). |
| `avpx/engine/maths/fast_random.cpp`, `fast_random.h` | The game's random numbers. `FastRandom` starts from the clock, so no two runs are alike. `SeededFastRandom` starts from a given seed, so two machines with the same seed draw the same numbers. |
| `avpx/engine/maths/sphere.cpp`, `sphere.h` | `Generate_Sphere` makes the corner points and triangles of a ball, which the particle effects and the drawing code use. |
| `avpx/engine/maths/polygon_facing.h` | Works out which way a polygon faces from all of its triangles, not only its first three corners. |
| `avpx/engine/maths/view_ways.h` | Turns a place or a direction of the level's world into the eye's view, and a direction of the view back into the world. |

A good file to start with is `avpx/engine/maths/maths.cpp`; for the newer, explained style, read `circle_tables.h`.

## Good to know

- **Fixed point.** A value such as 32768 means one half. Two such numbers cannot simply be multiplied, because the answer would
  be 65536 times too big; `MUL_FIXED` does it properly. `ONE_FIXED` is defined in `avpx/engine/core/system.h`.
- **Angles.** 4096 steps make a circle, so 1024 is a right angle. Step 4096 is the same as step 0, and the tables have no entry
  for it: look an angle up through `circle_tables.h`, never straight from the table.
- **Checking for NaN.** Use `real_numbers.h` (`IsNaN`, `IsRealNumber`, `IsRealNumberFrom`), never `isnan()`, `isfinite()`, `x != x`
  or a comparison alone. Its comment explains that the release build lets the compiler assume no value is NaN: both compilers make
  `x == x` true, and at 64 bits a comparison with one can come out true. `tests/nan_guards_test.cpp` refuses the first three, and a
  NaN written as a value, anywhere in the game's code; a test that feeds a NaN is built with the game's flags (`/O2 /fp:fast`) and
  is run at both widths in CI.
- **`SeededFastRandom` must keep giving the same numbers.** In a network game every machine draws from it with the same seed
  and has to get the same answers. `tests/fast_random_test.cpp` checks that its numbers stay the ones they have always been.
- `plspecfn.cpp` is named for "platform specific functions", but what it holds today is ordinary vector maths.
- The small headers here (`circle_tables.h`, `arctan_index.h`, `normalise.h`, `real_numbers.h`, `polygon_facing.h`,
  `view_ways.h`) hold their code inline and need little or nothing from the rest of the game, so tests can run them alone.
