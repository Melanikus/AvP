// THE ALIEN'S ECHO SENSE: see echo_sense.h. Written 2026-12-03 for the AvP port.
#include "3dc.h"
#include "inline.h"
#include "module.h"
#include "strategy_def.h"
#include "gamedef.h"
#include "vision.h"
#include "psndplat.h"
#include "bh_types.h"     // PLAYER_STATUS: the player's own voice slot, and her taunt's timer
#include "jsndsup.h"      // GetSound: her click's file, loaded by name as a level's own sounds are
#include <windows.h>
#include "game_clock.h"   // GameClock_Milliseconds: the wall clock, through the game's one clock (modified 2026-12-04 for the AvP port)
#include "logString.h"
#include "d3d_render.h"   // kToyLightFloats, kToyLightWorld: the chosen lights' numbers
#include "echo_sense.h"
#include <math.h>

extern int DevMode;   // -dev (d3d_render.cpp): only then does the log say, once a second, which sounds lit
#include <string.h>
#include <vector>

// The room's echo, from openal_audio.cpp: how many seconds it rings, and how loud the echo is, from 0 to 1
extern void Sound_RoomEcho(float *ringSeconds, float *echoGain);

// The clock the echo runs by, in seconds: the wall clock, as the marine's lamp flickers by (d3d_render.cpp)
static double EchoSense_Seconds()
{
	return (double)GameClock_Milliseconds() / 1000.0;
}

bool EchoSense_On = true;
bool EchoSense_ModeOn = false;
float EchoSense_SoundSpeed = 172.0f;
bool EchoSense_Always = false;

bool EchoSense_IsShowing()
{
	return EchoSense_On && EchoSense_ModeOn && CurrentVisionMode == VISION_MODE_ALIEN_SENSE;
}

// ---- HOW EACH SOUND SOUNDS
//
// Each sound is cut into windows of a twentieth of a second, and for each the loudness of its low notes (under about 250 Hz: thuds, engines,
// footsteps), its middle ones, and its high ones (over about 2500 Hz: hisses, screeches, the ring of metal), plus how loud it is in all.
// Splitting is done the plain way: a smoothed copy of the sound keeps only what changes slowly, the low notes; a less smoothed copy keeps
// everything under the high notes; what's between the two is the middle, and what's left over the second is the high. Each is kept from 0
// to 255: the notes as shares of that window's strongest, and the loudness as a share of the sound's loudest window.
static const float kWindowSeconds = 0.05f;
static const int kMostWindows = 400;          // 20 seconds: a longer sound keeps its first 20
static const float kLowNotesHz = 250.0f;
static const float kHighNotesHz = 2500.0f;

struct HeardWindow
{
	uint8_t low;
	uint8_t middle;
	uint8_t high;
	uint8_t loud;
};

static std::vector<HeardWindow> heard[SID_MAXIMUM];

void EchoSense_ForgetSample(int sound)
{
	if (sound >= 0 && sound < SID_MAXIMUM)
	{
		std::vector<HeardWindow>().swap(heard[sound]);
	}
}

