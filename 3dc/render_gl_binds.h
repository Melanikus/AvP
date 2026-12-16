// render_gl_binds.h: what the OpenGL renderer remembers it has bound, and how the other files that bind things tell it. Written 2026-12-15 for the AvP port.
//
// Direct3D 9's runtime ignores a call that sets what is already set, so the game makes those calls at every draw and pays nothing. OpenGL does not ignore them, so
// render_gl.cpp keeps what its draws last bound (the program, the vertex array object, the picture and the sampler on each stage, the stage that is active, the
// buffer on GL_COPY_WRITE_BUFFER) and sends a bind only when it would change something. That is only true while nothing else binds: a file that binds, or lets go
// of a bound picture, buffer or program, says so with RenderGL_ForgetTheBinds, and the renderer then knows nothing and binds all that its next draw needs, as it
// did before it remembered anything. A file with its own table of OpenGL functions says so for every call of the table that binds or lets go, with
// RENDERGL_WATCH_BINDS (render_gl_binds_watch.h), so no call of that table can be forgotten.
#pragma once

// The renderer's memory of what is bound is wiped: the next draw binds everything it needs. Written in render_gl.cpp.
void RenderGL_ForgetTheBinds();

// The pictures' file has just bound picture name on the stage that is active (render_gl_textures.cpp, at every R_SetTexture of stage 0). When the renderer knows that
// stage is stage 0, as it is after every draw, it notes the picture there, so the next draw does not bind it again; otherwise it forgets everything, as above.
void RenderGL_NoteStageZeroPicture(unsigned int name);
