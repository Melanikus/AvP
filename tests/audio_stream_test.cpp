// The sound stream test. Written 2026-11-08 by Melanikus for the AvP port.
//
// WHAT IT TESTS
//
// A sound stream (3dc/avp/win95/openal_stream.cpp) is sound that comes in pieces while it plays: a level's music, or a film's sound. Two
// threads use one at once. Its user writes each piece into a free buffer and hands it to OpenAL to play; the stream's own thread takes
// back each buffer OpenAL has played, so it's free again. Both change the list of free buffers. Before, its length was read in five
// places without the lock that guards it, while the other thread changed it, and C++ makes no promise about what that does.
//
// This builds the real stream code, runs its two threads for real, and checks that no buffer is ever lost, doubled or made up. It also
// reads the code, to check that nothing looks at the list without the lock, because a thread that reads at the wrong moment can be
// lucky for a long time.
//
// HOW IT RUNS
//
// tests/build.ps1 compiles this with the real openal_stream.cpp, using tests/audio_stream_test.args. OpenAL and pthreads aren't there:
// tests/audio_stream_test_stubs has small stand-ins for their headers, and the functions are stand-ins below. The threads and locks
// are real ones, from C++'s own std::thread and std::mutex. No sound is played. The program gives back a non-zero result if any check
// failed.

#include <stdio.h>
#include <string.h>
#include <algorithm>
#include <chrono>
#include <deque>
#include <fstream>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include "AudioStreaming.h"
#include "openal_shared.h"

static int checksFailed = 0;

static void Check(bool passed, std::string const &what)
{
	printf("  %s  %s\n", passed ? "ok    " : "FAILED", what.c_str());
	if (!passed)
	{
		checksFailed++;
	}
}

// ---- Stand-ins for pthreads, made of real threads and locks

int pthread_create(pthread_t *thread, void *, void * (*start)(void *), void *argument)
{
	*thread = new std::thread([start, argument]() { start(argument); });
	return 0;
}

int pthread_join(pthread_t thread, void **)
{
	std::thread *running = static_cast<std::thread *>(thread);
	running->join();
	delete running;
	return 0;
}

int pthread_mutex_init(pthread_mutex_t *mutex, void *)
{
	*mutex = new std::mutex;
	return 0;
}

int pthread_mutex_lock(pthread_mutex_t *mutex)
{
	static_cast<std::mutex *>(*mutex)->lock();
	return 0;
}

int pthread_mutex_unlock(pthread_mutex_t *mutex)
{
	static_cast<std::mutex *>(*mutex)->unlock();
	return 0;
}

int pthread_mutex_destroy(pthread_mutex_t *mutex)
{
	delete static_cast<std::mutex *>(*mutex);
	*mutex = 0;
	return 0;
}

// ---- A pretend OpenAL: one source, which plays every buffer the moment it's queued. It guards its own calls, as OpenAL does.
//
// ITS STATE, as OpenAL's specification gives a source's: AL_INITIAL until alSourcePlay makes it AL_PLAYING; alSourceStop makes it AL_STOPPED.
// A PLAYING source that has played every buffer queued on it RUNS DRY and is AL_STOPPED, and queuing more buffers onto it does NOT start it
// again: only alSourcePlay does. In the tests that don't ask for it, every queued buffer counts as played at once (playedByHand false). With
// playedByHand, a queued buffer is played only when the test plays it out (PlayOutEverything), as a real source plays it out in time.
// AS OPENAL SOFT DOES (the OpenAL the game is built with): a STOPPED source counts every buffer on its queue as played, even one queued
// after it stopped, and hands any of them back; and playing a stopped source again starts at the HEAD of its queue, so every buffer still
// on it is played again (played goes back to 0).
// threadLooksLater: the stream's own thread is told nothing has been played yet, as if it hadn't come round to look, so a test can give
// the stream its next piece in the moment before the thread takes the played ones back.

