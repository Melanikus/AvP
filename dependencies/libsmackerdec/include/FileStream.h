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
 *   SM-P11: Is_Failed() reports a failed read or seek
 */

#ifndef _SmackerFileStream_h_
#define _SmackerFileStream_h_

#include <string>
#include <iostream>
#include <fstream>
#include <stdint.h>

namespace SmackerCommon {

// A stream buffer over bytes somebody else holds (never copied, never written): a read stops at the last byte, a seek outside 0 to the size fails.
class MemoryBuffer : public std::streambuf
{
	public:
		void Set(const uint8_t *bytes, size_t size)
		{
			char *const begin = const_cast<char *>(reinterpret_cast<const char *>(bytes));
			setg(begin, begin, begin + size);
		}

	protected:
		pos_type seekoff(off_type offset, std::ios_base::seekdir direction, std::ios_base::openmode) override
		{
			std::streamoff const total = egptr() - eback();
			std::streamoff const here = gptr() - eback();
			std::streamoff const from = direction == std::ios_base::beg ? 0 : (direction == std::ios_base::cur ? here : total);

			if (offset < -total - 1 || offset > total + 1)
			{
				return pos_type(off_type(-1));
			}

			std::streamoff const target = from + offset;

			if (target < 0 || target > total)
			{
				return pos_type(off_type(-1));
			}

			setg(eback(), eback() + target, egptr());
			return pos_type(target);
		}

		pos_type seekpos(pos_type position, std::ios_base::openmode which) override
		{
			return seekoff(off_type(position), std::ios_base::beg, which);
		}
};


class FileStream
{
	public:

		bool Open(const std::string &fileName);
		bool OpenMemory(const uint8_t *bytes, size_t size);   // SM-P30: the film is these bytes (at most 2147483647)
		bool Is_Open();
		void Close();

		int32_t ReadBytes(uint8_t *data, uint32_t nBytes);

		uint32_t ReadUint32LE();
		uint32_t ReadUint32BE();

		uint16_t ReadUint16LE();
		uint16_t ReadUint16BE();

		uint8_t ReadByte();

		enum SeekDirection{
			kSeekCurrent = 0,
			kSeekStart   = 1,
			kSeekEnd     = 2
		};

		bool Seek(int32_t offset, SeekDirection = kSeekStart);
		bool Skip(int32_t offset);

		int32_t GetPosition();
		bool Is_Eos();
		bool Is_Failed();

	private:
		std::ifstream file;
		MemoryBuffer memory;
		bool usingMemory = false;
};

} // close namespace SmackerCommon

#endif
