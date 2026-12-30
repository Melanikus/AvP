// See device_reset_hooks.h. Written 2026-11-23 for the AvP port.
//
// A fixed list of at most kMostDeviceResetHooks owners and their hooks, in the order they were added. While DeviceReset_ReleaseAll walks it, nothing may
// be added to it (a hook that tries is refused), so the walk always sees the list it began with, and every hook is called exactly once.

#include "device_reset_hooks.h"

// The hooks added so far, and whether they are being called
namespace
{
	// One hook: whose it is and what lets its card-only things go
	struct Hook
	{
		void *owner;
		DeviceResetRelease release;
	};

	// The hooks in the order added
	Hook hooks[kMostDeviceResetHooks];
	// How many hooks are held
	size_t held = 0;
	bool calling = false;   // DeviceReset_ReleaseAll is walking the list
	long askedAt = 0;       // the frame a loss was asked for (0: none), and the frames counted so far
	long framesCounted = 0;
}

// Adds a hook for an owner. Refused (false) for no owner or no hook, an owner added already, a full list, or while the hooks are being called.
bool DeviceReset_Add(void *owner, DeviceResetRelease release)
{
	if (owner == nullptr || release == nullptr || calling || held >= kMostDeviceResetHooks)
	{
		return false;
	}

	for (size_t i = 0; i < held; i++)
	{
		if (hooks[i].owner == owner)
		{
			return false;
		}
	}

	hooks[held].owner = owner;
	hooks[held].release = release;
	held++;
	return true;
}

// Calls every hook once, last added first; nothing may be added while it walks
void DeviceReset_ReleaseAll()
{
	calling = true;

	for (size_t i = held; i > 0; i--)
	{
		hooks[i - 1].release(hooks[i - 1].owner);
	}

	calling = false;
}

// The frame a loss is asked for, read from the launch word
bool DeviceReset_AskAt(const char *text)
{
	long frame = 0;
	int figures = 0;

	for (; text && *text >= '0' && *text <= '9' && figures < 8; text++, figures++)
	{
		frame = frame * 10 + (*text - '0');
	}

	// (a word ends at the line's end or at a space)
	if (!text || figures == 0 || (*text != '\0' && *text != ' ') || frame < 1 || frame > 1000000)
	{
		return false;
	}

	askedAt = frame;
	framesCounted = 0;
	return true;
}

// One frame more: whether it is the one asked for
bool DeviceReset_AskedNow()
{
	if (askedAt == 0 || framesCounted >= askedAt)
	{
		return false;
	}

	return ++framesCounted == askedAt;
}
