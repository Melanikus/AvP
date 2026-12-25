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

// VertexDeclaration.h: how one corner of a buffer is laid out: which parts it has (place, colour, picture places, normal), of what kind, and where each starts.
// WITHOUT IT the renderer could not tell what the bytes of a buffer mean. Parts are added one at a time (Add), then the renderer makes its own copy (Create).
// READ FIRST: vertexElement, then Add.

#ifndef _VertexDeclaration_h_
#define _VertexDeclaration_h_

#include "renderer.h"
#include <stdint.h>
#include <vector>

// The kinds of number a corner's part can be named as. VertexDeclaration::Add gives a size only to 1 to 4 floats, a colour and 4 whole 16-bit numbers; any other kind stops a debug build.
enum VD_TYPE
{
	VDTYPE_FLOAT1,
	VDTYPE_FLOAT2,
	VDTYPE_FLOAT3,
	VDTYPE_FLOAT4,

	VDTYPE_COLOR,

	VDTYPE_UBYTE4,
	VDTYPE_SHORT2,
	VDTYPE_SHORT4,

	VDTYPE_UBYTE4N,
	VDTYPE_SHORT2N,
	VDTYPE_SHORT4N,
	VDTYPE_USHORT2N,
	VDTYPE_USHORT4N,
	VDTYPE_UDEC3,
	VDTYPE_DEC3N,
	VDTYPE_FLOAT16_2,
	VDTYPE_FLOAT16_4,
	VDTYPE_UNUSED
};

// How the card reads a part: only the default is used
enum VD_METHOD
{
	VDMETHOD_DEFAULT
};

// What a part of a corner is for: its place, its normal, a picture place, a colour and the rest. A shader reads the part with the same use.
enum VD_USAGE
{
	VDUSAGE_POSITION,
	VDUSAGE_BLENDWEIGHT,
	VDUSAGE_BLENDINDICES,
	VDUSAGE_NORMAL,
	VDUSAGE_PSIZE,
	VDUSAGE_TEXCOORD,
	VDUSAGE_TANGENT,
	VDUSAGE_BINORMAL,
	VDUSAGE_TESSFACTOR,
	VDUSAGE_POSITIONT,
	VDUSAGE_COLOR,
	VDUSAGE_FOG,
	VDUSAGE_DEPTH,
	VDUSAGE_SAMPLE
};

// One part of a corner: which stream it is in, where it starts, what it is for (and which of that use), how the card reads it and its kind
struct vertexElement
{
	uint16_t	stream;     // Stream index
	uint16_t	offset;     // Offset in the stream in bytes
	VD_USAGE	usage;
	VD_METHOD	method;
	VD_TYPE		type;
	uint8_t		usageIndex; // Semantic index
};

// The layout of a corner: its parts in order, made once and set before a draw. The renderer keeps its own copy, so the list here is forgotten when it is made.
class VertexDeclaration
{
	private:
		uint32_t offset;

	public:
		VertexDeclaration();   // an empty layout, not yet made
		// Lets the layout go (the renderer's copy)
		~VertexDeclaration();

		// members
		std::vector<vertexElement> elements;
		r_vertexDeclaration	declaration;

#ifdef _XBOX
		std::vector<DWORD> d3dElement;
#endif

		// functions
		void Add(uint16_t stream, VD_TYPE type, VD_METHOD method, VD_USAGE usage, uint8_t usageIndex);
		// Asks the renderer to make the layout from the parts added; false for none, or when the renderer refuses. The list of parts is then forgotten.
		bool Create();
		// Makes this the layout the next draws read corners by
		bool Set();
		// Lets the renderer's copy go; safe when the card never made it, and a second time
		bool Release();
};

#endif
