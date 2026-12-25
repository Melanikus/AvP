// The game's OpenAL sound streams: sound that comes in pieces while it plays, such as a level's music or a film's sound.
// AvP port by Barry Duncan.
// Moved here from openal_audio.cpp, as it was, on 2026-11-08 for the AvP port, so that tests/audio_stream_test.cpp can
// build it with a stand-in for OpenAL and two real threads.
//
// Modified 2026-11-08 for the AvP port:
//   the list of free buffers is only ever looked at with its lock held. Before, its length was read without the lock in five places
//   while the stream's own thread changed it, and C++ makes no promise about what reading a list while another thread changes it does.
//   Whether the stream is playing or paused, and how much it has played and written, are atomics, because both threads use them;
//   a buffer OpenAL couldn't hand back isn't counted as free; how much has been played is 0, not a division by 0, for a stream that
//   didn't start; SetVolume gives OpenAL the volume (a GetVolume that read it back went on 2026-12-01, below)
//   GetNumSamplesWritten and GetWritableBufferSize, which the game never calls, are gone, and so is the count of samples written,
//   which only the first of them read
// Modified 2026-12-01 for the AvP port:
//   GetNumSamplesPlayed and GetVolume are gone, and so is the volume only GetVolume read: their only callers were the film and music
//   players of Xiph's libraries, which left AvPx (for alpha.0), and the release refuses a function nothing calls
// Modified 2026-11-30 for the AvP port:
//   a stream whose source ran dry is played again when its next piece comes, once the pieces it had already played are taken back
//   (QueueAndPlayAgainIfRanDry), and the log says when, and how long its pieces were held up; the source's queue has a lock of its own,
//   so the stream's thread can't take a piece off it halfway through that; the stream says how much sound it was given and how much
//   was heard

#ifdef USE_OPENAL

#include "AudioStreaming.h"
#include "openal_shared.h"
#include "console.h"
#include "logstring.h"
#include <algorithm>
#include <chrono>
#include <mutex>
#include <new>
#include <string>
#include <vector>
#include <string.h>
#include <assert.h>
#include "os_header.h"
#include "platform_time.h"

// How long the stream's thread waits before it looks again: a sixtieth of a second
static const DWORD kQuantum = 1000 / 60;

// EVERY STREAM THAT HOLDS A SOURCE, so that when the sound system ends, each lets go of its source first (AudioStream_LetGoOfSources). A
// stream goes on this list as Init gets its source, and off it first thing when it's let go of. Only with liveStreamsLock held.
static std::mutex liveStreamsLock;
// Every stream that holds a source, so that when the sound system ends each lets go of its source first. Only with liveStreamsLock held.
static std::vector<AudioStream *> liveStreams;

// Has every stream that holds a source let go of it, when the sound system ends.
void AudioStream_LetGoOfSources()
{
	std::lock_guard<std::mutex> hold(liveStreamsLock);

	for (AudioStream *stream : liveStreams)
	{
		stream->LetGoOfSource();
	}

	liveStreams.clear();
}

// The sound system is ending: the source is stopped, every piece on it is taken back, so it's free in the stream's own list again, and the
// stream lets go of it. From then on the stream plays nothing: its pieces are taken and given straight back (WriteData), so whoever writes
// them never waits for room that would never come.
void AudioStream::LetGoOfSource()
{
	if (_sourceMutexMade)
	{
		pthread_mutex_lock(&_sourceMutex);
	}

	if (_source)
	{
		ALuint const source = _source->_alSource;
		ALint queued = 0;

		alSourceStop(source);
		alGetSourcei(source, AL_BUFFERS_QUEUED, &queued);

		for (ALint taken = 0; taken < queued && (uint32_t)taken < _bufferCount; taken++)
		{
			ALuint piece = 0;

			alGetError();
			alSourceUnqueueBuffers(source, 1, &piece);

			if (alGetError() != AL_NO_ERROR)
			{
				break;
			}

			GiveBackBuffer(piece);
		}

		alGetError();
		_source = NULL;
	}

	if (_sourceMutexMade)
	{
		pthread_mutex_unlock(&_sourceMutex);
	}
}