void EchoSense_NoteSample(int sound, const uint8_t *samples, uint32_t bytes, int channels, int bitsPerSample, int samplesPerSecond)
{
	if (!EchoSense_On || sound < 0 || sound >= SID_MAXIMUM)
	{
		return;
	}

	EchoSense_ForgetSample(sound);

	// The shapes a WAV the game plays can have (wav_chunks.h has already checked the file; this is the same again, as this reads the bytes itself)
	if (!samples || (channels != 1 && channels != 2) || (bitsPerSample != 8 && bitsPerSample != 16) || samplesPerSecond < 1000 || samplesPerSecond > 192000)
	{
		return;
	}

	uint32_t const bytesEach = (uint32_t)(bitsPerSample / 8);
	uint32_t const frameBytes = bytesEach * (uint32_t)channels;
	uint32_t const frames = bytes / frameBytes;
	uint32_t const framesEachWindow = (uint32_t)(samplesPerSecond * kWindowSeconds);
	float const twoPi = 6.2831853f;
	float const lowKeep = expf(-twoPi * kLowNotesHz / (float)samplesPerSecond);
	float const underHighKeep = expf(-twoPi * kHighNotesHz / (float)samplesPerSecond);

	std::vector<float> low, middle, high;
	float smoothLow = 0.0f;
	float smoothUnderHigh = 0.0f;
	double sumLow = 0.0, sumMiddle = 0.0, sumHigh = 0.0;
	uint32_t inWindow = 0;

	for (uint32_t frame = 0; frame < frames && (int)low.size() < kMostWindows; frame++)
	{
		float value = 0.0f;

		for (int channel = 0; channel < channels; channel++)
		{
			uint8_t const *at = samples + frame * frameBytes + (uint32_t)channel * bytesEach;
			// 8 bits are 0 to 255 with 128 for silence; 16 bits are signed, the low byte first
			value += (bitsPerSample == 8) ? ((float)at[0] - 128.0f) / 128.0f : (float)(int16_t)(at[0] | (at[1] << 8)) / 32768.0f;
		}

		value /= (float)channels;
		smoothLow = smoothLow * lowKeep + value * (1.0f - lowKeep);
		smoothUnderHigh = smoothUnderHigh * underHighKeep + value * (1.0f - underHighKeep);

		float const middleNow = smoothUnderHigh - smoothLow;
		float const highNow = value - smoothUnderHigh;

		sumLow += smoothLow * smoothLow;
		sumMiddle += middleNow * middleNow;
		sumHigh += highNow * highNow;

		if (++inWindow == framesEachWindow)
		{
			low.push_back((float)sqrt(sumLow / inWindow));
			middle.push_back((float)sqrt(sumMiddle / inWindow));
			high.push_back((float)sqrt(sumHigh / inWindow));
			sumLow = sumMiddle = sumHigh = 0.0;
			inWindow = 0;
		}
	}

	// A last part of at least a quarter of a window counts as one
	if (inWindow * 4 >= framesEachWindow && (int)low.size() < kMostWindows)
	{
		low.push_back((float)sqrt(sumLow / inWindow));
		middle.push_back((float)sqrt(sumMiddle / inWindow));
		high.push_back((float)sqrt(sumHigh / inWindow));
	}

	float loudest = 0.0f;

	for (size_t i = 0; i < low.size(); i++)
	{
		float const all = sqrtf(low[i] * low[i] + middle[i] * middle[i] + high[i] * high[i]);
		loudest = (all > loudest) ? all : loudest;
	}

	if (loudest <= 0.0f)
	{
		return;
	}

	heard[sound].resize(low.size());

	for (size_t i = 0; i < low.size(); i++)
	{
		float const all = sqrtf(low[i] * low[i] + middle[i] * middle[i] + high[i] * high[i]);
		float strongest = low[i];
		strongest = (middle[i] > strongest) ? middle[i] : strongest;
		strongest = (high[i] > strongest) ? high[i] : strongest;
		float const share = (strongest > 0.0f) ? 255.0f / strongest : 0.0f;

		heard[sound][i].low = (uint8_t)(low[i] * share);
		heard[sound][i].middle = (uint8_t)(middle[i] * share);
		heard[sound][i].high = (uint8_t)(high[i] * share);
		heard[sound][i].loud = (uint8_t)(255.0f * all / loudest);
	}
}

// ---- THE FRAME'S SOUND LIGHTS
//
// Each of the game's playing-sound places (ActiveSounds) is followed here: which sound is in it, since when, where it is, and, once it has
// stopped, when, so that its echoes can go on after it. A light for each place, kept from frame to frame, so a sound keeps its place on the
// frame's light list while it plays.
struct HeardSound
{
	int sound;           // the sound, or -1 for none
	bool playing;
	bool loops;
	double startedAt;    // EchoSense_Seconds: the wall clock
	double stoppedAt;
	int x, y, z;
	int volume;          // 0 to VOLUME_MAX
	int range;           // in mm
	bool voice;          // her own voice, the taunt: one front lighting the whole place while she calls; any other sound here loops, and its
	                     // waves are drips
	float heardRed, heardGreen, heardBlue;   // her call's notes the last moment it was heard, kept once it has ended (heardYet)
	bool heardYet;
};

static HeardSound sounds[SOUND_MAXACTIVE];
static LIGHTBLOCK soundLights[SOUND_MAXACTIVE + 2];   // the last two are her heartbeat's and her click's (kPulsePlace, kClickPlace)
static bool soundsStarted = false;

// The echoes: this many after the sound itself. Their spacing and fading come from the room (EchoSpacing).
static const int kEchoes = 6;