static std::mutex fakeLock;
static std::deque<ALuint> queued;     // on the source, oldest first. All of them count as played, unless playedByHand.
static size_t played = 0;              // with playedByHand: how many of the queued ones, from the oldest, have been played
static bool playedByHand = false;
static ALint sourceState = AL_INITIAL;
static long playCalls = 0;
static bool threadLooksLater = false;
static std::thread::id testThread;     // the test's own thread, which plays the stream's user
static ALuint nextBufferName = 1;
static long queueCalls = 0;
static long unqueueCalls = 0;
static long doubleQueued = 0;          // a buffer queued while the source already had it
static long unknownBuffer = 0;         // a buffer that isn't one OpenAL made
static bool unqueueFails = false;      // so a test can have OpenAL refuse to hand a buffer back
static float lastGain = -1.0f;
static thread_local ALenum lastError = AL_NO_ERROR;
static const ALuint kSource = 7;

ALenum alGetError(void)
{
	ALenum const error = lastError;
	lastError = AL_NO_ERROR;
	return error;
}

void alGenBuffers(ALsizei n, ALuint *buffers)
{
	std::lock_guard<std::mutex> hold(fakeLock);

	for (ALsizei i = 0; i < n; i++)
	{
		buffers[i] = nextBufferName++;
	}
}

void alDeleteBuffers(ALsizei, const ALuint *) {}
void alBufferData(ALuint, ALenum, const ALvoid *, ALsizei, ALsizei) {}
void alSourcePlay(ALuint)
{
	std::lock_guard<std::mutex> hold(fakeLock);

	// a source that isn't playing starts at the head of its queue: everything still on it is to be played, again if it was before
	if (sourceState != AL_PLAYING)
	{
		played = 0;
	}

	sourceState = AL_PLAYING;
	playCalls++;
}

// How many buffers, from the oldest, OpenAL would hand back now (fakeLock held)
static size_t PlayedOnTheQueue()
{
	if (!playedByHand || sourceState == AL_STOPPED)
	{
		return queued.size();
	}

	return played;
}

void alSourceStop(ALuint)
{
	std::lock_guard<std::mutex> hold(fakeLock);

	sourceState = AL_STOPPED;
}

void alSourcei(ALuint, ALenum, ALint) {}

// The test plays out every buffer queued on the source, as time does: a PLAYING source then has played them all, so it RUNS DRY
static void PlayOutEverything()
{
	std::lock_guard<std::mutex> hold(fakeLock);

	played = queued.size();

	if (sourceState == AL_PLAYING)
	{
		sourceState = AL_STOPPED;
	}
}

void alSourcef(ALuint, ALenum parameter, ALfloat value)
{
	if (parameter == AL_GAIN)
	{
		lastGain = value;
	}
}

void alSourceQueueBuffers(ALuint, ALsizei n, const ALuint *buffers)
{
	std::lock_guard<std::mutex> hold(fakeLock);

	for (ALsizei i = 0; i < n; i++)
	{
		if (std::find(queued.begin(), queued.end(), buffers[i]) != queued.end())
		{
			doubleQueued++;
		}

		if (buffers[i] == 0 || buffers[i] >= nextBufferName)
		{
			unknownBuffer++;
		}

		queued.push_back(buffers[i]);
		queueCalls++;
	}
}

void alSourceUnqueueBuffers(ALuint, ALsizei n, ALuint *buffers)
{
	std::lock_guard<std::mutex> hold(fakeLock);

	if (unqueueFails || (ALsizei)queued.size() < n)
	{
		lastError = AL_INVALID_VALUE;
		return;
	}

	// only the played ones can be taken back, as OpenAL hands back only processed buffers
	if ((ALsizei)PlayedOnTheQueue() < n)
	{
		lastError = AL_INVALID_VALUE;
		return;
	}

	for (ALsizei i = 0; i < n; i++)
	{
		buffers[i] = queued.front();
		queued.pop_front();
		played -= (played > 0) ? 1 : 0;
		unqueueCalls++;
	}
}

void alGetSourcei(ALuint, ALenum parameter, ALint *value)
{
	std::lock_guard<std::mutex> hold(fakeLock);

	if (parameter == AL_BUFFERS_PROCESSED)
	{
		bool const notYet = threadLooksLater && std::this_thread::get_id() != testThread;

		*value = notYet ? 0 : (ALint)PlayedOnTheQueue();
	}
	else if (parameter == AL_BUFFERS_QUEUED)
	{
		*value = (ALint)queued.size();
	}
	else if (parameter == AL_SOURCE_STATE)
	{
		*value = sourceState;
	}
	else if (parameter == AL_BYTE_OFFSET)
	{
		*value = 0;
	}
}

