// See avpx_data_rules.h. The checks are projload.cpp's own (Frost's TakeWater, TakeRain, TakeFall and AvPxData_ReadLevel; Drake's water trim fb8a9532), moved
// here word for word on 2026-11-29 by Melanikus (Dietrich) so a unit test can reach them (tests/avpx_data_rules_test.cpp).

#include "avpx_data_rules.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "chunk.hpp"   // ChildChunkFits: the loader's own test that a child chunk's size can be real

namespace AvPxRules
{
	int IntAt(char const *bytes, int at)
	{
		int value;

		memcpy(&value, bytes + at, 4);
		return value;
	}

	std::string Shown(char const *name)
	{
		std::string shown;

		for (int i = 0; i < 8; i++)
		{
			unsigned char const c = (unsigned char)name[i];

			if (c >= 0x20 && c < 0x7f)
			{
				shown += (char)c;
			}
			else
			{
				char hex[8];

				snprintf(hex, sizeof(hex), "\\x%02x", c);
				shown += hex;
			}
		}

		return shown;
	}

	std::string Plain(char const *name, int bytes)
	{
		std::string shown;

		for (int i = 0; i < bytes && name[i]; i++)
		{
			unsigned char const c = (unsigned char)name[i];

			shown += (c >= 0x20 && c < 0x7f) ? (char)c : '?';
		}

		return shown;
	}

	std::vector<Found> Walk(char const *start, int total)
	{
		std::vector<Found> found;
		int record = 0;

		for (char const *at = start; start && at - start < total;)
		{
			record++;

			Found one;

			one.record = record;

			// The same test the loader gives every chunk inside another. After a size that can't be real nothing else can be found
			if (!ChildChunkFits(at, start, total))
			{
				one.what = "the rest of AVPXDATA";
				one.why = "the record at byte " + std::to_string(at - start) + " gives a size that can't be real";
				found.push_back(one);
				break;
			}

			char const *const here = at;
			int const size = IntAt(here, 8);

			one.body = here + 12;
			one.bytes = size - 12;
			one.what = Shown(here);
			at += size;

			if (one.bytes < 4)
			{
				one.why = "it has no version";
				found.push_back(one);
				continue;
			}

			one.version = IntAt(one.body, 0);

			if (one.version < 1)
			{
				one.why = "version " + std::to_string(one.version) + " is below 1";
			}
			else if (!memcmp(here, "AVPXWATR", 8))
			{
				one.kind = 'W';
			}
			else if (!memcmp(here, "AVPXRAIN", 8))
			{
				one.kind = 'R';
			}
			else if (!memcmp(here, "AVPXFALL", 8))
			{
				one.kind = 'F';
			}
			else if (!memcmp(here, "AVPXRIDE", 8))
			{
				one.kind = 'C';   // carries: a track object that carries its riders
			}
			else
			{
				one.why = "a kind this AvPx doesn't read";
			}

			found.push_back(one);
		}

		return found;
	}

	// One of version 2's numbers, as the record keeps it: 0 is byDefault; else held from least to most, and when it is, *held gets the log's words
	// for it (added 2026-12-04 for the AvP port)
	static int WaterNumberHeld(int value, int byDefault, int least, int most, char const *field, char const *unit, std::string *held)
	{
		if (value == 0)
		{
			return byDefault;
		}

		if (value >= least && value <= most)
		{
			return value;
		}

		int const bound = value < least ? least : most;

		*held += std::string(held->empty() ? "" : "; ") + field + " " + std::to_string(value) + unit + (value < least ? " is below " : " is past ")
		         + std::to_string(bound) + unit + ": held at " + std::to_string(bound) + unit;
		return bound;
	}

