// The test for avpx/game/weather-water/sky_ring.h: the launch word that asks for a planet's ring, the ring's bounds for the scissor, its materials, the bands
// drawn from a ring as it is tuned, and the numbers its shader reads. Written 2026-12-30 for the AvP port.
//
// WHY: the word is typed, so it is outside input: only four numbers in their ranges may draw a ring. The bounds choose which part of the screen the ring's
// two passes cover, so a bound too small would cut the ring. The bands go to the card as one block of numbers, and the two shaders (Direct3D 9's and
// OpenGL's) must read it at the places the header writes it.
//
// Tried:
// - THE WORD: right ones, each edge of each range, and what is not right: a number missing, a sign, a comma for the point, too many figures, more after it.
//   A refused word leaves what it was given as it was.
// - THE BOUNDS: numbers that are not numbers and radii out of range give none; a good one is as wide as the outer edge, round the planet's middle.
// - THE MATERIALS: each a ring the record's reader finds nothing wrong with, with a gap, its id its own and known again.
// - THE BANDS DRAWN: as the material has them, bit for bit, when nothing is tuned; for every material (and tables made to be hard) with 1 to 8 bands and gaps
//   from 0 to 400 percent: the bands asked for, in order, each start past the one before it and all inside the ring.
// - HOSTILE RINGS, all the way: a level's record with a ring whose numbers are changed at random, to the ends of their ranges, just past them and to
//   anything, 200,000 times: left out whole, or read with every number in its range, its bands sound and every number for the card a real one.
// - THE NUMBERS: each at its place, the waves' places from 0 up to 1, the same each time, nothing past the end.
// - THE SHADERS, read from their source: the ring's numbers at the same registers in both, as many as the header has.
//
// tests/build.ps1 compiles this, and the program gives back a non-zero result if any check failed. It uses no graphics card and none of the game, only
// its source files, read as text.

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <fstream>
#include <limits>
#include <sstream>
#include <string>
#include <vector>

#include "sky_ring.h"

static int checksDone = 0;
static int checksFailed = 0;

static void Check(bool good, const std::string &what)
{
	checksDone++;
	printf("  %s  %s\n", good ? "ok" : "FAILED", what.c_str());

	if (!good)
	{
		checksFailed++;
	}
}

// A source file's whole text, or nothing when it is not there
static std::string FileText(const char *path)
{
	std::ifstream file(path, std::ios::binary);
	std::ostringstream text;

	text << file.rdbuf();
	return text.str();
}

static bool Has(const std::string &text, const char *what)
{
	return text.find(what) != std::string::npos;
}

static void Word()
{
	SkyRing::Ask ask;

	ask.look = 2;
	Check(SkyRing::Read("2,1.4,2.4,255", &ask) && ask.asked && ask.body == 2 && fabs(ask.inner - 1.4f) < 0.0001f && fabs(ask.outer - 2.4f) < 0.0001f && ask.density == 1.0f,
		"body, edges and density are read");
	Check(ask.look == 2, "the look, another word's, is left as it was");
	Check(SkyRing::Read("0,1.0001,20,0 -next", &ask) && ask.body == 0 && ask.density == 0.0f, "the ends of the ranges, and a space after the word, are taken");

	const char *const wrong[] = { "", "2", "2,1.4", "2,1.4,2.4", "2,1.4,2.4,", "2,1.4,2.4,256", "2,1,2.4,255", "2,2.4,1.4,255", "2,2.4,2.4,255", "2,1.4,20.1,255", "-1,1.4,2.4,255",
		"999999,1.4,2.4,255", "2,1.4,2.4,1.5", "2,1.4,2.4,255x", "2,1.4,2.4,255,1", "2, 1.4,2.4,255", "2,1.,2.4,255", "2,1.23456,2.4,255", "1234567,1.4,2.4,255", "2,nan,2.4,255" };

	for (const char *text : wrong)
	{
		SkyRing::Ask kept;

		Check(!SkyRing::Read(text, &kept) && !kept.asked && kept.body == -1 && kept.outer == 0.0f, std::string("refused, and nothing written: \"") + text + "\"");
	}

	std::string const past = std::to_string(StarSystem::kMostBodies) + ",1.4,2.4,255";

	Check(!SkyRing::Read(past.c_str(), &ask), "a body past the system's list is refused");
	Check(!SkyRing::Read(0, &ask) && !SkyRing::Read("2,1.4,2.4,255", 0), "no text, or nowhere to put it, is refused");
}

