// aurora_sums.h: THE AURORA OVER A WORLD WITH A MAGNETIC FIELD (written 2026-12-14 for the AvP port, a proof). shaders/lightSkyAurora.psh
// draws it on the sky; sun_light.cpp (DrawTheAurora) works out its numbers each frame. Asked for 2026-12-14, in his words: "this was not
// supposed to be "pulsar" specifically it was supposed to be a magnetic shield, I was going to ask you for a shader with an electrical
// atmosphere effect throwing aurora borealist", and of the pictures made for it: "I liked the auroras". What the sums below make of that is
// OURS (the lead's reading and ours, agreed by the lead 2026-12-14), and each part says so where it is written.
//
// WHAT AN AURORA IS (real): charged bits from the star, led down the world's magnetic field to the air round its two magnetic poles, make
// the thin air glow there, 100 to 300 km up. Seen from above, a ring round each pole, the oval; from the ground under it, curtains of
// light that hang along the field, moving slowly. Each gas glows its own colours at its own height: on Earth, oxygen green (557.7 nm) in
// the middle, oxygen red (630 nm) on top, and nitrogen violet-blue and pink at the lower edge.
//
// THE PIECES (the lead's order): the calm ovals of a world with a field, by night, near its poles; the surge under a pulsar's sweeping
// beam, over the whole sky of a shielded world (THE SURGE, below); the rings seen from space come after them.

#pragma once

#include "eclipse_sums.h"   // EclipseSums::StarsShownFor, StarsFullDecades: the night sky's one sum, which the aurora follows (ShownFor)
#include "sun_light.h"      // SunSums::kAirs: the aurora's table has one line for each air, in the airs' own order

namespace AuroraSums
{
	// WHICH WORLDS HAVE AN AURORA: those whose record says a magnetic field (star_system.h, layout 5, set world by world in the level editor,
	// asked 2026-12-14: "We need to turn on "magnetic field" on planets and moons ... and magnetic field strenght"), with an air to glow in: its
	// air must be said (airKind 1 to kAirs; 0 is VACUUM in the level editor, no air). A body starts with a field when it spins and has an air
	// (StarSystem::FieldWhenNotSaid), as every such body had one before the record said it. Its magnetic poles are its spin's poles (Earth's
	// are about 10 degrees off; ours sit on them, so the north on the map is the way to the field's pole too)
	inline bool HasField(int field, int airKind)
	{
		return field != 0 && airKind >= 1 && airKind <= SunSums::kAirs;
	}

	// WHERE THE OVAL IS (Earth's, real in kind, the numbers ours, picked for the look): a ring round each pole, kOvalMidnight degrees from
	// it on the night side and kOvalNoon on the day side (Earth's is near 67 degrees of magnetic latitude at midnight and 77 at noon), its
	// light falling to a third at kOvalHalfWide degrees each side. Seen from the ground the light lives on a shell round the world: its
	// lower edge kFringeKm up, its middle kMiddleKm, its top kTopKm (Earth's: about 100, 110 to 200, and 200 to 300 km). So standing about
	// 67 degrees from the equator the oval is overhead; nearer the equator it is lower on the sky toward the pole, and at the equator it is
	// under the horizon: none shows
	float const kOvalMidnight = 23.0f;
	float const kOvalNoon = 13.0f;
	float const kOvalHalfWide = 3.0f;
	float const kFringeKm = 100.0f;
	float const kMiddleKm = 150.0f;
	float const kTopKm = 250.0f;

	// HOW THE FIELD'S STRENGTH MOVES THE OVAL (real in kind; the sum and its limit ours, 2026-12-14). A stronger field holds the star's wind off
	// farther, so the field lines that lead it down reach the ground nearer the poles. Along a magnet's field (a dipole) the line from L of
	// the world's radii out over its equator meets the ground where sin^2(its angle from the pole) = 1 / L, and how far the field holds the
	// wind off goes as its strength to the 1/3; so the sine of the oval's angle from the pole goes as the strength to the -1/6. Earth's
	// field (100 hundredths) keeps the ovals' numbers above; a tenth of it takes the midnight oval from 23 to about 35 degrees, ten times it
	// to about 15. Never past kOvalMost degrees from the pole; a strength of 0 or less counts as 1
	float const kOvalMost = 60.0f;

	inline float OvalFromPole(float earthDegrees, int strengthHundredths)
	{
		float const degree = 3.14159265f / 180.0f;
		float const share = (float)((strengthHundredths > 0) ? strengthHundredths : 1) / 100.0f;
		float const sine = sinf(earthDegrees * degree) * powf(share, -1.0f / 6.0f);
		float const most = sinf(kOvalMost * degree);

		return asinf((sine < most) ? sine : most) / degree;
	}

