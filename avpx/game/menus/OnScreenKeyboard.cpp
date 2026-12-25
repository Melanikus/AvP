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

#include "OnScreenKeyboard.h"
#include "logstring.h"
#include "Fonts.h"
#include "renderer.h"
#include "stdio.h"
#include <string>
#include <sstream>
#include <vector>
#include <algorithm>
#include <assert.h>
#include "platform.h"

/* TODO:

	- align text properly
	- add Shift
	- add Caps lock
	- Symbols (can I be bothered?...)
	- xbox specific graphics to indicate press B to go back, A to select..
*/

static int Osk_GetCurrentLocation();   // the selected key's place in keyVector
static std::string Osk_GetKeyLabel(uint32_t buttonIndex);   // the label of the key at a block, in capitals while Shift or Caps Lock is on for a one-letter key

#ifdef _XBOX
extern void AddKeyToQueue(char virtualKeyCode);   // an Xbox build's own, which nothing here defines (only built with _XBOX)
#endif

static int currentRow = 0;   // the row of the selected key
static int currentColumn = 0;   // its column

static int currentValue = 0;   // the selected key's place in keyVector (the left block of a wide key)

static uint16_t osk_x = 320;   // where the keyboard is drawn across (centred when drawn)
static const uint16_t osk_y = 280;   // where it is drawn down
static uint16_t oskWidth  = 400;   // its width, worked out by Osk_Init
static uint16_t oskHeight = 200;   // its height, worked out by Osk_Init

static const uint8_t keyWidth  = 30;   // the width of one block of a key
static const uint8_t keyHeight = 30;   // a key's height

static const uint8_t space_between_keys  = 3;   // the gap between keys
static const uint8_t outline_border_size = 1;   // the width of a key's outline
static const uint8_t indent_space = 5;   // the gap round the edge of the keyboard

static const uint8_t nVerticalKeys   = 5;   // how many rows of keys
static const uint8_t nHorizontalKeys = 12;   // how many blocks across each row
static const uint8_t nKeys = nVerticalKeys * nHorizontalKeys;   // how many blocks in all

// One block of a key on the keyboard: a wide key is one entry for each block it covers.
struct ButtonStruct
{
	uint32_t	nWidthBlocks;
	uint32_t	width;
	uint32_t	height;
	uint32_t	positionOffset;
	uint32_t	stringID;
	bool		isBlank;
};
std::vector<ButtonStruct> keyVector;   // the keyboard's blocks, row after row

// we store our strings seperately and index using the stringID (to avoid duplicates)
std::vector<std::string> stringVector;

static bool isActive = false;   // the keyboard is up (never: Osk_Activate returns at once)
static bool isInitialised = false;   // its keys have been made

static bool shift = false;   // the next letter is a capital
static bool capsLock = false;   // every letter is a capital

static uint32_t buttonID = 0;   // the next key's number, for its label in stringVector

// Adds a key labelled buttonLabel, nWidthBlocks wide: its label kept once in stringVector, and one entry in keyVector for each block.
template <class T> void Osk_AddKey(T buttonLabel, uint32_t nWidthBlocks)
{
	ButtonStruct newButton = {0};

	std::stringstream ss;
	ss << buttonLabel;

	newButton.stringID = buttonID;
	newButton.nWidthBlocks = nWidthBlocks;
	newButton.width = (nWidthBlocks * keyWidth) + space_between_keys * (nWidthBlocks - 1);
	newButton.height = keyHeight;

	// store the string in its own vector
	stringVector.push_back(ss.str());

	if (ss.str() == "BLANK") {
		newButton.isBlank = true;
	}

	uint32_t positionOffset = 0;

	uint32_t blockCount = nWidthBlocks;

	// for each block in a button, add it to the key vector
	while (blockCount)
	{
		newButton.positionOffset = positionOffset;
		keyVector.push_back(newButton);

		positionOffset++;
		blockCount--;
	}

	buttonID++;
}

// Switched off: it returns at once. It would make the keyboard's 60 blocks (digits and Done; letters with Shift and Caps Lock; Backspace and Symbols; Space and the arrows) and its size.
void Osk_Init()
{
	// disable for now
	return;

	currentRow = 0;
	currentColumn = 0;

	// do top row of numbers
	for (int32_t i = 9; i >= 0; i--)
	{
		Osk_AddKey(i, 1);
	}

	Osk_AddKey("Done", 2);

	// second row..
	for (char letter = 'a'; letter <= 'j'; letter++)
	{
		Osk_AddKey(letter, 1);
	}

	Osk_AddKey("Shift", 2);

	// third row..
	for (char letter = 'k'; letter <= 't'; letter++)
	{
		Osk_AddKey(letter, 1);
	}

	Osk_AddKey("Caps Lock", 2);

	// fourth row..
	for (char letter = 'u'; letter <= 'z'; letter++)
	{
		Osk_AddKey(letter, 1);
	}

	Osk_AddKey("Backspace", 4);
	Osk_AddKey("Symbols",	2);

	// fifth row
	Osk_AddKey("Space", 6);
	Osk_AddKey("<",		2);
	Osk_AddKey(">",		2);
	Osk_AddKey("BLANK", 2);

//	sprintf(buf, "number of keys added to osk: %d\n", keyVector.size());
//	OutputDebugString(buf);

	assert (keyVector.size() == 60);

	currentValue = 0;

	oskWidth = (keyWidth * nHorizontalKeys) + (space_between_keys * nHorizontalKeys) + (indent_space * 2);
	oskHeight = (keyHeight * nVerticalKeys) + (space_between_keys * nVerticalKeys)   + (indent_space * 2);

	isInitialised = true;
}