static void Bounds()
{
	float const nan = std::numeric_limits<float>::quiet_NaN();
	float way[4] = { 0.6f, 0.0f, 0.8f, 0.05f };
	float centre[3] = { 7.0f, 7.0f, 7.0f };
	float radius = 7.0f;

	Check(SkyRing::Bound(way, 2.4f, centre, &radius) && radius == 2.4f, "a planet's ring has a bound as wide as its outer edge");

	float const distance = sqrtf(1.0f + 1.0f / (way[3] * way[3]));

	Check(fabs(centre[0] - 0.6f * distance) < 0.001f && centre[1] == 0.0f && fabs(centre[2] - 0.8f * distance) < 0.001f, "round the planet's middle, where the shader puts it");

	float const bad[][4] = { { nan, 0, 1, 0.05f }, { 0, nan, 1, 0.05f }, { 0, 0, nan, 0.05f }, { 0, 0, 1, nan }, { 0, 0, 1, 0 }, { 0, 0, 1, -1 }, { 0, 0, 1, 1000 } };

	for (const float *numbers : bad)
	{
		float left[3] = { 7.0f, 7.0f, 7.0f };
		float leftRadius = 7.0f;

		Check(!SkyRing::Bound(numbers, 2.4f, left, &leftRadius) && left[0] == 7.0f && left[1] == 7.0f && left[2] == 7.0f && leftRadius == 7.0f, "numbers that are not right give no bound, and nothing is written");
	}

	Check(!SkyRing::Bound(way, 1.0f, centre, &radius) && !SkyRing::Bound(way, 20.5f, centre, &radius) && !SkyRing::Bound(way, nan, centre, &radius), "nor does an outer edge out of its range");
	Check(!SkyRing::Bound(0, 2.4f, centre, &radius) && !SkyRing::Bound(way, 2.4f, 0, &radius) && !SkyRing::Bound(way, 2.4f, centre, 0), "nor nothing to read or nowhere to write");
}

static void Materials()
{
	Check(SkyRing::kMaterials == 3, "three materials");

	for (int which = 0; which < SkyRing::kMaterials; which++)
	{
		StarSystem::Ring ring = SkyRing::MaterialRing(which);
		std::string const words = SkyRing::MaterialNumber(which).words;
		const char *const problem = StarSystem::RingProblem(StarSystem::kPlanet, ring);
		int bands = 0;

		for (int i = 0; i < ring.count; i++)
		{
			bands += ring.bands[i].gap ? 0 : 1;
		}

		Check(!problem, words + ": a ring the record takes" + (problem ? std::string(" (") + problem + ")" : std::string()));
		Check(bands == ring.shown && bands < ring.count, words + ": it shows its own number of bands, and has a gap");
		Check(SkyRing::MaterialOf(ring) == which, words + ": known again by its id");
		ring.material[0] = 'z';
		Check(SkyRing::MaterialOf(ring) == -1, words + ": another id is no material of ours");
	}

	Check(SkyRing::MaterialOf(SkyRing::MaterialRing(-1)) == 0 && SkyRing::MaterialOf(SkyRing::MaterialRing(1000000)) == 0, "a material that is not there is the first");
}

// Whether the bands drawn are sound: the first at 0, each start past the one before it even as the card's smaller numbers hold it, all inside the ring
static bool Sound(SkyRing::Drawn const &drawn)
{
	bool sound = drawn.count >= 1 && drawn.count <= SkyRing::kMostDrawn && drawn.bands[0].start == 0.0;

	for (int i = 0; sound && i < drawn.count; i++)
	{
		SkyRing::DrawnBand const &band = drawn.bands[i];

		sound = (float)band.start < 1.0f && (i == 0 || (float)band.start > (float)drawn.bands[i - 1].start) && band.density >= 0.0 && band.density <= 1.0
			&& band.red >= 0.0 && band.red <= 1.0 && band.green >= 0.0 && band.green <= 1.0 && band.blue >= 0.0 && band.blue <= 1.0;
	}

	return sound;
}

