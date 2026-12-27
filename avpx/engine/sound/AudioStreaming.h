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

// Modified 2026-11-04 for the AvP port:
//   a stream remembers what it got as far as making, so that one that failed to start can be let go of
// Modified 2026-11-05 for the AvP port:
//   took out what was only for the XAudio2 sound backend, which nothing has built since OpenAL replaced it
// Modified 2026-11-08 for the AvP port:
//   an OpenAL stream's list of free buffers is only ever looked at with its lock held, and what its own thread and its user both
//   read is kept so that both can read it at once safely. Its code is in avpx/engine/sound/openal_stream.cpp. GetBytesWritten, which
//   was never written or used, is gone
// Modified 2026-11-08 for the AvP port:
//   GetNumSamplesWritten and GetWritableBufferSize, which the game never calls, are gone, with the count of samples written
// Modified 2026-11-30 for the AvP port:
//   a stream whose source ran dry is played again when its next piece comes, with the pieces already played taken back first, and
//   says so (AudioStream_RanDry); it says how much sound it was given and how much was heard

#ifndef _AudioStreaming_h_
#define _AudioStreaming_h_

#include <stdint.h>
#include <string>

// What a stream's calls give back: all well, an error, or out of memory.
enum
{
	AUDIOSTREAM_OK,
	AUDIOSTREAM_ERROR,
	AUDIOSTREAM_OUTOFMEMORY
};

#ifdef USE_OPENAL

#include <AL/al.h>
#include <pthread.h>
#include <deque>
#include <atomic>

struct sndSource;

// The stream's own thread: takes back each buffer OpenAL has played, so that it is free again, until the stream is stopped.
void *CheckProcessedBuffers(void *argument);

// A STREAM THAT RAN DRY: what a piece of sound found when it was given to OpenAL and the stream's source had stopped (see
// QueueAndPlayAgainIfRanDry). WriteData fills one in when it's handed one, so the stream's user can say in the log where it happened (a
// film says its name and frame); a stream handed none says it in the log itself.
struct AudioStream_RanDry
{
	bool     found;           // the source was found stopped. Nothing else here means anything unless this is true
	bool     playedAgain;     // and it was played again. False only for a stream stopped on purpose (Stop), which stays stopped
	uint32_t msSinceLastFed;  // since the piece before this one was given to OpenAL: how long the pieces were held up
	uint32_t queued;          // the pieces on its queue when it was found, this one included. All the others had been played
	uint32_t holds;           // how many pieces the stream holds
	uint32_t times;           // how many times this stream has been found stopped, this one included
};

// At most this many lines in the log about one stream running dry, so a stream that runs dry again and again can't fill the log. It goes
// on counting: the film's end line, or the stream's own last line, says how many times in all.
static const uint32_t kAudioStream_RanDryLinesMost = 20;

// The log's words for it, such as "its sound ran dry and was played again: found stopped 412 ms after its last piece, with 2 of the 3
// pieces it holds on its queue (1 already played, taken back first), time 1"
std::string AudioStream_RanDryWords(AudioStream_RanDry const &ranDry);

// A stream: sound that comes in pieces while it plays, such as the level's music or a film's sound. Two threads use one at once. Its
// user, such as the music thread, writes each piece into a free buffer and gives it to OpenAL to play. The stream's own thread
// (CheckProcessedBuffers) takes back each buffer OpenAL has played, so it's free again.
class AudioStream
{
	private:
		uint32_t	_currentBuffer;
		uint32_t	_nChannels;
		uint32_t	_rate;
		uint32_t	_bytesPerSample;
		ALuint		*_buffers;
		ALenum		_format;
		uint8_t		*_dataBuffers;

		// The buffers that are free to be written into. Both threads change this list, so nothing looks at it, not even at how long
		// it is, without _bufferMutex held. These three are the only way to it: each takes the lock, does its one thing, and lets go.
		std::deque<ALuint> _freeBufferQueue;

