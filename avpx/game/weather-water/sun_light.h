// The sun: one light for the whole level, whose rays all run the same way. Written 2026-12-05 for the AvP port.
//
// A lamp's light spreads out from a point. The sun is so far away that its rays arrive side by side, so the sun has no place, only a
// DIRECTION, and nothing gets dimmer by being farther from it. That makes two things different from every other light here:
//
// - ITS LIGHT is one pass over the whole screen (shaders/lightSun.psh), reading the same three surface pictures the lamps read.
// - ITS SHADOWS come from a SHADOW PICTURE: the level's fixed walls drawn once as the sun sees them, into a picture that holds, for each
//   spot, how far the sun's ray got before it met a wall. A pixel on the screen is in the sun if it is no farther along its ray than that.
//   The other lights' shadows are built from a shape behind every polygon near the light; for a light that reaches the whole level that
//   would be every polygon of the level every frame. The picture is made once and kept until the sun moves or the level changes.
//
// The first half of this file is plain sums with no graphics card in them, so a test can check them on their own.
//
// WHAT THE FIRST LOOK LEAVES OUT (said plainly, so nobody takes it for finished): moving things (a marine, an alien, a door) take the
// sun's light and the level's shadows but cast none of their own; the view under the water doesn't know the sun yet (the water itself does,
// lit per pixel: shaders/lightWaterSun.psh); and in Gouraud lighting there is no sun at all, only the sky's colour (the classic look
// keeps no depth pictures). A level can carry its own sun: the AVPXSUNS record (sun_settings.h), put up by level_sky.h when the level loads.

#ifndef SUN_LIGHT_H
#define SUN_LIGHT_H

#include <float.h>
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "real_numbers.h"   // IsRealNumber: a number that is none, or endless, told by its bits

namespace SunSums
{
	int const kMostStrength = 300;      // percent. 100 lights a wall facing the sun to its texture's own colour
	int const kLowestHeight = 1;        // degrees above the horizon. At 0 every shadow would be endless
	int const kHighestHeight = 90;      // straight overhead

	// What the sun is, as typed. The colour is 0 to 255 each
	struct Sun
	{
		int direction;   // where the sun stands, 0 to 359 degrees, from +z toward +x: the same compass as the water's wind
		int height;      // degrees above the horizon, kLowestHeight to kHighestHeight
		int strength;    // percent, 0 to kMostStrength. 0 is no sun
		int red, green, blue;
	};

	// A human's sun: the colour of direct afternoon sunlight (close to a 5500 K source: white, barely warm) at 90 percent, standing where it does at 3 in the afternoon at latitude 32 on
	// a planet that stands upright to its sun (asked for 2026-12-05; SunByTheClock below gives it): 37 degrees above the horizon, in the
	// south-west. A level has no compass, so +z is taken as north, and the bearing 242 is a little south of west.
	inline Sun HumanSun()
	{
		Sun const sun = { 242, 37, 90, 255, 237, 222 };
		return sun;
	}

	// Reads up to `most` whole numbers apart by spaces, each of at most 3 digits, and nothing else. Gives back how many it read, or -1 if the
	// words hold anything else (Tao 3: typed words are hostile, so nothing here is trusted until every character has been looked at)
	inline int NumbersFromWords(char const *words, size_t length, int *numbers, int most)
	{
		size_t at = 0;
		int count = 0;

		for (;;)
		{
			while (at < length && (words[at] == ' ' || words[at] == '\t'))
			{
				at++;
			}

			if (at == length)
			{
				return count;
			}

			if (count == most)
			{
				return -1;
			}

			int digits = 0;
			int number = 0;

			while (at < length && words[at] >= '0' && words[at] <= '9')
			{
				if (++digits > 3)
				{
					return -1;
				}

				number = number * 10 + (words[at] - '0');
				at++;
			}

			if (!digits || (at < length && words[at] != ' ' && words[at] != '\t'))
			{
				return -1;
			}

			numbers[count++] = number;
		}
	}

	// THE SUN'S WORDS: "<direction> <height> <strength>" or the same with "<red> <green> <blue>" after. Anything else, or a number outside
	// its limits, gives false and changes nothing. With no colour typed the sun keeps the colour it has
	inline bool SunFromWords(char const *words, size_t length, Sun *sun)
	{
		int numbers[6] = { 0, 0, 0, 0, 0, 0 };
		int const count = NumbersFromWords(words, length, numbers, 6);

		if ((count != 3 && count != 6) || numbers[0] > 359 || numbers[1] < kLowestHeight || numbers[1] > kHighestHeight || numbers[2] > kMostStrength)
		{
			return false;
		}

		if (count == 6 && (numbers[3] > 255 || numbers[4] > 255 || numbers[5] > 255))
		{
			return false;
		}

		sun->direction = numbers[0];
		sun->height = numbers[1];
		sun->strength = numbers[2];

		if (count == 6)
		{
			sun->red = numbers[3];
			sun->green = numbers[4];
			sun->blue = numbers[5];
		}

		return true;
	}

	// THE SUN'S PLACE AS A LAUNCH WORD (added 2026-12-05 for the AvP port): what follows -rendersunat=, "<direction>,<height>" like "270,55",
	// for a test run's pictures with the sun where it is wanted (a run can't type the console's SUN). Exactly two whole numbers with one comma
	// between them, no gaps and nothing else; the direction 0 to 359 and the height kLowestHeight to kHighestHeight. Anything else gives false
	// and changes nothing (Tao 3: a launch word is typed, so it is hostile until every character has been looked at)
	inline bool PlaceFromLaunchWord(char const *value, size_t length, int *direction, int *height)
	{
		char words[8] = { 0 };   // "359,90" is the longest good one: 6 letters
		int commas = 0;
		bool good = value != nullptr && length > 0 && length < sizeof(words) && value[0] != ',' && value[length - 1] != ',';

		for (size_t i = 0; good && i < length; i++)
		{
			bool const comma = value[i] == ',';

			good = value[i] != ' ' && value[i] != '\t';   // no gaps: a comma alone parts the two
			commas += comma ? 1 : 0;
			words[i] = comma ? ' ' : value[i];
		}

		int numbers[2] = { 0, 0 };

		if (!good || commas != 1 || NumbersFromWords(words, length, numbers, 2) != 2 || numbers[0] > 359 || numbers[1] < kLowestHeight ||
		    numbers[1] > kHighestHeight)
		{
			return false;
		}

		*direction = numbers[0];
		*height = numbers[1];
		return true;
	}

	// A colour's words: "<red> <green> <blue>", 0 to 255 each
	inline bool ColourFromWords(char const *words, size_t length, int *colour)
	{
		int numbers[3] = { 0, 0, 0 };

		if (NumbersFromWords(words, length, numbers, 3) != 3 || numbers[0] > 255 || numbers[1] > 255 || numbers[2] > 255)
		{
			return false;
		}

		colour[0] = numbers[0];
		colour[1] = numbers[1];
		colour[2] = numbers[2];
		return true;
	}

	// THE SUN BY THE CLOCK (the console's SUNTIME). Where the sun stands follows from two things anyone knows: the time of day, and how far
	// from the equator you are (the latitude, in degrees, north positive). THE PLANET STANDS UPRIGHT TO ITS SUN (asked for 2026-12-05:
	// "planet aligned to sun, not with earth's tilt"), so there are no seasons and every day is the same:
	//   - the sky turns 15 degrees an hour, and noon is when the sun is highest;
	//   - the sun rises due east at 6 and sets due west at 18, everywhere;
	//   - at noon it stands 90 degrees less the latitude above the horizon: overhead on the equator, on the horizon at a pole.
	// What comes out is the sun's height above the horizon and its compass bearing, 0 north, 90 east, 180 south, 270 west. A level has no
	// compass of its own, so its +z is taken as north and its +x as east: the same compass as SUN's first number.
	// minutes is minutes after midnight, 0 to 1439. *height can come out negative: the sun is below the horizon, and it is night.
	inline void SunByTheClock(int minutes, int latitude, int *direction, int *height)
	{
		double const degree = 3.14159265358979 / 180.0;
		double const turned = ((double)minutes / 60.0 - 12.0) * 15.0 * degree;
		double const where = (double)latitude * degree;

		// the way to the sun, as how far up, east and north it points
		double const up = cos(where) * cos(turned);
		double const east = -sin(turned);
		double const north = -sin(where) * cos(turned);

		double const clamped = (up > 1.0) ? 1.0 : (up < -1.0) ? -1.0 : up;
		double bearing = atan2(east, north) / degree;

		if (bearing < 0.0)
		{
			bearing += 360.0;
		}

		*height = (int)floor(asin(clamped) / degree + 0.5);
		*direction = ((int)floor(bearing + 0.5)) % 360;
	}

	// SUNTIME'S WORDS: "<hour>" or "<hour>:<minutes>", then "<latitude>" with an S after it for south (an N is allowed for north). Like
	// "15 32", "7:30 32" or "15 32S". Anything else gives false and changes nothing (Tao 3: typed words are hostile).
	inline bool ClockFromWords(char const *words, size_t length, int *minutes, int *latitude)
	{
		int numbers[3] = { 0, 0, 0 };   // hour, minutes, latitude
		bool south = false;
		size_t at = 0;

		for (int n = 0; n < 3; n++)
		{
			// the minutes are there only straight after a colon
			if (n == 1)
			{
				if (at == length || words[at] != ':')
				{
					continue;
				}

				at++;
			}
			else
			{
				while (at < length && (words[at] == ' ' || words[at] == '\t'))
				{
					at++;
				}
			}

			int digits = 0;
			int number = 0;

			while (at < length && words[at] >= '0' && words[at] <= '9')
			{
				if (++digits > 2)
				{
					return false;
				}

				number = number * 10 + (words[at] - '0');
				at++;
			}

			if (!digits)
			{
				return false;
			}

			if (n == 2 && at < length && (words[at] == 'S' || words[at] == 's' || words[at] == 'N' || words[at] == 'n'))
			{
				south = (words[at] == 'S' || words[at] == 's');
				at++;
			}

			// what may follow a number: the colon after the hour, a space, or the end
			if (at < length && words[at] != ' ' && words[at] != '\t' && !(n == 0 && words[at] == ':'))
			{
				return false;
			}

			numbers[n] = number;
		}

		if (at != length || numbers[0] > 23 || numbers[1] > 59 || numbers[2] > 90)
		{
			return false;
		}

		*minutes = numbers[0] * 60 + numbers[1];
		*latitude = south ? -numbers[2] : numbers[2];
		return true;
	}

	// DAYLIGHT IN THE SHADE. By day a place the sun can't see is still lit, by the sky and by everything the sun does reach. Working that
	// out properly is a big job that hasn't been started, so for now every surface gets a share of the sun whether or not the sun sees
	// it, and the sun itself adds the rest. The share follows the sun's height (asked for 2026-12-05: at noon a shadow is "visible but
	// with like 80% of sun contribution, decaying until sunset"): kShadeOverhead with the sun straight up, kShadeAtHorizon with it on the
	// horizon, and between them by the sine of its height, which is how much of the sun's light a flat ground takes. At 37 degrees high
	// (3 in the afternoon at latitude 32) that comes to 0.54. It reaches indoors too, which is wrong for a closed room, and is the price
	// of the simple rule.
	float const kShadeOverhead = 0.80f;
	float const kShadeAtHorizon = 0.05f;

	// SUNSET INTO NIGHT (asked for 2026-12-05: the sun's lowest setting has to be exactly the night a level has with no sun, with no
	// jump, and "it's like logarithmic not linear"). Two things fade, at two paces, as on Earth:
	//   - THE SUN'S OWN RAYS follow its disc: all of them with the disc clear of the horizon, none once it is under it. The disc drawn
	//     here is 1.5 degrees round, so the rays go between 1.5 degrees up and 1.5 degrees down (DirectLeft).
	//   - THE SKY'S LIGHT lingers after the sun has gone: dusk. On Earth it falls about a hundredfold while the sun sinks from the
	//     horizon to 6 degrees under it, quickly at first and then slowly: each degree leaves a little under half of what the degree
	//     before left. Twilight gives that: 1 with the sun on the horizon or above, e to the power of kTwilightFalls times the degrees
	//     under it below that, and drawn down to exactly 0 at kTwilightEnds degrees under, where it is night.
	// height is in degrees and can be negative: the sun is under the horizon.
	float const kTwilightEnds = 6.0f;
	float const kTwilightFalls = 0.77f;
	float const kDiscRadius = 1.5f;

	inline float Twilight(float height)
	{
		if (height >= 0.0f)
		{
			return 1.0f;
		}

		if (height <= -kTwilightEnds)
		{
			return 0.0f;
		}

		return expf(kTwilightFalls * height) * (height + kTwilightEnds) / kTwilightEnds;
	}

	inline float DirectLeft(float height)
	{
		float const through = (height + kDiscRadius) / (2.0f * kDiscRadius);
		float const held = (through < 0.0f) ? 0.0f : (through > 1.0f) ? 1.0f : through;

		// an even start and an even end, not a straight line
		return held * held * (3.0f - 2.0f * held);
	}

	// The shade's share with the sun at this height: by the sine of the height above the horizon, and through dusk what the sky has left.
	inline float ShadeShare(float height)
	{
		float const up = sinf(((height < 0.0f) ? 0.0f : (height > 90.0f) ? 90.0f : height) * 3.14159265f / 180.0f);

		return (kShadeAtHorizon + (kShadeOverhead - kShadeAtHorizon) * up) * Twilight(height);
	}

	// THE AIR REDDENS A LOW SUN (asked for 2026-12-05: "change the spectra depending on angle"). Air scatters blue light out of a sunbeam
	// far more than red, and a low sun shines through far more air than a high one: once the air's thickness straight overhead, twice
	// that at 30 degrees high, nearly six times at 10, and about 38 times on the horizon. So a setting sun turns yellow, then orange,
	// then red, and dims. For each of red, green and blue this gives how much of the sun is left at a height, against the sun straight
	// overhead (where all three are 1, so the sun's own colour is its colour at its highest).
	//   - How much air: Kasten and Young's sum of 1989, the standard one, which stays right down to the horizon.
	//   - How much each colour loses in one thickness of air: clean Earth air's scattering at about 680, 550 and 440 nanometres (0.05,
	//     0.10, 0.24) and 0.03 more for haze. The game's planets are made like Earth, so Earth's air is the guess for all of them.
	// What is left is e to the power of minus the loss times the extra air. At 37 degrees: 0.95 0.92 0.84. At 6: 0.52 0.34 0.11.
	// Other air loses other amounts: lossInOneAir is the air's own three (THE AIR OF A WORLD below).
	inline void LeftByTheAir(float height, const float *lossInOneAir, float *left)
	{
		float const high = (height < 0.0f) ? 0.0f : (height > 90.0f) ? 90.0f : height;
		float const air = 1.0f / (sinf(high * 3.14159265f / 180.0f) + 0.50572f * powf(high + 6.07995f, -1.6364f));
		float const extraAir = (air > 1.0f) ? air - 1.0f : 0.0f;

		for (int colour = 0; colour < 3; colour++)
		{
			left[colour] = expf(-lossInOneAir[colour] * extraAir);
		}
	}

	// HOW LOW THE SUN IS, for the two things that change as it sets: 0 from kLowSunStarts degrees up, rising evenly to 1 on the horizon.
	int const kLowSunStarts = 20;

	inline float HowLow(float height)
	{
		float const low = ((float)kLowSunStarts - height) / (float)kLowSunStarts;

		return (low < 0.0f) ? 0.0f : (low > 1.0f) ? 1.0f : low;
	}

	// THE SKY UNDER A STAR (asked for 2026-12-05: an "auto mode" for what air a human can breathe does with a star of any colour).
	// A sky is the star's own light, scattered by the air: the air sends its blue about five times as readily as its red, which is why
	// a white star gives a blue sky. So the sky is a clear day's blue, times the star's colour. A star with little blue in it (a red
	// dwarf) has little for the air to scatter and gets a dull, dark sky; a green star gets a green-blue one. The sums:
	//   - each of the star's red, green and blue over the largest of the three, so a white star leaves the day's blue as it is;
	//   - times the day's blue, colour by colour;
	//   - times how bright the sky is at this hour: all of it while the sun is kLowSunStarts degrees up or more, falling evenly to
	//     kSkyAtHorizon of it with the sun on the horizon.
	// One colour fills the whole sky here, and one colour can't be a blue sky overhead above an orange one at the horizon. So the
	// reddening of a sunset isn't in this colour: it is in the sun's own disc and the glow round it, which take what the air leaves
	// of the star (LeftByTheAir) and grow as the sun gets low (shaders/sunPass.fxh, A LOW SUN'S GLOW IS LARGER).
	float const kSkyAtHorizon = 0.25f;

	inline void SkyUnder(Sun const &sun, float height, const int *dayBlue, int *sky)
	{
		int const star[3] = { sun.red, sun.green, sun.blue };
		int largest = (star[0] > star[1]) ? star[0] : star[1];

		largest = (star[2] > largest) ? star[2] : largest;

		// and through dusk what the sky has left, down to the black a level's sky is at night (Twilight)
		float const bright = (1.0f - (1.0f - kSkyAtHorizon) * HowLow(height)) * Twilight(height);

		for (int colour = 0; colour < 3; colour++)
		{
			// a star with no light at all has a black sky, and nothing is divided by 0
			float const made = (largest > 0) ? (float)dayBlue[colour] * (float)star[colour] / (float)largest * bright : 0.0f;

			// written so a colour that is not a number gets 0 (a height that is not a number would make one): an int made of it is undefined
			// in C++ (changed 2026-12-06 for the AvP port)
			sky[colour] = (made > 0.0f) ? ((made < 255.0f) ? (int)(made + 0.5f) : 255) : 0;
		}
	}

