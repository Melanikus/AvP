# tests/render_math: our own matrix and vector maths against D3DX

Written 2026-12-15 for the AvP port (the Linux build).

`avpx/renderer/shared/render_math.h` and `avpx/renderer/shared/render_math.cpp` are the maths the renderer takes from D3DX (a matrix, a vector and a plane, and twelve functions), written as our
own so that the game builds where D3DX does not exist. `tests/render_math_test.cpp` is the test, and it runs everywhere (Windows and Linux, from the top of the
repository, like every test in `tests/`). Half of it checks what each function means (the identity, the order of a product, where a point lands), and half
compares our answers with D3DX's, bit for bit. This folder holds what that second half needs.

## What is here

| File | What it is |
| --- | --- |
| `golden-d3dx9_43.txt` | What D3DX answered, for each input of each function, as the bits of the floats. Written once on Windows. The first lines say which `d3dx9_43.dll` (version, SHA-256) and what kind of CPU. |
| `render_math_cases.h` | Makes the inputs: whole-number arithmetic only, so they are the same on every compiler and machine. The file above holds only the answers; the inputs are made again from the case number. Also the "fingerprint" of a CPU's reciprocal estimates, and the count of floats between two numbers. |
| `render_math_own_ops.h` | Runs one input through OUR functions. |
| `d3dx_ops.h`, `d3dx_ops.cpp` | Runs one input through D3DX. A file of its own, because D3DX's types and ours cannot be named in one file. Windows only. |
| `d3dx_golden_tool.cpp` | Runs both sides on Windows and says how far apart they are; with `--write --note "..."` it writes the golden file (its name is fixed: `tests/render_math/golden-d3dx9_43.txt`, from the top of the repository). |
| `build-d3dx-tool.sh` | Builds the tool with Visual Studio's compiler, 32-bit, as the game is. `AVP_LIBS` names the folder with D3DX's headers and `d3dx9.lib`. |

## What was found (2026-12-15)

D3DX was run for 1000 inputs of each function (the first cases are zeros and the largest and smallest floats; the projections start with the game's own call, 30 to
120 degrees, the usual screen shapes, planes at 64 and 1,000,000). Our code, built with gcc 32-bit on Linux (`-msse2 -mfpmath=sse -ffp-contract=off`, as the game),
gives D3DX's answer to the last bit in all of them, for all twelve functions. Getting there showed how D3DX works, and `render_math.cpp` says each in a comment:

* `R_MatrixMultiply`: a sum is `(p0 + p1) + (p2 + p3)` for the first and last rows and `((p0 + p1) + p2) + p3` for the two between them. Adding left to right everywhere was
  up to 128 floats away.
* `R_MatrixOrthoLH`, `R_MatrixPerspectiveFovLH`: the distance between the planes is taken in double precision, rounded once after the division. The cotangent is the cosine over the
  sine, each rounded to a float first.
* `R_Vec3Normalize`, `R_PlaneNormalize`, `R_Vec3TransformCoord`: D3DX multiplies by 1/sqrt or 1/w from the CPU's own estimate (`rsqrtss`, `rcpss`) with one step of Newton's
  method. A plain division was up to 4 (28 for the point) floats away. A vector of no length gives zeros; a point carried to w = 0 gives not-a-number.
* The estimates differ a little between makers of CPUs, so those three give D3DX's bits on a CPU that estimates as the one that wrote the file, and are a few floats away on
  another. The golden file carries the estimates of the CPU that wrote it (the `estimates` line); the test compares them with its own CPU's and asks for the bits where
  they are the same, and for no more than 8 floats where they are not. Written on an Intel CPU; an AMD one has not been tried.
* A build with no such CPU instruction (or one told `-DRENDER_MATH_NO_ESTIMATES`, which is how the test tries it) divides instead, and gives the same answers at the edges (zero, infinity); the test lets the three functions be up to 8 floats away there.
* D3DX's own inline functions (the dot product, the cross product, the plane's dot, the identity) are plain sums, and ours are the same sums.

Our code built with Microsoft's compiler for 32-bit Windows (`/O2 /arch:SSE2 /fp:precise`) also gives D3DX's bits for eleven functions; `R_Vec3Dot` is up to 17 floats away there, because that compiler
adds a float-returning sum in the x87 unit with more precision. The Windows game does not use our code (with `USE_D3D9` the same names are D3DX's own), so nothing there changes.

## To write the golden file again (Windows, only if D3DX's answers must be taken again)

```
AVP_LIBS=<folder with include/dxsdk-d3dx and lib/d3dx9.lib> bash tests/render_math/build-d3dx-tool.sh precise
<AVP_RENDER_MATH_OUT>/precise/d3dx_golden_tool.exe --write --note "what the file is, which dll, which CPU"
```