	std::string WaterRecordWhy(int version, char const *body, int bytes, int surfacesSoFar, int mostSurfaces, WaterRecord *out)
	{
		if (version < 1)
		{
			return "version " + std::to_string(version) + " is below 1";
		}

		if (version > 2)
		{
			return "version " + std::to_string(version) + " is newer than this AvPx reads (2)";
		}

		// Version 2 is version 1's 160 bytes and then its four numbers (added 2026-12-04 for the AvP port)
		int const exact = version == 1 ? kWaterBodyBytes : kWaterBodyBytesV2;

		if (bytes != exact)
		{
			return "it is " + std::to_string(bytes) + " bytes, and version " + std::to_string(version) + " is exactly " + std::to_string(exact);
		}

		if (surfacesSoFar >= mostSurfaces)
		{
			return "a level has at most " + std::to_string(mostSurfaces) + " water surfaces";
		}

		int const xMin = IntAt(body, 4), zMin = IntAt(body, 8), xMax = IntAt(body, 12), zMax = IntAt(body, 16);
		int const y = IntAt(body, 20), repeat = IntAt(body, 24), stock = IntAt(body, 28);
		char const *const name = body + 32;
		char const *const fields[5] = { "x_min", "z_min", "x_max", "z_max", "y" };
		int const values[5] = { xMin, zMin, xMax, zMax, y };

		for (int i = 0; i < 5; i++)
		{
			if (values[i] < -kFarthest || values[i] > kFarthest)
			{
				return std::string(fields[i]) + " " + std::to_string(values[i]) + " is past +-" + std::to_string(kFarthest);
			}
		}

		if (xMin >= xMax || zMin >= zMax)
		{
			return "x " + std::to_string(xMin) + ".." + std::to_string(xMax) + ", z " + std::to_string(zMin) + ".." + std::to_string(zMax) +
			       ": each start must be below its end";
		}

		if (repeat != 0 && (repeat < 64 || repeat > kFarthest))
		{
			return "texture_repeat " + std::to_string(repeat) + " is neither 0 nor from 64 to " + std::to_string(kFarthest);
		}

		if (stock < 0 || stock > 5)
		{
			return "stock_water " + std::to_string(stock) + (stock < 0 ? " is below 0" : " is a stock picture this AvPx doesn't know (1 to 5)");
		}

		int length = 0;

		while (length < kNameBytes && name[length])
		{
			length++;
		}

		if (stock ? length != 0 : (length == 0 || length == kNameBytes))
		{
			return stock ? "it picks stock water " + std::to_string(stock) + " and also names a texture"
			             : (length ? "its texture name has no end inside its 128 bytes" : "its texture name is empty");
		}

		for (int i = 0; i < kNameBytes; i++)
		{
			unsigned char const c = (unsigned char)name[i];

			if ((i < length && (c < 0x20 || c > 0x7e)) || (i > length && c != 0))
			{
				return i < length ? "its texture name has a byte that isn't plain ASCII" : "its texture name's field has bytes after the name's end";
			}
		}

		out->xMin = xMin;
		out->zMin = zMin;
		out->xMax = xMax;
		out->zMax = zMax;
		out->y = y;
		out->repeat = repeat;
		out->stock = stock;
		out->name = stock ? std::string() : std::string(name, length);

		// Version 2's four numbers: each 0 for stock's, else held within its bounds (the log says so, and the record is kept). Version 1 keeps stock's
		out->square = kWaterSquare;
		out->spread = out->fade = out->swell = 100;
		out->held.clear();

		if (version == 2)
		{
			out->square = WaterNumberHeld(IntAt(body, kWaterBodyBytes), kWaterSquare, kWaterLeastSquare, kWaterMostSquare, "quad_size", " units", &out->held);
			out->spread = WaterNumberHeld(IntAt(body, kWaterBodyBytes + 4), 100, kWaterLeastPercent, kWaterMostPercent, "ripple_spread", "%", &out->held);
			out->fade = WaterNumberHeld(IntAt(body, kWaterBodyBytes + 8), 100, kWaterLeastPercent, kWaterMostPercent, "ripple_fade", "%", &out->held);
			out->swell = WaterNumberHeld(IntAt(body, kWaterBodyBytes + 12), 100, kWaterLeastPercent, kWaterMostPercent, "swell_speed", "%", &out->held);
		}

		return std::string();
	}

