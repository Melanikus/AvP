# avpx/engine/sound: sounds and music

This folder plays the game's sounds and music and loads the sound files. It is in two layers: an upper one from 1999 that the
game calls and that makes no call to a sound library itself, and a lower one that does the playing through OpenAL, an open
library for sound.

| File | What it does |
|---|---|
| `avpx/engine/sound/psnd.h`, `psnd.cpp` | The upper layer, and what the game calls: start and stop the sound system (`SoundSys_Start`, `SoundSys_End`), play a sound (`Sound_Play`), stop it, change its volume or pitch, and look after the list of sounds now playing once a frame (`SoundSys_Management`). It also saves and loads playing sounds with a saved game. |
| `avpx/engine/sound/psndplat.h` | The calls the upper layer makes on the lower one (`PlatStartSoundSys`, `PlatPlaySound`, `PlatStopSound` and others), and the limits, such as how many sounds may play at once. `openal_audio.cpp` answers them. |
| `avpx/engine/sound/openal_audio.cpp` | The lower layer: starts OpenAL, plays and stops each sound, sets its volume and pitch, follows the player's place for 3D sound, sets the room echo, and loads WAV files (`LoadWavFile`, `ExtractWavFile`). |
| `avpx/engine/sound/openal_stream.cpp`, `AudioStreaming.h`, `openal_shared.h` | Streams: sound that arrives in pieces while it plays, such as a level's music or a film's sound. `AudioStreaming.h` declares the class `AudioStream`; `openal_shared.h` is what the stream code and `openal_audio.cpp` share. |
| `avpx/engine/sound/psndproj.h`, `psndproj.cpp` | This game's own sounds: the list of every sound's number (`SOUNDINDEX`), `LoadSounds`, which loads them from the sound bank `common.ffl`, and a few sounds of the player and the weapons (`DoPlayerSounds`, a weapon's click, a ricochet). |
| `avpx/engine/sound/jsndsup.cpp`, `jsndsup.h` | Sounds a level file names: each is loaded once, shared by everything that uses it, and let go when nothing does (`GetSound`, `LoseSound`). |
| `avpx/engine/sound/scream.cpp`, `scream.h` | The characters' voices. Marines, aliens, predators and the queen each have a data file listing their sounds by kind (angry, pain, death and so on), and one of the right kind is picked and played. |
| `avpx/engine/sound/MusicPlayer.cpp`, `MusicPlayer.h` | Plays a level's music (`Music_Init`, `Music_Start`, `Music_Stop`) at the music volume set in the menus. The menus' own music is not here: `avpx/engine/film/FmvCutscenes.cpp` plays it. |
| `avpx/engine/sound/music_tracks.cpp`, `music_tracks.h` | The rules for which music file plays: reading the track list `CD Tracks.txt` and matching a track's number to a file's name. It is kept apart from the player so a test can try each rule. |
| `avpx/engine/sound/wav_chunks.h` | Finds the sound inside a WAV file and checks the file's header before any of it is used. |
| `avpx/engine/sound/reverb_choice.h` | Works out how loud the room echo (reverb) should be from what the level asks for each room, and from the player's setting that turns it off. |
| `avpx/engine/sound/sound_address.h` | A check that stops a finished sound from writing to memory that has already been freed. |

A good file to start with is `avpx/engine/sound/psnd.h`: it lists what the rest of the game may ask of the sound system.

## How it runs

At the start of the game `SoundSys_Start` (`avpx/engine/sound/psnd.cpp`) asks the lower layer to start OpenAL (`PlatStartSoundSys`), and `LoadSounds` (`avpx/engine/sound/psndproj.cpp`) loads the game's own sounds from its sound bank, with the WAV checks of `avpx/engine/sound/wav_chunks.h`. A level then asks for the sounds its file names through `GetSound` (`avpx/engine/sound/jsndsup.cpp`), which loads each once and counts who uses it. To play a sound, the game calls `Sound_Play`; the upper layer finds a place for it in its table of playing sounds, stops a sound of lower priority if the table is full, and asks the lower layer to play it on an OpenAL source. Each frame `SoundSys_Management` ends the sounds that have stopped and updates the 3D ones, and the lower layer moves OpenAL's listener to where the player is (`PlatUpdatePlayer`). Music and a film's sound are streams (`avpx/engine/sound/openal_stream.cpp`): the user writes pieces of sound into free buffers, and the stream's own thread takes back the buffers OpenAL has played. `SoundSys_End` stops everything and closes OpenAL.

```
the game
   |-- SoundSys_Start ----> PlatStartSoundSys: OpenAL opens   (psnd.cpp, openal_audio.cpp)
   |-- LoadSounds --------> the sound bank, each WAV checked   (psndproj.cpp, wav_chunks.h)
   |-- GetSound / LoseSound: the sounds a level names, shared  (jsndsup.cpp)
   |-- Sound_Play --------> a place in ActiveSounds -> PlatPlaySound -> an OpenAL source
   |-- each frame: SoundSys_Management, PlatUpdatePlayer   (the listener follows the player)
   |-- Music_Check -------> a Bink file played for its sound only   (MusicPlayer.cpp)
   '-- SoundSys_End ------> stop all, close OpenAL
a stream (music, a film's sound)
   user: WriteData -> a free buffer -> queued on the source
   stream's thread: takes back each played buffer, so it is free again
```

## Good to know

- The game plays its sounds through the upper layer (`Sound_Play` in `psnd.h`). OpenAL's own functions are called only in
  the lower layer, `openal_audio.cpp` and `openal_stream.cpp`; a new sound library would be answered there. `psndplat.h`
  does use OpenAL's types, in its records of a loaded sound and of a playing one.
- The lower layer is only compiled when `USE_OPENAL` is defined; both the Windows projects and the CMake build define it.
- A level's music is a Bink film file played for its sound only, so `MusicPlayer.cpp` uses the Bink player in
  `avpx/engine/film/`. The comments still say "CD" and "CDDA" because the 1999 game played its music from the CD.
- A WAV file and the track list are input from outside. `wav_chunks.h` refuses a WAV whose header does not check out, with the
  reason in the log; `music_tracks.h` sets limits on the track list; `psndplat.h` sets the biggest sound loaded (`SOUND_MAXSIZE`).
- The stream code was split from `openal_audio.cpp` so that `tests/audio_stream_test.cpp` can build it with a stand-in for
  OpenAL and real threads.
- `jsndsup.cpp` and `psndproj.cpp` both load sounds: the first loads those a level names, the second the game's fixed list.
