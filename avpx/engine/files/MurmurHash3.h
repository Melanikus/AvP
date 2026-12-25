//-----------------------------------------------------------------------------
// MurmurHash3 was written by Austin Appleby, and is placed in the public
// domain. The author hereby disclaims copyright to this source code.

#ifndef _MURMURHASH3_H_
#define _MURMURHASH3_H_

//-----------------------------------------------------------------------------
// Platform-specific functions and macros

// Microsoft Visual Studio

#if defined(_MSC_VER)

//typedef unsigned char uint8_t;
//typedef unsigned long uint32_t;
//typedef unsigned __int64 uint64_t;
#include <stdint.h>

// Other compilers

#else	// defined(_MSC_VER)

#include <stdint.h>

#endif // !defined(_MSC_VER)

//-----------------------------------------------------------------------------

// MurmurHash3's 32-bit hash, for 32-bit machines: hashes len bytes of key with a seed and writes the 4 bytes of the result to out.
void MurmurHash3_x86_32  ( const void * key, int len, uint32_t seed, void * out );

// MurmurHash3's 128-bit hash, for 32-bit machines: hashes len bytes of key with a seed and writes the 16 bytes of the result to out.
void MurmurHash3_x86_128 ( const void * key, int len, uint32_t seed, void * out );

// MurmurHash3's 128-bit hash, for 64-bit machines: hashes len bytes of key with a seed and writes the 16 bytes of the result to out.
void MurmurHash3_x64_128 ( const void * key, int len, uint32_t seed, void * out );

//-----------------------------------------------------------------------------

#endif // _MURMURHASH3_H_