	std::string WaterPlaceWhy(WaterRecord const &r, bool anyModules, std::vector<Box> const &boxes, WaterPlace *out)
	{
		if (!anyModules)
		{
			return "the level has no modules";
		}

		long long least[3] = { 0, 0, 0 }, most[3] = { 0, 0, 0 };
		bool first = true;

		for (Box const &b : boxes)
		{
			for (int k = 0; k < 3; k++)
			{
				least[k] = first || b.low[k] < least[k] ? b.low[k] : least[k];
				most[k] = first || b.high[k] > most[k] ? b.high[k] : most[k];
			}

			first = false;
		}

		if (r.y < least[1] || r.y > most[1])
		{
			return "at y " + std::to_string(r.y) + " it is above or below the whole level (y " + std::to_string(least[1]) + ".." + std::to_string(most[1]) + ")";
		}

		long long const cutXMin = least[0] > r.xMin ? least[0] : r.xMin, cutXMax = most[0] < r.xMax ? most[0] : r.xMax;
		long long const cutZMin = least[2] > r.zMin ? least[2] : r.zMin, cutZMax = most[2] < r.zMax ? most[2] : r.zMax;

		if (cutXMin >= cutXMax || cutZMin >= cutZMax)
		{
			return "x " + std::to_string(r.xMin) + ".." + std::to_string(r.xMax) + ", z " + std::to_string(r.zMin) + ".." + std::to_string(r.zMax) +
			       " is wholly outside the level (x " + std::to_string(least[0]) + ".." + std::to_string(most[0]) + ", z " + std::to_string(least[2]) + ".." +
			       std::to_string(most[2]) + "): nothing is left of it inside";
		}

		// each cut number lies between the record's own two, which are within +-2^24, so each fits an int
		WaterPlace place;

		place.cut = true;
		place.xMin = (int)cutXMin;
		place.xMax = (int)cutXMax;
		place.zMin = (int)cutZMin;
		place.zMax = (int)cutZMax;
		place.trimmed = place.xMin != r.xMin || place.xMax != r.xMax || place.zMin != r.zMin || place.zMax != r.zMax;

		for (int k = 0; k < 3; k++)
		{
			place.least[k] = least[k];
			place.most[k] = most[k];
		}

		for (size_t i = 0; i < boxes.size(); i++)
		{
			Box const &b = boxes[i];

			if (b.low[0] < place.xMax && b.high[0] > place.xMin && b.low[2] < place.zMax && b.high[2] > place.zMin && b.low[1] <= r.y && r.y <= b.high[1])
			{
				place.modules.push_back((int)i);
			}
		}

		*out = place;   // cut: the caller logs a trim before this last check

		if (place.modules.empty())
		{
			return "at y " + std::to_string(r.y) + " it lies in none of the level's modules";
		}

		return std::string();
	}

