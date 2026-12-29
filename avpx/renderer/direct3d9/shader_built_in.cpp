// The game's shaders, compiled while it was built (shader_built_in.h says how they're used). Written 2026-12-12 for the AvP port.
//
// shader_built_in_data.h isn't in the repository: tools/shader_bake writes it into the build's own folder each time the game is built
// (projects/windows/AvP.vcxproj, target BakeShaders), from the shaders folder. Only the game has this file; the level editor has no built-in
// shaders, and compiles them from its own text.

#include "shader_built_in.h"
#include "shader_built_in_data.h"

// BuiltInShaders: the list of shaders compiled at the build, and in *count how many there are.
const BuiltInShader *BuiltInShaders(size_t *count)
{
	*count = sizeof(kBuiltInShaderList) / sizeof(kBuiltInShaderList[0]);
	return kBuiltInShaderList;
}
