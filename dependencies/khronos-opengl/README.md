# Khronos OpenGL headers

Four header files from the Khronos Group's OpenGL registry (https://github.com/KhronosGroup/OpenGL-Registry), kept as they were
downloaded, so the game can make an OpenGL context on Windows (win32/gl_context_win32.cpp) with nothing but the Windows SDK's
`opengl32.lib` besides.

- `include/GL/glcorearb.h`: the core profile's types, constants and function names.
- `include/GL/wglext.h`: Windows' OpenGL extensions (`wglCreateContextAttribsARB`, which makes a core profile context).
- `include/GL/glxext.h`: the X Window System's OpenGL extensions (`glXCreateContextAttribsARB`), for the Linux window.
- `include/KHR/khrplatform.h`: the types they share.

**Licence:** MIT (each file says so at its head; `khrplatform.h` carries its own MIT-style notice).
**Origin and pin:** downloaded 2026-12-15 from the registry's files; `SHA256SUMS` here is the check. Run `sha256sum -c SHA256SUMS` in
this folder. A header that does not match is not this pinned set.
**What is not here:** `glext.h` of the same download (the extensions of the OpenGL library itself, which the game takes by name from the driver). No library or other compiled code is in this folder.