// ---- Stand-ins for the rest of the game

static bool soundOn = true;
static sndSource theSource;
static int errorsPrinted = 0;
static std::vector<std::string> logLines;   // what the stream wrote to the game's log

void LogString(std::string const &line)
{
	std::lock_guard<std::mutex> hold(fakeLock);

	logLines.push_back(line);
}

void Con_PrintError(const std::string &)
{
	errorsPrinted++;
}

bool OpenAL_SoundIsOn()
{
	return soundOn;
}

sndSource *OpenAL_FindFreeSource()
{
	theSource._alSource = kSource;
	theSource._isFree = false;
	return &theSource;
}

float OpenAL_StreamGain(uint32_t volume)
{
	return (volume > 127 ? 127 : volume) / 127.0f;
}

ALenum AlCheckError()
{
	return alGetError();
}

// ---- The tests

static uint32_t const kBytes = 4096;   // one piece, and one buffer: 1,024 samples of 16-bit stereo
static uint32_t const kBuffers = 3;    // as the music uses

static void Reset()
{
	std::lock_guard<std::mutex> hold(fakeLock);

	queued.clear();
	played = 0;
	playedByHand = false;
	sourceState = AL_INITIAL;
	playCalls = 0;
	threadLooksLater = false;
	nextBufferName = 1;
	queueCalls = unqueueCalls = doubleQueued = unknownBuffer = 0;
	unqueueFails = false;
	lastGain = -1.0f;
	soundOn = true;
	errorsPrinted = 0;
	logLines.clear();
}

static ALint SourceState()
{
	std::lock_guard<std::mutex> hold(fakeLock);

	return sourceState;
}

static long PlayCalls()
{
	std::lock_guard<std::mutex> hold(fakeLock);

	return playCalls;
}

static size_t OnTheQueue()
{
	std::lock_guard<std::mutex> hold(fakeLock);

	return queued.size();
}

static int LogLinesWith(char const *words)
{
	std::lock_guard<std::mutex> hold(fakeLock);

	int count = 0;

	for (std::string const &line : logLines)
	{
		count += (line.find(words) != std::string::npos) ? 1 : 0;
	}

	return count;
}

// Waits up to the time given for a stream to say it has this many free buffers
static bool WaitForFree(AudioStream &stream, uint32_t count, int milliseconds)
{
	auto const giveUp = std::chrono::steady_clock::now() + std::chrono::milliseconds(milliseconds);

	while (stream.GetNumFreeBuffers() != count)
	{
		if (std::chrono::steady_clock::now() > giveUp)
		{
			return false;
		}

		std::this_thread::sleep_for(std::chrono::milliseconds(1));
	}

	return true;
}

static void TestTwoThreads()
{
	puts("1. the stream's two threads at once");

	Reset();
	AudioStream *stream = new AudioStream;
	Check(stream->Init(2, 44100, 16, kBytes, kBuffers), "a stream starts, with its own thread");

	// The stream's user: a thread of its own, as the music's is, writing a piece whenever a buffer is free, as fast as it can. The
	// stream's thread takes buffers back just as fast, because the pretend source plays each one the moment it has it.
	int const kPieces = 1500;
	std::vector<uint8_t> piece(kBytes, 0x40);
	int written = 0;
	bool tookTooLong = false;
	uint32_t mostFree = 0;
	auto const giveUp = std::chrono::steady_clock::now() + std::chrono::seconds(60);

	std::thread user([&]() {
		while (written < kPieces)
		{
			if (std::chrono::steady_clock::now() > giveUp)
			{
				tookTooLong = true;
				return;
			}

			uint32_t const free = stream->GetNumFreeBuffers();
			mostFree = (std::max)(mostFree, free);

			if (free == 0)
			{
				std::this_thread::yield();
				continue;
			}

			stream->WriteData(piece.data(), kBytes);
			written++;
		}
	});

	user.join();

	Check(!tookTooLong && written == kPieces, "all 1,500 pieces were written, in under a minute: the user was never left waiting for a buffer that never came back");
	Check(WaitForFree(*stream, kBuffers, 5000), "once all of them were played, all 3 buffers were free again: none was lost");
	Check(mostFree <= kBuffers, "the stream never said more buffers were free than it has");

	{
		std::lock_guard<std::mutex> hold(fakeLock);

		Check(queueCalls == kPieces && unqueueCalls == kPieces, "OpenAL was given every piece once, and gave every buffer back once");
		Check(doubleQueued == 0, "no buffer was given to OpenAL while it already had it");
		Check(unknownBuffer == 0, "and none that isn't one of the stream's");
		Check(queued.empty(), "and nothing is left on the source");
	}

	uint64_t const samples = (uint64_t)kPieces * kBytes / 2 / 2;
	Check(stream->GetNumSamplesPlayed() == samples, "every piece is counted as played");

	delete stream;
	Check(theSource._isFree, "letting go of the stream stops its thread and frees its source");
}