// THE WAVES (shaders/lightOneEchoWaves.psh): from each sound a front spreads out over the surfaces, lighting what it passes, which stays lit
// behind it, fading. Her call lights the whole place while she calls: one front, at full strength, timed so it reaches the furthest a
// light reaches just as her call ends, however long it is, and the whole place behind it stays fully lit; once she's quiet it fades
// slowly. Her heartbeat goes out fast and far; her clicks at the refresh speed. A room's ambient sound is drips in a pool: a slow small
// ring every two seconds. In mm and seconds.
static const int kCallReach = 100000;        // the whole place: the furthest the light pass lets a light reach (kToyMostRange, d3d_render.h)
static const float kCallThick = 3000.0f;
static const float kCallTrail = 100000.0f;
static const float kCallTrailLight = 1.0f;   // behind her call's front the place stays fully lit
static const double kCallShortest = 0.5;     // a call shorter than this still takes this long to spread
static const double kCallWithout = 1.5;      // a call whose samples weren't read is taken to last this long
static const double kCallFade = 2.5;         // once she's quiet: seconds for her call's light to fall to about a third
static const double kCallFadesFor = 4.0 * kCallFade;   // and after this long it's gone
static const double kRefreshSpeed = 20000.0;
static const double kDripEvery = 2.0;
static const double kDripSpeed = 2500.0;
static const float kDripThick = 400.0f;
static const float kDripTrail = 600.0f;
static const float kTrailLight = 0.5f;       // behind any other front, what it passed stays this bright, at most

// How long her call lasts, in seconds: from its samples, read a twentieth of a second at a time when it was loaded (at most kMostWindows
// of them), never under kCallShortest; kCallWithout if they weren't read
static double CallSeconds(const HeardSound &s)
{
	size_t const windows = (s.sound >= 0 && s.sound < SID_MAXIMUM) ? heard[s.sound].size() : 0;
	double const seconds = (double)windows * kWindowSeconds;

	if (windows == 0)
	{
		return kCallWithout;
	}

	return (seconds > kCallShortest) ? seconds : kCallShortest;
}

// A room's ambient sound lights at this share of its strength
static const float kAmbientShare = 0.3f;

// HER HEARTBEAT: from her eyes every three quarters of a second, at a fifth of full strength, always on in the echo mode, so the walls round
// her keep showing, low, between her calls: a long drawn wave lighting much space, fast enough to be 36 m out by the next beat, and fading
// out to 80 m. With each beat the walls pulse too (shaders/lightOneEcho.psh). It has its own place, after the sounds' ones.
static const double kPulseEvery = 0.75;
static const float kPulseShare = 0.2f;
static const double kPulseSpeed = 48000.0;
static const int kPulseReach = 80000;   // in mm
static const float kPulseThick = 3000.0f;
static const float kPulseTrail = 24000.0f;
static const int kPulsePlace = SOUND_MAXACTIVE;

// HER CLICKS: T, her taunt, switches them on and off in the echo mode. While on, every heartbeat she clicks: the sound sound/echo_click.wav
// (made by tools/echo_click.js, a creepy dolphin finding its way), and a faint high wave from her mouth, a little below her eyes: low, and
// high-pitched, its ripples short and standing out only a little from the walls (its colour all high notes). Its own place, after the heartbeat's.
static const char kClickFile[] = "echo_click.wav";   // in the game's sound folder, sound/
static const float kClickShare = 0.12f;
static const int kClickBelowEyes = 150;                // in mm
static const float kClickThick = 800.0f;
static const float kClickTrail = 3000.0f;
static const int kClickReach = 25000;
static const int kClickPlace = SOUND_MAXACTIVE + 1;

// Each light's wave this frame (WaveFor, then EchoSense_NoteFrameLights): how far its front has gone, how thick it is, how far behind it
// stays lit, and how bright that stays (more than 0 for a wave). One place for each sound's, then her heartbeat's and her click's.
static float waves[SOUND_MAXACTIVE + 2][4];
static bool lightGivenNow[SOUND_MAXACTIVE + 2];
// Under this strength, from 0 to 1, a sound lights nothing
static const float kFaintest = 0.03f;
// A sound with no range of its own lights this far, in mm; and any sound's light reaches at least the first and at most the second
static const int kRangeWithout = 15000;
static const int kRangeLeast = 6000;
static const int kRangeMost = 40000;

// The time between echoes, and how much of the one before each keeps. A room's ring time is how long its echo takes to fall to a
// thousandth (60 decibels), so over one gap it keeps 10 to the power of -3 * gap / ring. A longer ring spaces the echoes a little wider too,
// within a tenth and four tenths of a second, so each is seen as its own flash at the game's frame rate.
static void EchoSpacing(double *gap, double *keep, float *echoGain)
{
	float ring = 1.5f;
	float gain = 1.0f;

	Sound_RoomEcho(&ring, &gain);

	double spacing = 0.10 + 0.04 * ring;
	spacing = (spacing < 0.12) ? 0.12 : (spacing > 0.40) ? 0.40 : spacing;

	*gap = spacing;
	*keep = (ring > 0.05f) ? pow(10.0, -3.0 * spacing / ring) : 0.0;
	*echoGain = gain;
}

