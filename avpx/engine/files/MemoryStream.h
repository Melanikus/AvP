// Copyright (C) 2011 Barry Duncan. All Rights Reserved.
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

#ifndef _MemoryStream_h_
#define _MemoryStream_h_

#include <stddef.h>   // size_t (added 2026-12-15 for the AvP port: Microsoft's <stdint.h> brings it in, gcc's does not)
#include <stdint.h>

// A reader over a stretch of memory: it takes numbers and bytes from where it is and moves on.
class MemoryReadStream
{
	public:
		MemoryReadStream(uint8_t *buffer, size_t size);   // makes a reader over size bytes from buffer, starting at the first
		// Does nothing: the stretch of memory belongs to the caller.
		~MemoryReadStream();

		// Takes one byte from the place and moves on.
		uint8_t  GetByte();
		// Takes a 16-bit number stored with its smaller byte first and moves on.
		uint16_t GetUint16LE();
		// Takes a 16-bit number stored with its bigger byte first and moves on.
		uint16_t GetUint16BE();
		// Takes a 32-bit number stored with its smallest byte first and moves on.
		uint32_t GetUint32LE();
		// Takes a 32-bit number stored with its biggest byte first and moves on.
		uint32_t GetUint32BE();
		// Takes a 64-bit number stored with its smallest byte first and moves on.
		uint64_t GetUint64LE();
		// Takes a 64-bit number stored with its biggest byte first and moves on.
		uint64_t GetUint64BE();
		// Gives the byte at the place without moving on.
		uint8_t  PeekByte();
		// How many bytes the place is from the start.
		size_t   GetBytesRead();
		// Copies up to nBytes from the stream into buffer and gives how many were copied, never more than are left to the end of the stretch. 0 if there is no buffer.
		size_t   GetBytes(void *buffer, size_t nBytes);
		// Moves the place on by nBytes.
		void     SkipBytes(size_t nBytes);

	private:
		size_t   _size;
		uint8_t *_start;
		uint8_t *_currentOffset;
		uint8_t *_end;
};

// A writer into a stretch of memory: it puts numbers and bytes where it is and moves on.
class MemoryWriteStream
{
	public:
		MemoryWriteStream(uint8_t *buffer, size_t size);   // makes a writer into size bytes at buffer, starting at the first
		// Does nothing: the stretch of memory belongs to the caller.
		~MemoryWriteStream();

		// Writes one byte.
		void  PutByte(uint8_t v);
		// Writes a 16-bit number with its smaller byte first.
		void PutUint16LE(uint16_t v);
		// Writes a 16-bit number with its bigger byte first.
		void PutUint16BE(uint16_t v);
		// Writes a 32-bit number with its smallest byte first.
		void PutUint32LE(uint32_t v);
		// Writes a 32-bit number with its biggest byte first.
		void PutUint32BE(uint32_t v);
		// Writes a 64-bit number with its smallest byte first.
		void PutUint64LE(uint64_t v);
		// Writes a 64-bit number with its biggest byte first.
		void PutUint64BE(uint64_t v);
		// How many bytes the place is from the start, which is how many have been written.
		size_t GetBytesWritten();
		// Copies up to nBytes from buffer into the stream, never more than there is room for to the end of the stretch, and gives how many were copied. 0 if there is no buffer.
		size_t PutBytes(const void *buffer, size_t nBytes);

	private:
		size_t   _size;
		uint8_t *_start;
		uint8_t *_currentOffset;
		uint8_t *_end;
};

#endif
