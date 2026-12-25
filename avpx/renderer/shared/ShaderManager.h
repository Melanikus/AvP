// Copyright (C) 2010 Barry Duncan. All Rights Reserved.
// The original author of this code can be contacted at: bduncan22@hotmail.com

// Redistribution and use in source and binary forms, with or without
// modification, are permitted provided that the following conditions are met:
//
// 1. Redistributions of source code must retain the above copyright notice,
//    this list of conditions and the following disclaimer.
//
// 2. Redistributions in binary form must reproduce the above copyright notice,
//    this list of conditions and the following disclaimer in the documentation
//    and/or other materials provided with the distribution.
//
// THIS SOFTWARE IS PROVIDED ``AS IS'' AND ANY EXPRESS OR IMPLIED WARRANTIES,
// INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND
// FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE
// DEVELOPERS AND CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
// SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
// PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS;
// OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
// WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
// OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
// ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

#ifndef _ShaderManager_h_
#define _ShaderManager_h_

#include "renderer.h"
#include <stdint.h>
#include <string>
#include <vector>
#include <utility>

const shaderID_t kNullShaderID = -1;   // the id of no shader: what a shader that could not be made, or was not found, is given
const effectID_t kNullEffectID = -1;   // the id of no effect

// SHADER_CONSTANT, the shader constant types, is in renderer.h, which names it first (Modified 2026-12-15 for the AvP port: gcc refuses an enum named
// before it is declared, which Visual C++ lets through)

// VertexShaderPool: the vertex shaders made for the effects, each found by its file's name and counted by how many effects use it. An id is
// its place on the list; a shader let go of keeps its place, marked not valid.
class VertexShaderPool
{
	private:
		shaderID_t currentSetShaderID;

	public:
		// A pool with no shader set on the card yet.
		VertexShaderPool()
		{
			currentSetShaderID = kNullShaderID;
		}

		~VertexShaderPool();   // takes the vertex shader off the card

		std::vector<r_VertexShader> shaderList;

		shaderID_t Add(r_VertexShader &newShader);   // adds a made shader and gives its id, or the id of a held one of the same name
		bool SetActive(int32_t shaderID);   // sets the shader on the card; false for an id not on the list, or one the card refused
		shaderID_t GetShaderByName(const std::string &shaderName);   // the id of a held shader of that name, or kNullShaderID
		void Remove(shaderID_t shaderID);   // one use fewer; at none the shader is let go of on the card and marked not valid
		// Counts one more use of a shader on the list; an id that isn't on it is refused, not counted outside the list. Added 2026-12-03
		// for the AvP port (tests/shader_manager_test.cpp).
		void AddRef(shaderID_t shaderID) { if (shaderID >= 0 && (size_t)shaderID < shaderList.size()) { shaderList[shaderID].refCount++; } }
		bool SetVertexShaderConstant(shaderID_t shaderID, uint32_t registerIndex, enum SHADER_CONSTANT type, const void *constantData);   // puts numbers in a register of the shader; false for an id not on the list or a shader let go of
		void Unset();   // forgets which shader is set, after the card is reset
};

// PixelShaderPool: the pixel shaders made for the effects, each found by its file's name and counted by how many effects use it. The same as VertexShaderPool, for pixel shaders.
class PixelShaderPool
{
	private:
		shaderID_t currentSetShaderID;

	public:
		// A pool with no shader set on the card yet.
		PixelShaderPool()
		{
			currentSetShaderID = kNullShaderID;
		}

		~PixelShaderPool();   // takes the pixel shader off the card

		std::vector<r_PixelShader> shaderList;

		shaderID_t Add(r_PixelShader &newShader);   // adds a made shader and gives its id, or the id of a held one of the same name
		bool SetActive(shaderID_t shaderID);   // sets the shader on the card; false for an id not on the list, or one the card refused
		shaderID_t GetShaderByName(const std::string &shaderName);   // the id of a held shader of that name, or kNullShaderID
		void Remove(shaderID_t shaderID);   // one use fewer; at none the shader is let go of on the card and marked not valid
		// Counts one more use of a shader on the list; an id that isn't on it is refused, not counted outside the list. Added 2026-12-03
		// for the AvP port (tests/shader_manager_test.cpp).
		void AddRef(shaderID_t shaderID) { if (shaderID >= 0 && (size_t)shaderID < shaderList.size()) { shaderList[shaderID].refCount++; } }
		bool SetPixelShaderConstant(shaderID_t shaderID, uint32_t registerIndex, enum SHADER_CONSTANT type, const void *constantData);   // puts numbers in a register of the shader; false for an id not on the list or a shader let go of
		void Unset();   // forgets which shader is set, after the card is reset
};

// effect_t: one effect: a vertex shader and a pixel shader used together, by their ids in the pools, under the effect's name.
struct effect_t
{
	bool isValid;
	std::string effectName;
	shaderID_t vertexShaderID;
	shaderID_t pixelShaderID;
};

// EffectManager: every effect the renderer draws with, by its id, and the two pools of shaders they are made of. An effect is added by its name and its two shaders' file names; a shader two effects name is made once and counted twice.
class EffectManager
{
	private:
		std::vector<effect_t> effectList;
		VertexShaderPool vsPool;
		PixelShaderPool  psPool;

	public:
		EffectManager();   // no effects yet
		~EffectManager();   // lets go of every effect's use of its shaders
		void Reset();   // after the card is reset: both pools forget which shader is set
		bool SetActive(effectID_t effectID);   // sets the effect's two shaders on the card and counts it for the frame; false for an id not on the list
		bool SetVertexShaderConstant(effectID_t effectID, uint32_t registerIndex, enum SHADER_CONSTANT type, const void *constantData);   // puts numbers in a register of the effect's vertex shader; false for an id not on the list
		bool SetPixelShaderConstant(effectID_t effectID, uint32_t registerIndex, enum SHADER_CONSTANT type, const void *constantData);   // puts numbers in a register of the effect's pixel shader; false for an id not on the list
		effectID_t Add(const std::string &effectName, const std::string &vertexShaderName, const std::string &pixelShaderName, class VertexDeclaration *vertexDeclaration);   // adds an effect and gives its id: see the .cpp
		void Remove(effectID_t effectID);   // lets go of the effect's use of its two shaders
};

#endif