	// THE AIR OF A WORLD (asked for 2026-12-05: "start with canon friendly atmospheres"). In the films a colony world starts with air
	// nobody can breathe: dust storms, carbon dioxide crystals, methane. The company's atmosphere processors turn it into Earth's over
	// twenty years or so. So the colour of a world's sky says how far its processors have got. Each of these is real air seen somewhere:
	//   - EARTH: the finished air. A blue sky, paler at the horizon, and an orange horizon under a red sun at sunset.
	//   - DUST: the raw world, as Mars is. Fine dust makes the day sky butterscotch brown, dims the sun and softens every shadow, and at
	//     sunset turns the glow round the sun BLUE, because dust that size throws blue light forward.
	//   - ICE: early processing, with crystals high up, as in Earth's thin high cloud. A milky pale sky, a ring round the sun 22 degrees
	//     out, and a bright "mock sun" on either side of it at the sun's own height.
	//   - METHANE: half way. Methane takes red light, so the sky is teal, over a hazy yellow horizon that goes orange-brown at sunset.
	// The Earth and dust numbers follow what is seen on those two worlds. The ice and methane numbers are estimates nobody has judged.
	//
	// OTHER AIR A PERSON CAN BREATHE (asked for 2026-12-05). A person needs the oxygen; the four fifths of Earth's air that is nitrogen
	// only fills it out, and some other gases can do that without harm. Divers breathe oxygen with helium. Neon does as well. Argon is
	// safe at the pressure of air. (Krypton makes a person drunk and xenon puts them to sleep, so those two are left out.) Every clear
	// gas scatters blue more than red, so all three give a blue sky and a red sunset: only how strongly differs.
	//   - HELIUM and NEON scatter about a tenth as much as air: a dark, deep blue sky, a sun that stays white almost to the horizon,
	//     and a faint sunset.
	//   - ARGON scatters about two thirds as much: Earth's sky on a very clear day.
	// These three are estimates nobody has judged.
	//
	// SHIELDED WORLDS (asked for 2026-12-05: made-up shields "to change the sunset and map light", for a campaign to come). This part is
	// invented, not science. The story: some stars would kill a colony with their hard radiation, so the company seeds the top of the
	// air with a compound that soaks that radiation up. Each compound also takes some of the star's visible light and scatters the rest
	// in its own way, so a shielded world has a sky, a sunset and a daylight on its walls like no natural one.
	//
	// THE LATTICE (the story, agreed 2026-12-05). The compound is a mist of hollow carbon cages, each far smaller than a grain of dust,
	// sealed and empty so that it is lighter than the air round it, and each carrying a few atoms of a metal as its cargo. What is real
	// today: carbon foams lighter than air once the air is out of them; thin flakes lifted by light alone in air as thin as the upper
	// atmosphere's; and metals let loose high up to glow in their own colours (Earth has a natural layer of sodium that does). What is
	// invented: making the cages by the shipload, and their stopping a star's worst radiation. The rule for a new shield: its sky is the
	// colour its cargo glows, the colour that metal gives a flame. A world is known by its shield's cargo:
	//   - SODIUM (yellow-orange): an amber sky, warm light on everything, and a crimson sunset.
	//   - POTASSIUM (violet): a violet sky, cool lilac light, and a magenta sunset.
	//   - BARIUM (green): a green sky, faintly green light, and a yellow-gold sunset.
	//   - LITHIUM (red): the heaviest shield, for the worst stars: a dark red sky, red light, and a hot pink sunset.
	//   - COPPER (blue-green): a pale cyan sky, cold light, and a blue-violet sunset: this shield takes red on the way through, where air
	//     takes blue. Copper also turns radio back, so it is the shield of a world that would otherwise have none.
	//   - STRONTIUM (crimson, the red of a signal flare): a bright scarlet sky, where lithium's is dark, and a gold sunset.
	//   - CAESIUM (blue-violet): a deep blue sky leaning to violet, blue light, and a purple sunset.
	//   - INDIUM (indigo, the colour it is named for): a dark indigo sky, the darkest by day, and a cyan sunset.
	//   - CALCIUM (brick orange): a burnt orange sky, redder than sodium's amber, and a deep red sunset.
	//   - PLANETARY SHIELD (named PULSAR until 2026-12-14; THE PLANETARY SHIELD'S NAMES, below): the shield of a world close to a
	//     pulsar (asked for 2026-12-05, for the campaign's first map). A pulsar is the
	//     burnt-out core of a star, a few miles across and hotter than any living star, so what it shines is blue-white, and it sends
	//     its radiation out in two beams that sweep round as it turns, like a lighthouse. Real ones turn from hundreds of times a second
	//     down to once in several seconds. The invented part: the shield stops the beam and lets only blue light through, so every time
	//     the beam crosses the world the whole sky and the land under it flash blue, and fade until the next (A PULSAR FOR A SUN below).
	// THE COMPOUNDS (asked for 2026-12-06: new shields after the ten above, which stay as they were). Each cage carries a cargo of a real
	// compound, or for four of them a gas's own atoms (O-AIRGLOW, N2-AURORA, H-ALPHA and C2-SWAN), and its sky is the colour that cargo
	// is said to glow, or to tint what is seen through it. What a cargo does besides its colour is in WHAT A CARGO DOES BESIDES ITS
	// COLOUR. The light of eleven of them was looked up on 2026-12-06, and each of those
	// entries says so and gives its wavelengths: these words are the source here (AvP-docs, game/sun-lattice-cut-corners.md, has the
	// notes of that look-up). The rest is from memory, not yet checked. The sky colours are picked to sit near that light, not worked out:
	//   - CE-YAG (yellow, leaning green): a yellow-green sky and an orange sunset; cerium in yttrium aluminium garnet, looked up 2026-12-06
	//     to glow in a broad band, brightest at about 550 nm (520 to 570 by make): the yellow powder said to make white lamps white (it
	//     turns blue light yellow).
	//   - SRAL-EU (green, leaning aqua): an aqua-green sky and a yellow sunset; strontium aluminate with europium, looked up 2026-12-06 to
	//     glow at 520 nm in a band about 85 nm wide, and on for hours after the light is gone: said to be the green glow-in-the-dark
	//     powder.
	//   - RUBY (deep red): a deep red sky, red light, and a crimson sunset; chromium in alumina, looked up 2026-12-06 to glow at its two R
	//     lines, 694.3 and 692.9 nm; said to be the first laser.
	//   - CDSE-QDOT (green-yellow): a green-yellow sky and an orange sunset; cadmium selenide dots, looked up 2026-12-06 to glow by their
	//     size: dots of 2 nm blue (460 to 475 nm), of 3 nm green (550), of 5 to 6 nm red (625 to 630). This row is the 3 nm dots; DOTS
	//     moves its colour (DOTS THAT TUNE A SKY, below).
	//   - HAN-PURPLE (blue-purple): a blue-purple sky and a magenta sunset; said to be an ancient Chinese pigment, a barium copper
	//     silicate.
	//   - CHLOROPHYLL (leaf green): a leaf-green sky and a red sunset; the green of leaves, said to glow deep red.
	//   - C60-FULLERENE (magenta): a dusky purple sky and a magenta sunset; carbon cages of sixty atoms, said to be magenta to look
	//     through.
	//   - TIO2-ZNO (white): a bright milky sky, soft shadows and a pale blue sunset; the two white powders of sunscreen, said to turn
	//     ultraviolet back.
	//   - LN-MOF (red-orange): a red-orange sky, a crimson sunset and a green glow round the sun; europium and terbium, looked up
	//     2026-12-06 to glow red at 612 to 615 nm (the sky) and green at 545 (the glow): said to be the red and green glow powders of old
	//     television tubes, which turn ultraviolet into light.
	//   - ZNS-PHOSPHOR (green): a green sky, a lime sunset and a ring round the sun; zinc sulphide with copper and aluminium, looked up
	//     2026-12-06 to glow green at 530 nm (with silver it glows blue, at 450): said to be the glow powder of old screens and watch
	//     dials, its crystals giving the ring.
	//   - CSI-HFO2 (pale yellow-green): a whitish yellow-green sky and a sea-green sunset, every ray let through as under the pulsar's
	//     shield; caesium iodide with thallium, looked up 2026-12-06 to glow from 350 to 700 nm, brightest at 550, 54,000 photons for each
	//     MeV, each flash over in a microsecond: what turns X-rays into light in real detectors. In heavy hafnium oxide, a pulsar's shield
	//     by real means, and under a pulsar the whole green sky flashes with it (asked for 2026-12-06).
	//   - INGAN-ITO (blue): a blue sky and an indigo sunset; the crystal of blue lamps, said to glow blue, at about 450 nm, under
	//     ultraviolet, on the clear coating said to turn heat back from windows.
	//   - O-AIRGLOW (green): a green sky and a red sunset; single oxygen atoms, looked up 2026-12-06 to glow green at 557.7 nm, and red at
	//     630.0 higher up.
	//   - N2-AURORA (violet-blue): a violet-blue sky and a pink sunset; charged nitrogen, looked up 2026-12-06 to glow violet-blue at 391.4
	//     and 427.8 nm; said to give the aurora its pink lower edge.
	//   - H-ALPHA (pinkish red): a pinkish red sky and a crimson sunset; glowing hydrogen, looked up 2026-12-06 to glow red at 656.3
	//     nm, with a blue line at 486.1: said to be the pink-red of a nebula.
	//   - C2-SWAN (green): a green sky and a blue sunset; pairs of carbon atoms, looked up 2026-12-06 to glow in bands from 516.5 nm (the
	//     strongest), 473.7 and 563.6: said to give a comet's head its green.
	//   - ALO-TRAIL (blue-green): a pale sea-green sky and a turquoise sunset; aluminium's oxide, said to glow so where rockets let it out
	//     to trace high winds.
	//   - S2-FLAME (electric blue): a bright blue sky and a violet sunset; burning sulphur, said to give an electric blue flame.
	//   - BORATE (bright green): a bright grass-green sky and a pale lime sunset; boron, said to burn with a bright apple-green flame.
	//   - K-ALUM-CR (lilac): a lilac sky, and the magenta-pink sunset and glow of the POTASSIUM sky above (asked for 2026-12-06, to bring
	//     that sunset back among the compounds). What is real: chrome alum, potassium chromium sulphate, grows as deep purple crystals,
	//     and potassium is said to burn with a lilac flame. What is made up: that the crystals hold in a lattice, and the sky and sunset,
	//     which are the potassium sky's look and not worked out from the crystal. Potassium permanganate is a purpler potassium compound,
	//     but it is a strong oxidiser that eats what it touches, so it would not last in a cage. Its cargo's own light and afterglow are
	//     picked for the look, not for what the crystal does; it bears 1, as a crystal that soaks light up and warms (RUBY, HAN-PURPLE).
	// These numbers are chosen for their look. Nobody has judged them.
	struct Air
	{
		const char *name;         // as typed after AIR
		float through[3];         // how much of the star's red, green and blue a shield lets through at any height: it colours the light on the map
		float lossInOneAir[3];    // how much of the sun's red, green and blue one thickness of this air takes (LeftByTheAir)
		float raysKept;           // how much of the sun's rays the dust or haze lets through at any height, 0 to 1
		float shadeMore;          // how much of what the shade lacks the dust or haze fills in, 0 to 1: a hazy sky lights the shade
		int daySky[3];            // the sky overhead under a white sun high up, 0 to 255
		int horizonByDay[3];      // the sky at the horizon then
		int horizonAtSunset[3];   // the sky at the horizon, on the sun's side, with the sun on it
		int glowAtSunset[3];      // the glow round a sun on the horizon. A red part of -1: the sun's own colour as the air has left it
		float ring;               // how strong the ring and the mock suns are, 0 for none
	};

	int const kAirs = 37;

	// THE PULSAR'S FLASH. Between two flashes the light falls to kPulseBetween of full. A flash comes up over the first kPulseRise of
	// the turn and then fades: after a tenth of a turn the light is at about 0.70 of full, and half the flash above kPulseBetween is
	// gone at about 0.14 of a turn (the light then at 0.56). turned is how far through one turn the star is, 0 to 1.
	// The turns a minute are held to kMostPulsarTurns (ClampPulsarTurns): two flashes a second at the most, because light that flashes
	// three times a second or faster can give some people seizures, and this stays under it. It was 60 until 2026-12-06, when a
	// pulsar of 120 was asked for; it must never reach 180.
	int const kMostPulsarTurns = 120;

	// The turns a minute a pulsar is given, held to 0 (a star that doesn't flash) to kMostPulsarTurns: what SunLight_SetPulsar keeps,
	// whoever asks (the console's PULSAR, -renderpulsar=, the show of suns). Moved here from sun_light.cpp 2026-12-06 for the AvP port,
	// so a unit test can pin it.
	inline int ClampPulsarTurns(int turnsAMinute)
	{
		return (turnsAMinute < 0) ? 0 : (turnsAMinute > kMostPulsarTurns) ? kMostPulsarTurns : turnsAMinute;
	}

	// THE PULSAR'S WORDS: what the console's PULSAR reads after its name, one whole number of one to three digits and nothing else, 1 to
	// kMostPulsarTurns, like "20" or "120". The answer is that number, or 0 for anything else (Tao 3: typed words are hostile, so every
	// character is looked at). Moved here from d3d_render.cpp's PulsarCommand 2026-12-06 for the AvP port, so a test can hand it words:
	// it read only one or two digits, so 100 to 120 were refused while the refusal said "1 TO 120".
	inline int PulsarTurnsFromWords(char const *words, size_t length)
	{
		int turns = 0;

		if (!words || length > 3)
		{
			return 0;
		}

		for (size_t at = 0; at < length; at++)
		{
			if (words[at] < '0' || words[at] > '9')
			{
				return 0;
			}

			turns = turns * 10 + (words[at] - '0');
		}

		return (turns >= 1 && turns <= kMostPulsarTurns) ? turns : 0;
	}
	float const kPulseBetween = 0.12f;
	float const kPulseRise = 0.04f;
	float const kPulseFades = 7.0f;

	inline float PulseAt(float turned)
	{
		float const flash = (turned < kPulseRise) ? turned / kPulseRise : expf(-kPulseFades * (turned - kPulseRise));

		return kPulseBetween + (1.0f - kPulseBetween) * flash;
	}

	// HOW DIRECTLY A PULSAR'S BEAMS SWEEP THIS WORLD, 0 to 1, from the pulsar's lean (its beam axis tilt in degrees, JetWay: at 0 a beam
	// passes straight through this world once a turn, and lean degrees off it as the lean grows). In the sums a beam is only a line, so
	// how wide it sweeps is picked (2026-12-14, with the magnetic shield's aurora reading the same number): 1 at lean 0, 0 from
	// kBeamMisses degrees either way, falling smoothly between (a smoothstep: a half at half way, level at both ends). A lean that is not a
	// number sweeps nothing
	float const kBeamMisses = 10.0f;

	inline float BeamDirectness(float lean)
	{
		float const off = fabsf(lean) / kBeamMisses;

		if (!(off < 1.0f))
		{
			return 0.0f;
		}

		return 1.0f - off * off * (3.0f - 2.0f * off);
	}

	// A PULSAR SUN'S FLASH ON THE AIR, 0 to 1 (asked 2026-12-14: "The 20k pulsar isn't supposed to give light, its beams just flash the
	// atmosphere/shield"): how directly its beams sweep this world (BeamDirectness, by its lean) times the flash, PulseAt's part above
	// kPulseBetween: 1 at the flash's top, nothing between two flashes. turned is how far through its turn the pulsar is, 0 to 1
	inline float PulsarAirFlash(float lean, float turned)
	{
		return BeamDirectness(lean) * (PulseAt(turned) - kPulseBetween) / (1.0f - kPulseBetween);
	}

	// A BLACK HOLE FOR A SUN (asked for 2026-12-06 with a picture of one and its ring of gas, "Can I haz?"; added for the AvP port). The
	// star is a black hole with a ring of glowing gas round it, drawn by its own shader, lightHole.psh, in place of lightSun.psh. It has
	// no width of its own, so it is given kHoleWidth: lightHole.psh draws its dark shadow kHoleShadow (2.20) times the radius of the
	// disc a star that wide would have, which is not to size (AvP-docs, game/sun-lattice-cut-corners.md, What is drawn to size, and
	// what is not). Its gas turns kHoleTurnsAMinute times a minute. Its ring lies tilted on the sky by
	// kHoleTilt, the rise of the ring's line for one unit across (0.12 is about 7 degrees). The sky behind it is bent kHoleBends strong,
	// 0 for not at all. All four are picked for the look and stand in for real numbers still to come.
	// The gas is held to turn no faster than a pulsar may flash (kMostPulsarTurns): a ring with one bright side passing once a turn
	// then brightens and dims no faster than twice a second, under the rate that can give some people seizures.
	float const kHoleWidth = 6.0f;
	// 8 turns a minute and a redder gas than its heats give (the colours of 3000 and 1500 degrees in lightHole.psh, where the ring's
	// worked heats are 4000 and 2000): both picked for the look (asked: "more red a bit more like fire and 4x faster")
	int const kHoleTurnsAMinute = 8;
	float const kHoleTilt = 0.12f;
	float const kHoleBends = 1.0f;
	// At night (the star left a quarter of its light or less; under a black hole that is every hour, since it lights nothing, ruled
	// 2026-12-06) the hole's ring, halo and gas are drawn this much brighter on top of
	// what they are: 3 is four times (asked: "at night with stars can you make his disks 300% brighter", "the shader, no lighting,
	// halo and effects only"). The drawing only: no light is added to the level
	// Then 11, twelve times (asked: "white glow at night"): the hot inner gas is past full in all three colours and shows white, while
	// the cooler outer gas, with no blue in it, stays the colour of fire
	float const kHoleNightBrighter = 11.0f;

	// THE CLOUDS UNDER A BLACK HOLE (added 2026-12-14 for the AvP port; reported that day, relayed: "Also I see no clouds when picking other
	// atmospheres?", then "It's the blackhole, if I switch to 2 stars or star+ pulsar I see clouds again"). A hole lights nothing on the map
	// (ruled 2026-12-06: "blackholes light up nothing"), so the sky under it is black. The clouds take the sky's colour (kshape.cpp, THE
	// CLOUDS TAKE THE SKY'S COLOUR), so they went black too, and since they are ADDED over the sky, black clouds are no clouds at all.
	// So the clouds are seen in the glow of the hole's gas instead (our choice, 2026-12-14: they are high in the sky, as the gas is): the
	// colour of the gas half way out on its disc (kHoleGasMiddle: the middle of holeLook.fxh's kGasHot and kGasCool) times the hole's own
	// colour, its brightest part kHoleLightsClouds of full, and only while the hole is up. The map itself still gets no light from it.
	float const kHoleLightsClouds = 0.5f;

	// THE CLOUDS IN A DAY ECLIPSE, DIM (reported 2026-12-14, relayed: "Our clouds dissappear during a day eclipse"; asked that day, of how
	// they should look then: "Dim"). The clouds take the sky's colour as the star leaves it (SunLight_CloudLight), but a body in front of
	// the star takes from them only down to kEclipseCloudsLeast of the uncovered sky's light, reached when it is all covered: so a total
	// eclipse leaves them dim, never gone. A quarter is our pick (2026-12-14): the night rule's own edge, where a sky turns to night.
	float const kEclipseCloudsLeast = 0.25f;

	// The share of the uncovered sky's light the clouds keep with starsLeft of the stars' light left uncovered, 0 to 1: kEclipseCloudsLeast
	// all covered, 1 none, straight between. A starsLeft that is not a number counts as none covered
	inline float CloudsInAnEclipse(float starsLeft)
	{
		float const left = (starsLeft >= 0.0f) ? ((starsLeft < 1.0f) ? starsLeft : 1.0f) : (starsLeft < 0.0f) ? 0.0f : 1.0f;

		return kEclipseCloudsLeast + (1.0f - kEclipseCloudsLeast) * left;
	}
	float const kHoleGasMiddle[3] = { 1.0f, 0.5665f, 0.21f };

	// The light on the clouds under a black hole, red green blue, 0 to 255 each (THE CLOUDS UNDER A BLACK HOLE, above). holeColour: the
	// hole's disc colour, three numbers of 0 or more (only their hue counts here); up: how much of the hole is up, 0 to 1 (0 when it has
	// set). A colour with no light in it, or numbers that are not numbers, give no light
	inline void HoleCloudLight(const float *holeColour, float up, int *light)
	{
		float lit[3];
		float brightest = 0.0f;

		for (int colour = 0; colour < 3; colour++)
		{
			// written so a value that is not a number counts as none
			lit[colour] = (holeColour[colour] > 0.0f) ? holeColour[colour] * kHoleGasMiddle[colour] : 0.0f;
			brightest = (lit[colour] > brightest) ? lit[colour] : brightest;
		}

		float const upKept = (up > 1.0f) ? 1.0f : (up > 0.0f) ? up : 0.0f;

		for (int colour = 0; colour < 3; colour++)
		{
			// a colour past any real one (brightest is infinite) gives none too: lit / brightest is not a number there
			float const share = (brightest > 0.0f && brightest <= FLT_MAX) ? lit[colour] / brightest : 0.0f;

			light[colour] = (int)(255.0f * kHoleLightsClouds * upKept * share + 0.5f);
		}
	}

	static_assert(kHoleTurnsAMinute >= 1 && kHoleTurnsAMinute <= kMostPulsarTurns, "the gas turns at least once a minute, and no faster than a pulsar may flash");

	// A BLACK HOLE IN A STAR SYSTEM IS DRAWN TO ITS DISTANCE (asked for 2026-12-08: "put this blackhole 50% smaller (further away) ... everything
	// could be twice as far"). A hole for a sun is drawn kHoleWidth wide whatever its distance. In a star system its record gives it a size, so
	// it is drawn by how wide that size looks from the map, against a PICKED CALIBRATION, kHoleCalibrationDegrees: a hole that looks that wide
	// is drawn kHoleWidth wide, exactly as the gold standard was (the first proof map's hole looked 8.5 degrees wide). A disc is drawn by the
	// square root of its width (DiscDrawnFor), so the width goes by the square of the ratio, and the hole's size on the screen by the ratio
	// itself: twice as far, half as big. The ratio is held to a quarter to four times, so a record's size can never draw the hole as a dot or
	// fill the sky with it; a size that is not a number, none, under 0 or not finite draws it at the calibration's width
	double const kHoleCalibrationDegrees = 8.5;
	double const kHoleLeastRatio = 0.25;
	double const kHoleMostRatio = 4.0;

	inline float HoleWidthInASystem(double degrees)
	{
		if (!(degrees > 0.0) || !(degrees < 1.0e30))
		{
			return kHoleWidth;
		}

		double const ratio = degrees / kHoleCalibrationDegrees;
		double const held = (ratio < kHoleLeastRatio) ? kHoleLeastRatio : (ratio > kHoleMostRatio) ? kHoleMostRatio : ratio;

		return kHoleWidth * (float)(held * held);
	}

