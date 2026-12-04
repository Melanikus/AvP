// avpx_data_rules_test.cpp: AvPx's AVPXDATA READERS ON HOSTILE RECORDS (Bishop's Tao 3 card, 2026-11-29: "a DETERMINISTIC unit test of AvPx's AVPXDATA readers
// (TakeWater, TakeRain and the fall reader) on hostile records"). Written 2026-11-29 by Melanikus (Dietrich), REVIEW Frost. Every record here is made byte by byte
// and handed to 3dc/avp/avpx_data_rules.h, the readers' own checks (moved out of projload.cpp word for word for this), and each answer is compared with the exact
// words the game's log gives. A level is hostile input (Tao 3): every rule is tried at its edge and past it, with the int's own extremes too.
//
// Each check prints "ok" or "FAILED"; the last line says "<n> checks, <m> failed", and the test gives back 1 when any failed.

#include <limits.h>
#include <stdio.h>
#include <string.h>

#include <string>
#include <vector>

#include "avpx_data_rules.h"

static int checks = 0, checksFailed = 0;

static void Check(bool ok, std::string const &what)
{
	checks++;
	checksFailed += ok ? 0 : 1;
	printf("  %s  %s\n", ok ? "ok    " : "FAILED", what.c_str());
}

// The answer, and the words wanted: ok when they are the same
static void Says(std::string const &got, std::string const &wanted, std::string const &what)
{
	Check(got == wanted, what + (got == wanted ? "" : " (said \"" + got + "\", not \"" + wanted + "\")"));
}

// BYTES: a record's chunk, its 12-byte heading (8 letters, its size counting the heading) and its body
static void AddInt(std::vector<char> *b, int v)
{
	char raw[4];

	memcpy(raw, &v, 4);
	b->insert(b->end(), raw, raw + 4);
}

static std::vector<char> Chunk(char const kind[8], std::vector<char> const &body, int sizeGiven = -1)
{
	std::vector<char> c(kind, kind + 8);

	AddInt(&c, sizeGiven >= 0 || sizeGiven < -1 ? sizeGiven : (int)body.size() + 12);
	c.insert(c.end(), body.begin(), body.end());
	return c;
}

static std::vector<char> Join(std::vector<std::vector<char> > const &parts)
{
	std::vector<char> all;

	for (std::vector<char> const &p : parts)
	{
		all.insert(all.end(), p.begin(), p.end());
	}

	return all;
}

// A name field of `bytes`: the name, then zeros
static std::vector<char> Field(std::string const &name, int bytes)
{
	std::vector<char> f((size_t)bytes, 0);

	memcpy(f.data(), name.data(), name.size() < (size_t)bytes ? name.size() : (size_t)bytes);
	return f;
}

// AVPXWATR's body: version, x_min, z_min, x_max, z_max, y, texture_repeat, stock_water, the 128-byte name
static std::vector<char> WaterBody(int version, int x0, int z0, int x1, int z1, int y, int repeat, int stock, std::vector<char> const &name)
{
	std::vector<char> b;
	int const n[8] = { version, x0, z0, x1, z1, y, repeat, stock };

	for (int v : n)
	{
		AddInt(&b, v);
	}

	b.insert(b.end(), name.begin(), name.end());
	return b;
}

// AVPXFALL's body: version and the twelve, then the 128-byte name
static std::vector<char> FallBody(std::vector<int> const &twelve, std::vector<char> const &name, int version = 1)
{
	std::vector<char> b;

	AddInt(&b, version);

	for (int v : twelve)
	{
		AddInt(&b, v);
	}

	b.insert(b.end(), name.begin(), name.end());
	return b;
}

// AVPXRAIN's body: version, the object index, the 64-byte name
static std::vector<char> RainBody(int version, int index, std::vector<char> const &name)
{
	std::vector<char> b;

	AddInt(&b, version);
	AddInt(&b, index);
	b.insert(b.end(), name.begin(), name.end());
	return b;
}

// AVPXRAIN version 2's body: version 1's, at version 2, and then its intensity (drops per 100 square metres in hundredths)
static std::vector<char> RainBodyV2(int index, std::vector<char> const &name, int intensity)
{
	std::vector<char> b = RainBody(2, index, name);

	AddInt(&b, intensity);
	return b;
}

// AVPXRAIN version 3's body (wind per room): version 2's, at version 3, then its wind: the way it blows toward (degrees) and its lean (degrees)
static std::vector<char> RainBodyV3(int index, std::vector<char> const &name, int intensity, int direction, int lean)
{
	std::vector<char> b = RainBody(3, index, name);

	AddInt(&b, intensity);
	AddInt(&b, direction);
	AddInt(&b, lean);
	return b;
}

static AvPxRules::Box Box(long long x0, long long y0, long long z0, long long x1, long long y1, long long z1)
{
	AvPxRules::Box b = { { x0, y0, z0 }, { x1, y1, z1 } };

	return b;
}

static std::string WaterWhy(std::vector<char> const &body, int soFar = 0, AvPxRules::WaterRecord *out = nullptr)
{
	AvPxRules::WaterRecord r;

	return AvPxRules::WaterRecordWhy(AvPxRules::IntAt(body.data(), 0), body.data(), (int)body.size(), soFar, 64, out ? out : &r);
}

static std::string FallWhy(std::vector<char> const &body, int soFar = 0, AvPxRules::FallRecord *out = nullptr)
{
	AvPxRules::FallRecord r;

	return AvPxRules::FallRecordWhy(AvPxRules::IntAt(body.data(), 0), body.data(), (int)body.size(), soFar, 16, out ? out : &r);
}

static std::string RainWhy(std::vector<char> const &body, int soFar = 0, std::vector<int> const &earlier = {}, AvPxRules::RainRecord *out = nullptr)
{
	AvPxRules::RainRecord r;

	return AvPxRules::RainRecordWhy(AvPxRules::IntAt(body.data(), 0), body.data(), (int)body.size(), soFar, 1024, 32767, earlier, out ? out : &r);
}

