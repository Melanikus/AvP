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

// Modified 2026-11-03 for the AvP port:
//   a Smacker video with a frame rate below 1, no sound track or an odd sound buffer size can no longer crash
//   the game or write past its sound buffers
// Modified 2026-11-05 for the AvP port:
//   took out what was only for the XAudio2 sound backend, which nothing has built since OpenAL replaced it
//   the ring of sound is big enough for a film with very little of it; running out of memory for a sound stream is noticed
// Modified 2026-11-04 for the AvP port:
//   a video bigger than the picture it plays on only fills that picture, instead of writing past the end of it;
//   closing a video lets go of its decoder, and can't be held up by what's left of its sound; failing to start a thread counts as failing to open
// Modified 2026-11-30 for the AvP port:
//   the frames come by the film's own clock (FmvPlayback_FrameDueMs), so its sound can't run dry while the picture goes on; the log says
//   when a film starts and ends, how far it has got every 1,000 frames, and when its sound ran dry

#include "SmackerPlayback.h"
#include "FmvPlayback.h"
#include "console.h"
#include "logstring.h"
#include "plain_file_name.h"
#include "spelled_path.h"
#include <assert.h>
#include <new>
#include <stdio.h>
#include <string>
#include "platform_time.h"

// How many bytes of sound make one piece the stream is given: 4096.
static const int kAudioBufferSize  = 4096;
// How many pieces the stream holds at once: 3.
static const int kAudioBufferCount = 3;
// How long a thread waits, in milliseconds, when it has nothing to do, so that it does not use the whole processor: a sixtieth of a second.
static const int kQuantum = 1000 / 60;

// The thread that decodes a Smacker film: frame after frame, it asks the decoder for the next frame, puts the frame's sound into the ring, waits until the frame is due on the film's own clock, says in the log how far it has got every 1,000 frames, and ends the film after the last frame (going back to the first frame of a looped film is commented out).
void *SmackerDecodeThread(void *args);
// The thread that plays a Smacker film's sound: whenever the ring holds a whole stream piece it reads it out and gives it to the stream, which says if the sound had run dry and was played again.
void *SmackerAudioThread(void *args);

// ---- The film's lines in the log

// Milliseconds as the log shows them, in seconds: "140.21 s", "-0.53 s"
static std::string SecondsForLog(int64_t ms)
{
	bool const below = (ms < 0);
	uint64_t const size = below ? (uint64_t)(-(ms + 1)) + 1 : (uint64_t)ms;
	char hundredths[8];

	snprintf(hundredths, sizeof(hundredths), "%02u", (unsigned)((size % 1000) / 10));

	return std::string(below ? "-" : "") + std::to_string((unsigned long long)(size / 1000)) + "." + hundredths + " s";
}

// A frame rate as the log shows it: "15.00". It comes from the film's file, so it may be no number at all
static std::string FrameRateForLog(float rate)
{
	if (!(rate >= 1.0f))
	{
		return "1 (its file says less, or no number)";
	}

	if (!(rate <= 1000000.0f))
	{
		return "more than a million";
	}

	char text[32];
	snprintf(text, sizeof(text), "%.2f", (double)rate);

	return text;
}

// Bytes of sound as time, at the stream's bytes a second. More than a billion seconds is shown as a billion
static int64_t SoundMs(uint64_t bytes, uint32_t bytesPerSecond)
{
	if (bytesPerSecond == 0)
	{
		return 0;
	}

	uint64_t const seconds = bytes / bytesPerSecond;

	if (seconds > 1000000000ull)
	{
		return 1000000000000ll;
	}

	return (int64_t)(seconds * 1000 + (bytes % bytesPerSecond) * 1000 / bytesPerSecond);
}

// "film: FMVs/message277.smk, frame 2100 of 3509"
std::string SmackerPlayback::WhereForLog()
{
	return "film: " + _nameForLog + ", frame " + std::to_string((unsigned long long)_currentFrame.load()) + " of " + std::to_string((unsigned long long)_frameCount);
}

