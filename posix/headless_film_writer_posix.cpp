// No film: the headless Linux run's stand-in for 3dc/avp/hudson_video_writer.cpp, which writes a film through Windows' Media Foundation. Written
// 2026-12-15 for the AvP port (proof of concept).
//
// A run with no screen has no frame to read, so it never films. This file says so in every answer: a film is never started, no picture is wanted, none
// is taken, and what the first caller said about stopping (the word and the reason, as the Windows writer keeps them) is what the facts hold. Nothing
// here pretends a film was written. When a film writer for Linux is built, this file goes.

#include "hudson_video_writer.h"

#include <mutex>
#include <stdio.h>
#include <string.h>

namespace
{
	std::mutex lock;
	char stopped[16] = { 0 };
	char why[256] = { 0 };
}

bool HudsonVideoWriter_Start(const char *, int, int, int, long long)
{
	return false;
}

bool HudsonVideoWriter_WantsPictureFor(double)
{
	return false;
}

void HudsonVideoWriter_Add(const uint8_t *, int, double)
{
}

// Like the Windows writer's, the first reason is the one kept
void HudsonVideoWriter_StopBecause(const char *word, const char *reason)
{
	std::lock_guard<std::mutex> hold(lock);

	if (stopped[0] == 0)
	{
		snprintf(stopped, sizeof(stopped), "%s", word);
		snprintf(why, sizeof(why), "%s", reason);
	}
}

void HudsonVideoWriter_Finish(unsigned long)
{
}

void HudsonVideoWriter_GetFacts(HudsonVideoFacts *facts)
{
	memset(facts, 0, sizeof(*facts));

	std::lock_guard<std::mutex> hold(lock);

	memcpy(facts->stopped, stopped, sizeof(facts->stopped));
	memcpy(facts->why, why, sizeof(facts->why));
}