// A colour for a window of a sound: the low notes red, the middle green, the high blue and a little white. Each from 0 to 1.
static void ColourOf(const HeardWindow &window, float *red, float *green, float *blue)
{
	float const low = window.low / 255.0f;
	float const middle = window.middle / 255.0f;
	float const high = window.high / 255.0f;

	*red = 1.0f * low + 0.3f * middle + 0.2f * high;
	*green = 0.25f * low + 0.9f * middle + 0.5f * high;
	*blue = 0.1f * low + 0.25f * middle + 1.0f * high;
}

// WHAT LIGHTS: her own voice, the Alien's taunt above all, her sonar, as a blind man's cane taps; and, gently, the room's ambient sounds,
// the ones that loop, as drips in a pool. Every other sound (gunfire, other creatures' screams) lights nothing, so the world stays black
// but for the drips until she calls. Her voice is the one sound the game keeps in the player's own slot (PLAYER_STATUS soundHandle:
// player.cpp plays her taunt there).
static int HerVoice()
{
	if (!Player || !Player->ObStrategyBlock || !Player->ObStrategyBlock->SBdataptr)
	{
		return SOUND_NOACTIVEINDEX;
	}

	PLAYER_STATUS const *const status = (PLAYER_STATUS *)Player->ObStrategyBlock->SBdataptr;
	return status->soundHandle;
}

// T: her taunt starting (its timer going from nothing to set, as pmove.cpp starts it) switches her clicks on or off; while they're on, at
// each heartbeat she clicks. The click's file is asked for by name each time (GetSound finds it once loaded), never kept, because the game
// lets go of every loaded sound when a level ends, and a kept number could by then be another sound's. If it can't be loaded, the log says
// so once and her clicks stay silent; with the sound off, nothing is asked for.
static bool clicksOn = false;
static bool clickFileLost = false;

static void ClickIfItsTime(double now)
{
	static int tauntBefore = 0;
	static long heartbeatBefore = -1;

	if (Player && Player->ObStrategyBlock && Player->ObStrategyBlock->SBdataptr)
	{
		int const taunt = ((PLAYER_STATUS *)Player->ObStrategyBlock->SBdataptr)->tauntTimer;

		if (taunt != 0 && tauntBefore == 0)
		{
			clicksOn = !clicksOn;
			LogString(clicksOn ? "echo: her clicks are on (T)" : "echo: her clicks are off (T)");
		}

		tauntBefore = taunt;
	}

	// -renderechoalways: her clicks stay on all the run, whatever her taunts do
	if (EchoSense_Always && !clicksOn)
	{
		clicksOn = true;
		LogString("echo: her clicks are on all the run (-renderechoalways)");
	}

	long const heartbeat = (long)floor(((now > 0.0) ? now : 0.0) / kPulseEvery);
	bool const newBeat = heartbeat != heartbeatBefore;

	heartbeatBefore = heartbeat;

	if (!clicksOn || !newBeat || clickFileLost || !SoundSys_IsOn())
	{
		return;
	}

	LOADED_SOUND const *const click = GetSound(kClickFile);

	if (!click)
	{
		clickFileLost = true;
		LogString("echo: her click, sound/echo_click.wav, couldn't be loaded, so her clicks are silent (tools/echo_click.js makes it)");
		return;
	}

	Sound_Play((SOUNDINDEX)click->sound_num, NULL);
}

// How loud a sound is, from 0 to 1, and the colour of that moment, age seconds after it started. A sound with nothing kept for it (the
// view was asked after it loaded, or it's silent) is heard at full strength, white, for its first half second.
static bool HeardAt(const HeardSound &s, double age, float *loud, float *red, float *green, float *blue)
{
	if (age < 0.0)
	{
		return false;
	}

	std::vector<HeardWindow> const &windows = heard[s.sound];

	if (windows.empty())
	{
		if (age > 0.5 && !s.loops)
		{
			return false;
		}

		*loud = 1.0f;
		*red = *green = *blue = 1.0f;
		return true;
	}

	size_t window = (size_t)(age / kWindowSeconds);

	if (window >= windows.size() && !s.loops)
	{
		return false;
	}

	window %= windows.size();

	*loud = windows[window].loud / 255.0f;
	ColourOf(windows[window], red, green, blue);
	return true;
}

// At most this many sounds light at once: each one's wave is added up at every pixel of the screen (shaders/lightOneEchoWaves.psh)
static const int kMostSoundsLit = 8;