// Makes a stream with nothing made yet: no source, no buffers, no locks, no thread.
AudioStream::AudioStream()
{
	_source = NULL;
	_bufferSize    = 0;
	_bufferCount   = 0;
	_currentBuffer = 0;
	_nChannels   = 0;
	_rate = 0;
	_bytesPerSample      = 0;
	_totalBytesPlayed    = 0;
	_isPaused  = false;
	_isPlaying = false;
	_buffers  = NULL;
	_dataBuffers = NULL;
	_format = 0;
	_threadStarted = false;
	_mutexMade = false;
	_started = false;
	_playedOnce = false;
	_sourceMutexMade = false;
	_lastFedMs = 0;
	_fedBefore = false;
	_timesFoundStopped = 0;
	_restarts = 0;
	_userLogs = false;
	_bytesFed = 0;
}

// Makes a stream of nBuffers buffers of bufferSize bytes: the OpenAL buffers and the data they hold, a source, the locks, and the stream's thread. False if there is no sound, no memory, no free source, or a lock or the thread cannot be made. What was made is noted, so that letting go lets go only of what there is.
bool AudioStream::Init(uint32_t nChannels, uint32_t rate, uint32_t bitsPerSample, uint32_t bufferSize, uint32_t nBuffers)
{
	if (!OpenAL_SoundIsOn()) {
		return false;
	}

	_format = GetALFormat(bitsPerSample, nChannels);

	// allocate space for n AL buffers
	_buffers = new(std::nothrow) ALuint[nBuffers];
	if (NULL == _buffers) {
		Con_PrintError("Out of memory trying to create streaming audio AL buffer(s)");
		return false;
	}

	// allocate space where actual audio data goes
	_dataBuffers = new(std::nothrow) uint8_t[bufferSize * nBuffers];
	if (NULL == _dataBuffers) {
		Con_PrintError("Out of memory trying to create streaming audio data buffer");
		return false;
	}

	// clear OpenAL errors
	alGetError();

	alGenBuffers(nBuffers, _buffers);
	AlCheckError();
	_bufferCount = nBuffers;

	_source = OpenAL_FindFreeSource();
	if (!_source) {
		Con_PrintError("No free sources available for streaming audio");
		return false;
	}

	{
		std::lock_guard<std::mutex> hold(liveStreamsLock);
		liveStreams.push_back(this);
	}

	_bytesPerSample = bitsPerSample / 8;
	_nChannels = nChannels;
	_rate = rate;
	_bufferSize  = bufferSize;
	_bufferCount = nBuffers;

	// set this to true for threads to run
	_isPlaying = true;

	// The lock comes first, because even here every buffer goes into the list of free ones through it
	if (pthread_mutex_init(&_bufferMutex, NULL) != 0) {
		return false;
	}
	_mutexMade = true;

	// and the source's queue has its own (see _sourceMutex in AudioStreaming.h)
	if (pthread_mutex_init(&_sourceMutex, NULL) != 0) {
		return false;
	}
	_sourceMutexMade = true;

	for (uint32_t i = 0; i < nBuffers; i++) {
		GiveBackBuffer(_buffers[i]);
	}

	if (pthread_create(&_playbackThread, NULL, CheckProcessedBuffers, static_cast<void*>(this)) != 0) {
		return false;
	}
	_threadStarted = true;

	return true;
}

// ---- The list of free buffers. The only three things that look at it, each with the lock held for as long as it looks.

// Takes the oldest free buffer, with the lock held, or says there is none.
bool AudioStream::TakeFreeBuffer(ALuint *buffer)
{
	if (!_mutexMade) {
		return false;
	}

	pthread_mutex_lock(&_bufferMutex);

	bool const there = !_freeBufferQueue.empty();

	if (there) {
		*buffer = _freeBufferQueue.front();
		_freeBufferQueue.pop_front();
	}

	pthread_mutex_unlock(&_bufferMutex);

	return there;
}

// Gives back a buffer OpenAL has played, so it is free again.
void AudioStream::GiveBackBuffer(ALuint buffer)
{
	if (!_mutexMade) {
		return;
	}

	pthread_mutex_lock(&_bufferMutex);
	_freeBufferQueue.push_back(buffer);
	pthread_mutex_unlock(&_bufferMutex);
}

