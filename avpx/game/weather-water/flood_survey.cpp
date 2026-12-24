// flood_survey.cpp: see flood_survey.h. Written 2026-12-24 for the AvP port.

#include "flood_survey.h"

#include <algorithm>
#include <cmath>

#include "alien_ways_level.h"   // AlienWaysLevelDoor: the doors the roofs' making keeps
#include "avpx_rain_doors.h"
#include "avpx_rain_roofs.h"
#include "avpx_weather_ask.h"
#include "avpx_weather_buildup.h"
#include "card_material.h"
#include "real_numbers.h"   // IsRealNumber: a height told to be no number by its bits (the game is built with /fp:fast)
#include "sky_volumes.h"    // AvPxSkyLevel_Forget
#include "snow_card.h"
#include "snow_cover.h"
#include "water_under_cover.h"   // kAvPxUnderCoverMostSheets

namespace
{
	// EVERY GLOBAL THE CALL SETS, kept at its start and put back at its end, whatever way the call ends
	struct KeptGlobals
	{
		AvPxWeatherAsk ask;
		bool cut, card, floors;
		int material;
		std::vector<AvPxRoofMap> roofs;   // what AvPxRain_BuildRoofs fills: the rain's roof maps, its sky and the doors it follows (its sky's polygon list is given back by AvPxSkyLevel_Forget)
		long long sky;
		bool skyKnown;
		std::vector<AlienWaysLevelDoor> doors;

		KeptGlobals() : ask(AvPxWeather_AskToSet()), cut(AvPxSnowCover_Cut()), card(AvPxSnowCard_On()), floors(AvPxCardFloors_Asked()), material(AvPxCardMaterial_Asked()),
			sky(AvPxRainSky), skyKnown(AvPxRainSkyKnown), doors(AvPxRainDoors_Kept())
		{
			roofs.swap(AvPxRainRoofs);   // (the roofs' making starts by clearing them)
		}

		~KeptGlobals()
		{
			AvPxWeather_AskToSet() = ask;
			AvPxSnowCover_Cut() = cut;
			AvPxSnowCard_On() = card;
			AvPxCardFloors_Asked() = floors;
			AvPxCardMaterial_Asked() = material;
			AvPxRainRoofs.swap(roofs);
			AvPxRainSky = sky;
			AvPxRainSkyKnown = skyKnown;
			AvPxRainDoors_Keep(doors);
		}
	};

	// A height the game holds, as a whole number of world units, or false when it is no number or past what a 32-bit number holds (a place the game was given badly)
	bool WholeHeight(float y, int32_t *whole)
	{
		if (!IsRealNumber(y) || y > 1.0e9f || y < -1.0e9f)
		{
			return false;
		}

		*whole = (int32_t)std::lround(y);
		return true;
	}

	// A cell's share of open sky, 0 to 100, from the map's fine mask: the subcells of the cell that are open, over all of them. A map with no fine mask gives 100 for an open cell and 0 for the rest
	uint8_t SkyPercent(AvPxBuildUpModule const &m, int cellX, int cellZ)
	{
		size_t const cell = (size_t)cellZ * (size_t)m.cellsX + (size_t)cellX;
		size_t const fine = (size_t)(m.fine > 0 ? m.fine : 0);
		size_t const across = (size_t)m.cellsX * fine;

		if (fine == 0 || m.openFine.size() != (size_t)m.cellsX * (size_t)m.cellsZ * fine * fine)
		{
			return m.open[cell] ? 100 : 0;
		}

		size_t open = 0;

		for (size_t j = 0; j < fine; j++)
		{
			for (size_t i = 0; i < fine; i++)
			{
				open += m.openFine[((size_t)cellZ * fine + j) * across + (size_t)cellX * fine + i] ? 1u : 0u;
			}
		}

		return (uint8_t)(open * 100u / (fine * fine));
	}

	bool ByHeight(AvPxFloodFloor const &a, AvPxFloodFloor const &b)
	{
		return a.y < b.y;
	}
}