int EchoSense_Lights(LIGHTBLOCK **lights, int most, int cameraX, int cameraY, int cameraZ)
{
	if (!EchoSense_IsShowing() || most <= 0)
	{
		return 0;
	}

	most = (most > kMostSoundsLit) ? kMostSoundsLit : most;

	if (!soundsStarted)
	{
		for (int i = 0; i < SOUND_MAXACTIVE; i++)
		{
			sounds[i].sound = -1;
			sounds[i].playing = false;
		}

		soundsStarted = true;
	}

	double const now = EchoSense_Seconds();
	double gap = 0.2, keep = 0.5;
	float echoGain = 1.0f;

	EchoSpacing(&gap, &keep, &echoGain);

	// What's playing now, in each place: her own voice (HerVoice), and the room's ambient sounds, the ones that loop; each only with a place in
	// the world, as a wave comes from where a sound is
	int const voice = HerVoice();

	for (int i = 0; i < SOUND_MAXACTIVE; i++)
	{
		ACTIVESOUNDSAMPLE const &active = ActiveSounds[i];
		HeardSound &s = sounds[i];
		bool const somethingThere = (i == voice || active.loop) && active.soundIndex >= 0 && active.soundIndex < SID_MAXIMUM && active.threedee;

		if (!somethingThere)
		{
			if (s.playing)
			{
				s.playing = false;
				s.stoppedAt = now;
			}

			continue;
		}

		if (!s.playing || s.sound != (int)active.soundIndex)
		{
			s.sound = (int)active.soundIndex;
			s.playing = true;
			s.startedAt = now;
			s.stoppedAt = now;
			s.heardYet = false;
		}

		s.loops = active.loop != 0;
		s.voice = i == voice;
		s.volume = active.volume;

		s.x = active.threedeedata.position.vx;
		s.y = active.threedeedata.position.vy;
		s.z = active.threedeedata.position.vz;
		s.range = (active.threedeedata.outer_range > 0) ? active.threedeedata.outer_range : kRangeWithout;
		s.range = (s.range < kRangeLeast) ? kRangeLeast : (s.range > kRangeMost) ? kRangeMost : s.range;
	}

	// How strong each is now, with its echoes: the k-th echo is the sound as it was k gaps ago, while it was playing, kept keep to the k
	struct Lit
	{
		int place;
		float strength;
		float red, green, blue;
	};

	Lit lit[SOUND_MAXACTIVE];
	int numLit = 0;

	for (int i = 0; i < SOUND_MAXACTIVE; i++)
	{
		HeardSound &s = sounds[i];

		if (s.sound < 0 || (s.voice && now - s.startedAt > CallSeconds(s) + kCallFadesFor) || (!s.voice && !s.playing && now - s.stoppedAt > kEchoes * gap))
		{
			continue;
		}

		float strength = 0.0f, red = 0.0f, green = 0.0f, blue = 0.0f;
		double share = 1.0;

		// Her call lights the whole place while she calls: full strength for as long as it lasts (CallSeconds), then falling by kCallFade.
		// Its notes follow the sound
		// as it plays, a twentieth of a second at a time (its high screech and its low parts move its ripples as they come); once it has
		// ended, its last notes stay.
		if (s.voice)
		{
			float loud, r, g, b;

			if (HeardAt(s, now - s.startedAt, &loud, &r, &g, &b))
			{
				s.heardRed = r;
				s.heardGreen = g;
				s.heardBlue = b;
				s.heardYet = true;
			}
			else if (s.heardYet)
			{
				r = s.heardRed;
				g = s.heardGreen;
				b = s.heardBlue;
			}
			else
			{
				r = g = b = 1.0f;
			}

			double const age = now - s.startedAt;
			double const lasts = CallSeconds(s);

			strength = (age < lasts) ? 1.0f : (float)exp(-(age - lasts) / kCallFade);
			red = r * strength;
			green = g * strength;
			blue = b * strength;
		}

		for (int k = 0; !s.voice && k <= kEchoes; k++, share *= keep)
		{
			double const then = now - k * gap;

			if (!s.playing && then > s.stoppedAt)
			{
				continue;
			}

			float loud, r, g, b;

			if (HeardAt(s, then - s.startedAt, &loud, &r, &g, &b))
			{
				float const part = loud * (float)share * (k == 0 ? 1.0f : echoGain);
				strength += part;
				red += r * part;
				green += g * part;
				blue += b * part;
			}
		}

		strength *= s.voice ? 1.0f : (float)s.volume / (float)VOLUME_MAX * kAmbientShare;

		if (strength < kFaintest)
		{
			continue;
		}

		float const brightest = (red > green) ? ((red > blue) ? red : blue) : ((green > blue) ? green : blue);

		if (brightest <= 0.0f)
		{
			continue;
		}

		lit[numLit].place = i;
		lit[numLit].strength = strength;
		lit[numLit].red = red / brightest;
		lit[numLit].green = green / brightest;
		lit[numLit].blue = blue / brightest;
		numLit++;
	}

	// Once a second, with -dev, which sounds lit and how strongly (0 to 1), by the sound's own file name, for seeing what lights what. Not
	// for a player: 3,600 lines an hour in the log
	static double lastSaid = -10.0;

	if (DevMode && (now - lastSaid >= 1.0 || now < lastSaid))
	{
		lastSaid = now;
		std::string line = "echo: " + std::to_string(numLit) + " sounds lit";

		for (int j = 0; j < numLit && j < 8; j++)
		{
			HeardSound const &s = sounds[lit[j].place];
			char strength[16];
			_snprintf(strength, sizeof(strength) - 1, "%.2f", lit[j].strength);
			strength[sizeof(strength) - 1] = 0;
			line += std::string(j == 0 ? ": " : ", ") + GameSounds[s.sound].wavName + (s.loops ? " (loops)" : "") + " " + strength;
		}

		LogString(line);
	}

	// Her pulse first, so it always has its place; then the sounds, the strongest first, as many as there's room for
	int given = 0;
	memset(lightGivenNow, 0, sizeof(lightGivenNow));

	{
		LIGHTBLOCK &light = soundLights[kPulsePlace];
		float *const wave = waves[kPulsePlace];

		memset(&light, 0, sizeof(light));
		light.LightWorld.vx = cameraX;
		light.LightWorld.vy = cameraY;
		light.LightWorld.vz = cameraZ;
		light.LightBright = (int)(kPulseShare * ONE_FIXED);
		light.LightRange = kPulseReach;
		light.RedScale = ONE_FIXED;
		light.GreenScale = ONE_FIXED;
		light.BlueScale = ONE_FIXED;

		wave[0] = (float)(kPulseSpeed * fmod((now > 0.0) ? now : 0.0, kPulseEvery));
		wave[1] = kPulseThick;
		wave[2] = kPulseTrail;
		wave[3] = kTrailLight;

		lightGivenNow[kPulsePlace] = true;
		lights[given++] = &light;
	}

	// Her click, while T has them on: heard at each heartbeat, and its faint high wave from her mouth, starting with the heartbeat's
	ClickIfItsTime(now);

	if (clicksOn && given < most)
	{
		LIGHTBLOCK &light = soundLights[kClickPlace];
		float *const wave = waves[kClickPlace];

		memset(&light, 0, sizeof(light));
		light.LightWorld.vx = cameraX;
		light.LightWorld.vy = cameraY + kClickBelowEyes;   // the world's y runs down
		light.LightWorld.vz = cameraZ;
		light.LightBright = (int)(kClickShare * ONE_FIXED);
		light.LightRange = kClickReach;
		light.RedScale = ONE_FIXED / 10;
		light.GreenScale = (ONE_FIXED * 4) / 10;
		light.BlueScale = ONE_FIXED;

		wave[0] = (float)(kRefreshSpeed * fmod((now > 0.0) ? now : 0.0, kPulseEvery));
		wave[1] = kClickThick;
		wave[2] = kClickTrail;
		wave[3] = kTrailLight;

		lightGivenNow[kClickPlace] = true;
		lights[given++] = &light;
	}

	while (given < most)
	{
		int best = -1;

		for (int j = 0; j < numLit; j++)
		{
			if (lit[j].place >= 0 && (best < 0 || lit[j].strength > lit[best].strength))
			{
				best = j;
			}
		}

		if (best < 0)
		{
			break;
		}

		HeardSound const &s = sounds[lit[best].place];
		LIGHTBLOCK &light = soundLights[lit[best].place];
		float const bright = (lit[best].strength > 1.0f) ? 1.0f : lit[best].strength;

		memset(&light, 0, sizeof(light));
		light.LightWorld.vx = s.x;
		light.LightWorld.vy = s.y;
		light.LightWorld.vz = s.z;
		light.LightBright = (int)(bright * ONE_FIXED);
		light.LightRange = s.voice ? kCallReach : s.range;
		light.RedScale = (int)(lit[best].red * ONE_FIXED);
		light.GreenScale = (int)(lit[best].green * ONE_FIXED);
		light.BlueScale = (int)(lit[best].blue * ONE_FIXED);

		// Its wave now: her call's front, from the call or from its latest echo; an ambient sound's latest drip
		float *const wave = waves[lit[best].place];
		double const age = now - s.startedAt;

		if (s.voice)
		{
			// One front, never restarted, reaching kCallReach just as her call ends, so the place it lit stays lit behind it as the whole fades
			wave[0] = (float)(kCallReach / CallSeconds(s) * ((age > 0.0) ? age : 0.0));
			wave[1] = kCallThick;
			wave[2] = kCallTrail;
			wave[3] = kCallTrailLight;
		}
		else
		{
			wave[0] = (float)(kDripSpeed * fmod((age > 0.0) ? age : 0.0, kDripEvery));
			wave[1] = kDripThick;
			wave[2] = kDripTrail;
			wave[3] = kTrailLight;
		}

		lightGivenNow[lit[best].place] = true;
		lights[given++] = &light;
		lit[best].place = -1;
	}

	return given;
}

