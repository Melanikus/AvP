// star_globe.h: THE STARS AND THE GAS CLOUDS ROUND A STAR SYSTEM, a globe round the eye seen from inside (shaders/starGlobe.psh says how its
// stars and clouds are made). Written 2026-12-08 for the AvP port.
//
// Drawn today by the level editor's Sky Map behind its little model of the system (editor_sky_map.h). Nothing here is the editor's own:
// it reads only the game's view (kshape.cpp ViewMatrix), its projection and the system's number, so a level set in space (a ship's map) can
// draw the same globe as its backdrop, with the same number and the same look. That is a later card; the game does not draw it yet.
#pragma once

struct IDirect3DDevice9;

// The globe, round the eye, over whatever was drawn before, with no depth: everything drawn after it is in front of it. seed: the system's
// own number (the editor makes it from the system's name), so each system has its own stars and clouds, the same every frame and every
// run. Its shader, its picture of the star kinds' colours and its noise volume are made on its first drawing. Every setting it changes on
// the card is put back. False when it couldn't be drawn (its shader couldn't be made, said once in the log, or its pictures couldn't be)
bool StarGlobe_Draw(IDirect3DDevice9 *device, unsigned int seed);

// Called when the card's shaders go (with the effect system, before the device): its shader is forgotten and its pictures let go; all are
// made again on its next drawing
void StarGlobe_LetGo();
