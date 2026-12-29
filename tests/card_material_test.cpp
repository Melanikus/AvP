// The test for avpx/game/weather-water/card_material.h: THE CARD BUILD-UP'S MATERIAL, snow or water. Its two launch-word readers (the flux's damp and the friction's roughness: input from
// outside, Tao 3) must take only the numbers they say and leave the value alone otherwise; its table must hold snow's numbers exactly as the build-up always had them (so "with snow nothing
// changes" is a test, not a promise), water's row with its lines in order (the sheen's floor under the moving line, the speed cap over both), the control without the flux; and a kind that is
// none of them must fall back to snow's row. Written 2026-12-23 for the AvP port. tests/build.ps1 compiles this, and the program gives back a non-zero result if any check failed. It runs none of the game.

#include <math.h>
#include <stdio.h>

#include <limits>
#include <string>

#include "card_material.h"

static int checksRun = 0, checksFailed = 0;

static void Check(bool good, std::string const &what)
{
	checksRun++;
	printf("  %s  %s\n", good ? "ok" : "FAILED", what.c_str());

	if (!good)
	{
		checksFailed++;
	}
}

static bool Near(double a, double b)
{
	return fabs(a - b) < 1e-9;
}

// A reader's answer to some text: whether it read, the value it left, and that a refusal left the value as it was (a sentinel nobody reads)
struct Answer
{
	bool read;
	double value;
};

static Answer Roughness(char const *text)
{
	Answer a = { false, -77.0 };
	a.read = AvPxCardMaterial_ReadRoughness(text, &a.value);
	return a;
}

static bool StepsRead(char const *text, int *value)
{
	*value = -77;
	return AvPxCardMaterial_ReadSteps(text, value);
}

static bool ClockRead(char const *text, int *value)
{
	*value = -77;
	return AvPxCardMaterial_ReadClock(text, value);
}

static Answer Wave(char const *text)
{
	Answer a = { false, -77.0 };
	a.read = AvPxCardMaterial_ReadWave(text, &a.value);
	return a;
}

static Answer Clear(char const *text)
{
	Answer a = { false, -77.0 };
	a.read = AvPxCardMaterial_ReadClear(text, &a.value);
	return a;
}

static Answer Shake(char const *text)
{
	Answer a = { false, -77.0 };
	a.read = AvPxCardMaterial_ReadShake(text, &a.value);
	return a;
}

static Answer RainLook(char const *text)
{
	Answer a = { false, -77.0 };
	a.read = AvPxRain_ReadLook(text, &a.value);
	return a;
}

// a rain's look is this many times over, at this much of 255 seen
static bool Looks(double mmPerHour, int passes, int of255)
{
	AvPxRainLook const look = AvPxRain_LookFor(mmPerHour);

	return look.passes == passes && (int)(look.alpha * 255.0f + 0.5f) == of255;
}

static Answer Mirror(char const *text)
{
	Answer a = { false, -77.0 };
	a.read = AvPxCardMaterial_ReadMirror(text, &a.value);
	return a;
}

static bool Takes(Answer const &a, double wanted)
{
	return a.read && Near(a.value, wanted);
}

static bool Refuses(Answer const &a)
{
	return !a.read && a.value == -77.0;   // not read, and the value left untouched
}

