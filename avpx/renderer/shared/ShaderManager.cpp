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

// ShaderManager.cpp: the game's lists of its compiled shaders and of its effects. An effect is one vertex shader and one pixel shader drawn together,
// asked for by name (renderer/shared/render_start.cpp makes them all at the start). Each shader file is made once and shared by every effect that names
// it, counted so it is let go of with its last use; and an id that names nothing on a list (an effect that never compiled, on a card that refused it or
// with a shader file changed in the game folder) is refused by every setter, so it never reads past a list. Without it each effect would compile its own
// copy of a shared shader. READ FIRST: EffectManager::Add, then the pools' SetActive and constant setters. The card's own calls are the renderer's
// (renderer/direct3d9/d3_func.cpp R_CreateVertexShader and the rest).

#include "ShaderManager.h"
#include "frame_timing.h"
#include <vector>
#include "console.h"
#include <sstream>

// VertexShaderPool::~VertexShaderPool: takes the vertex shader off the card.
VertexShaderPool::~VertexShaderPool()
{
	R_UnsetVertexShader();
}

// add an already created vertexShader_t struct to our pool.
shaderID_t VertexShaderPool::Add(r_VertexShader &newShader)
{
	// see if it already exists, and return the ID to it if it does
	shaderID_t shaderID = GetShaderByName(newShader.shaderName);

	if (shaderID != kNullShaderID)
	{
		return shaderID;
	}

	// it's not in the list, add it
	this->shaderList.push_back(newShader);

	// it's at the end, so our ID is the last array position
	shaderID = this->shaderList.size() - 1;

	return shaderID;
}

// remove the shader at ID position passed in
void VertexShaderPool::Remove(shaderID_t shaderID)
{
	// An id that isn't on the list is refused, not counted down and let go of outside the list. No caller gives one today. Added
	// 2026-12-03 for the AvP port (tests/shader_manager_test.cpp).
	if (shaderID < 0 || (size_t)shaderID >= shaderList.size())
	{
		return;
	}

/*
	std::stringstream ss;
	ss << "about to remove vertex shader " << shaderList[shaderID].shaderName << " with id " << shaderID << " and refcount " << shaderList[shaderID].refCount << std::endl;
	OutputDebugString(ss.str().c_str());
*/
	shaderList[shaderID].refCount--;
	if (shaderList[shaderID].refCount <= 0)
	{
/*
		ss.str("");
		ss << "removing shader " << shaderList[shaderID].shaderName << std::endl;
		OutputDebugString(ss.str().c_str());
*/
		R_ReleaseVertexShader(shaderList[shaderID]);

		this->shaderList[shaderID].isValid = false;
	}
}

// set the shader as active (eg SetVertexShader() in D3D)
bool VertexShaderPool::SetActive(shaderID_t shaderID)
{
	// An id that isn't on the list (kNullShaderID: an effect or shader that never compiled, on a card that refuses one or with a shader
	// file changed in the game folder) is refused, not read past the list's end: that was a crash at its first use. Added 2026-12-03
	// for the AvP port (tests/shader_manager_test.cpp).
	if (shaderID < 0 || (size_t)shaderID >= shaderList.size())
	{
		return false;
	}

/* FIXME
	if (this->currentSetShaderID == shaderID) // already set
	{
		return true;
	}
*/
	if (R_SetVertexShader(shaderList[shaderID]))
	{
		currentSetShaderID = shaderID;
		return true;
	}

	return false;
}

// call this when we reset render device, to force shaders to re-set on next frame draw
void VertexShaderPool::Unset()
{
	this->currentSetShaderID = kNullShaderID;
}

// pass a shader name in and see if it exists in the list. If it does, return
// the position ID of that shader. Otherwise, return nullID to signify it's not
// in the list (so we can then add it).
// ONLY A SHADER THAT IS STILL HELD IS FOUND. One that was let go of (Remove: its last use gone, or made for an effect whose other shader failed) keeps its
// place and its name on the list, marked not valid, and the card's object behind it is gone. Found by its name, it was handed to the next effect that named
// the same file, which was added as valid and drew with a shader that no longer exists (and a constant set on it reached a constant table that is gone).
// So a name that was let go of is not found, and the caller makes the shader again (tests/shader_manager_test.cpp)
shaderID_t VertexShaderPool::GetShaderByName(const std::string &shaderName)
{
	for (uint32_t i = 0; i < this->shaderList.size(); i++)
	{
		if (this->shaderList[i].isValid && this->shaderList[i].shaderName == shaderName)
		{
			return i;
		}
	}

	return kNullShaderID;
}