static void BandsDrawn()
{
	// the three materials, then tables made to be hard: one band alone; a gap at each end of a hair of a band; a last band one step wide; eight bands with a gap before each
	std::vector<StarSystem::Ring> rings;

	for (int which = 0; which < SkyRing::kMaterials; which++)
	{
		rings.push_back(SkyRing::MaterialRing(which));
	}

	StarSystem::Ring hard = SkyRing::MaterialRing(0);

	auto table = [&](std::vector<StarSystem::RingBand> const &bands)
	{
		hard.count = (int)bands.size();
		hard.shown = 0;

		for (int i = 0; i < StarSystem::kMostRingBands; i++)
		{
			hard.bands[i] = (i < hard.count) ? bands[(size_t)i] : StarSystem::RingBand{};
			hard.shown += (i < hard.count && !hard.bands[i].gap) ? 1 : 0;
		}

		rings.push_back(hard);
	};

	table({ { 0, 255, 0xFFFFFF, false } });
	table({ { 0, 5, 0x101010, true }, { 5000, 255, 0xFFFFFF, false }, { 5001, 5, 0x101010, true } });
	table({ { 0, 5, 0x101010, true }, { 9999, 255, 0xFFFFFF, false } });
	table({ { 0, 100, 0x404040, false }, { 9999, 255, 0xFFFFFF, false } });

	std::vector<StarSystem::RingBand> eight;

	for (int i = 0; i < 16; i++)
	{
		eight.push_back({ i * 600, (i % 2) ? 200 : 5, 0x202020 + i, i % 2 == 0 });
	}

	table(eight);

	for (size_t r = 0; r < rings.size(); r++)
	{
		StarSystem::Ring const own = rings[r];
		std::string const name = (r < (size_t)SkyRing::kMaterials) ? std::string(SkyRing::MaterialNumber((int)r).words) : "a hard table " + std::to_string(r - SkyRing::kMaterials + 1);
		SkyRing::Drawn const plain = SkyRing::DrawnFrom(own);
		bool same = plain.count == own.count;

		Check(StarSystem::RingProblem(StarSystem::kPlanet, own) == nullptr, name + ": a ring the record takes");

		for (int i = 0; same && i < own.count; i++)
		{
			same = plain.bands[i].start == (double)own.bands[i].start / 10000.0 && plain.bands[i].density == (double)own.bands[i].density / 255.0
				&& plain.bands[i].red == (double)((own.bands[i].colour >> 16) & 255) / 255.0;
		}

		Check(same, name + ": nothing tuned, it is drawn as its table stands");

		bool sound = true, asked = true, picked = true;
		std::vector<int> bands;   // the entries that are bands, in order

		for (int i = 0; i < own.count; i++)
		{
			if (!own.bands[i].gap)
			{
				bands.push_back(i);
			}
		}

		for (int shown = 1; shown <= StarSystem::kMostRingShown; shown++)
		{
			for (int wide : { 0, 1, 50, 99, 100, 101, 400 })
			{
				StarSystem::Ring ring = own;

				ring.shown = shown;
				ring.gapWidth = wide;

				// each band's place in the table told by its colour, a gap's by none
				for (int i = 0; i < ring.count; i++)
				{
					ring.bands[i].colour = ring.bands[i].gap ? 0 : i + 1;
				}

				SkyRing::Drawn const drawn = SkyRing::DrawnFrom(ring);
				int seen = 0;

				sound = sound && Sound(drawn);

				for (int i = 0; i < drawn.count; i++)
				{
					int const entry = (int)(drawn.bands[i].blue * 255.0 + 0.5) - 1;

					if (entry >= 0 && drawn.bands[i].density > 0.0)
					{
						int const want = bands[(size_t)((2 * seen + 1) * (int)bands.size() / (2 * shown))];

						picked = picked && entry == want;
						seen++;
					}
				}

				asked = asked && seen == shown;
			}
		}

		Check(sound, name + ": 1 to 8 bands, gaps from 0 to 400 percent: every start past the one before it, all inside the ring");
		Check(asked, name + ": as many bands as asked for");
		Check(picked, name + ": each the band the sum picks");
	}

	// wider gaps are wider, no gaps at 0, and the density and the colour
	StarSystem::Ring ring = SkyRing::MaterialRing(1);

	auto gapsOf = [](StarSystem::Ring const &of)
	{
		SkyRing::Drawn const drawn = SkyRing::DrawnFrom(of);
		double gaps = 0.0;

		for (int i = 0; i < drawn.count; i++)
		{
			gaps += (drawn.bands[i].density < 0.06) ? ((i + 1 < drawn.count) ? drawn.bands[i + 1].start : 1.0) - drawn.bands[i].start : 0.0;
		}

		return gaps;
	};

	double const plain = gapsOf(ring);

	ring.gapWidth = 50;
	Check(fabs(gapsOf(ring) - 0.5 * plain) < 1e-9, "gaps at 50 percent take half as much of the ring");
	ring.gapWidth = 400;
	Check(fabs(gapsOf(ring) - SkyRing::kMostGaps) < 1e-9, "at 400 percent they are held to their most");
	ring.gapWidth = 0;
	Check(gapsOf(ring) == 0.0 && SkyRing::DrawnFrom(ring).count == ring.shown, "at 0 there are none");

	// the most there can be: one band with a gap on each side, asked for 8 bands
	StarSystem::Ring full = rings[SkyRing::kMaterials + 1];
	float const axis[3] = { 0.0f, 1.0f, 0.0f };
	std::vector<float> numbers((size_t)SkyRing::kNumbers + 4, 7.0f);

	full.shown = StarSystem::kMostRingShown;
	SkyRing::Numbers(full, axis, numbers.data());

	SkyRing::Drawn const most = SkyRing::DrawnFrom(full);

	Check(most.count == SkyRing::kMostDrawn && Sound(most), "8 copies of a band with a gap at each end are 17 entries, every start past the one before it");
	Check(numbers[4 * (42 - 40) + 4 * 16 + 3] == (float)most.bands[16].density && numbers[4 * (59 - 40) + 16] == (float)most.bands[16].start && numbers[4 * (59 - 40) + 17] == 2.0f,
		"the last is at c58, its start at c63, and past it 2");
	Check(numbers[4 * (66 - 40) + 1] == 1.0f && numbers[(size_t)SkyRing::kNumbers] == 7.0f && numbers[(size_t)SkyRing::kNumbers + 3] == 7.0f, "nothing is written past c66");

	ring = SkyRing::MaterialRing(0);
	ring.density = 200;
	ring.colour = 0xFF0000;
	Check(SkyRing::DrawnFrom(ring).bands[3].density == 1.0 && SkyRing::DrawnFrom(ring).bands[3].red == 1.0 && SkyRing::DrawnFrom(ring).bands[3].blue == 0.0, "a density past all is held at all, and the colour is times the band's own");

	ring.shown = 0;
	Check(SkyRing::DrawnFrom(ring).count == 0 && SkyRing::DrawnFrom(StarSystem::Ring{}).count == 0, "no bands to show, or no ring: none drawn");
}