static void TestNotStarted()
{
	puts("2. a stream that didn't start");

	Reset();
	soundOn = false;
	AudioStream *stream = new AudioStream;

	Check(!stream->Init(2, 44100, 16, kBytes, kBuffers), "with no sound, a stream doesn't start");
	Check(stream->GetNumFreeBuffers() == 0, "it has no free buffers, and no lock is touched, because none was made");
	Check(stream->GetNumSamplesPlayed() == 0, "it has played nothing, which is 0, not a division by 0");

	ALuint buffer = 99;
	Check(!stream->TakeFreeBuffer(&buffer) && buffer == 99, "and there's no buffer to take");

	stream->WaitForFreeBuffer();
	Check(true, "waiting for a free buffer on it ends at once");

	delete stream;
	Check(true, "and it can be let go of");
}

static void TestVolume()
{
	puts("3. the volume");

	Reset();
	AudioStream *stream = new AudioStream;
	stream->Init(2, 44100, 16, kBytes, kBuffers);

	stream->SetVolume(64);
	Check(stream->GetVolume() == 64, "the volume set is the volume the stream says it has");
	Check(lastGain > 0.50f && lastGain < 0.51f, "and OpenAL is given it as a gain");

	delete stream;
}

static void TestBufferNotHandedBack()
{
	puts("4. a buffer OpenAL couldn't hand back");

	Reset();
	AudioStream *stream = new AudioStream;
	stream->Init(2, 44100, 16, kBytes, kBuffers);

	{
		std::lock_guard<std::mutex> hold(fakeLock);
		unqueueFails = true;
	}

	std::vector<uint8_t> piece(kBytes, 0x40);
	stream->WriteData(piece.data(), kBytes);

	// The stream's thread sees a played buffer, asks for it, and is refused, over and over, for a fifth of a second
	std::this_thread::sleep_for(std::chrono::milliseconds(200));
	Check(stream->GetNumFreeBuffers() == kBuffers - 1, "while OpenAL won't hand it back, it isn't counted as free, and no made-up buffer takes its place");

	{
		std::lock_guard<std::mutex> hold(fakeLock);
		unqueueFails = false;
	}

	Check(WaitForFree(*stream, kBuffers, 5000), "once OpenAL hands it back, it's free again");

	// Every free buffer is one of the stream's own, and each is there once
	std::vector<ALuint> free;
	ALuint buffer = 0;
	while (stream->TakeFreeBuffer(&buffer))
	{
		free.push_back(buffer);
	}

	std::sort(free.begin(), free.end());
	Check(free.size() == kBuffers && free[0] >= 1 && free.back() < nextBufferName && std::adjacent_find(free.begin(), free.end()) == free.end(), "and the free buffers are the stream's own 3, each once");

	delete stream;
}

// ---- Reading the code

static std::string ReadSourceFile(char const *name)
{
	std::ifstream file(name, std::ios::binary);
	std::stringstream text;
	text << file.rdbuf();

	std::string result = text.str();
	std::string::size_type at = 0;

	while ((at = result.find("\r\n", at)) != std::string::npos)
	{
		result.erase(at, 1);
	}

	return result;
}

// The function whose first line starts with this, up to its closing brace
static std::string FunctionStartingWith(std::string const &source, char const *start)
{
	std::string::size_type const at = source.find(start);

	if (at == std::string::npos)
	{
		return "";
	}

	std::string::size_type const open = source.find('{', at);
	int depth = 0;

	for (std::string::size_type i = open; i != std::string::npos && i < source.size(); i++)
	{
		depth += (source[i] == '{') ? 1 : (source[i] == '}') ? -1 : 0;

		if (depth == 0)
		{
			return source.substr(at, i + 1 - at);
		}
	}

	return "";
}

