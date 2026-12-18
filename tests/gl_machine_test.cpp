// The test of tests/gl_machine/gl_machine.h: when a test of the Windows OpenGL window says "NOT RUN: this machine has no OpenGL 3" and when it does not. Written 2026-12-18 for the AvP port.
//
// WHAT IT PROVES. The three tests that draw into the game's OpenGL context (gl_picture_test, render_gl_textures_test, gl_readback_test) end with that one line, and without failing,
// only on a machine whose own OpenGL says it is below 3.0 AFTER the game's context request was refused. This reads the decision on its own, with the machine's answer made up:
// a version text below 3.0 takes the way out; 3.0 or more, a text that cannot be read, no answer at all and every other case do not (the test then fails, as it did).
// The knob that shows the way on a machine that has OpenGL 3 (AVP_GL_TEST_PRETEND_VERSION) is read here too. Nothing here needs a window or a context.
#include <stdlib.h>
#include <string>

#include "gl_machine.h"

static int checksRun = 0;
static int checksFailed = 0;

static void Check(bool passed, const std::string &what)
{
	checksRun++;
	printf("  %s  %s\n", passed ? "ok    " : "FAILED", what.c_str());

	if (!passed)
	{
		checksFailed++;
	}
}

int main()
{
	printf("When a test of the Windows OpenGL window is NOT RUN\n");

	// the first number of a version text
	Check(gl_machine::MajorOf("1.1.0") == 1 && gl_machine::MajorOf("3.3.0 NVIDIA 551.23") == 3 && gl_machine::MajorOf("4.6 (Core Profile) Mesa 25.2.8") == 4 && gl_machine::MajorOf("2.1 Mesa") == 2,
	      "the first number of a version text is read");
	Check(gl_machine::MajorOf("") == -1 && gl_machine::MajorOf("garbage") == -1 && gl_machine::MajorOf("1") == -1 && gl_machine::MajorOf("1.") == -1 && gl_machine::MajorOf(".5") == -1 &&
	      gl_machine::MajorOf("-1.2") == -1 && gl_machine::MajorOf("OpenGL ES 2.0") == -1 && gl_machine::MajorOf("100.1") == -1,
	      "a text that is not a number, a dot and a number at its start gives -1, and so does a first number past 99");

	// below 3.0, and nothing else
	for (char const *below : { "1.1.0", "1.1", "1.5.0 Mesa", "2.0", "2.1 Mesa 7.0", "1.4.0 Microsoft Corporation" })
	{
		Check(gl_machine::VersionIsBelow3(below), std::string("below 3.0 takes the way out: ") + below);
	}

	for (char const *notBelow : { "3.0", "3.0 Mesa 20", "3.3.0 NVIDIA 551.23", "4.5.0", "4.6 (Core Profile) Mesa 25.2.8", "", "garbage", "1", "OpenGL ES 2.0", "-1.2", "100.1", ".5" })
	{
		Check(!gl_machine::VersionIsBelow3(notBelow), std::string("anything else does not (it fails closed): \"") + notBelow + "\"");
	}

	// the decision, with the machine's answer made up
	{
		std::string words;
		auto answers = [](char const *version, char const *said) { return [version, said](HWND, std::string *v, std::string *w) { *v = version; *w = said; return true; }; };

		Check(gl_machine::MachineHasNoOpenGL3(NULL, &words, answers("1.1.0", "Microsoft Corporation / GDI Generic / 1.1.0")) && words == "Microsoft Corporation / GDI Generic / 1.1.0",
		      "a machine that says 1.1.0 has no OpenGL 3, and its words are kept");
		Check(!gl_machine::MachineHasNoOpenGL3(NULL, &words, answers("3.3.0 NVIDIA", "NVIDIA / card / 3.3.0 NVIDIA")), "a machine that says 3.3 has OpenGL 3: a refusal there still fails the test");
		Check(!gl_machine::MachineHasNoOpenGL3(NULL, &words, answers("4.5.0", "x / y / 4.5.0")), "and one that says 4.5");
		Check(!gl_machine::MachineHasNoOpenGL3(NULL, &words, answers("", "x / y / ")), "a version text that is empty is not a reason not to run");
		Check(!gl_machine::MachineHasNoOpenGL3(NULL, &words, answers("not a version", "x / y / not a version")), "nor one that cannot be read");
		Check(!gl_machine::MachineHasNoOpenGL3(NULL, &words, [](HWND, std::string *, std::string *) { return false; }), "nor no answer at all: nothing to ask the machine is a failure");
	}

	// the words
	Check(gl_machine::NotRunLine("Microsoft Corporation / GDI Generic / 1.1.0") == "NOT RUN: this machine has no OpenGL 3 (Microsoft Corporation / GDI Generic / 1.1.0)", "the line is one fixed form");
	Check(gl_machine::Plain("a\tb\x01" "c\xff") == "a?b?c?" && gl_machine::Plain("") == "not said" && gl_machine::Plain(NULL) == "not said" && gl_machine::Plain(std::string(300, 'x').c_str()).size() == 100,
	      "what a driver says is kept to plain characters, to 100 of them, and 'not said' for nothing");

	// the knob
	_putenv_s("AVP_GL_TEST_PRETEND_VERSION", "");
	Check(gl_machine::Pretend().empty(), "with the knob unset there is no pretending");
	_putenv_s("AVP_GL_TEST_PRETEND_VERSION", "1.1.0");
	{
		std::string words;

		Check(gl_machine::Pretend() == "1.1.0" && gl_machine::MachineHasNoOpenGL3(NULL, &words) && words == "stand-in / stand-in / 1.1.0", "with the knob at 1.1.0 the machine says 1.1.0: the way out is taken");
	}
	_putenv_s("AVP_GL_TEST_PRETEND_VERSION", "4.5.0");
	{
		std::string words;

		Check(!gl_machine::MachineHasNoOpenGL3(NULL, &words), "with the knob at 4.5.0 it is a refusal on a machine that says it has more: it is not taken");
	}
	_putenv_s("AVP_GL_TEST_PRETEND_VERSION", "");

	// what a test ends with: the knob never turns a gate green
	Check(gl_machine::ExitCode(0) == 0 && gl_machine::ExitCode(1) == 1 && gl_machine::ExitCode(7) == 1, "with the knob unset a test ends 0 when no check failed, and 1 when one did");
	_putenv_s("AVP_GL_TEST_PRETEND_VERSION", "1.1.0");
	Check(gl_machine::ExitCode(0) == 1 && gl_machine::ExitCode(1) == 1, "with the knob set it ends 1 whatever happened: the knob can never turn a gate green");
	_putenv_s("AVP_GL_TEST_PRETEND_VERSION", "");
	Check(gl_machine::ExitCode(0) == 0, "and unset again, 0 again");

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