	std::string FallRecordWhy(int version, char const *body, int bytes, int fallsSoFar, int mostFalls, FallRecord *out)
	{
		if (version > 1)
		{
			return "version " + std::to_string(version) + " is newer than this AvPx reads (1)";
		}

		if (bytes != kFallBodyBytes)
		{
			return "it is " + std::to_string(bytes) + " bytes, and version 1 is exactly " + std::to_string(kFallBodyBytes);
		}

		if (fallsSoFar >= mostFalls)
		{
			return "a level has at most " + std::to_string(mostFalls) + " waterfalls";
		}

		int const along = IntAt(body, 4), from = IntAt(body, 8), to = IntAt(body, 12), at = IntAt(body, 16);
		int const top = IntAt(body, 20), bottom = IntAt(body, 24), pours = IntAt(body, 28), scroll = IntAt(body, 32);
		int const alpha = IntAt(body, 36), spray = IntAt(body, 40), repeat = IntAt(body, 44), stock = IntAt(body, 48);
		char const *const name = body + 52;
		char const *const fields[5] = { "lip_from", "lip_to", "lip_at", "top_y", "bottom_y" };
		int const values[5] = { from, to, at, top, bottom };

		for (int i = 0; i < 5; i++)
		{
			if (values[i] < -kFarthest || values[i] > kFarthest)
			{
				return std::string(fields[i]) + " " + std::to_string(values[i]) + " is past +-" + std::to_string(kFarthest);
			}
		}

		// Each rule in words, the first one broken
		std::string const why = along != 0 && along != 1 ? "along " + std::to_string(along) + " is neither 0 (x) nor 1 (z)"
		                      : from >= to ? "lip_from " + std::to_string(from) + " is not below lip_to " + std::to_string(to)
		                      : top >= bottom ? "top_y " + std::to_string(top) + " is not above bottom_y " + std::to_string(bottom) + " (y grows downwards)"
		                      : pours != 1 && pours != -1 ? "pours " + std::to_string(pours) + " is neither +1 nor -1"
		                      : scroll < 0 || scroll > 100000 ? "scroll " + std::to_string(scroll) + " is not from 0 to 100000"
		                      : alpha < 0 || alpha > 255 ? "alpha " + std::to_string(alpha) + " is not from 0 to 255"
		                      : spray != 0 && spray != 1 ? "spray " + std::to_string(spray) + " is neither 0 nor 1"
		                      : repeat != 0 && (repeat < 64 || repeat > kFarthest) ? "texture_repeat " + std::to_string(repeat) + " is neither 0 nor from 64 to " + std::to_string(kFarthest)
		                      : stock < 0 || stock > 5 ? "stock_water " + std::to_string(stock) + " is not from 0 to 5"
		                      : std::string();

		if (!why.empty())
		{
			return why;
		}

		// The name, as a water surface's: plain ASCII, then a NUL inside the field, then nothing but zeros; all zeros with a stock picture
		int length = 0;

		while (length < kNameBytes && name[length])
		{
			length++;
		}

		bool nameKept = stock ? length == 0 : (length > 0 && length < kNameBytes);

		for (int i = 0; nameKept && i < kNameBytes; i++)
		{
			unsigned char const c = (unsigned char)name[i];

			nameKept = i < length ? (c >= 0x20 && c <= 0x7e) : c == 0;
		}

		if (!nameKept)
		{
			return stock ? "it picks stock water " + std::to_string(stock) + " and its texture field isn't all zeros"
			             : "its texture name isn't 1 to 127 plain ASCII bytes, a NUL and then only zeros";
		}

		out->along = along;
		out->from = from;
		out->to = to;
		out->at = at;
		out->top = top;
		out->bottom = bottom;
		out->pours = pours;
		out->scroll = scroll;
		out->alpha = alpha;
		out->spray = spray;
		out->repeat = repeat;
		out->stock = stock;
		out->name = stock ? std::string() : std::string(name, length);
		return std::string();
	}

	std::string FallPlaceWhy(FallRecord const &r, std::vector<Box> const &boxes, FallPlace *out)
	{
		// The level's own box, all its rooms together
		long long least[3] = { 0, 0, 0 }, most[3] = { 0, 0, 0 };
		bool any = false;

		for (Box const &b : boxes)
		{
			for (int k = 0; k < 3; k++)
			{
				least[k] = !any || b.low[k] < least[k] ? b.low[k] : least[k];
				most[k] = !any || b.high[k] > most[k] ? b.high[k] : most[k];
			}

			any = true;
		}

		if (!any)
		{
			return "the level has no modules";
		}

		// CUT TO THE LEVEL'S BOX, as a water surface is (Drake's trim): the lip along its axis, the top and the foot in y. Each cut number lies between the record's
		// own two, which are within +-2^24, so each fits an int
		int const lip = r.along == 0 ? 0 : 2, other = r.along == 0 ? 2 : 0;

		if (r.at < least[other] || r.at > most[other])
		{
			return "its lip_at " + std::to_string(r.at) + " is outside the level (" + std::to_string(least[other]) + ".." + std::to_string(most[other]) + ")";
		}

		long long const cutFrom = least[lip] > r.from ? least[lip] : r.from, cutTo = most[lip] < r.to ? most[lip] : r.to;
		long long const cutTop = least[1] > r.top ? least[1] : r.top, cutBottom = most[1] < r.bottom ? most[1] : r.bottom;

		if (cutFrom >= cutTo || cutTop >= cutBottom)
		{
			return "its sheet is wholly outside the level: nothing is left of it inside";
		}

		FallPlace place;

		// The modules the sheet passes through: drawn while one of them is on screen
		for (size_t i = 0; i < boxes.size(); i++)
		{
			Box const &b = boxes[i];

			if (b.low[lip] < cutTo && b.high[lip] > cutFrom && b.low[other] <= r.at && r.at <= b.high[other] && b.low[1] < cutBottom && b.high[1] > cutTop)
			{
				place.modules.push_back((int)i);
			}
		}

		if (place.modules.empty())
		{
			return "its sheet lies in none of the level's modules";
		}

		place.from = (int)cutFrom;
		place.to = (int)cutTo;
		place.top = (int)cutTop;
		place.bottom = (int)cutBottom;
		*out = place;
		return std::string();
	}