int main()
{
	int const far = AvPxRules::kFarthest;   // 16,777,216
	std::vector<char> const stockName = Field("", 128);
	std::vector<char> const goodWater = WaterBody(1, -2000, -2000, 2000, 2000, 1000, 0, 4, stockName);
	std::vector<int> const fallTwelve = { 0, -2000, 2000, 500, -1000, 3000, 1, 2000, 192, 1, 4000, 1 };
	std::vector<char> const goodFall = FallBody(fallTwelve, stockName);
	std::vector<char> const goodRain = RainBody(1, 7, Field("room", 64));

	printf("THE WALK (AvPxData_ReadLevel: each record of AVPXDATA, its size the loader's own test, a version, a kind)\n");
	{
		std::vector<AvPxRules::Found> none = AvPxRules::Walk(nullptr, 100);

		Check(none.empty(), "no bytes at all: no record");

		std::vector<char> const one = Chunk("AVPXWATR", goodWater);
		std::vector<AvPxRules::Found> f = AvPxRules::Walk(one.data(), (int)one.size());

		Check(f.size() == 1 && f[0].kind == 'W' && f[0].record == 1 && f[0].version == 1 && f[0].bytes == 160 && f[0].body == one.data() + 12 && f[0].why.empty(),
		      "one AVPXWATR: kind W, record 1, version 1, its 160-byte body after the heading");

		std::vector<char> const kinds = Join({ Chunk("AVPXRAIN", goodRain), Chunk("AVPXFALL", goodFall), Chunk("AVPXDUCK", goodRain) });

		f = AvPxRules::Walk(kinds.data(), (int)kinds.size());
		Check(f.size() == 3 && f[0].kind == 'R' && f[1].kind == 'F' && f[2].kind == 0 && f[2].record == 3, "AVPXRAIN, AVPXFALL, then a kind it doesn't know");
		Says(f.size() == 3 ? f[2].what + ": " + f[2].why : "", "AVPXDUCK: a kind this AvPx doesn't read", "an unknown kind is left out, named");

		char const odd[8] = { 'A', 'V', 'P', 'X', (char)0x01, 'W', (char)0xFF, 'R' };
		std::vector<char> const hostileName = Chunk(odd, goodRain);

		f = AvPxRules::Walk(hostileName.data(), (int)hostileName.size());
		Says(f.size() == 1 ? f[0].what : "", "AVPX\\x01W\\xffR", "a kind of bytes that aren't plain letters is shown \\xNN, never written raw to the log");

		// the sizes (ChildChunkFits): under 12, past the end, fewer than 12 bytes left; each ends the walk, nothing after it found
		std::vector<char> const small = Join({ Chunk("AVPXWATR", goodWater, 11), Chunk("AVPXWATR", goodWater) });

		f = AvPxRules::Walk(small.data(), (int)small.size());
		Check(f.size() == 1 && f[0].kind == 0, "a size of 11 (under its own heading) ends the walk: the good record after it is never read");
		Says(f.size() == 1 ? f[0].what + ": " + f[0].why : "", "the rest of AVPXDATA: the record at byte 0 gives a size that can't be real", "its words");

		for (int const size : { 0, -12, INT_MIN, INT_MAX, 173 })
		{
			std::vector<char> const bad = Chunk("AVPXWATR", goodWater, size);

			f = AvPxRules::Walk(bad.data(), (int)bad.size());
			Check(f.size() == 1 && f[0].kind == 0 && f[0].what == "the rest of AVPXDATA", "a size of " + std::to_string(size) + " (172 bytes there): the walk ends");
		}

		std::vector<char> const tail = Join({ Chunk("AVPXWATR", goodWater), std::vector<char>(8, 'Z') });

		f = AvPxRules::Walk(tail.data(), (int)tail.size());
		Check(f.size() == 2 && f[0].kind == 'W' && f[1].kind == 0 && f[1].why == "the record at byte 172 gives a size that can't be real",
		      "8 bytes left after a record (no room for a heading): read as a cut, at byte 172");

		std::vector<char> const shortOnes = Join({ Chunk("AVPXWATR", {}), Chunk("AVPXWATR", { 1, 0 }), Chunk("AVPXFALL", goodFall) });

		f = AvPxRules::Walk(shortOnes.data(), (int)shortOnes.size());
		Check(f.size() == 3 && f[0].why == "it has no version" && f[1].why == "it has no version" && f[2].kind == 'F' && f[2].record == 3,
		      "a record of 12 bytes and one of 14: \"it has no version\", and the walk goes on to the next");

		for (int const v : { 0, -1, INT_MIN })
		{
			std::vector<char> body = goodWater;

			memcpy(body.data(), &v, 4);

			std::vector<char> const c = Chunk("AVPXWATR", body);

			f = AvPxRules::Walk(c.data(), (int)c.size());
			Says(f.size() == 1 ? f[0].why : "", "version " + std::to_string(v) + " is below 1", "version " + std::to_string(v) + ": left out by the walk, before any reader");
		}

		// Frost's (d), 11-29: AvPx takes a record at any byte (IntAt copies, the size test bounds it), where the editor asks a multiple of 4. Safe both ways; said here
		std::vector<char> const unaligned = Join({ Chunk("AVPXWATR", { 1, 0 }), Chunk("AVPXWATR", goodWater) });

		f = AvPxRules::Walk(unaligned.data(), (int)unaligned.size());
		Check(f.size() == 2 && f[1].kind == 'W' && f[1].body == unaligned.data() + 14 + 12 && AvPxRules::IntAt(f[1].body, 4) == -2000,
		      "a record after one of 14 bytes starts at byte 14 (not a multiple of 4): AvPx reads it, its numbers copied right (the editor would refuse the block)");
	}

	printf("AVPXWATR (TakeWater): THE RECORD\n");
	{
		AvPxRules::WaterRecord r;

		Says(WaterWhy(goodWater, 0, &r), "", "a good surface keeps every rule");
		Check(r.xMin == -2000 && r.xMax == 2000 && r.zMin == -2000 && r.zMax == 2000 && r.y == 1000 && r.repeat == 0 && r.stock == 4 && r.name.empty(), "its numbers");
		Check(r.square == 500 && r.spread == 100 && r.fade == 100 && r.swell == 100 && r.held.empty(), "version 1: stock's squares, rings and waves, nothing held");
		Says(WaterWhy(WaterBody(3, -1, -1, 1, 1, 0, 0, 1, stockName)), "version 3 is newer than this AvPx reads (2)", "version 3");
		Says(WaterWhy(WaterBody(INT_MAX, -1, -1, 1, 1, 0, 0, 1, stockName)), "version 2147483647 is newer than this AvPx reads (2)", "version INT_MAX");
		Says(WaterWhy(WaterBody(0, -1, -1, 1, 1, 0, 0, 1, stockName)), "version 0 is below 1", "version 0");
		Says(WaterWhy(WaterBody(INT_MIN, -1, -1, 1, 1, 0, 0, 1, stockName)), "version -2147483648 is below 1", "version INT_MIN");

		std::vector<char> shortBody(goodWater.begin(), goodWater.end() - 1), longBody = goodWater;

		longBody.push_back(0);
		Says(WaterWhy(shortBody), "it is 159 bytes, and version 1 is exactly 160", "159 bytes");
		Says(WaterWhy(longBody), "it is 161 bytes, and version 1 is exactly 160", "161 bytes");
		Says(WaterWhy(goodWater, 64), "a level has at most 64 water surfaces", "the 65th surface");
		Says(WaterWhy(goodWater, 63), "", "the 64th surface is kept");

		char const *const names[5] = { "x_min", "z_min", "x_max", "z_max", "y" };

		for (int i = 0; i < 5; i++)
		{
			for (int const v : { far + 1, -far - 1, INT_MAX, INT_MIN })
			{
				int n[5] = { -1, -1, 1, 1, 0 };

				n[i] = v;
				Says(WaterWhy(WaterBody(1, n[0], n[1], n[2], n[3], n[4], 0, 1, stockName)), std::string(names[i]) + " " + std::to_string(v) + " is past +-16777216",
				     std::string(names[i]) + " " + std::to_string(v));
			}
		}

		Says(WaterWhy(WaterBody(1, -far, -far, far, far, far, 0, 1, stockName)), "", "every number at exactly +-2^24 is kept (the edge itself)");
		Says(WaterWhy(WaterBody(1, 5, 0, 5, 10, 0, 0, 1, stockName)), "x 5..5, z 0..10: each start must be below its end", "x min = x max");
		Says(WaterWhy(WaterBody(1, 0, 10, 10, 0, 0, 0, 1, stockName)), "x 0..10, z 10..0: each start must be below its end", "z min past z max");

		for (int const v : { 63, 1, -1, far + 1, INT_MIN })
		{
			Says(WaterWhy(WaterBody(1, 0, 0, 10, 10, 0, v, 1, stockName)), "texture_repeat " + std::to_string(v) + " is neither 0 nor from 64 to 16777216",
			     "texture_repeat " + std::to_string(v));
		}

		Says(WaterWhy(WaterBody(1, 0, 0, 10, 10, 0, 64, 1, stockName)), "", "texture_repeat 64 kept");
		Says(WaterWhy(WaterBody(1, 0, 0, 10, 10, 0, far, 1, stockName)), "", "texture_repeat 2^24 kept");
		Says(WaterWhy(WaterBody(1, 0, 0, 10, 10, 0, 0, -1, stockName)), "stock_water -1 is below 0", "stock -1");
		Says(WaterWhy(WaterBody(1, 0, 0, 10, 10, 0, 0, 6, stockName)), "stock_water 6 is a stock picture this AvPx doesn't know (1 to 5)", "stock 6");
		Says(WaterWhy(WaterBody(1, 0, 0, 10, 10, 0, 0, INT_MAX, stockName)), "stock_water 2147483647 is a stock picture this AvPx doesn't know (1 to 5)", "stock INT_MAX");
		Says(WaterWhy(WaterBody(1, 0, 0, 10, 10, 0, 0, 3, Field("pool.RIM", 128))), "it picks stock water 3 and also names a texture", "a stock picture and a name");
		Says(WaterWhy(WaterBody(1, 0, 0, 10, 10, 0, 0, 0, stockName)), "its texture name is empty", "no stock picture and no name");
		Says(WaterWhy(WaterBody(1, 0, 0, 10, 10, 0, 0, 0, std::vector<char>(128, 'a'))), "its texture name has no end inside its 128 bytes",
		     "A NAME WITH NO NUL: 128 letters fill the field");

		std::vector<char> control = Field("pool.RIM", 128), after = Field("pool.RIM", 128);

		control[2] = 0x07;
		after[100] = 'x';
		Says(WaterWhy(WaterBody(1, 0, 0, 10, 10, 0, 0, 0, control)), "its texture name has a byte that isn't plain ASCII", "a control byte in the name");
		Says(WaterWhy(WaterBody(1, 0, 0, 10, 10, 0, 0, 0, after)), "its texture name's field has bytes after the name's end", "bytes after the name's NUL");

		AvPxRules::WaterRecord named;

		Says(WaterWhy(WaterBody(1, 0, 0, 10, 10, 0, 0, 0, Field(std::string(127, 'n'), 128)), 0, &named), "", "a name of 127 letters and its NUL is kept");
		Check(named.name.size() == 127 && named.stock == 0, "its name read whole");
	}

	printf("AVPXWATR VERSION 2: THE SIZE OF ITS SQUARES, ITS RINGS' SPREAD AND FADE, ITS WAVES (added 2026-12-04 for the AvP port)\n");
	{
		// version 2's body: version 1's, then quad_size, ripple_spread, ripple_fade, swell_speed
		auto v2 = [&](int square, int spread, int fade, int swell)
		{
			std::vector<char> b = WaterBody(2, -2000, -2000, 2000, 2000, 1000, 0, 4, stockName);

			for (int const v : { square, spread, fade, swell })
			{
				AddInt(&b, v);
			}

			return b;
		};
		AvPxRules::WaterRecord r;

		Says(WaterWhy(v2(0, 0, 0, 0), 0, &r), "", "version 2 with its four numbers 0: kept");
		Check(r.square == 500 && r.spread == 100 && r.fade == 100 && r.swell == 100 && r.held.empty(), "0 is stock's: squares of 500, 100% each, nothing held");
		Check(r.xMin == -2000 && r.xMax == 2000 && r.y == 1000 && r.stock == 4, "and the rest is read as version 1's");

		Says(WaterWhy(v2(250, 150, 25, 400), 0, &r), "", "250 units, 150%, 25%, 400%: kept");
		Check(r.square == 250 && r.spread == 150 && r.fade == 25 && r.swell == 400 && r.held.empty(), "each as given, nothing held");

		Says(WaterWhy(v2(100, 25, 400, 25), 0, &r), "", "every number at its lower or upper bound: kept");
		Check(r.square == 100 && r.spread == 25 && r.fade == 400 && r.swell == 25 && r.held.empty(), "the bounds themselves are never held");
		WaterWhy(v2(1000, 400, 25, 400), 0, &r);
		Check(r.square == 1000 && r.spread == 400 && r.held.empty(), "1000 units and 400%: the upper bounds, kept");

		// the sizes: version 2 is exactly 176 bytes, version 1 exactly 160, whatever the other's size
		std::vector<char> v2Short = v2(0, 0, 0, 0), v2Long = v2(0, 0, 0, 0), v1Long = goodWater;

		v2Short.pop_back();
		v2Long.push_back(0);
		v1Long.insert(v1Long.end(), 16, 0);
		Says(WaterWhy(v2Short), "it is 175 bytes, and version 2 is exactly 176", "version 2, 175 bytes");
		Says(WaterWhy(v2Long), "it is 177 bytes, and version 2 is exactly 176", "version 2, 177 bytes");
		Says(WaterWhy(WaterBody(2, -2000, -2000, 2000, 2000, 1000, 0, 4, stockName)), "it is 160 bytes, and version 2 is exactly 176",
		     "version 2 with version 1's size");
		Says(WaterWhy(v1Long), "it is 176 bytes, and version 1 is exactly 160", "version 1 with version 2's size");
		Says(WaterWhy(v2(0, 0, 0, 0), 64), "a level has at most 64 water surfaces", "version 2: the 65th surface");

		// HOSTILE NUMBERS (Tao 3): each held at its bound, the record kept, the log's words naming the field, what it was and what it is now
		Says(WaterWhy(v2(99, 0, 0, 0), 0, &r), "", "quad_size 99: kept");
		Check(r.square == 100 && r.held == "quad_size 99 units is below 100 units: held at 100 units", "and held at 100: " + r.held);
		WaterWhy(v2(1001, 0, 0, 0), 0, &r);
		Check(r.square == 1000 && r.held == "quad_size 1001 units is past 1000 units: held at 1000 units", "1001 held at 1000: " + r.held);
		WaterWhy(v2(-1, 0, 0, 0), 0, &r);
		Check(r.square == 100 && r.held == "quad_size -1 units is below 100 units: held at 100 units", "-1 held at 100: " + r.held);
		WaterWhy(v2(INT_MIN, 0, 0, 0), 0, &r);
		Check(r.square == 100 && r.held == "quad_size -2147483648 units is below 100 units: held at 100 units", "INT_MIN held at 100");
		WaterWhy(v2(INT_MAX, 0, 0, 0), 0, &r);
		Check(r.square == 1000 && r.held == "quad_size 2147483647 units is past 1000 units: held at 1000 units", "INT_MAX held at 1000");

		char const *const percentNames[3] = { "ripple_spread", "ripple_fade", "swell_speed" };

		for (int field = 0; field < 3; field++)
		{
			for (int const v : { 24, 1, -1, INT_MIN, 401, INT_MAX })
			{
				int n[3] = { 0, 0, 0 };

				n[field] = v;
				Says(WaterWhy(v2(0, n[0], n[1], n[2]), 0, &r), "", std::string(percentNames[field]) + " " + std::to_string(v) + ": kept");

				int const bound = v < 25 ? 25 : 400;
				int const got[3] = { r.spread, r.fade, r.swell };
				std::string const words = std::string(percentNames[field]) + " " + std::to_string(v) + "%" + (v < 25 ? " is below " : " is past ")
				                          + std::to_string(bound) + "%: held at " + std::to_string(bound) + "%";

				Check(got[field] == bound && r.held == words && r.square == 500, "  and held at " + std::to_string(bound) + ": " + r.held);
			}
		}

		WaterWhy(v2(50, 5, 500, -7), 0, &r);
		Check(r.square == 100 && r.spread == 25 && r.fade == 400 && r.swell == 25 &&
		      r.held == "quad_size 50 units is below 100 units: held at 100 units; ripple_spread 5% is below 25%: held at 25%; "
		                "ripple_fade 500% is past 400%: held at 400%; swell_speed -7% is below 25%: held at 25%",
		      "all four held at once: each named, in the record's order");
		WaterWhy(goodWater, 0, &r);
		Check(r.square == 500 && r.spread == 100 && r.held.empty(), "a version 1 record read after them is stock's again: nothing left over");
	}

	printf("AVPXWATR: ITS PLACE (the level's box, Drake's trim, the modules)\n");
	{
		AvPxRules::WaterRecord r;

		WaterWhy(WaterBody(1, -5000, -5000, 5000, 5000, 1000, 0, 4, stockName), 0, &r);

		std::vector<AvPxRules::Box> const room = { Box(-3000, 0, -3000, 3000, 2000, 3000), Box(3000, 0, -3000, 9000, 2000, 3000) };
		AvPxRules::WaterPlace place;

		Says(AvPxRules::WaterPlaceWhy(r, false, room, &place), "the level has no modules", "a module array with nothing in it");
		Says(AvPxRules::WaterPlaceWhy(r, true, room, &place), "", "past the level's box on three sides: kept, trimmed");
		Check(place.cut && place.trimmed && place.xMin == -3000 && place.xMax == 5000 && place.zMin == -3000 && place.zMax == 3000,
		      "trimmed to x -3000..5000, z -3000..3000 (the level's box is x -3000..9000)");
		Check(place.modules.size() == 2 && place.modules[0] == 0 && place.modules[1] == 1, "in both modules, by their places in the list");

		AvPxRules::WaterRecord inside;

		WaterWhy(WaterBody(1, -1000, -1000, 1000, 1000, 1000, 0, 4, stockName), 0, &inside);
		Says(AvPxRules::WaterPlaceWhy(inside, true, room, &place), "", "inside the box");
		Check(place.cut && !place.trimmed && place.modules.size() == 1 && place.modules[0] == 0, "not trimmed, in the first module only (x -1000..1000)");

		AvPxRules::WaterRecord low, high, away;

		WaterWhy(WaterBody(1, -1000, -1000, 1000, 1000, -1, 0, 4, stockName), 0, &low);
		WaterWhy(WaterBody(1, -1000, -1000, 1000, 1000, 2001, 0, 4, stockName), 0, &high);
		WaterWhy(WaterBody(1, 20000, -1000, 30000, 1000, 1000, 0, 4, stockName), 0, &away);
		Says(AvPxRules::WaterPlaceWhy(low, true, room, &place), "at y -1 it is above or below the whole level (y 0..2000)", "Y OUTSIDE: above the level");
		Says(AvPxRules::WaterPlaceWhy(high, true, room, &place), "at y 2001 it is above or below the whole level (y 0..2000)", "y below the level");
		place = AvPxRules::WaterPlace();
		Says(AvPxRules::WaterPlaceWhy(away, true, room, &place),
		     "x 20000..30000, z -1000..1000 is wholly outside the level (x -3000..9000, z -3000..3000): nothing is left of it inside", "WHOLLY OUTSIDE in x");
		Check(!place.cut, "nothing cut: no trim is logged");

		AvPxRules::WaterRecord edge;

		WaterWhy(WaterBody(1, -1000, -1000, 1000, 1000, 0, 0, 4, stockName), 0, &edge);
		Says(AvPxRules::WaterPlaceWhy(edge, true, room, &place), "", "y at the module's own top (0..2000 holds 0): kept");

		// cut, then in no module at its y: the trim is there to log first, then the words
		std::vector<AvPxRules::Box> const split = { Box(-3000, 0, -3000, 0, 500, 3000), Box(0, 1500, -3000, 3000, 2000, 3000) };
		AvPxRules::WaterRecord between;

		WaterWhy(WaterBody(1, -5000, -1000, -1000, 1000, 1000, 0, 4, stockName), 0, &between);
		place = AvPxRules::WaterPlace();
		Says(AvPxRules::WaterPlaceWhy(between, true, split, &place), "at y 1000 it lies in none of the level's modules", "at a y no module holds");
		Check(place.cut && place.trimmed && place.xMin == -3000, "and still cut (its trim logged before those words, as the game always did)");

		// the module array has entries but none of them a real module: the box is 0..0, as the game's own loop leaves it
		AvPxRules::WaterRecord zero;

		WaterWhy(WaterBody(1, -1000, -1000, 1000, 1000, 0, 0, 4, stockName), 0, &zero);
		Says(AvPxRules::WaterPlaceWhy(zero, true, {}, &place), "x -1000..1000, z -1000..1000 is wholly outside the level (x 0..0, z 0..0): nothing is left of it inside",
		     "an array of only the infinite module: a box of 0..0, so wholly outside");

		// THE OVERFLOW EDGES: modules far past +-2^31 (a hostile file's boxes, in 64 bits): the cut lies between the record's own numbers, so it fits an int
		std::vector<AvPxRules::Box> const huge = { Box(-(1LL << 40), -(1LL << 40), -(1LL << 40), 1LL << 40, 1LL << 40, 1LL << 40) };
		AvPxRules::WaterRecord biggest;

		WaterWhy(WaterBody(1, -far, -far, far, far, far, 0, 4, stockName), 0, &biggest);
		Says(AvPxRules::WaterPlaceWhy(biggest, true, huge, &place), "", "a surface of +-2^24 in a module of +-2^40");
		Check(place.xMin == -far && place.xMax == far && !place.trimmed, "its own numbers, whole: nothing wraps");
	}

	printf("AVPXFALL (TakeFall): THE RECORD\n");
	{
		AvPxRules::FallRecord r;

		Says(FallWhy(goodFall, 0, &r), "", "a good waterfall keeps every rule");
		Check(r.along == 0 && r.from == -2000 && r.to == 2000 && r.at == 500 && r.top == -1000 && r.bottom == 3000 && r.pours == 1 && r.scroll == 2000 && r.alpha == 192 &&
		      r.spray == 1 && r.repeat == 4000 && r.stock == 1 && r.name.empty(), "its twelve numbers");
		Says(FallWhy(FallBody(fallTwelve, stockName, 2)), "version 2 is newer than this AvPx reads (1)", "version 2");

		std::vector<char> shortBody(goodFall.begin(), goodFall.end() - 1), longBody = goodFall;

		longBody.push_back(0);
		Says(FallWhy(shortBody), "it is 179 bytes, and version 1 is exactly 180", "179 bytes");
		Says(FallWhy(longBody), "it is 181 bytes, and version 1 is exactly 180", "181 bytes");
		Says(FallWhy(goodFall, 16), "a level has at most 16 waterfalls", "the 17th waterfall");

		char const *const places[5] = { "lip_from", "lip_to", "lip_at", "top_y", "bottom_y" };

		for (int i = 0; i < 5; i++)
		{
			for (int const v : { far + 1, -far - 1, INT_MAX, INT_MIN })
			{
				std::vector<int> t = fallTwelve;

				t[(size_t)i + 1] = v;
				Says(FallWhy(FallBody(t, stockName)), std::string(places[i]) + " " + std::to_string(v) + " is past +-16777216", std::string(places[i]) + " " + std::to_string(v));
			}
		}

		struct Bad
		{
			int at;
			int value;
			char const *words;
		};
		Bad const bad[] = {
			{ 0, 2, "along 2 is neither 0 (x) nor 1 (z)" },
			{ 0, INT_MIN, "along -2147483648 is neither 0 (x) nor 1 (z)" },
			{ 2, -2000, "lip_from -2000 is not below lip_to -2000" },
			{ 5, -1000, "top_y -1000 is not above bottom_y -1000 (y grows downwards)" },
			{ 6, 0, "pours 0 is neither +1 nor -1" },
			{ 6, 2, "pours 2 is neither +1 nor -1" },
			{ 7, -1, "scroll -1 is not from 0 to 100000" },
			{ 7, 100001, "scroll 100001 is not from 0 to 100000" },
			{ 8, -1, "alpha -1 is not from 0 to 255" },
			{ 8, 256, "alpha 256 is not from 0 to 255" },
			{ 9, 2, "spray 2 is neither 0 nor 1" },
			{ 10, 63, "texture_repeat 63 is neither 0 nor from 64 to 16777216" },
			{ 10, far + 1, "texture_repeat 16777217 is neither 0 nor from 64 to 16777216" },
			{ 11, 6, "stock_water 6 is not from 0 to 5" },
			{ 11, -1, "stock_water -1 is not from 0 to 5" },
		};

		for (Bad const &b : bad)
		{
			std::vector<int> t = fallTwelve;

			t[(size_t)b.at] = b.value;
			Says(FallWhy(FallBody(t, stockName)), b.words, b.words);
		}

		std::vector<int> two = fallTwelve;

		two[0] = 7;   // along
		two[6] = 0;   // pours
		Says(FallWhy(FallBody(two, stockName)), "along 7 is neither 0 (x) nor 1 (z)", "two rules broken (along and pours): the first one is named");

		std::vector<int> edges = fallTwelve;   // the twelve: along, from, to, at, top, bottom, pours, scroll, alpha, spray, repeat, stock

		edges[7] = 100000;
		edges[8] = 255;
		edges[9] = 0;
		edges[10] = 0;
		Says(FallWhy(FallBody(edges, stockName)), "", "scroll 100000, alpha 255, spray 0, repeat 0: the edges kept");
		Says(FallWhy(FallBody(fallTwelve, Field("x.RIM", 128))), "it picks stock water 1 and its texture field isn't all zeros", "a stock picture and a name");

		std::vector<int> own = fallTwelve;

		own[11] = 0;
		Says(FallWhy(FallBody(own, std::vector<char>(128, 'a'))), "its texture name isn't 1 to 127 plain ASCII bytes, a NUL and then only zeros", "A NAME WITH NO NUL");
		Says(FallWhy(FallBody(own, stockName)), "its texture name isn't 1 to 127 plain ASCII bytes, a NUL and then only zeros", "an empty name");

		std::vector<char> after = Field("fall.RIM", 128);

		after[120] = 1;
		Says(FallWhy(FallBody(own, after)), "its texture name isn't 1 to 127 plain ASCII bytes, a NUL and then only zeros", "a byte after the name's NUL");

		AvPxRules::FallRecord named;

		Says(FallWhy(FallBody(own, Field("fall.RIM", 128)), 0, &named), "", "a level texture's name is kept");
		Check(named.name == "fall.RIM", "its name read");
	}

	printf("AVPXFALL: ITS PLACE (the level's box, the module rule)\n");
	{
		std::vector<AvPxRules::Box> const room = { Box(-3000, -2000, -3000, 3000, 2000, 3000) };
		AvPxRules::FallRecord r;
		AvPxRules::FallPlace place;

		FallWhy(FallBody({ 0, -5000, 5000, 500, -5000, 5000, 1, 0, 255, 1, 0, 1 }, stockName), 0, &r);
		Says(AvPxRules::FallPlaceWhy(r, {}, &place), "the level has no modules", "no real module");
		Says(AvPxRules::FallPlaceWhy(r, room, &place), "", "past the box on every side but its lip_at: kept");
		Check(place.from == -3000 && place.to == 3000 && place.top == -2000 && place.bottom == 2000 && place.modules.size() == 1, "cut to the box, in its module");

		AvPxRules::FallRecord atOut, atEdge, away, along1;

		FallWhy(FallBody({ 0, -1000, 1000, 3001, -1000, 1000, 1, 0, 255, 1, 0, 1 }, stockName), 0, &atOut);
		FallWhy(FallBody({ 0, -1000, 1000, 3000, -1000, 1000, 1, 0, 255, 1, 0, 1 }, stockName), 0, &atEdge);
		FallWhy(FallBody({ 0, 4000, 9000, 0, -1000, 1000, 1, 0, 255, 1, 0, 1 }, stockName), 0, &away);
		FallWhy(FallBody({ 1, -1000, 1000, 3001, -1000, 1000, 1, 0, 255, 1, 0, 1 }, stockName), 0, &along1);
		Says(AvPxRules::FallPlaceWhy(atOut, room, &place), "its lip_at 3001 is outside the level (-3000..3000)", "lip_at one past the box");
		Says(AvPxRules::FallPlaceWhy(atEdge, room, &place), "", "lip_at on the box's edge: kept (both ends belong)");
		Says(AvPxRules::FallPlaceWhy(away, room, &place), "its sheet is wholly outside the level: nothing is left of it inside", "WHOLLY OUTSIDE along the lip");
		Says(AvPxRules::FallPlaceWhy(along1, room, &place), "its lip_at 3001 is outside the level (-3000..3000)", "along 1: lip_at is an x");

		AvPxRules::FallRecord below;

		FallWhy(FallBody({ 0, -1000, 1000, 0, 2500, 4000, 1, 0, 255, 1, 0, 1 }, stockName), 0, &below);
		Says(AvPxRules::FallPlaceWhy(below, room, &place), "its sheet is wholly outside the level: nothing is left of it inside", "Y OUTSIDE: below the level");

		std::vector<AvPxRules::Box> const twoRooms = { Box(-3000, -2000, -3000, 0, 2000, 3000), Box(0, -2000, -3000, 3000, 2000, 3000) };
		AvPxRules::FallRecord gap;

		FallWhy(FallBody({ 0, -3000, -1000, 4000, -1000, 1000, 1, 0, 255, 1, 0, 1 }, stockName), 0, &gap);

		std::vector<AvPxRules::Box> const narrow = { Box(-3000, -2000, -3000, 0, 2000, 0), Box(0, -2000, 1000, 3000, 2000, 3000) };
		AvPxRules::FallRecord between;

		FallWhy(FallBody({ 0, -1000, 1000, 500, -1000, 1000, 1, 0, 255, 1, 0, 1 }, stockName), 0, &between);
		Says(AvPxRules::FallPlaceWhy(between, narrow, &place), "its sheet lies in none of the level's modules", "inside the box, in no module (the gap at z 500)");

		AvPxRules::FallRecord touching;

		FallWhy(FallBody({ 0, 0, 1000, 0, -1000, 1000, 1, 0, 255, 1, 0, 1 }, stockName), 0, &touching);
		Says(AvPxRules::FallPlaceWhy(touching, twoRooms, &place), "", "a lip from x 0, where two rooms meet");
		Check(place.modules.size() == 1 && place.modules[0] == 1, "only the room it reaches into (a lip that only touches x 0 is not inside the first)");
		(void)gap;
	}

	printf("AVPXRAIN (TakeRain): THE RECORD, ITS OBJECT, ITS MODULE\n");
	{
		AvPxRules::RainRecord r;

		Says(RainWhy(goodRain, 0, {}, &r), "", "a good rain record keeps every rule");
		Check(r.index == 7 && r.name == "room" && r.intensity == 0 && r.held.empty(), "its index and name; version 1 has intensity 0 (Colony's density) and nothing held");
		Says(RainWhy(RainBody(4, 7, Field("room", 64))), "version 4 is newer than this AvPx reads (3)", "version 4 (version 3, wind per room, is read)");
		Says(RainWhy(RainBody(0, 7, Field("room", 64))), "version 0 is newer than this AvPx reads (3)", "version 0 (the words every reader has always said)");

		std::vector<char> shortBody(goodRain.begin(), goodRain.end() - 1);

		Says(RainWhy(shortBody), "it is 71 bytes, and version 1 is exactly 72", "71 bytes");
		Says(RainWhy(RainBodyV2(7, Field("room", 64), 244)), "", "VERSION 2 (the owner, 2026-11-30: \"Per raining room\"): 76 bytes, intensity 244, kept");
		Says(RainWhy(RainBody(2, 7, Field("room", 64))), "it is 72 bytes, and version 2 is exactly 76", "version 2 at version 1's 72 bytes");

		std::vector<char> longV2 = RainBodyV2(7, Field("room", 64), 244);

		longV2.push_back(0);
		Says(RainWhy(longV2), "it is 77 bytes, and version 2 is exactly 76", "version 2 a byte long");

		std::vector<char> v1Long = goodRain;

		AddInt(&v1Long, 244);
		Says(RainWhy(v1Long), "it is 76 bytes, and version 1 is exactly 72", "version 1 at version 2's 76 bytes");

		// VERSION 3 (the owner, 2026-11-30: wind per room, "30º max"): version 2's 76 bytes, then direction and lean
		AvPxRules::RainRecord v3;

		Says(RainWhy(RainBodyV3(7, Field("room", 64), 100000, 135, 30), 0, {}, &v3), "", "VERSION 3: 84 bytes, toward 135 leaning 30, kept");
		Check(v3.intensity == 100000 && v3.windDirection == 135 && v3.windLean == 30 && v3.windHeld.empty(), "and read as 1000 per 100 m2, toward 135, leaning 30");
		Says(RainWhy(RainBodyV3(7, Field("room", 64), 244, 0, 0), 0, {}, &v3), "", "toward 0 leaning 0, kept");
		Check(v3.windDirection == 0 && v3.windLean == 0, "and read as straight down");
		Says(RainWhy(RainBodyV3(7, Field("room", 64), 244, 360, 30), 0, {}, &v3), "", "toward 360: kept");
		Check(v3.windLean == 0 && v3.windDirection == 0 && v3.windHeld == "module #7 \"room\"'s wind (toward 360 degrees, leaning 30) isn't a direction of 0 to 359 and a lean of 0 to 30: its rain falls straight down",
		      "and falls straight down, the log saying why (Tao 3)");
		Says(RainWhy(RainBodyV3(7, Field("room", 64), 244, 90, 31), 0, {}, &v3), "", "leaning 31: kept");
		Check(v3.windLean == 0 && !v3.windHeld.empty(), "and falls straight down (past the 30 most)");
		Says(RainWhy(RainBodyV3(7, Field("room", 64), 244, 90, -1), 0, {}, &v3), "", "leaning -1: kept");
		Check(v3.windLean == 0 && !v3.windHeld.empty(), "and falls straight down");
		Says(RainWhy(RainBodyV3(7, Field("room", 64), 0, 90, 10)), "module #7 \"room\"'s intensity 0 is below 1 (hundredths of a drop per 100 square metres)",
		     "version 3 keeps version 2's intensity rule: 0 is no rain, left out");

		std::vector<char> shortV3 = RainBodyV3(7, Field("room", 64), 244, 90, 10);

		shortV3.resize(76);
		Says(RainWhy(shortV3), "it is 76 bytes, and version 3 is exactly 84", "version 3 at version 2's 76 bytes");

		AvPxRules::RainRecord v2;

		Says(RainWhy(RainBodyV2(7, Field("room", 64), 244), 0, {}, &v2), "", "version 2 again");
		Check(v2.windLean == -1, "and read with stock's drift (no wind of its own)");

		Says(RainWhy(RainBodyV2(7, Field("room", 64), 1), 0, {}, &v2), "", "intensity 1, the least, kept");
		Check(v2.intensity == 1 && v2.held.empty(), "and read as 1, nothing held");
		Says(RainWhy(RainBodyV2(7, Field("room", 64), 10000), 0, {}, &v2), "", "intensity 10000 (100 per 100 m2), kept");
		Check(v2.intensity == 10000 && v2.held.empty(), "and read as 10000, nothing held");
		Says(RainWhy(RainBodyV2(7, Field("room", 64), 100000), 0, {}, &v2), "", "intensity 100000, the most (the owner, 2026-11-30: \"I meant 1000\"), kept");
		Check(v2.intensity == 100000 && v2.held.empty(), "and read as 100000, nothing held");
		Says(RainWhy(RainBodyV2(7, Field("room", 64), 0)), "module #7 \"room\"'s intensity 0 is below 1 (hundredths of a drop per 100 square metres)",
		     "intensity 0: no rain, left out");
		Says(RainWhy(RainBodyV2(7, Field("room", 64), -1)), "module #7 \"room\"'s intensity -1 is below 1 (hundredths of a drop per 100 square metres)",
		     "intensity -1");
		Says(RainWhy(RainBodyV2(7, Field("room", 64), INT_MIN)), "module #7 \"room\"'s intensity -2147483648 is below 1 (hundredths of a drop per 100 square metres)",
		     "intensity INT_MIN");
		Says(RainWhy(RainBodyV2(7, Field("room", 64), 100001), 0, {}, &v2), "", "intensity 100001: kept, held");
		Check(v2.intensity == 100000 && v2.held == "module #7 \"room\"'s intensity 100001 is past 100000 (1000 drops per 100 square metres): held at 100000",
		      "held at 100000, the log's words in held");
		Says(RainWhy(RainBodyV2(7, Field("room", 64), INT_MAX), 0, {}, &v2), "", "intensity INT_MAX: kept, held");
		Check(v2.intensity == 100000 && v2.held == "module #7 \"room\"'s intensity 2147483647 is past 100000 (1000 drops per 100 square metres): held at 100000",
		      "held at 100000 too");
		Says(RainWhy(RainBodyV2(7, std::vector<char>(64, 'r'), 0)), "its module name isn't 1 to 63 plain ASCII bytes, a NUL and then only zeros",
		     "a bad name AND a bad intensity: the name, the first rule broken");
		Says(RainWhy(RainBodyV2(7, Field("room", 64), 0), 3, { 7 }), "module #7 \"room\"'s intensity 0 is below 1 (hundredths of a drop per 100 square metres)",
		     "a bad intensity AND an index named before: the intensity, the first rule broken");
		Says(RainWhy(RainBodyV2(7, Field("room", 64), 244), 3, { 3, 7 }), "module #7 \"room\" is already named by an earlier record",
		     "version 2, an index an earlier record named");
		Says(RainWhy(goodRain, 1024), "a level has at most 1024 modules that rain", "the 1025th");
		Says(RainWhy(RainBody(1, -1, Field("room", 64))), "object index -1 is not from 0 to 32767", "index -1");
		Says(RainWhy(RainBody(1, 32768, Field("room", 64))), "object index 32768 is not from 0 to 32767", "index past the most");
		Says(RainWhy(RainBody(1, INT_MIN, Field("room", 64))), "object index -2147483648 is not from 0 to 32767", "index INT_MIN");
		Says(RainWhy(RainBody(1, 32767, Field("room", 64))), "", "index 32767 kept");

		std::string const nameWords = "its module name isn't 1 to 63 plain ASCII bytes, a NUL and then only zeros";
		std::vector<char> after = Field("room", 64), control = Field("room", 64);

		after[40] = 'q';
		control[0] = (char)0x80;
		Says(RainWhy(RainBody(1, 7, std::vector<char>(64, 'r'))), nameWords, "A NAME WITH NO NUL (64 letters)");
		Says(RainWhy(RainBody(1, 7, Field("", 64))), nameWords, "an empty name");
		Says(RainWhy(RainBody(1, 7, after)), nameWords, "a byte after the name's NUL");
		Says(RainWhy(RainBody(1, 7, control)), nameWords, "a byte past plain ASCII");
		Says(RainWhy(goodRain, 3, { 3, 7 }), "module #7 \"room\" is already named by an earlier record", "an index an earlier record named");

		char objectName[50] = "room";
		char longName[50];

		memset(longName, 'L', sizeof(longName));
		Says(AvPxRules::RainObjectWhy(r, false, false, "", 50), "module #7 \"room\" is not in this map (renamed or deleted?)", "no object with that index");
		Says(AvPxRules::RainObjectWhy(r, true, false, objectName, 50), "object #7 is not one of this level's modules", "an object that isn't a module");
		Says(AvPxRules::RainObjectWhy(r, true, true, objectName, 50), "", "the module, its name the record's");
		Says(AvPxRules::RainObjectWhy(r, true, true, "roomy", 50), "object #7 is \"roomy\", not \"room\" (renamed?)", "renamed");
		Says(AvPxRules::RainObjectWhy(r, true, true, longName, 50), "object #7 is \"" + std::string(50, 'L') + "\", not \"room\" (renamed?)",
		     "an object's name with no NUL in its field: read to the field's end, never past it");

		Says(AvPxRules::RainBoxWhy(r, false, Box(0, 0, 0, 1, 1, 1)), "module #7 \"room\" has no module of its own in the game", "no module in the game");
		Says(AvPxRules::RainBoxWhy(r, true, Box(0, 0, 0, far + 1, 1, 1)), "module #7 \"room\"'s box goes past +-16777216", "a box past 2^24");
		Says(AvPxRules::RainBoxWhy(r, true, Box(-(1LL << 40), 0, 0, 1, 1, 1)), "module #7 \"room\"'s box goes past +-16777216", "a box at -2^40");
		Says(AvPxRules::RainBoxWhy(r, true, Box(0, 0, 0, 0, 1, 1)), "module #7 \"room\"'s box has no width, depth or height, so no rain can fall in it", "no width");
		Says(AvPxRules::RainBoxWhy(r, true, Box(0, 5, 0, 1, 5, 1)), "module #7 \"room\"'s box has no width, depth or height, so no rain can fall in it", "no height");
		Says(AvPxRules::RainBoxWhy(r, true, Box(-far, -far, -far, far, far, far)), "", "a box of exactly +-2^24 is kept");
	}

	printf("THE SHARES (AvPxData_ReadLevel)\n");
	{
		// Version 1's rows, as they were before version 2 (no intensities: each counts as 0, Colony's density) and at the old pool of 1000, so the sum a
		// version 1 level has always had is shown untouched
		std::vector<int> d = AvPxRules::RainDrops({ 1000000 }, {}, 1000);

		Check(d.size() == 1 && d[0] == 1, "a small module gets one drop, not none");
		d = AvPxRules::RainDrops({ 41000000LL * 600, 41000000LL * 600 }, {}, 1000);
		Check(d.size() == 2 && d[0] == 500 && d[1] == 500, "two modules wanting 600 each share the 1000 alike: 500 and 500");

		std::vector<long long> many(1024, 1);

		d = AvPxRules::RainDrops(many, {}, 1000);

		int sum = 0, dry = 0;

		for (int const v : d)
		{
			sum += v;
			dry += v == 0 ? 1 : 0;
		}

		Check(d.size() == 1024 && sum == 1000 && dry == 24, "1024 modules (the cap) wanting one each: the pool's 1000 given, the last 24 dry");

		long long const widest = (long long)(2 * far) * (2 * far);   // a module's x and z at most 2^25 each: 2^50

		d = AvPxRules::RainDrops({ widest, widest, widest }, {}, 1000);
		sum = d.size() == 3 ? d[0] + d[1] + d[2] : -1;
		Check(sum <= 1000 && d[0] > 0 && d[0] == d[1] && d[1] == d[2], "three of the widest modules (2^50 each): shared alike, nothing wraps, at most the 1000");

		long long const colony = 40872LL * 1000000;   // Colony's 40,872 square metres, in square units (1 mm x 1 mm)

		d = AvPxRules::RainDrops({ colony }, { 0 }, 4096);
		Check(d.size() == 1 && d[0] == 996, "Colony's area at version 1: 996 (area / 41,000,000), as it has always been");
		d = AvPxRules::RainDrops({ colony }, { 244 }, 4096);
		Check(d.size() == 1 && d[0] == 997, "and at version 2's 244 (2.44 drops per 100 m2, the editor's default): 997");

		// VERSION 2: each module's own intensity
		long long const hall = 1000LL * 1000000;   // 1000 square metres

		d = AvPxRules::RainDrops({ hall, hall }, { 10000, 244 }, 4096);
		Check(d.size() == 2 && d[0] == 1000 && d[1] == 24, "a heavy hall (100 per 100 m2) beside a light one (2.44): 1000 drops and 24");
		d = AvPxRules::RainDrops({ 5 * hall, 5 * hall }, { 10000, 244 }, 4096);
		Check(d.size() == 2 && d[0] == 3997 && d[1] == 98, "5000 and 122 wanted, past the pool's 4096: one kept for each, the 4094 left shrunk alike, 3997 and 98");
		d = AvPxRules::RainDrops({ 100LL * 1000000 }, { 1 }, 4096);
		Check(d.size() == 1 && d[0] == 1, "100 m2 at the least (0.01 per 100 m2) still gets one drop");

		// THE OVERFLOW (Dietrich, 2026-11-30): 2^50 x 10000 is past 2^63, so the area is cut to whole hundreds first. Each of these wants 1,125,899,906
		d = AvPxRules::RainDrops({ widest, widest, widest }, { 10000, 10000, 10000 }, 4096);
		Check(d.size() == 3 && d[0] == 1365 && d[1] == 1365 && d[2] == 1365, "three of the widest modules at 10000: 1365 each of the 4096, nothing wraps");

		// THE OWNER'S 1000 PER 100 m2 (2026-11-30, intensity 100000): 10 drops a square metre. 2^50 x 100000 is past 2^63 too; cut to hundreds, each of the
		// widest wants 11,258,999,068, and that times the pool must stay inside 64 bits, so the pool is held at 2^20 (kRainMostPool)
		d = AvPxRules::RainDrops({ hall }, { 100000 }, 40000);
		Check(d.size() == 1 && d[0] == 10000, "1000 m2 at 1000 per 100 m2: 10,000 drops");
		d = AvPxRules::RainDrops({ widest, widest, widest }, { 100000, 100000, 100000 }, 4096);
		Check(d.size() == 3 && d[0] == 1365 && d[1] == 1365 && d[2] == 1365, "three of the widest modules at 100000: 1365 each of the 4096, nothing wraps");
		d = AvPxRules::RainDrops({ widest }, { 100000 }, INT_MAX);
		Check(d.size() == 1 && d[0] == (1 << 20), "the widest at 100000 with a pool of INT_MAX: the pool held at 2^20, all of it, nothing wraps");
		d = AvPxRules::RainDrops({ hall }, { 100000 }, -5);
		Check(d.size() == 1 && d[0] == 0, "a pool below 0 counts as none: no drops");

		// An intensity the reader never hands on is still held here: past 100000 counts as 100000, below 0 and a missing one as version 1
		d = AvPxRules::RainDrops({ hall }, { 200000 }, 40000);
		Check(d.size() == 1 && d[0] == 10000, "an intensity of 200000 counts as 100000: 10,000");
		d = AvPxRules::RainDrops({ hall, hall }, { -5 }, 4096);
		Check(d.size() == 2 && d[0] == 24 && d[1] == 24, "-5 and a missing intensity count as version 1: 24 each (1000 m2 / 41 m2)");

		d = AvPxRules::RainDrops(many, {}, 4096);
		sum = 0;

		for (int const v : d)
		{
			sum += v;
		}

		Check(d.size() == 1024 && sum == 1024, "1024 modules wanting one each, in the new pool of 4096: none dry");

		// STARVED (Frost's control, 2026-11-30; Vasquez's rule, Bishop's order): one room wanting 1,000,000 drops (100,000 m2 at 1000 per 100 m2) ahead of
		// ten that want one each (0.1 m2 each), past the pool of 131,072. Shared by want alone, the big room took 131,070 and its "at least one" left the pool
		// 2 drops for the ten: the last 8 got none. One kept for every room first, then the 131,061 left shared by want: 131,060 and ten 1s, 131,070 in all
		std::vector<long long> starving(11, 100000LL);
		std::vector<int> const thousand(11, 100000);

		starving[0] = 100000LL * 1000000;
		d = AvPxRules::RainDrops(starving, thousand, 131072);
		sum = dry = 0;

		for (int const v : d)
		{
			sum += v;
			dry += v == 0 ? 1 : 0;
		}

		Check(d.size() == 11 && d[0] == 131060 && dry == 0 && sum == 131070,
		      "OVER THE CAP, a big room ahead of ten small ones: one kept for each first, so 131,060 and ten 1s, none STARVED, inside the 131,072");

		// The same rooms UNDER the cap (a pool of 1,000,010, their want exactly): nothing kept back, each gets its own want, as before
		d = AvPxRules::RainDrops(starving, thousand, 1000010);
		sum = dry = 0;

		for (int const v : d)
		{
			sum += v;
			dry += v == 0 ? 1 : 0;
		}

		Check(d.size() == 11 && d[0] == 1000000 && d[10] == 1 && dry == 0 && sum == 1000010, "the same rooms under the cap: 1,000,000 and ten 1s, their want, unchanged");

		std::vector<AvPxRules::Surface> const pools = { { -1000, -1000, 1000, 1000, 500 }, { -1000, -1000, 1000, 1000, 900 } };

		Check(AvPxRules::FallFootWater(0, -500, 500, 0, 0, 1000, pools) == 0, "a fall's foot: the first surface between its lip and its foot");
		Check(AvPxRules::FallFootWater(0, -500, 500, 0, 500, 1000, pools) == 1, "a surface at the lip's own height is not under it: the next one");
		Check(AvPxRules::FallFootWater(0, -500, 500, 0, 0, 500, pools) == 0, "a surface at the foot's own height is");
		Check(AvPxRules::FallFootWater(0, 1000, 2000, 0, 0, 1000, pools) == -1, "a lip that only touches the surface's edge: none");
		Check(AvPxRules::FallFootWater(1, -500, 500, 1000, 0, 1000, pools) == 0, "along 1, at x 1000 (on the edge, which belongs)");
		Check(AvPxRules::FallFootWater(0, -500, 500, 0, 0, 1000, {}) == -1, "no water: -1");

		Check(AvPxRules::FallSprayDrops(0, 100, true, 1, 1000) == 8, "a short lip: 8 drops, the least");
		Check(AvPxRules::FallSprayDrops(-far, far, true, 1, 1000) == 300, "a lip of 2^25: 300, the most");
		Check(AvPxRules::FallSprayDrops(0, 4500, true, 1, 1000) == 30, "4.5 m: one to 15 cm, 30");
		Check(AvPxRules::FallSprayDrops(-far, far, true, 16, 1000) == 62, "16 falls spraying: each at most its share, 62");
		Check(AvPxRules::FallSprayDrops(0, 4500, false, 1, 1000) == 0, "no spray: none");

		int square = 0, x = 0, z = 0;

		AvPxRules::WaterTiles(4000, 4000, 500, 127, 4096, &square, &x, &z);
		Check(square == 500 && x == 1 && z == 1, "a 4 m pool: one tile at stock's squares");
		AvPxRules::WaterTiles(2LL * far, 2LL * far, 500, 127, 4096, &square, &x, &z);
		Check((long long)x * z <= 4096 && square > 500 && (long long)x * 127 * square >= 2LL * far, "the widest surface (2^25 a side): squares grown until its tiles fit 4096");

		// THE LEVEL'S BUDGET (added 2026-12-04 for the AvP port): every surface's tiles together at most 4096, the biggest grown first
		auto atStock = [](long long width, long long depth)
		{
			AvPxRules::SurfaceTiles one;

			one.width = width;
			one.depth = depth;
			AvPxRules::WaterTiles(width, depth, 500, 127, 4096, &one.square, &one.tilesX, &one.tilesZ);
			return one;
		};
		auto totalOf = [](std::vector<AvPxRules::SurfaceTiles> const &surfaces)
		{
			long long total = 0;

			for (AvPxRules::SurfaceTiles const &one : surfaces)
			{
				total += (long long)one.tilesX * one.tilesZ;
			}

			return total;
		};

		std::vector<AvPxRules::SurfaceTiles> two = { atStock(4000, 4000), atStock(70000, 4000) };

		AvPxRules::WaterTilesInBudget(&two, 127, 4096);
		Check(two[0].square == 500 && two[0].tilesX * two[0].tilesZ == 1 && !two[0].grown && two[1].square == 500 && two[1].tilesX == 2 && !two[1].grown,
		      "two pools within the budget: as they were, neither grown");

		// 60 x 50 tiles and 50 x 40 at stock's squares (a tile is 127 x 500 = 63,500 units): 5,000 together, so the first, the bigger, grows once to
		// 30 x 25, and 2,750 fit
		std::vector<AvPxRules::SurfaceTiles> big = { atStock(60LL * 63500, 50LL * 63500), atStock(50LL * 63500, 40LL * 63500) };

		Check(totalOf(big) == 5000, "two big surfaces: 5,000 tiles together at stock's squares");
		AvPxRules::WaterTilesInBudget(&big, 127, 4096);
		Check(big[0].grown && big[0].square == 1000 && big[0].tilesX == 30 && big[0].tilesZ == 25, "past the budget, the bigger grows first: squares of 1000, 30 x 25");
		Check(!big[1].grown && big[1].square == 500 && big[1].tilesX == 50 && big[1].tilesZ == 40 && totalOf(big) == 2750, "and the other stays: 2,750 in all");

		// 64 of the widest surfaces, each at its own cap: 64 x 1,156 tiles. They grow until the level's water fits, and none is left out
		std::vector<AvPxRules::SurfaceTiles> wideSurfaces(64, atStock(2LL * far, 2LL * far));
		bool allGrown = true, allCovered = true;

		Check(totalOf(wideSurfaces) == 64LL * 1156, "64 surfaces of 2^25 a side: each 1,156 tiles alone, 73,984 together");
		AvPxRules::WaterTilesInBudget(&wideSurfaces, 127, 4096);

		for (AvPxRules::SurfaceTiles const &one : wideSurfaces)
		{
			allGrown = allGrown && one.grown;
			allCovered = allCovered && one.tilesX >= 1 && one.tilesZ >= 1 && (long long)one.tilesX * 127 * one.square >= 2LL * far &&
			             (long long)one.tilesZ * 127 * one.square >= 2LL * far;
		}

		Check(totalOf(wideSurfaces) <= 4096 && allGrown && allCovered, "and grown until all of them fit 4,096 tiles, each still drawn whole");

		// every surface one tile and still past the budget (a budget smaller than the surfaces): nothing can grow, and it ends
		std::vector<AvPxRules::SurfaceTiles> ones = { atStock(4000, 4000), atStock(4000, 4000), atStock(4000, 4000) };

		AvPxRules::WaterTilesInBudget(&ones, 127, 2);
		Check(!ones[0].grown && !ones[1].grown && !ones[2].grown && totalOf(ones) == 3, "three one-tile surfaces over a budget of 2: none can grow, and it ends");

		std::vector<AvPxRules::SurfaceTiles> none;

		AvPxRules::WaterTilesInBudget(&none, 127, 4096);
		Check(none.empty(), "no water: nothing to do");
	}

	printf("%d checks, %d failed\n", checks, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
