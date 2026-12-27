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
// THIS SOFTWARE IS PROVIDED ''AS IS'' AND ANY EXPRESS OR IMPLIED WARRANTIES,
// INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND
// FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE
// DEVELOPERS AND CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
// SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
// PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS;
// OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
// WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
// OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
// ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

// Modified 2026-11-03 for the AvP port:
//   colours are looked up in a way that can't go past the end of the colour table
// Modified 2026-11-05 for the AvP port:
//   says the most planes a picture can have, the largest a picture can be, the most parts it can have, and why one was refused;
//   says the most bytes of pictures one level can open, and the least any picture costs of them
// Modified 2026-11-08 for the AvP port:
//   the colour table is a list that frees itself and knows its own size, so a copy of a loader can't free it twice
// Modified 2026-11-23 for the AvP port:
//   a tool's own allowance (RimLoaderToolAllowance), so a tool's pictures neither spend the open level's nor start it over
// Modified 2026-11-23 for the AvP port:
//   ReadsMade, the reads a picture has taken; the packed data read kRimBodyRead at a time and the colour table in one read, never one byte a read

#pragma once

#include "FileStream.h"
#include <string>
#include <vector>
#include <assert.h>

// The header of a picture file's picture: its size, position, planes, masking, packing, transparent colour, aspect and page size.
struct BitMapHeader
{
	uint16_t width;
	uint16_t height;                 // raster width & height in pixels
	int16_t  x, y;                   // pixel position for this image
	uint8_t  nPlanes;                // # source bitplanes
	uint8_t  masking;
	uint8_t  compression;
	uint8_t  flags;
	uint16_t transparentColor;       // transparent "color number" (sort of)
	uint8_t  xAspect, yAspect;       // pixel aspect, a ratio width : height
	int16_t  pageWidth, pageHeight;  // source "page" size in pixels
};

// size of BitMapHeader struct
const int kBMHDSize = 22;

// compression types
const int kCompressionNone     = 0;
// The packing a picture's data may use: runs of bytes, as in the IFF picture format.
const int kCompressionByteRun1 = 1;

// mask types
const int kMaskNone = 0;
// A masking kind: the picture has a mask.
const int kMask = 1;
// A masking kind: one colour of the picture is transparent.
const int kMaskTransparentColour = 2;
// A masking kind: a lasso mask. Nothing in the program uses it.
const int kMaskLasso = 3;

// Each pixel is a number that fits in 16 bits, so a colour table can never use more colours than this. The biggest
// table in the game's own pictures has 1769.
const uint32_t kMaxColours = 65536;
const int kMostPlanes = 16;     // a colour number is held in 16 bits, one from each plane

// The size of a picture comes from its file, and memory and time are spent on the strength of it. The largest of the game's own are 640 x 480 by area and 7392 tall, in a font.
const uint32_t kLargestRimSide = 8192;
// The most pixels a picture may have: 2048 by 2048.
const uint64_t kMostRimPixels = 2048 * 2048;

// The most parts a picture can have, up to and including its data. The game's own all have 7. Each takes a read or two whatever it says, so a long file of nothing but parts would keep this
// busy for as long as the file lasted.
const int kMostRimParts = 16;

// The most bytes of pictures one level can open, at 4 bytes a pixel. A small file can still make a large picture: about 8 KB of packed data makes a 16 MB texture. Each is fine alone, but a level
// can name as many as it likes. Past this a picture counts as missing, and the log says why. Every picture the game has, all at once, comes to 72.9 MB, and its largest level names 38 of them,
// so this leaves plenty of room for a level with better pictures: 64 at 1024 x 1024.
const uint64_t kMostRimBytesPerLevel = 256 * 1024 * 1024;

// The least any picture costs of that, however small it is, and even if it turns out to be no use. Without this, a level
// could name a million tiny pictures, or one bad picture a million ways, and they'd cost next to nothing, while each one
// takes time to find and open, and each one kept makes the search for the next one longer. So a level gets 4,096 at most.
// The game has 1,028 in all, and only 32 of them are small enough to pay this, so they come to 74.0 MB instead of 72.9.
const uint64_t kLeastRimChargeBytes = 64 * 1024;

