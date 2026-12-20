/*
 * libsmackerdec - Smacker video decoder
 * Copyright (C) 2011 Barry Duncan
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301  USA
 */

/*
 * Modified 2026-12-20 for the AvP port (the Linux editor's video import):
 *   SM-P30: OpenMemory: the film is read from bytes the caller holds (the Linux editor's video import gives a decoder the file's bytes, never a path); the stream's own memory reader, a bounded seek, no copy
 *
 * Modified 2026-11-03 by Melanikus for the AvP port:
 *   SM-P11: short reads return 0 instead of stack garbage; add Is_Failed()
 *
 * Modified 2026-12-18 for the AvP port (Windows x64, AvP #471):
 *   SM-P20: Open refuses a file of more than 2147483647 bytes
 */

#include "FileStream.h"
#include <stdlib.h>
#include <stdint.h>
// Microsoft's names for the byte swaps (stdlib.h); on another compiler the compiler's own swaps do the same (a gcc refusal: they were not declared)
#ifndef _MSC_VER
#define _byteswap_ulong(value) __builtin_bswap32(value)
#define _byteswap_ushort(value) __builtin_bswap16(value)
#endif

namespace SmackerCommon {

bool FileStream::Open(const std::string &fileName)
{
	file.open(fileName.c_str(), std::ifstream::in | std::ifstream::binary);
	if (!file.is_open())
	{
		// log error
		return false;
	}

	// SM-P20: a file of more than 2147483647 bytes isn't read at all, and neither is one whose size can't be told. A place in the file is
	// kept in 32 bits here (Seek and GetPosition take an int32_t), so past that a place would turn negative; and the game reads no file
	// that big (its avpx/engine/files/input_file_size.h). The film player says in the game's log that the file couldn't be opened, by its name.
	file.seekg(0, std::ios::end);
	std::streamoff const size = file.tellg();
	file.seekg(0, std::ios::beg);

	if (size < 0 || size > 2147483647)
	{
		file.close();
		return false;
	}

	return true;
}

bool FileStream::OpenMemory(const uint8_t *bytes, size_t size)
{
	Close();

	if (!bytes || size == 0 || size > 2147483647u)
	{
		return false;
	}

	memory.Set(bytes, size);
	static_cast<std::ios &>(file).rdbuf(&memory);   // the stream reads from the bytes (this also clears its state)
	usingMemory = true;
	return true;
}

bool FileStream::Is_Open()
{
	return usingMemory || file.is_open();
}

void FileStream::Close()
{
	if (usingMemory)
	{
		usingMemory = false;
		static_cast<std::ios &>(file).rdbuf(file.rdbuf());   // the stream's own file buffer again
		memory.Set(nullptr, 0);
	}

	file.close();
}

int32_t FileStream::ReadBytes(uint8_t *data, uint32_t nBytes)
{
	file.read(reinterpret_cast<char*>(data), nBytes);

	if (file.eof()) {
		return 0;
	}
	else if (file.fail()) {
		return 0;
	}
	else if (file.bad()) {
		return 0;
	}

	return static_cast<int32_t>(file.gcount());
}

// a short read (end of file or failed stream) returns 0, never a partial or stale value

uint32_t FileStream::ReadUint32LE()
{
	uint32_t value = 0;
	file.read(reinterpret_cast<char*>(&value), 4);
	if (file.gcount() != 4)
		return 0;
	return value;
}

uint32_t FileStream::ReadUint32BE()
{
	uint32_t value = 0;
	file.read(reinterpret_cast<char*>(&value), 4);
	if (file.gcount() != 4)
		return 0;
	return _byteswap_ulong(value);
}

uint16_t FileStream::ReadUint16LE()
{
	uint16_t value = 0;
	file.read(reinterpret_cast<char*>(&value), 2);
	if (file.gcount() != 2)
		return 0;
	return value;
}

uint16_t FileStream::ReadUint16BE()
{
	uint16_t value = 0;
	file.read(reinterpret_cast<char*>(&value), 2);
	if (file.gcount() != 2)
		return 0;
	return _byteswap_ushort(value);
}

uint8_t FileStream::ReadByte()
{
	uint8_t value = 0;
	file.read(reinterpret_cast<char*>(&value), 1);
	if (file.gcount() != 1)
		return 0;
	return value;
}

bool FileStream::Seek(int32_t offset, SeekDirection direction)
{
	if (kSeekStart == direction) {
		file.seekg(offset, std::ios::beg);
	}
	else if (kSeekCurrent == direction) {
		file.seekg(offset, std::ios::cur);
	}

	// TODO - end seek

	if (file.bad())
	{
		// todo
		return false;
	}
	if (file.fail())
	{
		// todo
		return false;
	}

	return true;
}

bool FileStream::Skip(int32_t offset)
{
	return Seek(offset, kSeekCurrent);
}

bool FileStream::Is_Eos()
{
	return file.eof();
}

// true once a read came up short or a seek failed (the stream stays failed)
bool FileStream::Is_Failed()
{
	return file.fail();
}

int32_t FileStream::GetPosition()
{
	return static_cast<int32_t>(file.tellg());
}

} // close namespace SmackerCommon