	// THE BODIES BEHIND A BLACK HOLE ARE DRAWN BEFORE ITS PASS (2026-12-08). A black hole's pass bends the frame as drawn so far and hides what
	// lies behind its shadow (lightHole.psh, lightBend.fxh). So under a hole, a body farther than it is drawn first, into the frame its pass
	// bends and hides, and every nearer body after it, over it: a painter's order, with the hole at its own distance. Under any other sun every
	// body is drawn after its pass, as before. A distance that is not a number is drawn after the pass
	inline bool DrawnBeforeTheSunsPass(double bodyKm, double sunKm, bool sunIsAHole)
	{
		return sunIsAHole && bodyKm > sunKm;
	}

	// How far the gas round a black hole has turned at this many milliseconds on a clock: 0 to just under 1. A turn takes
	// 60000 / kHoleTurnsAMinute milliseconds, rounded down to a whole number, so the turn is the clock's remainder over it, and comes
	// round to exactly 0 however long the clock has run. The largest remainder over the turn is under 1 as a float too: 59,999 over
	// 60,000 is 1 less 1 in 60,000, and a float near 1 is exact to 1 in 16 million
	inline float HoleTurnedAt(unsigned long long milliseconds)
	{
		unsigned long long const oneTurn = 60000ULL / (unsigned long long)kHoleTurnsAMinute;

		return (float)(milliseconds % oneTurn) / (float)oneTurn;
	}

	// THE AIR OF THE WORLD THE MAP STANDS ON (added 2026-12-08 for the AvP port; a proof on the level editor's line, AVPXSYST layout 3). A star
	// system's planet or moon can name its own air (star_system.h, Body::airKind: 0 when none is said, 1 to kAirs for AirOf(airKind - 1), the
	// record's own numbering, which StarSystem::Read holds to those). The sky takes the air of the body the map stands on in place of the air
	// the level's sun record gives, unless the launch words named one (-renderair=, which wins over the level's own choices, as it always
	// has). With none said, or a number past the list, it keeps the level's own air: the sky of today. The lattice's thickness is always the
	// sun record's. Gives back the air (0 to kAirs - 1), or -1 for "the level's own air stands"
	inline int AirOfTheHome(int homeAirKind, bool airByLaunchWords)
	{
		return (!airByLaunchWords && homeAirKind >= 1 && homeAirKind <= kAirs) ? homeAirKind - 1 : -1;
	}

	// A PLANET'S OR A MOON'S AIR AS ITS BALL WEARS IT (added 2026-12-14 for the AvP port: skyBodyLook.fxh BodyWears; the one sum the
	// game's sky and the editor's Sky Map both use). airKind as the star system's record holds it (0 none, 1 to kAirs), tint 0x00RRGGBB (0: the
	// air's own day sky). Into clear (its clear sky's colour, 0 to 1, and 1 for an air), loss (what one thickness takes of red, green and
	// blue, and what its haze lets through: lossInOneAir and raysKept), clouds (their colour; .w is left 0, the caller says whether it has a
	// picture) and *haze (how bright its halo is: HaloLookOf, THE HALO OF ITS AIR, below). All 0 for no air, or an airKind past the list.
	// Ours, picked for the look: the clouds are white, kCloudTinted of the way toward the air's colour.
	// THE WIND: its clouds go round it east at windKmh along its middle, a round of pi times its width: CloudTurnOf gives how far round, 0
	// to under 1, at that many hours. kWindByDefault for a body whose wind isn't said (the record has none yet): ours, a strong jet stream
	float const kCloudTinted = 0.5f;
	float const kHaloBright = 0.5f;
	int const kWindByDefault = 150;

	inline const Air &AirOf(int which);
	inline void HaloLookOf(int airKind, int tint, float look[4], float *bright);   // THE HALO OF ITS AIR, below

	inline void AirLookOf(int airKind, int tint, float clear[4], float loss[4], float clouds[4], float *haze)
	{
		for (int i = 0; i < 4; i++)
		{
			clear[i] = loss[i] = clouds[i] = 0.0f;
		}

		*haze = 0.0f;

		if (airKind < 1 || airKind > kAirs)
		{
			return;
		}

		Air const &air = AirOf(airKind - 1);
		bool const tinted = tint != 0;

		clear[0] = (float)(tinted ? (tint >> 16) & 255 : air.daySky[0]) / 255.0f;
		clear[1] = (float)(tinted ? (tint >> 8) & 255 : air.daySky[1]) / 255.0f;
		clear[2] = (float)(tinted ? tint & 255 : air.daySky[2]) / 255.0f;
		clear[3] = 1.0f;

		for (int colour = 0; colour < 3; colour++)
		{
			loss[colour] = air.lossInOneAir[colour];
			clouds[colour] = 1.0f - kCloudTinted + kCloudTinted * clear[colour];
		}

		loss[3] = air.raysKept;

		float halo[4];
		HaloLookOf(airKind, tint, halo, haze);
	}

	inline float CloudTurnOf(double windKmh, double hours, double sizeKm)
	{
		double const rounds = windKmh * hours / (3.14159265358979 * (sizeKm > 1.0 ? sizeKm : 1.0));

		return IsRealNumber(rounds) ? (float)(rounds - floor(rounds)) : 0.0f;   // a number that is no number, or an endless one, gives 0 (told by its bits)
	}

	inline const Air &AirOf(int which)
	{
		static const Air airs[kAirs] =
		{
			{ "EARTH",   { 1.00f, 1.00f, 1.00f }, { 0.08f, 0.13f, 0.27f }, 1.00f, 0.00f, { 135, 190, 235 }, { 200, 222, 242 }, { 255, 140,  60 }, {  -1,   0,   0 }, 0.0f },
			{ "DUST",    { 1.00f, 1.00f, 1.00f }, { 0.20f, 0.24f, 0.30f }, 0.60f, 0.35f, { 205, 165, 115 }, { 190, 150, 105 }, { 120, 110, 110 }, {  90, 140, 255 }, 0.0f },
			{ "ICE",     { 1.00f, 1.00f, 1.00f }, { 0.08f, 0.13f, 0.27f }, 0.85f, 0.15f, { 185, 210, 235 }, { 232, 238, 244 }, { 255, 205, 150 }, {  -1,   0,   0 }, 1.0f },
			{ "METHANE", { 1.00f, 1.00f, 1.00f }, { 0.10f, 0.16f, 0.34f }, 0.80f, 0.20f, {  90, 190, 170 }, { 215, 195, 125 }, { 205, 115,  50 }, {  -1,   0,   0 }, 0.0f },
			{ "SODIUM",    { 1.00f, 0.88f, 0.60f }, { 0.06f, 0.16f, 0.34f }, 0.90f, 0.10f, { 235, 185,  85 }, { 255, 225, 150 }, { 255,  80,  40 }, { 255, 110,  50 }, 0.0f },
			{ "POTASSIUM", { 0.82f, 0.72f, 1.00f }, { 0.10f, 0.26f, 0.10f }, 0.90f, 0.10f, { 140, 105, 230 }, { 215, 175, 245 }, { 255,  70, 175 }, { 255, 110, 225 }, 0.0f },
			{ "BARIUM",    { 0.72f, 1.00f, 0.78f }, { 0.14f, 0.07f, 0.30f }, 0.90f, 0.10f, {  70, 200, 130 }, { 195, 240, 175 }, { 250, 225,  70 }, { 205, 255, 120 }, 0.0f },
			{ "LITHIUM",   { 1.00f, 0.58f, 0.52f }, { 0.05f, 0.22f, 0.22f }, 0.85f, 0.15f, { 150,  40,  55 }, { 235, 115,  85 }, { 255,  55, 165 }, { 255,  90, 190 }, 0.0f },
			{ "PLANETARY SHIELD", { 0.35f, 0.62f, 1.00f }, { 0.20f, 0.12f, 0.05f }, 1.00f, 0.25f, {  25,  60, 150 }, {  80, 140, 235 }, {  90, 120, 255 }, { 130, 180, 255 }, 0.0f },
			{ "COPPER",    { 0.78f, 0.95f, 1.00f }, { 0.26f, 0.14f, 0.06f }, 0.90f, 0.10f, {  85, 220, 235 }, { 222, 250, 250 }, { 110, 150, 255 }, { 150, 200, 255 }, 0.0f },
			{ "HELIUM",    { 1.00f, 1.00f, 1.00f }, { 0.010f, 0.015f, 0.030f }, 1.00f, 0.00f, {  40,  70, 140 }, {  90, 130, 200 }, { 200, 150, 110 }, {  -1,   0,   0 }, 0.0f },
			{ "NEON",      { 1.00f, 1.00f, 1.00f }, { 0.008f, 0.012f, 0.022f }, 1.00f, 0.00f, {  35,  60, 130 }, {  80, 120, 195 }, { 190, 150, 120 }, {  -1,   0,   0 }, 0.0f },
			{ "ARGON",     { 1.00f, 1.00f, 1.00f }, { 0.050f, 0.085f, 0.170f }, 1.00f, 0.00f, { 110, 165, 225 }, { 185, 210, 238 }, { 255, 165,  90 }, {  -1,   0,   0 }, 0.0f },
			{ "STRONTIUM", { 1.00f, 0.62f, 0.55f }, { 0.05f, 0.24f, 0.26f }, 0.90f, 0.10f, { 215,  45,  40 }, { 250, 130,  90 }, { 255, 170,  60 }, { 255, 200,  90 }, 0.0f },
			{ "CAESIUM",   { 0.72f, 0.74f, 1.00f }, { 0.16f, 0.20f, 0.06f }, 0.90f, 0.10f, {  70,  75, 220 }, { 170, 170, 250 }, { 190,  90, 255 }, { 215, 140, 255 }, 0.0f },
			{ "INDIUM",    { 0.62f, 0.66f, 1.00f }, { 0.22f, 0.20f, 0.05f }, 0.85f, 0.15f, {  45,  30, 150 }, { 110, 100, 215 }, {  60, 200, 255 }, { 120, 225, 255 }, 0.0f },
			{ "CALCIUM",   { 1.00f, 0.78f, 0.55f }, { 0.05f, 0.18f, 0.32f }, 0.90f, 0.10f, { 225, 120,  60 }, { 250, 185, 120 }, { 255,  60,  30 }, { 255,  95,  45 }, 0.0f },
			{ "CE-YAG",        { 0.90f, 1.00f, 0.55f }, { 0.08f, 0.08f, 0.34f }, 0.90f, 0.10f, { 225, 225,  70 }, { 240, 240, 160 }, { 255, 150,  40 }, { 240, 210,  70 }, 0.0f },
			{ "SRAL-EU",       { 0.65f, 1.00f, 0.70f }, { 0.16f, 0.05f, 0.28f }, 0.90f, 0.10f, {  70, 235, 130 }, { 165, 245, 195 }, { 230, 240,  80 }, { 140, 255, 170 }, 0.0f },
			{ "RUBY",          { 1.00f, 0.50f, 0.50f }, { 0.04f, 0.26f, 0.24f }, 0.85f, 0.15f, { 215,  25,  40 }, { 240, 130, 130 }, { 255,  40,  60 }, { 255,  70,  80 }, 0.0f },
			{ "CDSE-QDOT",     { 0.80f, 1.00f, 0.50f }, { 0.12f, 0.05f, 0.34f }, 0.90f, 0.10f, { 150, 230,  60 }, { 205, 245, 155 }, { 255, 140,  40 }, { 230, 240,  80 }, 0.0f },
			{ "HAN-PURPLE",    { 0.78f, 0.65f, 1.00f }, { 0.12f, 0.28f, 0.08f }, 0.90f, 0.10f, { 110,  70, 200 }, { 190, 150, 235 }, { 230,  60, 200 }, { 240, 100, 240 }, 0.0f },
			{ "CHLOROPHYLL",   { 0.70f, 1.00f, 0.65f }, { 0.28f, 0.05f, 0.30f }, 0.90f, 0.10f, {  70, 190,  70 }, { 160, 230, 140 }, { 200,  30,  40 }, { 255,  60,  70 }, 0.0f },
			{ "C60-FULLERENE", { 0.95f, 0.60f, 0.90f }, { 0.08f, 0.30f, 0.10f }, 0.85f, 0.15f, { 120,  70, 130 }, { 190, 120, 180 }, { 255,  40, 180 }, { 255,  90, 210 }, 0.0f },
			{ "TIO2-ZNO",      { 0.95f, 0.98f, 1.00f }, { 0.06f, 0.08f, 0.10f }, 0.55f, 0.55f, { 215, 230, 235 }, { 240, 246, 248 }, { 120, 160, 255 }, { 200, 220, 255 }, 0.0f },
			{ "LN-MOF",        { 1.00f, 0.60f, 0.50f }, { 0.04f, 0.24f, 0.30f }, 0.85f, 0.15f, { 240,  70,  40 }, { 250, 160, 135 }, { 255,  40, 110 }, {  60, 255, 140 }, 0.0f },
			{ "ZNS-PHOSPHOR",  { 0.70f, 1.00f, 0.70f }, { 0.24f, 0.06f, 0.24f }, 0.90f, 0.10f, {  90, 235,  90 }, { 175, 245, 175 }, { 190, 255,  90 }, { 140, 255, 220 }, 0.6f },
			{ "CSI-HFO2",      { 0.85f, 1.00f, 0.70f }, { 0.10f, 0.06f, 0.20f }, 1.00f, 0.25f, { 190, 235, 130 }, { 225, 245, 195 }, {  60, 230, 200 }, { 120, 255, 170 }, 0.0f },
			{ "INGAN-ITO",     { 0.55f, 0.70f, 1.00f }, { 0.26f, 0.18f, 0.04f }, 0.90f, 0.10f, {  50,  90, 245 }, { 150, 175, 250 }, {  60,  40, 200 }, { 150, 110, 255 }, 0.0f },
			{ "O-AIRGLOW",     { 0.75f, 1.00f, 0.70f }, { 0.04f, 0.22f, 0.30f }, 0.90f, 0.10f, { 120, 240,  70 }, { 190, 248, 160 }, { 255,  50,  60 }, { 255,  90,  90 }, 0.0f },
			{ "N2-AURORA",     { 0.80f, 0.72f, 1.00f }, { 0.10f, 0.26f, 0.08f }, 0.90f, 0.10f, {  95,  60, 230 }, { 175, 155, 245 }, { 255, 110, 170 }, { 255, 150, 200 }, 0.0f },
			{ "H-ALPHA",       { 1.00f, 0.66f, 0.82f }, { 0.05f, 0.26f, 0.14f }, 0.90f, 0.10f, { 235,  50,  75 }, { 245, 150, 165 }, { 255,  40,  90 }, { 255,  90, 140 }, 0.0f },
			{ "C2-SWAN",       { 0.70f, 1.00f, 0.88f }, { 0.24f, 0.08f, 0.12f }, 0.90f, 0.10f, {  60, 225, 150 }, { 160, 240, 205 }, {  60, 120, 255 }, { 110, 170, 255 }, 0.0f },
			{ "ALO-TRAIL",     { 0.80f, 0.95f, 1.00f }, { 0.20f, 0.10f, 0.08f }, 0.90f, 0.10f, { 150, 230, 215 }, { 225, 250, 240 }, {  70, 235, 200 }, { 140, 255, 220 }, 0.0f },
			{ "S2-FLAME",      { 0.66f, 0.80f, 1.00f }, { 0.24f, 0.16f, 0.05f }, 0.90f, 0.10f, {  50, 110, 255 }, { 150, 190, 255 }, { 180,  80, 255 }, { 205, 130, 255 }, 0.0f },
			{ "BORATE",        { 0.80f, 1.00f, 0.62f }, { 0.16f, 0.05f, 0.30f }, 0.90f, 0.10f, { 110, 225,  60 }, { 200, 245, 150 }, { 220, 255, 170 }, { 235, 255, 190 }, 0.0f },
			{ "K-ALUM-CR",     { 0.82f, 0.72f, 1.00f }, { 0.10f, 0.26f, 0.10f }, 0.90f, 0.10f, { 185, 145, 235 }, { 225, 200, 248 }, { 255,  70, 175 }, { 255, 110, 225 }, 0.0f },
		};

		return airs[(which < 0 || which >= kAirs) ? 0 : which];
	}

	// THE PLANETARY SHIELD'S NAMES (renamed 2026-12-14, asked that day of the air a pulsar's world is given: "Planetary Shield"; and
	// "Shield is an atmosphere type right, planet with shield doesn't need complex upper atmospheres that's the point"). Until then
	// the air was named PULSAR, and that word stays a second name for it: AirOldName gives it, so the console's AIR PULSAR and a level
	// whose sun record holds the word PULSAR (sun_settings.h, THE RECORD) still pick this air. The capitals are ours, as every air's.
	// A star system keeps a body's air by its place in this list (star_system.h, airKind), and the place is unchanged.
	char const *const kShieldAir = "PLANETARY SHIELD";

	// An air's old name, the one a level's sun record keeps for it: PULSAR for the shield, and its own name for every other air. The
	// record keeps writing PULSAR (ours, 2026-12-14), so its bytes stay as they were and an AvPx from before the rename, which knows
	// no PLANETARY SHIELD, still opens a level saved now with its shield, rather than with Earth's air.
	inline const char *AirOldName(int which)
	{
		char const *const name = AirOf(which).name;

		return (strcmp(name, kShieldAir) == 0) ? "PULSAR" : name;
	}

	// THE SKY'S LOOK ROUND THE SUN AND AT THE HORIZON: ten lines of four numbers for lightSun.psh and lightHole.psh (c11 to c20; the fifth, the jets', and the sixth to the tenth, the lattice's, the clouds', how the sky is drawn and the black hole's, are filled by sun_light.cpp). The sky is filled with
	// one colour, the sky overhead (SkyUnder), and the sun's pass adds the rest on top, since a pass that adds can only brighten:
	//   line 0: which way is up, for the camera (filled in by the caller). Its fourth: the ring's strength
	//   line 1: what the horizon has more than the sky overhead, red green blue
	//   line 2: the colour of the glow round the sun
	//   line 3: the colour of the sun's disc
	//   line 4: a pulsar's jets, the way one of them points, for the camera, and its fourth how bright they are drawn, 0 for no jets
	//           (filled in by the caller, sun_light.cpp; SkyLook leaves this line as it is)
	// star is the star's colour times its strength, 0 to 1 each, and overhead the fill's colour, 0 to 255 each.
	// a sixth line (c16) is the lattice's: its first number is how thick the lattice is, for the haze in the sky (sun_light.cpp fills it)
	// a seventh and an eighth line (c17, c18) are the clouds': two level ways across the ground for the camera, and in each one's
	// fourth number how far the clouds have drifted that way (sunPass.fxh, CLOUDS IN THE LATTICE; sun_light.cpp fills them)
	// a ninth line (c19, added 2026-12-06 for the AvP port) is how the sky is drawn: which kind of bank (SunLight_SetBanksLook), 1 for a
	// second ring round the sun (CargoEffects secondRing), and how far the banks made in the shader have drifted east and north
	// (sun_light.cpp fills it)
	// a tenth line (c20, added 2026-12-06 for the AvP port) is the black hole's, all 0 for any other star: how far its gas has turned,
	// 0 to just under 1 (HoleTurnedAt), the tilt of its ring on the sky (kHoleTilt), how much brighter it is drawn at night (kHoleNightBrighter, 0 by day), and how strongly the sky behind it is
	// bent (kHoleBends), 0 for not at all (sun_light.cpp fills it)
	// an eleventh line (c21, added 2026-12-14) is the edges of the sun's disc, worked out once a frame (DiscEdges, below) and not again for
	// every pixel: the sun's pass was at the 512 slots a ps_3_0 pixel shader may have (sun_light.cpp fills it)
	int const kSkyLookNumbers = 11 * 4;
	int const kSkyLookHole = 9 * 4;   // where the tenth line, the black hole's (c20), starts
	int const kSkyLookDisc = 10 * 4;  // where the eleventh line, the disc's edges (c21), starts

	static_assert(kSkyLookHole + 4 <= kSkyLookNumbers, "the black hole's line is inside the sky's look");
	static_assert(kSkyLookDisc + 4 <= kSkyLookNumbers, "the disc's line is inside the sky's look");

