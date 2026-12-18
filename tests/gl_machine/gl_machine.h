// gl_machine.h: what the tests of the Windows OpenGL window do on a machine that has no OpenGL 3. Written 2026-12-18 for the AvP port.
//
// WHY. The game's OpenGL renderer needs a core profile 3.3 context (avpx/platform/windows/platform_gl_win32.cpp: "the game draws with nothing older"). A machine with no graphics card, as
// GitHub's Windows runners are, gives Windows' own software OpenGL, which is version 1.1: the context is refused, and three tests (gl_picture_test, render_gl_textures_test,
// gl_readback_test), which draw into a real context, can only fail. A failure there says nothing about the game: the machine cannot run them. Linux runs the game's GL
// tests under Mesa; on Windows these three say "NOT RUN" and the release checks refuse a release whose proof machine did not run them (tools/check-gl-tests.ps1).
//
// THE WAY OUT IS NARROW (fail closed). A test takes it ONLY when the game's context request was refused AND the machine's own OpenGL says, in the version text it gives for an
// ordinary context, that it is below 3.0. A refusal on a machine that says 3.0 or more, a version text that cannot be read, no ordinary context to ask, or any other failure,
// still FAILS the test. The line it prints is one fixed form, which the runners and the release check read:
//
//   NOT RUN: this machine has no OpenGL 3 (<vendor> / <renderer> / <version>)
//
// A STAND-IN FOR SHOWING THE WAY ON A MACHINE THAT HAS OpenGL 3 (a test-only knob, read nowhere else): with AVP_GL_TEST_PRETEND_VERSION set to a version text, the game's
// context is let go as if it had been refused, and the machine's own version is that text. "1.1.0" takes the NOT RUN way; "4.5.0" is a refusal on a machine that says it
// has more than 3.0, and the test fails. THE KNOB NEVER TURNS A GATE GREEN: while it is set every test ends NON-ZERO (ExitCode below), after the NOT RUN line too, so a job that
// ever sets it goes red. It shows the words and the way out, nothing else.
#pragma once

#include <windows.h>
#include <GL/gl.h>

#include <stdio.h>
#include <stdlib.h>
#include <functional>
#include <string>

#include "platform_gl.h"

namespace gl_machine
{
	// The first number of an OpenGL version text ("1.1.0", "3.3.0 NVIDIA 551.23", "4.6 (Core Profile) Mesa 25.2.8"): -1 when the text is not a number, a dot and a number
	// at its start (an empty one, a word, a number alone, a sign, or a first number past 99)
	inline int MajorOf(std::string const &version)
	{
		size_t at = 0;
		int major = 0;

		while (at < version.size() && version[at] >= '0' && version[at] <= '9')
		{
			major = major * 10 + (version[at] - '0');

			if (++at > 2)
			{
				return -1;
			}
		}

		if (at == 0 || at >= version.size() || version[at] != '.' || at + 1 >= version.size() || version[at + 1] < '0' || version[at + 1] > '9')
		{
			return -1;
		}

		return major;
	}

	// True ONLY for a version text that says it is below 3.0: nothing else is a reason not to run
	inline bool VersionIsBelow3(std::string const &version)
	{
		int const major = MajorOf(version);

		return major >= 0 && major < 3;
	}

	// The text kept to plain characters and a length, because the driver is not ours
	inline std::string Plain(char const *text)
	{
		std::string said;

		for (size_t at = 0; text && text[at] && at < 100; at++)
		{
			said += (text[at] >= 32 && text[at] < 127) ? text[at] : '?';
		}

		return said.empty() ? "not said" : said;
	}

	// What the stand-in says, or nothing (the knob above)
	inline std::string Pretend()
	{
		char const *const said = getenv("AVP_GL_TEST_PRETEND_VERSION");

		return (said && said[0]) ? Plain(said) : std::string();   // set but empty is not set
	}

	// The game's context, as the tests ask for it; with the stand-in set, a context that was made is let go and the answer is "refused"
	inline bool MakeContext()
	{
		bool const made = PlatformGL_MakeContext();

		if (made && !Pretend().empty())
		{
			PlatformGL_FreeContext();
			return false;
		}

		return made;
	}

	// What the machine's own OpenGL says of itself: an ordinary context on the window (the window already has the pixel format the game's call chose), its vendor, its renderer
	// and its version, in the words. False, with nothing said, when there is no way to ask
	inline bool ReadOwnWords(HWND window, std::string *version, std::string *words)
	{
		std::string const pretend = Pretend();

		if (!pretend.empty())
		{
			*version = pretend;
			*words = "stand-in / stand-in / " + pretend;
			return true;
		}

		HDC const dc = window ? GetDC(window) : NULL;

		if (!dc)
		{
			return false;
		}

		bool read = false;

		if (GetPixelFormat(dc) == 0)
		{
			PIXELFORMATDESCRIPTOR format = {};

			format.nSize = sizeof(format);
			format.nVersion = 1;
			format.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
			format.iPixelType = PFD_TYPE_RGBA;
			format.cColorBits = 32;
			format.iLayerType = PFD_MAIN_PLANE;

			int const chosen = ChoosePixelFormat(dc, &format);

			if (chosen == 0 || !SetPixelFormat(dc, chosen, &format))
			{
				ReleaseDC(window, dc);
				return false;
			}
		}

		HGLRC const ordinary = wglCreateContext(dc);

		if (ordinary && wglMakeCurrent(dc, ordinary))
		{
			char const *const v = (char const *)glGetString(GL_VERSION);

			if (v)
			{
				*version = Plain(v);
				*words = Plain((char const *)glGetString(GL_VENDOR)) + " / " + Plain((char const *)glGetString(GL_RENDERER)) + " / " + *version;
				read = true;
			}

			wglMakeCurrent(NULL, NULL);
		}

		if (ordinary)
		{
			wglDeleteContext(ordinary);
		}

		ReleaseDC(window, dc);
		return read;
	}

	// Whether the way out is taken: the game's context was refused (the caller has said so by asking) AND the machine's own OpenGL says it is below 3.0. *words is the
	// "vendor / renderer / version" the line carries. The read is a parameter so a test can answer in its place; the default asks the machine.
	inline bool MachineHasNoOpenGL3(HWND window, std::string *words, std::function<bool(HWND, std::string *, std::string *)> read = ReadOwnWords)
	{
		std::string version;

		if (!read(window, &version, words))
		{
			return false;
		}

		return VersionIsBelow3(version);
	}

	// The one line
	inline std::string NotRunLine(std::string const &words)
	{
		return "NOT RUN: this machine has no OpenGL 3 (" + words + ")";
	}

	inline void SayNotRun(std::string const &words)
	{
		printf("%s\n", NotRunLine(words).c_str());

		if (!Pretend().empty())
		{
			printf("AVP_GL_TEST_PRETEND_VERSION is set: this is a demonstration of the way out, so the test ends with failure\n");
		}
	}

	// What a test returns: 0 when no check failed, 1 when one did, and 1 ALWAYS while the stand-in knob is set (it must never be able to turn a gate green)
	inline int ExitCode(int checksFailed)
	{
		return (checksFailed != 0 || !Pretend().empty()) ? 1 : 0;
	}
}