static int CountOf(std::string const &text, char const *what)
{
	int count = 0;

	for (std::string::size_type at = text.find(what); at != std::string::npos; at = text.find(what, at + 1))
	{
		count++;
	}

	return count;
}

// A STREAM THAT RAN DRY (the owner, 2026-11-30: his film's sound died in AvPx while its picture went on, 4.77 m from the screen). A film's
// sound thread writes a piece whenever a buffer is free, and plays the stream once, after its first piece (SmackerPlayback.cpp
// SmackerAudioThread). If anything holds the pieces up for longer than the stream holds (a hitch), the source plays out everything queued and
// RUNS DRY: OpenAL stops it, and pieces queued onto it after that are never heard unless it is played again. The stream must play it again
// when the next piece comes, once; never one stopped on purpose, nor one never played
static void TestRanDry()
{
	puts("6. a stream that ran dry");

	Reset();

	{
		std::lock_guard<std::mutex> hold(fakeLock);

		playedByHand = true;
	}

	AudioStream *stream = new AudioStream;
	std::vector<uint8_t> piece(kBytes, 0x40);

	Check(stream->Init(1, 22050, 8, kBytes, kBuffers), "a film's stream starts (22,050 Hz, 8-bit, mono, as his film's)");

	stream->WriteData(piece.data(), kBytes);
	Check(SourceState() == AL_INITIAL, "a piece written before the stream is played doesn't start its source");

	stream->Play();
	stream->WriteData(piece.data(), kBytes);
	stream->WriteData(piece.data(), kBytes);
	Check(SourceState() == AL_PLAYING, "played, with its 3 pieces queued: its source plays");

	long const playsBefore = PlayCalls();

	PlayOutEverything();
	Check(SourceState() == AL_STOPPED, "a hitch: everything queued is played out, the source runs dry, and OpenAL stops it");
	Check(WaitForFree(*stream, kBuffers, 5000), "the stream's thread takes the 3 played buffers back");

	stream->WriteData(piece.data(), kBytes);
	Check(SourceState() == AL_PLAYING, "the hitch over, the next piece comes: the stream plays its source again, so the film's sound goes on");
	Check(PlayCalls() == playsBefore + 1, "played again once, " + std::to_string(PlayCalls() - playsBefore));

	Check(LogLinesWith("sound: a sound stream: its sound ran dry and was played again: found stopped ") == 1
		&& LogLinesWith("with 1 of the 3 pieces it holds on its queue, time 1") == 1, "and the log says so, at once: a stream with no user to say it says it itself");

	stream->Stop();
	stream->WriteData(piece.data(), kBytes);
	Check(SourceState() == AL_STOPPED, "a stream stopped on purpose isn't played again by a late piece");
	Check(LogLinesWith("its sound was found stopped, and stays stopped (it was stopped on purpose)") == 1, "and the log says that too");

	delete stream;

	Check(LogLinesWith("sound: a sound stream's source was found stopped 2 times in all; it ran dry and was played again 1 of them") == 1,
		"and once it's let go of, the log says how many times in all: found stopped 2 times, ran dry and played again 1");
}

