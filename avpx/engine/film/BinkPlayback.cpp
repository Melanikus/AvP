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

// Modified 2026-11-05 for the AvP port:
//   the sound thread sleeps between its turns, as Smacker's does, and doesn't keep one core busy for as long as a film plays;
//   running out of memory is noticed; a thread that can't start counts as an error, and the decoding thread is noted as soon as it starts;
//   the decoder is closed once its threads have finished; the ring of sound is big enough for a film with very little of it
// Modified 2026-11-04 for the AvP port:
//   closing a video can't be held up by what's left of its sound
// Modified 2026-11-03 for the AvP port:
//   a Bink video with a frame rate below 1, no sound track or an odd sound buffer size can no longer crash
//   the game or write past its sound buffers
// Modified 2026-11-05 for the AvP port:
//   took out what was only for the XAudio2 sound backend, which nothing has built since OpenAL replaced it
// Modified 2026-12-01 for the AvP port (for alpha.1: the level music is Steam's FMVs\NN <name>.bik):
//   a file can be opened for its sound only (MusicPlayer.cpp): no texture is made for it, its stream has its volume before its sound starts,
//   a file with no sound is refused, and its frames come by its own clock (FmvPlayback_FrameDueMs), as Smacker's films' do since #330. A film
//   is opened and paced as it was

#include "BinkPlayback.h"
#include "FmvPlayback.h"
#include "console.h"
#include <assert.h>
#include "utilities.h"
#include "spelled_path.h"
#include "platform_time.h"

// How many bytes of sound make one piece the stream is given: 4096.
static const int kAudioBufferSize  = 4096;
// How many pieces the stream holds at once: 3.
static const int kAudioBufferCount = 3;
// How long a thread waits, in milliseconds, when it has nothing to do, so that it does not use the whole processor: a sixtieth of a second.
static const int kQuantum = 1000 / 60;

// The thread that decodes a Bink film: frame after frame, it asks the decoder for the next picture under the frame lock, puts the frame's sound into the ring, waits until the frame is due on the film's own clock, and loops or ends the film.
void *BinkDecodeThread(void *args);
// The thread that plays a Bink film's sound: whenever the ring holds a whole stream piece it reads it out and gives it to the stream, and starts the stream once it has some.
void *BinkAudioThread(void *args);

#ifdef _XBOX
	#include <algorithm>
#endif

