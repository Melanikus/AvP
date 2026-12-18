# PREVIEW ONLY: the new folders

This branch shows where each file of the game's code goes in the new layout. It is a picture of the folders, nothing more:

- The 969 files that were under `3dc/`, `win32/` and `posix/` are moved to their new folders under `avpx/`. No file's name or contents changed.
- The 80 Direct3D 9 shader files that lay loose in `shaders/` are in `avpx/shaders/hlsl/`, beside `avpx/shaders/glsl/`.
- Nothing inside the files was updated yet: project files, build lists, tests and tools still name the old folders. **This branch does not build.**
- It will never be merged. The real move is made by a script that also rewrites every path, and it comes as its own pull request with its proofs.

| Folder | What is in it |
|---|---|
| `avpx/game/` | the game itself: creatures, weapons, the player, the HUD, menus, levels and their objects, weather and water |
| `avpx/engine/` | what the game stands on: files, maths, memory, sound, films, text, the world, the network |
| `avpx/renderer/` | drawing: `direct3d9/`, `opengl/`, `none/`, and `shared/` for what every renderer uses |
| `avpx/platform/` | the operating system: `windows/`, `linux/`, `shared/` |
| `avpx/shaders/` | the shader programs: `hlsl/` for Direct3D 9, `glsl/` for OpenGL |
| `avpx/testing/` | the test player (`hudson/`) and the testers' helpers (`support/`) |
| `projects/` | the Visual Studio project files (`windows/`) |