// The wave of the light at this place in the world (a chosen light's kToyLightWorld numbers): how far its front has gone, how thick it is,
// how far behind it stays lit, in mm, and 1; all 0 if no light of ours is there
static void WaveFor(const float *world, float wave[4])
{
	wave[0] = wave[1] = wave[2] = wave[3] = 0.0f;

	for (int i = 0; world && i <= kClickPlace; i++)
	{
		VECTORCH const &at = soundLights[i].LightWorld;

		if (lightGivenNow[i] && fabsf(world[0] - (float)at.vx) < 1.0f && fabsf(world[1] - (float)at.vy) < 1.0f && fabsf(world[2] - (float)at.vz) < 1.0f)
		{
			wave[0] = waves[i][0];
			wave[1] = waves[i][1];
			wave[2] = waves[i][2];
			wave[3] = waves[i][3];
			return;
		}
	}
}

int EchoSense_WorldLight(int intensity)
{
	return EchoSense_IsShowing() ? 0 : intensity;
}

// ---- HOW FAR THE WALLS PULSE OUT (shaders/lightOneEcho.psh)
//
// With each heartbeat a layer of the walls' texture throbs off them and goes out this many pixels by the next beat: in a dead room (a
// padded cell rings a tenth of a second) barely, in a long-ringing one (a hangar rings ten seconds) far. Between the least and the most,
// by the room's ring time.
static const float kStandOutLeast = 40.0f;
static const float kStandOutEachSecond = 40.0f;
static const float kStandOutMost = 240.0f;

