// flood_apply.h: THE LEVEL'S FLOOD AND SNOW SETTINGS, PUT ON THE GAME (the AVPXFLOD record's apply; flood_settings.h is the record itself). Written 2026-12-27 for the AvP port.
//
// WHAT IT DOES. Each launch word of the flood and the snow (-dev -rendercardwave=, -renderfog=height, ...) sets one thing in the game as it starts, in an accessor the game
// reads (card_material.h, height_fog.h, avpx_snow_balls.h, snow_cover.h, water_taps.h). A level that carries the record sets the same things, field by field, with no -dev
// and no launch word: each field that is not -1 does what its word does, and -1 leaves the game as it started.
//   - A LAUNCH WORD WHOSE VALUE WAS TAKEN WINS FOR ITS OWN FIELD ONLY, and the level's other fields are applied as they are (a test of one setting on a mapped level says one
//     word). A word with a bad value is no setting: the game left it out, and the field takes the level's value, or the game's own. How the apply knows a word was taken:
//       - the card's five numbers and the rain look say it in their accessor (-1 is "not asked": a number of 0 or more was asked), the height fog and "no rain feeds the flood"
//         by being on (they are off as the game starts), so these are READ;
//       - the snow balls, the snow at a wall's foot, the wall pattern and the material have a way to say the game's own again (8 balls, keep, world, snow), so a word that says it
//         leaves no trace in the accessor: winmain.cpp notes it, one bit a field and one for the material (SayWord, only when the word's value is taken).
//   - THE LEVEL'S OWN IS PUT BACK AT THE LEVEL'S END (PutBack, from AvPxData_ForgetLevel): these are the game's own switches for the whole run, so a level that sets them must give
//     them back as they were, or the next level, which may carry no record, would play with this one's.
// Plain headers only (the accessors are inline): a test applies a record and reads what the game would read.

#ifndef FLOOD_APPLY_H
#define FLOOD_APPLY_H

#include "avpx_snow_balls.h"
#include "card_material.h"
#include "flood_settings.h"
#include "height_fog.h"
#include "snow_cover.h"
#include "water_taps.h"

namespace FloodApply
{
	// the bit of the material's word (-rendercardmaterial=) beside the table's one a field
	int const kMaterialWord = FloodSettings::kFieldCount;

	// WHICH LAUNCH WORDS WERE TAKEN this run, for the few that leave no trace in their accessor: one bit a field of the table (its index) and one for the material; winmain.cpp sets
	// them as it takes the words' values
	inline unsigned &WordsSaid()
	{
		static unsigned said = 0;
		return said;
	}

	inline void SayWord(int field)
	{
		WordsSaid() |= 1u << field;
	}

	inline bool WordSaid(int field)
	{
		return (WordsSaid() & (1u << field)) != 0;
	}

	// what each accessor held before a level's record was put on, to be given back
	struct Held
	{
		bool held = false;
		int material = 0;
		bool noRain = false, fog = false, ballsDrawn = true, wallFoot = true, wallPattern = true;
		int ballsPerMetre = 0;
		double wave = -1.0, clear = -1.0, shake = -1.0, mirror = -1.0, roughness = -1.0, rainLook = -1.0;
	};

	inline Held &HeldState()
	{
		static Held held;
		return held;
	}

	// THE LEVEL'S OWN GIVEN BACK: every accessor as it was before Apply (nothing when nothing was put on)
	inline void PutBack()
	{
		Held &was = HeldState();

		if (!was.held)
		{
			return;
		}

		AvPxCardMaterial_Asked() = was.material;
		AvPxWaterTaps::NoRain() = was.noRain;
		HeightFog_On() = was.fog;
		AvPxSnowBallsDrawn() = was.ballsDrawn;
		AvPxSnowBallsPerMetre() = was.ballsPerMetre;
		AvPxSnowWallFoot_Keep() = was.wallFoot;
		AvPxSnowWallPattern_World() = was.wallPattern;
		AvPxCardMaterial_WaveAsked() = was.wave;
		AvPxCardMaterial_ClearAsked() = was.clear;
		AvPxCardMaterial_ShakeAsked() = was.shake;
		AvPxCardMaterial_MirrorAsked() = was.mirror;
		AvPxCardMaterial_RoughnessAsked() = was.roughness;
		AvPxRain_LookAsked() = was.rainLook;
		was = Held();
	}