	// THE EDGES OF THE SUN'S DISC (lightSun.psh, DiscEdges; added 2026-12-14). The disc is drawn whole out to kDiscInsideDegrees times its
	// drawn width and fades to nothing at kDiscOutsideDegrees times it. A lattice that spreads the light (its thickness times
	// kDiffuseByThick, up to 1) starts the fade kDiffuseIn of the way in from the inner edge and ends it kDiffuseOut of a width further
	// out. These are sunPass.fxh's own numbers, which its other passes still read there: change both together. The line holds the
	// spreading share (0 to 1), the cosines of the outer and the inner edge, and 1 / (1.0000001 - the outer one), for how far a pixel is
	// from the middle (the least bit over 1, so it is never a division by 0). A thickness that is not a number is taken as 0.
	float const kDiscInsideDegrees = 1.5f;
	float const kDiscOutsideDegrees = 1.8f;
	float const kDiffuseByThick = 0.5f;
	float const kDiffuseIn = 0.4f;
	float const kDiffuseOut = 0.6f;

	inline void DiscEdges(float thickness, float width, float *line)
	{
		float const share = thickness * kDiffuseByThick;
		float const diffuse = (share > 1.0f) ? 1.0f : (share > 0.0f) ? share : 0.0f;
		float const degree = 3.14159265358979f / 180.0f;
		float const outer = cosf(kDiscOutsideDegrees * width * (1.0f + kDiffuseOut * diffuse) * degree);

		line[0] = diffuse;
		line[1] = outer;
		line[2] = cosf(kDiscInsideDegrees * width * (1.0f - kDiffuseIn * diffuse) * degree);
		line[3] = 1.0f / (1.0000001f - outer);
	}
	float const kDiscDimsLow = 0.25f;

	// How far the clouds in a lattice drift in a second, in turns of their picture, each of the two ways: slow, as high cloud is.
	// Each times 1000 must be a whole number (12 and 7): sun_light.cpp takes its clock round every 1000 seconds, and a drift that
	// is not a whole number of turns by then makes the clouds jump
	float const kCloudDriftEast = 0.012f;
	float const kCloudDriftNorth = 0.007f;

	// THE BANKS MADE IN THE SHADER (sunPass.fxh, THE BANKS MADE HERE; added 2026-12-06 for the AvP port) drift on their own squares, these
	// many a second each way: as fast across the sky as the picture's (its turns a second times the 10.87 squares sunPass.fxh's
	// kMadeSquares lays across one width of the picture, whatever kCloudSize is). Every size of them repeats exactly every kMadeBanksRepeat squares,
	// which must be the shader's own (kMadeStep, one over 256), so the drift is kept under it and never jumps
	float const kMadeBanksDriftEast = 0.130f;
	float const kMadeBanksDriftNorth = 0.076f;
	double const kMadeBanksRepeat = 256.0;

	inline void SkyLook(const Air &air, const float *star, float height, const int *overhead, float *look)
	{
		float const low = HowLow(height);
		float const dusk = Twilight(height);
		float const rays = DirectLeft(height) * air.raysKept;
		float left[3];
		float largest = (star[0] > star[1]) ? star[0] : star[1];

		largest = (star[2] > largest) ? star[2] : largest;
		LeftByTheAir(height, air.lossInOneAir, left);

		// THE DISC IS NEVER FADED AS A WHOLE (ruled 2026-12-06: "no alpha on the stars ... the last bright spot is bright until the
		// last minute"). A setting sun does not go dim and see-through: it stays too bright to look at until the ground has hidden
		// the last of it. So the disc takes the air's reddening as a change of colour only: what the air leaves of each colour
		// against the colour it leaves most of, and of its brightness only a little (the kDiscDimsLow power of that most). It is
		// the ground that hides the disc, pixel by pixel, in the shader; the light on the map still fades as before (DirectLeft).
		float mostLeft = (left[0] > left[1]) ? left[0] : left[1];

		mostLeft = (left[2] > mostLeft) ? left[2] : mostLeft;

		// LeftByTheAir never gives 0 (it is e to a power), so nothing is divided by 0; the check is for a made-up air that did
		float const discKeeps = (mostLeft > 0.0f) ? powf(mostLeft, kDiscDimsLow) / mostLeft : 0.0f;

		for (int colour = 0; colour < 3; colour++)
		{
			// the star tints its sky as it does overhead: by its own colour against its largest part
			float const tint = (largest > 0.0f) ? star[colour] / largest : 0.0f;
			float const horizon = ((float)air.horizonByDay[colour] * (1.0f - low) + (float)air.horizonAtSunset[colour] * low) / 255.0f * tint * dusk;
			float const more = horizon - (float)overhead[colour] / 255.0f;
			float const sunsOwn = star[colour] * left[colour];
			float const glow = (air.glowAtSunset[0] < 0) ? sunsOwn : sunsOwn * (1.0f - low) + (float)air.glowAtSunset[colour] / 255.0f * tint * low;

			look[4 + colour] = (more > 0.0f) ? more : 0.0f;
			// the glow outlasts the disc: the sky round a sun just under the horizon is still lit
			look[8 + colour] = glow * air.raysKept * ((rays > dusk) ? rays : dusk);
			look[12 + colour] = sunsOwn * discKeeps * air.raysKept;
		}

		look[3] = air.ring * rays;
		// 1 here; the sky's own call (sun_light.cpp, THE STAR FROM A SHIP) then puts where the horizon's line sits: 0.5 with a ground, 1000 from a ship
		look[7] = 1.0f;
		// The fourth number of the glow's line is 1 for a star that is only a point, which gets a halo, and the fourth of the disc's
		// line is how wide the disc is in times our sun's. Here: no halo, our sun's width. The caller puts the star's own in these two
		// (HOW BIG A STAR LOOKS)
		look[11] = 0.0f;
		look[15] = 1.0f;
	}

	// THE KINDS OF STAR, BY NAME (2026-12-06). A star's real colour is the colour of a body glowing at that star's heat, and seen from
	// space those colours are all pale: the hottest star is only a little bluer than ours. Filmed side by side they could not be told
	// apart, so these colours are the real ones pushed apart by eye: picked for the look, not measured. Our own sun is the real one.
	struct Star
	{
		const char *name;         // as the label on the screen says it
		int red, green, blue;     // the star's colour, 0 to 255
		float width;              // how wide its disc is in the sky, in times our sun's
	};

	// HOW BIG A STAR LOOKS (asked for 2026-12-06: "red dwarves closer, larger"). Every world here gets the daylight ours gets. A cool
	// star gives little light from each patch of itself, so its world must sit close, and the star fills more of the sky. A hot star's
	// world sits far out, and the star is a point. For the same daylight the width goes as (our sun's heat / the star's heat) squared:
	// that much is real, and the heats used are typical ones for each kind (40000 degrees for O, 20000 B, 9000 A, 6500 F, 5800 ours,
	// 4500 K, 3000 M, 3500 for a red giant, 12000 for a white dwarf). A pulsar is 20 kilometres across: a point from anywhere.
	//
	// The table holds those real widths (ruled 2026-12-06: "real thing"). A squashed list, every star a disc as space games draw
	// them, was tried the same night and ruled out.
	// A disc under kSmallestDisc of ours is drawn at that, or it would be less than a pixel with nothing to see: picked, not real. And a
	// star narrower than kPinpointUnder gets a halo round it and a wider glow, as a point too bright to look at has in an eye or a
	// camera (asked for the same day: "the pinpoint ones get a bigger halo like the ice").
	float const kSmallestDisc = 0.15f;

	// EVERY DISC IS DRAWN TWO THIRDS AS WIDE AS FIRST PICKED (asked for 2026-12-06: our sun is "a bit big from what we see from
	// ground", "33% smaller"). The shader draws a width of 1 as 1.5 degrees from the middle to the edge; the real sun is a quarter
	// of a degree, and games draw it larger. With this our sun is 1 degree, and every other star is smaller with it, so they keep
	// their sizes against each other. Only the picture of the disc: how soft a star's shadows are is worked out from its width
	// before this, and stays as it was. Picked for the look.
	float const kDiscDrawn = 2.0f / 3.0f;

	// A DISC IS DRAWN BY THE SQUARE ROOT OF ITS TRUE WIDTH (asked for 2026-12-06: "it doesn't need to be linear"). The stars' true
	// widths in a sky run from a fiftieth of our sun's (a hot blue star from a bare world) to over a hundred times it (a red
	// dwarf from under the thickest lattice). Drawn true to size, the small end is one dot and the large end is the whole sky.
	// So the picture is squeezed: a star four times as wide is drawn twice as wide, one a hundred times as wide ten times. Our
	// sun, width 1, is where the curve is pinned: it is drawn at kDiscDrawn. The label still gives the true distance and size.
	// Only the picture of the disc: the shadows' softness goes by the true width, as before. Picked for the look, not real.
	// A width that is not a number, or under 0, is drawn as nothing.
	inline float DiscDrawnFor(float trueWidth)
	{
		return (trueWidth > 0.0f) ? kDiscDrawn * sqrtf(trueWidth) : 0.0f;
	}
	float const kPinpointUnder = 0.30f;

	// WHAT A CARGO DOES BESIDES ITS COLOUR (asked for 2026-12-06: the lattices are compounds, and a compound is more than the colour
	// of its sky). Each is a share from 0, not at all, to 1:
	//   - ownLight: how much of the sky's light is the cargo's own glow. A sky that only scatters its star's light takes the
	//     star's tint (SkyUnder), so under a red dwarf every such sky leans red. A glow powder turns the light it soaks up into its
	//     own colour, whatever the star's. Real, for the powders named for it.
	//   - afterglow: how much of the day's sky still glows just after the star has set, fading as it sinks further, with a long tail
	//     (A GLOWING AIR'S LONG TAIL). Real for the glow-in-the-dark powders; how long it lasts here is picked.
	//   - sparkle: grains of the sky twinkling, as a crystal that turns one hard ray into one flash of light would. Picked.
	//   - iridescence: rings of changing colour in the banks near the star, as thin clouds of even droplets really show. Picked
	//     for which cargoes have it.
	//   - acrossSky: the colour changing from one side of the sky to the other, for a cargo whose colour depends on the size of
	//     its grains and whose grains are sorted by the wind. The size rule is real; the sorting is invented.
	//   - bears: the thickness of lattice this cargo can bear, in tenfolds (HOW THICK A LATTICE IS), which is how much closer to
	//     its star the world can sit: ten to the power of half of it. What limits a lattice is heat: whatever it stops, it must
	//     send back out to space, not down. So a white powder that turns light back (TIO2-ZNO) bears the most, 3, about 32 times
	//     closer; a white oxide, a coating that turns heat back as window coatings do, and the heavy X-ray stopper bear 2.5; the
	//     glow powders, which take ultraviolet and blue and give half of it back upward as light, 2; dots that bleach, 1.5; a
	//     cargo that mostly soaks light up and warms (RUBY, HAN-PURPLE), 1; the organic ones, which would cook, 0.5; and the thin
	//     glowing gases, which let nearly everything past, 0.3: a colour, hardly a shield. What each cargo does with light is
	//     real; the numbers are picked from that, not worked out (asked for 2026-12-06). 0 is no number of its own.
	//   - secondRing (added 2026-12-06 for the AvP port): 1 for a second ring round the sun, 46 degrees out, outside the first, for a
	//     cargo of crystals (sunPass.fxh, A SECOND RING); 0 for none. It is as strong as the first ring is (the air's ring), so it
	//     shows only where the air has one. A row that doesn't give it has none.
	// A cargo not in the list does none of these: the plain element skies (sodium, barium and the rest) are not in it, and stay
	// the plain coloured skies they were. The list goes by the air's name, so a new row above needs no change here.
	struct CargoEffects
	{
		const char *air;
		float ownLight;
		float iridescence;
		float sparkle;
		float acrossSky;
		float afterglow;
		float bears;
		float secondRing;
	};

	// How many cargoes the list holds
	int const kCargoes = 20;

	// One cargo of the list, 0 to kCargoes - 1; any other number gets a cargo that does nothing
	inline const CargoEffects &CargoOf(int which)
	{
		static const CargoEffects none = { "", 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };
		static const CargoEffects cargoes[] =
		{
			{ "CE-YAG", 0.7f, 0.0f, 0.0f, 0.0f, 0.1f, 2.0f },
			{ "SRAL-EU", 0.8f, 0.0f, 0.0f, 0.0f, 0.9f, 2.0f },
			{ "RUBY", 0.6f, 0.0f, 0.3f, 0.0f, 0.2f, 1.0f },
			{ "CDSE-QDOT", 0.6f, 0.0f, 0.0f, 1.0f, 0.0f, 1.5f },
			{ "HAN-PURPLE", 0.0f, 0.3f, 0.0f, 0.0f, 0.0f, 1.0f },
			{ "CHLOROPHYLL", 0.3f, 0.0f, 0.0f, 0.0f, 0.3f, 0.5f },
			{ "C60-FULLERENE", 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.5f },
			{ "TIO2-ZNO", 0.0f, 0.5f, 0.0f, 0.0f, 0.0f, 3.0f },
			{ "LN-MOF", 0.9f, 0.0f, 0.6f, 0.0f, 0.4f, 2.0f },
			{ "ZNS-PHOSPHOR", 0.8f, 0.0f, 0.5f, 0.0f, 0.7f, 2.0f, 1.0f },
			{ "CSI-HFO2", 0.9f, 0.0f, 1.0f, 0.0f, 0.5f, 2.5f },
			{ "INGAN-ITO", 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 2.5f },
			{ "O-AIRGLOW", 0.9f, 0.0f, 0.0f, 0.0f, 0.7f, 0.3f },
			{ "N2-AURORA", 0.9f, 0.0f, 0.2f, 0.0f, 0.5f, 0.3f },
			{ "H-ALPHA", 0.9f, 0.0f, 0.0f, 0.0f, 0.2f, 0.3f },
			{ "C2-SWAN", 0.8f, 0.0f, 0.0f, 0.0f, 0.1f, 0.3f },
			{ "ALO-TRAIL", 0.6f, 0.3f, 0.0f, 0.0f, 0.3f, 2.5f },
			{ "S2-FLAME", 0.7f, 0.0f, 0.0f, 0.0f, 0.0f, 0.3f },
			{ "BORATE", 0.6f, 0.0f, 0.0f, 0.0f, 0.0f, 0.3f },
			{ "K-ALUM-CR", 0.5f, 0.0f, 0.3f, 0.0f, 0.2f, 1.0f },
		};

		// the count and the list must agree, or a short list would leave a row with no name
		static_assert(sizeof(cargoes) / sizeof(cargoes[0]) == kCargoes, "kCargoes is the length of the cargo list");

		return (which < 0 || which >= kCargoes) ? none : cargoes[which];
	}

	// What the cargo of the air of this name does; a name not in the list, or no name, gets a cargo that does nothing
	inline const CargoEffects &EffectsOf(const char *airName)
	{
		for (int which = 0; airName && which < kCargoes; which++)
		{
			if (strcmp(CargoOf(which).air, airName) == 0)
			{
				return CargoOf(which);
			}
		}

		return CargoOf(-1);
	}

	// A GLOWING AIR'S LONG TAIL (asked 2026-12-14: "can we make the ZnS and other "glowing" atmospheres glow longer ?"). A glow powder
	// does not fade as a fire's embers cool, by the same share every minute, which would leave nothing within the hour: it falls fast at
	// first and then ever more slowly, so a glow-in-the-dark star on a ceiling still shows at three in the morning. That is real: the
	// light comes from charges the day's light parted, and each glows when it meets another, so the fewer are left the slower they meet.
	// The share left after x is then 1 / (1 + x / L), where L is how long it takes to fall to half. Both fades below take that shape: the
	// sky after sunset, with x the degrees the star has sunk and L kAfterglowLasts, and the glow held between a pulsar's flashes
	// (GlowHeld). Until 2026-12-14 both fell as exp(-x / L), which starts falling as fast but leaves a twentieth at 3 L where this
	// leaves a quarter.
	// How many degrees under the horizon the star sinks for an afterglow to fall to half, and how bright a full afterglow starts, as a
	// share of the day sky: both picked
	float const kAfterglowLasts = 30.0f;
	float const kAfterglowBright = 0.5f;

	// A GLOW THAT EACH FLASH REINFORCES (asked for 2026-12-06: "a glow with time to decay that it reinforces"). Under a pulsar a
	// plain sky goes bright and dark with the star. A sky whose cargo has an afterglow holds its light: each flash lifts the glow
	// to the flash, and between flashes it fades in its own time, with a glowing air's long tail (A GLOWING AIR'S LONG TAIL): from a
	// full flash to half in kGlowHolds seconds for a full afterglow, sooner for a lesser one, so the next flash adds to what is left.
	// The fall is worked out from the glow held so far: held / (1 + held x seconds / the time), so the same glow falls the same way
	// whether the frames come often or seldom. held is the glow so far and pulse the star's light
	// now, 0 to 1 each; seconds is how long since held was worked out. With no afterglow, or a time that is no number or under
	// 0, the sky just follows the star. Real for glow powders; the time is picked.
	float const kGlowHolds = 2.5f;

	inline float GlowHeld(float held, float pulse, float seconds, float afterglow)
	{
		if (!(afterglow > 0.0f) || !(seconds >= 0.0f) || !(held >= 0.0f))
		{
			return pulse;
		}

		float const was = (held > 1.0f) ? 1.0f : held;
		float const faded = was / (1.0f + was * seconds / (kGlowHolds * ((afterglow > 1.0f) ? 1.0f : afterglow)));

		return (pulse > faded) ? pulse : faded;
	}

	// How much of a cargo's effects show, 0 to 1: all of them under a lattice of thickness 1 or more, less under a thinner one, and
	// none with no lattice or under the mirror kind. A thickness that is no number shows nothing.
	inline float CargoShows(bool aLattice, bool mirror, float thickness)
	{
		if (!aLattice || mirror || !(thickness > 0.0f))
		{
			return 0.0f;
		}

		return (thickness > 1.0f) ? 1.0f : thickness;
	}

	// The colour to fill the sky with under this star at this height, through this air, with what its cargo does: red green blue,
	// 0 to 255 each. With shows 0 it is SkyUnder exactly.
	inline void SkyWithCargo(Sun const &star, float height, const Air &air, const CargoEffects &does, float shows, int *sky)
	{
		// the cargo's own light keeps its colour whatever the star's: for that share of the sky the star counts as white
		Sun lit = star;
		int largest = (star.red > star.green) ? star.red : star.green;

		largest = (star.blue > largest) ? star.blue : largest;

		float const own = does.ownLight * shows;

		lit.red = (int)((float)star.red + (float)(largest - star.red) * own);
		lit.green = (int)((float)star.green + (float)(largest - star.green) * own);
		lit.blue = (int)((float)star.blue + (float)(largest - star.blue) * own);

		SkyUnder(lit, height, air.daySky, sky);

		// the afterglow: the sky is never darker than this share of its day sky, the same share while the star is up and less as it
		// sinks under the horizon, with a long tail (A GLOWING AIR'S LONG TAIL). It holds at every height, so the dusk sky stops
		// darkening at it and nothing jumps as the star sets.
		if (does.afterglow * shows > 0.0f)
		{
			float const sunk = (height < 0.0f) ? -height : 0.0f;
			float const left = does.afterglow * shows * kAfterglowBright / (1.0f + sunk / kAfterglowLasts);

			for (int colour = 0; colour < 3; colour++)
			{
				int const glows = (int)((float)air.daySky[colour] * left);

				sky[colour] = (glows > sky[colour]) ? glows : sky[colour];
			}
		}
	}

	// HOW THICK A LATTICE IS (asked for 2026-12-06: "calculated atmosphere thickness", "I want fog"). A lattice is a layer from about 60
	// to 100 kilometres up. Its thickness is counted in tenfolds: a lattice of thickness 1 passes a tenth of the star's light, so its
	// world sits the square root of ten (3.16) times closer and still gets our daylight; thickness 2 passes a hundredth, ten times
	// closer; thickness 0 is no lattice. What follows from the thickness:
	//   - THE STAR IS WIDER, by how much closer the world sits. Real. Drawn no wider than kWidestDisc times our sun, because the game
	//     draws our own sun several times its real width and a red dwarf from ten times closer would fill the sky: picked.
	//   - THE SUN GOES OUT ABOVE THE HORIZON. A low sun shines through more of the layer than a high one: at 30 degrees up nearly
	//     twice as much, on the horizon about six times (LatticeCrossed: a thin shell round a world of Earth's size). Each time
	//     more takes another tenth, so under thickness 1 the rays are a fiftieth at 20 degrees and gone at 10. Real, for such a layer.
	//     The disc is drawn fading more slowly than its light does, since an eye still sees a disc a thousand times dimmer: picked.
	//   - THE SKY AND THE LIGHT TAKE MORE OF THE CARGO'S COLOUR, and the shade fills in. Under 1 they are part way from Earth's air to
	//     the lattice's own look; past 1 the colour deepens. Chosen for the look.
	// WHERE THIS CUTS A CORNER: a layer that soaks up nine tenths of ten suns would get hot and glow half of that heat down, and the
	// ground would cook. The real answer is a mirror layer, and under a mirror the sky is a white overcast with no disc to see: that
	// is the "mirror" look below, kept so the two can be compared. The look with a disc needs an invented step: the lattice sheds its
	// heat upward only.
	float const kLatticeHeightKm = 80.0f;
	float const kWorldRadiusKm = 6371.0f;
	float const kThickestLattice = 3.0f;
	float const kWidestDisc = 12.0f;