// Opens a Bink film for playing: the name is spelled as the disk has it (a name the disk holds twice in different capitals is refused), the decoder opens the file, the sound stream, ring and buffers are made from the film's first sound track, and a texture for each plane of the picture (none for music). Then the decoding thread, and the sound thread if there is sound, start. Gives FMV_OK, or an error that says which part failed.
int BinkPlayback::Open(const std::string &fileName, bool isLooped, bool soundOnly, uint32_t volume)
{
#ifdef _XBOX
	_fileName = "d:/";
	_fileName += fileName;
#else
	// The decoder opens the file itself, with a standard stream, and knows nothing of the game's name finder, so the name is spelled as the disk has it here (spelled_path.h:
	// "fmvs/menubackground.bik" is "Menubackground.bik" on Steam's disk). A name the disk holds twice in different capitals is refused.
	if (!SpelledPath(fileName, &_fileName))
	{
		_fileName = fileName;
		Con_PrintError("can't open Bink file " + _fileName + ": the name is refused (a folder holds two names that differ only in capitals), or too long");
		return FMV_INVALID_FILE;
	}
#endif

	_isLooped = isLooped;
	_soundOnly = soundOnly;

#ifdef _XBOX

	// change forwardslashes in path to backslashes
	std::replace(_fileName.begin(), _fileName.end(), '/', '\\');

#endif

	// open the file
	_handle = Bink_Open(_fileName.c_str());
	if (!_handle.isValid)
	{
		Con_PrintError("can't open Bink file " + _fileName);
		return FMV_INVALID_FILE;
	}

	_frameRate = Bink_GetFrameRate(_handle);
	if (!(_frameRate >= 1.0f)) {
		Con_PrintError("Bink file " + _fileName + " has a frame rate below 1, playing it at 1 frame per second");
	}

	// get number of audio tracks available
	_nAudioTracks = Bink_GetNumAudioTracks(_handle);

	// music is its sound: a file with none is refused, not played as silence (the decoder is closed as this one is let go of)
	if (_soundOnly && !_nAudioTracks)
	{
		Con_PrintError("Bink file " + _fileName + " has no sound, so it can't be played as music");
		return FMV_INVALID_FILE;
	}

	_audioTrackInfos.resize(_nAudioTracks);

	// init the sound and video api stuff we need
	if (_nAudioTracks)
	{
		// get audio information for all available tracks
		for (uint32_t i = 0; i < _audioTrackInfos.size(); i++) {
			_audioTrackInfos[i] = Bink_GetAudioTrackDetails(_handle, i);
		}

		_audioTrackIndex = 0;

		uint32_t idealBufferSize = _audioTrackInfos[_audioTrackIndex].idealBufferSize;

		// create AudioStream (just for 1 track for now)
		_audioStream = new(std::nothrow) AudioStream();
		if (!_audioStream || !_audioStream->Init(_audioTrackInfos[_audioTrackIndex].nChannels, _audioTrackInfos[_audioTrackIndex].sampleRate, 16, kAudioBufferSize, kAudioBufferCount))
		{
			Con_PrintError("Failed to create _audioStream for Bink playback");
			return FMV_ERROR;
		}

		// music has its volume now, before its threads start, so its first sound is at it: the stream keeps the gain for when it plays
		if (_soundOnly)
		{
			_audioStream->SetVolume(volume);
		}

		// we need some temporary mAudio data storage space and a ring buffer instance
		// (the audio thread copies whole stream buffers through _audioData, which can be more than idealBufferSize)
		uint32_t audioDataSize = idealBufferSize;
		if (audioDataSize < _audioStream->GetBufferSize()) {
			audioDataSize = _audioStream->GetBufferSize();
		}
		_audioData = new(std::nothrow) uint8_t[audioDataSize];
		if (_audioData == NULL)
		{
			Con_PrintError("Failed to create _audioData stream buffer for Bink playback");
			return FMV_ERROR;
		}

		_ringBuffer = new(std::nothrow) RingBuffer();
		if (!_ringBuffer || !_ringBuffer->Init(FmvPlayback_RingSize(idealBufferSize, _audioStream->GetBufferSize(), kAudioBufferCount)))
		{
			Con_PrintError("Failed to create _ringBuffer for Bink playback");
			return FMV_ERROR;
		}

		_audioDataBuffer = new(std::nothrow) uint8_t[idealBufferSize];
		if (_audioDataBuffer == NULL)
		{
			Con_PrintError("Failed to create _audioDataBuffer for Bink playback");
			return FMV_ERROR;
		}
		_audioDataBufferSize = idealBufferSize;
	}

	Bink_GetFrameSize(_handle, _frameWidth, _frameHeight);

	// determine how many textures we need: none for music, whose picture is never drawn
	if (_soundOnly)
	{
		_frameTextureIDs.clear();
		_nTextureBits = 8;
	}
	else if (/* can gpu do shader yuv->rgb? */ 1) // TODO
	{
		_frameTextureIDs.resize(3);
		_frameTextureIDs[0] = MISSING_TEXTURE;
		_frameTextureIDs[1] = MISSING_TEXTURE;
		_frameTextureIDs[2] = MISSING_TEXTURE;
		_nTextureBits = 8;
	}
	else
	{
		// do CPU YUV->RGB with a single 32bit texture
		_frameTextureIDs.resize(1);
		_frameTextureIDs[0] = MISSING_TEXTURE;
		_nTextureBits = 32;
	}

	for (uint32_t i = 0; i < _frameTextureIDs.size(); i++)
	{
		uint32_t width  = _frameWidth;
		uint32_t height = _frameHeight;

		// the first texture is fullsize, the second two are quartersize
		if (i > 0)
		{
			width  /= 2;
			height /= 2;
		}

		// create the texture with desired parameters
		_frameTextureIDs[i] = Tex_Create(/*"CUTSCENE_"*/fileName + Util::IntToString(i), width, height, _nTextureBits, TextureUsage_Dynamic);
		if (_frameTextureIDs[i] == MISSING_TEXTURE)
		{
			Con_PrintError("Unable to create texture(s) for FMV playback");
			return FMV_ERROR;
		}
	}

	_fmvPlaying   = true;
	_audioStarted = false;
	_frameReady   = false;
	_texturesReady = false;

	// the clock a level's music's frames are due by starts here, before its threads do (see FmvPlayback_FrameDueMs)
	_filmStartMs = Platform_Milliseconds();

	// These used to return false, which is the same number as FMV_OK, so a film with no threads counted as playing. The decoding thread was also only noted at the very end,
	// so if the sound thread then couldn't start, nothing waited for the decoding thread to finish, and it went on using memory that had been let go of.
	if (pthread_mutex_init(&_frameCriticalSection, NULL) != 0) {
		_fmvPlaying = false;
		return FMV_ERROR;
	}
	_frameCriticalSectionInited = true;

	// now start the threads
	if (pthread_create(&_decodeThreadHandle, NULL, BinkDecodeThread, static_cast<void*>(this)) != 0) {
		_fmvPlaying = false;
		return FMV_ERROR;
	}
	_decodeThreadInited = true;

	if (_nAudioTracks) {
		if (pthread_create(&_audioThreadHandle, NULL, BinkAudioThread, static_cast<void*>(this)) != 0) {
			_fmvPlaying = false;
			return FMV_ERROR;
		}
		_audioThreadInited  = true;
	}

	return FMV_OK;
}