	std::string RainRecordWhy(int version, char const *body, int bytes, int modulesSoFar, int mostModules, int mostIndex, std::vector<int> const &earlier,
	                          RainRecord *out)
	{
		if (version != 1 && version != 2 && version != 3)
		{
			return "version " + std::to_string(version) + " is newer than this AvPx reads (3)";
		}

		// Version 2 is version 1's 72 bytes and then its intensity; version 3 is version 2's and then its wind (wind per room)
		int const exact = version == 1 ? kRainBodyBytes : (version == 2 ? kRainBodyBytesV2 : kRainBodyBytesV3);

		if (bytes != exact)
		{
			return "it is " + std::to_string(bytes) + " bytes, and version " + std::to_string(version) + " is exactly " + std::to_string(exact);
		}

		if (modulesSoFar >= mostModules)
		{
			return "a level has at most " + std::to_string(mostModules) + " modules that rain";
		}

		int const index = IntAt(body, 4);

		if (index < 0 || index > mostIndex)
		{
			return "object index " + std::to_string(index) + " is not from 0 to " + std::to_string(mostIndex);
		}

		// The name: 1 to 63 plain ASCII bytes, a NUL, then only zeros, so one name is written only one way
		char name[kRainNameBytes];

		memcpy(name, body + 8, sizeof(name));

		int length = 0;

		while (length < (int)sizeof(name) && name[length])
		{
			length++;
		}

		bool plain = length > 0 && length < (int)sizeof(name);

		for (int i = 0; plain && i < (int)sizeof(name); i++)
		{
			unsigned char const c = (unsigned char)name[i];

			plain = i < length ? (c >= 0x20 && c < 0x7f) : c == 0;
		}

		if (!plain)
		{
			return "its module name isn't 1 to 63 plain ASCII bytes, a NUL and then only zeros";
		}

		RainRecord made;

		made.index = index;
		made.name.assign(name, length);

		// Version 2's intensity, in hundredths of a drop per 100 square metres (the editor writes 1 to 10000, 244 by default). Below 1 is no rain at all, so
		// the record is left out; past 10000 it is held at 10000 and kept, and the log says so. Version 1 keeps 0: Colony's density, exactly as before
		if (version >= 2)
		{
			int const intensity = IntAt(body, kRainBodyBytes);

			if (intensity < kRainLeastIntensity)
			{
				return RainNamed(made) + "'s intensity " + std::to_string(intensity) + " is below " + std::to_string(kRainLeastIntensity)
				       + " (hundredths of a drop per 100 square metres)";
			}

			made.intensity = intensity < kRainMostIntensity ? intensity : kRainMostIntensity;

			if (intensity > kRainMostIntensity)
			{
				made.held = RainNamed(made) + "'s intensity " + std::to_string(intensity) + " is past " + std::to_string(kRainMostIntensity)
				            + " (" + std::to_string(kRainMostIntensity / 100) + " drops per 100 square metres): held at " + std::to_string(kRainMostIntensity);
			}
		}

		// Version 3's wind: a direction of 0 to 359 degrees and a lean of 0 to kRainMostLean. A number that can't be real (Tao 3) makes the rain fall
		// straight down: the record is kept, and the log says so
		if (version == 3)
		{
			int const direction = IntAt(body, kRainBodyBytesV2), lean = IntAt(body, kRainBodyBytesV2 + 4);

			if (direction < 0 || direction > 359 || lean < 0 || lean > kRainMostLean)
			{
				made.windDirection = 0;
				made.windLean = 0;
				made.windHeld = RainNamed(made) + "'s wind (toward " + std::to_string(direction) + " degrees, leaning " + std::to_string(lean)
				                + ") isn't a direction of 0 to 359 and a lean of 0 to " + std::to_string(kRainMostLean) + ": its rain falls straight down";
			}
			else
			{
				made.windDirection = direction;
				made.windLean = lean;
			}
		}

		for (int const e : earlier)
		{
			if (e == index)
			{
				return RainNamed(made) + " is already named by an earlier record";
			}
		}

		*out = made;
		return std::string();
	}

