# Technical lessons from this code

Each was learned by being wrong first.

## The graphics card

- **The game's shaders are compiled by the old Direct3D 9 compiler** (D3DX), at build time and again at start when a shader file in
  the game's folder has changed. A newer compiler accepting a shader proves nothing about this one: test the listing THIS compiler
  produces, run against the same sums done on the processor. It once dropped one of four terms of a sum, and once took minutes on
  one shader.
- **A comparison against "not a number" can come out true** in a compiled pixel shader, so `x < limit` is no guard. Tell a real number
  from a broken one by a range checked from both sides, or by its bits. A vertex shader has no real branch: both sides of a choice are
  computed and mixed by 0 or 1, so a guard must hold for both.
- **Send data up; never read back** in the running game. A read-back makes the processor wait for the card. Reading back to measure is
  fine in a developer's tool.
- **A picture-sized step on the card has a cost per pass,** not per pixel alone: fewer passes that each do more beat many that each do
  one thing. Count passes a frame, and time each one with the frame's own clock.

## Numbers on the processor

- **The release build uses fast floating point,** under which a check for "not a number" written as a comparison can be removed.
  Such checks are made on the number's bits (`avpx/engine/maths/real_numbers.h`), and tested at both 32 and 64 bits: some held at one
  width and failed at the other.
- **A limit on the game's own numbers comes from the sums, never from a comment,** and a test pins it. A limit taken from a comment
  once removed a thousand real cells of snow from a level.

## Hostile input

- Outside is everything the running game did not make: the level's file, saved games, the settings file, the shader files in the game
  folder, the network, a device's answer. Each length, count and index from outside is measured before use, and each refusal has a test
  that names its reason.

## Shapes and meshes

- **Two polygons that share an edge each cut it on their own,** and a level's corners sit a fraction of a millimetre off each other's
  edges, so the cut points disagree and leave hairline gaps. Patching the gap-closing passes did not end it. Making the floors agree on
  their shared edges once, before any cut, did: on 300 random test levels the open edges went from 306 to 0.
- **One source of truth per feature.** When a method changes, every pass that reads it moves with it, in the same change. Two ways of
  doing one thing, running side by side, are how seams appear.

## The repository

- **Tests read the game's source as text,** letter for letter (and the mutation lists in `tests/takeouts/` change those lines on
  purpose, to prove the tests would notice). A change to a line a test reads changes that test in the same commit.
- **The code files have Windows line ends.** A tool that rewrites them changes every line of the file; look at the size of the diff.
- **A screenshot made on the game's thread stalls the game** for as long as its compression takes (0.2 to 1.2 seconds a picture here).
  Freezes that line up with a tester's marks are the marks.
