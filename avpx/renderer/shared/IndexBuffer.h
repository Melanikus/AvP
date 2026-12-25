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

// IndexBuffer.h: a buffer of index numbers (16 bits each, three to a triangle) for the renderer, with its room and how many are written. WITHOUT IT a list would have
// nowhere to put the order its corners are drawn in. The renderer makes the real buffer (R_CreateIndexBuffer); this is the game's handle to it.
//
// Modified 2026-11-04 for the AvP port:
//   a new buffer starts out holding no index numbers, instead of whatever number was in that memory

#ifndef _indexBuffer_h_
#define _indexBuffer_h_

#include <stdint.h>
#include "renderer.h"

// A buffer of index numbers (16 bits each) the renderer keeps for a list: the game writes them by locking it, and the renderer draws from it. Holds no index numbers when made.
class IndexBuffer
{
	public:
		// members
		r_IndexBuffer	_indexBuffer;
		uint32_t		_sizeInBytes;
		enum R_USAGE	_usage;
		bool			_isLocked;

		// constructor
		IndexBuffer():
			_capacity(0),
			_sizeInBytes(0),
			_usage(USAGE_DYNAMIC),
			_isLocked(false),
			_nIndices(0)
		{
		}

		// deconstructor
		~IndexBuffer()
		{
			Release();
		}

		// public functions
		bool Create(uint32_t capacity, enum R_USAGE usage);
		// Lets the renderer's buffer go
		bool Release();
		// Opens the whole buffer for writing and gives its place
		bool Lock(uint16_t **data);
		// Closes the buffer; what was written is sent on at the next draw that reads it
		bool Unlock();
		// Makes this the index buffer the next draws read from
		bool Set();
		// How many index numbers the buffer has room for
		uint32_t GetCapacity() const { return _capacity; }
		// How many index numbers have been written into it so far
		uint32_t GetSize()     const { return _nIndices; }
		// Sets how many index numbers the buffer holds
		void SetSize(uint32_t size);

	private:
		uint32_t _capacity;    // number of indices we can hold
		uint32_t _nIndices;    // number of indices in the buffer
};

#endif
