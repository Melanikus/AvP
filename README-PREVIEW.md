# PREVIEW ONLY: the new folders

This branch shows where each file of the game's code goes in the new layout. It is a picture of the folders, nothing more:

- The 969 files that were under `3dc/`, `win32/` and `posix/` are moved to their new folders. No file's name or contents changed.
- Nothing inside the files was updated yet: project files, build lists, tests and tools still name the old folders. **This branch does not build.**
- It will never be merged. The real move is made by a script that also rewrites every path, and it comes as its own pull request with its proofs.

| Folder | What is in it |
|---|---|
| `game/` | the game itself: creatures, weapons, the player, the HUD, menus, levels and their objects, weather and water |
| `engine/` | what the game stands on: files, maths, memory, sound, films, text, the world, the network |
| `renderer/` | drawing: `direct3d9/`, `opengl/`, `none/`, and `shared/` for what every renderer uses |
| `platform/` | the operating system: `windows/`, `linux/`, `shared/` |
| `testing/` | the test player (`hudson/`) and the testers' helpers (`support/`) |
| `projects/` | the Visual Studio project files (`windows/`) |
