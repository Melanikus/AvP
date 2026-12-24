// A developer's word that makes the game treat some shaders as refused by the card: -dev -rendershaderrefuse=<file>[,<file>...]. Added 2026-12-23 for
// the AvP port.
//
// WHAT IT IS FOR. Some of the snow and flood shaders are longer than a small card will take (a card with 512 instruction slots refuses them when the
// game asks for them). Every effect that uses one of them is drawn only when its shader was made, so on such a card the effect is left out and the
// level is drawn without it. A run on a machine like that can't be had at will, so this word makes the game take the same road on any machine: for
// each name on the list the game compiles the shader as always, but does not ask the card to make it, and goes on as if the card had said no.
//
// WHAT IT TAKES. The list is typed by a person and is read as input (Tao 3): plain file names, one to kMostShaderRefuseNameLength letters, digits,
// '_' or '.', at most kMostShaderRefuseNames of them, a ',' between two. Anything else (an empty name, a name too long, a letter outside those, one name
// too many) refuses the whole word, and then no shader is refused. A name is matched whole, with
// its case as written; it is only ever compared with a shader's name, never opened as a file.
//
// This is on its own, with nothing of the game in it, so that its rules can be tested by themselves (tests/shader_refuse_test.cpp). The game reads the
// word in winmain.cpp, and avpx/renderer/direct3d9/d3_func.cpp asks the list in R_CreateVertexShader and R_CreatePixelShader. It lives in
// avpx/renderer/shared and not beside d3_func.cpp because the game's start (winmain.cpp, render_start.cpp) reads it on every build, Linux's too, which
// leaves the Direct3D 9 folder out.

#ifndef SHADER_REFUSE_H
#define SHADER_REFUSE_H

#include <stddef.h>
#include <string.h>

#include <string>

const int kMostShaderRefuseNames = 16;
const int kMostShaderRefuseNameLength = 64;

struct ShaderRefuseList
{
	int count;
	char names[kMostShaderRefuseNames][kMostShaderRefuseNameLength + 1];
	bool asked[kMostShaderRefuseNames];   // for each name on the list: whether a shader of that name was ever asked of the list (ShaderRefuse_Asks), so the name that never was can be said
};

enum ShaderRefuseWhy
{
	kShaderRefuseOk = 0,
	kShaderRefuseNothing,        // the word has no value, or its first character ends it
	kShaderRefuseEmptyName,      // a ',' with no name before it, or at the very end
	kShaderRefuseNameTooLong,    // a name of more than kMostShaderRefuseNameLength letters
	kShaderRefuseBadLetter,      // a character that is not a letter, a digit, '_' or '.'
	kShaderRefuseTooManyNames    // more than kMostShaderRefuseNames names
};

// The sentence for the log when a word is refused.
inline const char *ShaderRefuse_WhyText(int why)
{
	switch (why)
	{
		case kShaderRefuseNothing:
			return "it has no file name";
		case kShaderRefuseEmptyName:
			return "it has a ',' with no file name beside it";
		case kShaderRefuseNameTooLong:
			return "a file name in it is longer than 64 characters";
		case kShaderRefuseBadLetter:
			return "a file name in it holds something other than letters, digits, '_' and '.'";
		case kShaderRefuseTooManyNames:
			return "it names more than 16 files";
		default:
			return "it was taken";
	}
}

// A letter a shader's file name may hold here: a letter, a digit, '_' or '.'. The test is made on the byte itself, never on a locale's idea of a letter.
inline bool ShaderRefuse_IsNameLetter(char letter)
{
	return (letter >= 'a' && letter <= 'z') || (letter >= 'A' && letter <= 'Z') || (letter >= '0' && letter <= '9') || letter == '_' || letter == '.';
}

// Reads the word's value, which is the text after the '=' and ends at the first space, tab or end of the text, into list. Gives back kShaderRefuseOk
// with the list filled in, or why it was refused with the list empty (count 0). Every character read either ends the value, is one more letter of a name
// no longer than kMostShaderRefuseNameLength, or refuses the word, and the 17th name refuses it too, so the reading ends within 16 longest names and their
// commas (1040 characters) however long the text is.
inline int ShaderRefuse_Read(const char *value, ShaderRefuseList *list)
{
	memset(list, 0, sizeof(*list));

	if (value == NULL || value[0] == '\0' || value[0] == ' ' || value[0] == '\t')
	{
		return kShaderRefuseNothing;
	}

	int count = 0;
	int length = 0;
	size_t at = 0;
	int why = kShaderRefuseOk;
	char names[kMostShaderRefuseNames][kMostShaderRefuseNameLength + 1];

	memset(names, 0, sizeof(names));

	for (;; at++)
	{
		char const letter = value[at];
		bool const endOfValue = (letter == '\0' || letter == ' ' || letter == '\t');

		if (endOfValue || letter == ',')
		{
			if (length == 0)
			{
				why = kShaderRefuseEmptyName;
				break;
			}

			count++;

			if (endOfValue)
			{
				break;
			}

			if (count >= kMostShaderRefuseNames)
			{
				why = kShaderRefuseTooManyNames;
				break;
			}

			length = 0;
			continue;
		}

		if (!ShaderRefuse_IsNameLetter(letter))
		{
			why = kShaderRefuseBadLetter;
			break;
		}

		if (length >= kMostShaderRefuseNameLength)
		{
			why = kShaderRefuseNameTooLong;
			break;
		}

		names[count][length] = letter;
		length++;
	}

	if (why != kShaderRefuseOk)
	{
		return why;
	}

	memcpy(list->names, names, sizeof(names));
	list->count = count;
	return kShaderRefuseOk;
}

// Whether the shader file named fileName is on the list: the whole name, with its case as written. A name that is on the list is marked as asked.
inline bool ShaderRefuse_Asks(ShaderRefuseList &list, const std::string &fileName)
{
	if (fileName.empty() || fileName.size() > (size_t)kMostShaderRefuseNameLength)
	{
		return false;
	}

	for (int i = 0; i < list.count && i < kMostShaderRefuseNames; i++)
	{
		if (fileName == list.names[i])
		{
			list.asked[i] = true;
			return true;
		}
	}

	return false;
}

// Which names on the list no shader was asked for under: the place of each in the list is written into places (room for kMostShaderRefuseNames), in the list's order,
// and how many there are is given back. When every shader the game makes has been asked for, such a name is one the game makes no shader of (the person most likely
// mistyped it), or one that no effect of the run asked for, and refusing it did nothing.
inline int ShaderRefuse_NeverAsked(const ShaderRefuseList &list, int *places)
{
	int never = 0;

	for (int i = 0; i < list.count && i < kMostShaderRefuseNames; i++)
	{
		if (!list.asked[i])
		{
			places[never] = i;
			never++;
		}
	}

	return never;
}

// The list the game was asked for (empty unless winmain.cpp read a good -rendershaderrefuse= with -dev).
inline ShaderRefuseList &ShaderRefuse_Asked()
{
	static ShaderRefuseList asked = {};
	return asked;
}

#endif