	// HOW STRONG A CALM AURORA IS (ours, picked for the look): kCalm, 0 to 1, is how strong it counts in ShownFor (below), and kCalmBright how
	// bright it is drawn at its brightest, its colours times this. A calm one on Earth is about as bright as the Milky Way; a strong one
	// lights the snow
	float const kCalm = 0.35f;
	float const kCalmBright = 0.35f;

	// HOW MUCH OF THE AURORA SHOWS, 0 to 1, for the light left in the sky (the dusk's light times the stars' light that covers leave, the
	// light the night sky's stars read: 1 for the full day). Ours, agreed by the lead 2026-12-14: the same sum as the stars
	// (EclipseSums::StarsShownFor), as the inverse of that light, but a stronger aurora is brighter than the faint stars, so it needs less of
	// the light gone: a calm one (strength 0) is all out where all the stars are, and every whole strength (1) takes kEarlierDecades off the
	// decades the dusk must lose first, never under kFewestDecades. None by day, ever. It is IN the air, so the air doesn't dim it, as it
	// dims the stars behind it (SunLight_StarsThroughTheAir). A strength that is not a number counts as 0
	float const kEarlierDecades = 1.0f;
	float const kFewestDecades = 0.25f;

	inline double ShownFor(double light, double strength)
	{
		double const held = (strength > 0.0) ? ((strength < 1.0) ? strength : 1.0) : 0.0;
		double const decades = EclipseSums::StarsFullDecades() - (double)kEarlierDecades * held;

		return EclipseSums::StarsShownFor(light, (decades > (double)kFewestDecades) ? decades : (double)kFewestDecades);
	}

	// THE SURGE UNDER A PULSAR'S BEAM (added 2026-12-14, a proof; the lead's step (a), from the picture he liked: "I expected something like
	// this from the ground on a violent fast pulsar yes"). A pulsar's beams sweep this world as directly as SunSums::BeamDirectness says (its
	// lean), and each sweep is a flash (SunSums::PulsarAirFlash, 1 at its top, 0 between two). How strong the surge is, 0 to 1, is that
	// directness times how fast the pulsar turns (its turns a minute over SunSums::kMostPulsarTurns, never under kSlowestSpin while it turns at
	// all): ours, agreed by the lead 2026-12-14, "violent fast" read as a fast pulsar aimed straight at the world. Then (all ours, picked for
	// the look, agreed by the lead that day):
	//   - ON A SHIELDED WORLD (its air the PULSAR shield, the planetary array, in his words "it's not a shielded dome it's a planetary array"):
	//     the ovals spread from the poles until, at full strength, they fill the whole sky (their middle kShieldMoves degrees farther from the
	//     pole, their light reaching kShieldWidens degrees farther each side); they are kShieldBright times brighter at full strength, more at
	//     each flash; the shield's threads (THE SHIELD'S THREADS, below) grow brighter and more of the sky has them; and the curtains drift
	//     faster.
	//   - ON ANY OTHER WORLD WITH A FIELD: the ovals only, brighter at each flash and down to about 50 degrees from the equator at full
	//     strength (kOtherMoves): the whole sky stays the shield's mark.
	//   - Away from the poles with the beam missing: nothing but the calm ovals, which are under the horizon there (his words: "if the pulsar
	//     is not aimed at the planet/close to its rays you just see the beacon spinning on a stary sky").
	float const kSlowestSpin = 0.25f;
	float const kShieldMoves = 22.0f;
	float const kShieldWidens = 40.0f;
	float const kShieldBright = 3.0f;
	float const kOtherMoves = 17.0f;
	float const kOtherWidens = 3.0f;
	float const kOtherBright = 1.5f;
	float const kFlashShare = 0.65f;   // how much of the surge's extra light comes and goes with each flash; the rest stays between flashes