int main()
{
	printf("The card's steps reader (-dev -rendercardsteps=N)\n");
	{
		int v = 0;
		bool allRead = true;
		int const good[5] = { 1, 2, 4, 8, 16 };
		char const *const texts[5] = { "1", "2", "4", "8", "16" };

		for (int i = 0; i < 5; i++)
		{
			allRead = allRead && StepsRead(texts[i], &v) && v == good[i];
		}

		Check(allRead, "1, 2, 4, 8 and 16 each read as themselves");
		Check(StepsRead("4 -renderfog=height", &v) && v == 4, "a space after the number ends it");
		Check(StepsRead("8\t-x", &v) && v == 8, "a tab after the number ends it");
		Check(!StepsRead("3", &v) && v == -77, "3 is refused, the value untouched");
		Check(!StepsRead("0", &v) && !StepsRead("5", &v) && !StepsRead("6", &v) && !StepsRead("7", &v) && !StepsRead("9", &v) && !StepsRead("10", &v), "0, 5, 6, 7, 9 and 10 are refused");
		Check(!StepsRead("12", &v) && !StepsRead("15", &v) && !StepsRead("17", &v) && !StepsRead("32", &v) && !StepsRead("160", &v), "12, 15, 17, 32 and 160 are refused");
		Check(!StepsRead("01", &v) && !StepsRead("016", &v) && !StepsRead("1.5", &v) && !StepsRead("4a", &v) && !StepsRead("16x", &v), "01, 016, 1.5, 4a and 16x are refused");
		Check(!StepsRead("-4", &v) && !StepsRead("+4", &v) && !StepsRead("abc", &v) && !StepsRead("", &v) && !StepsRead(nullptr, &v), "-4, +4, a word, an empty text and no text are refused");
		Check(v == -77, "every refusal left the value alone");
	}

	printf("\nThe water's step when the steps are asked (card_material.h)\n");
	{
		int const before = AvPxCardMaterial_StepsAsked();
		AvPxCardMaterialNumbers const water = AvPxCardMaterial_Numbers(kAvPxCardMaterialWater);
		AvPxCardMaterialNumbers const snow = AvPxCardMaterial_Numbers(kAvPxCardMaterialSnow);

		AvPxCardMaterial_StepsAsked() = 0;
		Check(Near(AvPxCardMaterial_StepSecondsOf(water, kAvPxCardMaterialWater), water.stepSeconds) && AvPxCardMaterial_MostStepsOf(water, kAvPxCardMaterialWater) == water.mostSteps,
		      "not asked: the table is the table (water: 1/60 s, 16 steps a frame)");
		Check(Near(water.stepSeconds, 1.0 / 60.0) && water.mostSteps == 16, "and the table's water step is a sixtieth, 16 a frame");

		bool stepsRight = true, mostRight = true, soundShare = true;
		int const asked[5] = { 1, 2, 4, 8, 16 };
		int const most[5] = { 16, 32, 64, 128, 256 };

		for (int i = 0; i < 5; i++)
		{
			AvPxCardMaterial_StepsAsked() = asked[i];
			double const step = AvPxCardMaterial_StepSecondsOf(water, kAvPxCardMaterialWater);
			stepsRight = stepsRight && Near(step, 1.0 / (60.0 * (double)asked[i]));
			mostRight = mostRight && AvPxCardMaterial_MostStepsOf(water, kAvPxCardMaterialWater) == most[i];
			soundShare = soundShare && water.speedCapMms * step / 1000.0 <= kAvPxCardMostSpeedShare;
		}

		Check(stepsRight, "asked 1, 2, 4, 8, 16: the step is 1/60, 1/120, 1/240, 1/480, 1/960 s");
		Check(mostRight, "and the most steps a frame is 16, 32, 64, 128, 256");
		Check(soundShare, "the speed ceiling's share of a 1 m cell a step stays at or under the quarter at every N (a shorter step only lowers it)");

		AvPxCardMaterial_StepsAsked() = 16;
		Check(AvPxCardMaterial_MostStepsOf(water, kAvPxCardMaterialWater) <= kAvPxCardMostStepsAFrame && kAvPxCardMostStepsAFrame == 256, "the cap is named and held: 256 steps a frame at most");
		Check(Near(AvPxCardMaterial_StepSecondsOf(snow, kAvPxCardMaterialSnow), snow.stepSeconds) && AvPxCardMaterial_MostStepsOf(snow, kAvPxCardMaterialSnow) == snow.mostSteps,
		      "snow's card is not touched at any N");
		Check(Near(AvPxCardMaterial_StepSecondsOf(snow, 99), snow.stepSeconds) && AvPxCardMaterial_MostStepsOf(snow, 99) == snow.mostSteps, "nor is a kind that is none of them");
		AvPxCardMaterial_StepsAsked() = before;
	}

	printf("\nThe water's clock (-dev -rendercardclock=N: N of the same steps for each step's length)\n");
	{
		int v = 0;
		int const stepsBefore = AvPxCardMaterial_StepsAsked(), clockBefore = AvPxCardMaterial_ClockAsked();
		AvPxCardMaterialNumbers const water = AvPxCardMaterial_Numbers(kAvPxCardMaterialWater);
		AvPxCardMaterialNumbers const snow = AvPxCardMaterial_Numbers(kAvPxCardMaterialSnow);

		Check(ClockRead("1", &v) && v == 1 && ClockRead("2", &v) && v == 2 && ClockRead("4", &v) && v == 4 && ClockRead("8", &v) && v == 8, "1, 2, 4 and 8 each read as themselves");
		Check(ClockRead("4 -renderfog=height", &v) && v == 4 && ClockRead("2\t-x", &v) && v == 2, "a space or a tab after the number ends it");
		Check(!ClockRead("3", &v) && v == -77, "3 is refused, the value untouched");
		Check(!ClockRead("0", &v) && !ClockRead("5", &v) && !ClockRead("6", &v) && !ClockRead("7", &v) && !ClockRead("9", &v) && !ClockRead("16", &v) && !ClockRead("10", &v), "0, 5, 6, 7, 9, 10 and 16 are refused");
		Check(!ClockRead("2.0", &v) && !ClockRead("4x", &v) && !ClockRead("-2", &v) && !ClockRead("+4", &v) && !ClockRead("abc", &v) && !ClockRead("", &v) && !ClockRead(nullptr, &v), "2.0, 4x, -2, +4, a word, an empty text and no text are refused");
		Check(v == -77, "every refusal left the value alone");

		AvPxCardMaterial_StepsAsked() = 0;
		AvPxCardMaterial_ClockAsked() = 0;
		Check(AvPxCardMaterial_ClockOf(kAvPxCardMaterialWater) == 1 && AvPxCardMaterial_MostStepsOf(water, kAvPxCardMaterialWater) == water.mostSteps, "not asked: the water keeps real time and the table's most steps");

		bool clockRight = true, stepKept = true, mostRight = true;
		int const asked[4] = { 1, 2, 4, 8 };
		int const most[4] = { 16, 32, 64, 128 };

		for (int i = 0; i < 4; i++)
		{
			AvPxCardMaterial_ClockAsked() = asked[i];
			clockRight = clockRight && AvPxCardMaterial_ClockOf(kAvPxCardMaterialWater) == asked[i];
			stepKept = stepKept && Near(AvPxCardMaterial_StepSecondsOf(water, kAvPxCardMaterialWater), water.stepSeconds);
			mostRight = mostRight && AvPxCardMaterial_MostStepsOf(water, kAvPxCardMaterialWater) == most[i];
		}

		Check(clockRight, "asked 1, 2, 4, 8: the water lives that many times as fast");
		Check(stepKept, "and THE STEP IS THE SAME STEP at every N: a sixtieth of a second (the water is not changed, only how often it steps)");
		Check(mostRight, "and the most steps a frame is 16, 32, 64, 128");

		AvPxCardMaterial_ClockAsked() = 4;
		Check(AvPxCardMaterial_ClockOf(kAvPxCardMaterialSnow) == 1 && AvPxCardMaterial_MostStepsOf(snow, kAvPxCardMaterialSnow) == snow.mostSteps && AvPxCardMaterial_ClockOf(99) == 1, "snow's card keeps real time, and so does a kind that is none");
		AvPxCardMaterial_StepsAsked() = 4;
		Check(AvPxCardMaterial_MostStepsOf(water, kAvPxCardMaterialWater) == 256 && Near(AvPxCardMaterial_StepSecondsOf(water, kAvPxCardMaterialWater), 1.0 / 240.0), "with the steps word too: 4 x 4 x 16 = 256 a frame, the step the steps word's");
		AvPxCardMaterial_StepsAsked() = 16;
		AvPxCardMaterial_ClockAsked() = 8;
		Check(AvPxCardMaterial_MostStepsOf(water, kAvPxCardMaterialWater) == kAvPxCardMostStepsAFrame, "and both at their most are held to the cap, 256");
		AvPxCardMaterial_ClockAsked() = 3;
		Check(AvPxCardMaterial_ClockOf(kAvPxCardMaterialWater) == 1, "a clock set to a number the reader never gives counts as real time");
		AvPxCardMaterial_StepsAsked() = stepsBefore;
		AvPxCardMaterial_ClockAsked() = clockBefore;
	}

	printf("\nThe friction's roughness reader (-dev -rendercardroughness=N)\n");
	{
		Check(Takes(Roughness("0.013"), 0.013), "0.013 reads 0.013 (smooth concrete)");
		Check(Takes(Roughness("0.03"), 0.03), "0.03 reads 0.03 (stone)");
		Check(Takes(Roughness("0.1"), 0.1), "0.1 reads 0.1");
		Check(Takes(Roughness("0.010"), 0.010), "0.010 reads 0.010, the lowest");
		Check(Takes(Roughness("0.100"), 0.100), "0.100 reads 0.100, the highest");
		Check(Takes(Roughness("0.01"), 0.01), "0.01 reads 0.01");
		Check(Takes(Roughness("0.025 -x"), 0.025), "a space after the number ends it");
		Check(Refuses(Roughness("0.009")) && Refuses(Roughness("0.101")) && Refuses(Roughness("0.2")), "0.009, 0.101 and 0.2 are out of 0.010 to 0.100: refused, the value untouched");
		Check(Refuses(Roughness("0.")) && Refuses(Roughness("0.0125")) && Refuses(Roughness("0.03a")), "0., 0.0125 (four digits) and 0.03a are refused");
		Check(Refuses(Roughness("1")) && Refuses(Roughness("")) && Refuses(Roughness(nullptr)), "1, an empty text and no text are refused");
		Check(Refuses(Roughness("-0.03")) && Refuses(Roughness(".03")), "-0.03 and .03 are refused");
	}

	printf("\nThe body wave's reader (-dev -rendercardwave=N)\n");
	{
		Check(Takes(Wave("40"), 40.0) && Takes(Wave("0"), 0.0) && Takes(Wave("300"), 300.0) && Takes(Wave("3000"), 3000.0), "40, 0 (bodies push nothing), 300 and 3000 (the most) read");
		Check(Takes(Wave("7"), 7.0) && Takes(Wave("120 -x"), 120.0) && Takes(Wave("040"), 40.0), "one digit reads, a space after the number ends it, 040 reads 40");
		Check(Refuses(Wave("3001")) && Refuses(Wave("9999")) && Refuses(Wave("10000")) && Refuses(Wave("30000")), "3001, 9999, 10000 and 30000 are over the most: refused, the value untouched");
		Check(kAvPxCardMostWaveMm == 3000 && (double)kAvPxCardMostWaveMm * (5000.0 / 300.0) < 65504.0, "the most is 3000 mm, and the rate the wave's shader holds by it (16.67 a mm) still fits the picture's 16-bit floats");
		Check(Refuses(Wave("-40")) && Refuses(Wave("40.5")) && Refuses(Wave("40mm")) && Refuses(Wave("4e2")), "-40, 40.5, 40mm and 4e2 are refused");
		Check(Refuses(Wave("")) && Refuses(Wave(nullptr)) && Refuses(Wave("big")) && Refuses(Wave(" 40")), "an empty text, no text, a word and a leading space are refused");
		double kept = 5.0;
		Check(!AvPxCardMaterial_ReadWave("40", nullptr) && !AvPxCardMaterial_ReadWave("3001", &kept) && kept == 5.0, "nowhere to put the number is refused; a refused number leaves the value as it was");
	}

	printf("\nThe shallowest water's cover reader (-dev -rendercardclear=N)\n");
	{
		Check(Takes(Clear("30"), 30.0) && Takes(Clear("1"), 1.0) && Takes(Clear("90"), 90.0), "30, 1 (the least: never 0) and 90 (the most: the deep water's own) read");
		Check(Takes(Clear("5"), 5.0) && Takes(Clear("15 -x"), 15.0) && Takes(Clear("05"), 5.0), "one digit reads, a space after the number ends it, 05 reads 5");
		Check(Refuses(Clear("0")) && Refuses(Clear("00")) && Refuses(Clear("91")) && Refuses(Clear("99")) && Refuses(Clear("100")), "0 and 00 (never 0), 91, 99 and 100 (over the most) are refused, the value untouched");
		Check(Refuses(Clear("-30")) && Refuses(Clear("30.5")) && Refuses(Clear("30%")) && Refuses(Clear("3e1")), "-30, 30.5, 30% and 3e1 are refused");
		Check(Refuses(Clear("")) && Refuses(Clear(nullptr)) && Refuses(Clear("clear")) && Refuses(Clear(" 30")), "an empty text, no text, a word and a leading space are refused");
		double kept = 5.0;
		Check(!AvPxCardMaterial_ReadClear("30", nullptr) && !AvPxCardMaterial_ReadClear("0", &kept) && kept == 5.0, "nowhere to put the number is refused; a refused number leaves the value as it was");
	}

	printf("\nThe shake through moving water's reader (-dev -rendercardshake=N)\n");
	{
		Check(Takes(Shake("40"), 40.0) && Takes(Shake("0"), 0.0) && Takes(Shake("200"), 200.0), "40, 0 (no shake) and 200 (the most) read");
		Check(Takes(Shake("7"), 7.0) && Takes(Shake("120 -x"), 120.0) && Takes(Shake("007"), 7.0), "one digit reads, a space after the number ends it, 007 reads 7");
		Check(Refuses(Shake("201")) && Refuses(Shake("999")) && Refuses(Shake("1000")), "201, 999 and 1000 are over the most: refused, the value untouched");
		Check(Refuses(Shake("-40")) && Refuses(Shake("40.5")) && Refuses(Shake("40px")) && Refuses(Shake("4e1")), "-40, 40.5, 40px and 4e1 are refused");
		Check(Refuses(Shake("")) && Refuses(Shake(nullptr)) && Refuses(Shake("shaky")) && Refuses(Shake(" 40")), "an empty text, no text, a word and a leading space are refused");
		double kept = 5.0;
		Check(!AvPxCardMaterial_ReadShake("40", nullptr) && !AvPxCardMaterial_ReadShake("201", &kept) && kept == 5.0, "nowhere to put the number is refused; a refused number leaves the value as it was");
		AvPxCardMaterial_ShakeAsked() = -1.0;
		Check(Near(AvPxCardMaterial_Shake(kAvPxCardMaterialWater), 40.0) && Near(AvPxCardMaterial_Shake(kAvPxCardMaterialSnow), 0.0), "not asked: the table's, 40 for water and none for snow");
		AvPxCardMaterial_ShakeAsked() = 0.0;
		Check(Near(AvPxCardMaterial_Shake(kAvPxCardMaterialWater), 0.0), "asked 0: no shake, though the table has one");
		AvPxCardMaterial_ShakeAsked() = -1.0;
	}

	printf("\nThe sky's mirror over the floor's reader (-dev -rendercardmirror=N)\n");
	{
		Check(Takes(Mirror("100"), 100.0) && Takes(Mirror("0"), 0.0) && Takes(Mirror("50"), 50.0), "100 (the most: all the angle shows), 0 (none) and 50 read");
		Check(Takes(Mirror("7"), 7.0) && Takes(Mirror("25 -x"), 25.0) && Takes(Mirror("007"), 7.0), "one digit reads, a space after the number ends it, 007 reads 7");
		Check(Refuses(Mirror("101")) && Refuses(Mirror("999")) && Refuses(Mirror("1000")), "101, 999 and 1000 are over the most: refused, the value untouched");
		Check(Refuses(Mirror("-50")) && Refuses(Mirror("50.5")) && Refuses(Mirror("50%")) && Refuses(Mirror("5e1")), "-50, 50.5, 50% and 5e1 are refused");
		Check(Refuses(Mirror("")) && Refuses(Mirror(nullptr)) && Refuses(Mirror("mirror")) && Refuses(Mirror(" 50")), "an empty text, no text, a word and a leading space are refused");
		double kept = 5.0;
		Check(!AvPxCardMaterial_ReadMirror("50", nullptr) && !AvPxCardMaterial_ReadMirror("101", &kept) && kept == 5.0, "nowhere to put the number is refused; a refused number leaves the value as it was");
		AvPxCardMaterial_MirrorAsked() = -1.0;
		Check(Near(AvPxCardMaterial_Mirror(kAvPxCardMaterialWater), 100.0) && Near(AvPxCardMaterial_Mirror(kAvPxCardMaterialSnow), 0.0), "not asked: the table's, 100 for water and none for snow");
		AvPxCardMaterial_MirrorAsked() = 0.0;
		Check(Near(AvPxCardMaterial_Mirror(kAvPxCardMaterialWater), 0.0), "asked 0: none, though the table has all of it");
		AvPxCardMaterial_MirrorAsked() = -1.0;
	}

	printf("\nThe table, row by row\n");
	{
		AvPxCardMaterialNumbers const snow = AvPxCardMaterial_Numbers(kAvPxCardMaterialSnow);
		AvPxCardMaterialNumbers const water = AvPxCardMaterial_Numbers(kAvPxCardMaterialWater);

		Check(Near(snow.stepSeconds, 1.0 / 30.0) && snow.mostSteps == 8, "snow: steps of 1/30 s, at most 8 a frame, as the build-up always had");
		Check(Near(snow.lipHold, 150.0) && snow.spread < 0.0 && Near(snow.capMm, 0.0), "snow: the lip holds 150 mm, the spread and the cap are the build-up's own (below 0 and 0)");
		Check(Near(snow.poolDepth, 120.0) && Near(snow.liftCap, 0.0), "snow: the pool line's depth 120 mm, no film height (the mounds)");
		Check(!snow.flux && Near(snow.sheenFromMms, 0.0) && Near(snow.movingMms, 0.0) && Near(snow.rainMmPerHour, 0.0) && Near(snow.pipeLimit, 0.0), "snow: no flux, no sheen floor, no moving line, no rain of its own, the build-up's own step");

		Check(water.flux && Near(water.stepSeconds, 1.0 / 60.0) && water.mostSteps == 16, "water: the flux on, steps of 1/60 s, at most 16 a frame");
		Check(Near(water.movingMms, 500.0) && Near(water.sheenFromMms, 10.0), "water: the moving line 500 mm/s, the sheen's floor 10 mm/s");
		Check(water.sheenFromMms > 0.0 && water.sheenFromMms < water.movingMms && water.speedCapMms > water.movingMms && water.speedCapMms > water.sheenFromMms, "water: the sheen's floor is over 0 and under the moving line, the speed cap over both");
		Check(Near(water.lipHold, 0.0) && Near(water.pipeLimit, 1000.0) && Near(water.capMm, 10000.0), "water: a lip holds none, a pipe crosses 1000 mm, a cell holds 10 m");
		Check(Near(snow.movingMms, 0.0) && Near(snow.roughness, 0.0) && Near(snow.speedCapMms, 0.0) && Near(snow.rainMmPerHour, 0.0)
			&& Near(water.roughness, 0.025) && Near(water.rainMmPerHour, 50.0) && Near(water.sheenFromMms, 10.0) && Near(water.pipeLimit, 1000.0),
			"each number of the two rows is in its own place (a number taken out of the table moved every one after it: the snow's speeds and rain are 0, the water's rain 50 and its roughness 0.025)");
		Check(Near(water.speedCapMms, 10000.0) && water.speedCapMms * water.stepSeconds / 1000.0 <= kAvPxCardMostSpeedShare && Near(water.speedCapMms * water.stepSeconds / 1000.0, 1.0 / 6.0),
			"water: the speed's ceiling is 10 m/s, and at it a pipe sends a sixth of a 1 m cell in a step: under the quarter at which a cell's four pipes could ask for all of it");
		{
			// THE FRICTION SETS THE SPEED, THE CEILING ONLY HOLDS IT (Manning's speed as snowCardFlux.psh works it out: 1000 x depth(m)^(2/3) x sqrt(slope) / n, mm a second)
			auto speed = [&water](double depthMm, double slope) { return 1000.0 * pow(depthMm * 0.001, 2.0 / 3.0) * sqrt(slope) / water.roughness; };

			Check(speed(1000.0, 0.01) > 3500.0 && speed(1000.0, 0.01) < 4500.0 && speed(500.0, 0.02) > 3000.0 && speed(500.0, 0.02) < 4500.0,
				"a deep stream on a moderate slope runs near 4 m/s by its friction (a metre of water at 1 in 100; half a metre at 1 in 50), well under the ceiling");
			Check(speed(500.0, 1.0) > water.speedCapMms && speed(40.0, 0.005) < 400.0,
				"half a metre down a stair's slope would pass the ceiling and is held to it; 40 mm on a nearly level floor runs under 0.4 m/s");
		}
		Check(water.roughness > 0.0 && water.rainMmPerHour > 0.0, "water: a roughness for the step's friction, and rain");

		Check(Near(water.waveMm, 40.0) && water.waveMm <= (double)kAvPxCardMostWaveMm && Near(snow.waveMm, 0.0), "water: a moving body carries a 40 mm bump, within the most; none for snow");
		Check(Near(water.shallowPercent, 5.0) && Near(snow.shallowPercent, 0.0) && water.shallowPercent >= (double)kAvPxCardLeastClear && water.shallowPercent <= (double)kAvPxCardMostClear, "water: the shallowest water hides 5% of its floor, within the word's range; none for snow");
		Check(Near(water.shakePixels, 40.0) && Near(snow.shakePixels, 0.0) && water.shakePixels <= (double)kAvPxCardMostShake, "water: the floor through moving water shakes by 40 pixels at a metre, within the word's range; none for snow");
		Check(Near(water.mirrorPercent, 100.0) && Near(snow.mirrorPercent, 0.0) && water.mirrorPercent <= (double)kAvPxCardMostMirror, "water: all of the sky's mirror the angle shows lies over the floor, within the word's range; none for snow");

		Check(AvPxCardMaterial_IsWater(kAvPxCardMaterialWater) && !AvPxCardMaterial_IsWater(kAvPxCardMaterialSnow) && !AvPxCardMaterial_IsWater(2), "water is water; snow is not, and neither is the number a deleted kind once had");
	}

	printf("\nThe rain seen follows the rain the card fills with\n");
	{
		Check(Looks(50.0, 1, 32), "50 mm an hour (the table's own rain, the build-up at x1): once, at 32 of 255, as it always was");
		Check(Looks(0.0, 1, 32) && Looks(-500.0, 1, 32) && Looks(49.0, 1, 32), "0 (not water on the card), a negative and 49: the same");
		Check(Looks(std::numeric_limits<double>::quiet_NaN(), 1, 32), "not a number: the same");
		Check(Looks(99.0, 1, 32) && Looks(100.0, 1, 37), "under one doubling nothing changes; at one (x2) a streak is a sixth more seen, still once");
		Check(Looks(200.0, 2, 43) && Looks(399.0, 2, 43), "two doublings (x4): twice over, and it holds until the next");
		Check(Looks(800.0, 3, 53), "four doublings (x16): three times over");
		Check(Looks(5000.0, 4, 64), "x100, six whole doublings: four times over, a streak twice as seen");
		Check(Looks(10000.0, 4, 64) && Looks(12800.0, 5, 64), "x200 is still four; x256 is five; a streak never more than twice as seen");
		Check(Looks(51200.0, 6, 64) && Looks(180000.0, 6, 64), "x1024 and the highest multiplier, x3600: six times over, the most");
		Check(Looks(1e300, 6, 64) && Looks(std::numeric_limits<double>::infinity(), 6, 64), "a number far past any rain, and one without end: the most, and the count ends");

		bool heavierNeverLighter = true;
		AvPxRainLook last = AvPxRain_LookFor(50.0);

		for (int mm = 50; mm <= kAvPxRainLookMost; mm += 50)
		{
			AvPxRainLook const now = AvPxRain_LookFor((double)mm);

			heavierNeverLighter = heavierNeverLighter && now.passes >= last.passes && now.alpha >= last.alpha && now.passes >= 1 && now.passes <= kAvPxRainMostPasses;
			last = now;
		}

		Check(heavierNeverLighter, "every multiplier from x1 to x3600: more rain never looks like less, and the drops are drawn 1 to 6 times");

		// each drawing's drops are moved down their columns by its own share, never the same as another's
		bool apart = Near(AvPxRain_PassShift(0), 0.0);

		for (int a = 0; a < kAvPxRainMostPasses; a++)
		{
			float const shiftA = AvPxRain_PassShift(a);

			apart = apart && shiftA >= 0.0f && shiftA < 1.0f;

			for (int b = a + 1; b < kAvPxRainMostPasses; b++)
			{
				float const between = fabsf(shiftA - AvPxRain_PassShift(b));

				apart = apart && between > 0.05f && between < 0.95f;
			}
		}

		Check(apart, "the first drawing's drops are not moved; every other's are moved by a share of the fall at least a twentieth from every other's (round the column too)");
		Check(Near(AvPxRain_PassShift(-1), 0.0) && Near(AvPxRain_PassShift(kAvPxRainMostPasses), 0.0) && Near(AvPxRain_PassShift(2147483647), 0.0), "a drawing that is none of the six is not moved");
	}

	printf("\n-renderrainlook=N\n");
	{
		Check(Takes(RainLook("50"), 50.0) && Takes(RainLook("5000"), 5000.0) && Takes(RainLook("180000"), 180000.0), "50 (the least), 5000 and 180000 (the most) read");
		Check(Takes(RainLook("5000 -x"), 5000.0) && Takes(RainLook("5000\t-x"), 5000.0) && Takes(RainLook("000050"), 50.0), "a space or a tab after the number ends it; 000050 reads 50");
		Check(Refuses(RainLook("49")) && Refuses(RainLook("0")) && Refuses(RainLook("180001")) && Refuses(RainLook("999999")), "49, 0, 180001 and 999999 are out of 50 to 180000: refused, the value untouched");
		Check(Refuses(RainLook("1800000")) && Refuses(RainLook("0000050")), "seven digits are refused");
		Check(Refuses(RainLook("-50")) && Refuses(RainLook("50.5")) && Refuses(RainLook("50mm")) && Refuses(RainLook("5e3")), "-50, 50.5, 50mm and 5e3 are refused");
		Check(Refuses(RainLook("")) && Refuses(RainLook(nullptr)) && Refuses(RainLook("heavy")), "an empty text, no text and a word are refused");

		double const before = AvPxRain_LookAsked();

		Check(before < 0.0 && Near(AvPxRain_LookMmPerHour(5000.0), 5000.0) && Near(AvPxRain_LookMmPerHour(0.0), 0.0), "not asked: the rain is drawn as what the card fills with");
		AvPxRain_LookAsked() = 800.0;
		Check(Near(AvPxRain_LookMmPerHour(5000.0), 800.0) && Near(AvPxRain_LookMmPerHour(0.0), 800.0), "asked: drawn as the asked rain, whatever the card fills with");
		AvPxRain_LookAsked() = before;
	}

	printf("\nRain only where there is sky, and a ceiling's back drains\n");
	{
		Check(AvPxCardMaterial_RainShareOf(false) == 1.0f && AvPxCardMaterial_RainShareOf(true) < -0.5f, "real ground gets the rain whole; the back of a ceiling gets a number under nothing, which the card's passes read as: no rain, and it drains");

		double const whole = AvPxCardMaterial_BackKeeps(1.0 / 60.0), quarter = AvPxCardMaterial_BackKeeps(1.0 / 240.0);

		Check(Near(whole, 0.9) && Near(quarter * quarter * quarter * quarter, 0.9), "a ceiling's back keeps nine tenths of its water over a sixtieth of a second, in one step or in four: " + std::to_string(whole) + " and four of " + std::to_string(quarter));

		double const none = std::numeric_limits<double>::quiet_NaN();

		Check(AvPxCardMaterial_BackKeeps(0.0) == 1.0 && AvPxCardMaterial_BackKeeps(-1.0) == 1.0 && AvPxCardMaterial_BackKeeps(none) == 1.0 && AvPxCardMaterial_BackKeeps(1.0e30) >= 0.0 && AvPxCardMaterial_BackKeeps(1.0e30) < 1.0e-6,
			"a step of no length, of less, or of no number drains nothing; an endless one all of it, and never under nothing");

		auto const read = [](char const *name) { std::string const path = __FILE__; std::string::size_type const tests = path.rfind("tests"); std::string text;
			if (tests != std::string::npos) { FILE *const file = fopen((path.substr(0, tests) + name).c_str(), "rb"); if (file) { char part[4096]; size_t got; while ((got = fread(part, 1, sizeof(part), file)) > 0 && text.size() < 4u * 1024u * 1024u) { text.append(part, got); } fclose(file); } }
			std::string plain; for (char const letter : text) { if (letter != '\r') { plain += letter; } } return plain; };
		std::string const fall = read("avpx/shaders/hlsl/snowCardFall.psh"), seed = read("avpx/shaders/hlsl/snowCardSeed.psh"), made = read("avpx/game/weather-water/avpx_weather_buildup.cpp"), draw = read("avpx/renderer/shared/snow_card_draw.cpp");

		Check(fall.find("return min(had + Step.x * max(info.g, 0.0f), info.b);") != std::string::npos && seed.find("min(Fallen.x * max(info.g, 0.0f), info.b)") != std::string::npos,
			"the card adds the rain by the cell's share held to nothing or more, in the step and in the start at a time alike: none on a ceiling's back");
		Check(fall.find("float kept = (me.g < -0.5f && Back.x > 0.0f) ? min(Back.x, 1.0f) : 1.0f;") != std::string::npos && fall.find("return float4(Clean(WithTheFall(had + gets - (mine.x + mine.y + mine.z + mine.w), me) * kept, me.b), 0.0f, 0.0f, 0.0f);") != std::string::npos,
			"and what a ceiling's back holds after a step is kept by the share it was sent, never more than all of it");
		Check(made.find("= waterMaterial ? AvPxCardMaterial_RainShareOf(back) : snowShare[0][c];") != std::string::npos && made.find("card.backKeeps = (float)AvPxCardMaterial_BackKeeps(subStep);") != std::string::npos
			&& draw.find("float const fall[8] = { step[0], step[1], step[2], step[3], inputs.backKeeps, 0.0f, 0.0f, 0.0f };") != std::string::npos,
			"the game sends each cell's share by whether its floor is a ceiling's back, and the step's own keep to the fall");
	}

	printf("\nA kind that is none of them\n");
	{
		AvPxCardMaterialNumbers const snow = AvPxCardMaterial_Numbers(kAvPxCardMaterialSnow);
		int const odd[4] = { 99, -1, 3, 2147483647 };
		bool allSnow = true;

		for (int const kind : odd)
		{
			AvPxCardMaterialNumbers const row = AvPxCardMaterial_Numbers(kind);
			allSnow = allSnow && Near(row.stepSeconds, snow.stepSeconds) && row.mostSteps == snow.mostSteps && !row.flux && Near(row.lipHold, snow.lipHold) && Near(row.sheenFromMms, 0.0);
		}

		Check(allSnow, "kinds 99, -1, 3 and the largest number fall back to snow's row");
		Check(!AvPxCardMaterial_IsWater(99) && !AvPxCardMaterial_IsWater(-1), "and are not water");
	}

	printf("the water's step's weighting\n");
	{
		Check(kAvPxCardStepCalm == 0.1, "the most of the step's weighting is a tenth (ours)");
	}

	printf("one sheet's water alone, a developer's word (-rendercardsheet=N)\n");
	{
		int sheet = -5;

		Check(AvPxCardView_OnlySheet() == -1, "not said: every sheet is drawn");
		Check(AvPxCardView_ReadSheet("0", &sheet) && sheet == 0 && AvPxCardView_ReadSheet("1 -dev", &sheet) && sheet == 1 && AvPxCardView_ReadSheet("7\t", &sheet) && sheet == 7, "a single figure from 0 to 7, then the word's end");
		sheet = -5;
		Check(!AvPxCardView_ReadSheet("8", &sheet) && !AvPxCardView_ReadSheet("12", &sheet) && !AvPxCardView_ReadSheet("-1", &sheet) && !AvPxCardView_ReadSheet("1.5", &sheet) && !AvPxCardView_ReadSheet("", &sheet)
			&& !AvPxCardView_ReadSheet("one", &sheet) && !AvPxCardView_ReadSheet(nullptr, &sheet) && !AvPxCardView_ReadSheet("1", nullptr) && sheet == -5,
			"an eighth sheet, two figures, a number under nothing, a part of one, nothing, a word: not a sheet, and nothing is written");
	}

	printf("the waves counted every N frames, a developer's word (-rendercardwavescount=N)\n");
	{
		int frames = -5;

		Check(AvPxCardMaterial_WavesCountAsked() == 0, "not said: the waves are counted only with the probe's tell");
		Check(AvPxCardMaterial_ReadWavesCount("10", &frames) && frames == 10 && AvPxCardMaterial_ReadWavesCount("30 -dev", &frames) && frames == 30 && AvPxCardMaterial_ReadWavesCount("300\t", &frames) && frames == 300,
			"a whole number of frames from 10 to 300, then the word's end");
		frames = -5;
		Check(!AvPxCardMaterial_ReadWavesCount("9", &frames) && !AvPxCardMaterial_ReadWavesCount("301", &frames) && !AvPxCardMaterial_ReadWavesCount("3000", &frames) && !AvPxCardMaterial_ReadWavesCount("-30", &frames)
			&& !AvPxCardMaterial_ReadWavesCount("30.5", &frames) && !AvPxCardMaterial_ReadWavesCount("", &frames) && !AvPxCardMaterial_ReadWavesCount("often", &frames) && !AvPxCardMaterial_ReadWavesCount(nullptr, &frames)
			&& !AvPxCardMaterial_ReadWavesCount("30", nullptr) && frames == -5, "fewer than 10 frames, more than 300, a longer number, under nothing, a part of one, nothing, a word: not a count, and nothing is written");
	}

	printf("the older two grounds, a developer's word (-rendercardtwogrounds)\n");
	{
		Check(!AvPxCardTwoGrounds_Asked(), "not said: a water level's water lies on the level's own floors, and the one water surface draws it");
	}

	printf("the card's tallest picture held lower, a developer's word (-rendercardmostrows=N)\n");
	{
		int rows = -5;

		Check(AvPxCardMaterial_MostRowsAsked() == 0, "not said: the card's own most, as the device says it");
		Check(AvPxCardMaterial_ReadMostRows("1024", &rows) && rows == 1024 && AvPxCardMaterial_ReadMostRows("2048 -dev", &rows) && rows == 2048 && AvPxCardMaterial_ReadMostRows("4096\t", &rows) && rows == 4096,
			"1024, 2048 or 4096, then the word's end: the heights older cards hold");
		rows = -5;
		Check(!AvPxCardMaterial_ReadMostRows("512", &rows) && !AvPxCardMaterial_ReadMostRows("8192", &rows) && !AvPxCardMaterial_ReadMostRows("40960", &rows) && !AvPxCardMaterial_ReadMostRows("409", &rows)
			&& !AvPxCardMaterial_ReadMostRows("-4096", &rows) && !AvPxCardMaterial_ReadMostRows("4096.5", &rows) && !AvPxCardMaterial_ReadMostRows("", &rows) && !AvPxCardMaterial_ReadMostRows("tall", &rows)
			&& !AvPxCardMaterial_ReadMostRows(nullptr, &rows) && !AvPxCardMaterial_ReadMostRows("2048", nullptr) && rows == -5,
			"any other height, a longer or a shorter number, under nothing, a part of one, nothing, a word: no height, and nothing is written");
		Check(AvPxCardMaterial_MostRowsOf(16384) == 16384 && AvPxCardMaterial_MostRowsOf(0) == 0, "not said: the device's own, and a device that would say none stays none");
		AvPxCardMaterial_MostRowsAsked() = 2048;
		Check(AvPxCardMaterial_MostRowsOf(16384) == 2048 && AvPxCardMaterial_MostRowsOf(1024) == 1024 && AvPxCardMaterial_MostRowsOf(0) == 0, "said: the lower of the two, never more than the device's");
		AvPxCardMaterial_MostRowsAsked() = 0;
	}

	printf("\n%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed ? 1 : 0;
}