	std::string RainNamed(RainRecord const &r)
	{
		return "module #" + std::to_string(r.index) + " \"" + r.name + "\"";
	}

	// AVPXRIDE (avpx_data_rules.h). Added 2026-12-02 by Melanikus (Frost)
	std::string RideRecordWhy(int version, char const *body, int bytes, int ridesSoFar, int mostRides, int mostIndex, std::vector<int> const &earlier,
	                          RideRecord *out)
	{
		if (version != 1)
		{
			return "version " + std::to_string(version) + " is newer than this AvPx reads (1)";
		}

		if (bytes != kRideBodyBytes)
		{
			return "it is " + std::to_string(bytes) + " bytes, and version 1 is exactly " + std::to_string(kRideBodyBytes);
		}

		if (ridesSoFar >= mostRides)
		{
			return "a level has at most " + std::to_string(mostRides) + " track objects that carry riders";
		}

		int const index = IntAt(body, 4);

		if (index < 0 || index > mostIndex)
		{
			return "object index " + std::to_string(index) + " is not from 0 to " + std::to_string(mostIndex);
		}

		// The name: 1 to 63 plain ASCII bytes, a NUL, then only zeros, so one name is written only one way
		char name[kRideNameBytes];

		memcpy(name, body + 8, sizeof(name));

		int length = 0;

		while (length < (int)sizeof(name) && name[length])
		{
			length++;
		}

		bool plain = length > 0 && length < (int)sizeof(name);

		for (int i = 0; plain && i < (int)sizeof(name); i++)
		{
			unsigned char const c = (unsigned char)name[i];

			plain = i < length ? (c >= 0x20 && c < 0x7f) : c == 0;
		}

		if (!plain)
		{
			return "its object name isn't 1 to 63 plain ASCII bytes, a NUL and then only zeros";
		}

		for (int i : earlier)
		{
			if (i == index)
			{
				return "object #" + std::to_string(index) + " is named by an earlier record already";
			}
		}

		if (out)
		{
			out->index = index;
			out->name.assign(name, length);
		}

		return std::string();
	}

	std::string RideObjectWhy(RideRecord const &r, bool found, bool isTrackObject, char const *objectName, int objectBytes, bool made)
	{
		if (!found)
		{
			return RideNamed(r) + " is not in this map (renamed or deleted?)";
		}

		int objectLength = 0;

		while (objectName && objectLength < objectBytes && objectName[objectLength])
		{
			objectLength++;
		}

		if (!objectName || objectLength != (int)r.name.size() || memcmp(objectName, r.name.data(), r.name.size()))
		{
			return "object #" + std::to_string(r.index) + " is \"" + Plain(objectName ? objectName : "", objectLength) + "\", not \"" + r.name + "\" (renamed?)";
		}

		if (!isTrackObject)
		{
			return RideNamed(r) + " is not a track object (a placed object with a track and strategy 72 or 80)";
		}

		if (!made)
		{
			return RideNamed(r) + " was not made by the game (its track couldn't be set up)";
		}

		return std::string();
	}

