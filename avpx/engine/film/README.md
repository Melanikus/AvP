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

## How it runs

A film is opened by its player class: `BinkPlayback::Open` or `SmackerPlayback::Open` (`avpx/engine/film/BinkPlayback.cpp`, `avpx/engine/film/SmackerPlayback.cpp`) has the decoder open the file, makes the sound stream, the ring and the buffers from the film's first sound track, and starts two threads. The decoding thread asks the decoder for each frame in turn, puts the frame's sound into the ring (`avpx/engine/film/RingBuffer.cpp`) and waits until the frame is due on the film's own clock (`FmvPlayback_FrameDueMs` in `avpx/engine/film/FmvPlayback.h`). The sound thread takes whole stream pieces out of the ring and gives them to the sound stream. The game's own thread then asks for the picture: `PlayFMV` and the menu's film copy a Bink picture into textures that the card turns into colour, and a video screen in a level copies a Smacker picture, through the film's palette, into the screen's own buffer (`NextFMVTextureFrame`). What a film file says about its size, its sound and its frames is hostile input: the decoder libraries check it, and the copies here are held to the sizes of what they copy into.

```
the game  --> PlayFMV / StartMenuBackgroundFmv / StartTriggerPlotFMV
                |
                v  Open: the decoder opens the file; stream, ring and buffers made
  decoding thread                         sound thread
  next frame from the decoder             a whole piece in the ring?
  frame's sound --> RingBuffer ---------> piece --> AudioStream --> OpenAL
  wait for the frame's own time
                |
                v  the game's thread, each frame
  picture --> textures (Bink)  or  the screen's buffer (Smacker) --> drawn
```

## Good to know

- "FMV" in the names means full-motion video, the 1999 word for a film in a game.
- Each open film is decoded on a thread of its own, started by its player class with `pthread`.
- A film's sound is played as a stream through `avpx/engine/sound/AudioStreaming.h`, and its pictures become textures through
  `avpx/renderer/shared/TextureManager.h`.
- A level's music is also a Bink file, played for its sound only. That is done by `avpx/engine/sound/MusicPlayer.cpp`, which
  uses `BinkPlayback` from this folder.
- The two decoder libraries open their file themselves, so the players first spell the file's name the way the disk spells it
  (`avpx/engine/files/spelled_path.h`). On a system that tells capital letters apart, the file would not be found otherwise.