// HOW FAR IT HAS GOT, every 1,000 frames (the decoding thread): the wall clock against the film's own; and how much of its sound has been
// decoded against how much has been heard, which is how far the sound is ahead. If that comes down to 0, its sound runs dry.
void SmackerPlayback::LogHowFar(uint32_t frame)
{
	uint32_t const wallMs = Platform_Milliseconds() - _filmStartMs;
	std::string line = WhereForLog() + ": " + SecondsForLog(wallMs) + " on the wall clock, " + SecondsForLog((int64_t)FmvPlayback_FrameDueMs(frame, _frameRate)) + " on its own";

	if (_audioStream)
	{
		uint32_t const perSecond = _audioStream->GetBytesPerSecond();
		int64_t const decodedMs = SoundMs(_soundBytesDecoded, perSecond);
		int64_t const heardMs = SoundMs(_audioStream->GetBytesHeard(), perSecond);

		line += "; its sound decoded " + SecondsForLog(decodedMs) + ", heard " + SecondsForLog(heardMs) + ": " + SecondsForLog(decodedMs - heardMs) + " ahead";
	}

	LogString(line);
}

// Stops the film and lets go of everything: the sound stream first, then both threads are waited for, then the buffers and the decoder.
SmackerPlayback::~SmackerPlayback()
{
	// for the end line: how much of its sound has been heard, before Stop cuts off what's left
	uint64_t const heardAtEnd = (_audioStream && _decodeThreadInited) ? _audioStream->GetBytesHeard() : 0;

	_fmvPlaying = false;

	// The decoding thread can be waiting for the sound to use up what it has. A film can set its sound to play slowly enough for that to take over an hour, so the sound stops first.
	if (_audioStream)
	{
		_audioStream->Stop();
	}

	// wait for threads to finish
	if (_decodeThreadInited) {
		pthread_join(_decodeThreadHandle, NULL);
	}
	if (_audioThreadInited) {
		pthread_join(_audioThreadHandle, NULL);
	}
	
	if (_frameCriticalSectionInited) {
		pthread_mutex_destroy(&_frameCriticalSection);
	}

	// THE FILM'S END LINE, for a film that played: how many of its frames, how long, and what came of its sound
	if (_decodeThreadInited)
	{
		std::string line = "film: " + _nameForLog + " ends: " + std::to_string((unsigned long long)_currentFrame.load()) + " of " + std::to_string((unsigned long long)_frameCount)
		                 + " frames, " + SecondsForLog(_wallMsAtEnd) + " on the wall clock, " + SecondsForLog((int64_t)FmvPlayback_FrameDueMs(_currentFrame.load(), _frameRate)) + " on its own";

		if (_audioStream)
		{
			uint32_t const perSecond = _audioStream->GetBytesPerSecond();

			line += "; its sound decoded " + SecondsForLog(SoundMs(_soundBytesDecoded, perSecond)) + ", fed " + SecondsForLog(SoundMs(_audioStream->GetBytesFed(), perSecond))
			      + ", heard " + SecondsForLog(SoundMs(heardAtEnd, perSecond)) + "; found stopped " + std::to_string((unsigned long long)_audioStream->GetTimesFoundStopped())
			      + " times, ran dry and played again " + std::to_string((unsigned long long)_audioStream->GetTimesPlayedAgain());
		}
		else
		{
			line += "; no sound";
		}

		LogString(line);
	}

	delete[] _frame;

	if (_nAudioTracks)
	{
		delete _audioStream;
		delete[] _audioData;
		delete[] _audioDataBuffer;
		delete _ringBuffer;
	}

	// nothing is using the decoder now that the threads have finished
	Smacker_Close(_handle);
}