// ---- THE FRAME'S WAVES TOGETHER, so they interfere (shaders/lightOneEchoWaves.psh)
//
// The frame's wave pass adds up every wave once at each pixel, each with its sign, so where two crests meet it's brighter and where a crest
// meets a trough it's dark, as waves in water do. So it needs all the frame's waves: each one's place in the shaders' numbers and its reach,
// its front, thickness, trail and strength, its wavelength (from its notes: low notes longer, high notes shorter), how bright its trail
// stays, its light's notes again as how far its walls' layers go out, and where its ripple starts. Three registers each, at most
// kEchoWavesMost.
static const float kWavelengthMiddle = 4200.0f;   // in mm, for a sound evenly low and high, such as her heartbeat: a few broad swells
static const float kWavelengthSpread = 3300.0f;   // all low notes: this much longer (7.5 m); all high: this much shorter (0.9 m)

// HER HEARTBEAT'S OWN INTERFERENCE: one source's rings are clean circles running away from her. So her heartbeat comes from three
// sources close together round her eyes, fixed in the world (so the pattern doesn't swim as she turns), each at a slightly different
// wavelength and with its ripple slowly drifting: their rings cross and break into a living lattice, as real echoes from a room's walls
// do. The two extra ones carry the heartbeat's own notes. Each: its offset from her eyes in the world (mm), its
// wavelength as a share of the heartbeat's, its strength as a share, and how fast its ripple drifts (turns a second).
struct ExtraSource
{
	float x, y, z;
	float wavelength;
	float strength;
	float drift;
};

static const ExtraSource kHeartbeatSources[2] =
{
	{ 800.0f, 0.0f, 300.0f, 1.17f, 0.75f, 0.11f },
	{ -500.0f, 200.0f, -700.0f, 0.86f, 0.75f, -0.15f },
};

extern void ToyShadows_WorldAxes(float *axes);   // kshape.cpp: the world's three directions in the shaders' numbers

static float frameWaves[kEchoWavesMost * 12];
static int frameWaveCount = 0;
static bool framePassTaken = false;   // this frame's echo pass has been drawn (EchoSense_TakeFramePass)