	public:
		// Makes a stream with nothing made yet: no source, no buffers, no locks, no thread.
		AudioStream();
		// Lets go of the stream: its thread, its source, its buffers and its locks, only of what Init got as far as making.
		~AudioStream();
		// Makes a stream of nBuffers buffers of bufferSize bytes for sound of a number of channels, a rate and a number of bits a sample: the OpenAL buffers, a source, the locks and the stream's thread. False if any of that cannot be made.
		bool Init(uint32_t nChannels, uint32_t rate, uint32_t bitsPerSample, uint32_t bufferSize, uint32_t nBuffers);
		// Stops the stream, with the locks taken in order, so that a piece written at the same moment cannot play the source again after it has stopped.
		int32_t  Stop();
		// Starts the stream's source playing, or plays it again after a stop.
		int32_t  Play();
		// Sets the stream's volume, with the source's lock held.
		int32_t  SetVolume(uint32_t volume);
		// Would set the stream's pan. It does nothing.
		int32_t  SetPan(uint32_t pan);
		// The stream's user gives it the next piece of sound, of the stream's buffer size. It goes into a free buffer, if there is one, and is queued on the source, which is played again if it ran dry. With ranDry given, it says there what it found.
		uint32_t WriteData(uint8_t *audioData, uint32_t size, AudioStream_RanDry *ranDry = NULL);
		// How many buffers are free to be written into.
		uint32_t GetNumFreeBuffers();
		// The size of one buffer, in bytes.
		uint32_t GetBufferSize();
		// Waits until a buffer is free to be written into, or until the stream stops.
		void WaitForFreeBuffer();

		// For the log: how much sound the stream was given, and how much of it OpenAL has played, in bytes; its bytes a second, to make
		// those into time; how many times a piece found its source stopped, and how many of those it ran dry and was played again
		uint64_t GetBytesFed();
		// How many bytes of what the stream was given OpenAL has played, counting the pieces taken back and how far OpenAL is into what is still on the queue.
		uint64_t GetBytesHeard();
		// The stream's bytes a second, to make bytes into time.
		uint32_t GetBytesPerSecond();
		// How many times a piece found the stream's source stopped.
		uint32_t GetTimesFoundStopped();
		// How many of those times the source ran dry and was played again.
		uint32_t GetTimesPlayedAgain();

		// The free buffers, with the lock held (see _freeBufferQueue above). With no lock made, because Init stopped early, there are
		// no free buffers, and nothing is taken or given back.
		bool TakeFreeBuffer(ALuint *buffer);   // takes the oldest free buffer, or says there's none
		void GiveBackBuffer(ALuint buffer);    // a buffer OpenAL has played is free again
		// How many buffers are free, counted with the lock held.
		uint32_t CountFreeBuffers();

		// PLAYED AGAIN WHEN IT RAN DRY (2026-11-30: a film's sound died in AvPx while its picture went on). A source that plays
		// out everything queued on it, because the pieces were held up for longer than the stream holds (a hitch), is stopped by OpenAL, and
		// a piece queued onto a stopped source is never heard. WriteData queues each piece and plays the source again if it finds it stopped
		// (QueueAndPlayAgainIfRanDry), once it has taken back the pieces already played, or OpenAL would play those again first.
		// _started: Play was called, and Stop wasn't since; only such a stream is played again, never one never played or one stopped on
		// purpose. It's read and changed only with _bufferMutex held, the lock Stop takes too, so a late piece can never play a stream that
		// Stop has just stopped.
		bool QueueAndPlayAgainIfRanDry(ALuint buffer, AudioStream_RanDry *ranDry);
		bool _started;
		bool _playedOnce;   // Play was called at least once: before that, a source found stopped is one another sound played, not one that ran dry

		// The sound system is ending: the stream lets go of its source, with every piece on it, and plays nothing from then on
		// (AudioStream_LetGoOfSources, in openal_shared.h, calls it for every stream that holds one). _source is only read or changed with
		// _sourceMutex held, once the stream has one
		void LetGoOfSource();

