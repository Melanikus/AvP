// silent_stream_posix.cpp: AudioStream for a system that has no sound: a stream that takes the sound and plays none of it. Written 2026-12-15 for the AvP port
// (the Linux build's films).
//
// WHY. The Linux game has no sound yet (the lead's order: "everything drawn"; sound is a later piece), but its films have to play: a film's picture and its sound are
// two threads that wait for each other (BinkPlayback.cpp, SmackerPlayback.cpp). The decoding thread puts each frame's sound in a ring; when the ring is full it WAITS for
// the stream to use some up (WaitForFreeBuffer); the sound thread takes sound from the ring and gives it to the stream as the stream has room (GetNumFreeBuffers,
// WriteData). A stream that says "no room" for ever would stop the film at its first frames, and one that has "no sound" at all (Init false) makes the film refuse to
// open. So this stream is the real stream's whole behaviour with the speaker taken away: it has the pieces' room (the number of buffers it was made with), it takes
// each piece and counts it, and it uses the pieces up AT THE RATE THE SOUND WOULD HAVE PLAYED, so the film's threads run at the pace they would with sound.
//
// THE CLOCK. A piece is heard when the sound before it and itself have played for as long as their bytes take at the stream's rate (the channels, the bits and the sample
// rate it was made with). The clock only runs while something is queued, and after Play: sound that is not there to play is not played, so a stream that runs dry (the
// film's decoding was held up) goes on from where it stopped when the next piece comes, as the real one is played again when it ran dry. A piece is free again once it is
// heard. Nothing is played, written or sent anywhere.
//
// SAYS SO. The first time a stream is made in a run, the log says that films play silent here. (No sound is not an error of the film: it is how this system is.)
//
// The real one is 3dc/avp/win95/openal_stream.cpp, which the Windows game builds. This is built where there is no sound (cmake/avp_sources.cmake, AVP_SOURCES_POSIX). When the
// Linux game gets its sound this file goes, as the stand-ins before it did.

#include "AudioStreaming.h"
#include "logstring.h"
#include "platform_time.h"

#include <mutex>
#include <string>

namespace
{
	std::once_flag saidSilent;

	// The clock, with _bufferMutex held: the bytes that have been heard so far, brought up to now. Only what is queued can be heard, and only once Play was called.
	void AdvanceClock(AudioStream *stream)
	{
		uint64_t const now = Platform_Milliseconds();
		uint64_t const fed = stream->_bytesFed;
		uint64_t heard = stream->_totalBytesPlayed;

		if (stream->_started && stream->_lastFedMs != 0 && now >= stream->_lastFedMs && heard < fed)
		{
			uint64_t const perSecond = stream->GetBytesPerSecond();
			uint64_t const canHear = (now - stream->_lastFedMs) * perSecond / 1000;

			heard += (canHear < fed - heard) ? canHear : (fed - heard);
			stream->_totalBytesPlayed = heard;
		}

		// the clock is read again from here next time (a stream with nothing queued has no time pass for it)
		stream->_lastFedMs = (now == 0) ? 1 : now;
	}

	// How many pieces are queued and not yet heard, with the clock brought up to now. A piece is a whole bufferSize of bytes: the stream takes nothing else.
	uint32_t PiecesQueued(AudioStream *stream)
	{
		AdvanceClock(stream);

		if (stream->_bufferSize == 0)
		{
			return 0;
		}

		uint64_t const fed = stream->_bytesFed;
		uint64_t const heard = stream->_totalBytesPlayed;
		uint64_t const piecesFed = fed / stream->_bufferSize;
		uint64_t const piecesHeard = heard / stream->_bufferSize;

		return (uint32_t)(piecesFed - piecesHeard);
	}
}

AudioStream::AudioStream()
	: _currentBuffer(0), _nChannels(0), _rate(0), _bytesPerSample(0), _buffers(NULL), _format(0), _dataBuffers(NULL),
	  _started(false), _playedOnce(false), _sourceMutexMade(false), _lastFedMs(0), _fedBefore(false), _timesFoundStopped(0), _restarts(0),
	  _userLogs(false), _bytesFed(0), _threadStarted(false), _mutexMade(false), _bufferCount(0), _source(NULL), _totalBytesPlayed(0),
	  _bufferSize(0), _isPaused(false), _isPlaying(false)
{
}

AudioStream::~AudioStream()
{
	Stop();

	if (_mutexMade)
	{
		pthread_mutex_destroy(&_bufferMutex);
		_mutexMade = false;
	}
}