// RAN DRY, AND PLAYED AGAIN: ONLY THE NEW SOUND. Playing a stopped source starts at the head of its queue, so a played piece still on it would
// be heard again before the new one: a stutter of old sound. That's when the next piece comes before the stream's thread has taken the played
// ones back: a hitch only a little longer than what the stream had queued. The played ones are taken back first. And what the stream says
// about it (AudioStream_RanDry), for its user's log line: how long its pieces were held up, what was on the queue, and how many times.
static void TestRanDryPlaysOnlyNewSound()
{
	puts("7. a stream that ran dry plays only new sound again, and says so");

	Reset();

	{
		std::lock_guard<std::mutex> hold(fakeLock);

		playedByHand = true;
	}

	AudioStream *stream = new AudioStream;
	std::vector<uint8_t> piece(kBytes, 0x40);

	Check(stream->Init(1, 22050, 8, kBytes, kBuffers), "a film's stream starts");

	// as a film's sound thread does: its first piece, then Play
	stream->WriteData(piece.data(), kBytes);
	stream->Play();

	{
		std::lock_guard<std::mutex> hold(fakeLock);

		threadLooksLater = true;
	}

	PlayOutEverything();
	std::this_thread::sleep_for(std::chrono::milliseconds(150));

	AudioStream_RanDry ranDry;
	stream->WriteData(piece.data(), kBytes, &ranDry);

	Check(SourceState() == AL_PLAYING && ranDry.found && ranDry.playedAgain, "it ran dry, and the next piece plays it again");
	Check(OnTheQueue() == 1, "with only the new piece on its queue: the one already played was taken back first, so it isn't heard twice ("
		+ std::to_string(OnTheQueue()) + " on it)");
	Check(stream->GetNumFreeBuffers() == kBuffers - 1, "and that one is free again (" + std::to_string(stream->GetNumFreeBuffers()) + " free)");
	Check(ranDry.queued == 2 && ranDry.holds == kBuffers && ranDry.times == 1, "it says what was on its queue: 2 of the 3 it holds, the first time");
	Check(ranDry.msSinceLastFed >= 100 && ranDry.msSinceLastFed < 5000, "and how long its pieces were held up: about 150 ms (" + std::to_string(ranDry.msSinceLastFed) + ")");

	std::string const words = AudioStream_RanDryWords(ranDry);
	Check(words.find("its sound ran dry and was played again: found stopped ") == 0 && words.find(" ms after its last piece, with 2 of the 3 pieces it holds on its queue (1 already played, taken back first), time 1") != std::string::npos,
		"and the log's words for it say all of that: " + words);
	Check(LogLinesWith("sound: a sound stream") == 0, "a stream whose user takes what it says leaves the log to its user");

	{
		std::lock_guard<std::mutex> hold(fakeLock);

		threadLooksLater = false;
	}

	// It runs dry again and again: each time is counted, and its words say which time; the 20th says it's the last line about it
	uint32_t const kTimes = kAudioStream_RanDryLinesMost + 5;
	bool eachPlayedAgain = true;
	std::string twentieth;

	for (uint32_t time = 2; time <= kTimes; time++)
	{
		PlayOutEverything();
		WaitForFree(*stream, kBuffers, 5000);
		stream->WriteData(piece.data(), kBytes, &ranDry);
		eachPlayedAgain = eachPlayedAgain && ranDry.found && ranDry.playedAgain && ranDry.times == time;

		if (time == kAudioStream_RanDryLinesMost)
		{
			twentieth = AudioStream_RanDryWords(ranDry);
		}
	}

	Check(eachPlayedAgain && stream->GetTimesFoundStopped() == kTimes && stream->GetTimesPlayedAgain() == kTimes, "it ran dry 25 times, and was played again each time, counted");
	Check(twentieth.find(", time 20; the last line about it, the count goes on") != std::string::npos, "the 20th time's words say it's the last line about it");
	Check(stream->GetBytesFed() == (uint64_t)(kTimes + 1) * kBytes, "it says how much sound it was given: 26 pieces");
	Check(stream->GetBytesPerSecond() == 22050, "and its bytes a second, to make that into time: 22,050 for 8-bit mono at 22,050 Hz");

	delete stream;

	Check(LogLinesWith("sound: a sound stream") == 0, "and it leaves its total to its user too");

	// A stream with no user to say it: at most 20 lines about it, then its total when it's let go of
	Reset();

	{
		std::lock_guard<std::mutex> hold(fakeLock);

		playedByHand = true;
	}

	stream = new AudioStream;
	stream->Init(1, 22050, 8, kBytes, kBuffers);
	stream->WriteData(piece.data(), kBytes);
	stream->Play();

	for (uint32_t time = 1; time <= kTimes; time++)
	{
		PlayOutEverything();
		WaitForFree(*stream, kBuffers, 5000);
		stream->WriteData(piece.data(), kBytes);
	}

	Check(LogLinesWith("sound: a sound stream: its sound ran dry and was played again") == (int)kAudioStream_RanDryLinesMost,
		"a stream that says it itself writes at most 20 lines about it (" + std::to_string(LogLinesWith("sound: a sound stream: its sound ran dry")) + ")");

	delete stream;

	Check(LogLinesWith("sound: a sound stream's source was found stopped 25 times in all; it ran dry and was played again 25 of them") == 1, "and then its total");
}