// Stops the film and lets go of everything: the sound stream first, then both threads are waited for, then the buffers, the textures and the decoder.
BinkPlayback::~BinkPlayback()
{
	_fmvPlaying = false;

	// The decoding thread can be waiting for the sound to use up what it has, so the sound stops first
	if (_audioStream)
	{
		_audioStream->Stop();
	}

	if (_decodeThreadInited) {
		pthread_join(_decodeThreadHandle, NULL);
	}
	if (_audioThreadInited) {
		pthread_join(_audioThreadHandle, NULL);
	}

	if (_frameCriticalSectionInited)
	{
		pthread_mutex_destroy(&_frameCriticalSection);
		_frameCriticalSectionInited = false;
	}

	if (_nAudioTracks)
	{
		delete _audioStream;
		delete[] _audioData;
		delete[] _audioDataBuffer;
		delete _ringBuffer;
	}

	for (uint32_t i = 0; i < _frameTextureIDs.size(); i++) {
		Tex_Release(_frameTextureIDs[i]);
	}

	// nothing is using the decoder now that the threads have finished
	Bink_Close(_handle);
}

// Asks the film to stop. The threads end by themselves, and the destructor waits for them.
void BinkPlayback::Close()
{
	_fmvPlaying = false;
}

// Whether the film is still playing.
bool BinkPlayback::IsPlaying()
{
	return _fmvPlaying;
}

// copies a decoded Bink YUV frame to texture(s) for GPU to convert via shader
bool BinkPlayback::ConvertFrame()
{
	if (!_fmvPlaying) {
		return false;
	}

	// critical section
	pthread_mutex_lock(&_frameCriticalSection);

	for (uint32_t i = 0; i < _frameTextureIDs.size(); i++)
	{
		uint8_t *originalDestPtr = NULL;
		uint32_t pitch = 0;

		uint32_t width  = 0;
		uint32_t height = 0;

		// get width and height
		Tex_GetDimensions(_frameTextureIDs[i], width, height);

		// lock the texture
		if (Tex_Lock(_frameTextureIDs[i], &originalDestPtr, &pitch, TextureLock_Discard)) // only do below if lock succeeds
		{
			for (uint32_t y = 0; y < height; y++)
			{
				uint8_t *destPtr = originalDestPtr + (y * pitch);
				uint8_t *srcPtr  = _yuvBuffer[i].data + (y * _yuvBuffer[i].pitch);

				// copy entire width row in one go
				memcpy(destPtr, srcPtr, width * sizeof(uint8_t));

				destPtr += width * sizeof(uint8_t);
				srcPtr  += width * sizeof(uint8_t);
			}

			// unlock texture
			Tex_Unlock(_frameTextureIDs[i]);
		}
	}

	// set this value to true so we can now begin to draw the textured fmv frame
	_texturesReady = true;

	_frameReady = false;

	pthread_mutex_unlock(&_frameCriticalSection);

	return true;
}