// A RING FROM A STRANGER'S LEVEL, ALL THE WAY TO THE CARD: the record's reader, then the bands drawn and the numbers for the shader, as a frame makes them.
// Changed at random: any of the ring's numbers to an end of a range, one past it, or any number at all; and single bytes
static void HostileRings()
{
	StarSystem::System good = {};

	good.count = 2;
	good.standsOn = 1;
	good.pace = 1000;
	memcpy(good.name, "A TEST", 6);

	StarSystem::Body &sun = good.bodies[0];
	StarSystem::Body &planet = good.bodies[1];

	memcpy(sun.name, "STAR", 4);
	sun.kind = StarSystem::kStar;
	sun.parent = -1;
	sun.sizeKm = 1400000;
	sun.red = sun.green = sun.blue = 255;
	sun.heat = StarSystem::kOurSunHeat;
	sun.used = true;
	memcpy(planet.name, "PLANET", 6);
	planet.kind = StarSystem::kPlanet;
	planet.parent = -1;
	planet.sizeKm = 120000;
	planet.red = planet.green = planet.blue = 200;
	planet.closest = planet.farthest = 150000;
	planet.turn = planet.realTurn = 910300;
	planet.day = 990;
	planet.cloudStrength = StarSystem::kCloudsAsNow;
	planet.used = true;

	uint32_t seed = 20261230u;
	auto next = [&seed]()
	{
		seed = seed * 1664525u + 1013904223u;
		return seed >> 8;
	};
	int32_t const ends[] =
	{
		0, 1, -1, 2, 5, 8, 9, 16, 17, 100, 101, 200, 201, 255, 256, 400, 401, 1000, 1001, 1002, 9000, 9001, 9998, 9999, 10000, 19999, 20000, 20001, 35999, 36000,
		65535, 65536, 0x00FFFFFF, 0x01000000, 0x01FFFFFF, 0x02000000, INT32_MAX, INT32_MIN
	};
	int const kinds = (int)(sizeof(ends) / sizeof(ends[0]));
	int const from = StarSystem::kHeaderBytes + StarSystem::kRingBodyBytes + StarSystem::kRingMaterialAt;
	int const numbersOfARing = (StarSystem::kRingBodyBytes - StarSystem::kRingMaterialAt) / 4;
	int read = 0, leftOut = 0, wrong = 0;
	float const axis[3] = { 0.0f, 1.0f, 0.0f };
	std::vector<unsigned char> bytes((size_t)StarSystem::kMostBytes);

	for (int round = 0; round < 200000; round++)
	{
		planet.ring = SkyRing::MaterialRing(round % SkyRing::kMaterials);

		int const wrote = StarSystem::Write(good, bytes.data(), (int)bytes.size());
		int const changes = 1 + (int)(next() % 4);

		for (int change = 0; change < changes; change++)
		{
			if (next() % 8 == 0)
			{
				bytes[(size_t)(from + (int)(next() % (uint32_t)(4 * numbersOfARing)))] = (unsigned char)(next() & 255u);
				continue;
			}

			uint32_t const number = (uint32_t)((next() % 8 == 0) ? (int32_t)(next() << 8 | (next() & 255u)) : ends[next() % (uint32_t)kinds]);
			// one of the ring's numbers after its material: mostly the 12 before the table
			int const which = 8 + (int)(next() % ((next() % 3 == 0) ? (uint32_t)(numbersOfARing - 8) : 12u));

			for (int byte = 0; byte < 4; byte++)
			{
				bytes[(size_t)(from + 4 * which + byte)] = (unsigned char)(number >> (8 * byte));
			}
		}

		StarSystem::System back;
		StarSystem::Reading const reading = StarSystem::Read(bytes.data(), wrote, &back);

		if (!reading.read)
		{
			leftOut++;
			wrong += (wrote > 0 && back.count == 0 && StarSystem::NoRing(back.bodies[1].ring)) ? 0 : 1;
			continue;
		}

		read++;

		StarSystem::Ring const &ring = back.bodies[1].ring;

		if (StarSystem::NoRing(ring))
		{
			continue;
		}

		SkyRing::Drawn const drawn = SkyRing::DrawnFrom(ring);
		std::vector<float> numbers((size_t)SkyRing::kNumbers + 1, 7.0f);
		bool sound = StarSystem::RingProblem(StarSystem::kPlanet, ring) == nullptr && Sound(drawn) && drawn.count >= ring.shown;

		SkyRing::Numbers(ring, axis, numbers.data());

		for (int i = 0; i < SkyRing::kNumbers; i++)
		{
			sound = sound && numbers[(size_t)i] >= -1.0f && numbers[(size_t)i] <= 20.0f;   // no number for the card is past the greatest edge; one that is no number fails too
		}

		wrong += (sound && numbers.back() == 7.0f) ? 0 : 1;
	}

	Check(wrong == 0, "200,000 levels' rings with 1 to 4 numbers changed: " + std::to_string(read) + " read, each with sound bands and numbers for the card, "
		+ std::to_string(leftOut) + " left out whole (wrong: " + std::to_string(wrong) + ")");
	Check(read > 10000 && leftOut > 10000, "and both ways were tried, 10,000 times at least");
}