	inline float HeldThickness(float thick)
	{
		// anything that is not a number counts as no lattice
		return (thick > kThickestLattice) ? kThickestLattice : (thick > 0.0f) ? thick : 0.0f;
	}

	// How many times closer a world sits under a lattice this thick
	inline float CloserUnderThickness(float thick)
	{
		return powf(10.0f, HeldThickness(thick) * 0.5f);
	}

	// How much of the layer a ray from this height above the horizon crosses, against one from straight overhead: 1 to about 6.4
	inline float LatticeCrossed(float height)
	{
		float const high = (height > 90.0f) ? 90.0f : (height > 0.0f) ? height : 0.0f;
		float const along = kWorldRadiusKm * cosf(high * 3.14159265f / 180.0f) / (kWorldRadiusKm + kLatticeHeightKm);

		// along is never 1, since the layer is above the ground, so nothing is divided by 0
		return 1.0f / sqrtf(1.0f - along * along);
	}

	// What the lattice leaves of the sun's rays at this height, against the sun straight overhead: 1 down to nearly nothing
	inline float LeftByTheLattice(float height, float thick)
	{
		return expf(-2.302585f * HeldThickness(thick) * (LatticeCrossed(height) - 1.0f));
	}

	// Whether an air is one of the lattices: its shield takes some of the star's light
	inline bool AirIsALattice(const Air &air)
	{
		return air.through[0] < 1.0f || air.through[1] < 1.0f || air.through[2] < 1.0f;
	}

	// THE HALO OF ITS AIR, SEEN FROM SPACE (added 2026-12-14 for the AvP port; asked that day, relayed: "our shader creates actual fog right,
	// that should be scaled down and reflect on the planets"). The fog the ground sees is the lattice's haze (sunPass.fxh THE LATTICE'S HAZE):
	// as thick as the lattice is, in tenfolds, and lit by the air's horizon. Seen from space, the edge of a ball looks through the most of its
	// air, so a ball wears that fog as a halo just outside its edge:
	//   - ITS THICKNESS, in tenfolds: a lattice's is the one the ground's haze takes with none asked (sun_light.cpp ThicknessNow): what its
	//     cargo bears, else 1 (the ground's 2 under a star that is only a point isn't known for a ball here). An air that is no lattice has
	//     no haze on the ground; its fog is what its dust or haze takes of the rays (raysKept), counted the same way: -log10 of what is kept,
	//     so DUST (0.60) is 0.22 and ICE (0.85) 0.07. A clear air (all kept) still gets kHaloThinnest, a hair-line, as Earth's thin blue
	//     edge is seen from space.
	//   - ITS COLOUR: the air's horizon by day, the colour the ground's haze is lit with; or the air's tint, as its clear sky takes it.
	//   - HOW BRIGHT: what the ground's haze sum hides at the horizon, kHaloEyeSees as the ground's kEyeSees and the horizon's look through
	//     kHaloLimbCrossed times the layer (LatticeCrossed at 0 degrees), times kHaloBright: a thin air faint, a lattice nearly full. Never
	//     under kHaloFaintest of kHaloBright, so a thin air's hair-line is still seen (at 0.015 and no floor, EARTH's was not, in the first stills)
	//   - HOW FAR: out to 1 + kHaloLeast + kHaloByThick x its thickness, in its radii: a thin air a hair-line, the thickest (3) a quarter of
	//     its radius. The real layer is far thinner than any of these (80 km on a world of 6,371): scaled up to be seen, ours.
	// Ours, picked 2026-12-14 for the look: kHaloThinnest, kHaloLeast, kHaloByThick, kHaloFaintest and kHaloBright.
	float const kHaloThinnest = 0.05f;
	float const kHaloLeast = 0.03f;
	float const kHaloFaintest = 0.4f;
	float const kHaloByThick = 0.08f;
	float const kHaloEyeSees = 0.35f;
	float const kHaloLimbCrossed = 6.4f;

	inline float HaloThicknessOf(const Air &air)
	{
		if (AirIsALattice(air))
		{
			float const bears = EffectsOf(air.name).bears;

			return (bears > 0.0f) ? HeldThickness(bears) : 1.0f;
		}

		float const kept = (air.raysKept > 0.001f) ? ((air.raysKept < 1.0f) ? air.raysKept : 1.0f) : 0.001f;
		float const thick = -log10f(kept);

		return (thick > kHaloThinnest) ? thick : kHaloThinnest;
	}

	// HOW MUCH OF THE NIGHT SKY'S STARS AN AIR LETS THROUGH, 0 to 1 (added 2026-12-14 for the AvP port). Asked that day, relayed by the
	// lead, in the words asked: "if the planet doesn't have a thick atmosphere I want to see the stars, I want them to "always be there" no matter
	// the atmosphere at night, thicker/colored atmospheres might not not show them at all but that's ok". The sum is OURS (2026-12-14): a
	// tenth for each thickness the air's halo has (HaloThicknessOf: a lattice by what it bears, any other by the rays its haze keeps), times
	// the mean of what its shield lets through (ours: a coloured lattice takes more). Earth's air keeps 0.89, dust 0.60, a sodium lattice
	// about 0.08, the thickest lattices next to none
	inline float StarsThroughTheAir(const Air &air)
	{
		float const colour = (air.through[0] + air.through[1] + air.through[2]) / 3.0f;
		float const kept = powf(10.0f, -HaloThicknessOf(air)) * colour;

		return (kept > 0.0f) ? ((kept < 1.0f) ? kept : 1.0f) : 0.0f;
	}

	// The halo's colour (.rgb, 0 to 1) and how far it reaches (.w, in the body's radii) into look, and how bright it is into *bright, 0 to
	// 1. airKind and tint as AirLookOf takes them. All 0 for no air, or an airKind past the list
	inline void HaloLookOf(int airKind, int tint, float look[4], float *bright)
	{
		for (int i = 0; i < 4; i++)
		{
			look[i] = 0.0f;
		}

		*bright = 0.0f;

		if (airKind < 1 || airKind > kAirs)
		{
			return;
		}

		Air const &air = AirOf(airKind - 1);
		float const thick = HaloThicknessOf(air);
		bool const tinted = tint != 0;

		look[0] = (float)(tinted ? (tint >> 16) & 255 : air.horizonByDay[0]) / 255.0f;
		look[1] = (float)(tinted ? (tint >> 8) & 255 : air.horizonByDay[1]) / 255.0f;
		look[2] = (float)(tinted ? tint & 255 : air.horizonByDay[2]) / 255.0f;
		look[3] = 1.0f + kHaloLeast + kHaloByThick * thick;
		*bright = kHaloBright * (kHaloFaintest + (1.0f - kHaloFaintest) * (1.0f - powf(10.0f, -thick * kHaloEyeSees * (kHaloLimbCrossed - 1.0f))));
	}

	// The air of a world under this lattice at this thickness, or under its mirror kind. Thickness 1 gives the lattice as its row has
	// it, and an air that is no lattice comes back as it is.
	inline void AirAtThickness(const Air &air, float thick, bool mirror, Air *made)
	{
		*made = air;

		if (!AirIsALattice(air))
		{
			return;
		}

		float const held = HeldThickness(thick);

		if (mirror)
		{
			// a white overcast, a little of the cargo's colour in it, lit from everywhere: hardly any rays, so hardly any shadows
			for (int colour = 0; colour < 3; colour++)
			{
				made->through[colour] = 0.85f + 0.15f * air.through[colour];
				made->daySky[colour] = (int)(0.65f * 225.0f + 0.35f * (float)air.horizonByDay[colour]);
				made->horizonByDay[colour] = (int)(0.65f * 240.0f + 0.35f * (float)air.horizonByDay[colour]);
				made->horizonAtSunset[colour] = (int)(0.5f * (float)made->horizonByDay[colour] + 0.5f * (float)air.horizonAtSunset[colour]);
			}

			made->raysKept = 0.05f;
			made->shadeMore = 1.0f;
			made->ring = 0.0f;
			return;
		}

		if (held < 1.0f)
		{
			// part way from Earth's air to the lattice's own look
			const Air &earth = AirOf(0);

			for (int colour = 0; colour < 3; colour++)
			{
				made->through[colour] = earth.through[colour] + (air.through[colour] - earth.through[colour]) * held;
				made->lossInOneAir[colour] = earth.lossInOneAir[colour] + (air.lossInOneAir[colour] - earth.lossInOneAir[colour]) * held;
				made->daySky[colour] = (int)((float)earth.daySky[colour] + (float)(air.daySky[colour] - earth.daySky[colour]) * held);
				made->horizonByDay[colour] = (int)((float)earth.horizonByDay[colour] + (float)(air.horizonByDay[colour] - earth.horizonByDay[colour]) * held);
				made->horizonAtSunset[colour] = (int)((float)earth.horizonAtSunset[colour] + (float)(air.horizonAtSunset[colour] - earth.horizonAtSunset[colour]) * held);
				// the glow keeps the lattice's colour from half way, and before that is the sun's own, as on Earth
				made->glowAtSunset[colour] = (held >= 0.5f) ? air.glowAtSunset[colour] : earth.glowAtSunset[colour];
			}

			made->raysKept = earth.raysKept + (air.raysKept - earth.raysKept) * held;
			made->shadeMore = earth.shadeMore + (air.shadeMore - earth.shadeMore) * held;
			return;
		}

		// past 1 the colour deepens: the light keeps its strongest part and loses more of the others, the sky likewise, and the
		// haze of the layer fills in more of the shade and passes fewer rays
		float const more = held - 1.0f;
		float largestThrough = (air.through[0] > air.through[1]) ? air.through[0] : air.through[1];
		int largestSky = (air.daySky[0] > air.daySky[1]) ? air.daySky[0] : air.daySky[1];
		int largestHorizon = (air.horizonByDay[0] > air.horizonByDay[1]) ? air.horizonByDay[0] : air.horizonByDay[1];

		largestThrough = (air.through[2] > largestThrough) ? air.through[2] : largestThrough;
		largestSky = (air.daySky[2] > largestSky) ? air.daySky[2] : largestSky;
		largestHorizon = (air.horizonByDay[2] > largestHorizon) ? air.horizonByDay[2] : largestHorizon;

		for (int colour = 0; colour < 3; colour++)
		{
			// every largest is over 0 for a lattice's row, and a row of zeros gives 0 here and not a division by 0
			made->through[colour] = (largestThrough > 0.0f) ? air.through[colour] * powf(air.through[colour] / largestThrough, more) : 0.0f;
			made->daySky[colour] = (largestSky > 0) ? (int)((float)air.daySky[colour] * powf((float)air.daySky[colour] / (float)largestSky, more * 0.7f)) : 0;
			made->horizonByDay[colour] = (largestHorizon > 0) ? (int)((float)air.horizonByDay[colour] * powf((float)air.horizonByDay[colour] / (float)largestHorizon, more * 0.7f)) : 0;
		}

		made->raysKept = air.raysKept * (1.0f - 0.2f * more);
		made->shadeMore = (air.shadeMore + 0.25f * more > 1.0f) ? 1.0f : air.shadeMore + 0.25f * more;
	}

	// DOTS THAT TUNE A SKY (asked for 2026-12-06: "CDSE-QDOT: one lattice whose colour changes with dot size, so a world could tune its
	// sky"). The CDSE-QDOT lattice's cargo is quantum dots: crystals of cadmium selenide a few millionths of a millimetre across, so small
	// that their size, and not what they are made of, sets the colour they glow. That much is real: the smallest glow blue and the
	// largest red, and such dots are made today in every size between. So a world under this lattice picks its sky's colour by picking
	// its dots' size.
	//   - THE NUMBER: 0, the smallest dots, to kLargestDots, the largest. It goes evenly from kSmallestDotsGlow nanometres of light
	//     (blue) to kLargestDotsGlow (red): DotsWavelength. Real dots don't go evenly (the colour moves fastest in the smallest), so the
	//     number is a scale for the colour, picked to be easy to use, and not the dots' real size.
	//   - WHAT CHANGES (AirWithDots): the light let through, the sky overhead and the horizon by day take the colour of that
	//     wavelength (WavelengthColour), and the sunset's two colours the colour kDotsRedderAtSunset nanometres further on, so the
	//     sunset is redder than the day, as every sunset is: picked. Each colour keeps its own darkest and brightest parts (DotsTint),
	//     so the sky stays as bright and as strong in colour as the lattice's own, and only its colour moves.
	//   - WHEN: only for the air named kDotsAir, and only when a size was asked for: -1 is none, and leaves the lattice's own colours.
	//     sun_light.cpp gives the dots' colour to the row before the thickness works on it (SunLight_AirNow), so at thickness 0, no
	//     lattice, the sky is Earth's whatever the dots.
	// ONE NAME FOR THE WHOLE PROGRAM (2026-12-21). The name was an array written here, in a header: each file that includes it got an
	// array of its own, and inline functions (DotsChangeThisAir below, SunSettings::RowOf's table) took its ADDRESS, which then differs
	// from file to file. C++ forbids that (an inline function must be the same in every file), and the editor's build with the
	// sanitizers refused to link it. The words are now a static member of a class template, which C++ makes one object for the
	// whole program even though it is written in a header (an inline variable would do the same, but needs C++17, and the game's
	// Windows build compiles as C++14). kDotsAir holds its address, so every use reads one and the same value.
	template <typename OneForTheProgram = void>
	struct DotsAirName
	{
		static const char words[];
	};

	template <typename OneForTheProgram>
	const char DotsAirName<OneForTheProgram>::words[] = "CDSE-QDOT";

	const char *const kDotsAir = DotsAirName<>::words;
	int const kLargestDots = 100;
	float const kSmallestDotsGlow = 480.0f;
	float const kLargestDotsGlow = 640.0f;
	float const kDotsRedderAtSunset = 40.0f;

	// A dot size as sun_light.cpp keeps it: anything under 0 is none asked for (-1), and anything past kLargestDots is kLargestDots
	inline int HeldDots(int dots)
	{
		return (dots < 0) ? -1 : (dots > kLargestDots) ? kLargestDots : dots;
	}

	// The wavelength the dots of this size glow at, in nanometres. A size outside 0 to kLargestDots counts as the nearest end
	inline float DotsWavelength(int dots)
	{
		int const held = (dots < 0) ? 0 : (dots > kLargestDots) ? kLargestDots : dots;

		return kSmallestDotsGlow + (kLargestDotsGlow - kSmallestDotsGlow) * (float)held / (float)kLargestDots;
	}

	// THE COLOUR OF ONE WAVELENGTH, red green blue 0 to 1 each, into rgb. AN APPROXIMATION: the visible spectrum drawn as six straight
	// pieces (violet, blue, cyan, green, yellow to orange, red), the way it is commonly drawn, with no account of how an eye or a screen
	// really sees each one. It tells a blue from a green from a red; it is not a measurement. Its largest part is always 1 and one part
	// is always 0. Outside 380 to 780 nanometres, and for anything that is not a number, it gives black.
	inline void WavelengthColour(float nm, float *rgb)
	{
		rgb[0] = 0.0f;
		rgb[1] = 0.0f;
		rgb[2] = 0.0f;

		// something that is not a number fails both tests, so it is black too
		if (!(nm >= 380.0f && nm <= 780.0f))
		{
			return;
		}

		if (nm < 440.0f)
		{
			// violet: blue, with red going out
			rgb[0] = (440.0f - nm) / 60.0f;
			rgb[2] = 1.0f;
		}
		else if (nm < 490.0f)
		{
			// blue, with green coming in
			rgb[1] = (nm - 440.0f) / 50.0f;
			rgb[2] = 1.0f;
		}
		else if (nm < 510.0f)
		{
			// cyan, with blue going out
			rgb[1] = 1.0f;
			rgb[2] = (510.0f - nm) / 20.0f;
		}
		else if (nm < 580.0f)
		{
			// green, with red coming in
			rgb[0] = (nm - 510.0f) / 70.0f;
			rgb[1] = 1.0f;
		}
		else if (nm < 645.0f)
		{
			// yellow and orange, with green going out
			rgb[0] = 1.0f;
			rgb[1] = (645.0f - nm) / 65.0f;
		}
		else
		{
			// red
			rgb[0] = 1.0f;
		}
	}

	// A colour that takes another's colour, hue (WavelengthColour's: largest part 1, one part 0), but keeps its own darkest and brightest
	// parts: each part goes as far from the darkest to the brightest as hue's part says. was and made can be the same
	inline void DotsTint(const float *was, const float *hue, float *made)
	{
		float darkest = was[0];
		float brightest = was[0];

		for (int colour = 1; colour < 3; colour++)
		{
			darkest = (was[colour] < darkest) ? was[colour] : darkest;
			brightest = (was[colour] > brightest) ? was[colour] : brightest;
		}

		for (int colour = 0; colour < 3; colour++)
		{
			made[colour] = darkest + (brightest - darkest) * hue[colour];
		}
	}

	// The same for a colour in whole numbers, 0 to 255 each
	inline void DotsTintWhole(const int *was, const float *hue, int *made)
	{
		int darkest = was[0];
		int brightest = was[0];

		for (int colour = 1; colour < 3; colour++)
		{
			darkest = (was[colour] < darkest) ? was[colour] : darkest;
			brightest = (was[colour] > brightest) ? was[colour] : brightest;
		}

		for (int colour = 0; colour < 3; colour++)
		{
			made[colour] = darkest + (int)((float)(brightest - darkest) * hue[colour] + 0.5f);
		}
	}

	// Whether the dots change this air: it is the dots' lattice, and a size was asked for
	inline bool DotsChangeThisAir(const Air &air, int dots)
	{
		return dots >= 0 && air.name != 0 && strcmp(air.name, kDotsAir) == 0;
	}

	// The air of the dots' lattice with dots of this size, into made (DOTS THAT TUNE A SKY above). Any other air, or no size asked for
	// (under 0), comes back as it is
	inline void AirWithDots(const Air &air, int dots, Air *made)
	{
		*made = air;

		if (!DotsChangeThisAir(air, dots))
		{
			return;
		}

		float const glow = DotsWavelength(dots);
		float byDay[3];
		float atSunset[3];

		WavelengthColour(glow, byDay);
		WavelengthColour(glow + kDotsRedderAtSunset, atSunset);
		DotsTint(air.through, byDay, made->through);
		DotsTintWhole(air.daySky, byDay, made->daySky);
		DotsTintWhole(air.horizonByDay, byDay, made->horizonByDay);
		DotsTintWhole(air.horizonAtSunset, atSunset, made->horizonAtSunset);

		// a glow whose red part is -1 is the sun's own colour (Air), which the dots leave as it is
		if (air.glowAtSunset[0] >= 0)
		{
			DotsTintWhole(air.glowAtSunset, atSunset, made->glowAtSunset);
		}
	}

	// THE WIDEST SHADOW EDGE (added 2026-12-06 for the AvP port). A shadow's edge is as soft as the star is wide (shaders/sunLook.fxh, A
	// STAR'S OWN SIZE), but it is drawn from sixteen spots, and spread too far apart they leave lit gaps: a thin pole's shadow falls in
	// pieces. So the edges widen with the star up to this width, times our sun's, and no further; the star's disc is still drawn its own
	// size. Under a lattice that holds back a K star (5.2), a red giant (8.5) and a red dwarf (11.7); no bare star is as wide. Picked from
	// a device proof, not seen on a star: of the widths tried, the widest whose bands and gaps, measured square to the edge, are no worse
	// than the four by four spots showed at a red dwarf's 3.7 (5.5 was worse)
	float const kWidestShadowEdge = 5.0f;