	// THE SHIELD'S THREADS (added 2026-12-14, a proof; asked for that day, relayed by the lead: "Like what shows on the sky when the pulsar
	// is not directly at us, it still emits readiation we're shielding from even if not directly facing us", and of a ridged multifractal
	// picture "I thought about soemthing muh much sparser/thin to look like electrical lighting between more and less ionized micropockets
	// of the atmosphere/shield"). Ours, picked for the look, to show him: a world whose air is the PULSAR shield always has thin, sparse,
	// crawling threads of light over its whole sky, day side and night side, whether the beam hits or not, as the pulsar always radiates.
	// They show as much as the night lets them (ShownFor, as the ovals). The beam's surge makes the same threads brighter (kThreadsSurge
	// times more at full strength, more at each flash), a little thicker, flickering more, and over more of the sky.
	//   kThreadsCalm: how bright the calm threads are drawn, their colour times this
	//   kThreadsThin: how thin: the share of a ridge's top that lights (lightSkyAurora.psh, THE SHIELD'S THREADS); about a kilometre wide
	//   kThreadsFrom: the lit pockets: only where a slow noise, 0 to 1, is above this, so most of the sky is dark between them
	//   kThreadsFlicker: how much a pocket's light comes and goes, 0 to 1 (2 times a second; the flash of the beam rides on top)
	float const kThreadsCalm = 0.3f;
	float const kThreadsSurge = 3.0f;
	float const kThreadsThin = 0.015f;
	float const kThreadsThinSurge = 0.03f;
	float const kThreadsFrom = 0.6f;
	float const kThreadsFromSurge = 0.3f;
	float const kThreadsFlicker = 0.25f;
	float const kThreadsFlickerSurge = 0.3f;

	struct Surge
	{
		float strength;      // 0 to 1: directness times spin
		float midnight;      // the oval's middle from the pole on the night side, in degrees
		float noon;          // and on the day side
		float halfWide;      // how far its light reaches each side, in degrees (to a third)
		float bright;        // how bright it is drawn at its brightest, its colours times this
		float threads;       // how bright the shield's threads are drawn, their colour times this (0 on a world with no shield)
		float threadsThin;   // how thin they are: the share of the top of a ridge that lights, 0 to 1 (THE SHIELD'S THREADS)
		float threadsFrom;   // where the lit pockets begin: the pockets' noise, 0 to 1, lights above this (lower: more of the sky)
		float threadsFlicker;// how much each pocket's light flickers, 0 to 1
		int faster;          // how many times faster the curtains drift, a whole number (so the clock's round still joins up)
		float shownStrength; // how strong it counts for ShownFor: a surge shows earlier in the dusk than a calm one
	};

	// The surge for a world: shielded when its air is the pulsar's shield; directness and flash as SunSums::BeamDirectness and
	// PulsarAirFlash give them; turnsAMinute the pulsar's (0 for none). Every number that is not a number, or out of its range, counts as none
	inline Surge SurgeFor(bool shielded, float directness, int turnsAMinute, float flash)
	{
		float const held = (directness > 0.0f) ? ((directness < 1.0f) ? directness : 1.0f) : 0.0f;
		float const flashHeld = (flash > 0.0f) ? ((flash < 1.0f) ? flash : 1.0f) : 0.0f;
		float const turns = (turnsAMinute > 0) ? (float)((turnsAMinute < SunSums::kMostPulsarTurns) ? turnsAMinute : SunSums::kMostPulsarTurns) : 0.0f;
		float const share = turns / (float)SunSums::kMostPulsarTurns;
		float const spin = (turns > 0.0f) ? ((share > kSlowestSpin) ? share : kSlowestSpin) : 0.0f;
		float const strength = held * spin;
		float const pulse = (1.0f - kFlashShare) + kFlashShare * flashHeld;
		Surge surge;

		surge.strength = strength;
		surge.midnight = kOvalMidnight + strength * (shielded ? kShieldMoves : kOtherMoves);
		surge.noon = kOvalNoon + strength * (shielded ? kShieldMoves : kOtherMoves);
		surge.halfWide = kOvalHalfWide + strength * (shielded ? kShieldWidens : kOtherWidens);
		surge.bright = kCalmBright * (1.0f + (shielded ? kShieldBright : kOtherBright) * strength * pulse);
		surge.threads = shielded ? kThreadsCalm * (1.0f + kThreadsSurge * strength * pulse) : 0.0f;
		surge.threadsThin = kThreadsThin + kThreadsThinSurge * strength;
		surge.threadsFrom = kThreadsFrom - kThreadsFromSurge * strength;
		surge.threadsFlicker = kThreadsFlicker + kThreadsFlickerSurge * strength;
		surge.faster = 1 + (int)(3.0f * strength + 0.5f);
		surge.shownStrength = kCalm + (1.0f - kCalm) * strength;
		return surge;
	}

