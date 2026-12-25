// snowSound.fxh: A NUMBER THAT CAN BE TRUSTED, for every shader of the snow's and the water's card and of their drawing. Written 2026-12-24 for the AvP port.
//
// WHY. The card's pictures are stepped from themselves and never read back. A number that is none (the result of 0 over 0, or of endless less endless), or one
// that is endless, written once into such a picture stays there for ever and spreads to its neighbours at every step, and nothing would see it. So every pass
// guards what it reads and what it writes. The guards were written as a test of a number against itself (`v == v`, false only for a number that is none). On
// 2026-12-23 the compiled code of every pass was read: BOTH shader compilers, the game's own and the newer one the files are checked with, had taken every such
// test out, as "always true". Not one guard was in the code the card ran.
//
// WHAT. A number is told by its RANGE, which both compilers keep: a number that is none is neither at least the least nor at most the most, and an endless one
// fails one of the two. SoundOr gives the number back when it is a real one no larger than anything a picture here could hold, else `instead`. The bad number
// sits only in the two tests: what is given back is the number itself or `instead`, never something worked out from the bad one (a bad number times 0 is still
// none). tests/compiled_shader_rows_test.cpp runs the game compiler's own code of every pass with a bad number in each picture in turn, under the harder
// reading of what a card does with one, and holds what is written to be real.
//
// FOR PIXEL SHADERS ONLY. A pixel shader has an instruction that picks one of two numbers, and the pick above is compiled to it. A vertex shader has none: the
// game's compiler makes the two tests a 0 or a 1 and MIXES the two numbers by it, so the bad number is worked with after all (a none times 0 is a none), and
// SoundOr gives back a none for a none (run on its own listing, 2026-12-24). A vertex shader that must guard a number writes a real branch, which the game's
// compiler keeps there and which gave `instead` for a none, for an endless number either way and for one past the most, in the same run:
//     float k = instead;
//     [branch] if (v >= -kSoundMost && v <= kSoundMost) { k = v; }
// No vertex shader calls this file's guard (two of them hold its text, through snowPools.fxh, and call nothing of it): tests/compiled_shader_rows_test.cpp
// reads every vertex shader, and the files it takes in, for a call.

#ifndef SNOW_SOUND_FXH
#define SNOW_SOUND_FXH

static const float kSoundMost = 1.0e30f;   // past any number a picture here holds (mm, mm a step, a cell's number): beyond it, either way, a number is not one

float SoundOr(float v, float instead)
{
    return (v >= -kSoundMost && v <= kSoundMost) ? v : instead;
}

// the same, nothing in its place
float Sound(float v)
{
    return SoundOr(v, 0.0f);
}

// WHETHER TWO WHOLE NUMBERS ARE THE SAME (a name, a side, a kind, a door's number), told by the RANGE of their difference, both ends asked as "at least" and
// "at most". NEVER WRITE IT abs(a - b) < e: the shader compilers make "less than" a pick on "at least" with its two answers the other way round, and a number
// that is none is not "at least" anything, so AGAINST A NONE "LESS THAN" COMES OUT TRUE. Found 2026-12-24 by a run of the doors' pass's own code: a door's
// face whose "other cell" was no number did not take itself for paired, and the cell under it took the face for its own all the same: 30 mm stayed on the
// face and 30 more arrived under it, each step. "At least" and "at most" against a none are both false, which is why the range holds (and SoundOr above).
// Every look that two cells name each other goes through this one function. In a vertex shader it is no guard either, for the same reason as SoundOr
bool Same(float a, float b)
{
    float d = a - b;
    return d >= -0.25f && d <= 0.25f;
}

#endif