// How many buffers are free, counted with the lock held. 0 if no lock was made.
uint32_t AudioStream::CountFreeBuffers()
{
	if (!_mutexMade) {
		return 0;
	}

	pthread_mutex_lock(&_bufferMutex);
	uint32_t const count = static_cast<uint32_t>(_freeBufferQueue.size());
	pthread_mutex_unlock(&_bufferMutex);

	return count;
}

// ---- Writing and playing

// The stream's user calls this with the next piece of sound. It goes into a free buffer, if there is one, and to OpenAL to play.
// The buffer is taken from the list with the lock held, and then it belongs to this call alone, so the OpenAL calls after it need no
// lock of ours: OpenAL guards its own, and the stream's thread was already calling it at the same time as this before.
// With ranDry, it also says there whether the source was found stopped, and how (AudioStream_RanDry), so the stream's user can say it in the
// log; without, the stream says it in the log itself.
uint32_t AudioStream::WriteData(uint8_t *audioData, uint32_t size, AudioStream_RanDry *ranDry)
{
	assert (audioData);
	assert (size == _bufferSize);

	if (ranDry)
	{
		*ranDry = AudioStream_RanDry();
	}

	// clear OpenAL errors
	alGetError();

	ALuint buffer = 0;

	if (TakeFreeBuffer(&buffer)) {

		memcpy(&_dataBuffers[_currentBuffer * _bufferSize], audioData, size);

		alBufferData(buffer, _format, &_dataBuffers[_currentBuffer * _bufferSize], size, _rate);
		AlCheckError();

		_bytesFed += size;

		// queue it, and if the source ran dry while this piece was held up, OpenAL stopped it: play it again, or this piece is never heard.
		// A stream that has let go of its source (the sound system ended) gives the piece straight back.
		if (!QueueAndPlayAgainIfRanDry(buffer, ranDry))
		{
			GiveBackBuffer(buffer);
		}
	}

	_currentBuffer++;
	_currentBuffer %= _bufferCount;

	return size;
}

// A STREAM THAT RAN DRY. Its source played out everything queued on it while its pieces were held up for longer than it holds (a hitch:
// a film's 3 buffers of 4,096 bytes are 0.56 s of its sound), so OpenAL stopped it, and a piece queued onto a stopped source is never heard:
// the film's picture went on, silent. So each piece is queued here, and if the source is then found stopped:
//   - every piece on its queue before this one has been played (a source stops only once it has played all it has, or when Stop stops it),
//     and they're taken back first, so they're free again. Playing a stopped source starts at the head of its queue, so OpenAL would
//     play them all again before this one: a stutter of old sound (the editor's film preview takes them back first too: fmv_preview.cpp).
//   - then it's played again: only a stream that was played and not stopped since, and with _bufferMutex held, the lock Stop takes, so a
//     late piece can never play a stream that was just stopped.
// All with _sourceMutex held, so the stream's thread can't take a piece off the queue halfway through: not this new one, which a stopped
// source counts as played too, before it's played. Says whether the piece was queued: not when the stream has no source (any more).
bool AudioStream::QueueAndPlayAgainIfRanDry(ALuint buffer, AudioStream_RanDry *ranDry)
{
	if (!_sourceMutexMade)
	{
		return false;
	}

	uint64_t const nowMs = (uint64_t)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
	AudioStream_RanDry found = AudioStream_RanDry();

	pthread_mutex_lock(&_sourceMutex);

	if (!_source)
	{
		pthread_mutex_unlock(&_sourceMutex);
		return false;
	}

	ALuint const source = _source->_alSource;

	alSourceQueueBuffers(source, 1, &buffer);
	AlCheckError();

	ALint state = AL_PLAYING;
	alGetSourcei(source, AL_SOURCE_STATE, &state);

	// A source another sound played before is handed out stopped (FindFreeSource leaves it as it was), so a stream's first pieces, written
	// before it's played, find it stopped: that isn't running dry, and isn't counted or said (the film-sound measure, 2026-11-30: frame 0 said so)
	bool playedBefore = false;

	if (state == AL_STOPPED)
	{
		pthread_mutex_lock(&_bufferMutex);
		playedBefore = _playedOnce;
		pthread_mutex_unlock(&_bufferMutex);
	}

	if (state == AL_STOPPED && playedBefore)
	{
		ALint queued = 1;
		alGetSourcei(source, AL_BUFFERS_QUEUED, &queued);

		uint64_t const heldUpMs = (_fedBefore && nowMs > _lastFedMs) ? nowMs - _lastFedMs : 0;

		if (_timesFoundStopped < UINT32_MAX)
		{
			_timesFoundStopped++;
		}

		found.found = true;
		found.queued = (queued > 0) ? (uint32_t)queued : 0;
		found.holds = _bufferCount;
		found.msSinceLastFed = (heldUpMs > UINT32_MAX) ? UINT32_MAX : (uint32_t)heldUpMs;
		found.times = _timesFoundStopped;

		// the pieces already played, oldest first; this one, the newest, stays on
		for (uint32_t taken = 1; taken < found.queued; taken++)
		{
			ALuint played = 0;

			alGetError();
			alSourceUnqueueBuffers(source, 1, &played);

			if (alGetError() != AL_NO_ERROR)
			{
				break;
			}

			GiveBackBuffer(played);
			_totalBytesPlayed += _bufferSize;
		}

		pthread_mutex_lock(&_bufferMutex);

		if (_started && _isPlaying && !_isPaused)
		{
			alSourcePlay(source);
			found.playedAgain = true;

			if (_restarts < UINT32_MAX)
			{
				_restarts++;
			}
		}

		pthread_mutex_unlock(&_bufferMutex);
		alGetError();
	}

	_lastFedMs = nowMs;
	_fedBefore = true;
	_userLogs = _userLogs || (ranDry != NULL);

	pthread_mutex_unlock(&_sourceMutex);

	if (ranDry)
	{
		*ranDry = found;
	}
	else if (found.found && found.times <= kAudioStream_RanDryLinesMost)
	{
		LogString("sound: a sound stream: " + AudioStream_RanDryWords(found));
	}

	return true;
}