	// EACH AIR'S AURORA: the colours of its top, its middle and its lower edge, 0 to 255 each, and how bright it is against Earth's (1).
	// Agreed with the lead 2026-12-14 ("each air in the table gets its aurora colours (top / middle / lower fringe)", his yes to the lead's
	// question). The lines each is made from are FROM MEMORY, UNCHECKED, except where a source is named: check them against the NIST Atomic
	// Spectra Database before calling one real. The colours are picked for the look from those lines.
	//   - EARTH, O-AIRGLOW, ICE: oxygen red 630 nm on top, oxygen green 557.7 in the middle, nitrogen's violet-blue (391.4, 427.8) and pink
	//     at the lower edge. ICE is Earth's air with ice crystals in it, so it has Earth's aurora, its top a little paler; the crystals' ring
	//     is the sky's own.
	//   - DUST: Mars, whose air is thin and dusty. Checked by the lead 2026-12-14: Science Advances 11, eads1563 (2025), Knutsen et al.,
	//     "Detection of visible-wavelength aurora on Mars": the Perseverance rover saw it on 18 March 2024, green oxygen 557.7 nm, faint
	//     (about 100 rayleighs; Earth's bright ones are thousands or more), nearly even over the whole sky, with the red 630 nm about 20 times
	//     fainter. Here: green in the middle, dulled warm by the dust, at half Earth's brightness. Its whole-sky glow is for a later piece.
	//   - METHANE: methane breaks into hydrogen high up, and hydrogen glows: red at 656.3 nm (H-alpha) on top, pink (656.3 with the blue
	//     486.1) in the middle, the blue 486.1 at the edge. The giant planets' aurorae are hydrogen's. H-ALPHA has the same.
	//   - PULSAR: the pulsar's shield, the air of a planetary array (his words: "it's not a shielded dome it's a planetary array"): green in
	//     the middle and violet on top, with a white-violet edge, as in the picture of it he liked; picked for the look, no real lines.
	//   - THE LATTICE METALS, by the colour each burns with in a flame: SODIUM yellow-orange 589; LITHIUM crimson 670.8 with orange 610.4;
	//     POTASSIUM deep red 766 and 769 with violet 404.4, lilac together (K-ALUM-CR the same); STRONTIUM red 640 to 680 with orange 606;
	//     BARIUM green 553.5 for the atoms and violet 455.4 and 493.4 for its charged atoms, which follow the field (said to be how clouds of
	//     barium let out high up look); COPPER blue-green 510 to 521, its chloride blue; CAESIUM blue 455.5 and 459.3; INDIUM indigo 451.1 and
	//     violet 410.2; CALCIUM orange-red 622 (from CaOH) with violet 422.7.
	//   - THE NOBLE GASES, by the colour each glows in a lamp: NEON red-orange 585 to 640; ARGON lavender, blue lines in the 420s; HELIUM
	//     peach, yellow 587.6 with red 667.8, blue 447.1 and 501.6 at the edge.
	//   - THE GLOW POWDERS AND THE REST, by the light written in the air's own line of the airs' table (sun_light.h): CE-YAG yellow 530 to 560
	//     with the blue 450 it is lit by in white lamps; SRAL-EU green 520; RUBY deep red 694.3; LN-MOF red 612 and green 545; ZNS-PHOSPHOR
	//     green 530, blue 450 with silver; CSI-HFO2 550; INGAN-ITO blue 450; N2-AURORA violet-blue 391.4 and 427.8 with its pink edge; C2-SWAN
	//     516.5, 473.7 and 563.6; CHLOROPHYLL its red glow near 685; the others (CDSE-QDOT, HAN-PURPLE, C60-FULLERENE, TIO2-ZNO, ALO-TRAIL,
	//     S2-FLAME, BORATE) their sky's own colour, lighter and darker, picked for the look.
	struct Look
	{
		const char *air;          // the air it is for, as sun_light.h's table names it
		int top[3];               // the colour of its top, 0 to 255
		int middle[3];            // of its middle
		int fringe[3];            // of its lower edge
		float strength;           // how bright, against Earth's 1
	};