// VertexShaderPool::SetVertexShaderConstant: puts numbers (an int, a float, three, four or a matrix) in a register of the shader (R_SetVertexShaderConstant). False for an id not on the list or a shader let go of.
bool VertexShaderPool::SetVertexShaderConstant(shaderID_t shaderID, uint32_t registerIndex, enum SHADER_CONSTANT type, const void *constantData)
{
	// An id that isn't on the list (kNullShaderID: an effect or shader that never compiled, on a card that refuses one or with a shader
	// file changed in the game folder) is refused, not read past the list's end: that was a crash at its first use. Added 2026-12-03
	// for the AvP port (tests/shader_manager_test.cpp).
	// A shader that was let go of (not valid: GetShaderByName says why) is refused too: it has no constant table left to set a number in
	if (shaderID < 0 || (size_t)shaderID >= shaderList.size() || !shaderList[shaderID].isValid)
	{
		return false;
	}

	return R_SetVertexShaderConstant(shaderList[shaderID], registerIndex, type, constantData);
}

// PixelShaderPool::~PixelShaderPool: takes the pixel shader off the card.
PixelShaderPool::~PixelShaderPool()
{
	R_UnsetPixelShader();
}

// add an already created pixelShader_t struct to our pool.
shaderID_t PixelShaderPool::Add(r_PixelShader &newShader)
{
	// see if it already exists, and return the ID to it if it does
	shaderID_t shaderID = GetShaderByName(newShader.shaderName);

	if (shaderID != kNullShaderID)
	{
		return shaderID;
	}

	// it's not in the list, add it
	this->shaderList.push_back(newShader);

	// it's at the end, so our ID is the last array position
	shaderID = this->shaderList.size() - 1;

	return shaderID;
}

// remove the shader at ID position passed in
void PixelShaderPool::Remove(shaderID_t shaderID)
{
	// An id that isn't on the list is refused, not counted down and let go of outside the list. No caller gives one today. Added
	// 2026-12-03 for the AvP port (tests/shader_manager_test.cpp).
	if (shaderID < 0 || (size_t)shaderID >= shaderList.size())
	{
		return;
	}

/*
	std::stringstream ss;
	ss << "about to remove pixel shader " << shaderList[shaderID].shaderName << " with id " << shaderID << " and refcount " << shaderList[shaderID].refCount << std::endl;
	OutputDebugString(ss.str().c_str());
*/
	shaderList[shaderID].refCount--;
	if (shaderList[shaderID].refCount <= 0)
	{
/*
		ss.str("");
		ss << "removing shader " << shaderList[shaderID].shaderName << std::endl;
		OutputDebugString(ss.str().c_str());
*/
		R_ReleasePixelShader(shaderList[shaderID]);

		this->shaderList[shaderID].isValid = false;
	}
}

// set the shader as active (eg SetPixelShader() in D3D)
bool PixelShaderPool::SetActive(shaderID_t shaderID)
{
	// An id that isn't on the list (kNullShaderID: an effect or shader that never compiled, on a card that refuses one or with a shader
	// file changed in the game folder) is refused, not read past the list's end: that was a crash at its first use. Added 2026-12-03
	// for the AvP port (tests/shader_manager_test.cpp).
	if (shaderID < 0 || (size_t)shaderID >= shaderList.size())
	{
		return false;
	}

/* FIXME
	if (this->currentSetShaderID == shaderID) // already set
	{
		return true;
	}
*/
	if (R_SetPixelShader(this->shaderList[shaderID]))
	{
		currentSetShaderID = shaderID;
		return true;
	}

	return false;
}

// call this when we reset render device, to force shaders to re-set on next frame draw
void PixelShaderPool::Unset()
{
	this->currentSetShaderID = kNullShaderID;
}