// Opens a Smacker film for playing: the name is spelled as the disk has it, the decoder opens the file, the picture buffer is made, the sound stream, ring and buffers are made from the first sound track, and the threads start. Gives FMV_OK, or an error that says which part failed. The log says what the film is.
int SmackerPlayback::Open(const std::string &fileName, bool isLooped)
{
#ifdef _XBOX
	_fileName = "d:/";
	_fileName += fileName;
#else
	// The decoder opens the file itself, with a standard stream, and knows nothing of the game's name finder, so the name is spelled as the disk has it here (spelled_path.h).
	// A name the disk holds twice in different capitals is refused.
	if (!SpelledPath(fileName, &_fileName))
	{
		_fileName = fileName;
		Con_PrintError("can't open Smacker file " + PlainFileName_Printable(fileName.c_str()) + ": the name is refused (a folder holds two names that differ only in capitals), or too long");
		return FMV_INVALID_FILE;
	}
#endif

	// the name comes from the level, so the log shows it with no control characters, and not too long (Tao 3)
	_nameForLog = PlainFileName_Printable(fileName.c_str());

	_isLooped = isLooped;

	// open the file
	_handle = Smacker_Open(_fileName.c_str());
	if (!_handle.isValid)
	{
		Con_PrintError("can't open Smacker file " + _fileName);
		return FMV_INVALID_FILE;
	}

	Smacker_GetFrameSize(_handle, _frameWidth, _frameHeight);

	_frame = new(std::nothrow) uint8_t[_frameWidth * _frameHeight];
	if (!_frame) {
		Con_PrintError("can't allocate frame memory for Smacker file " + _fileName);
		return FMV_ERROR;
	}

	_nAudioTracks = Smacker_GetNumAudioTracks(_handle);

	if (_nAudioTracks)
	{
		// get audio details (just for the first track)
		SmackerAudioInfo info = Smacker_GetAudioTrackDetails(_handle, 0);

		_sampleRate = info.sampleRate;

		_audioStream = new(std::nothrow) AudioStream();

		assert(info.bitsPerSample != 0);

		if (!_audioStream || !_audioStream->Init(info.nChannels, info.sampleRate, info.bitsPerSample, kAudioBufferSize, kAudioBufferCount))
		{
			Con_PrintError("Failed to create _audioStream for Smacker playback");
			return FMV_ERROR;
		}

		// we need some temporary audio data storage space and a ring buffer instance
		// (the audio thread copies whole stream buffers through _audioData, which can be more than idealBufferSize)
		uint32_t audioDataSize = info.idealBufferSize;
		if (audioDataSize < _audioStream->GetBufferSize()) {
			audioDataSize = _audioStream->GetBufferSize();
		}
		_audioData = new(std::nothrow) uint8_t[audioDataSize];
		if (_audioData == NULL)
		{
			Con_PrintError("Failed to create _audioData stream buffer for Smacker playback");
			return FMV_ERROR;
		}

		_ringBuffer = new(std::nothrow) RingBuffer();
		if (!_ringBuffer || !_ringBuffer->Init(FmvPlayback_RingSize(info.idealBufferSize, _audioStream->GetBufferSize(), kAudioBufferCount)))
		{
			Con_PrintError("Failed to create _ringBuffer for Smacker playback");
			return FMV_ERROR;
		}

		_audioDataBuffer = new(std::nothrow) uint8_t[info.idealBufferSize];
		if (_audioDataBuffer == NULL)
		{
			Con_PrintError("Failed to create _audioDataBuffer for Smacker playback");
			return FMV_ERROR;
		}
		_audioDataBufferSize = info.idealBufferSize;
	}

	_frameRate = Smacker_GetFrameRate(_handle);
	if (!(_frameRate >= 1.0f)) {
		Con_PrintError("Smacker file " + _fileName + " has a frame rate below 1, playing it at 1 frame per second");
	}

	_frameCount = Smacker_GetNumFrames(_handle);

	_fmvPlaying = true;
	_audioStarted = false;

	// the film's clock starts here, before its threads do (see FmvPlayback_FrameDueMs)
	_filmStartMs = Platform_Milliseconds();

	// These used to return false, which is the same number as FMV_OK, so a film with no threads counted as playing.
	if (pthread_mutex_init(&_frameCriticalSection, NULL) != 0) {
		_fmvPlaying = false;
		return FMV_ERROR;
	}
	_frameCriticalSectionInited = true;

	// now start the threads
	if (pthread_create(&_decodeThreadHandle, NULL, SmackerDecodeThread, static_cast<void*>(this)) != 0) {
		_fmvPlaying = false;
		return FMV_ERROR;
	}
	_decodeThreadInited = true;

	if (_nAudioTracks) {
		if (pthread_create(&_audioThreadHandle, NULL, SmackerAudioThread, static_cast<void*>(this)) != 0) {
			_fmvPlaying = false;
			return FMV_ERROR;
		}
		_audioThreadInited = true;
	}

	// THE FILM'S START LINE: what it is, as its file says
	std::string line = "film: " + _nameForLog + " starts: " + std::to_string((unsigned long long)_frameCount) + " frames at " + FrameRateForLog(_frameRate)
	                 + " a second, " + SecondsForLog((int64_t)FmvPlayback_FrameDueMs(_frameCount, _frameRate)) + " long";

	if (_audioStream)
	{
		line += "; its sound " + std::to_string((unsigned long long)_audioStream->GetBytesPerSecond()) + " bytes a second, " + std::to_string((unsigned long long)_sampleRate)
		      + " Hz, in pieces of " + std::to_string((unsigned long long)_audioStream->GetBufferSize()) + " bytes, " + std::to_string((unsigned long long)kAudioBufferCount) + " at once";
	}
	else
	{
		line += "; no sound";
	}

	LogString(line);

	return FMV_OK;
}