	// The look for an air, by its number in the airs' table (SunSums::AirOf); any other number is Earth's
	inline const Look &LookOf(int which)
	{
		static const Look looks[SunSums::kAirs] =
		{
			{ "EARTH",         { 255,  64,  48 }, {  80, 255, 128 }, { 200,  96, 224 }, 1.0f },
			{ "DUST",          { 200,  90,  50 }, { 120, 200,  90 }, { 200, 140,  80 }, 0.5f },
			{ "ICE",           { 255, 100,  88 }, {  80, 255, 128 }, { 200,  96, 224 }, 1.0f },
			{ "METHANE",       { 200,  30,  60 }, { 255,  90, 160 }, {  80, 180, 255 }, 1.0f },
			{ "SODIUM",        { 255, 160,  32 }, { 216, 240,  64 }, { 255, 112,  48 }, 1.0f },
			{ "POTASSIUM",     { 192,  48,  80 }, { 200, 144, 255 }, { 112,  64, 255 }, 1.0f },
			{ "BARIUM",        { 112,  96, 255 }, { 144, 255,  80 }, { 200, 255, 112 }, 1.0f },
			{ "LITHIUM",       { 224,  24,  64 }, { 255,  96,  64 }, { 192,  40, 144 }, 1.0f },
			{ "PLANETARY SHIELD", { 160,  96, 255 }, {  80, 255, 144 }, { 224, 208, 255 }, 1.0f },
			{ "COPPER",        {  64, 200, 255 }, {  64, 255, 176 }, {  64, 112, 255 }, 1.0f },
			{ "HELIUM",        { 255, 160, 110 }, { 255, 210, 120 }, { 180, 200, 255 }, 1.0f },
			{ "NEON",          { 255,  60,  30 }, { 255, 120,  40 }, { 255, 170,  60 }, 1.0f },
			{ "ARGON",         { 200, 120, 255 }, { 190, 150, 255 }, { 140, 110, 255 }, 1.0f },
			{ "STRONTIUM",     { 255,  40,  40 }, { 255, 106,  48 }, { 192,  40,  88 }, 1.0f },
			{ "CAESIUM",       {  88, 112, 255 }, { 128, 152, 255 }, { 160,  88, 255 }, 1.0f },
			{ "INDIUM",        {  80,  56, 255 }, { 108, 100, 255 }, { 160,  80, 255 }, 1.0f },
			{ "CALCIUM",       { 255, 100,  40 }, { 255, 160,  64 }, { 152,  64, 255 }, 1.0f },
			{ "CE-YAG",        { 230, 255,  90 }, { 255, 235,  80 }, {  90, 120, 255 }, 1.0f },
			{ "SRAL-EU",       {  90, 255, 140 }, { 120, 255, 100 }, {  60, 220, 180 }, 1.0f },
			{ "RUBY",          { 200,  20,  40 }, { 255,  40,  60 }, { 160,  30,  80 }, 1.0f },
			{ "CDSE-QDOT",     { 255, 120,  60 }, { 200, 255,  80 }, {  80, 200, 255 }, 1.0f },
			{ "HAN-PURPLE",    { 160,  60, 220 }, { 140,  90, 255 }, { 100,  60, 200 }, 1.0f },
			{ "CHLOROPHYLL",   { 180,  20,  40 }, { 230,  40,  50 }, { 120, 220,  90 }, 1.0f },
			{ "C60-FULLERENE", { 200,  60, 180 }, { 240, 110, 220 }, { 150,  80, 230 }, 1.0f },
			{ "TIO2-ZNO",      { 220, 230, 255 }, { 160, 255, 170 }, { 150, 120, 255 }, 1.0f },
			{ "LN-MOF",        { 255,  60,  40 }, { 110, 255,  90 }, { 255, 120,  80 }, 1.0f },
			{ "ZNS-PHOSPHOR",  {  90, 255, 120 }, { 110, 255,  90 }, {  80, 120, 255 }, 1.0f },
			{ "CSI-HFO2",      { 200, 255, 120 }, { 210, 255, 110 }, { 140, 220, 255 }, 1.0f },
			{ "INGAN-ITO",     {  80, 100, 255 }, {  90, 130, 255 }, { 120,  80, 255 }, 1.0f },
			{ "O-AIRGLOW",     { 255,  64,  48 }, {  80, 255, 128 }, { 200,  96, 224 }, 1.0f },
			{ "N2-AURORA",     { 120, 100, 255 }, { 140, 110, 255 }, { 255, 100, 180 }, 1.0f },
			{ "H-ALPHA",       { 200,  30,  60 }, { 255,  90, 160 }, {  80, 180, 255 }, 1.0f },
			{ "C2-SWAN",       {  80, 140, 255 }, {  80, 255, 140 }, { 200, 255,  90 }, 1.0f },
			{ "ALO-TRAIL",     {  80, 220, 255 }, {  90, 255, 200 }, {  60, 160, 255 }, 1.0f },
			{ "S2-FLAME",      {  70, 110, 255 }, {  90, 150, 255 }, { 150,  90, 255 }, 1.0f },
			{ "BORATE",        { 150, 255,  90 }, { 120, 255,  80 }, { 200, 255, 140 }, 1.0f },
			{ "K-ALUM-CR",     { 192,  48,  80 }, { 200, 144, 255 }, { 112,  64, 255 }, 1.0f },
		};

		return looks[(which < 0 || which >= SunSums::kAirs) ? 0 : which];
	}
}