	std::string RideTrackWhy(std::vector<RideSection> const &sections, int speedMultiplier)
	{
		if (sections.empty())
		{
			return "its track has no sections";
		}

		// the speed multiplier, as the track's timer takes it (65536 is one): below one a track only goes slower
		long long const multiplier = speedMultiplier > 65536 ? speedMultiplier : 65536;

		for (size_t s = 0; s < sections.size(); s++)
		{
			RideSection const &section = sections[s];
			std::string const which = "its track's section " + std::to_string(s + 1) + " of " + std::to_string(sections.size());

			if (section.time <= 0)
			{
				return which + " has no time: it would move at once";
			}

			// Its length, each part within +-2^31 (a sum of two whole numbers), so the squares sum within 2^63
			double const x = (double)section.travel[0], y = (double)section.travel[1], z = (double)section.travel[2];
			double const length = sqrt(x * x + y * y + z * z);

			// speed = length / (time / 65536 s) * multiplier / 65536 = length * multiplier / time
			if (length * (double)multiplier > (double)kRideMostSpeed * section.time)
			{
				return which + " moves faster than " + std::to_string(kRideMostSpeed / 1000) + " m a second";
			}

			if ((double)section.turn * (double)multiplier > (double)kRideMostTurn * section.time)
			{
				return which + " turns faster than a whole turn a second";
			}
		}

		return std::string();
	}

	std::string RideNamed(RideRecord const &r)
	{
		return "track object #" + std::to_string(r.index) + " \"" + r.name + "\"";
	}

	std::string RainObjectWhy(RainRecord const &r, bool found, bool isModule, char const *objectName, int objectBytes)
	{
		if (!found)
		{
			return RainNamed(r) + " is not in this map (renamed or deleted?)";
		}

		if (!isModule)
		{
			return "object #" + std::to_string(r.index) + " is not one of this level's modules";
		}

		int objectLength = 0;

		while (objectLength < objectBytes && objectName[objectLength])
		{
			objectLength++;
		}

		if (objectLength != (int)r.name.size() || memcmp(objectName, r.name.data(), r.name.size()))
		{
			return "object #" + std::to_string(r.index) + " is \"" + Plain(objectName, objectLength) + "\", not \"" + r.name + "\" (renamed?)";
		}

		return std::string();
	}

	std::string RainBoxWhy(RainRecord const &r, bool hasModule, Box const &box)
	{
		if (!hasModule)
		{
			return RainNamed(r) + " has no module of its own in the game";
		}

		// Its box: every number within +-2^24, so no width, area or drop place can overflow
		long long const numbers[6] = { box.low[0], box.low[1], box.low[2], box.high[0], box.high[1], box.high[2] };

		for (int k = 0; k < 6; k++)
		{
			if (numbers[k] < -kFarthest || numbers[k] > kFarthest)
			{
				return RainNamed(r) + "'s box goes past +-" + std::to_string(kFarthest);
			}
		}

		if (numbers[3] <= numbers[0] || numbers[5] <= numbers[2] || numbers[4] <= numbers[1])
		{
			return RainNamed(r) + "'s box has no width, depth or height, so no rain can fall in it";
		}

		return std::string();
	}

	// The drops one module wants, at least one. Version 1 (intensity 0): Colony's density, area / 41,000,000, exactly as before version 2. Version 2: the area
	// in square units (1 mm x 1 mm), and 100 square metres is 10^8 of them, so drops = area / 10^8 x intensity / 100. The area is cut to whole hundreds
	// first (square centimetres), so the product stays inside 64 bits: at most 2^50 / 100 x 100000, about 1.1 x 10^18 (2^50 x 100000 would be past 2^63)
	static long long RainWanted(long long area, int intensity)
	{
		area = area > 0 ? area : 0;
		intensity = intensity < 0 ? 0 : (intensity < kRainMostIntensity ? intensity : kRainMostIntensity);

		long long const want = intensity == 0 ? area / kRainAreaPerDrop : (area / 100) * intensity / 100000000;

		return want > 0 ? want : 1;
	}