	int const kStars = 9;

	inline const Star &StarNumber(int which)
	{
		static const Star stars[kStars] =
		{
			{ "O, THE HOTTEST, BLUE",  90, 120, 255, 0.02f },
			{ "B, BLUE-WHITE",        130, 165, 255, 0.08f },
			{ "A, WHITE",             190, 210, 255, 0.40f },
			{ "F, YELLOW-WHITE",      255, 250, 235, 0.80f },
			{ "G, OUR SUN",           255, 237, 222, 1.00f },
			{ "K, ORANGE",            255, 190, 110, 1.65f },
			{ "M, A RED DWARF",       255, 120,  60, 3.70f },
			{ "A RED GIANT",          255,  80,  40, 2.70f },
			{ "A WHITE DWARF",        240, 245, 255, 0.23f },
		};

		return stars[(which < 0 || which >= kStars) ? 0 : which];
	}

	// HOW FAR, HOW WIDE, IN KILOMETRES (asked for 2026-12-06, for the label: "x.yz^x km away", a number times a power of ten). How far from each
	// named star a bare world sits to get our daylight, in times our own distance from the sun: the square root of how many times
	// brighter than the sun the star is. Typical figures for each kind, from memory and good to about a factor of 3. The same
	// order as the stars above. A pulsar is its own case: only the rare, strongly magnetic kind lights a world at all, from about
	// kPulsarAway, and it is kPulsarAcrossKm across.
	inline float StarAway(int which)
	{
		static const float away[kStars] = { 300.0f, 28.0f, 6.0f, 1.7f, 1.0f, 0.55f, 0.1f, 17.0f, 0.03f };

		return away[(which < 0 || which >= kStars) ? 4 : which];
	}

	float const kPulsarAway = 5.0f;
	float const kPulsarAcrossKm = 20.0f;
	float const kSunAwayKm = 149600000.0f;    // from our world to our sun
	float const kSunAcrossKm = 1392000.0f;    // our sun, side to side

	// How far the star is from a world that sits this many times closer than a bare one would (1 with no lattice), in kilometres
	inline float StarAwayKm(float bareAway, float closer)
	{
		return bareAway * kSunAwayKm / ((closer > 1.0f) ? closer : 1.0f);
	}

	// How wide the star itself is, in kilometres: a star as wide in a bare world's sky as our sun (width 1) and as far away is
	// our sun's size, and it is wider by its width in that sky and by how much further off the bare world sits
	inline float StarAcrossKm(float bareWidth, float bareAway)
	{
		return bareWidth * bareAway * kSunAcrossKm;
	}

	// A number of kilometres as a number from 1 to 10 times a power of ten: 150 million gives tenths 15 and power 8, for 1.5 times
	// 10^8. One figure after the point is all these rough sizes can bear. Under one kilometre, or no number: both 0.
	inline void InPowersOfTen(float km, int *tenths, int *power)
	{
		*tenths = 0;
		*power = 0;

		if (!(km >= 1.0f) || !(km < 1.0e30f))
		{
			return;
		}

		*power = (int)floorf(log10f(km));
		*tenths = (int)(km / powf(10.0f, (float)*power) * 10.0f + 0.5f);

		// 9.96 rounds to 10.0, which is 1.0 of the next power; and a sum a hair under its own power is held to 1.0
		if (*tenths >= 100)
		{
			*tenths = 10;
			*power += 1;
		}

		if (*tenths < 10)
		{
			*tenths = 10;
		}
	}

	// A BLACK HOLE (asked for 2026-12-06: a black hole with its ring of gas as a kind of star, "time-warping distortions and spinning
	// disks", the huge, slow, "gentle" kind). A hole is matter fallen so far into itself that nothing, light included, comes back out
	// from inside its edge (the event horizon). What is seen is its shadow, a black disc wider than the edge, because light that
	// passes close is bent round it and falls in, and round the shadow the gas circling down into it, heated by its own rubbing until
	// it glows. Two real kinds are worked out here, and the game shows the first. Every figure is from memory, not looked up, and the
	// sums are the plain textbook ones (a thin ring, no correction for how the hole bends its own light), good to about a factor of 2:
	//   - THE HUGE ONE (kHugeHole), shown: a hundred million suns' mass, turning nearly as fast as a hole can (spin 0.99), with a
	//     quiet, thin ring fed little gas. A hole this big lives only at the heart of a galaxy. It is "gentle": the stretch across a
	//     body near it falls as the square of the hole's mass (2 G M d / r^3 at its edge), so across a person at its edge it is two
	//     millionths of a metre a second each second, where at the small one's edge it is 200 million and tears them apart. So a world
	//     can circle it close.
	//   - THE SMALL ONE (kSmallHole): ten suns' mass, what a big star leaves when it dies, pulling gas off a star beside it (with the
	//     jets such a pair throws out, a microquasar). Fed hard, its ring is millions of degrees and its light mostly X-rays. A world
	//     gets our daylight from it only hundreds of times our distance away, where the hole and its ring are one point of light.
	// THE SUMS, in G M / c^2, the length that measures a hole (kKmPerSunOfHole for each sun's mass; G is the constant of gravity, M
	// the mass, c light's speed):
	//   - THE EDGE is 2 (1 + sqrt(1 - spin^2)) across: 4 for a hole that doesn't turn (2 G M / c^2 each side), 2.28 at spin 0.99.
	//   - THE SHADOW is 2 sqrt(27) = 10.39 across for a hole that doesn't turn, 2.6 times its edge; a fast turner's is about as wide,
	//     its round a little flattened on one side. It is the width the label gives: the edge itself can't be seen.
	//   - THE RING'S INNER EDGE is the closest orbit gas can keep, by the standard sum for a turning hole: 6 for a hole that doesn't
	//     turn, 1.45 for one at spin 0.99 circled the way it turns. Gas there goes round at half light's speed for the first, 0.6 for
	//     the second.
	//   - HOW HOT: a thin ring's heat goes as T^4 = 3 G M Mdot / (8 pi sigma r^3) (1 - sqrt(inner / r)), Mdot the gas it is fed each
	//     second and sigma the constant of glowing heat. It is hottest a little out from its inner edge (at 49/36 of it) and cools
	//     outward as r^(-3/4). The huge one fed 1.6 million million tonnes a second (two thirds of our moon a year), four
	//     hundred-millionths of the most it could take in (the Eddington limit), is 4,000 K at its hottest, gold-white, and 2,000 K,
	//     orange-red, at 5.4 times its inner edge (1.44 to 7.8 times our distance from the sun): a gold ring is real for one this
	//     quiet. Fed that little, real gas tends to puff up hot and faint instead of lying in a thin ring: the thin quiet ring is the
	//     step that is picked. The small one, fed a sixth of the most it could take, is 5 million K at its hottest, blue-white to see
	//     and X-rays mostly, and cools to 5,000 K only 26,000 times further out.
	//   - HOW BRIGHT, and so how far a bare world sits (away): both faces give G M Mdot / (2 inner), 130,000 suns' light for the huge
	//     one and 54,000 for the small one, so our daylight is the square root of that many times our distance away: 360 and 232.
	//     From 360 the huge one's shadow is 1.6 degrees wide, three times our sun; from under a lattice of thickness 3, 11.4 times our
	//     distance, it is 52 degrees wide, and the world is still outside its ring.
	//   - THE SIDE COMING TOWARD US: light from gas coming toward us at speed v is seen at 1 / (gamma (1 - v cos)) times
	//     its own frequency, and brighter by about the cube of that. Edge on at half light's speed (the small one's inner edge): 1.73
	//     times the frequency and 5.2 times as bright on the side coming toward us, 0.58 and a fifth as bright on the side going away,
	//     27 times between them. At 0.6 (the huge one's): 1.99 and 7.9 times, 0.50 and an eighth, 62 between. A glowing body seen
	//     shifted looks like one at the shifted heat: the huge one's gold 4,000 K, where it goes round at 0.58, looks 7,700 K (white)
	//     on the coming side and 2,100 K (orange-red) on the going side. The hole's own pull reddens all of it as well, most near the
	//     inner edge (CLOCKS); the picture leaves that out.
	//   - CLOCKS (HoleClockRate): on a world circling at r, the way the hole turns, one second passes for every (r^1.5 + spin) /
	//     (r^0.75 sqrt(r^1.5 - 3 sqrt(r) + 2 spin)) seconds far away. At the huge one's daylight distance, 364, a clock runs at 0.996
	//     of a far one; under a lattice of thickness 3, at 11.5, at 0.867, so a year there is 421 days far away. At the ring's inner
	//     edge it runs at a sixth.
	// WHAT ITS LIGHT DOES TO A LATTICE: a sparkling cargo's sky is the air glowing where hard rays hit it (sunPass.fxh, THE AIR
	// ITSELF GLOWS). The small one's ring gives X-rays from all round and steadily, so the glow is as along a pulsar's beam, over the
	// whole sky with no band to sweep. The huge one's quiet ring gives visible light, and only the faint hot gas over it gives X-rays
	// (every quiet galaxy core gives a little), so the glow is left as under any star with no beams. A cargo's own light,
	// afterglow, rings, second ring and colour across the sky do as under any star: none of them needs hard rays. What is real
	// and what is picked is in AvP-docs, game/sun-lattice-cut-corners.md, A BLACK HOLE. The bent ring and the shadow on the screen are
	// drawn by hand to look like this, not traced ray by ray, and not drawn to size: the disc's width is picked for the look (A BLACK
	// HOLE FOR A SUN, kHoleWidth), where the real shadow is 3 times our sun's width from a bare world and 96 times from under a
	// lattice of thickness 3.
	// Only what the game or its test reads is code. The game: the label's name, distance, width (HoleShadowAcrossKm) and clocks
	// (HoleClockRateAt), from the mass, the spin and the distance. The test: the ring's two heats and where it ends, from which
	// sun_sums_test works the distance the label gives and the ring's two heats. lightHole.psh's gas (kGasHot, kGasCool) takes redder
	// colours than those heats give: those of 3000 and 1500 degrees, picked for the look (A BLACK HOLE FOR A SUN, kHoleTurnsAMinute).
	// The colours themselves and how much a lattice's air glows under each hole are in the doc, with their sums.
	float const kKmPerSunOfHole = 1.477f;    // G M / c^2 for one sun's mass, in kilometres

	struct Hole
	{
		const char *name;        // the star's name on the label
		float suns;              // its mass, in our sun's
		float spin;              // how fast it turns: 0 not at all, up to 1, as fast as a hole can
		float hottest;           // its ring at its hottest, near the inner edge, in kelvin
		float coolest;           // and at the outer edge drawn, in kelvin
		float outerEdge;         // where the ring drawn ends, in times its inner edge
		float away;              // how far a bare world sits for our daylight, in times our distance from the sun
	};

	int const kHoles = 2;
	int const kHugeHole = 0;
	int const kSmallHole = 1;

	// One of the two holes; any other number gets the huge one, the one shown
	inline const Hole &HoleOf(int which)
	{
		static const Hole holes[kHoles] =
		{
			{ "A BLACK HOLE",  1.0e8f, 0.99f, 4000.0f, 2000.0f,     5.4f, 360.0f },
			{ "A MICROQUASAR", 10.0f,  0.0f,  5.0e6f,  5000.0f, 26000.0f, 232.0f },
		};

		return holes[(which < 0 || which >= kHoles) ? kHugeHole : which];
	}

	// A spin held to 0 to 1; one that is no number counts as 0
	inline float HeldSpin(float spin)
	{
		return (spin > 1.0f) ? 1.0f : (spin > 0.0f) ? spin : 0.0f;
	}

	// How far across its shadow is, in kilometres: the width the label gives (THE SUMS above, THE SHADOW)
	inline float HoleShadowAcrossKm(const Hole &hole)
	{
		return 2.0f * sqrtf(27.0f) * kKmPerSunOfHole * hole.suns;
	}

	// How fast a clock runs on a world circling the hole at r, in G M / c^2, the way the hole turns, against a clock far away: 0 to 1
	// (THE SUMS above, CLOCKS). Inside the closest circle that even light can keep there is no orbit, and that, or an r that is no
	// number or not over 0, gives 0. Far enough away it is 1
	inline float HoleClockRate(float r, float spin)
	{
		if (!(r > 0.0f))
		{
			return 0.0f;
		}

		if (r > 1.0e12f)
		{
			return 1.0f;
		}

		float const a = HeldSpin(spin);
		float const root = sqrtf(r);
		float const r32 = r * root;
		float const under = r32 - 3.0f * root + 2.0f * a;

		if (!(under > 0.0f))
		{
			return 0.0f;
		}

		// r^0.75 is the square root of r times the square root of that
		float const rate = root * sqrtf(root) * sqrtf(under) / (r32 + a);

		return (rate > 1.0f) ? 1.0f : rate;
	}

	// How fast a clock runs on a world that sits this many times closer to the hole than a bare one would (1 with no lattice)
	inline float HoleClockRateAt(const Hole &hole, float closer)
	{
		return HoleClockRate(StarAwayKm(hole.away, closer) / (kKmPerSunOfHole * hole.suns), hole.spin);
	}

	// The colour a pulsar is given in the films: a named star only while it flashes
	int const kPulsarRed = 120;
	int const kPulsarGreen = 150;
	int const kPulsarBlue = 255;

	// THE SHOW OF SUNS (asked for 2026-12-05 and put in this order 2026-12-06: "a weird star then our sun under a lattice atmosphere,
	// then another weird star, then our sun under another lattice"). One arc from dawn to dusk under each of these, one after another
	// with no night between. Since the same night ("one test is the star as we could survive it ... and next is us shielded by a
	// lattice"): each strange star bare, from as far off as a world could live, then the same star from under a lattice, closer and
	// bigger; then our own sun under each lattice, and through each plain air.
	struct ShowSun
	{
		const char *name;         // said in the log, and on the screen, when its arc begins
		int star;                 // which of the kinds of star (StarNumber), or kShowPulsar
		const char *air;          // the air's name, as AIR takes it
		int pulsarTurns;          // how many times a minute it flashes, 0 for a steady star
	};

	int const kShowPulsar = -1;
	int const kShowSuns = 30;

	// The show's clock: each arc runs from an hour before sunrise to an hour after sunset, as minutes after midnight
	int const kShowArcStarts = 5 * 60;
	int const kShowArcEnds = 19 * 60;

	inline const ShowSun &ShowSunNumber(int which)
	{
		static const ShowSun suns[kShowSuns] =
		{
			{ "A RED GIANT, BARE", 7, "EARTH", 0 },
			{ "A RED GIANT FROM UNDER A SODIUM LATTICE", 7, "SODIUM", 0 },
			{ "AN O STAR, BARE", 0, "EARTH", 0 },
			{ "AN O STAR FROM UNDER A COPPER LATTICE", 0, "COPPER", 0 },
			{ "A RED DWARF, BARE", 6, "EARTH", 0 },
			{ "A RED DWARF FROM UNDER A LITHIUM LATTICE", 6, "LITHIUM", 0 },
			{ "A WHITE DWARF, BARE", 8, "EARTH", 0 },
			{ "A WHITE DWARF FROM UNDER A POTASSIUM LATTICE", 8, "POTASSIUM", 0 },
			{ "A PULSAR, BARE", kShowPulsar, "EARTH", 20 },
			{ "A PULSAR FROM UNDER ITS LATTICE", kShowPulsar, kShieldAir, 20 },
			{ "A K STAR, BARE", 5, "EARTH", 0 },
			{ "A K STAR FROM UNDER A BARIUM LATTICE", 5, "BARIUM", 0 },
			{ "A B STAR, BARE", 1, "EARTH", 0 },
			{ "A B STAR FROM UNDER A COPPER LATTICE", 1, "COPPER", 0 },
			{ "AN A STAR, BARE", 2, "EARTH", 0 },
			{ "AN A STAR FROM UNDER A POTASSIUM LATTICE", 2, "POTASSIUM", 0 },
			{ "AN F STAR, BARE", 3, "EARTH", 0 },
			{ "AN F STAR FROM UNDER A SODIUM LATTICE", 3, "SODIUM", 0 },
			{ "OUR SUN, EARTH'S AIR", 4, "EARTH", 0 },
			{ "OUR SUN FROM UNDER A SODIUM LATTICE", 4, "SODIUM", 0 },
			{ "OUR SUN FROM UNDER A POTASSIUM LATTICE", 4, "POTASSIUM", 0 },
			{ "OUR SUN FROM UNDER A BARIUM LATTICE", 4, "BARIUM", 0 },
			{ "OUR SUN FROM UNDER A LITHIUM LATTICE", 4, "LITHIUM", 0 },
			{ "OUR SUN FROM UNDER A COPPER LATTICE", 4, "COPPER", 0 },
			{ "OUR SUN, HELIUM FOR NITROGEN", 4, "HELIUM", 0 },
			{ "OUR SUN, NEON FOR NITROGEN", 4, "NEON", 0 },
			{ "OUR SUN, ARGON FOR NITROGEN", 4, "ARGON", 0 },
			{ "OUR SUN, ICE CRYSTALS IN THE AIR", 4, "ICE", 0 },
			{ "OUR SUN, METHANE", 4, "METHANE", 0 },
			{ "OUR SUN, DUST", 4, "DUST", 0 },
		};

		return suns[(which < 0 || which >= kShowSuns) ? 0 : which];
	}

	// A PULSAR'S JETS (asked for 2026-12-06: "draw the damn jets spinning ... far in the sky"). A pulsar throws two beams out of its
	// two magnetic ends, opposite each other, and as the star turns they sweep round like a lighthouse's. The beams go round a cone,
	// kJetFromAxis degrees off the line the star spins about, and that line is set so that once a turn one beam points straight at
	// this world. The other beam never does. That a pulsar has two beams that sweep is real; beams bright enough to see from the
	// side are for the look.
	// WHEN IT FLASHES (ruled 2026-12-06: "they flash when they are perpendicular"). A real pulsar is seen to flash at the moment
	// its beam points at us. In the game that is the moment the drawn beams are at their shortest, so the flash looked a quarter
	// turn off from the beams. Here the flash (PulseAt) comes when the beams lie square across our view, at their longest on the
	// sky: for the look, and not how a real one is seen. kJetAcrossAtFlash is how far round its turn the beam is from pointing at
	// us at that moment: the one place on its cone, kJetFromAxis off the spin's line, where it is square to the way to us.
	// toStar is the way to the star, turned is how far through its turn it is, 0 to 1, and jet gets the way one beam points, from the
	// star (the other points the opposite way). Each is three numbers of length 1.
	// ITS LEAN (added 2026-12-14): lean, in degrees, tips the line the star spins about that much farther from the way to this world, about
	// the same side line, so its beams sweep a cone that passes lean degrees off this world instead of through it. It is the pulsar's own
	// axis tilt in the record (star_system.h kAxisTiltAt, -180 to 180). 0 is the look above, the very same numbers
	float const kJetFromAxis = 50.0f;
	float const kJetAcrossAtFlash = 0.3743f;

	inline void JetWay(const float *toStar, float turned, float *jet, float lean = 0.0f)
	{
		float const degree = 3.14159265f / 180.0f;
		float const toUs[3] = { -toStar[0], -toStar[1], -toStar[2] };

		// any line square to the way to the star: the spin's line is tipped about it
		float const other[3] = { (fabsf(toStar[1]) < 0.9f) ? 0.0f : 1.0f, (fabsf(toStar[1]) < 0.9f) ? 1.0f : 0.0f, 0.0f };
		float side[3] = { toStar[1] * other[2] - toStar[2] * other[1], toStar[2] * other[0] - toStar[0] * other[2], toStar[0] * other[1] - toStar[1] * other[0] };
		float const sideLength = sqrtf(side[0] * side[0] + side[1] * side[1] + side[2] * side[2]);

		// a way to the star with no length has no jets, and nothing is divided by 0
		if (sideLength < 0.0001f)
		{
			jet[0] = 0.0f;
			jet[1] = 0.0f;
			jet[2] = 0.0f;
			return;
		}

		side[0] /= sideLength;
		side[1] /= sideLength;
		side[2] /= sideLength;

		// the third line of the three, square to both
		float const third[3] = { side[1] * toUs[2] - side[2] * toUs[1], side[2] * toUs[0] - side[0] * toUs[2], side[0] * toUs[1] - side[1] * toUs[0] };
		float const cosine = cosf(kJetFromAxis * degree);
		float const sine = sinf(kJetFromAxis * degree);
		// the spin line's angle from the way to this world: the cone's own half-width, and its lean past that
		float const tipCosine = cosf((kJetFromAxis + lean) * degree);
		float const tipSine = sinf((kJetFromAxis + lean) * degree);

		// as the flash peaks the beam is kJetAcrossAtFlash of a turn round from pointing at this world, which is square across our view
		float const angle = (turned - kPulseRise + kJetAcrossAtFlash) * 360.0f * degree;

		for (int part = 0; part < 3; part++)
		{
			float const spin = toUs[part] * tipCosine + third[part] * tipSine;
			float const out = toUs[part] * tipSine - third[part] * tipCosine;

			jet[part] = spin * cosine + (out * cosf(angle) + side[part] * sinf(angle)) * sine;
		}
	}