bool AvPxFlood_Survey(WeatherSettings::Settings const &asked, AvPxFloodSurvey *out, std::string *why)
{
	if (!out || !why)
	{
		return false;
	}

	*out = AvPxFloodSurvey();
	why->clear();

	if (asked.kind != WeatherSettings::kRain && asked.kind != WeatherSettings::kSnow)
	{
		*why = "the level has no weather asked for, so there is nothing to find";
		return false;
	}

	if (!AvPxBuildUpModules.empty() || AvPxBuildUpCardInputs.made)
	{
		*why = "the game's own weather map is made (a level is being played): giving it back would take the weather from the level";
		return false;
	}

	{
		KeptGlobals const kept;

		AvPxWeatherAsk &ask = AvPxWeather_AskToSet();

		ask = AvPxWeatherAsk();
		ask.kind = asked.kind == WeatherSettings::kRain ? AvPxWeatherAsk::Rain : AvPxWeatherAsk::Snow;
		ask.buildUp = asked.buildUp;
		ask.density = asked.density;
		ask.crystalShare = asked.crystalShare;
		AvPxSnowCover_Cut() = true;
		AvPxSnowCard_On() = true;

		if (asked.kind == WeatherSettings::kRain)
		{
			AvPxCardMaterial_Asked() = kAvPxCardMaterialWater;
			AvPxCardFloors_Asked() = true;
		}

		AvPxRain_BuildRoofs();
		AvPxBuildUp_Make();

		if (AvPxBuildUpModules.size() != 1 || AvPxBuildUpModules[0].cellsX < 1 || AvPxBuildUpModules[0].cellsZ < 1 || AvPxBuildUpModules[0].cellSize < 1)
		{
			*why = "the game made no weather map of this level (it has no module with weather, or too many cells for one map)";
		}
		else
		{
			AvPxBuildUpModule const &m = AvPxBuildUpModules[0];
			long long const cells = (long long)m.cellsX * (long long)m.cellsZ;

			if (cells > (long long)kAvPxBuildUpMostCells || m.open.size() != (size_t)cells || m.groundY.size() != (size_t)cells)
			{
				*why = "the game's weather map did not hold what it should (a map past its own caps)";
			}
			else
			{
				out->cellMm = m.cellSize;
				out->x0 = m.originX;
				out->z0 = m.originZ;
				out->cellsX = m.cellsX;
				out->cellsZ = m.cellsZ;
				out->skyPercent.assign((size_t)cells, 0);
				out->firstFloor.assign((size_t)cells + 1, 0);
				out->leftOff.assign((size_t)cells, 0);

				int sheets = 0;
				uint8_t const *has = nullptr;
				float const *heights = nullptr;
				int32_t const *sky = nullptr;
				bool const byFloors = AvPxBuildUp_FloorSheets(&sheets, &has, &heights, &sky) && sheets >= 1 && sheets <= kAvPxUnderCoverMostSheets && has && heights;
				bool const under = m.under.size() == (size_t)cells && m.underY.size() == (size_t)cells;

				out->listedFloors = byFloors;

				if (byFloors)
				{
					AvPxBuildUp_FloorsLeftOut(&out->floorsLeftOut, &out->floorsRefused);

					size_t counted = 0;
					uint8_t const *const byCell = AvPxBuildUp_FloorsLeftOffByCell(&counted);

					if (byCell && counted == (size_t)cells)
					{
						out->leftOff.assign(byCell, byCell + counted);
					}
				}

				for (int z = 0; z < m.cellsZ; z++)
				{
					for (int x = 0; x < m.cellsX; x++)
					{
						size_t const c = (size_t)z * (size_t)m.cellsX + (size_t)x;
						size_t const first = out->floors.size();

						out->skyPercent[c] = SkyPercent(m, x, z);

						if (byFloors)
						{
							for (int s = 0; s < sheets; s++)
							{
								if (!has[(size_t)s * (size_t)cells + c])
								{
									continue;
								}

								AvPxFloodFloor floor;

								if (!WholeHeight(heights[(size_t)s * (size_t)cells + c], &floor.y))
								{
									out->floorsRefused++;
									continue;
								}

								floor.underSky = sky && sky[c] == s ? 1 : 0;

								out->floors.push_back(floor);
							}
						}
						else
						{
							AvPxFloodFloor floor;

							if (m.open[c] && WholeHeight((float)m.groundY[c], &floor.y))
							{
								floor.underSky = 1;
								out->floors.push_back(floor);
							}

							if (under && m.under[c] && WholeHeight((float)m.underY[c], &floor.y))
							{
								floor.underSky = 0;
								out->floors.push_back(floor);
							}
						}

						std::sort(out->floors.begin() + (std::ptrdiff_t)first, out->floors.end(), ByHeight);
						out->firstFloor[c + 1] = (uint32_t)out->floors.size();
					}
				}

				out->made = true;
			}
		}

		for (AvPxBuildUpWarning const &warning : AvPxBuildUpWarnings)
		{
			AvPxFloodWarning said;

			said.kind = warning.kind;
			said.count = warning.count;
			said.words = AvPxBuildUp_WarnWords(warning.kind);
			said.detail = warning.detail;
			out->warnings.push_back(said);
		}

		out->warningsPast = AvPxBuildUpWarningsPast;
		AvPxBuildUp_Forget();
		AvPxSkyLevel_Forget();
	}

	return out->made;
}