// The thread that decodes a Bink film: frame after frame, it asks the decoder for the next picture under the frame lock, puts the frame's sound into the ring, waits until the frame is due on the film's own clock, and loops or ends the film.
void *BinkDecodeThread(void *args)
{
	BinkPlayback *fmv = static_cast<BinkPlayback*>(args);

	// frame time in ms, 1000 / (int32_t)_frameRate as before. The rate comes from the file: one below 1 (or NaN) made
	// that an integer division by zero, so treat it as 1 frame per second; a rate too big for an int32_t (undefined
	// conversion) gives 0 ms, like every rate above 1000.
	// (BinkPlayback::Open logs such a rate.)
	int32_t frameTime;
	if (!(fmv->_frameRate >= 1.0f))
	{
		frameTime = 1000;
	}
	else if (fmv->_frameRate >= 2147483648.0f)
	{
		frameTime = 0;
	}
	else
	{
		frameTime = 1000 / (int32_t)fmv->_frameRate;
	}

	while (Bink_GetCurrentFrameNum(fmv->_handle) < Bink_GetNumFrames(fmv->_handle))
	{
		// check if we should still be playing or not
		if (!fmv->IsPlaying()) {
			break;
		}

		uint32_t startTime = Platform_Milliseconds();

		// critical section
		pthread_mutex_lock(&fmv->_frameCriticalSection);

		Bink_GetNextFrame(fmv->_handle, fmv->_yuvBuffer);

		// we have a new frame and we're ready to use it
		fmv->_frameReady = true;

		pthread_mutex_unlock(&fmv->_frameCriticalSection);

		// without an audio track there is no audio buffer, ring buffer or stream (Open only makes them for
		// _nAudioTracks > 0), so only ask for audio data when there is a track
		uint32_t audioSize = 0;
		if (fmv->_nAudioTracks) {
			audioSize = Bink_GetAudioData(fmv->_handle, 0, (int16_t*)fmv->_audioDataBuffer);
			// the in-tree decoder never returns more than the buffer holds (BK-P4); an older libbinkdec could
			if (audioSize > fmv->_audioDataBufferSize) {
				audioSize = fmv->_audioDataBufferSize;
			}
		}

		if (audioSize)
		{
			uint32_t freeSpace = fmv->_ringBuffer->GetWritableSize();

//			assert(freeSpace >= audioSize);

			if (audioSize > freeSpace)
			{
				while (audioSize > fmv->_ringBuffer->GetWritableSize())
				{
					// little bit of insurance in case we get stuck in here
					if (!fmv->_fmvPlaying) {
						break;
					}

					// wait for the audio buffer to tell us it's just freed up another audio buffer for us to fill
					fmv->_audioStream->WaitForFreeBuffer();
				}
			}

			fmv->_ringBuffer->WriteData((uint8_t*)&fmv->_audioDataBuffer[0], audioSize);
		}

		if (fmv->_soundOnly)
		{
			// A LEVEL'S MUSIC GOES BY ITS OWN CLOCK (FmvPlayback_FrameDueMs): each frame waits until its own time, counted from the opening, so a
			// frame that came late is made up on the next one instead of adding up. 66 ms sleeps for 66.67 ms of sound ran a film's sound dry at
			// about 2:20 (#330), and every track is longer. Never more than a second, the longest a frame can be; a frame
			// already late waits 1 ms, so the other threads get their turn. The time since the start is right across timeGetTime going round.
			uint64_t const due = FmvPlayback_FrameDueMs(Bink_GetCurrentFrameNum(fmv->_handle), fmv->_frameRate);
			uint32_t const now = Platform_Milliseconds() - fmv->_filmStartMs;
			uint64_t const wait = (due > now) ? due - now : 1;

			Platform_Sleep((DWORD)((wait < 1000) ? wait : 1000));
		}
		else
		{
			uint32_t endTime = Platform_Milliseconds();

			// sleep for frame time minus time to decode frame
			int32_t timeToSleep = frameTime - (endTime - startTime);
			if (timeToSleep < 0) {
				timeToSleep = 1;
			}

			Platform_Sleep(timeToSleep);
		}

		if (fmv->_isLooped)
		{
			// handle looping
			if (Bink_GetCurrentFrameNum(fmv->_handle) >= Bink_GetNumFrames(fmv->_handle)) {
				Bink_GotoFrame(fmv->_handle, 0);
			}
		}
	}
	
	/*
	  We might get to this point because we've played all frames - rather than the game code asking us to stop, 
	  or the user interrupting the FMV. Setting _fmvPlaying to false will ensure that the audio decoding thread knows to quit
	 */
	fmv->_fmvPlaying = false;
	return 0;
}

// The thread that plays a Bink film's sound: whenever the ring holds a whole stream piece it reads it out and gives it to the stream, and starts the stream once it has some.
void *BinkAudioThread(void *args)
{

	BinkPlayback *fmv = static_cast<BinkPlayback*>(args);

	int startTime = 0;
	int endTime = 0;
	int timetoSleep = 0;

	while (fmv->_fmvPlaying)
	{
		startTime = Platform_Milliseconds();

		uint32_t nBuffersFree = fmv->_audioStream->GetNumFreeBuffers();

		while (nBuffersFree)
		{
			uint32_t readableAudio = fmv->_ringBuffer->GetReadableSize();

			// can we fill a buffer
			uint32_t bufferSize = fmv->_audioStream->GetBufferSize();

			if (readableAudio >= bufferSize)
			{
				fmv->_ringBuffer->ReadData  (fmv->_audioData, bufferSize);
				fmv->_audioStream->WriteData(fmv->_audioData, bufferSize);
				nBuffersFree--;

				if (fmv->_audioStarted == false)
				{
					fmv->_audioStream->Play();
					fmv->_audioStarted = true;
				}
			}
			else
			{
				// not enough _audioData available this time
				break;
			}
		}

		endTime = Platform_Milliseconds();

		timetoSleep = endTime - startTime;
		timetoSleep -= kQuantum;

		if (timetoSleep < 0 || timetoSleep > kQuantum) {
			timetoSleep = 1;
		}

		Platform_Sleep(timetoSleep);
	}

	return 0;
}