bool AudioStream::Init(uint32_t nChannels, uint32_t rate, uint32_t bitsPerSample, uint32_t bufferSize, uint32_t nBuffers)
{
	// What comes from a film's file (the channels, the rate, the bits) is held to what makes a stream: no number of pieces or bytes of a piece that is 0, and a rate and a
	// width that make a clock that runs (the bytes a second must not be 0, or nothing would ever be heard and the film's sound would wait for ever)
	if (nChannels == 0 || nChannels > 8 || rate == 0 || rate > 1000000 || bitsPerSample == 0 || bitsPerSample % 8 != 0 || bitsPerSample > 32 || bufferSize == 0 || nBuffers == 0)
	{
		return false;
	}

	std::call_once(saidSilent, []()
	{
		LogString("sound: this system has no sound yet, so films play silent: their sound is decoded and used up at its own pace, and not heard");
	});

	if (pthread_mutex_init(&_bufferMutex, NULL) != 0)
	{
		return false;
	}

	_mutexMade = true;
	_nChannels = nChannels;
	_rate = rate;
	_bytesPerSample = bitsPerSample / 8;
	_bufferSize = bufferSize;
	_bufferCount = nBuffers;
	_bytesFed = 0;
	_totalBytesPlayed = 0;
	_lastFedMs = 0;
	_started = false;
	_isPaused = false;

	// set this to true for the waits to wait (Stop sets it false, and they stop waiting)
	_isPlaying = true;
	return true;
}

int32_t AudioStream::Stop()
{
	if (_mutexMade)
	{
		pthread_mutex_lock(&_bufferMutex);
	}

	_started = false;
	_isPlaying = false;

	if (_mutexMade)
	{
		pthread_mutex_unlock(&_bufferMutex);
	}

	return AUDIOSTREAM_OK;
}

int32_t AudioStream::Play()
{
	if (_mutexMade)
	{
		pthread_mutex_lock(&_bufferMutex);
		AdvanceClock(this);   // what was queued before Play is not heard before it: the clock starts here
		_started = true;
		_playedOnce = true;
		pthread_mutex_unlock(&_bufferMutex);
	}

	_isPaused = false;
	return AUDIOSTREAM_OK;
}

// Nothing is heard, so there is no volume or place to set
int32_t AudioStream::SetVolume(uint32_t)
{
	return AUDIOSTREAM_OK;
}

int32_t AudioStream::SetPan(uint32_t)
{
	return AUDIOSTREAM_OK;
}

// Takes one piece, as the real stream does: the piece is counted as given, and heard in its time. A piece given with no room for it is let go of (the real stream's too), and
// the size is still the answer, as the real one's is.
uint32_t AudioStream::WriteData(uint8_t *audioData, uint32_t size, AudioStream_RanDry *ranDry)
{
	if (ranDry)
	{
		*ranDry = AudioStream_RanDry();
	}

	if (!_mutexMade || audioData == NULL || size != _bufferSize)
	{
		return 0;
	}

	pthread_mutex_lock(&_bufferMutex);

	if (PiecesQueued(this) < _bufferCount)
	{
		_bytesFed += size;
	}

	pthread_mutex_unlock(&_bufferMutex);
	return size;
}

uint32_t AudioStream::CountFreeBuffers()
{
	if (!_mutexMade)
	{
		return 0;
	}

	pthread_mutex_lock(&_bufferMutex);

	uint32_t const queued = PiecesQueued(this);
	uint32_t const free = (queued >= _bufferCount) ? 0 : _bufferCount - queued;

	pthread_mutex_unlock(&_bufferMutex);
	return free;
}

uint32_t AudioStream::GetNumFreeBuffers()
{
	return CountFreeBuffers();
}

uint32_t AudioStream::GetBufferSize()
{
	return _bufferSize;
}

// Waits until there's room for more sound, or until the stream is stopped. There may never be room after that.
void AudioStream::WaitForFreeBuffer()
{
	while (CountFreeBuffers() == 0 && _isPlaying)
	{
		Platform_Sleep(20);
	}
}

uint64_t AudioStream::GetBytesFed()
{
	return _bytesFed;
}

// How much of what was given has been "heard" by now
uint64_t AudioStream::GetBytesHeard()
{
	if (!_mutexMade)
	{
		return 0;
	}

	pthread_mutex_lock(&_bufferMutex);
	AdvanceClock(this);

	uint64_t const heard = _totalBytesPlayed;

	pthread_mutex_unlock(&_bufferMutex);
	return heard;
}

uint32_t AudioStream::GetBytesPerSecond()
{
	return _rate * _nChannels * _bytesPerSample;
}

// A source that ran dry and was played again is the real stream's: this one never counts such a thing
uint32_t AudioStream::GetTimesFoundStopped()
{
	return 0;
}

uint32_t AudioStream::GetTimesPlayedAgain()
{
	return 0;
}