// THE SOUND SYSTEM ENDS WHILE A STREAM LIVES (the owner's editor ends and starts it again at every reload of its view: its log, 2026-11-30, said
// 255, 510, 765 and 1,020 sources in one sitting). openal_audio.cpp's PlatEndSoundSys has every stream let go of its source first
// (AudioStream_LetGoOfSources), then deletes the sources and empties its list. A stream that let go stops, takes back every piece it had on the
// source, never touches the source again, and doesn't hand it back as free when it's let go of itself: the place in the list is the sound
// system's again by then, and may be another sound's. And whoever writes to it never waits for room: each piece is given straight back.
static void TestSoundSystemEnds()
{
	puts("8. the sound system ends while a stream lives");

	Reset();

	{
		std::lock_guard<std::mutex> hold(fakeLock);

		playedByHand = true;
	}

	AudioStream *stream = new AudioStream;
	std::vector<uint8_t> piece(kBytes, 0x40);

	Check(stream->Init(1, 22050, 8, kBytes, kBuffers), "a film's stream starts");
	stream->WriteData(piece.data(), kBytes);
	stream->Play();
	stream->WriteData(piece.data(), kBytes);
	Check(SourceState() == AL_PLAYING && OnTheQueue() == 2 && stream->GetNumFreeBuffers() == 1, "and plays, with 2 pieces on its source and 1 free");

	AudioStream_LetGoOfSources();

	Check(SourceState() == AL_STOPPED && OnTheQueue() == 0, "the sound system ends: the stream's source is stopped, with nothing left on it");
	Check(stream->GetNumFreeBuffers() == kBuffers, "and both pieces are taken back: all 3 free (" + std::to_string(stream->GetNumFreeBuffers()) + ")");

	long queues = 0, plays = 0;

	{
		std::lock_guard<std::mutex> hold(fakeLock);

		queues = queueCalls;
		plays = playCalls;
		lastGain = -1.0f;
	}

	for (int i = 0; i < 10; i++)
	{
		stream->WriteData(piece.data(), kBytes);
	}

	stream->SetVolume(64);
	stream->Play();
	stream->Stop();

	{
		std::lock_guard<std::mutex> hold(fakeLock);

		Check(queueCalls == queues && playCalls == plays && lastGain < 0.0f, "from then on, nothing the stream is asked touches the source: no piece queued, no play, no volume");
	}

	Check(stream->GetNumFreeBuffers() == kBuffers, "and every piece written is given straight back, so a writer never waits for room");

	theSource._isFree = false;   // the sound system's start has handed that place to another sound
	delete stream;
	Check(!theSource._isFree, "letting go of the stream doesn't hand back as free a source it let go of: by then it may be another sound's");

	AudioStream_LetGoOfSources();
	Check(true, "and the sound system can end again with the stream gone: it's off the list");
}

// A SOURCE HANDED OUT STOPPED (the film-sound measure, 2026-11-30: at the film's frame 0 its log said "found stopped, and stays stopped"). The sound system
// hands out a source another sound played before as it was, stopped, and a film writes its first piece before it plays its stream. That isn't running dry:
// it isn't counted, said, or played again; Play plays it, and only from then on does a stopped source count
static void TestHandedOutStopped()
{
	puts("9. a source handed out stopped");

	Reset();

	{
		std::lock_guard<std::mutex> hold(fakeLock);

		playedByHand = true;
		sourceState = AL_STOPPED;   // another sound played it before
	}

	AudioStream *stream = new AudioStream;
	std::vector<uint8_t> piece(kBytes, 0x40);
	AudioStream_RanDry ranDry;

	Check(stream->Init(1, 22050, 8, kBytes, kBuffers), "a film's stream starts, on a source another sound played");
	stream->WriteData(piece.data(), kBytes, &ranDry);
	Check(!ranDry.found && stream->GetTimesFoundStopped() == 0 && PlayCalls() == 0, "its first piece, before it's played: not found stopped, not counted, not played");

	stream->Play();
	Check(SourceState() == AL_PLAYING && PlayCalls() == 1, "Play plays it");

	PlayOutEverything();
	WaitForFree(*stream, kBuffers, 5000);
	stream->WriteData(piece.data(), kBytes, &ranDry);
	Check(ranDry.found && ranDry.playedAgain && ranDry.times == 1, "and from then on, running dry is found, played again, and counted from 1");

	delete stream;
}

