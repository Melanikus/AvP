// No music, no film, no sound stream: the headless Linux run's stand-ins for MusicPlayer.cpp, FmvCutscenes.cpp and openal_stream.cpp (written 2026-12-15 by
// Melanikus for the AvP port, for the proof of concept).
//
// A headless run plays no sound and shows no film, and this file says so in every answer: music is never started, no film is active, a stream can't be
// started and takes no sound. Nothing here pretends a sound or a picture happened. The Windows files stay as they are and are not built on Linux.
// When the real sound and film code is built here, this file goes.
//
// What is here, by the file it stands in for:
// - MusicPlayer.cpp: the music calls the game makes (winmain.cpp, game.cpp, psnd.cpp) and the menus' music volume.
// - FmvCutscenes.cpp: the film calls the game makes at start-up, from a save, and from a mission, and the menus' film switches (all off).
// - openal_stream.cpp: AudioStream, the stream that plays sound that comes in pieces. Its Init says no, so the film players never start one.

#include "MusicPlayer.h"
#include "AudioStreaming.h"
#include "FmvCutscenes.h"

#include <string>

// ---- Music (MusicPlayer.cpp): there is none
int musicVolume = 0;

bool Music_Init()
{
	return false;
}

void Music_Deinit()
{
}

bool Music_Start()
{
	return false;
}

void Music_Stop()
{
}

bool Music_IsPlaying()
{
	return false;
}

void Music_Check()
{
}

void Music_CheckVolume()
{
}

void Music_ResetForLevel()
{
}

// ---- Film (FmvCutscenes.cpp): no film is active, and none is started
int FmvColourRed = 0;
int FmvColourGreen = 0;
int FmvColourBlue = 0;
int FmvSoundVolume = 65536 / 512;   // the menus' film sound volume keeps the value the game starts with
int MoviesAreActive = 0;
int IntroOutroMoviesAreActive = 0;

void InitFmvCutscenes()
{
}

void ScanImagesForFMVs()
{
}

void ReleaseAllFMVTextures()
{
}

void InitialiseTriggeredFMVs()
{
}

void StartTriggerPlotFMV(int)
{
}

void StartFMVAtFrame(int, int)
{
}

// The rest of FmvCutscenes.h: no film is played, no screen shows one, and the menus have no music
void PlayFMV(const char *)
{
}

void PlayMenuMusic(void)
{
}

void StartMenuMusic()
{
}

void StartMenuBackgroundFmv()
{
}

// The menus' background film and music, played each frame and ended: none is playing, so the film shows no frame (0, as the Windows code answers when no film was
// started) and there is no music to close (added 2026-12-15 for the AvP port)
int PlayMenuBackgroundFmv()
{
	return 0;
}

void EndMenuBackgroundFmv()
{
}

void EndMenuMusic()
{
}

void UpdateAllFMVTextures()
{
}

int NextFMVTextureFrame(FMVTEXTURE *)
{
	return 0;
}

void ReleaseAllFMVTexturesForDeviceReset()
{
}

void RecreateAllFMVTexturesAfterDeviceReset()
{
}

// SetupFMVTexture is not here: it is d3d_render.cpp's, which is built on Linux too (Modified 2026-12-15 for the AvP port)

uint32_t NumberOfFMVTextures = 0;
FMVTEXTURE FMVTexture[MAX_NO_FMVTEXTURES] = {};
bool (*WhileAFilmPlays)(void) = 0;

// A film frame is never copied into a texture: there is none
bool FMVTexture_CopyFrame(uint8_t const *, uint32_t, uint32_t, uint8_t *, uint32_t, uint32_t, uint32_t, uint32_t)
{
	return false;
}

// What a save holds about the film that is playing: none, so message 0 and frame 0 (what the Windows code answers when no plot film is playing)
void GetFMVInformation(int *messageNumberPtr, int *frameNumberPtr)
{
	*messageNumberPtr = 0;
	*frameNumberPtr = 0;
}

// ---- Sound streams (openal_stream.cpp): none can be made
std::string AudioStream_RanDryWords(AudioStream_RanDry const &)
{
	return "no sound: this run has no sound device, so nothing ran dry";
}

void AudioStream_LetGoOfSources()
{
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
}

// No device: a stream can't be made
bool AudioStream::Init(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t)
{
	return false;
}

int32_t AudioStream::Stop()
{
	return AUDIOSTREAM_ERROR;
}

int32_t AudioStream::Play()
{
	return AUDIOSTREAM_ERROR;
}

int32_t AudioStream::SetVolume(uint32_t)
{
	return AUDIOSTREAM_ERROR;
}

int32_t AudioStream::SetPan(uint32_t)
{
	return AUDIOSTREAM_ERROR;
}

// Takes no sound: the number of bytes taken is 0
uint32_t AudioStream::WriteData(uint8_t *, uint32_t, AudioStream_RanDry *ranDry)
{
	if (ranDry)
	{
		ranDry->found = false;
	}

	return 0;
}

uint32_t AudioStream::GetNumFreeBuffers()
{
	return 0;
}

uint32_t AudioStream::GetBufferSize()
{
	return 0;
}

void AudioStream::WaitForFreeBuffer()
{
}

uint64_t AudioStream::GetBytesFed()
{
	return 0;
}

uint64_t AudioStream::GetBytesHeard()
{
	return 0;
}

uint32_t AudioStream::GetBytesPerSecond()
{
	return 0;
}

uint32_t AudioStream::GetTimesFoundStopped()
{
	return 0;
}

uint32_t AudioStream::GetTimesPlayedAgain()
{
	return 0;
}