// The log's words for a stream that ran dry: whether it was played again, how long after its last piece it was found stopped, and how many of the pieces it holds were on its queue.
std::string AudioStream_RanDryWords(AudioStream_RanDry const &ranDry)
{
	std::string words = ranDry.playedAgain ? "its sound ran dry and was played again" : "its sound was found stopped, and stays stopped (it was stopped on purpose)";

	words += ": found stopped " + std::to_string((unsigned long long)ranDry.msSinceLastFed) + " ms after its last piece, with "
	       + std::to_string((unsigned long long)ranDry.queued) + " of the " + std::to_string((unsigned long long)ranDry.holds) + " pieces it holds on its queue";

	if (ranDry.queued > 1)
	{
		words += " (" + std::to_string((unsigned long long)(ranDry.queued - 1)) + " already played, taken back first)";
	}

	words += ", time " + std::to_string((unsigned long long)ranDry.times);

	if (ranDry.times == kAudioStream_RanDryLinesMost)
	{
		words += "; the last line about it, the count goes on";
	}

	return words;
}

// The stream's thread, each time it looks: if OpenAL has played the oldest piece on the queue, it's taken off, and is free again. Whole,
// with _sourceMutex held (see QueueAndPlayAgainIfRanDry). Says whether it took one.
bool AudioStream::TakeBackOnePlayedPiece()
{
	if (!_sourceMutexMade)
	{
		return false;
	}

	bool tookOne = false;

	pthread_mutex_lock(&_sourceMutex);

	// clear OpenAL errors
	alGetError();

	ALint nProcessed = 0;

	// a stream that has let go of its source (the sound system ended) has nothing to take back
	if (_source)
	{
		alGetSourcei(_source->_alSource, AL_BUFFERS_PROCESSED, &nProcessed);
		AlCheckError();
	}

	if (_source && nProcessed > 0 && CountFreeBuffers() < _bufferCount)
	{
		ALuint buffer = 0;
		alSourceUnqueueBuffers(_source->_alSource, 1, &buffer);

		// Only a buffer OpenAL really handed back is free: on an error, buffer doesn't name one
		if (AlCheckError() == AL_NO_ERROR)
		{
			GiveBackBuffer(buffer);
			_totalBytesPlayed += _bufferSize;
			tookOne = true;
		}
	}

	pthread_mutex_unlock(&_sourceMutex);

	return tookOne;
}