	std::vector<int> RainDrops(std::vector<long long> const &areas, std::vector<int> const &intensities, int mostDrops)
	{
		long long wanted = 0;

		// the pool held from 0 to kRainMostPool, so a share's sum below (a module's want, at most about 1.1 x 10^10, times the pool) stays inside 64 bits
		mostDrops = mostDrops < 0 ? 0 : (mostDrops < kRainMostPool ? mostDrops : kRainMostPool);

		for (size_t i = 0; i < areas.size(); i++)
		{
			wanted += RainWanted(areas[i], i < intensities.size() ? intensities[i] : 0);   // each at most about 1.1 x 10^10
		}

		// PAST THE POOL, one drop is kept for every module first, and only what is left is shared alike by want (Vasquez's rule; Bishop, 2026-11-30). Shared
		// by want alone, a big module ahead of small ones took so much that the smalls' "at least one" used the pool up, and the last went without: STARVED
		// (Frost's control: 1,000,000 wanted ahead of ten that want one, a pool of 131,072: 131,070, 1, 1 and eight 0s). Now the sum is at most
		// (mostDrops - modules) + modules, the pool. With more modules than drops (never in a level: 1024 records against 131,072) each gets one while the
		// pool lasts, and the last go without
		long long const spare = (long long)mostDrops - (long long)areas.size();
		std::vector<int> drops;
		int used = 0;

		for (size_t i = 0; i < areas.size(); i++)
		{
			long long want = RainWanted(areas[i], i < intensities.size() ? intensities[i] : 0);

			if (wanted > mostDrops)
			{
				want = spare > 0 ? want * spare / wanted + 1 : 1;   // want x spare: at most about 1.1 x 10^10 x 2^20, about 1.2 x 10^16, inside 64 bits
			}

			int const left = mostDrops - used;
			int const got = want < left ? (int)want : left;

			drops.push_back(got);
			used += got;
		}

		return drops;
	}

	int FallFootWater(int along, int from, int to, int at, int topY, int bottomY, std::vector<Surface> const &surfaces)
	{
		for (size_t s = 0; s < surfaces.size(); s++)
		{
			Surface const &surface = surfaces[s];
			int const lipMin = along == 0 ? surface.xMin : surface.zMin, lipMax = along == 0 ? surface.xMax : surface.zMax;
			int const otherMin = along == 0 ? surface.zMin : surface.xMin, otherMax = along == 0 ? surface.zMax : surface.xMax;

			if (surface.y > topY && surface.y <= bottomY && lipMin < to && lipMax > from && otherMin <= at && at <= otherMax)
			{
				return (int)s;
			}
		}

		return -1;
	}

	int FallSprayDrops(int from, int to, bool spray, int sprayers, int mostDrops)
	{
		int const share = sprayers ? mostDrops / sprayers : 0;
		// About one drop to 15 cm of lip, 8 at least and 300 at most: stock's spray drops are big and glowing, so they add up, and 300 on a 4.5 m lip were one
		// white blob (bed831eb's run, 2026-11-29)
		int const wanted = (to - from) / 150 < 8 ? 8 : ((to - from) / 150 > 300 ? 300 : (to - from) / 150);

		return spray ? (share < wanted ? share : wanted) : 0;
	}

	void WaterTiles(long long width, long long depth, int startSquare, int tileSquares, int mostTiles, int *square, int *tilesX, int *tilesZ)
	{
		int s = startSquare;

		for (;;)
		{
			long long const span = (long long)tileSquares * s;
			long long const across = (width + span - 1) / span, deep = (depth + span - 1) / span;

			if (across * deep <= mostTiles)
			{
				*square = s;
				*tilesX = (int)across;
				*tilesZ = (int)deep;
				return;
			}

			s *= 2;   // a tile covers the whole surface by 2^25 / 127 < 2^19, so this stays small
		}
	}

	void WaterTilesInBudget(std::vector<SurfaceTiles> *surfaces, int tileSquares, int mostTiles)
	{
		for (;;)
		{
			long long total = 0, most = 0;
			size_t biggest = 0;

			for (size_t i = 0; i < surfaces->size(); i++)
			{
				long long const tiles = (long long)(*surfaces)[i].tilesX * (*surfaces)[i].tilesZ;

				total += tiles;

				if (tiles > most)
				{
					most = tiles;
					biggest = i;
				}
			}

			// within the budget, or every surface already one tile (nothing left to grow)
			if (total <= mostTiles || most <= 1)
			{
				return;
			}

			SurfaceTiles &surface = (*surfaces)[biggest];

			// its square is below 2^19 (WaterTiles), so twice it is far inside an int
			WaterTiles(surface.width, surface.depth, surface.square * 2, tileSquares, mostTiles, &surface.square, &surface.tilesX, &surface.tilesZ);
			surface.grown = true;
		}
	}
}