static void Numbers()
{
	float const axis[3] = { 0.25f, 0.5f, 0.75f };

	for (int which = 0; which < SkyRing::kMaterials; which++)
	{
		StarSystem::Ring ring = SkyRing::MaterialRing(which);
		std::string const words = SkyRing::MaterialNumber(which).words;
		std::vector<float> numbers((size_t)SkyRing::kNumbers + 1, 7.0f), again((size_t)SkyRing::kNumbers + 1, 7.0f);

		ring.brightness = 150;
		SkyRing::Numbers(ring, axis, numbers.data());
		SkyRing::Numbers(ring, axis, again.data());

		SkyRing::Drawn const drawn = SkyRing::DrawnFrom(ring);
		float const *const bands = &numbers[4 * (42 - 40)];
		float const *const starts = &numbers[4 * (59 - 40)];
		float const *const waves = &numbers[4 * (64 - 40)];
		bool placed = true, stand = true;

		for (int i = 0; i < 4 * SkyRing::kStartRows; i++)
		{
			placed = placed && starts[i] == ((i < drawn.count) ? (float)drawn.bands[i].start : 2.0f);
		}

		for (int i = 0; i < SkyRing::kMostDrawn; i++)
		{
			placed = placed && bands[4 * i] == ((i < drawn.count) ? (float)drawn.bands[i].red : 0.0f) && bands[4 * i + 1] == ((i < drawn.count) ? (float)drawn.bands[i].green : 0.0f)
				&& bands[4 * i + 2] == ((i < drawn.count) ? (float)drawn.bands[i].blue : 0.0f) && bands[4 * i + 3] == ((i < drawn.count) ? (float)drawn.bands[i].density : 0.0f);
		}

		for (int i = 0; i < SkyRing::kWaves; i++)
		{
			stand = stand && waves[i] >= 0.0f && waves[i] < 1.0f;
		}

		Check(numbers[0] == 1.4f && numbers[1] == 2.4f && numbers[4] == (float)ring.ringlets / 100.0f && numbers[7] == 1.5f, words + ": its edges, ringlets and brightness at c40 and c41");
		Check(placed, words + ": its bands at c42 and their starts at c59, 2 past the last");
		Check(stand, words + ": its waves' places at c64, from 0 up to 1");
		Check(memcmp(&numbers[4 * (66 - 40)], axis, sizeof(axis)) == 0, words + ": the way square to it at c66");
		Check(numbers == again && numbers.back() == 7.0f, words + ": the same each time, and nothing written past the end");
	}
}