// A picture's packed data is read this much at a time, never one byte a read (each read is a call into Windows: one a byte made a 128 x 128 picture 17,174 of
// them, about 28 ms) and never past the data's own end. 64 KB holds the whole of a stock picture's data, so each of those takes one. Added 2026-11-23
// for the AvP port (rim_test CheckFewReads)
const size_t kRimBodyRead = 64 * 1024;

// Called as each level starts loading, and as the menus load, which gives each the whole allowance: what one level spent mustn't stop the menus having their pictures. A tool that reads many pictures calls it before each one, because its work isn't a level.
// (A tool that reads pictures WHILE A LEVEL IS OPEN must not call it: that would start the level's allowance over. It reads them inside a RimLoaderToolAllowance, below.)
void RimLoader_NewLevel();
// How many bytes of pictures the level has opened so far, at four bytes a pixel, counted against kMostRimBytesPerLevel.
uint64_t RimLoader_BytesThisLevel();

// A TOOL'S OWN ALLOWANCE (added 2026-11-23 for the level editor's placement picker, which draws each shape file's pictures small
// while a level is open): a tool's pictures must neither spend the open level's allowance (the level's own pictures would then be refused), nor start
// it over (the level could then open twice its limit, and nothing would say so). While one of these lives, every picture opened is counted on an
// allowance of its own, from nothing, of the same size and by the same rules; when it ends, the level's count, and whether the level was said to be
// full, are put back exactly as they were. Inside another one it counts apart from it too, and puts back what it found.
// A LEVEL THAT BEGINS while one lives (RimLoader_NewLevel: an Open with reached from a frame that holds it) keeps its own count when it ends: everything opened
// since that level began is counted on it, and the old level's count is never put over it (2026-11-23: a lower old count would let the new
// level past its limit).
// WHAT BOUNDS A TOOL is the one allowance it holds: a tool holds ONE for all the pictures it opens in one use (the placement picker: one for a whole visit,
// from its opening to its closing), never one a picture, or its pictures would have no limit in all.
// The counts are plain numbers with no lock, as the level's always were: one is made and ended on THE SAME THREAD AS THE LEVEL'S LOADING, never another.
class RimLoaderToolAllowance
{
	public:
		RimLoaderToolAllowance();   // starts a tool's own allowance from nothing, keeping the level's count to put back
		// Ends the tool's allowance: puts back the level's count and whether it had been said to be full, unless a level began while it lived.
		~RimLoaderToolAllowance();

	private:
		uint64_t levelBytes;    // the count it found, put back when it ends
		bool levelSaidFull;     // and whether the full level had been said in the log
		uint64_t levelNumber;   // how many allowances had begun then: another since means a level began inside it, and its count stands

		// Not copied: a copy would put back the level's count twice.
		RimLoaderToolAllowance(RimLoaderToolAllowance const &) = delete;
		RimLoaderToolAllowance &operator=(RimLoaderToolAllowance const &) = delete;
};

// True the first time it's asked since the allowance began, and false after that, so that a level naming a million pictures
// past its limit makes one line in the log and not a million.
bool RimLoader_SayLevelIsFull();

// Why a picture wasn't used. Each has its own words for the log, so someone who made one can find out what's wrong with it.
enum RimProblem
{
	kRimFine,
	kRimNoFile,
	kRimTooLarge,
	kRimHasNoSize,
	kRimPlanesWrong,
	kRimPackingWrong,
	kRimColourTableTooBig,
	kRimColourTablePastEnd,
	kRimTooManyParts,
	kRimPartsWrong,
	kRimBodyPastEnd,
	kRimBodyTooShort,
	kRimRanOut,
	kRimBodyTooLong,
	kRimLevelHasTooMany,
	kRimProblemCount
};

// The words for the log for each reason a picture was not used.
const char *RimLoader_ProblemWords(RimProblem problem);

// One colour of a picture's colour table: red, green and blue, each from 0 to 255.
struct ColourRegister
{
	uint8_t red;
	uint8_t green;
	uint8_t blue;
};

// chunk IDs
const int LIST = 'LIST';
// The chunk name FORM, which opens a picture file.
const int FORM = 'FORM';
// The chunk name CAT, a catalogue of parts.
const int CAT  = 'CAT ';