// Waits until there's room for more sound, or until the stream is stopped. There may never be room after that.
void AudioStream::WaitForFreeBuffer()
{
	while (CountFreeBuffers() == 0 && _isPlaying) {
		Platform_Sleep(20);
	}
}

// The stream's own thread: it takes back each buffer OpenAL has played, so it's free to be written into again
void *CheckProcessedBuffers(void *args)
{
	AudioStream *stream = static_cast<AudioStream*>(args);

	while (stream->_isPlaying)
	{
		if (!stream->_isPaused)
		{
			// when there's no played piece to take back (or OpenAL won't hand it back), wait and try again
			if (!stream->TakeBackOnePlayedPiece())
			{
				Platform_Sleep(kQuantum);
			}
		}
	}

	return 0;
}

// The size of one buffer, in bytes.
uint32_t AudioStream::GetBufferSize()
{
	return _bufferSize;
}

// How many buffers are free to be written into.
uint32_t AudioStream::GetNumFreeBuffers()
{
	return CountFreeBuffers();
}

// How many bytes the stream has been given in all.
uint64_t AudioStream::GetBytesFed()
{
	return _bytesFed;
}

// The pieces taken back from the queue, all played, and how far OpenAL has played into what's still on it
uint64_t AudioStream::GetBytesHeard()
{
	if (!_sourceMutexMade)
	{
		return 0;
	}

	pthread_mutex_lock(&_sourceMutex);

	ALint state = AL_INITIAL;
	uint64_t intoTheQueue = 0;

	if (_source)
	{
		alGetSourcei(_source->_alSource, AL_SOURCE_STATE, &state);
	}

	if (state == AL_PLAYING || state == AL_PAUSED)
	{
		ALint offset = 0;
		alGetSourcei(_source->_alSource, AL_BYTE_OFFSET, &offset);   // from the head of its queue, in bytes
		intoTheQueue = (offset > 0) ? (uint64_t)offset : 0;
	}
	else if (state == AL_STOPPED)
	{
		ALint played = 0;
		alGetSourcei(_source->_alSource, AL_BUFFERS_PROCESSED, &played);   // a stopped source has played all of it
		intoTheQueue = (played > 0 && (uint32_t)played <= _bufferCount) ? (uint64_t)played * _bufferSize : 0;
	}

	uint64_t const heard = _totalBytesPlayed + intoTheQueue;

	pthread_mutex_unlock(&_sourceMutex);
	alGetError();

	return heard;
}

// What a stream's Init was given: samples a second, the channels in each, and the bytes in each of those
uint32_t AudioStream::GetBytesPerSecond()
{
	uint64_t const perSample = (uint64_t)_nChannels * _bytesPerSample;
	uint64_t const perSecond = (perSample > UINT32_MAX) ? 0 : perSample * _rate;

	return (perSecond > UINT32_MAX) ? 0 : (uint32_t)perSecond;
}

// How many times a piece found the source stopped (QueueAndPlayAgainIfRanDry), and how many of those it ran dry and was played again
uint32_t AudioStream::GetTimesFoundStopped()
{
	if (!_sourceMutexMade)
	{
		return 0;
	}

	pthread_mutex_lock(&_sourceMutex);
	uint32_t const times = _timesFoundStopped;
	pthread_mutex_unlock(&_sourceMutex);

	return times;
}

// How many times the source ran dry and was played again.
uint32_t AudioStream::GetTimesPlayedAgain()
{
	if (!_sourceMutexMade)
	{
		return 0;
	}

	pthread_mutex_lock(&_sourceMutex);
	uint32_t const times = _restarts;
	pthread_mutex_unlock(&_sourceMutex);

	return times;
}

// Sets the stream's volume, with the source's lock held, so that the source cannot be let go of halfway.
int32_t AudioStream::SetVolume(uint32_t volume)
{
	// the source only with its lock held, as everything that uses it, so it can't be let go of halfway (AudioStream_LetGoOfSources)
	if (_sourceMutexMade)
	{
		pthread_mutex_lock(&_sourceMutex);
	}

	bool const heard = (_source != NULL);

	if (heard)
	{
		alSourcef(_source->_alSource, AL_GAIN, OpenAL_StreamGain(volume));
		alGetError();
	}

	if (_sourceMutexMade)
	{
		pthread_mutex_unlock(&_sourceMutex);
	}

	return heard ? 1 : AUDIOSTREAM_OK;
}

