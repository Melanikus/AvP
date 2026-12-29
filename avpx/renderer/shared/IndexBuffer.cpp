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

// IndexBuffer.cpp: see IndexBuffer.h. Each call is passed on to the renderer's own (R_CreateIndexBuffer and the rest); this keeps the room and the count of index numbers.

#include "IndexBuffer.h"

// Makes this the index buffer the next draws read from, through the renderer
bool IndexBuffer::Set()
{
	return R_SetIndexBuffer(*this);
}

// Remembers the room (capacity index numbers of 2 bytes each) and how the buffer is used, and asks the renderer to make it; false when the renderer refuses
bool IndexBuffer::Create(uint32_t capacity, enum R_USAGE usage)
{
	_capacity = capacity;
	_usage = usage;

	_sizeInBytes = _capacity * sizeof(uint16_t);

	return R_CreateIndexBuffer(*this);
}

// Lets the renderer's buffer go
bool IndexBuffer::Release()
{
	return R_ReleaseIndexBuffer(*this);
}

// Opens the whole buffer for writing and gives its place, through the renderer
bool IndexBuffer::Lock(uint16_t **data)
{
	return R_LockIndexBuffer(*this, 0, 0, data, _usage);
}

// Closes the buffer, through the renderer
bool IndexBuffer::Unlock()
{
	return R_UnlockIndexBuffer(*this);
}

// Sets how many index numbers the buffer holds
void IndexBuffer::SetSize(uint32_t size)
{
	_nIndices = size;
}
