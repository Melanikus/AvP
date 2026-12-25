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
//   a film's handle starts out as not open

#ifndef _BinkPlayback_h_
#define _BinkPlayback_h_

#include "BinkDecoder.h"
#include "RingBuffer.h"
#include "AudioStreaming.h"
#include "TextureManager.h"
#define HAVE_STRUCT_TIMESPEC
#include <pthread.h>

// A Bink film being played: the decoder, its sound (stream, ring and buffers), the textures its picture is copied into, and the threads that decode and play it.
class BinkPlayback
{
	private:
		std::string _fileName;

		// thread handles
		pthread_t _decodeThreadHandle;
		pthread_t _audioThreadHandle;
		bool _decodeThreadInited;
		bool _audioThreadInited;
		bool _frameCriticalSectionInited;

	public:
		BinkHandle _handle;

		// audio
		uint32_t _nAudioTracks;
		std::vector<AudioInfo> _audioTrackInfos;

		uint32_t _audioTrackIndex;

		AudioStream	 *_audioStream;
		RingBuffer	 *_ringBuffer;
		uint8_t		 *_audioData;
		uint8_t		 *_audioDataBuffer;
		uint32_t	  _audioDataBufferSize;

		// video
		YUVbuffer _yuvBuffer;

		std::vector<texID_t> _frameTextureIDs;

		uint32_t _textureWidth;
		uint32_t _textureHeight;
		uint32_t _frameWidth;
		uint32_t _frameHeight;
		uint8_t  _nTextureBits;

		pthread_mutex_t _frameCriticalSection;

		volatile bool _fmvPlaying;
		volatile bool _frameReady;
		bool _audioStarted;
		volatile bool _texturesReady;
		bool _isLooped;
		float _frameRate;
		bool _soundOnly;          // a level's music: no picture, its frames by its own clock (Open, BinkDecodeThread)
		uint32_t _filmStartMs;    // Platform_Milliseconds as its threads were started: the clock a level's music's frames are due by

		// Makes a film that is not open yet: no decoder handle, no sound, no threads.
		BinkPlayback() :
			_decodeThreadInited(false),
			_audioThreadInited(false),
			_frameCriticalSectionInited(false),
			_audioStream(0),
			_ringBuffer(0),
			_nAudioTracks(0),
			_audioData(0),
			_audioDataBuffer(0),
			_audioDataBufferSize(0),
			_audioTrackIndex(0),
			_textureWidth(0),
			_textureHeight(0),
			_frameWidth(0),
			_frameHeight(0),
			_fmvPlaying(false),
			_frameReady(false),
			_audioStarted(false),
			_texturesReady(false),
			_isLooped(false),
			_frameRate(0),
			_soundOnly(false),
			_filmStartMs(0)
			{
				_handle.isValid = false;
				_handle.instanceIndex = -1;
			}
		// Stops the film and lets go of everything: the sound stream first, then both threads are waited for, then the buffers, the textures and the decoder.
		~BinkPlayback();

		// functions
		// soundOnly: a level's music (MusicPlayer.cpp), its sound only, at volume; no texture is made, and a file with no sound is refused
		int	Open(const std::string &fileName, bool isLooped = false, bool soundOnly = false, uint32_t volume = 0);
		// Asks the film to stop.
		void Close();
		// Whether the film is still playing.
		bool IsPlaying();
		// Copies the decoded picture's three planes, row by row under the frame lock, into the film's three textures, which the card turns into colour. False when the film is not playing.
		bool ConvertFrame();
		// Declared here and defined nowhere in the program.
		bool ConvertFrame(uint32_t width, uint32_t height, uint8_t *bufferPtr, uint32_t pitch);
};

#endif