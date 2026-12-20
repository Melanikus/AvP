/*
 * libbinkdec - Bink video decoder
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
 *   BK-P30: OpenMemory: the film is read from bytes the caller holds (the Linux editor's video import gives a decoder the file's bytes, never a path); the stream's own memory reader, a bounded seek, no copy
 *
 * Modified 2026-11-03 by Melanikus for the AvP port:
 *   BK-P12: return 0, not stack garbage, when a read fails
 *   BK-P21: add GetFileSize
 *
 * Modified 2026-12-18 for the AvP port (Windows x64, AvP #471):
 *   BK-P24: Open refuses a file of more than 2147483647 bytes
 */

#include "FileStream.h"
#include <stdlib.h>
#include <stdint.h>
// Microsoft's names for the byte swaps (stdlib.h); on another compiler the compiler's own swaps do the same (a gcc refusal: they were not declared)
#ifndef _MSC_VER
#define _byteswap_ulong(value) __builtin_bswap32(value)
#define _byteswap_ushort(value) __builtin_bswap16(value)
#endif

namespace BinkCommon {

bool FileStream::Open(const std::string &fileName)
{
	file.open(fileName.c_str(), std::ifstream::in | std::ifstream::binary);
	if (!file.is_open())
	{
		// log error
		return false;
	}

	// BK-P24: a file of more than 2147483647 bytes isn't read at all, and neither is one whose size can't be told. A place in the file is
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

uint32_t FileStream::ReadUint32LE()
{
	uint32_t value = 0;
	file.read(reinterpret_cast<char*>(&value), 4);
	return value;
}

uint32_t FileStream::ReadUint32BE()
{
	uint32_t value = 0;
	file.read(reinterpret_cast<char*>(&value), 4);
	return _byteswap_ulong(value);
}

uint16_t FileStream::ReadUint16LE()
{
	uint16_t value = 0;
	file.read(reinterpret_cast<char*>(&value), 2);
	return value;
}

uint16_t FileStream::ReadUint16BE()
{
	uint16_t value = 0;
	file.read(reinterpret_cast<char*>(&value), 2);
	return _byteswap_ushort(value);
}

uint8_t FileStream::ReadByte()
{
	uint8_t value = 0;
	file.read(reinterpret_cast<char*>(&value), 1);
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

int32_t FileStream::GetPosition()
{
	return static_cast<int32_t>(file.tellg());
}

// size of the open file in bytes, keeping the read position: 0 if it can't be
// told, 0xFFFFFFFF for 4 GB or more
uint32_t FileStream::GetFileSize()
{
	std::streamoff pos = file.tellg();
	if (pos < 0)
		return 0;

	file.seekg(0, std::ios::end);
	std::streamoff end = file.tellg();
	file.seekg(pos, std::ios::beg);

	if (end < 0)
		return 0;
	if (end > (std::streamoff)0xFFFFFFFF)
		return 0xFFFFFFFF;

	return static_cast<uint32_t>(end);
}

} // close namespace BinkCommon