// Asks the film to stop.
void SmackerPlayback::Close()
{
	_fmvPlaying = false;
}

// Whether the film is still playing.
bool SmackerPlayback::IsPlaying()
{
	return _fmvPlaying;
}

// Copies the film's present picture, through its palette, into the buffer given as bytes of blue, green, red and alpha. It fills only the rows and columns that both the film and the buffer have, so a video of another size than the buffer is clipped, never written past it. With no buffer it only takes the frame.
bool SmackerPlayback::ConvertFrame(uint32_t width, uint32_t height, uint8_t *bufferPtr, uint32_t pitch)
{
	if (!_fmvPlaying) {
		return false;
	}

	if (!bufferPtr)
	{
		_frameReady = false;
		return true;
	}

	// critical section
	pthread_mutex_lock(&_frameCriticalSection);

	Smacker_GetPalette(_handle, _palette);
	Smacker_GetFrame(_handle, _frame);

	// The video says what size it is, in its own file, and the caller says what size the picture is. They needn't match: the game's
	// message videos are 128 x 96 on a picture 128 x 128. So this fills only what both of them have. What's left of the video is skipped.
	uint32_t const rows    = (_frameHeight < height) ? _frameHeight : height;
	uint32_t const columns = (_frameWidth < width) ? _frameWidth : width;

	for (uint32_t y = 0; y < rows; y++)
	{
		uint8_t *destPtr = bufferPtr + y * pitch;
		uint32_t index = y * _frameWidth;

		for (uint32_t x = 0; x < columns; x++)
		{
			*destPtr++ = _palette[(_frame[index] * 3) + 2];
			*destPtr++ = _palette[(_frame[index] * 3) + 1];
			*destPtr++ = _palette[(_frame[index] * 3) + 0];
			*destPtr++ = 255; // alpha
			index++;
		}
	}

	_frameReady = false;

	pthread_mutex_unlock(&_frameCriticalSection);

	return true;
}