static void Worn()
{
	StarSystem::Body body = {};

	body.kind = StarSystem::kPlanet;
	body.used = true;
	Check(!SkyRing::WornBy(body, 2), "a planet with no ring wears none");
	body.ring = SkyRing::MaterialRing(1);
	Check(SkyRing::WornBy(body, 2) == &body.ring, "one with a ring wears it");
	body.kind = StarSystem::kMoon;
	Check(!SkyRing::WornBy(body, 2), "a moon's is not drawn");
	body.kind = StarSystem::kPlanet;

	SkyRing::Ask ask;

	SkyRing::Read("2,1.0001,20,51", &ask);
	ask.look = 2;
	ask.ring = SkyRing::RingAsked(ask);
	SkyRing::Asked() = ask;
	Check(SkyRing::WornBy(body, 2) == &SkyRing::Asked().ring && SkyRing::WornBy(body, 1) == &body.ring, "the word's ring lies over the planet's own, on the body it names alone");
	Check(StarSystem::RingProblem(StarSystem::kPlanet, ask.ring) == nullptr && ask.ring.inner == 1001 && ask.ring.outer == 20000 && ask.ring.density == 20 && SkyRing::MaterialOf(ask.ring) == 2,
		"and is one the record would take, even at the word's ends");
	SkyRing::Asked() = SkyRing::Ask();
}