	// whether an accessor of the card's numbers was asked by a word (-1: not asked)
	inline bool Asked(double accessor)
	{
		return accessor >= 0.0;
	}

	// THE LEVEL'S SETTINGS PUT ON, each field that is not -1 and whose launch word was not taken (the material too). The answer is how many it set. A record put on before and not given
	// back is given back first
	inline int Apply(FloodSettings::Settings const &settings)
	{
		using namespace FloodSettings;

		PutBack();

		Held &was = HeldState();

		was.held = true;
		was.material = AvPxCardMaterial_Asked();
		was.noRain = AvPxWaterTaps::NoRain();
		was.fog = HeightFog_On();
		was.ballsDrawn = AvPxSnowBallsDrawn();
		was.ballsPerMetre = AvPxSnowBallsPerMetre();
		was.wallFoot = AvPxSnowWallFoot_Keep();
		was.wallPattern = AvPxSnowWallPattern_World();
		was.wave = AvPxCardMaterial_WaveAsked();
		was.clear = AvPxCardMaterial_ClearAsked();
		was.shake = AvPxCardMaterial_ShakeAsked();
		was.mirror = AvPxCardMaterial_MirrorAsked();
		was.roughness = AvPxCardMaterial_RoughnessAsked();
		was.rainLook = AvPxRain_LookAsked();

		int set = 0;

		if (!WordSaid(kMaterialWord))
		{
			AvPxCardMaterial_Asked() = settings.material;
			set++;
		}

		for (int i = 0; i < kFieldCount; i++)
		{
			int const value = settings.field[i];

			if (value == kGameOwn || WordSaid(i))
			{
				continue;
			}

			set++;

			switch (i)
			{
				case kRainFeeds:    if (AvPxWaterTaps::NoRain()) { set--; } else { AvPxWaterTaps::NoRain() = value == kNo; } break;   // (on: the word was taken)
				case kFog:          if (HeightFog_On()) { set--; } else { HeightFog_On() = value == kYes; } break;                    // (on: the word was taken)
				case kWave:         if (Asked(AvPxCardMaterial_WaveAsked())) { set--; } else { AvPxCardMaterial_WaveAsked() = (double)value; } break;
				case kClear:        if (Asked(AvPxCardMaterial_ClearAsked())) { set--; } else { AvPxCardMaterial_ClearAsked() = (double)value; } break;
				case kShake:        if (Asked(AvPxCardMaterial_ShakeAsked())) { set--; } else { AvPxCardMaterial_ShakeAsked() = (double)value; } break;
				case kMirror:       if (Asked(AvPxCardMaterial_MirrorAsked())) { set--; } else { AvPxCardMaterial_MirrorAsked() = (double)value; } break;
				case kRoughness:    if (Asked(AvPxCardMaterial_RoughnessAsked())) { set--; } else { AvPxCardMaterial_RoughnessAsked() = (double)value / 1000.0; } break;
				case kRainLook:     if (Asked(AvPxRain_LookAsked())) { set--; } else { AvPxRain_LookAsked() = (double)value; } break;
				case kBalls:
					if (value == 0)
					{
						AvPxSnowBallsDrawn() = false;   // none drawn (the word's 0): the list is still made as dense as without it
					}
					else
					{
						AvPxSnowBallsPerMetre() = value;
						AvPxSnowBallsDrawn() = true;
					}
					break;
				case kWallFoot:     AvPxSnowWallFoot_Keep() = value == kYes; break;
				case kWallPattern:  AvPxSnowWallPattern_World() = value == kYes; break;
				default: set--; break;
			}
		}

		return set;
	}
}

#endif