// Switched off: it returns at once. It would draw the keyboard while it is up, the selected key lit.
void Osk_Draw()
{
	// disable for now
	return;

	if (!Osk_IsActive()) {
		return;
	}

	osk_x = (640 - oskWidth) / 2;

//	sprintf(buf, "currentRow: %d, currentColumn: %d, currentItem: %d curentChar: %s\n", currentRow, currentColumn, Osk_GetCurrentLocation(), keyVector.at(Osk_GetCurrentLocation()).name.c_str());
//	OutputDebugString(buf);

	// draw background rectangle
	DrawQuad(osk_x, osk_y, oskWidth, oskHeight, NO_TEXTURE, RCOLOR_ARGB(120, 80, 160, 120), TRANSLUCENCY_GLOWING);

	// start off with an indent to space things out nicely
	int pos_x = osk_x + indent_space;
	int pos_y = osk_y + indent_space;

	size_t index = 0;

	for (uint32_t y = 0; y < nVerticalKeys; y++)
	{
		pos_x = osk_x + indent_space;

		int widthCount = nHorizontalKeys;

		while (widthCount)
		{
			ButtonStruct &thisButton = keyVector.at(index);

			// only draw keys not marked as blank keys
			if (!thisButton.isBlank)
			{
				DrawQuad(pos_x, pos_y, thisButton.width, thisButton.height, NO_TEXTURE, RCOLOR_ARGB(200, 255, 255, 255), TRANSLUCENCY_NORMAL);

				if (Osk_GetCurrentLocation() == index) // draw the selected item differently (highlight it)
				{
					DrawQuad(pos_x + outline_border_size, pos_y + outline_border_size, thisButton.width - outline_border_size * 2, thisButton.height - outline_border_size * 2, NO_TEXTURE, RCOLOR_ARGB(220, 0, 128, 0), TRANSLUCENCY_OFF);
				}
				else
				{
					DrawQuad(pos_x + outline_border_size, pos_y + outline_border_size, thisButton.width - outline_border_size * 2, thisButton.height - outline_border_size * 2, NO_TEXTURE, RCOLOR_ARGB(220, 38, 80, 145), TRANSLUCENCY_OFF);
				}

//				int positionX = pos_x + ((thisButton.width - 16) / 2);

				Font_DrawText(Osk_GetKeyLabel(index), pos_x + (thisButton.width / 2), pos_y + space_between_keys, RCOLOR_ARGB(255, 255, 255, 0), kFontSmall);
			}

			pos_x += (thisButton.width + space_between_keys);
			widthCount -= thisButton.nWidthBlocks;

			index += thisButton.nWidthBlocks;
		}
		pos_y += (keyHeight + space_between_keys);
	}
}

// Whether the keyboard is up: never, as it is switched off.
bool Osk_IsActive()
{
	return isActive; // sort this later to only appear for text entry on xbox
}

// The label of the key at a block, in capitals while Shift or Caps Lock is on for a one-letter key.
std::string Osk_GetKeyLabel(uint32_t buttonIndex)
{
	// quick test for shift and caps lock..
	if ((shift || capsLock) && ((stringVector.at(keyVector.at(buttonIndex).stringID).length() == 1)))
	{
		std::string tempString = stringVector.at(keyVector.at(buttonIndex).stringID);

		std::transform(tempString.begin(), tempString.end(), tempString.begin(), toupper);

		return tempString;
	}

	return stringVector.at(keyVector.at(buttonIndex).stringID);
}

// Switched off: it returns at once. It would make the keys on first use and put the keyboard up.
void Osk_Activate()
{
	// disable for now
	return;

	if (isInitialised == false) {
		Osk_Init();
	}

	isActive = true;
}

// Switched off: it returns at once. It would take the keyboard down.
void Osk_Deactivate()
{
	// disable for now
	return;

	isActive = false;
}