static void Shaders()
{
	std::string const hlsl = FileText("avpx/shaders/hlsl/lightSkyRing.psh");
	std::string const glsl = FileText("avpx/shaders/glsl/lightSkyRing.psh.glsl");

	Check(SkyRing::kNumbers == 4 * (67 - 40) && SkyRing::kMostDrawn == 17 && SkyRing::kStartRows == 5, "the ring's numbers fill c40 to c66");
	Check(Has(hlsl, "RingShape  : register(c40)") && Has(hlsl, "RingFine   : register(c41)") && Has(hlsl, "RingBands[17] : register(c42)") && Has(hlsl, "RingStarts[5] : register(c59)")
		&& Has(hlsl, "RingWaves[2]  : register(c64)") && Has(hlsl, "RingAxis   : register(c66)"), "Direct3D 9's shader reads them there");
	Check(Has(glsl, "uniform vec4 RingShape;    // register(c40)") && Has(glsl, "uniform vec4 RingFine;     // register(c41)") && Has(glsl, "uniform vec4 RingBands[17];   // register(c42)")
		&& Has(glsl, "uniform vec4 RingStarts[5];   // register(c59)") && Has(glsl, "uniform vec4 RingWaves[2];   // register(c64)") && Has(glsl, "uniform vec4 RingAxis;   // register(c66)"), "and OpenGL's");
	Check(Has(hlsl, "band < 17") && Has(glsl, "band < 17"), "and both go through every band");
}

// HOW FAR A RING REACHES, and whether any of it may be up while its ball is under the horizon
static void TestTheReach()
{
	StarSystem::Ring ring = SkyRing::MaterialRing(0);   // out to 2.4 radii
	double const degree = 3.14159265358979 / 180.0;

	Check(fabs(sin(SkyRing::ReachDegrees(2400, 10.0) * degree) - 2.4 * sin(10.0 * degree)) < 1e-12, "a ball 10 degrees in half: its ring's reach is 2.4 times its sine");
	Check(fabs(SkyRing::ReachDegrees(2400, 0.001) - 0.0024) < 1e-9, "a far ball: 2.4 times its half-width");
	Check(SkyRing::ReachDegrees(2400, 24.7) == 90.0 && SkyRing::ReachDegrees(20000, 3.0) == 90.0 && SkyRing::ReachDegrees(1001, 90.0) == 90.0 && SkyRing::ReachDegrees(1001, 120.0) == 90.0,
		"the eye inside the ring's ball: the quarter of the sky round it");
	Check(SkyRing::ReachDegrees(2400, 0.0) == 0.0 && SkyRing::ReachDegrees(2400, -1.0) == 0.0 && SkyRing::ReachDegrees(2400, NAN) == 0.0, "a half-width not over 0, or no number, reaches nothing");

	double const reach = SkyRing::ReachDegrees(2400, 10.0);

	Check(SkyRing::IsUp(ring, 10.0, 45.0) && SkyRing::IsUp(ring, 10.0, -11.5) && SkyRing::IsUp(ring, 10.0, -reach), "up with its ball, with its ball just set, and to its own edge");
	Check(!SkyRing::IsUp(ring, 10.0, -reach - 1.01), "and down a degree after its own edge");
	ring.outer = 20000;
	Check(SkyRing::IsUp(ring, 3.0, -90.0), "one the eye is inside is always up");
	Check(!SkyRing::IsUp(ring, NAN, -5.0) && !SkyRing::IsUp(ring, 10.0, NAN), "a width or a height that is no number is not up");
}

// The word's edges where rounding to the record's figures could make them meet or pass the most
static void TestTheWordsRounding()
{
	char const *const words[] = { "2,19.9999,20,255", "2,19.9994,19.9999,255", "2,1.0001,1.0002,0", "2,1.4,1.4001,255", "2,19.9996,19.9997,9" };

	for (char const *word : words)
	{
		SkyRing::Ask ask;
		bool const read = SkyRing::Read(word, &ask);

		Check(read && StarSystem::RingProblem(StarSystem::kPlanet, SkyRing::RingAsked(ask)) == nullptr, std::string(word) + ": a ring the record would take");
	}
}

int main()
{
	TestTheReach();
	TestTheWordsRounding();
	Word();
	Bounds();
	Materials();
	BandsDrawn();
	HostileRings();
	Numbers();
	Worn();
	Shaders();

	printf("%d checks, %d failed\n", checksDone, checksFailed);
	return checksFailed ? 1 : 0;
}