// The chunk name ILBM, the kind of picture a FORM holds.
const int ILBM = 'ILBM';
// The chunk name BMHD, the picture's header.
const int BMHD = 'BMHD';
// The chunk name CMAP, the picture's colour table.
const int CMAP = 'CMAP';
// The chunk name BODY, the picture's data.
const int BODY = 'BODY';
// The chunk name PROP, properties shared by pictures.
const int PROP = 'PROP';
// The chunk name TRAN, a transparency chunk.
const int TRAN = 'TRAN';

// Reads a picture file (a .RIM, in the IFF picture format) in steps: Open reads and checks its parts up to the picture's data, and Decode unpacks the picture into the caller's memory. Every size in the file is checked before memory is spent on it, and the level's allowance of picture bytes is held to.
class RimLoader
{
	public:
		RimLoader();   // a loader with no picture open, its header all 0, which Open refuses until a file sets it
		// Opens the picture's file and reads its parts up to its data, checking each against its limits. False if the picture is not used: Problem says why.
		bool Open(const std::string &fileName);
		// Unpacks the picture's data into dest, a row at a time, destPitch bytes apart. False if there is no place to write or the data ran out before the picture was done.
		bool Decode(uint8_t *dest, uint32_t destPitch);
		// Gives the picture's width and height from its header.
		void GetDimensions(uint32_t &width, uint32_t &height);
		RimProblem Problem() const;     // why Open or Decode said no
		FileStreamIdentity FileIdentity() { return file.Identity(); }   // which file the picture was opened from (FileStreamIdentity): the editor's picker keys by it
		size_t ReadsMade() const { return file.ReadsMade(); }   // the reads its file has taken so far (rim_test: a picture in a few, never one a byte)

	private:
		bool Refuse(RimProblem why);   // keeps why the picture is not used, charges the level for the time a picture took to read, and gives false
		// The most of its data a picture of this size can use, past which a packed picture is refused.
		uint64_t MostBodyBytes() const;
		// Unpacks one row of one plane from the picture's byte-run packing (a run of one byte, a stretch of bytes taken as they are, or a no-op) until the row's bytes are done, and gives how many.
		uint32_t GetUnpackedBytes();
		// Whether the picture's data can be as long as its size says, before anything is allocated for it, and is inside the file.
		bool BodyCanHoldThePicture();
		// Whether the level's allowance has room for this picture's real size. If so it is charged.
		bool LevelHasRoomForThePicture();
		// The next byte of the picture's data, or 0 and a note that there is none left. The data is read kRimBodyRead bytes at a time, never more than is left of it.
		uint8_t NextBodyByte();
		// Unpacks the picture's whole data, row by row.
		uint32_t GetBody();
		// Unpacks one scan line: a row for each plane, and then turns the planes into one colour number for each pixel and writes the pixels to the picture. A line that ran out is not written.
		uint32_t GetScanLine();
		// Takes one row of one plane as it is, for a picture that is not packed.
		uint32_t GetUncompressedBytes();
		// One row of one plane: taken as it is, or unpacked, as the picture's packing says.
		uint32_t GetRow();
		// Reads the picture's header chunk and checks it: a size, planes and packing that are allowed.
		bool HandleBMHD();
		// Reads the picture's colour table chunk, refusing one with more colours than a pixel can name or that runs past the end of the file.
		bool HandleCMAP();
		// Skips the one byte that follows a chunk of odd size.
		void OddChunkSizeCheck();
		// The colour of the picture's table for a number. A number past the end of the table, or no table at all, gives black.
		ColourRegister GetColour(uint32_t index) const;

		FileStream file;

		uint32_t chunkSize;
		uint32_t chunkID;

		BitMapHeader header;
		// The picture's colour table. It frees itself, and a copy of the loader gets a copy of it, where a plain block of memory
		// would have been freed twice. It knows how many colours it holds, so no separate count can disagree with it.
		std::vector<ColourRegister> colourMap;
		uint8_t  *src;
		uint8_t  *destRowStart;
		uint32_t rowBytes;

		std::vector<uint8_t> destRow;
		uint64_t bodyLeft;      // how much of the picture's data is still to be read
		std::vector<uint8_t> bodyRead;   // the packed data's bytes read so far and not yet taken (at most kRimBodyRead), and where the next is
		size_t bodyReadAt;
		bool ranOut;            // whether it ran out before the picture was finished
		RimProblem problem;
		uint32_t destRowIndex;

		// change this when code works
		uint8_t  *dest;
		uint32_t destPitch;
};