static void TestTheCode()
{
	puts("5. the code, read");

	std::string const code = ReadSourceFile("3dc/avp/win95/openal_stream.cpp");
	Check(!code.empty(), "openal_stream.cpp can be read");

	int inTheThree = 0;

	for (char const *start : { "bool AudioStream::TakeFreeBuffer(", "void AudioStream::GiveBackBuffer(", "uint32_t AudioStream::CountFreeBuffers(" })
	{
		std::string const body = FunctionStartingWith(code, start);
		std::string::size_type const lock = body.find("pthread_mutex_lock(&_bufferMutex);");
		std::string::size_type const unlock = body.rfind("pthread_mutex_unlock(&_bufferMutex);");
		std::string::size_type const first = body.find("_freeBufferQueue");
		std::string::size_type const last = body.rfind("_freeBufferQueue");

		Check(lock != std::string::npos && unlock != std::string::npos && first != std::string::npos && lock < first && last < unlock,
			std::string(start) + "...) looks at the list of free buffers only with the lock held");

		inTheThree += CountOf(body, "_freeBufferQueue");
	}

	Check(inTheThree > 0 && CountOf(code, "_freeBufferQueue") == inTheThree, "and nothing else in the stream's code looks at the list at all");

	std::string const header = ReadSourceFile("3dc/AudioStreaming.h");
	Check(header.find("std::atomic<bool> _isPlaying;") != std::string::npos && header.find("std::atomic<bool> _isPaused;") != std::string::npos,
		"whether a stream is playing, and whether it's paused, can be read by both threads at once");
	Check(header.find("std::atomic<uint64_t> _totalBytesPlayed;") != std::string::npos, "and so can how much it has played");

	std::string::size_type const list = header.find("std::deque<ALuint> _freeBufferQueue;");
	std::string::size_type const opensUp = header.find("public:", header.find("class AudioStream"));
	Check(list != std::string::npos && opensUp != std::string::npos && list < opensUp, "the list itself is private, so nothing outside the stream can reach it");

	// THE SOUND SYSTEM'S LIST OF SOURCES (openal_audio.cpp, which this test doesn't build: it needs the whole game). Each playing sound and
	// each stream holds a pointer into it, so it must never move; and each end of the sound system must empty it, once every stream has let go
	std::string const sound = ReadSourceFile("3dc/avp/win95/openal_audio.cpp");
	Check(sound.find("static sndSource sourceList[kMostSources];") != std::string::npos && sound.find("std::vector<sndSource>") == std::string::npos,
		"openal_audio.cpp's list of sources is a fixed array, which never moves, not a vector that moves when it grows");
	Check(sound.find("sourceList.push_back") == std::string::npos && sound.find("while (sourceCount < kMostSources)") != std::string::npos,
		"and each start makes its sources in their places, never more than it holds");

	std::string const end = FunctionStartingWith(sound, "void PlatEndSoundSys()");
	std::string::size_type const letGo = end.find("AudioStream_LetGoOfSources();");
	std::string::size_type const deleted = end.find("alDeleteSources(");
	std::string::size_type const emptied = end.find("sourceCount = 0;");
	Check(letGo != std::string::npos && deleted != std::string::npos && letGo < deleted, "the sound system's end has every stream let go of its source before it deletes the sources");
	Check(emptied != std::string::npos && deleted < emptied, "and then empties its list");
}

int main()
{
	testThread = std::this_thread::get_id();

	TestTwoThreads();
	TestNotStarted();
	TestVolume();
	TestBufferNotHandedBack();
	TestTheCode();
	TestRanDry();
	TestRanDryPlaysOnlyNewSound();
	TestSoundSystemEnds();
	TestHandedOutStopped();

	if (checksFailed)
	{
		printf("The sound stream test FAILED: %d check(s)\n", checksFailed);
		return 1;
	}

	puts("The sound stream test passed");
	return 0;
}
