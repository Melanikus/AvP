// The game's shaders, compiled while it was built. Written 2026-12-12 by Melanikus for the AvP port.
//
// tools/shader_bake compiles every .vsh and .psh of the shaders folder while the game is built, and avpx/renderer/direct3d9/shader_built_in.cpp keeps the
// code inside AvPx.exe. The game hands the list to the renderer at its start (R_SetBuiltInShaders, renderer.h), and the renderer uses a
// shader's built-in code only when every file it was made from is still the same, by SHA-256 (avpx/renderer/direct3d9/d3_func.cpp, TakeTheBuiltInShader).
// Otherwise it compiles the shader from its text, as it always did.

#ifndef SHADER_BUILT_IN_H
#define SHADER_BUILT_IN_H

#include <stddef.h>

// One file a built-in shader was made from: its name in the shaders folder, and the SHA-256 of its bytes when the game was built
struct BuiltInShaderFile
{
	const char *name;
	unsigned char sha256[32];
};

// One shader, as the build compiled it
struct BuiltInShader
{
	const char *name;                 // its file in the shaders folder, as the game asks for it ("decal.psh")
	const char *profile;              // the profile it was compiled for ("ps_2_0"): the game's own, from shader_model.h
	const BuiltInShaderFile *files;   // the shader's own file first, then each file it includes
	size_t fileCount;
	const unsigned char *code;        // the compiled code, as D3DXCompileShaderFromFile gives it
	size_t codeBytes;
};

// The game's built-in shaders, and how many there are (shader_built_in.cpp)
const BuiltInShader *BuiltInShaders(size_t *count);

#endif