// The thread that decodes a Smacker film: frame after frame, it asks the decoder for the next frame, puts the frame's sound into the ring, waits until the frame is due on the film's own clock, says in the log how far it has got every 1,000 frames, and ends the film after the last frame (going back to the first frame of a looped film is commented out).
void *SmackerDecodeThread(void *args)
{
	SmackerPlayback *fmv = static_cast<SmackerPlayback*>(args);

	uint32_t trackIndex = 0;

	uint32_t nFrames = Smacker_GetNumFrames(fmv->_handle);

	// THE FILM'S OWN CLOCK (FmvPlayback_FrameDueMs): each frame waits until its own time, counted from the film's start, so a frame that came
	// late is made up on the next one instead of adding up. The rate comes from the file: one below 1 (or not a number) is played at 1 frame
	// a second, and a very big one as fast as it can. (SmackerPlayback::Open logs such a rate.)
	while (fmv->_currentFrame < nFrames)
	{
		// check if we should still be playing or not
		if (!fmv->IsPlaying()) {
			break;
		}

		// critical section
		pthread_mutex_lock(&fmv->_frameCriticalSection);

		Smacker_GetNextFrame(fmv->_handle);

		// we have a new frame and we're ready to use it
		fmv->_frameReady = true;

		pthread_mutex_unlock(&fmv->_frameCriticalSection);

		// without an audio track there is no audio buffer, ring buffer or stream (Open only makes them for
		// _nAudioTracks > 0), so only ask for audio data when there is a track
		uint32_t audioSize = 0;
		if (fmv->_nAudioTracks) {
			audioSize = Smacker_GetAudioData(fmv->_handle, trackIndex, (int16_t*)fmv->_audioDataBuffer);
			// the in-tree decoder never returns more than the buffer holds (SM-P1); an older libsmackerdec could
			if (audioSize > fmv->_audioDataBufferSize) {
				audioSize = fmv->_audioDataBufferSize;
			}
		}

		if (audioSize)
		{
			uint32_t freeSpace = fmv->_ringBuffer->GetWritableSize();

			// if we can't fit all our data..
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

			fmv->_ringBuffer->WriteData(fmv->_audioDataBuffer, audioSize);

			// for the log: how much sound it has decoded (it can't really reach the top, but a film's file can say anything)
			fmv->_soundBytesDecoded += (fmv->_soundBytesDecoded <= UINT64_MAX - audioSize) ? audioSize : 0;
		}

		// wait until the next frame's time on the film's clock: never more than a second, the longest a frame can be. A frame already late
		// waits 1 ms, as before, so the other threads get their turn. The time since the start is right across timeGetTime going round
		// after 49 days, because it's unsigned.
		uint64_t const due = FmvPlayback_FrameDueMs(fmv->_currentFrame + 1, fmv->_frameRate);
		uint32_t const now = Platform_Milliseconds() - fmv->_filmStartMs;
		uint64_t const wait = (due > now) ? due - now : 1;

		Platform_Sleep((DWORD)((wait < 1000) ? wait : 1000));

		uint32_t const frame = ++fmv->_currentFrame;

		// and every 1,000 frames, how far it has got (see LogHowFar)
		if (frame % 1000 == 0)
		{
			fmv->LogHowFar(frame);
		}

		if (fmv->_isLooped)
		{
			// handle looping
			if (fmv->_currentFrame >= Smacker_GetNumFrames(fmv->_handle)) {
//				Smacker_GotoFrame(fmv->_handle, 0);
			}
		}
	}

	/*
	  We might get to this point because we've played all frames - rather than the game code asking us to stop, 
	  or the user interrupting the FMV. Setting _fmvPlaying to false will ensure that the audio decoding thread knows to quit
	 */
	fmv->_wallMsAtEnd = Platform_Milliseconds() - fmv->_filmStartMs;
	fmv->_fmvPlaying = false;
	return 0;
}

// The thread that plays a Smacker film's sound: whenever the ring holds a whole stream piece it reads it out and gives it to the stream, which says if the sound had run dry and was played again.
void *SmackerAudioThread(void *args)
{

	SmackerPlayback *fmv = static_cast<SmackerPlayback*>(args);
	
	int32_t startTime = 0;
	int32_t endTime = 0;
	int32_t timetoSleep = 0;

	while (fmv->_fmvPlaying)
	{
		startTime = Platform_Milliseconds();

		uint32_t nBuffersFree = fmv->_audioStream->GetNumFreeBuffers();

		while (nBuffersFree)
		{
			uint32_t readableAudio = fmv->_ringBuffer->GetReadableSize();

			// check if we can fill a buffer
			uint32_t bufferSize = fmv->_audioStream->GetBufferSize();

			if (readableAudio >= bufferSize)
			{
				fmv->_ringBuffer->ReadData  (fmv->_audioData, bufferSize);

				// if the sound had run dry, the stream plays it again and says how; the log says where in the film
				AudioStream_RanDry ranDry;
				fmv->_audioStream->WriteData(fmv->_audioData, bufferSize, &ranDry);

				if (ranDry.found && ranDry.times <= kAudioStream_RanDryLinesMost)
				{
					LogString(fmv->WhereForLog() + ", " + SecondsForLog(Platform_Milliseconds() - fmv->_filmStartMs) + " on the wall clock: " + AudioStream_RanDryWords(ranDry));
				}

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