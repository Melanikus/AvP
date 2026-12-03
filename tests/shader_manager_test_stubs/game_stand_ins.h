// What ShaderManager.cpp needs from the game's Direct3D side, made small enough for a test. Written 2026-12-03 for the AvP
// port.
//
// The compiler puts this ahead of everything else (/FI in the .args file). renderer.h pulls in d3_func.h, the game's Direct3D side, only for a
// Direct3D build, so here it never does; the two shader records ShaderManager keeps in its lists are stood in with the three fields it reads.
// Everything else the test needs (the R_ functions the lists call) is in shader_manager_test.cpp.

#ifndef SHADER_MANAGER_TEST_STAND_INS_H
#define SHADER_MANAGER_TEST_STAND_INS_H

#include <stdint.h>
#include <string>

struct r_VertexShader
{
	bool isValid;
	int32_t refCount;
	std::string shaderName;
};

struct r_PixelShader
{
	bool isValid;
	int32_t refCount;
	std::string shaderName;
};

#endif
