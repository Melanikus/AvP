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

#include "MemoryStream.h"
#include <stdlib.h>
#include "platform_bytes.h"   // _byteswap_ushort, _byteswap_ulong and _byteswap_uint64 on every system (Modified 2026-12-15 for the AvP port)
#include <cstring>
#include <algorithm>

// The byte swaps: Microsoft's compiler has them in <stdlib.h> as _byteswap_*, gcc as builtins (modified 2026-12-15 for the AvP port)
#if defined(_MSC_VER)
	#define MEMORY_STREAM_SWAP16 _byteswap_ushort
	#define MEMORY_STREAM_SWAP32 _byteswap_ulong
	#define MEMORY_STREAM_SWAP64 _byteswap_uint64
#else
	#define MEMORY_STREAM_SWAP16 __builtin_bswap16
	#define MEMORY_STREAM_SWAP32 __builtin_bswap32
	#define MEMORY_STREAM_SWAP64 __builtin_bswap64
#endif

// Makes a reader over size bytes from buffer, starting at the first.
MemoryReadStream::MemoryReadStream(uint8_t *buffer, size_t size)
{
	_size  = size;
	_start = buffer;
	_end   = buffer + size;
	_currentOffset = _start;
}

// Does nothing: the stretch of memory belongs to the caller.
MemoryReadStream::~MemoryReadStream()
{
}

// Moves the place on by nBytes.
void MemoryReadStream::SkipBytes(size_t nBytes)
{
	_currentOffset += nBytes;
}

// How many bytes the place is from the start.
size_t MemoryReadStream::GetBytesRead()
{
	return _currentOffset - _start;
}

// Takes one byte from the place and moves on.
uint8_t MemoryReadStream::GetByte()
{
	uint8_t ret;
	memcpy(&ret, _currentOffset, sizeof(ret));
	_currentOffset += sizeof(ret);
	return ret;
}

// Takes a 16-bit number stored with its smaller byte first and moves on.
uint16_t MemoryReadStream::GetUint16LE()
{
	uint16_t ret;
	memcpy(&ret, _currentOffset, sizeof(ret));
	_currentOffset += sizeof(ret);
	return ret;
}

// Takes a 16-bit number stored with its bigger byte first and moves on.
uint16_t MemoryReadStream::GetUint16BE()
{
	uint16_t ret;
	memcpy(&ret, _currentOffset, sizeof(ret));
	_currentOffset += sizeof(ret);
	return MEMORY_STREAM_SWAP16(ret);
}

// Takes a 32-bit number stored with its smallest byte first and moves on.
uint32_t MemoryReadStream::GetUint32LE()
{
	uint32_t ret;
	memcpy(&ret, _currentOffset, sizeof(ret));
	_currentOffset += sizeof(ret);
	return ret;
}

// Takes a 32-bit number stored with its biggest byte first and moves on.
uint32_t MemoryReadStream::GetUint32BE()
{
	uint32_t ret;
	memcpy(&ret, _currentOffset, sizeof(ret));
	_currentOffset += sizeof(ret);
	return MEMORY_STREAM_SWAP32(ret);
}

// Takes a 64-bit number stored with its smallest byte first and moves on.
uint64_t MemoryReadStream::GetUint64LE()
{
	uint64_t ret;
	memcpy(&ret, _currentOffset, sizeof(ret));
	_currentOffset += sizeof(ret);
	return ret;
}

// Takes a 64-bit number stored with its biggest byte first and moves on.
uint64_t MemoryReadStream::GetUint64BE()
{
	uint64_t ret;
	memcpy(&ret, _currentOffset, sizeof(ret));
	_currentOffset += sizeof(ret);
	return MEMORY_STREAM_SWAP64(ret);
}

// Gives the byte at the place without moving on.
uint8_t MemoryReadStream::PeekByte()
{
	return *_currentOffset;
}

// Copies up to nBytes from the place into buffer, never more than are left to the end of the stretch, and gives how many it copied. 0 if there is no buffer.
size_t MemoryReadStream::GetBytes(void *buffer, size_t nBytes)
{
	if (!buffer) {
		return 0;
	}

	size_t count = std::min((size_t)(_end - _currentOffset), nBytes);

	memcpy(buffer, _currentOffset, count);
	_currentOffset += count;
	return count;
}

// Write stream implementation
MemoryWriteStream::MemoryWriteStream(uint8_t *buffer, size_t size)
{
	_size  = size;
	_start = buffer;
	_end   = buffer + size;
	_currentOffset = _start;
}

// Does nothing: the stretch of memory belongs to the caller.
MemoryWriteStream::~MemoryWriteStream()
{
}

// Puts one byte at the place and moves on.
void MemoryWriteStream::PutByte(uint8_t v)
{
	memcpy(_currentOffset, &v, sizeof(v));
	_currentOffset += sizeof(v);
}

// Puts a 16-bit number with its smaller byte first and moves on.
void MemoryWriteStream::PutUint16LE(uint16_t v)
{
	memcpy(_currentOffset, &v, sizeof(v));
	_currentOffset += sizeof(v);
}

// Puts a 16-bit number with its bigger byte first and moves on.
void MemoryWriteStream::PutUint16BE(uint16_t v)
{
	uint16_t _v = MEMORY_STREAM_SWAP16(v);
	memcpy(_currentOffset, &_v, sizeof(_v));
	_currentOffset += sizeof(_v);
}

// Puts a 32-bit number with its smallest byte first and moves on.
void MemoryWriteStream::PutUint32LE(uint32_t v)
{
	memcpy(_currentOffset, &v, sizeof(v));
	_currentOffset += sizeof(v);
}

// Puts a 32-bit number with its biggest byte first and moves on.
void MemoryWriteStream::PutUint32BE(uint32_t v)
{
	uint32_t _v = MEMORY_STREAM_SWAP32(v);
	memcpy(_currentOffset, &_v, sizeof(_v));
	_currentOffset += sizeof(_v);
}

// Puts a 64-bit number with its smallest byte first and moves on.
void MemoryWriteStream::PutUint64LE(uint64_t v)
{
	memcpy(_currentOffset, &v, sizeof(v));
	_currentOffset += sizeof(v);
}

// Puts a 64-bit number with its biggest byte first and moves on.
void MemoryWriteStream::PutUint64BE(uint64_t v)
{
	uint64_t _v = MEMORY_STREAM_SWAP64(v);
	memcpy(_currentOffset, &_v, sizeof(_v));
	_currentOffset += sizeof(_v);
}

// How many bytes the place is from the start.
size_t MemoryWriteStream::GetBytesWritten()
{
	return _currentOffset - _start;
}

// Copies up to nBytes from buffer to the place, never more than there is room for to the end of the stretch, and gives how many it copied. 0 if there is no buffer.
size_t MemoryWriteStream::PutBytes(const void *buffer, size_t nBytes)
{
	if (!buffer) {
		return 0;
	}

	size_t count = std::min((size_t)(_end - _currentOffset), nBytes);

	memcpy(_currentOffset, buffer, count);
	_currentOffset += count;
	return count;
}