// Would set the stream's pan. It does nothing.
int32_t AudioStream::SetPan(uint32_t pan)
{
	// todo: implement this function
	return AUDIOSTREAM_OK;
}

// Stops the stream, taking the locks in the order that keeps a piece written at the same moment from playing the source again after it has stopped.
int32_t AudioStream::Stop()
{
	// the source's lock first, then the one QueueAndPlayAgainIfRanDry takes to play it again, so a piece written at the same moment can't
	// play the source again after it's stopped, and the source can't be let go of halfway
	if (_sourceMutexMade)
	{
		pthread_mutex_lock(&_sourceMutex);
	}

	if (_mutexMade)
	{
		pthread_mutex_lock(&_bufferMutex);
	}

	_started = false;
	_isPlaying = false;

	// a stream that couldn't start, or has let go of its source, has nothing to stop
	if (_source)
	{
		alSourceStop(_source->_alSource);
		alGetError();
	}

	if (_mutexMade)
	{
		pthread_mutex_unlock(&_bufferMutex);
	}

	if (_sourceMutexMade)
	{
		pthread_mutex_unlock(&_sourceMutex);
	}

	return AUDIOSTREAM_OK;
}

// Starts the stream's source playing, or plays it again after a stop, under the locks.
int32_t AudioStream::Play()
{
	if (_sourceMutexMade)
	{
		pthread_mutex_lock(&_sourceMutex);
	}

	if (_source)
	{
		if (_mutexMade)
		{
			pthread_mutex_lock(&_bufferMutex);
		}

		_started = true;   // from now on a source that runs dry is played again (QueueAndPlayAgainIfRanDry)
		_playedOnce = true;

		if (_mutexMade)
		{
			pthread_mutex_unlock(&_bufferMutex);
		}

		alSourcePlay(_source->_alSource);
		AlCheckError();
		_isPaused = false;
	}

	if (_sourceMutexMade)
	{
		pthread_mutex_unlock(&_sourceMutex);
	}

	return AUDIOSTREAM_OK;
}

// Lets go of the stream: takes it off the list of streams that hold a source, stops its thread, and lets go of its source, buffers and locks, only of what Init got as far as making.
AudioStream::~AudioStream()
{
	// off the list of streams that hold a source first, so the sound system's end can't reach it while it's being let go of
	{
		std::lock_guard<std::mutex> hold(liveStreamsLock);
		liveStreams.erase(std::remove(liveStreams.begin(), liveStreams.end(), this), liveStreams.end());
	}

	Stop();

	// Init can stop at any step, so this only lets go of what it got as far as making
	if (_threadStarted)
	{
		pthread_join(_playbackThread, NULL);
	}

	if (_sourceMutexMade)
	{
		// How often a piece found its source stopped (QueueAndPlayAgainIfRanDry), in all, and how many of those it ran dry and was played
		// again: each of those times, its pieces were held up for longer than it holds. A stream whose user said it in the log leaves the
		// total to its user (a film says it in its end line)
		pthread_mutex_lock(&_sourceMutex);
		uint32_t const times = _timesFoundStopped;
		uint32_t const restarts = _restarts;
		bool const userLogs = _userLogs;
		pthread_mutex_unlock(&_sourceMutex);

		if (times > 0 && !userLogs)
		{
			LogString("sound: a sound stream's source was found stopped " + std::to_string((unsigned long long)times) + (times == 1 ? " time" : " times")
			          + " in all; it ran dry and was played again " + std::to_string((unsigned long long)restarts) + " of them");
		}

		pthread_mutex_destroy(&_sourceMutex);
	}

	if (_mutexMade)
	{
		pthread_mutex_destroy(&_bufferMutex);
	}

	if (_source)
	{
		alSourcei(_source->_alSource, AL_BUFFER, NULL);

		_source->_isFree = true;
		_source = NULL;
	}

	if (_buffers && _bufferCount)
	{
		alDeleteBuffers(_bufferCount, _buffers);
	}

	// clear the new-ed memory
	delete[] _buffers;
	delete[] _dataBuffers;
}

#endif // #ifdef USE_OPENAL