// The key the selected key stands for: Done is Enter, Backspace and Space themselves, Shift and Caps Lock change the letters, a letter or digit is itself (Shift lasting one letter); the rest give nothing.
KEYPRESS Osk_HandleKeypress()
{
	std::string buttonLabel = Osk_GetKeyLabel(Osk_GetCurrentLocation());

	KEYPRESS newKeypress = {0};

	if (buttonLabel == "Done")
	{
		newKeypress.keyCode = KEY_CR;
		return newKeypress;
	}

	else if (buttonLabel == "Shift")
	{
		shift = !shift;

		// if capslock on, turn it off?
		if (capsLock) {
			capsLock = false;
		}

		return newKeypress;
	}

	else if (buttonLabel == "Caps Lock")
	{
		capsLock = !capsLock;

		// if shift is on, turn it off?
		if (shift) {
			shift = false;
		}

		return newKeypress;
	}

	else if (buttonLabel == "Symbols")
	{
		return newKeypress;
	}

	else if (buttonLabel == "Space")
	{
		newKeypress.asciiCode = ' ';
		return newKeypress;
	}

	else if (buttonLabel == "Backspace")
	{
		newKeypress.keyCode = KEY_BACKSPACE;
		return newKeypress;
	}

	else if (buttonLabel == "<")
	{
		return newKeypress;
	}

	else if (buttonLabel == ">")
	{
		return newKeypress;
	}

	else
	{
		newKeypress.asciiCode = buttonLabel.at(0);

		if (shift) { // turn it off, as it's a use-once thing
			shift = false;
		}

		return newKeypress;
	}

	return newKeypress;
}

// The selected key's place in keyVector.
static int Osk_GetCurrentLocation()
{
	return currentValue;
}

// Moves the selection to the key on the left, round to the row's end, past blank keys.
void Osk_MoveLeft()
{
	// where are we now?
	int currentPosition = (currentRow * nHorizontalKeys) + currentColumn;

	// store some information about current key
	int buttonOffset = keyVector.at(currentPosition).positionOffset;

	// lets do the actual left move
	currentColumn -= buttonOffset + 1;

	// wrap?
	if (currentColumn < 0) {
		currentColumn = nHorizontalKeys - 1;
	}

	// where are we now?
	currentPosition = (currentRow * nHorizontalKeys) + currentColumn;

	// handle moving over any blank keys
	while (keyVector.at(currentPosition).isBlank)
	{
		buttonOffset = keyVector.at(currentPosition).positionOffset;

		currentColumn -= buttonOffset + 1;

		// wrap?
		if (currentColumn < 0) {
			currentColumn = nHorizontalKeys - 1;
		}

		// where are we now?
		currentPosition = (currentRow * nHorizontalKeys) + currentColumn;
	}

	currentValue = currentPosition;

	// then align to button left..
	currentValue -= keyVector.at(currentValue).positionOffset;
}

// Moves the selection to the key on the right, round to the row's start, past blank keys.
void Osk_MoveRight()
{
	// where are we now?
	int currentPosition = (currentRow * nHorizontalKeys) + currentColumn;

	ButtonStruct &thisButton = keyVector.at(currentPosition);

	int buttonOffset = thisButton.positionOffset;
	int width		 = thisButton.nWidthBlocks;

	currentColumn += width - buttonOffset;

	// wrap?
	if (currentColumn >= nHorizontalKeys) { // add some sort of numColumns?
		currentColumn = 0;
	}

	// where are we now?
	currentPosition = (currentRow * nHorizontalKeys) + currentColumn;

	// handle moving over any blank keys
	while (thisButton.isBlank)
	{
		buttonOffset = keyVector.at(currentPosition).positionOffset;

		currentColumn += width - buttonOffset;

		// wrap?
		if (currentColumn >= nHorizontalKeys) { // add some sort of numColumns?
			currentColumn = 0;
		}

		// where are we now?
		currentPosition = (currentRow * nHorizontalKeys) + currentColumn;
	}

	currentValue = currentPosition;

	// then align to button left..
	currentValue -= keyVector.at(currentValue).positionOffset;
}

// Moves the selection up a row, round to the bottom, past blank keys.
void Osk_MoveUp()
{
	currentRow--;

	// make sure we're not outside the grid
	if (currentRow < 0) {
		currentRow = 4;
	}

	// where are we now?
	int currentPosition = (currentRow * nHorizontalKeys) + currentColumn;

	// handle moving over any blank keys
	while (keyVector.at(currentPosition).isBlank)
	{
		currentRow--;

		// make sure we're not outside the grid
		if (currentRow < 0)
			currentRow = 4;

		// where are we now?
		currentPosition = (currentRow * nHorizontalKeys) + currentColumn;
	}

	currentValue = currentPosition;

	// left align button value
	currentValue -= keyVector.at(currentValue).positionOffset;
}

// Moves the selection down a row, round to the top, past blank keys.
void Osk_MoveDown()
{
	currentRow++;

	// make sure we're not outside the grid
	if (currentRow > 4) {
		currentRow = 0;
	}

	// where are we now?
	int currentPosition = (currentRow * nHorizontalKeys) + currentColumn;

	// handle moving over any blank keys
	while (keyVector.at(currentPosition).isBlank)
	{
		currentRow++;

		// make sure we're not outside the grid
		if (currentRow > 4) {
			currentRow = 0;
		}

		// where are we now?
		currentPosition = (currentRow * nHorizontalKeys) + currentColumn;
	}

	currentValue = currentPosition;

	// left align button value
	currentValue -= keyVector.at(currentValue).positionOffset;
}