// pass a shader name in and see if it exists in the list. If it does, return
// the position ID of that shader. Otherwise, return nullID to signify it's not
// in the list (so we can then add it).
// ONLY A SHADER THAT IS STILL HELD IS FOUND. One that was let go of (Remove: its last use gone, or made for an effect whose other shader failed) keeps its
// place and its name on the list, marked not valid, and the card's object behind it is gone. Found by its name, it was handed to the next effect that named
// the same file, which was added as valid and drew with a shader that no longer exists (and a constant set on it reached a constant table that is gone).
// So a name that was let go of is not found, and the caller makes the shader again (tests/shader_manager_test.cpp)
shaderID_t PixelShaderPool::GetShaderByName(const std::string &shaderName)
{
	for (uint32_t i = 0; i < this->shaderList.size(); i++)
	{
		if (this->shaderList[i].isValid && this->shaderList[i].shaderName == shaderName)
		{
			return i;
		}
	}

	return kNullShaderID;
}

// PixelShaderPool::SetPixelShaderConstant: the same for a pixel shader (R_SetPixelShaderConstant).
bool PixelShaderPool::SetPixelShaderConstant(shaderID_t shaderID, uint32_t registerIndex, enum SHADER_CONSTANT type, const void *constantData)
{
	// An id that isn't on the list (kNullShaderID: an effect or shader that never compiled, on a card that refuses one or with a shader
	// file changed in the game folder) is refused, not read past the list's end: that was a crash at its first use. Added 2026-12-03
	// for the AvP port (tests/shader_manager_test.cpp).
	// A shader that was let go of (not valid: GetShaderByName says why) is refused too: it has no constant table left to set a number in
	if (shaderID < 0 || (size_t)shaderID >= shaderList.size() || !shaderList[shaderID].isValid)
	{
		return false;
	}

	return R_SetPixelShaderConstant(shaderList[shaderID], registerIndex, type, constantData);
}


// Effect Manager
EffectManager::EffectManager()
{
}

// EffectManager::~EffectManager: lets go of every effect's use of its shaders.
EffectManager::~EffectManager()
{
	// clear the list
	for (uint32_t i = 0; i < effectList.size(); i++)
	{
		Remove(i);
	}
}

// EffectManager::Reset: after the card is reset, both pools forget which shader is set, so the next effect sets its own.
void EffectManager::Reset()
{
	vsPool.Unset();
	psPool.Unset();
}

// EffectManager::SetActive: sets the effect's two shaders on the card and counts the effect for the frame's timing (FrameTiming_NoteEffectUsed). False for an id not on the list.
bool EffectManager::SetActive(effectID_t effectID)
{
	// An id that isn't on the list (kNullShaderID: an effect or shader that never compiled, on a card that refuses one or with a shader
	// file changed in the game folder) is refused, not read past the list's end: that was a crash at its first use. Added 2026-12-03
	// for the AvP port (tests/shader_manager_test.cpp).
	if (effectID < 0 || (size_t)effectID >= effectList.size())
	{
		return false;
	}

	FrameTiming_NoteEffectUsed((uint32_t)effectID, effectList[effectID].effectName.c_str());

	vsPool.SetActive(effectList[effectID].vertexShaderID);
	psPool.SetActive(effectList[effectID].pixelShaderID);
	return true;
}

// EffectManager::SetVertexShaderConstant: puts numbers in a register of the effect's vertex shader. False for an id not on the list.
bool EffectManager::SetVertexShaderConstant(effectID_t effectID, uint32_t registerIndex, enum SHADER_CONSTANT type, const void *constantData)
{
	// An id that isn't on the list (kNullShaderID: an effect or shader that never compiled, on a card that refuses one or with a shader
	// file changed in the game folder) is refused, not read past the list's end: that was a crash at its first use. Added 2026-12-03
	// for the AvP port (tests/shader_manager_test.cpp).
	if (effectID < 0 || (size_t)effectID >= effectList.size())
	{
		return false;
	}

	return vsPool.SetVertexShaderConstant(effectList[effectID].vertexShaderID, registerIndex, type, constantData);
}

// EffectManager::SetPixelShaderConstant: puts numbers in a register of the effect's pixel shader. False for an id not on the list.
bool EffectManager::SetPixelShaderConstant(effectID_t effectID, uint32_t registerIndex, enum SHADER_CONSTANT type, const void *constantData)
{
	// An id that isn't on the list (kNullShaderID: an effect or shader that never compiled, on a card that refuses one or with a shader
	// file changed in the game folder) is refused, not read past the list's end: that was a crash at its first use. Added 2026-12-03
	// for the AvP port (tests/shader_manager_test.cpp).
	if (effectID < 0 || (size_t)effectID >= effectList.size())
	{
		return false;
	}

	return psPool.SetPixelShaderConstant(effectList[effectID].pixelShaderID, registerIndex, type, constantData);
}

