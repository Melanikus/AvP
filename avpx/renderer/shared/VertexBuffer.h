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
// THIS SOFTWARE IS PROVIDED ''AS IS'' AND ANY EXPRESS OR IMPLIED WARRANTIES,
// INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND
// FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE
// DEVELOPERS AND CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
// SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
// PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS;
// OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
// WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
// OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
// ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

// VertexBuffer.h: a buffer of corners (vertices) for the renderer, with its room and how many corners are written. WITHOUT IT a list would have nowhere to put the
// corners the game finds. The renderer makes the real buffer (R_CreateVertexBuffer); this is the game's handle to it. READ FIRST: Create, Lock and SetSize.
//
// Modified 2026-11-04 for the AvP port:
//   a new buffer starts out holding no corners, instead of whatever number was in that memory

#ifndef _VertexBuffer_h_
#define _VertexBuffer_h_

#include "renderer.h"

// A buffer of corners (vertices) the renderer keeps for a list: the game writes corners into it by locking it, and the renderer draws from it. Holds no corners when made.
class VertexBuffer
{
	public:
		r_VertexBuffer	_vertexBuffer;
		uint32_t		_sizeInBytes;
		enum R_USAGE	_usage;
		uint32_t		_stride;
		bool			_isLocked;

		// constructor
		VertexBuffer():
			_capacity(0),
			_sizeInBytes(0),
			_usage(USAGE_DYNAMIC),
			_stride(0),
			_isLocked(false),
			_nVerts(0)
		{
		}

		// deconstructor
		~VertexBuffer()
		{
			Release();
		}

		// public functions
		bool Create(uint32_t capacity, uint32_t stride, enum R_USAGE usage);
		// Lets the renderer's buffer go
		bool Release();
		// Opens the whole buffer for writing and gives its place
		bool Lock(void **data);
		// Closes the buffer; what was written is sent on at the next draw that reads it
		bool Unlock();
		// Makes this the buffer the next draws read corners from
		bool Set();
		// Declared and never written: nothing defines it
		bool Draw();
		// How many corners the buffer has room for
		uint32_t GetCapacity() const { return _capacity; }
		// How many corners have been written into it so far
		uint32_t GetSize()     const { return _nVerts; }
		// Sets how many corners the buffer holds
		void SetSize(uint32_t size);

	private:
		uint32_t _capacity;    // number of vertices we can hold
		uint32_t _nVerts;      // number of vertices in the buffer
};

#endif