	// THE SUN BY THE CLOCK, TO A FRACTION OF A DEGREE: SunByTheClock's sums with nothing rounded, for a day that runs by itself
	// (SunLight_RunDay), so the sun moves smoothly. minutes is minutes after midnight and may hold a fraction.
	inline void SunByTheClockExact(double minutes, int latitude, float *direction, float *height)
	{
		double const degree = 3.14159265358979 / 180.0;
		double const turned = (minutes / 60.0 - 12.0) * 15.0 * degree;
		double const where = (double)latitude * degree;
		double const up = cos(where) * cos(turned);
		double const east = -sin(turned);
		double const north = -sin(where) * cos(turned);
		double const clamped = (up > 1.0) ? 1.0 : (up < -1.0) ? -1.0 : up;
		double bearing = atan2(east, north) / degree;

		if (bearing < 0.0)
		{
			bearing += 360.0;
		}

		*height = (float)(asin(clamped) / degree);
		*direction = (float)bearing;
	}

	// THE SHORTEST DAY (added 2026-12-06 for the AvP port). A running day's sums divide by how many seconds it lasts, and the show of suns
	// makes an int of what comes out (sun_light.cpp, PlaceTheSunNow): the shorter the day, the sooner that passes the largest int there
	// is, and C++ leaves what happens then undefined. At kShortestDaySeconds it takes about 400 years of one level left running. Every
	// word that sets a day going already takes 10 seconds at the least (SUNDAY, SUNSHOW, -rendersunday=, -rendersunshow=, a level's
	// day_seconds), and SunLight_RunDay holds the day to it as well, so a caller still to come can't go under it.
	float const kShortestDaySeconds = 10.0f;

	// How long a running day lasts, as SunLight_RunDay keeps it: 0 or less stops the day (0), a day shorter than kShortestDaySeconds
	// lasts that long, and any longer one is kept as it is. Written so a number that is not a number gets 0
	inline float HeldDaySeconds(float secondsADay)
	{
		return (secondsADay > 0.0f) ? ((secondsADay < kShortestDaySeconds) ? kShortestDaySeconds : secondsADay) : 0.0f;
	}

	// The way TO the sun from anywhere in the level, one unit long, in the world. The game's y grows DOWNWARD, so a sun in the sky has a
	// negative y here
	inline void WayToSun(float direction, float height, float *way)
	{
		float const degree = 3.14159265f / 180.0f;
		float const around = direction * degree;
		float const up = height * degree;

		way[0] = sinf(around) * cosf(up);
		way[1] = -sinf(up);
		way[2] = cosf(around) * cosf(up);
	}

	// THE SUN'S VIEW OF THE LEVEL. Three lines of four numbers, each used as (x y z 1) of a place in the world times the line:
	//   line 0: how far ACROSS the shadow picture the place is, from -1 at one edge to +1 at the other
	//   line 1: how far UP it, the same way
	//   line 2: how far ALONG the sun's rays it is, from 0 at the first thing a ray could meet to 1 at the last
	// It is fitted to the level's box (the smallest and largest x, y and z of its walls), so the whole level is in the picture, and nothing
	// here shrinks with distance: that is what rays running side by side means. *deep is how many world units line 2's 0 to 1 covers, and
	// *across how many units one whole picture width covers (the larger of its two sides).
	inline void SunView(const float *wayToSun, const float *boxLow, const float *boxHigh, float *lines, float *deep, float *across)
	{
		// along the rays: away from the sun
		float const along[3] = { -wayToSun[0], -wayToSun[1], -wayToSun[2] };

		// Two directions square to the rays and to each other. The first comes from crossing the rays with the world's z, or with its x
		// when the rays run almost along z, where that cross would have no length to speak of.
		float const other[3] = { (fabsf(along[2]) > 0.9f) ? 1.0f : 0.0f, 0.0f, (fabsf(along[2]) > 0.9f) ? 0.0f : 1.0f };
		float side[3] = { along[1] * other[2] - along[2] * other[1], along[2] * other[0] - along[0] * other[2], along[0] * other[1] - along[1] * other[0] };
		float const sideLength = sqrtf(side[0] * side[0] + side[1] * side[1] + side[2] * side[2]);

		for (int i = 0; i < 3; i++)
		{
			side[i] /= (sideLength > 0.0001f) ? sideLength : 1.0f;
		}

		float const rise[3] = { along[1] * side[2] - along[2] * side[1], along[2] * side[0] - along[0] * side[2], along[0] * side[1] - along[1] * side[0] };
		float const *const axes[3] = { side, rise, along };

		// where the box's eight corners fall on each of the three
		float low[3] = { 0.0f, 0.0f, 0.0f }, high[3] = { 0.0f, 0.0f, 0.0f };

		for (int corner = 0; corner < 8; corner++)
		{
			float const place[3] = { (corner & 1) ? boxHigh[0] : boxLow[0], (corner & 2) ? boxHigh[1] : boxLow[1], (corner & 4) ? boxHigh[2] : boxLow[2] };

			for (int axis = 0; axis < 3; axis++)
			{
				float const at = place[0] * axes[axis][0] + place[1] * axes[axis][1] + place[2] * axes[axis][2];

				if (!corner || at < low[axis])
				{
					low[axis] = at;
				}

				if (!corner || at > high[axis])
				{
					high[axis] = at;
				}
			}
		}

		// Never a span of nothing: a level with no size would divide by 0
		for (int axis = 0; axis < 3; axis++)
		{
			if (high[axis] - low[axis] < 1.0f)
			{
				high[axis] = low[axis] + 1.0f;
			}
		}

		for (int axis = 0; axis < 2; axis++)
		{
			float const scale = 2.0f / (high[axis] - low[axis]);

			lines[axis * 4 + 0] = axes[axis][0] * scale;
			lines[axis * 4 + 1] = axes[axis][1] * scale;
			lines[axis * 4 + 2] = axes[axis][2] * scale;
			lines[axis * 4 + 3] = -low[axis] * scale - 1.0f;
		}

		float const scale = 1.0f / (high[2] - low[2]);

		lines[8] = along[0] * scale;
		lines[9] = along[1] * scale;
		lines[10] = along[2] * scale;
		lines[11] = -low[2] * scale;

		*deep = high[2] - low[2];
		*across = (high[0] - low[0] > high[1] - low[1]) ? high[0] - low[0] : high[1] - low[1];
	}

	// FROM A PIXEL'S PLACE TO THE SHADOW PICTURE. The light shaders know each pixel's place in the CAMERA's space (lightShapes.fxh,
	// PositionHere: the eye at 0 0 0, x across, y up, z ahead). This joins two steps into one set of three lines for them: from the camera's
	// space back to the world, then SunView's lines; and it turns the first two into places on the picture as a shader reads it (0 to 1,
	// down the picture as y falls, and half a texel on, because Direct3D 9 reads a picture's pixels at their middles).
	// view is the game's own view of the world for this frame (ToyShadows_ViewMatrix): three lines of four, with the game's y, which runs
	// the other way from the shaders'. A view only turns and moves, so going back is its turn the other way round.
	inline void CameraToSunPicture(const float *view, const float *sunLines, float pictureSize, float *lines)
	{
		float const halfTexel = 0.5f / pictureSize;

		for (int line = 0; line < 3; line++)
		{
			float const *const sun = &sunLines[line * 4];
			float made[4] = { 0.0f, 0.0f, 0.0f, sun[3] };

			for (int axis = 0; axis < 3; axis++)
			{
				// the camera's own x, y and z as directions in the world, and where the camera is, taken off
				float const turnedOver = (axis == 1) ? -1.0f : 1.0f;

				made[axis] = (sun[0] * view[axis * 4 + 0] + sun[1] * view[axis * 4 + 1] + sun[2] * view[axis * 4 + 2]) * turnedOver;
				made[3] -= (sun[0] * view[axis * 4 + 0] + sun[1] * view[axis * 4 + 1] + sun[2] * view[axis * 4 + 2]) * view[axis * 4 + 3];
			}

			// from -1..1 to a place on the picture
			float const scale = (line == 0) ? 0.5f : (line == 1) ? -0.5f : 1.0f;
			float const add = (line == 2) ? 0.0f : 0.5f + halfTexel;

			lines[line * 4 + 0] = made[0] * scale;
			lines[line * 4 + 1] = made[1] * scale;
			lines[line * 4 + 2] = made[2] * scale;
			lines[line * 4 + 3] = made[3] * scale + add;
		}
	}

	// The way to the sun in the camera's space, for the shaders
	inline void WayToSunForCamera(const float *view, const float *wayToSun, float *way)
	{
		way[0] = view[0] * wayToSun[0] + view[1] * wayToSun[1] + view[2] * wayToSun[2];
		way[1] = -(view[4] * wayToSun[0] + view[5] * wayToSun[1] + view[6] * wayToSun[2]);
		way[2] = view[8] * wayToSun[0] + view[9] * wayToSun[1] + view[10] * wayToSun[2];
	}

	// A BODY'S FACE ON THE SKY (sun_light.cpp DrawTheSystemsBodies): the card a planet, a moon or a star is drawn on stands square to the way
	// to it (way, one unit long), its up the sky's up (up) less its part along that way, made one unit long, and its across square to both
	// (up x way). A body STRAIGHT OVERHEAD (the way to it the sky's up, within about a twentieth of a degree) has no such up: its face's up is
	// then the way north on the sky's horizon (north) less its part along the way, so it is drawn like any other body (a tidally locked moon's
	// parent stands there for good, seen from the middle of the face turned to it). Each is given back one unit long, and true; false when
	// there is no face to give: a way that is not a number.
	inline bool BodyFace(const float *way, const float *up, const float *north, float *upFace, float *across)
	{
		float along = up[0] * way[0] + up[1] * way[1] + up[2] * way[2];
		float face[3] = { up[0] - way[0] * along, up[1] - way[1] * along, up[2] - way[2] * along };
		float length = sqrtf(face[0] * face[0] + face[1] * face[1] + face[2] * face[2]);

		if (!(length > 0.001f))
		{
			along = north[0] * way[0] + north[1] * way[1] + north[2] * way[2];

			for (int k = 0; k < 3; k++)
			{
				face[k] = north[k] - way[k] * along;
			}

			length = sqrtf(face[0] * face[0] + face[1] * face[1] + face[2] * face[2]);
		}

		if (!(length > 0.001f))
		{
			return false;
		}

		for (int k = 0; k < 3; k++)
		{
			upFace[k] = face[k] / length;
		}

		across[0] = upFace[1] * way[2] - upFace[2] * way[1];
		across[1] = upFace[2] * way[0] - upFace[0] * way[2];
		across[2] = upFace[0] * way[1] - upFace[1] * way[0];
		return true;
	}

	// THE SKY A LEVEL CHOSE, AND WHAT IT IS GIVEN BACK TO (added 2026-12-06 for the AvP port, as ruled that night: what the sky was is
	// kept before a level's own sky is put on, and given back at the next load, so a level with none plays exactly as it did before
	// levels could choose one). The sun, its day, its air and its star live on from level to level, as the launch words and the console
	// leave them. A level that chooses its own sky changes them only while it is played. Everything the console changed while it was
	// played goes with it.
	//
	// SkyChoices is everything the game's sun keeps that a choice can change: sun_light.cpp's own, copied out and back whole. What is only
	// worked out from it for each frame (the sky's look, the pictures) is not in it. A new choice the sun keeps goes in three places: here,
	// and in sun_light.cpp's ChoicesNow and PutChoices, which copy each field by its name. view_switches_test (TheSkyKeptWhole) fails
	// if either of them leaves one out.
	struct SkyChoices
	{
		Sun sun;                          // the star: its place, its strength (0: no sun) and its colour
		float direction, height;          // where it stands this moment, which a running day moves
		float daySeconds;                 // the running day: real seconds a day (0: the sun stands still), at this latitude, from this minute
		int dayLatitude;                  // of the day, and the machine's clock when it started (0: not yet, at the first frame that draws it)
		double dayStartMinutes;
		unsigned long long dayStartedAt;
		bool showRuns;                    // the show of suns, and which of its arcs is on (-1: none yet)
		int showArc;
		int air;                          // the air of the world, the lattice's thickness (under 0: as its star needs) and kind, and its dots
		float latticeThick;
		bool latticeMirror;
		int dots;
		float skyLeft;                    // the share of the level's own sky left under a star left a share of its light
		int pulsarTurns;                  // turns a minute, 0 for a star that doesn't flash
		bool hole;                        // the star is a black hole
		int jetsLook, banksLook;          // how the pulsar's jets and the lattice's clouds are drawn
		bool label;                       // the label on the screen
	};

	// Keeps the sky as it was before a level's own was put on, and gives it back. At every level's read, and every read again of a
	// level's sky from the level editor: GiveBack first, always; then, only when the level has a sky of its own, Keep, and the level's
	// choices put on after it. Only the first Keep after a GiveBack counts, so the sky kept is never one a level chose.
	class SkyKeeper
	{
	public:
		// Puts in *live the sky as it was before the last level's own sky was put on, if one was. True when it did
		bool GiveBack(SkyChoices *live)
		{
			if (!kept)
			{
				return false;
			}

			*live = before;
			kept = false;
			return true;
		}

		// Keeps live, just before a level's own sky is put on. False, keeping nothing new, when a sky is kept already
		bool Keep(SkyChoices const &live)
		{
			if (kept)
			{
				return false;
			}

			before = live;
			kept = true;
			return true;
		}

		// Whether a level's own sky is on now, with the sky before it kept
		bool Kept() const
		{
			return kept;
		}

	private:
		SkyChoices before = {};
		bool kept = false;
	};
}

// ---------------------------------------------------------------------------------------------------------------------------
// The sun the game is showing. These are in sun_light.cpp.

struct IDirect3DDevice9;
struct IDirect3DTexture9;

// What the sun is now, and a new one. A strength of 0 is no sun.
SunSums::Sun SunLight_Now();
void SunLight_Set(const SunSums::Sun &sun);

// Whether there is a sun to draw at all.
bool SunLight_IsOn();

// The air of the world being shown (SunSums::Air), and a new one by its number, 0 to SunSums::kAirs - 1. Any other number is Earth's.
const SunSums::Air &SunLight_AirNow();
void SunLight_SetAir(int which);

// A PULSAR FOR A SUN: the star turns this many times a minute, 1 to SunSums::kMostPulsarTurns, and its light flashes once a turn
// (SunSums::PulseAt). 0 is a star that doesn't flash. SunLight_PulseNow is how much of its light there is this moment, 0 to 1:
// always 1 without a pulsar.
void SunLight_SetPulsar(int turnsAMinute);
float SunLight_PulseNow();

// A BLACK HOLE FOR A SUN (SunSums, A BLACK HOLE FOR A SUN; added 2026-12-06 for the AvP port): true makes the star a black hole,
// whatever colour it was given, drawn with lightHole.psh; false makes it a star again. A star is one or the other: a black hole stops a
// pulsar's flashing, and a pulsar, or an arc of the show of suns, ends the black hole. SunLight_IsHole says whether the star is one now.
// A BLACK HOLE LIGHTS NOTHING (ruled 2026-12-06: "blackholes light up nothing", always): it is drawn on the sky, a night sky with the
// level's stars out, but it puts no light and no shadows on the level or the water, whatever its strength and share (SunLight_ForThisFrame)
void SunLight_SetHole(bool hole);
bool SunLight_IsHole();

// How much of a star system's sun the bodies in front of it cover on the screen this moment, 0 to 1 (each star at the width it is drawn):
// while over 0, the frame is copied after the sun's pass, so a body in front of the sun shows the sky there, never a black star
// (avpx/renderer/direct3d9/pixel_lights.cpp, PixelLights_AddSun and PixelLights_AddSkyBodies; added 2026-12-08)
float SunLight_SunCovered();

// Whether the discs of two bodies of a star system on the sky meet on the screen this moment, each at the width it is drawn (the sun left out:
// it has its own pass): while true, the frame is copied after the sun's pass too, so the nearer body hides the farther one by day as by night
// (avpx/renderer/direct3d9/pixel_lights.cpp, PixelLights_AddSun; shaders/lightSkyBody.psh, A NEARER BODY HIDES A FARTHER ONE; added 2026-12-14).
// True too while a planet wears a ring (sky_ring.h): its ball and the ring's halves lie one in front of the other
bool SunLight_BodiesOverlap();

// Whether a body of a star system on the sky hides a star of the level's night sky at this way from the eye (the game's world: x east,
// y down, z north; any length), each body at the width the bodies' pass draws it (DrawTheSystemsBodies; added 2026-12-08). The starfield
// leaves such a star out (kshape.cpp, RenderStarfield), so a body by day, whose face lets the air behind it through, never lets the stars
// through as an eclipse brings them out. False with no star system on, and for a way that is no way (EclipseSums::HidesTheStar)
bool SunLight_HidesTheStar(const float *way);

// Which of the two looks a pulsar's jets have (asked for 2026-12-06: "if making a change make an alt version"). 1, the first: the
// beams and the star's point stay at full brightness through the whole turn, and the halo round the point flashes with the star's
// light (changed 2026-12-06: until then the beams dimmed too, and were nearly gone when they lay across the view). 2: the halo is
// steady too, and only the light on the map flashes. Any other number is 1.
void SunLight_SetJetsLook(int which);

// Which of the two kinds of bank the clouds in a lattice are drawn with (asked for 2026-12-06, to set side by side; added for the AvP
// port): 1, the first, the game's own cloud picture; 2, banks made in the shader with no picture (sunPass.fxh, THE BANKS MADE HERE).
// Any other number is 1.
void SunLight_SetBanksLook(int which);

// How thick the lattice of the world being shown is, in hundredths (sun_light.h, HOW THICK A LATTICE IS): 0 to 300, where 100 is a
// world 3.16 times closer to its star and 200 one ten times closer. Under 0: no thickness asked for, so the lattice is as thick as its
// cargo can bear, or with no cargo as its star needs (sun_light.cpp, ThicknessNow: 2 for a star that is only a point in a bare sky,
// the hot ones and the pulsar, and 1 for the rest). At any thickness the rays, the disc and the
// glow go out as the sun gets low, so a thicker lattice gives a shorter day of direct light (ruled 2026-12-06: expected).
// SunLight_SetLatticeMirror: the mirror kind, a white overcast with no disc.
void SunLight_SetLattice(int hundredths);
void SunLight_SetLatticeMirror(bool mirror);

// How big the CDSE-QDOT lattice's dots are (SunSums, DOTS THAT TUNE A SKY): 0, the smallest, a blue sky, to SunSums::kLargestDots, the
// largest, a red one. Under 0: none asked for, so the lattice keeps its own colours; past kLargestDots counts as kLargestDots. Only the
// air named SunSums::kDotsAir shows it.
void SunLight_SetDots(int dots);

// How much of the level's own sky is left under the star being shown, 0 to 1 (added 2026-12-06 for the AvP port; asked for: a
// black hole at "10% of its light" over a night of stars). The level's sky is a picture with a colour of its own, which no star
// changes; a star left a tenth of its light over that sky is a dim star in broad day. So a look that asks for a share of the
// star's light (-rendersunshare) leaves the sky's picture the same share, on the dome only (per-pixel frames; the Gouraud sheet
// is the classic look and is not touched). 1, all of it, unless asked; a share that is not a number counts as 1. SunLight_SkyLeft gives
// that share less the part of the sun a star system's nearer bodies cover this moment (ruled 2026-12-08: "Sky darkens too"), so the sky
// goes dark in a total eclipse and its stars come out.
void SunLight_SetSkyLeft(float share);
float SunLight_SkyLeft();

