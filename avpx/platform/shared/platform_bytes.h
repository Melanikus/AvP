// platform_bytes.h: turning a number's bytes round, for files that store numbers the other way (big-endian). Written 2026-12-15 for the
// AvP port (the platform interface).
//
// WHY: MemoryStream.cpp reads such numbers with _byteswap_ushort, _byteswap_ulong and _byteswap_uint64, which Microsoft's C library has and
// others don't. On Windows the C library's own are used, as always. Elsewhere they are the compiler's own byte swaps, which give the same
// bytes. They take and give numbers of a fixed width (16, 32 and 64 bits), as Microsoft's do on Windows, because a plain "unsigned long" is
// 64 bits wide on 64-bit Linux.

#ifndef PLATFORM_BYTES_H
#define PLATFORM_BYTES_H

#include <stdint.h>
#include <stdlib.h>   // on Windows: _byteswap_ushort, _byteswap_ulong, _byteswap_uint64

#ifndef _WIN32

// The 16-bit number with its two bytes turned round, as Microsoft's function of the same name gives it
static inline uint16_t _byteswap_ushort(uint16_t value)
{
	return __builtin_bswap16(value);
}

// The 32-bit number with its four bytes turned round
static inline uint32_t _byteswap_ulong(uint32_t value)
{
	return __builtin_bswap32(value);
}

// The 64-bit number with its eight bytes turned round
static inline uint64_t _byteswap_uint64(uint64_t value)
{
	return __builtin_bswap64(value);
}

#endif

#endif
