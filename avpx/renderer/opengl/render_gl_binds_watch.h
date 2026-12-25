// render_gl_binds_watch.h: wraps the calls of a file's own table of OpenGL functions that bind or let go, so each wipes the renderer's memory of what is bound
// (render_gl_binds.h) before it is made. Written 2026-12-15 for the AvP port. APIENTRY and the functions' types come from the Khronos header (GL/glcorearb.h): include
// it first.
#pragma once

#include "render_gl_binds.h"

#ifndef APIENTRY
#error "render_gl_binds_watch.h: include GL/glcorearb.h (APIENTRY and the functions' types) before it"
#endif

// One call of a table of OpenGL functions, wrapped: it wipes the memory, then makes the real call. Tag is a type that belongs to the one place the wrapper is
// made (so two wrappers of functions with the same arguments are two), and the function is told by its type. (Modified 2026-12-18 for the AvP port: the wrapper
// was named Call, the name of the online list's one call of a server, which tools/check-online-play.ps1 (rule K) follows by its name and so needs to be the only one.)
template<typename Tag, typename Function> struct RenderGLBindWatch;

// The wrapper for one function of a table: the real function is kept here, and the wrapper is what the table now holds
template<typename Tag, typename Result, typename... Arguments>
struct RenderGLBindWatch<Tag, Result (APIENTRY *)(Arguments...)>
{
	typedef Result (APIENTRY *Function)(Arguments...);

	// The real function this wrapper stands in front of
	static Function &Real()
	{
		static Function real = 0;
		return real;
	}

	// What the table now calls: wipes the renderer's memory of what is bound, then makes the real call with the same arguments
	static Result APIENTRY ForgetThenCall(Arguments... arguments)
	{
		RenderGL_ForgetTheBinds();
		return Real()(arguments...);
	}
};

// table.name is one of a file's OpenGL functions, found already: from now on a call of it wipes the renderer's memory first
#define RENDERGL_WATCH_BINDS(table, name) \
	{ \
		struct Place {}; \
		typedef decltype(table.name) Function; \
		if (table.name) \
		{ \
			RenderGLBindWatch<Place, Function>::Real() = table.name; \
			table.name = &RenderGLBindWatch<Place, Function>::ForgetThenCall; \
		} \
	}