// THE SKY'S CLOUDS IN A DAY ECLIPSE (added 2026-12-14, reported that day: "Our clouds dissappear during a day eclipse and show as soon as
// the sun sets"). The share of the sky's cloud picture drawn (kshape.cpp, the dome): the star's share (SunLight_SetSkyLeft), and the part of
// the sun the bodies cover dims it only until the stars come out, by their one sum (SunLight_StarsShow): from there the clouds are as they are
// just after sunset, so a total eclipse looks like dusk (our reading, the lead's and ours, 2026-12-14). With no eclipse, at night and under a
// dim star it is the star's share, as before
float SunLight_CloudsLeft();

// The colour to fill the sky with this frame, red green blue, 0 to 255 each: the sky under this star and air (SunSums::SkyUnder),
// with what the lattice's cargo adds (SunSums::CargoEffects: its own light, its afterglow) and a pulsar's flashing.
void SunLight_SkyFill(int *sky);

// The light the sky's clouds are seen in this frame, red green blue, 0 to 255 each (kshape.cpp, THE CLOUDS TAKE THE SKY'S COLOUR): the
// sky's own colour (SunLight_SkyFill), but in a day eclipse never under SunSums::kEclipseCloudsLeast of the uncovered sky's (THE CLOUDS IN
// A DAY ECLIPSE, DIM), and under a black hole the glow of its gas (SunSums::HoleCloudLight), since its sky is black. Then times the home's
// cloud strength (star_system.h, kCloudsAsNow: 100 as before), each colour kept to 255
void SunLight_CloudLight(int *light);

// A TEST PROBE (added 2026-12-14): the light the clouds were last given (SunLight_CloudLight), in words: "from the sky r g b, strength s"
// or "from the hole's gas r g b, strength s", the colours with the home's cloud strength (star_system.h, kCloudsAsNow) in them
char const *SunLight_CloudLightWords();

// Where the sun stands this moment, in degrees above the horizon: what was set, or where the running day has brought it. It can be
// under the horizon (negative) while a day runs.
float SunLight_HeightNow();

// The way TO the sun this moment, one unit long, in the world (the game's y grows downward): three numbers
void SunLight_WayNow(float *way);

// THE MIDDLE A STAR SYSTEM GOES ROUND (added 2026-12-08 for the AvP port, for Hudson's looksystem=pair: every binary's test faces it): the
// way from the eye to the system's middle, the point its bodies on the middle go round (a pair's centre of mass), as this frame's sums
// have it, one unit long, in the world. False when no system is on. And the look's check, into line (room bytes): how far aim (one unit
// long, in the world) is off that middle, and each star's distance from the middle and from aim, in degrees, with the first star's share
// of the two from the middle (which is the OTHER star's share of the mass)
bool SunLight_WayToSystemMiddle(float *way);
void SunLight_WayToSystemMiddle_Check(const float *aim, char *line, int room);

// Does the sun or its dusk light anything this moment? Not when it is off, and not at night (kTwilightEnds degrees under the horizon).
// THE STAR FROM A SHIP (reported 2026-12-14, relayed: "Note the star cut in half"): a ship in space has no ground, so its star is drawn
// at every height, the whole disc, through no air. So from a ship this is true at night too, for the sky's sake; the map gets none of the
// star's light at night all the same (SunLight_ForThisFrame)
bool SunLight_LightsNow();

// Are the stars out of sight this moment? By day, until the sun is down; from there they fade in through the dusk (SunLight_StarsShow).
// Never under a star left a quarter of its light or less (SunLight_SetSkyLeft): that is a night with a dim star in it, and the level's
// stars show behind it.
bool SunLight_HidesTheStars();

// How much of the level's stars show this moment, 0 to 1. All of them with the sun off, under a black hole, and under a star whose own
// share is a quarter or less (SunLight_SetSkyLeft: that little light is a night). Else by one sum (2026-12-14, eclipse_sums.h THE NIGHT
// SKY'S STARS COME OUT): none by day, coming out as the dusk's light goes and all of them 3 degrees under, and in the day from the
// moment a star is whole behind a body, all of them 10% of its radius further in. SunLight_HidesTheStars is this at 0. The starfield is drawn that bright, times what
// the air lets through (d3d_render.cpp, SkyLook_StarsShown; SunLight_StarsThroughTheAir).
float SunLight_StarsShow();

// How much of the night sky's stars the air the sky is drawn with lets through, 0 to 1 (SunSums::StarsThroughTheAir), while a star system
// is on: the home's air, or a launch word's. 1 with no star system on, and under a home that names no air (the editor's VACUUM)
float SunLight_StarsThroughTheAir();

// A TEST PROBE (added 2026-12-14): the numbers the stars' rule reads, in words: how much of them show, the sun's height and its dusk's
// light, the stars' light left and the sky's, and for each star whose light reaches the map the nearer body it is deepest behind (both
// drawn half-widths in degrees, the gap, the share of the body's drawn area the star's is, and how deep it is behind the body's edge)
char const *SunLight_StarsOutWords();

// A TEST PROBE (added 2026-12-14): the lattice numbers the last frame gave the sun pass for the star it draws, in words: how thick the
// lattice round it is, and what its cargo does besides its colour (iridescence, sparkle, the colour changing across the sky), then the colour
// of its disc and of its glow, which a lattice dims. The first four are 0 with no lattice. Then, in whole hundredths: the star's own colour
// before any air, the disc and the glow again, the light the map was given, and the share of the stars the air lets through
char const *SunLight_StarLookWords();

// A TEST PROBE (added 2026-12-14): a level's ships in the sky, in words: each one's name, where it is drawn (bearing and height in
// degrees), how wide, whether it is farther than the body it goes round, and how many pixels of it the card counted shown in a recent
// frame. "no ship drawn" when there is none, or no frame has drawn the sky's ships yet
char const *SunLight_SkyShipsWords();

// A TEST PROBE (added 2026-12-14): a lone pulsar as the system's sun, in words: its name and turns, its lean and how directly its beams
// sweep this world (SunSums::BeamDirectness), the air's flash this moment and the stars shown; "no pulsar sun" without one
char const *SunLight_PulsarSunWords();

// A DAY THAT RUNS BY ITSELF: the sun goes round by the clock, one whole day in this many seconds of real time, at this latitude,
// starting at this minute after midnight. 0 seconds stops it where it is. The sun keeps its strength and colour. SunLight_DayIsRunning
// says whether a day is running, the show of suns' too: the show is a running day (SunLight_RunShow).
void SunLight_RunDay(float secondsADay, int latitude, int startMinutes);
bool SunLight_DayIsRunning();

// THE SHOW OF SUNS (SunSums::ShowSun): a running day that keeps only the arc from dawn to dusk and gives each arc the next star and
// air. secondsADay is how long a whole day would last, so an arc lasts 14 twenty-fourths of it. 0 stops the show and leaves the sun
// as the show had it. SunLight_ShowName is the name of the arc being shown, or 0 with no show. SunLight_ShowRuns says whether a show
// runs, from the moment it is set going: its first arc has no name until the sun is first asked for (added 2026-12-06 for the AvP port)
void SunLight_RunShow(float secondsADay);
const char *SunLight_ShowName();
bool SunLight_ShowRuns();

// THE SUN'S LABEL (asked for 2026-12-06: "big ... letters on a black box on top left what we're looking at"). While it is asked for and
// the sun is on, SunLight_Label is two lines for the display to put on the screen; otherwise it is 0. The first names the star and the
// air, such as "STAR: M, A RED DWARF   UPPER ATMOSPHERE: LITHIUM LATTICE" (a lattice is high up, and is not the air breathed; "AIR:
// EARTH" for an air that is none). A star whose colour is none of the named ones is said by its three numbers. The second, for a
// named star, says how far away and how wide it is in kilometres, and round a black hole how fast time runs on the world.
void SunLight_ShowLabel(bool shown);
const char *SunLight_Label();

// Added 2026-12-08 for the AvP port: the label never shown from now on, whatever asks for it later (a level's own sun as it is read, the sky kept and
// given back): SunLight_Label gives 0 for the rest of the run. For a tool that draws the game's frames but is no film, called once as it starts, before
// any level is read, so not one frame shows it
void SunLight_NeverShowLabel();

// Holds a running day or show at its first minute (true) until it is let go (false): a filmed look at the sun starts its day when the
// look begins, not when the level began to load.
void SunLight_HoldDay(bool held);

// THE SKY A LEVEL CHOSE (SunSums::SkyKeeper; added 2026-12-06 for the AvP port). SunLight_GiveBackSky, at the start of every level's
// read and every read again of its sky from the level editor: the last level's own sky is taken off, and the sky is as it was before
// it; true when there was one to take off. SunLight_KeepSky, only for a level with a sky of its own and just before its choices are put
// on with the setters above: the sky as it is then is kept, to be given back.
bool SunLight_GiveBackSky();
void SunLight_KeepSky();

// THE STAR SYSTEM (star_system.h; a proof, added 2026-12-08 for the AvP port). SunLight_SetSystem puts a level's star system on: from then
// its sun (StarSystem::SunOf, the widest star) has that star's colour and stands where the system's clock puts it on the map's sky, and
// its disc is as wide as the star looks from there; the system's other bodies are drawn on the sky after the sun's pass (SunLight_Draw),
// on a night with the sun down too. The system's clock starts at the first frame that asks where the sun is. The system is copied, so
// the caller's may go. It must be one StarSystem::Read gave back as read: Read checks every number, and nothing here checks one again. A null, or a system with no star, takes it off: the sun then stands where it was put last.
// SunLight_SkyBodiesUp says whether a system is on.
namespace StarSystem
{
	struct System;
}

void SunLight_SetSystem(const StarSystem::System *system);
// Putting a system on, and starting its clock, write their "sun:" lines through sun_light_quiet.h, which can keep them out of the log for a
// while (added 2026-12-14 for the AvP port: the level editor puts the system on at every step of a grip's drag)
// THE SHIPS CHANGED (added 2026-12-14 for the AvP port): the level's ships (AvPxData_Ships) were forgotten or read again (a level's read, or an
// edit of one in the level editor, AvPxData_ReadShipsAgain), so they go to the card again before the next frame draws them. Putting a star
// system on keeps the ships on the card: it doesn't change the list
void SunLight_ShipsChanged();
bool SunLight_SkyBodiesUp();
// THE SYSTEM THE SKY HOLDS NOW (added 2026-12-14 for the AvP port): the star system SunLight_SetSystem put on, as the game draws it, or null with
// none on. The level editor puts a system it built on the sky itself, with no read of the level's record, so this is the one that tells which bodies
// the sky has (AvPxData_ReadShipsAgain holds the ships to it). The pointer is good until the next SunLight_SetSystem
const StarSystem::System *SunLight_SystemInUse();
// THE HOME SHIP AS THE GAME HOLDS IT (added 2026-12-14 for the AvP port): the name of the level's home ship while the sky draws from it (a ship
// the game kept, marked as the home, going round a body of the system on), else an empty text. The level editor's harness says it
const char *SunLight_HomeShipName();
// THE NEBULA FROM A SHIP (added 2026-12-14 for the AvP port, asked that day: "Siren me when this is fixed and the nebula shows from the ship"):
// with a ship as the map's home and a star system on, Sky Map's globe of stars and gas clouds round the system (star_globe.h) drawn as the
// sky's backdrop, behind everything, its colours only. True when drawn: then it is the sky's stars, and the game's own starfield is not drawn
// over it (d3d_render.cpp D3D_DrawBackdrop). False with no ship home, no system, or a globe that couldn't be drawn: the sky as it was
bool SunLight_DrawTheNebula(IDirect3DDevice9 *device);
// WHETHER THE NEBULA FROM A SHIP IS DRAWN NOW, with any renderer (added 2026-12-15 for the AvP port, so that a renderer other than Direct3D 9
// can draw it): true with a star system on and a ship as the map's home, and then *globeSeed (when not null) is the system's globe
// (StarSystem::GlobeSeedOf), the one Sky Map draws. False otherwise, and *globeSeed is left as it was. SunLight_DrawTheNebula asks it
bool SunLight_NebulaNow(unsigned int *globeSeed);
// THE OTHER STARS (second_sun.h; added 2026-12-08 for the AvP port, star system slice 5): whether every star of the system but the sun lights
// the map, whether the second sun casts its own shadows (when it doesn't, it gives the soft light of the stars after it), and how many times
// as strongly they light it, 1 to 100 (anything else, or a number that isn't one, is 1). All three as they start unless second_sun.h's
// launch words, for a test run's controls, say otherwise (winmain.cpp).
void SunLight_SetOtherStars(bool light, bool shadows, float boost);

// Added 2026-12-08 for the AvP port (for the level editor's "From the ground" view): the star system's sky as the sun's pass placed it
// last, so the editor can aim its camera at exactly the body it draws. SunLight_SystemSkyNow copies up to `room` of StarSystem::SkyFrom's
// list (the farthest first) into out and the system's hour into *hours, and gives back how many (0 with no system on, or before the first
// frame that drew it). SunLight_SystemBodyName gives a body's name as the record holds it (not always ended: its length in *length), or ""
// with length 0 for a number the system has no body for.
namespace StarSystem
{
	struct InTheSky;
}

int SunLight_SystemSkyNow(StarSystem::InTheSky *out, int room, double *hours);
const char *SunLight_SystemBodyName(int body, int *length);

// Added 2026-12-14 for the level editor's Sky Map (its ground view aimed at a ship): where a ship is on the map's sky now, its bearing
// (0 north, 90 east) and height in degrees and its distance in kilometres, by the system on and its clock as the sky draws them
// (ShipRecord::OnTheSky). The ship is the caller's own record, so the editor's list and the game's need not be the same. False with no
// system on, or a ship the sky can't place (the body it goes round isn't one of this system's)
namespace ShipRecord
{
	struct Ship;
}

bool SunLight_SkyShipNow(const ShipRecord::Ship &ship, double *bearing, double *height, double *distanceKm);

// Which body of the star system is the map's sun now (the star that gives the map the most light where the map is: from the home ship's place when the
// level has one), its number in the system; -1 when no star system is on the sky. The level editor's harness says it (added 2026-12-14)
int SunLight_SystemSunBody();

// THE PULSARS (added 2026-12-14 for the AvP port: a system may have any number of pulsars): whether a body of the system on is drawn as a
// pulsar, and in *turned how far through its own turn it is this moment, 0 to under 1, as the sky's beams stand; false, and 0, for any other
// body or with no system on. For the level editor's Sky Map, read only
bool SunLight_PulsarTurnedOf(int body, float *turned);
// A test probe (added 2026-12-14; the state line's skypulsars): every pulsar the sky draws, in the record's order, as "<name> main|other,
// turning <n> a minute, turned <0 to 1>, beams on|off, lean <tilt>, at bearing <b> height <h>" joined by "; ", or "none"
char const *SunLight_PulsarsWords();
// A test probe (added 2026-12-14; the state line's skyseen): what the sky's passes did in the last frame, as "hour <system hour>; " and then each
// body of the system as "<name> [(sun)|(pulsar)] bearing <b> height <h>, <r> right <u> up|behind, drawn|not drawn", joined by "; ", or "none". The
// bearing and the height are the body's in the sky's own frame (bearing 90 is the level's +x), whatever way the view looks; right and up are
// degrees from the view's middle (right and up positive; "behind" when it is behind the view); drawn says whether the passes drew it that frame.
// For the level editor's views that show the sky behind the level
char const *SunLight_SeenWords();

// Added 2026-12-08 for the AvP port (for the level editor's Sky Map: its map of the orbits and its sky on ONE clock). The star system's clock,
// in its own steps (star_system.h ClockAt): SunLight_SystemClockNow reads it this moment (0 with no system on); SunLight_SystemClockSet makes it
// read clock from now on, running on from there (or held there, if held); SunLight_SystemClockHold holds it still (true) or lets it run on
// from where it was held (false); SunLight_SystemClockHeld says whether it is held. Always 0 to under 2^53. A system put on
// (SunLight_SetSystem) starts its clock again, running, as the game always has.
// THE EDITOR'S ASK (SK-5): the level editor calls this with true just before it loads the same level's view again, and with false when that load has returned; the next SunLight_SetSystem that puts a system on
// then keeps the clock and its hold, if a system is on at the unload (the first set after the ask) and the system put on is the same one (star_clock_keep.h); that put-on ends the ask, kept or not (the unload before it, SetSystem(0),
// does not). Only the editor's code calls it: a game run never does, so the game starts a level's system as it always has.
void SunLight_KeepClockOnNextSet(bool keep);
// With the developer's -dev -renderskyclock, writes the star system's clock to the log ("sky clock: <clock> held|running, system <name> (<when>)", or off with no system on); without the word it writes nothing
// (sky_clock_line.h). when says where the line is from: the loader of a saved game says it right after the load.
void SunLight_SayTheSkyClock(const char *when);
int64_t SunLight_SystemClockNow();
void SunLight_SystemClockSet(int64_t clock);
void SunLight_SystemClockHold(bool held);
bool SunLight_SystemClockHeld();

// Added 2026-12-14 for the AvP port, FOR A TEST RUN ONLY (the level editor's scene verb sky-drift-ms): what drifts in the sky by the machine's
// own clock (the clouds, the made banks, a black hole's gas, the aurora's curtains) drawn as it is at ms milliseconds of that clock, and held
// there, so a picture of it is the same every run; a number under 0 lets it drift on with the machine's clock again. The game never calls it
void SunLight_SkyDriftHold(int64_t ms);

// THE SUN FOR ANOTHER SHADER. Anything drawn outside the surface pictures (the water, which is seen through) can't be lit by the sun's
// pass over the screen, so its own shader has to do the sun's sum itself. This gives it what that sum needs for this frame: the same
// kSunNumbers numbers shaders/lightSun.psh reads at its c1 to c10 (ten sets of four: the way to the sun, its colour with the shade's
// share in .w, three lines to the shadow picture, that picture's sizes with the star's width in .z, then three lines and the sizes for the
// sky picture), all in the camera's space, and the two pictures. The star's width (as its disc is drawn, HOW BIG A STAR LOOKS) makes the
// shadows' edges as soft in every shader that reads these (shaders/sunLook.fxh, A STAR'S OWN SIZE; since 2026-12-06, modified for the AvP
// port). false means there is no sun this frame (off, or its pictures couldn't be made), and then
// nothing is written. The pictures are the sun's own: read them, never keep or release them.
static const int kSunNumbers = 10 * 4;
bool SunLight_ForThisFrame(IDirect3DDevice9 *device, float *numbers, IDirect3DTexture9 **shadowPicture, IDirect3DTexture9 **skyPicture);

// The sky's look for the frame SunLight_ForThisFrame last answered for: SunSums::kSkyLookNumbers numbers for lightSun.psh's and
// lightHole.psh's c11 to c20.
const float *SunLight_SkyLook();

// How many numbers each body of a star system takes for shaders/lightSkyBody.psh: eleven lines of four, its c1 to c7 and then its c17 to
// c20, the sun's disc behind it and the eclipse's look (sun_light.cpp works them out, pixel_lights.cpp PixelLights_AddSkyBodies sends them;
// added 2026-12-08 for the AvP port, the last four the same day for an eclipse)
static const int kSkyBodyNumbers = 18 * 4;   // 11 lines until 2026-12-14, when a planet's or a moon's picture, air, clouds and halo added 7 (c28 to c34)

// Adds the sun's light to the frame. depth is the frame's picture of how far away each pixel is; the other two surface pictures must be
// this frame's. It changes the card's settings and puts back only where the card draws to: the caller saves and restores the rest.
void SunLight_Draw(IDirect3DDevice9 *device, IDirect3DTexture9 *depth);

#ifndef USE_D3D9
class RenderBackend;
struct LightPassPictures;

// THE SUN'S PASS AND THE SKY WITH ANY OTHER RENDERER (added 2026-12-15 for the AvP port): what SunLight_Draw draws, in its order, through the
// renderer's whole-screen passes (light_passes.h) and onto the frame's pictures given, this frame's. The caller keeps the card's settings and
// puts them back (render_screen_passes.h, RenderSeam_KeepTheCard), as SunLight_Draw's caller does with Direct3D 9.
void SunLight_DrawThroughTheSeam(RenderBackend &passes, const LightPassPictures &pictures);
#endif

// Lets the shadow picture go: the card takes its pictures back when the screen changes.
void SunLight_Release();

#endif