void EchoSense_NoteFrameLights(const float *lights, int count)
{
	frameWaveCount = 0;
	framePassTaken = false;

	if (!EchoSense_IsShowing() || !lights)
	{
		return;
	}

	float axes[9];
	ToyShadows_WorldAxes(axes);
	double const now = EchoSense_Seconds();

	for (int i = 0; i < count && frameWaveCount < kEchoWavesMost; i++)
	{
		const float *const light = lights + i * kToyLightFloats;
		float wave[4];

		WaveFor(&light[kToyLightWorld], wave);

		if (wave[3] <= 0.0f)
		{
			continue;
		}

		float const red = light[4];
		float const green = light[5];
		float const blue = light[6];
		float const total = red + green + blue;
		float strength = (red > green) ? red : green;
		strength = (blue > strength) ? blue : strength;
		float const low = (total > 0.0f) ? red / total : 0.0f;
		float const high = (total > 0.0f) ? blue / total : 0.0f;
		float const tilt = 0.5f + low - high;
		float const notes = 0.6f + 0.8f * ((tilt < 0.0f) ? 0.0f : (tilt > 1.0f) ? 1.0f : tilt);
		float *const out = frameWaves + frameWaveCount * 12;

		out[0] = light[0];
		out[1] = light[1];
		out[2] = light[2];
		out[3] = 1.0f / ((light[3] > 1.0f) ? light[3] : 1.0f);
		out[4] = wave[0];
		out[5] = wave[1];
		out[6] = wave[2];
		out[7] = strength;
		out[8] = kWavelengthMiddle + kWavelengthSpread * (low - high);
		out[9] = wave[3];          // how bright its trail stays
		out[10] = notes;          // its light's notes: how far its walls' layers go out (0.6 all high notes, 1.4 all low)
		out[11] = 0.0f;            // where its ripple starts, in turns

		frameWaveCount++;

		// Her heartbeat's two extra sources, each its own wave, with the heartbeat's notes
		VECTORCH const &beat = soundLights[kPulsePlace].LightWorld;
		bool const isHeartbeat = lightGivenNow[kPulsePlace] && fabsf(light[kToyLightWorld] - (float)beat.vx) < 1.0f
			&& fabsf(light[kToyLightWorld + 1] - (float)beat.vy) < 1.0f && fabsf(light[kToyLightWorld + 2] - (float)beat.vz) < 1.0f;

		for (int e = 0; isHeartbeat && e < 2 && frameWaveCount < kEchoWavesMost; e++)
		{
			ExtraSource const &extra = kHeartbeatSources[e];
			float *const more = frameWaves + frameWaveCount * 12;
			double const turns = now * extra.drift;

			memcpy(more, out, 12 * sizeof(float));
			more[0] = out[0] + extra.x * axes[0] + extra.y * axes[3] + extra.z * axes[6];
			more[1] = out[1] + extra.x * axes[1] + extra.y * axes[4] + extra.z * axes[7];
			more[2] = out[2] + extra.x * axes[2] + extra.y * axes[5] + extra.z * axes[8];
			more[7] = out[7] * extra.strength;
			more[8] = out[8] * extra.wavelength;
			more[11] = (float)(turns - floor(turns));
			frameWaveCount++;
		}
	}
}

bool EchoSense_TakeFramePass()
{
	if (framePassTaken)
	{
		return false;
	}

	framePassTaken = true;
	return true;
}

void EchoSense_WaveNumbers(float echo[4], float sound[4], float waveRegisters[kEchoWavesMost * 12])
{
	float ring = 1.5f;
	float gain = 1.0f;

	Sound_RoomEcho(&ring, &gain);

	float const pixels = kStandOutLeast + kStandOutEachSecond * ring;

	echo[0] = (pixels > kStandOutMost) ? kStandOutMost : pixels;
	echo[1] = 0.0f;
	echo[2] = (float)frameWaveCount;

	// How far through her heartbeat it is, 0 to 1: 0 as a beat leaves her eyes (the same clock as her pulse's wave)
	double const now = EchoSense_Seconds();
	double const beats = ((now > 0.0) ? now : 0.0) / kPulseEvery;

	echo[3] = (float)(beats - floor(beats));

	// The speed of sound (-renderechosoundspeed): how many heartbeats each mm from her eyes holds a wall's throb back; 0, every wall at once
	sound[0] = (EchoSense_SoundSpeed > 0.0f) ? (float)(1.0 / ((double)EchoSense_SoundSpeed * 1000.0 * kPulseEvery)) : 0.0f;
	sound[1] = 0.0f;
	sound[2] = 0.0f;
	sound[3] = 0.0f;
	memcpy(waveRegisters, frameWaves, sizeof(frameWaves));
}
