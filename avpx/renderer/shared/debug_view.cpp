// debug_view.cpp: see debug_view.h. Written 2026-11-20 for the AvP port.

#include "debug_view.h"

// Whether the NORMAL LINES view was asked for
static bool normalsAsked = false;
// Whether the wireframe view was asked for
static bool wireframeAsked = false;
// Whether the normal-colours view was asked for
static bool normalColoursAsked = false;

// Keeps which debug views the run asked for, before any level
void DebugView_Set(bool normals, bool normalColours, bool wireframe)
{
	normalsAsked = normals;
	normalColoursAsked = normalColours;
	wireframeAsked = wireframe;
}

// True when the normal-colours view was asked for
bool DebugView_NormalColours()
{
	return normalColoursAsked;
}

// The three views' state as the words the log line holds
std::string DebugView_Words()
{
	return std::string("view normals=") + (normalsAsked ? "on" : "off") + " normalcolours=" + (normalColoursAsked ? "on" : "off") + " wireframe=" + (wireframeAsked ? "on" : "off");
}