// EffectManager::Remove: lets go of the effect's use of its two shaders.
void EffectManager::Remove(effectID_t effectID)
{
	// An id that isn't on the list is refused, rather than reading its two shader ids from outside the list and letting go of what they
	// name. No caller gives one today (only the destructor lets go, of each effect on the list). Added 2026-12-03 for the AvP port
	// (tests/shader_manager_test.cpp).
	if (effectID < 0 || (size_t)effectID >= effectList.size())
	{
		return;
	}

	// remove VS if required
	vsPool.Remove(effectList[effectID].vertexShaderID);

	// remove PS if required
	psPool.Remove(effectList[effectID].pixelShaderID);
}

// EffectManager::Add: an effect already held under the name is given again. Otherwise each of its two shaders is found by its file's name in its pool, or made (R_CreateVertexShader, R_CreatePixelShader) and added; both are counted one more use, and the effect takes a free place on the list or the end. Gives kNullShaderID when either shader cannot be made.
effectID_t EffectManager::Add(const std::string &effectName, const std::string &vertexShaderName, const std::string &pixelShaderName, VertexDeclaration *vertexDeclaration)
{
	shaderID_t vertexID = kNullShaderID;
	shaderID_t pixelID  = kNullShaderID;
	effectID_t effectID = kNullEffectID;

	// see if we already have an effect with that name
	for (size_t i = 0; i < this->effectList.size(); i++)
	{
		if ((effectList[i].effectName == effectName) && effectList[i].isValid)
		{
			Con_PrintMessage("Effect " + effectName + " already in use. reusing");
			return i;
		}

		// while we're here, lets just grab a free slot to use later if needed
		if (effectList[i].isValid == false)
		{
			effectID = i;
		}
	}

	// see if the vertex shader is already loaded.
	vertexID = vsPool.GetShaderByName(vertexShaderName);

	// load a vertex shader if required
	bool vertexMadeHere = false;   // made for this effect just now: let go of again if the effect's pixel shader can't be made (below)

	if (vertexID == kNullShaderID) // we have no slot or we don't already exist
	{
		r_VertexShader newVertexShader;
		newVertexShader.isValid  = false;
		newVertexShader.refCount = 0;

		if (R_CreateVertexShader(vertexShaderName, newVertexShader, vertexDeclaration))
		{
			// ok, store it
			newVertexShader.isValid = true;
			newVertexShader.shaderName = vertexShaderName;

			vertexID = vsPool.Add(newVertexShader);
			vertexMadeHere = true;
		}
		else
		{
			// we errored out in R_CreateVertexShader()
			return kNullShaderID;
		}
	}

	// see if the pixel shader is already loaded.
	pixelID = psPool.GetShaderByName(pixelShaderName);

	// load the pixel shader if required
	if (pixelID == kNullShaderID) // we have no slot or we don't already exist
	{
		r_PixelShader newPixelShader;
		newPixelShader.isValid  = false;
		newPixelShader.refCount = 0;

		if (R_CreatePixelShader(pixelShaderName, newPixelShader))
		{
			// ok, store it
			newPixelShader.isValid = true;
			newPixelShader.shaderName = pixelShaderName;

			pixelID = psPool.Add(newPixelShader);
		}
		else
		{
			// we errored out in R_CreatePixelShader(). A vertex shader made just now for this effect has no use: it is let go of, not left on the list
			// until the game ends (a card that takes a vertex shader and refuses its pixel shader, as one that is too long for it). One that another
			// effect uses stays
			if (vertexMadeHere)
			{
				vsPool.Remove(vertexID);
			}

			return kNullShaderID;
		}
	}

	// now the effect itself
	effect_t newEffect;
	newEffect.isValid        = true;
	newEffect.effectName     = effectName;
	newEffect.vertexShaderID = vertexID;
	newEffect.pixelShaderID  = pixelID;

	// before we add it, increment reference counters
	vsPool.AddRef(vertexID);
	psPool.AddRef(pixelID);

	// do we already have an effect slot?
	if (effectID != kNullShaderID)
	{
		effectList[effectID] = newEffect;
		return effectID;
	}
	else // no slot, add to end of list
	{
		effectList.push_back(newEffect);
		return effectList.size() - 1;
	}

	// if we get here.. I dunno
	return kNullShaderID;
}
