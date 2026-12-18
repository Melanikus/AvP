# avpx/engine/film: playing the game's films

This folder plays films: the cutscenes, the film that runs behind the menus, and the small video screens inside levels. The
films are Bink (`.bik`) and Smacker (`.smk`) files. Turning a film's bytes into pictures and sound is done by two libraries
kept as source in `dependencies/libbinkdec/` and `dependencies/libsmackerdec/`; the code here runs them, keeps time, and hands
the pictures to the renderer and the sound to the sound system.

| File | What it does |
|---|---|
| `avpx/engine/film/FmvCutscenes.cpp`, `FmvCutscenes.h` | What the rest of the game calls. `PlayFMV` plays a cutscene to its end, `StartMenuBackgroundFmv` starts the menu's film, `StartTriggerPlotFMV` starts a numbered message film, and `UpdateAllFMVTextures` gives the video screens in a level their next frames. It also plays the menu's music. |
| `avpx/engine/film/BinkPlayback.cpp`, `BinkPlayback.h` | The class `BinkPlayback`: one open Bink film, with one thread that decodes it and one that feeds its sound. |
| `avpx/engine/film/SmackerPlayback.cpp`, `SmackerPlayback.h` | The class `SmackerPlayback`: the same for a Smacker film. It also writes each film's lines in the log. |
| `avpx/engine/film/FmvPlayback.cpp`, `FmvPlayback.h` | What both players share: the error codes, turning a frame's colours from the film's form (YUV) into red, green and blue, how big a film's ring of sound has to be, and the film's own clock that says when each frame is due. |
| `avpx/engine/film/RingBuffer.cpp`, `RingBuffer.h` | A ring of bytes: decoded sound waits here until the sound system asks for it. Only the film players use it. |

A good file to start with is `avpx/engine/film/FmvCutscenes.cpp`.

## Good to know

- "FMV" in the names means full-motion video, the 1999 word for a film in a game.
- Each open film is decoded on a thread of its own, started by its player class with `pthread`.
- A film's sound is played as a stream through `avpx/engine/sound/AudioStreaming.h`, and its pictures become textures through
  `avpx/renderer/shared/TextureManager.h`.
- A level's music is also a Bink file, played for its sound only. That is done by `avpx/engine/sound/MusicPlayer.cpp`, which
  uses `BinkPlayback` from this folder.
- The two decoder libraries open their file themselves, so the players first spell the file's name the way the disk spells it
  (`avpx/engine/files/spelled_path.h`). On a system that tells capital letters apart, the file would not be found otherwise.