		// THE SOURCE'S QUEUE has one lock of its own, _sourceMutex: putting a piece on it and playing it again (the stream's user), and
		// taking a played piece off it (the stream's thread: TakeBackOnePlayedPiece) are each done whole with it held, so neither sees
		// the queue halfway through the other. With it held, _bufferMutex may be taken too, never the other way round. What's below it is
		// only read or changed with it held: when the last piece was given to OpenAL, how many times the source was found stopped, how
		// many of those it was played again, and whether its user said it in the log (a stream that did leaves its total to its user).
		bool TakeBackOnePlayedPiece();
		pthread_mutex_t _sourceMutex;
		bool _sourceMutexMade;
		uint64_t _lastFedMs;
		bool _fedBefore;
		uint32_t _timesFoundStopped;
		uint32_t _restarts;
		bool _userLogs;

		std::atomic<uint64_t> _bytesFed;   // added to by the stream's user, read for the log

		// what Init got as far as making, so that letting go of a stream only lets go of what there is
		bool _threadStarted;
		bool _mutexMade;

		uint32_t	_bufferCount;
		sndSource	*_source;
		pthread_t	_playbackThread;
		std::atomic<uint64_t> _totalBytesPlayed;   // added to by the stream's thread, read by the stream's user
		uint32_t	_bufferSize;
		pthread_mutex_t _bufferMutex;

		// Set by the stream's user and read by the stream's own thread, at the same time, so each is an atomic: a value two threads can
		// read and write at once without either seeing half of a change
		std::atomic<bool> _isPaused;
		std::atomic<bool> _isPlaying;
};

#endif

#ifdef _XBOX

#include <xtl.h>
#include <vector>

// For the Xbox build's stream: an event that is set when a buffer has finished.
struct StreamingVoiceContext
{
	HANDLE hBufferEndEvent;

	// Sets the event: a buffer has finished.
	void TriggerEvent()
	{
		SetEvent(hBufferEndEvent);
	}

	// Makes the event, not set at first; each wait that sees it set makes it not set again.
	StreamingVoiceContext() : hBufferEndEvent(CreateEvent(NULL, FALSE, FALSE, NULL))
	{
	}
	// Closes the event.
	virtual ~StreamingVoiceContext()
	{
		CloseHandle(hBufferEndEvent);
	}
};

// The Xbox build's stream, on the Xbox's own DirectSound stream. It is only declared: nothing in the program defines its functions, and nothing is built for the Xbox.
class AudioStream
{
	private:
		uint32_t	_bufferSize;
		uint32_t	_bufferCount;
		uint32_t	_currentBuffer;
		uint32_t	_nChannels;
		uint32_t	_rate;
		uint32_t	_bytesPerSample;
		bool		_isPaused;
		uint32_t    _volume;
		uint8_t	   *_buffers;
		std::vector<DWORD> _packetStatus;
		LPDIRECTSOUNDSTREAM _dsStreamBuffer;

	public:
		// Would make a stream with nothing made yet. Defined nowhere.
		AudioStream();
		// Would make a stream of nBuffers buffers of bufferSize bytes for sound of a number of channels, a rate and a number of bits a sample. Defined nowhere.
		bool Init(uint32_t channels, uint32_t rate, uint32_t bitsPerSample, uint32_t bufferSize, uint32_t nBuffers);
		// Would stop the stream. Defined nowhere.
		int32_t  Stop();
		// Would start the stream playing. Defined nowhere.
		int32_t  Play();
		// Would set the stream's volume. Defined nowhere.
		int32_t  SetVolume(uint32_t volume);
		// Would set the stream's pan. Defined nowhere.
		int32_t  SetPan(uint32_t pan);
		// Would take the next piece of sound into a free buffer. Defined nowhere.
		uint32_t WriteData(uint8_t *audioData, uint32_t size);
		// Would give how many buffers are free. Defined nowhere.
		uint32_t GetNumFreeBuffers();
		// Would give the size of one buffer, in bytes. Defined nowhere.
		uint32_t GetBufferSize();
		// Would wait until a buffer is free. Defined nowhere.
		void WaitForFreeBuffer();

		StreamingVoiceContext *_voiceContext;
		uint64_t _totalBytesPlayed;

		// Would let go of the stream. Defined nowhere.
		~AudioStream();
};

#endif

#endif
