// Reading a number out of a file's bytes, wherever it sits. Written 2026-12-20 for the AvP port.
//
// A chunk's data and a file's bytes are not always at a multiple of the number's size: a double in a shape-file-name chunk starts 12 bytes into the chunk (so at
// 4 from a multiple of 8), and an int in the character sounds file follows a name of any length. Reading such a place as `*(double *)at` or `*(int *)at` is
// undefined behaviour: the sanitizer reports it on 64-bit Linux, and a processor that insists on the alignment stops the program. It works today on the processors
// we build for, which is why it went unseen.
//
// ReadFromBytes copies the bytes into a variable of the right type, and so gives the same number from any place. The compiler turns it into the one plain load
// where that is allowed. It does NOT check that the bytes are there: the caller has already shown that sizeof(T) bytes lie inside the file (the chunk's size, or a walk
// of the layout), and says where in a comment.

#ifndef BYTES_READ_H
#define BYTES_READ_H

#include <string.h>
#include <type_traits>

// Copies the bytes at from into a number or a plain structure of type T and gives it. The caller makes sure that sizeof(T) bytes are there.
template <class T>
static inline T ReadFromBytes(const char *from)
{
	static_assert(std::is_trivially_copyable<T>::value, "ReadFromBytes copies bytes: T must be a plain number or structure");

	T value;
	memcpy(&value, from, sizeof(T));
	return value;
}

#endif
