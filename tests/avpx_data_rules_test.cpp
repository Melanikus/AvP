// avpx_data_rules_test.cpp: AvPx's AVPXDATA READERS ON HOSTILE RECORDS (Bishop's Tao 3 card, 2026-11-29: "a DETERMINISTIC unit test of AvPx's AVPXDATA readers
// (TakeWater, TakeRain and the fall reader) on hostile records"). Written 2026-11-29 by Melanikus (Dietrich), REVIEW Frost. Every record here is made byte by byte
// and handed to avpx/game/levels/avpx_data_rules.h, the readers' own checks (moved out of projload.cpp word for word for this), and each answer is compared with the exact
// words the game's log gives. A level is hostile input (Tao 3): every rule is tried at its edge and past it, with the int's own extremes too.
//
// Each check prints "ok" or "FAILED"; the last line says "<n> checks, <m> failed", and the test gives back 1 when any failed.

#include <limits.h>
#include <stdio.h>
#include <string.h>

#include <string>
#include <vector>

#include "avpx_data_rules.h"
#include "water_tap_record.h"   // a level's water sources and drains: real AVPXTAPS items for the walk's rows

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

// ONE RECORD PER KIND (added 2026-12-08 for the AvP port; AvP #401): a packed record's body made by hand, so the walk's unpacking is tested on bytes
// that don't come from its own packer: the version given, the item count given, then each item as its length (2 bytes, little-endian), its form (1
// byte) and its bytes. Each item's length and form are given, so a test can lie in either
struct HandItem
{
	int length;
	int form;
	std::vector<char> bytes;
};

static std::vector<char> PackedByHand(int version, int count, std::vector<HandItem> const &items)
{
	std::vector<char> b;

	AddInt(&b, version);
	AddInt(&b, count);

	for (HandItem const &one : items)
	{
		b.push_back((char)(one.length & 0xff));
		b.push_back((char)((one.length >> 8) & 0xff));
		b.push_back((char)one.form);
		b.insert(b.end(), one.bytes.begin(), one.bytes.end());
	}

	return b;
}

// One item as the packer writes it: its true length, form 1 (today's body as it is)
// One AVPXTAPS item's body, as the editor writes it (water_tap_record.h): a round source with this id
static std::vector<char> TapBody(int id)
{
	WaterTapRecord::Tap tap;
	std::vector<unsigned char> body((size_t)WaterTapRecord::kBodyBytes, 0);
	std::string why;

	tap.id = id;
	tap.across = 500;
	tap.flow = 25000;
	WaterTapRecord::Write(tap, body.data(), &why);
	return std::vector<char>(body.begin(), body.end());
}

static HandItem AsIs(std::vector<char> const &body)
{
	return HandItem{ (int)body.size(), 1, body };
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

// AVPXRIDE's record alone (added 2026-12-05 for the AvP port, for THE RECORDS' FUTURE): at most 64 rides, object indices to 32767. Its body is laid out as
// AVPXRAIN's version 1 (RainBody): version, the object index, the 64-byte name
static std::string RideWhy(std::vector<char> const &body, int soFar = 0, std::vector<int> const &earlier = {}, AvPxRules::RideRecord *out = nullptr)
{
	AvPxRules::RideRecord r;

	return AvPxRules::RideRecordWhy(AvPxRules::IntAt(body.data(), 0), body.data(), (int)body.size(), soFar, 64, 32767, earlier, out ? out : &r);
}

// AVPXPRNT's item, version 1 (added 2026-12-09 for the AvP port, AvP #430): its version, the child's index and 64-byte name, the parent's index and
// 64-byte name field (given as bytes, so a test can put anything there), the place (3 whole numbers) and the turn (x, y, z, w)
static std::vector<char> ParentBody(int child, std::string const &childName, int parent, std::vector<char> const &parentField, int const place[3],
                                    float const turn[4])
{
	std::vector<char> b;

	AddInt(&b, 1);
	AddInt(&b, child);
	std::vector<char> const childField = Field(childName, AvPxRules::kParentNameBytes);

	b.insert(b.end(), childField.begin(), childField.end());
	AddInt(&b, parent);
	b.insert(b.end(), parentField.begin(), parentField.end());

	for (int i = 0; i < 3; i++)
	{
		AddInt(&b, place[i]);
	}

	for (int i = 0; i < 4; i++)
	{
		int bits;

		memcpy(&bits, &turn[i], 4);
		AddInt(&b, bits);
	}

	return b;
}

static std::string ParentWhy(std::vector<char> const &body, std::vector<AvPxRules::ParentRecord> const &earlier = {}, AvPxRules::ParentRecord *out = nullptr)
{
	AvPxRules::ParentRecord r;

	return AvPxRules::ParentRecordWhy(AvPxRules::IntAt(body.data(), 0), body.data(), (int)body.size(), (int)earlier.size(), 1024, 32767, earlier, out ? out : &r);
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

		// the level's own sun (sun_settings.h, read by projload.cpp's TakeSun; added 2026-12-06 for the AvP port): the walk finds it, and
		// its body is handed on whole
		std::vector<char> const sun = Chunk("AVPXSUNS", goodRain);

		f = AvPxRules::Walk(sun.data(), (int)sun.size());
		Check(f.size() == 1 && f[0].kind == 'S' && f[0].body == sun.data() + 12 && f[0].why.empty(), "one AVPXSUNS: kind S, its body after the heading");

		// the level's star system (star_system.h, read by projload.cpp's TakeSystem; added 2026-12-08 for the AvP port): the same
		std::vector<char> const system = Chunk("AVPXSYST", goodRain);

		f = AvPxRules::Walk(system.data(), (int)system.size());
		Check(f.size() == 1 && f[0].kind == 'Y' && f[0].body == system.data() + 12 && f[0].why.empty(), "one AVPXSYST: kind Y, its body after the heading");

		// a ship in the sky (ship_record.h, read by projload.cpp's TakeShip; added 2026-12-14 for the AvP port): the same, and one record a ship, never
		// unpacked, whatever its version says
		std::vector<char> const ship = Chunk("AVPXSHIP", goodRain);

		f = AvPxRules::Walk(ship.data(), (int)ship.size());
		Check(f.size() == 1 && f[0].kind == 'H' && f[0].body == ship.data() + 12 && f[0].why.empty(), "one AVPXSHIP: kind H, its body after the heading");

		// a level's water source or drain (water_tap_record.h, read by projload.cpp's TakeTap; added 2026-12-27 for the AvP port): born packed, but a record
		// of one tap is found as every kind's is, its body handed on whole
		std::vector<char> const tapOne = TapBody(7);
		std::vector<char> const tap = Chunk("AVPXTAPS", tapOne);

		f = AvPxRules::Walk(tap.data(), (int)tap.size());
		Check(f.size() == 1 && f[0].kind == 'A' && f[0].item == 0 && f[0].bytes == (int)tapOne.size() && f[0].body == tap.data() + 12 && f[0].why.empty(),
		      "one AVPXTAPS: kind A, its 92-byte body after the heading");

		// a level's flood and snow settings (flood_settings.h, read by projload.cpp's TakeFlood; added 2026-12-27 for the AvP port): one record, never unpacked, its body handed on whole
		std::vector<char> const flood = Chunk("AVPXFLOD", goodRain);

		f = AvPxRules::Walk(flood.data(), (int)flood.size());
		Check(f.size() == 1 && f[0].kind == 'L' && f[0].item == 0 && f[0].body == flood.data() + 12 && f[0].why.empty(), "one AVPXFLOD: kind L, its body after the heading");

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
		Says(WaterWhy(WaterBody(4, -1, -1, 1, 1, 0, 0, 1, stockName)), "", "version 4, a newer layout: read for the fields this AvPx knows (since 2026-12-05)");
		Says(WaterWhy(WaterBody(INT_MAX, -1, -1, 1, 1, 0, 0, 1, stockName)),
		     "version 2147483647 has breaking number 32767, newer than this AvPx reads (0): it would be drawn wrong here", "version INT_MAX: its breaking number 32767");
		Says(WaterWhy(WaterBody(0, -1, -1, 1, 1, 0, 0, 1, stockName)), "version 0 is below 1", "version 0");
		Says(WaterWhy(WaterBody(INT_MIN, -1, -1, 1, 1, 0, 0, 1, stockName)), "version -2147483648 is below 1", "version INT_MIN");

		std::vector<char> shortBody(goodWater.begin(), goodWater.end() - 1), longBody = goodWater;

		longBody.push_back(0);
		Says(WaterWhy(shortBody), "it is 159 bytes, shorter than the 160 every version has", "159 bytes");
		Says(WaterWhy(longBody), "", "161 bytes: the byte after version 1's fields is skipped (since 2026-12-05)");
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

		// the sizes (THE RECORDS' FUTURE, since 2026-12-05): a number the record doesn't wholly hold reads stock's, bytes after what this AvPx knows are
		// skipped, and a version 1 never reads version 2's numbers, whatever its size
		std::vector<char> v2Short = v2(250, 150, 50, 200), v2Long = v2(250, 150, 50, 200), v1Long = goodWater;

		v2Short.pop_back();
		v2Long.push_back(0);

		for (int const v : { 250, 150, 50, 200 })
		{
			AddInt(&v1Long, v);
		}

		Says(WaterWhy(v2Short, 0, &r), "", "version 2, 175 bytes: kept");
		Check(r.square == 250 && r.spread == 150 && r.fade == 50 && r.swell == 100 && r.held.empty(), "its swell_speed cut short reads stock's 100%, the other three as given");
		Says(WaterWhy(v2Long, 0, &r), "", "version 2, 177 bytes: kept");
		Check(r.square == 250 && r.spread == 150 && r.fade == 50 && r.swell == 200 && r.held.empty(), "its four as given, the byte after them skipped");
		Says(WaterWhy(WaterBody(2, -2000, -2000, 2000, 2000, 1000, 0, 4, stockName), 0, &r), "", "version 2 with version 1's size: kept");
		Check(r.square == 500 && r.spread == 100 && r.fade == 100 && r.swell == 100 && r.held.empty(), "its four numbers missing: stock's");
		Says(WaterWhy(v1Long, 0, &r), "", "version 1 with version 2's size: kept");
		Check(r.square == 500 && r.spread == 100 && r.fade == 100 && r.swell == 100 && r.held.empty(), "a version 1 never reads version 2's numbers: stock's");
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

	printf("AVPXWATR VERSION 3: ITS HEIGHT (added 2026-12-04 for the AvP port)\n");
	{
		// version 3's body: version 2's, at version 3, then height
		auto v3 = [&](int spread, int fade, int height)
		{
			std::vector<char> b = WaterBody(3, -2000, -2000, 2000, 2000, 1000, 0, 4, stockName);

			for (int const v : { 0, spread, fade, 0, height })
			{
				AddInt(&b, v);
			}

			return b;
		};
		AvPxRules::WaterRecord r;

		Says(WaterWhy(v3(0, 0, 0), 0, &r), "", "version 3 with its height 0: kept");
		Check(r.height == 100 && r.spread == 100 && r.fade == 100 && r.held.empty(), "0 is stock's 100%, nothing held");
		Says(WaterWhy(v3(200, 25, 300), 0, &r), "", "version 3 at 200%, 25%, height 300%: kept");
		Check(r.height == 300 && r.spread == 200 && r.fade == 25 && r.held.empty(), "version 2's numbers read as before, and its height as given");
		WaterWhy(v3(0, 0, 401), 0, &r);
		Check(r.height == 400 && r.held == "height 401% is past 400%: held at 400%", "a height past 400% held at it: " + r.held);
		WaterWhy(v3(0, 0, INT_MIN), 0, &r);
		Check(r.height == 25 && r.held == "height -2147483648% is below 25%: held at 25%", "INT_MIN held at 25%: " + r.held);

		std::vector<char> v3Short = v3(0, 0, 300);

		v3Short.pop_back();
		Says(WaterWhy(v3Short, 0, &r), "", "version 3, 179 bytes: kept (since 2026-12-05)");
		Check(r.height == 100 && r.held.empty(), "its height cut short reads stock's 100%");

		std::vector<char> v2Sized = v3(0, 0, 300);

		v2Sized.resize(v2Sized.size() - 4);
		Says(WaterWhy(v2Sized, 0, &r), "", "version 3 with version 2's size: kept");
		Check(r.height == 100 && r.held.empty(), "its height missing: stock's 100%");
		WaterWhy(goodWater, 0, &r);
		Check(r.height == 100 && r.held.empty(), "a version 1 record read after them is stock's height again");
	}

	printf("AVPXWATR LAYOUT 6: ITS WIND (added 2026-12-05 for the AvP port)\n");
	{
		// layout 6 as the editor writes it: version 3's 212 bytes, the floor, sharpness and ring edge 0 (stock's), then the wind's direction and
		// strength at body bytes 192 and 196, then 3 reserved numbers
		auto wind = [&](int version, int toward, int strength)
		{
			std::vector<char> b = WaterBody(version, -2000, -2000, 2000, 2000, 1000, 0, 4, stockName);

			for (int const v : { 0, 0, 0, 0, 0, 0, 0, 0, toward, strength, 0, 0, 0 })
			{
				AddInt(&b, v);
			}

			return b;
		};
		AvPxRules::WaterRecord r;
		std::string const notReal = " isn't a direction of 0 to 359 and a strength of 1 to 100: it has no wind";

		Check(AvPxRules::kWaterWindDirectionAt == 192 && AvPxRules::kWaterWindStrengthAt == 196 && wind(6, 0, 0).size() == 212,
		      "the wind at body bytes 192 and 196, the record still 212 bytes");
		Says(WaterWhy(wind(6, 135, 40), 0, &r), "", "layout 6, toward 135 at strength 40: kept");
		Check(r.windDirection == 135 && r.windStrength == 40 && r.windWhy.empty() && r.held.empty(), "both read as given, nothing held");
		Check(r.floorDepth == 800 && r.sharpness == 100 && r.ringEdge == 0, "the fields before them still stock's");
		Says(WaterWhy(wind(6, 0, 1), 0, &r), "", "toward 0 at strength 1, the least: kept");
		Check(r.windDirection == 0 && r.windStrength == 1 && r.windWhy.empty(), "read as given");
		Says(WaterWhy(wind(6, 359, 100), 0, &r), "", "toward 359 at strength 100, the most: kept");
		Check(r.windDirection == 359 && r.windStrength == 100 && r.windWhy.empty(), "read as given");
		Says(WaterWhy(wind(6, 999, 0), 0, &r), "", "strength 0 with a direction of 999: kept");
		Check(r.windDirection == 0 && r.windStrength == 0 && r.windWhy.empty(), "no wind, and its direction isn't read: nothing said");

		// A WIND THAT CAN'T BE REAL (Tao 3): no wind, the record kept, and the log's words
		Says(WaterWhy(wind(6, 360, 40), 0, &r), "", "toward 360: kept");
		Check(r.windDirection == 0 && r.windStrength == 0 && r.windWhy == "its wind (toward 360 degrees, strength 40)" + notReal, "no wind: " + r.windWhy);
		Says(WaterWhy(wind(6, -1, 40), 0, &r), "", "toward -1: kept");
		Check(r.windDirection == 0 && r.windStrength == 0 && r.windWhy == "its wind (toward -1 degrees, strength 40)" + notReal, "no wind: " + r.windWhy);
		Says(WaterWhy(wind(6, 90, 101), 0, &r), "", "strength 101: kept");
		Check(r.windDirection == 0 && r.windStrength == 0 && r.windWhy == "its wind (toward 90 degrees, strength 101)" + notReal, "no wind: " + r.windWhy);
		Says(WaterWhy(wind(6, 90, -1), 0, &r), "", "strength -1: kept");
		Check(r.windDirection == 0 && r.windStrength == 0 && r.windWhy == "its wind (toward 90 degrees, strength -1)" + notReal, "no wind: " + r.windWhy);
		Says(WaterWhy(wind(6, INT_MIN, INT_MAX), 0, &r), "", "toward INT_MIN at strength INT_MAX: kept");
		Check(r.windDirection == 0 && r.windStrength == 0 && r.windWhy == "its wind (toward -2147483648 degrees, strength 2147483647)" + notReal,
		      "no wind: " + r.windWhy);

		// AN OLDER LAYOUT: those bytes were reserved to it, so whatever they hold is no wind
		Says(WaterWhy(wind(5, 135, 40), 0, &r), "", "layout 5 with the same numbers at 192 and 196: kept");
		Check(r.windDirection == 0 && r.windStrength == 0 && r.windWhy.empty(), "no wind, nothing said");
		Says(WaterWhy(wind(3, 360, 101), 0, &r), "", "version 3 with numbers there that layout 6 couldn't take: kept");
		Check(r.windDirection == 0 && r.windStrength == 0 && r.windWhy.empty(), "not read, so nothing said");

		// CUT SHORT: a layout 6 record that ends before its strength has no wind
		std::vector<char> cut = wind(6, 135, 40);

		cut.resize(196);
		Says(WaterWhy(cut, 0, &r), "", "layout 6 cut to 196 bytes (its direction in, its strength not): kept");
		Check(r.windDirection == 0 && r.windStrength == 0 && r.windWhy.empty(), "its strength missing: no wind");

		// NEWER: layout 7 reads its wind as layout 6 does
		Says(WaterWhy(wind(7, 135, 40), 0, &r), "", "layout 7, newer: kept");
		Check(r.windDirection == 135 && r.windStrength == 40 && r.windWhy.empty(), "its wind read as layout 6's");

		// NOTHING LEFT OVER from one record to the next
		WaterWhy(wind(6, 135, 40), 0, &r);
		WaterWhy(goodWater, 0, &r);
		Check(r.windDirection == 0 && r.windStrength == 0 && r.windWhy.empty(), "a version 1 record read after a wind has none");
		WaterWhy(wind(6, 360, 40), 0, &r);
		WaterWhy(wind(6, 135, 40), 0, &r);
		Check(r.windDirection == 135 && r.windStrength == 40 && r.windWhy.empty(), "a real wind read after one that wasn't: its words gone");
	}

	printf("AVPXWATR LAYOUT 6: ITS SEA'S SIZE, ITS COLOUR, HOW FAR ONE SEES UNDER IT (added 2026-12-05 for the AvP port)\n");
	{
		// layout 6 as the editor writes it: version 3's 212 bytes (the floor, sharpness and ring edge 0, stock's; the wind toward 90 at strength;
		// then the sea's size, the colour's boxes and its tint at body bytes 200, 204 and 208), then the 8 bytes layout 6 adds: the tint's amount
		// at 212 and the view distance at 216. bytes cuts it short, or makes it longer with zeros
		auto sea = [&](int version, int strength, int size, int flags, int tint, int amount, int view, int bytes = AvPxRules::kWaterBodyBytesL6)
		{
			std::vector<char> b = WaterBody(version, -2000, -2000, 2000, 2000, 1000, 0, 4, stockName);

			for (int const v : { 0, 0, 0, 0, 0, 0, 0, 0, 90, strength, size, flags, tint, amount, view })
			{
				AddInt(&b, v);
			}

			b.resize(bytes);
			return b;
		};
		// the colour's defaults: all three boxes, the tint 120 170 255 at 15%
		auto stockColour = [](AvPxRules::WaterRecord const &w)
		{
			return w.colourFromPicture && w.colourFromBehind && w.colourFromTint && w.tintRed == 120 && w.tintGreen == 170 && w.tintBlue == 255
			       && w.tintAmount == 15;
		};
		AvPxRules::WaterRecord r;

		Check(AvPxRules::kWaterWindSizeAt == 200 && AvPxRules::kWaterColourFlagsAt == 204 && AvPxRules::kWaterTintColourAt == 208
		      && AvPxRules::kWaterTintAmountAt == 212 && AvPxRules::kWaterViewDistanceAt == 216 && AvPxRules::kWaterBodyBytesL6 == 220
		      && sea(6, 0, 0, 0, 0, 0, 0).size() == 220, "the size, boxes and tint at body bytes 200, 204 and 208, the amount and view at 212 and 216: 220 bytes");

		// ALL 0: the defaults
		Says(WaterWhy(sea(6, 40, 0, 0, 0, 0, 0), 0, &r), "", "layout 6, every new field 0: kept");
		Check(r.windSize == 0 && stockColour(r) && r.viewDistance == 6000 && r.held.empty(),
		      "the sea as it was, all three boxes, the tint 120 170 255 at 15%, a view of 6000 units, nothing said");

		// THE SEA'S SIZE, with a wind of its own
		Says(WaterWhy(sea(6, 40, 500, 0, 0, 0, 0), 0, &r), "", "size 500: kept");
		Check(r.windSize == 500 && r.windStrength == 40 && r.held.empty(), "read as given");
		Says(WaterWhy(sea(6, 40, 1, 0, 0, 0, 0), 0, &r), "", "size 1, the least past 0: kept");
		Check(r.windSize == 1 && r.held.empty(), "read as given");
		Says(WaterWhy(sea(6, 40, 1000, 0, 0, 0, 0), 0, &r), "", "size 1000, the most: kept");
		Check(r.windSize == 1000 && r.held.empty(), "read as given");
		Says(WaterWhy(sea(6, 40, 1001, 0, 0, 0, 0), 0, &r), "", "size 1001: kept");
		Check(r.windSize == 0 && r.windStrength == 40 && r.held == "wind_size 1001 isn't 0 to 1000: the sea as it was, 0", "its wind kept, the sea as it was: " + r.held);
		Says(WaterWhy(sea(6, 40, -1, 0, 0, 0, 0), 0, &r), "", "size -1: kept");
		Check(r.windSize == 0 && r.held == "wind_size -1 isn't 0 to 1000: the sea as it was, 0", "the sea as it was: " + r.held);
		Says(WaterWhy(sea(6, 40, INT_MIN, 0, 0, 0, 0), 0, &r), "", "size INT_MIN: kept");
		Check(r.windSize == 0 && r.held == "wind_size -2147483648 isn't 0 to 1000: the sea as it was, 0", "the sea as it was: " + r.held);
		Says(WaterWhy(sea(6, 0, 500, 0, 0, 0, 0), 0, &r), "", "size 500 with no wind of its own: kept");
		Check(r.windSize == 0 && r.held.empty(), "not read without a wind of its own: nothing said");
		Says(WaterWhy(sea(6, 101, 5000, 0, 0, 0, 0), 0, &r), "", "size 5000 with a wind that can't be: kept");
		Check(r.windSize == 0 && r.windStrength == 0 && r.held.empty(), "no wind, so its size isn't read: nothing said of it");

		// THE COLOUR: its boxes, with SET (8)
		Says(WaterWhy(sea(6, 0, 0, 8 | 1 | 2 | 4, 0x00102030, 40, 0), 0, &r), "", "SET and all three, the tint 0x00102030 at 40%: kept");
		Check(r.colourFromPicture && r.colourFromBehind && r.colourFromTint && r.tintRed == 0x10 && r.tintGreen == 0x20 && r.tintBlue == 0x30
		      && r.tintAmount == 40 && r.held.empty(), "read as given, blue in the low byte");
		Says(WaterWhy(sea(6, 0, 0, 8, 0, 0, 0), 0, &r), "", "SET alone, all three unticked: kept");
		Check(!r.colourFromPicture && !r.colourFromBehind && !r.colourFromTint && r.tintRed == 0 && r.tintGreen == 0 && r.tintBlue == 0
		      && r.tintAmount == 0 && r.held.empty(), "the light alone; the tint black at 0%, as written");
		Says(WaterWhy(sea(6, 0, 0, 8 | 4, 0x00FFFFFF, 100, 0), 0, &r), "", "SET and the tint alone, white at 100%: kept");
		Check(!r.colourFromPicture && !r.colourFromBehind && r.colourFromTint && r.tintRed == 255 && r.tintGreen == 255 && r.tintBlue == 255
		      && r.tintAmount == 100 && r.held.empty(), "the tint alone: it is the water's colour");
		Says(WaterWhy(sea(6, 0, 0, 8 | 1, 0, 0, 0), 0, &r), "", "SET and its picture alone: kept");
		Check(r.colourFromPicture && !r.colourFromBehind && !r.colourFromTint && r.held.empty(), "its picture alone");
		Says(WaterWhy(sea(6, 0, 0, 8 | 2, 0, 0, 0), 0, &r), "", "SET and what is behind it alone: kept");
		Check(!r.colourFromPicture && r.colourFromBehind && !r.colourFromTint && r.held.empty(), "what is behind it alone");

		// A COLOUR THAT CAN'T BE REAL (Tao 3): the record kept, the log's words in held
		Says(WaterWhy(sea(6, 0, 0, 7, 0x00102030, 40, 0), 0, &r), "", "the three without SET: kept");
		Check(stockColour(r) && r.held == "colour_flags 0x00000007 has no SET (0x8): the colour's defaults", "the defaults: " + r.held);
		Says(WaterWhy(sea(6, 0, 0, INT_MIN, 0, 0, 0), 0, &r), "", "colour_flags INT_MIN, no SET: kept");
		Check(stockColour(r) && r.held == "colour_flags 0x80000000 has no SET (0x8): the colour's defaults", "the defaults: " + r.held);
		Says(WaterWhy(sea(6, 0, 0, 8 | 16 | 1, 0x00102030, 40, 0), 0, &r), "", "SET, its picture, and bit 4: kept");
		Check(r.colourFromPicture && !r.colourFromBehind && !r.colourFromTint && r.tintRed == 0x10 && r.tintAmount == 40
		      && r.held == "colour_flags 0x00000019 has boxes this AvPx doesn't know (0x00000010): left out", "bit 4 left out: " + r.held);
		Says(WaterWhy(sea(6, 0, 0, -1, 0x00102030, 40, 0), 0, &r), "", "colour_flags -1, every bit: kept");
		Check(r.colourFromPicture && r.colourFromBehind && r.colourFromTint && r.tintRed == 0x10
		      && r.held == "colour_flags 0xFFFFFFFF has boxes this AvPx doesn't know (0xFFFFFFF0): left out", "the rest left out: " + r.held);
		Says(WaterWhy(sea(6, 0, 0, 15, 0x01102030, 40, 0), 0, &r), "", "a tint with a top byte: kept");
		Check(r.tintRed == 120 && r.tintGreen == 170 && r.tintBlue == 255 && r.tintAmount == 40
		      && r.held == "tint_colour 0x01102030 isn't 0x00RRGGBB: the default tint, 120 170 255", "the default tint, its amount read: " + r.held);
		Says(WaterWhy(sea(6, 0, 0, 15, -1, 40, 0), 0, &r), "", "tint -1: kept");
		Check(r.tintRed == 120 && r.tintGreen == 170 && r.tintBlue == 255
		      && r.held == "tint_colour 0xFFFFFFFF isn't 0x00RRGGBB: the default tint, 120 170 255", "the default tint: " + r.held);
		Says(WaterWhy(sea(6, 0, 0, 15, 0, 101, 0), 0, &r), "", "tint_amount 101: kept");
		Check(r.tintAmount == 100 && r.held == "tint_amount 101% is past 100%: held at 100%", "held at 100%: " + r.held);
		Says(WaterWhy(sea(6, 0, 0, 15, 0, -1, 0), 0, &r), "", "tint_amount -1: kept");
		Check(r.tintAmount == 0 && r.held == "tint_amount -1% is below 0%: held at 0%", "held at 0%: " + r.held);
		Says(WaterWhy(sea(6, 0, 0, 15, 0, INT_MAX, 0), 0, &r), "", "tint_amount INT_MAX: kept");
		Check(r.tintAmount == 100 && r.held == "tint_amount 2147483647% is past 100%: held at 100%", "held at 100%: " + r.held);
		Says(WaterWhy(sea(6, 0, 0, 0, 0x7F000000, 999, 0), 0, &r), "", "no SET, with a tint and an amount that couldn't be: kept");
		Check(stockColour(r) && r.held.empty(), "without SET neither is read: the defaults, nothing said");

		// HOW FAR ONE SEES UNDER IT
		Says(WaterWhy(sea(6, 0, 0, 0, 0, 0, 500), 0, &r), "", "view 500, the least: kept");
		Check(r.viewDistance == 500 && r.held.empty(), "read as given");
		Says(WaterWhy(sea(6, 0, 0, 0, 0, 0, 100000), 0, &r), "", "view 100,000, the most: kept");
		Check(r.viewDistance == 100000 && r.held.empty(), "read as given");
		Says(WaterWhy(sea(6, 0, 0, 0, 0, 0, 499), 0, &r), "", "view 499: kept");
		Check(r.viewDistance == 500 && r.held == "view_distance 499 units is below 500 units: held at 500 units", "held at 500: " + r.held);
		Says(WaterWhy(sea(6, 0, 0, 0, 0, 0, 100001), 0, &r), "", "view 100,001: kept");
		Check(r.viewDistance == 100000 && r.held == "view_distance 100001 units is past 100000 units: held at 100000 units", "held at 100,000: " + r.held);
		Says(WaterWhy(sea(6, 0, 0, 0, 0, 0, INT_MIN), 0, &r), "", "view INT_MIN: kept");
		Check(r.viewDistance == 500 && r.held == "view_distance -2147483648 units is below 500 units: held at 500 units", "held at 500: " + r.held);

		// EVERY ONE WRONG AT ONCE: each said, in the record's order
		Says(WaterWhy(sea(6, 40, 1001, 8 | 32, 0x01000000, 101, 1), 0, &r), "", "the size, the boxes, the tint, its amount and the view all wrong: kept");
		Check(r.held == "wind_size 1001 isn't 0 to 1000: the sea as it was, 0; colour_flags 0x00000028 has boxes this AvPx doesn't know (0x00000020): left out; "
		                "tint_colour 0x01000000 isn't 0x00RRGGBB: the default tint, 120 170 255; tint_amount 101% is past 100%: held at 100%; "
		                "view_distance 1 units is below 500 units: held at 500 units", "all five said: " + r.held);

		// AN OLDER LAYOUT: those bytes were reserved to it, or past its end, so whatever they hold is the defaults
		Says(WaterWhy(sea(5, 40, 1001, 7, -1, 999, 1), 0, &r), "", "layout 5 with numbers there that layout 6 couldn't take: kept");
		Check(r.windSize == 0 && stockColour(r) && r.viewDistance == 6000 && r.held.empty(), "not read, so the defaults, and nothing said");
		Says(WaterWhy(sea(3, 40, 500, 15, 0x00102030, 40, 9000), 0, &r), "", "version 3 with good numbers there: kept");
		Check(r.windSize == 0 && stockColour(r) && r.viewDistance == 6000 && r.held.empty(), "not read: the defaults");

		// CUT SHORT: each field the record doesn't reach is its default
		Says(WaterWhy(sea(6, 40, 500, 15, 0x00102030, 40, 9000, 212), 0, &r), "", "layout 6 at version 3's 212 bytes: kept");
		Check(r.windSize == 500 && r.tintRed == 0x10 && r.tintGreen == 0x20 && r.tintBlue == 0x30 && r.tintAmount == 15 && r.viewDistance == 6000
		      && r.held.empty(), "its size and tint read; the amount and view past its end: 15% and 6000");
		Says(WaterWhy(sea(6, 40, 500, 15, 0x00102030, 40, 9000, 216), 0, &r), "", "layout 6 cut to 216 bytes: kept");
		Check(r.tintAmount == 40 && r.viewDistance == 6000 && r.held.empty(), "its amount read; the view past its end: 6000");
		Says(WaterWhy(sea(6, 40, 500, 8, 0x00102030, 40, 9000, 208), 0, &r), "", "layout 6 cut to 208 bytes (its boxes in, its tint not): kept");
		Check(!r.colourFromPicture && !r.colourFromBehind && !r.colourFromTint && r.tintRed == 120 && r.tintGreen == 170 && r.tintBlue == 255
		      && r.tintAmount == 15 && r.held.empty(), "its boxes read; the tint and amount their defaults");
		Says(WaterWhy(sea(6, 40, 500, 8, 0, 0, 0, 204), 0, &r), "", "layout 6 cut to 204 bytes (its size in, its boxes not): kept");
		Check(r.windSize == 500 && stockColour(r) && r.held.empty(), "its size read; the colour its defaults");
		Says(WaterWhy(sea(6, 40, 500, 0, 0, 0, 0, 200), 0, &r), "", "layout 6 cut to 200 bytes (its wind in, its size not): kept");
		Check(r.windStrength == 40 && r.windSize == 0 && r.held.empty(), "its wind read; the sea as it was");
		Says(WaterWhy(sea(6, 40, 500, 8, 0, 0, 0, 230), 0, &r), "", "layout 6 at 230 bytes, longer than it needs: kept");
		Check(r.windSize == 500 && !r.colourFromPicture && r.viewDistance == 6000 && r.held.empty(), "read for its 220 bytes, the rest left alone");

		// NEWER: layout 7 reads them as layout 6 does
		Says(WaterWhy(sea(7, 40, 500, 8 | 4, 0x00102030, 40, 9000), 0, &r), "", "layout 7, newer: kept");
		Check(r.windSize == 500 && !r.colourFromPicture && !r.colourFromBehind && r.colourFromTint && r.tintRed == 0x10 && r.tintAmount == 40
		      && r.viewDistance == 9000 && r.held.empty(), "read as layout 6's");

		// NOTHING LEFT OVER from one record to the next
		WaterWhy(sea(6, 40, 500, 8, 0x00102030, 40, 9000), 0, &r);
		WaterWhy(goodWater, 0, &r);
		Check(r.windSize == 0 && stockColour(r) && r.viewDistance == 6000 && r.held.empty(), "a version 1 record read after them has the defaults");
		WaterWhy(sea(6, 40, 1001, 7, -1, 999, 1), 0, &r);
		WaterWhy(sea(6, 40, 500, 8 | 1, 0x00102030, 40, 9000), 0, &r);
		Check(r.windSize == 500 && r.colourFromPicture && !r.colourFromTint && r.tintRed == 0x10 && r.viewDistance == 9000 && r.held.empty(),
		      "a good one read after a bad one: its words gone");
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
		Says(FallWhy(FallBody(fallTwelve, stockName, 2)), "", "version 2, a newer layout: read for version 1's fields (since 2026-12-05)");

		std::vector<char> shortBody(goodFall.begin(), goodFall.end() - 1), longBody = goodFall;

		longBody.push_back(0);
		Says(FallWhy(shortBody), "it is 179 bytes, shorter than the 180 every version has", "179 bytes");
		Says(FallWhy(longBody), "", "181 bytes: the byte after version 1's fields is skipped (since 2026-12-05)");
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
		Says(RainWhy(RainBody(4, 7, Field("room", 64)), 0, {}, &r), "", "version 4, a newer layout at version 1's 72 bytes: kept (since 2026-12-05)");
		Check(r.intensity == 0 && r.windLean == -1 && r.windDirection == 90, "its intensity and wind missing: stock's (Colony's density, AvPx's own drift)");
		Says(RainWhy(RainBody(0, 7, Field("room", 64))), "version 0 is below 1", "version 0 (the walk's own words, since 2026-12-05)");

		std::vector<char> shortBody(goodRain.begin(), goodRain.end() - 1);

		Says(RainWhy(shortBody), "it is 71 bytes, shorter than the 72 every version has", "71 bytes");
		Says(RainWhy(RainBodyV2(7, Field("room", 64), 244)), "", "VERSION 2 (the owner, 2026-11-30: \"Per raining room\"): 76 bytes, intensity 244, kept");
		Says(RainWhy(RainBody(2, 7, Field("room", 64)), 0, {}, &r), "", "version 2 at version 1's 72 bytes: kept (since 2026-12-05)");
		Check(r.intensity == 0, "its intensity missing: stock's 0, Colony's density");

		std::vector<char> longV2 = RainBodyV2(7, Field("room", 64), 244);

		longV2.push_back(0);
		Says(RainWhy(longV2, 0, {}, &r), "", "version 2 a byte long: kept");
		Check(r.intensity == 244, "its intensity read, the byte after it skipped");

		std::vector<char> v1Long = goodRain;

		AddInt(&v1Long, 244);
		Says(RainWhy(v1Long, 0, {}, &r), "", "version 1 at version 2's 76 bytes: kept");
		Check(r.intensity == 0, "a version 1 never reads version 2's intensity: Colony's density");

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
		Says(RainWhy(shortV3, 0, {}, &v3), "", "version 3 at version 2's 76 bytes: kept (since 2026-12-05)");
		Check(v3.intensity == 244 && v3.windDirection == 90 && v3.windLean == -1 && v3.windHeld.empty(), "its intensity read, its wind missing: AvPx's own drift");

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

		// ONE NUMBER, MORE THAN ONE OBJECT (2026-12-12): a record's object is found by its number, its kind and its name. The red: the community's
		// BreakoutB, where another object listed first (most often a placed one) has the number of the room after it, so 131 of its 136 rain records
		// were left out
		{
			std::string why = "left over";
			auto One = [](bool rightKind, char const *name)
			{
				AvPxRules::NumberedObject one;

				one.rightKind = rightKind;
				one.name = name;
				one.nameBytes = 50;
				return one;
			};

			Check(AvPxRules::ObjectForRecord({}, 7, "room", "modules", &why) == -1 && why.empty(), "no object with the number: none, and no words of its own");
			Check(AvPxRules::ObjectForRecord({ One(false, "chair06"), One(true, "room") }, 7, "room", "modules", &why) == 1 && why.empty(),
			      "A PLACED OBJECT FIRST, THEN THE ROOM WITH ITS NUMBER: the room (BreakoutB's red)");
			Check(AvPxRules::ObjectForRecord({ One(true, "room"), One(false, "chair06") }, 7, "room", "modules", &why) == 0 && why.empty(),
			      "the room first, then a placed object: the room");
			Check(AvPxRules::ObjectForRecord({ One(false, "chair06"), One(false, "room") }, 7, "room", "modules", &why) == 0 && why.empty(),
			      "none of the kind: the first, so the record's own words say what it is not");
			Check(AvPxRules::ObjectForRecord({ One(false, "room"), One(true, "roomy") }, 7, "room", "modules", &why) == 1 && why.empty(),
			      "the only one of the kind, renamed: it, so the record's own words say renamed (a placed object with the name is never taken)");
			Check(AvPxRules::ObjectForRecord({ One(true, "hall"), One(false, "room"), One(true, "room") }, 7, "room", "modules", &why) == 2 && why.empty(),
			      "two of the kind: the one with the record's name");
			Check(AvPxRules::ObjectForRecord({ One(true, "hall"), One(true, "hall2") }, 7, "room", "modules", &why) == -1, "two of the kind, neither named: none");
			Says(why, "2 modules are numbered #7, and none of them is named \"room\"", "its words");
			Check(AvPxRules::ObjectForRecord({ One(true, "room"), One(false, "x"), One(true, "room") }, 7, "room", "modules", &why) == -1,
			      "two of the kind with the record's name: none, never guessed");
			Says(why, "2 modules are numbered #7, and 2 of them are named \"room\"", "its words");

			char longName[50];
			std::string const fifty(50, 'L');

			memset(longName, 'L', sizeof(longName));
			Check(AvPxRules::ObjectForRecord({ One(true, longName), One(true, "room") }, 7, "room", "modules", &why) == 1 && why.empty(),
			      "a name field with no NUL: read to the field's end, never past it");
			Check(AvPxRules::ObjectForRecord({ One(true, longName), One(true, "room") }, 7, fifty, "modules", &why) == 0 && why.empty(),
			      "a name filling its whole field matches the record's name of that length");
			Check(AvPxRules::ObjectForRecord({ One(true, nullptr), One(true, "room") }, 7, "room", "modules", &why) == 1 && why.empty(),
			      "an object with no name field is never the one named");
		}

		Says(AvPxRules::RainBoxWhy(r, false, Box(0, 0, 0, 1, 1, 1)), "module #7 \"room\" has no module of its own in the game", "no module in the game");
		Says(AvPxRules::RainBoxWhy(r, true, Box(0, 0, 0, far + 1, 1, 1)), "module #7 \"room\"'s box goes past +-16777216", "a box past 2^24");
		Says(AvPxRules::RainBoxWhy(r, true, Box(-(1LL << 40), 0, 0, 1, 1, 1)), "module #7 \"room\"'s box goes past +-16777216", "a box at -2^40");
		Says(AvPxRules::RainBoxWhy(r, true, Box(0, 0, 0, 0, 1, 1)), "module #7 \"room\"'s box has no width, depth or height, so no rain can fall in it", "no width");
		Says(AvPxRules::RainBoxWhy(r, true, Box(0, 5, 0, 1, 5, 1)), "module #7 \"room\"'s box has no width, depth or height, so no rain can fall in it", "no height");
		Says(AvPxRules::RainBoxWhy(r, true, Box(-far, -far, -far, far, far, far)), "", "a box of exactly +-2^24 is kept");
	}

	printf("THE RECORDS' FUTURE (added 2026-12-05 for the AvP port): A NEWER LAYOUT, THE RESERVED NUMBERS, THE BREAKING NUMBER, A RECORD CUT SHORT OR TOO LONG\n");
	{
		// AVPXWATR version 3 as the editor writes it from now on: version 2's 176 bytes, its height, then 8 reserved numbers (0 as written): 212 bytes
		auto water3 = [&](int version, int height, int reserved)
		{
			std::vector<char> b = WaterBody(version, -2000, -2000, 2000, 2000, 1000, 0, 4, stockName);

			for (int const v : { 0, 150, 0, 0, height })
			{
				AddInt(&b, v);
			}

			for (int i = 0; i < 8; i++)
			{
				AddInt(&b, reserved);
			}

			return b;
		};
		AvPxRules::WaterRecord w;

		Check(AvPxRules::kWaterBodyBytesV3 == 212 && water3(3, 300, 0).size() == 212, "RESERVED: AVPXWATR version 3 is 212 bytes, its last 8 numbers reserved");
		Says(WaterWhy(water3(3, 300, 0), 0, &w), "", "version 3 at 212 bytes, its reserved numbers 0: kept");
		Check(w.height == 300 && w.spread == 150 && w.square == 500 && w.held.empty(), "its height and spread read");
		Says(WaterWhy(water3(3, 300, 0x7f7f7f7f), 0, &w), "", "its reserved numbers not 0: kept");
		Check(w.height == 300 && w.spread == 150 && w.square == 500 && w.held.empty(), "and ignored: read the same, nothing held for them");

		// NEWER: a layout this AvPx doesn't know yet is read for the fields it does
		std::vector<char> water4 = water3(4, 300, 0);

		water4.insert(water4.end(), 8, 'N');
		Says(WaterWhy(water4, 0, &w), "", "NEWER: AVPXWATR layout 4, 8 bytes longer: kept");
		Check(w.height == 300 && w.spread == 150 && w.held.empty(), "read for the fields this AvPx knows, the 8 after them skipped");
		Says(WaterWhy(water3(4, 300, 9), 0, &w), "", "AVPXWATR layout 4 using its reserved numbers, the same 212 bytes: kept");
		Check(w.height == 300 && w.spread == 150 && w.held.empty(), "read the same");

		std::vector<char> rain4 = RainBodyV3(7, Field("room", 64), 244, 135, 20);
		AvPxRules::RainRecord rr;

		rain4[0] = 4;
		AddInt(&rain4, 77);
		Says(RainWhy(rain4, 0, {}, &rr), "", "AVPXRAIN layout 4, 4 bytes longer: kept");
		Check(rr.intensity == 244 && rr.windDirection == 135 && rr.windLean == 20 && rr.windHeld.empty(), "its intensity and wind read");

		std::vector<char> fall2 = FallBody(fallTwelve, stockName, 2);
		AvPxRules::FallRecord fr;

		fall2.insert(fall2.end(), 8, 'N');
		Says(FallWhy(fall2, 0, &fr), "", "AVPXFALL layout 2, 8 bytes longer: kept");
		Check(fr.from == -2000 && fr.to == 2000 && fr.alpha == 192 && fr.stock == 1, "its twelve numbers read");

		std::vector<char> ride2 = RainBody(2, 9, Field("track", 64));
		AvPxRules::RideRecord cr;

		ride2.insert(ride2.end(), 8, 'N');
		Says(RideWhy(ride2, 0, {}, &cr), "", "AVPXRIDE layout 2, 8 bytes longer: kept");
		Check(cr.index == 9 && cr.name == "track", "its index and name read");

		// BREAKING: only a breaking number this AvPx doesn't know is refused, whatever the layout. Byte 2 of a record is the low byte of the version's
		// high 16 bits (little-endian): 1 there is breaking number 1
		Says(WaterWhy(water3((1 << 16) | 3, 300, 0)), "version 65539 has breaking number 1, newer than this AvPx reads (0): it would be drawn wrong here", "BREAKING: AVPXWATR breaking number 1, layout 3: left out");
		Says(WaterWhy(WaterBody((1 << 16) | 1, -2000, -2000, 2000, 2000, 1000, 0, 4, stockName)), "version 65537 has breaking number 1, newer than this AvPx reads (0): it would be drawn wrong here", "AVPXWATR breaking number 1, layout 1: left out");
		rain4[2] = 1;
		Says(RainWhy(rain4), "version 65540 has breaking number 1, newer than this AvPx reads (0): it would be drawn wrong here", "AVPXRAIN breaking number 1, layout 4: left out");
		Says(FallWhy(FallBody(fallTwelve, stockName, (1 << 16) | 1)), "version 65537 has breaking number 1, newer than this AvPx reads (0): it would be drawn wrong here", "AVPXFALL breaking number 1, layout 1: left out");
		Says(RideWhy(RainBody((1 << 16) | 1, 9, Field("track", 64))), "version 65537 has breaking number 1, newer than this AvPx reads (0): it would be drawn wrong here", "AVPXRIDE breaking number 1, layout 1: left out");

		// CUT SHORT: shorter than its version 1, a record is left out; shorter than a newer field, that field reads its stock value
		std::vector<char> water3Cut = water3(3, 300, 0);

		water3Cut.resize(170);
		Says(WaterWhy(water3Cut, 0, &w), "", "CUT SHORT: AVPXWATR version 3 cut to 170 bytes: kept");
		Check(w.spread == 150 && w.square == 500 && w.fade == 100 && w.swell == 100 && w.height == 100 && w.held.empty(),
		      "its spread read (wholly inside), ripple_fade cut in two and the rest missing: stock's");

		std::vector<char> rideShort = RainBody(1, 9, Field("track", 64));

		rideShort.pop_back();
		Says(RideWhy(rideShort), "it is 71 bytes, shorter than the 72 every version has", "AVPXRIDE 71 bytes: left out");

		// TOO LONG: a size past AVPXDATA ends the walk, one line (THE WALK, above); a size inside it, however long, is read for what this AvPx knows
		std::vector<char> waterLong = goodWater;

		waterLong.resize(goodWater.size() + 65536, 'N');
		Says(WaterWhy(waterLong, 0, &w), "", "TOO LONG: AVPXWATR version 1 with 64 KB after its fields: kept");
		Check(w.square == 500 && w.spread == 100 && w.height == 100 && w.held.empty(), "a version 1's stock numbers, the 64 KB skipped");

		std::vector<char> const past = Chunk("AVPXWATR", water3(3, 300, 0), 4000);
		std::vector<AvPxRules::Found> const f = AvPxRules::Walk(past.data(), (int)past.size());

		Check(f.size() == 1 && f[0].kind == 0 && f[0].why == "the record at byte 0 gives a size that can't be real",
		      "AVPXWATR stating 4000 bytes with 224 there: one line, and the walk ends");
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

	// ONE RECORD PER KIND (AvP #401): a record of a kind the walk unpacks (AVPXRAIN, AVPXWATR, AVPXFALL, AVPXRIDE) whose version has breaking number 1
	// and layout 1 holds that kind's items: the walk gives each one as if it were its own record, its body byte for byte, so today's readers judge
	// it. Every way its bytes can lie leaves out what can't be trusted, in words
	{
		int const packed = (1 << 16) | 1;
		std::vector<char> const rainA = RainBodyV2(12, Field("ROOM12", 64), 244);
		std::vector<char> const rainB = RainBodyV3(31, Field("ROOM31", 64), 100000, 135, 30);
		std::vector<char> const record = Chunk("AVPXRAIN", PackedByHand(packed, 2, { AsIs(rainA), AsIs(rainB) }));
		std::vector<AvPxRules::Found> f = AvPxRules::Walk(record.data(), (int)record.size());

		Check(f.size() == 2 && f[0].kind == 'R' && f[1].kind == 'R' && f[0].record == 1 && f[1].record == 1 && f[0].item == 1 && f[1].item == 2,
		      "a packed AVPXRAIN of two rooms: two rain items, both of record 1, items 1 and 2");
		Check(f.size() == 2 && f[0].version == 2 && f[1].version == 3 && f[0].bytes == (int)rainA.size() && f[1].bytes == (int)rainB.size() &&
		      !memcmp(f[0].body, rainA.data(), rainA.size()) && !memcmp(f[1].body, rainB.data(), rainB.size()),
		      "each item is its own body byte for byte, with its own version: version 2 and version 3 together, as a level mixes them");
		Check(f.size() == 2 && RainWhy(std::vector<char>(f[1].body, f[1].body + f[1].bytes)).empty(), "and today's rain reader takes the item as it is");

		// the other three kinds unpack the same way, and a level's records of every kind together keep their own order
		std::vector<char> const water = WaterBody(1, 0, 0, 1000, 1000, 0, 1, 0, Field("water", 128));
		std::vector<char> const fall = FallBody({ 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, Field("fall", 128));
		std::vector<char> const ride = RainBody(1, 7, Field("TRACK7", 64));
		std::vector<char> const kinds = Join({ Chunk("AVPXWATR", PackedByHand(packed, 1, { AsIs(water) })), Chunk("AVPXFALL", PackedByHand(packed, 1, { AsIs(fall) })),
		                                        Chunk("AVPXRIDE", PackedByHand(packed, 1, { AsIs(ride) })), record });

		f = AvPxRules::Walk(kinds.data(), (int)kinds.size());
		Check(f.size() == 5 && f[0].kind == 'W' && f[1].kind == 'F' && f[2].kind == 'C' && f[3].kind == 'R' && f[4].kind == 'R' && f[3].record == 4 &&
		      f[0].bytes == (int)water.size() && !memcmp(f[0].body, water.data(), water.size()) && f[1].bytes == (int)fall.size() && f[2].bytes == (int)ride.size(),
		      "packed water, a packed fall, a packed ride and the packed rain, in the file's order, each item its own body");

		// the level's water sources and drains (AVPXTAPS, added 2026-12-27 for the AvP port), born packed: each tap an item, its body byte for byte
		std::vector<char> const tapA = TapBody(11), tapB = TapBody(12);
		std::vector<char> const taps = Chunk("AVPXTAPS", PackedByHand(packed, 2, { AsIs(tapA), AsIs(tapB) }));

		f = AvPxRules::Walk(taps.data(), (int)taps.size());
		Check(f.size() == 2 && f[0].kind == 'A' && f[1].kind == 'A' && f[0].record == 1 && f[1].record == 1 && f[0].item == 1 && f[1].item == 2 &&
		      f[0].bytes == (int)tapA.size() && !memcmp(f[0].body, tapA.data(), tapA.size()) && f[1].bytes == (int)tapB.size() && !memcmp(f[1].body, tapB.data(), tapB.size()),
		      "a packed AVPXTAPS of two taps: two tap items of record 1, items 1 and 2, each its own body byte for byte");

		// a packed record with no item count: left out, in words
		std::vector<char> noCount;

		AddInt(&noCount, packed);
		std::vector<char> const bare = Chunk("AVPXRAIN", noCount);

		f = AvPxRules::Walk(bare.data(), (int)bare.size());
		Says(f.size() == 1 && f[0].kind == 0 ? f[0].why : "(not left out)", "its item count is missing", "a packed record with no item count is left out");

		// an item count that can't be real: below 0, or past the most a record holds
		for (int count : { -1, 4097, 2000000000 })
		{
			std::vector<char> const lying = Chunk("AVPXRAIN", PackedByHand(packed, count, { AsIs(rainA) }));

			f = AvPxRules::Walk(lying.data(), (int)lying.size());
			Says(f.size() == 1 && f[0].kind == 0 ? f[0].why : "(not left out)", "its item count " + std::to_string(count) + " is not from 0 to 4096",
			     "an item count of " + std::to_string(count) + ": the record is left out");
		}

		// an item that runs past the record: the items before it are kept, nothing after it can be found
		std::vector<char> const tooLong = Chunk("AVPXRAIN", PackedByHand(packed, 2, { AsIs(rainA), HandItem{ (int)rainB.size() + 1, 1, rainB } }));

		f = AvPxRules::Walk(tooLong.data(), (int)tooLong.size());
		Check(f.size() == 2 && f[0].kind == 'R' && f[1].kind == 0 && f[1].why == "item 2 runs past the record", "an item longer than what is left: the one before is kept, it is left out");

		// fewer items than the count says: the same
		std::vector<char> const fewer = Chunk("AVPXRAIN", PackedByHand(packed, 3, { AsIs(rainA), AsIs(rainB) }));

		f = AvPxRules::Walk(fewer.data(), (int)fewer.size());
		Check(f.size() == 3 && f[0].kind == 'R' && f[1].kind == 'R' && f[2].kind == 0 && f[2].why == "item 3 runs past the record",
		      "a count of 3 over two items: both kept, the third missing");

		// an item too short to hold a version, and an item of a form this AvPx doesn't read: each left out, the walk goes on by its length
		std::vector<char> const odd = Chunk("AVPXRAIN", PackedByHand(packed, 3, { HandItem{ 3, 1, { 1, 0, 0 } }, HandItem{ (int)rainA.size(), 2, rainA }, AsIs(rainB) }));

		f = AvPxRules::Walk(odd.data(), (int)odd.size());
		Check(f.size() == 3 && f[0].kind == 0 && f[0].why == "item 1 has no version" && f[1].kind == 0 && f[1].why == "item 2 is of a form this AvPx doesn't read (2)" &&
		      f[2].kind == 'R' && f[2].item == 3, "a 3-byte item and an item of form 2: both left out, the third read");

		// bytes after the last item that aren't its padding: the items are kept, the rest said
		std::vector<char> tail = PackedByHand(packed, 1, { AsIs(rainA) });

		tail.insert(tail.end(), { 1, 2, 3 });
		std::vector<char> const tailed = Chunk("AVPXRAIN", tail);

		f = AvPxRules::Walk(tailed.data(), (int)tailed.size());
		Check(f.size() == 2 && f[0].kind == 'R' && f[1].kind == 0 && f[1].why == "3 bytes after its last item", "three bytes after the last item: the item kept, they said");

		// a packed item holding a packed record is not unpacked again: today's reader refuses its breaking number
		std::vector<char> const inner = PackedByHand(packed, 1, { AsIs(rainA) });
		std::vector<char> const nested = Chunk("AVPXRAIN", PackedByHand(packed, 1, { AsIs(inner) }));

		f = AvPxRules::Walk(nested.data(), (int)nested.size());
		Check(f.size() == 1 && f[0].kind == 'R' && f[0].version == packed && !RainWhy(std::vector<char>(f[0].body, f[0].body + f[0].bytes)).empty(),
		      "a packed record inside an item: given as it is, and today's rain reader leaves it out");

		// a breaking number 1 on a kind that is never packed (the sun, the star system) is that record's own: given as it is
		std::vector<char> const sun = Chunk("AVPXSUNS", PackedByHand(packed, 0, {}));

		f = AvPxRules::Walk(sun.data(), (int)sun.size());
		Check(f.size() == 1 && f[0].kind == 'S' && f[0].item == 0 && f[0].version == packed, "AVPXSUNS with breaking number 1: not unpacked");

		// a per-item record, as every level before this has them: as before, item 0
		std::vector<char> const old = Chunk("AVPXRAIN", rainB);

		f = AvPxRules::Walk(old.data(), (int)old.size());
		Check(f.size() == 1 && f[0].kind == 'R' && f[0].item == 0 && f[0].body == old.data() + 12 && f[0].bytes == (int)rainB.size(), "a per-item AVPXRAIN: as it always was");

		// a packed record with no items: nothing at all
		std::vector<char> const empty = Chunk("AVPXRAIN", PackedByHand(packed, 0, {}));

		f = AvPxRules::Walk(empty.data(), (int)empty.size());
		Check(f.empty(), "a packed record of 0 items gives nothing");

		// THE PACKER (the editor's, at its next save): what it makes, the walk gives back as the same bodies, in their order, byte for byte
		std::vector<std::vector<char> > const bodies = { rainA, rainB, RainBody(1, 99, Field("OLDROOM", 64)) };
		std::vector<char> made;
		std::string why;

		Check(AvPxRules::PackKind(bodies, &made, &why) && why.empty() && AvPxRules::IntAt(made.data(), 0) == AvPxRules::kPackedVersion && AvPxRules::IntAt(made.data(), 4) == 3,
		      "three rain bodies packed: the packed version and a count of 3");
		std::vector<char> const roundTrip = Chunk("AVPXRAIN", made);

		f = AvPxRules::Walk(roundTrip.data(), (int)roundTrip.size());
		bool same = f.size() == bodies.size();

		for (size_t i = 0; same && i < bodies.size(); i++)
		{
			same = f[i].kind == 'R' && f[i].item == (int)i + 1 && f[i].bytes == (int)bodies[i].size() && !memcmp(f[i].body, bodies[i].data(), bodies[i].size());
		}

		Check(same, "packed and walked: the same three bodies, versions 2, 3 and 1, in their order, byte for byte");
		size_t const unpadded = 8 + 3 * 3 + rainA.size() + rainB.size() + bodies[2].size();

		Check(made.size() == (unpadded + 3) / 4 * 4, "and nothing more than the count, the three prefixes, the bodies and 0 to 3 bytes of padding");

		// PADDING (added 2026-12-08 for the AvP port): every AVPXDATA record is a multiple of 4 bytes (the level editor refuses to write one that
		// isn't), so the packer pads its body with 0 to 3 zero bytes, and the walk takes up to 3 zero bytes after the last item silently
		for (int length = 4; length <= 7; length++)
		{
			std::vector<char> one(length, 0);

			one[0] = 1;   // a version 1
			made.clear();
			Check(AvPxRules::PackKind({ one }, &made, &why) && made.size() % 4 == 0 && made.size() - (8 + 3 + length) <= 3,
			      "an item of " + std::to_string(length) + " bytes: the packed body is a multiple of 4, padded by at most 3 bytes");

			bool zeros = true;

			for (size_t i = 8 + 3 + length; i < made.size(); i++)
			{
				zeros = zeros && made[i] == 0;
			}

			std::vector<char> const padded = Chunk("AVPXRAIN", made);

			f = AvPxRules::Walk(padded.data(), (int)padded.size());
			Check(zeros && f.size() == 1 && f[0].kind == 'R' && f[0].bytes == length, "and its padding is zeros the walk takes without a word");
		}

		for (int pad = 0; pad <= 3; pad++)
		{
			std::vector<char> body = PackedByHand(packed, 1, { AsIs(rainA) });

			body.insert(body.end(), pad, 0);
			std::vector<char> const zeroed = Chunk("AVPXRAIN", body);

			f = AvPxRules::Walk(zeroed.data(), (int)zeroed.size());
			Check(f.size() == 1 && f[0].kind == 'R', std::to_string(pad) + " zero bytes after the last item: padding, no word");

			if (pad > 0)
			{
				body.back() = 5;
				std::vector<char> const marked = Chunk("AVPXRAIN", body);

				f = AvPxRules::Walk(marked.data(), (int)marked.size());
				Check(f.size() == 2 && f[0].kind == 'R' && f[1].kind == 0 && f[1].why == std::to_string(pad) + " bytes after its last item",
				      std::to_string(pad) + " bytes after the last item, one not zero: not padding, said");
			}
		}

		std::vector<char> four = PackedByHand(packed, 1, { AsIs(rainA) });

		four.insert(four.end(), 4, 0);
		std::vector<char> const fourZeros = Chunk("AVPXRAIN", four);

		f = AvPxRules::Walk(fourZeros.data(), (int)fourZeros.size());
		Check(f.size() == 2 && f[1].kind == 0 && f[1].why == "4 bytes after its last item", "4 zero bytes after the last item: more than padding, said");

		// what it refuses: a body with no version, one past 65,535 bytes, more items than a record holds
		made.clear();
		Check(!AvPxRules::PackKind({ rainA, std::vector<char>(3, 0) }, &made, &why) && why == "item 2 is 3 bytes: 4 to 65535" && made.empty(), "a 3-byte body: refused, nothing made");
		Check(!AvPxRules::PackKind({ std::vector<char>(65536, 0) }, &made, &why) && why == "item 1 is 65536 bytes: 4 to 65535" && made.empty(), "a 65,536-byte body: refused");
		Check(!AvPxRules::PackKind(std::vector<std::vector<char> >(4097, rainA), &made, &why) && why == "4097 items: a record holds 4096 at most" && made.empty(),
		      "4,097 items: refused");
		Check(AvPxRules::PackKind({}, &made, &why) && made.size() == 8 && AvPxRules::IntAt(made.data(), 4) == 0, "no items: a record of 0 items (the editor writes none then)");
	}

	// AVPXPRNT, PARENT NONE (added 2026-12-09 for the AvP port, AvP #430): a placed object with NO parent, put once where its link stores it. Its parent
	// index is kParentNone (-1) and its parent name field is 64 zero bytes; its place and turn are its own in the level. A placed sound always has a
	// parent. Each rule at its edge, and the links it may be in
	{
		int const place[3] = { 1000, -200, 3000 };
		float const noTurn[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
		std::vector<char> const zeros(AvPxRules::kParentNameBytes, 0);
		AvPxRules::ParentRecord r;

		// a link with a parent, as before: kept
		Says(ParentWhy(ParentBody(3, "SCREEN", 2, Field("TROLLEY", AvPxRules::kParentNameBytes), place, noTurn)), "", "a link with a parent: kept");

		// parent none: kept, read back as one
		Says(ParentWhy(ParentBody(5, "WPDISC1", AvPxRules::kParentNone, zeros, place, noTurn), {}, &r), "", "parent none, its name field all zeros: kept");
		Check(r.parentIndex == AvPxRules::kParentNone && r.parentName.empty() && r.childIndex == 5 && r.childName == "WPDISC1" &&
		      r.place[0] == 1000 && r.place[1] == -200 && r.place[2] == 3000, "and read back: no parent, its child, its own place");
		Says(AvPxRules::ParentNamed(r), "object #5 \"WPDISC1\" with no parent (put once where its link stores it)", "the log names it so");

		// its parent name field must be all zeros: one byte set anywhere is refused
		std::string const notZeros = "a link with no parent (its parent index -1) has a parent name field of 64 zero bytes";
		std::vector<char> named = Field("TROLLEY", AvPxRules::kParentNameBytes);

		Says(ParentWhy(ParentBody(5, "WPDISC1", AvPxRules::kParentNone, named, place, noTurn)), notZeros, "parent none with a parent name: refused");

		std::vector<char> lastByte = zeros;

		lastByte[AvPxRules::kParentNameBytes - 1] = 1;
		Says(ParentWhy(ParentBody(5, "WPDISC1", AvPxRules::kParentNone, lastByte, place, noTurn)), notZeros, "parent none, its name field's last byte 1: refused");

		// a placed sound always has a parent
		Says(ParentWhy(ParentBody(AvPxRules::kParentChildIsASound, "hum", AvPxRules::kParentNone, zeros, place, noTurn)),
		     "a placed sound always has a parent: a link with no parent is for a placed object", "a placed sound with no parent: refused");

		// no other negative parent index
		Says(ParentWhy(ParentBody(5, "WPDISC1", -2, zeros, place, noTurn)), "its parent's object index -2 is not from 0 to 32767 (or -1, no parent)",
		     "a parent index of -2: refused");

		// its own place within the loader's limit, as any link's
		int const far[3] = { AvPxRules::kParentMostPlace + 1, 0, 0 };
		int const edge[3] = { -AvPxRules::kParentMostPlace, AvPxRules::kParentMostPlace, 0 };

		Says(ParentWhy(ParentBody(5, "WPDISC1", AvPxRules::kParentNone, zeros, edge, noTurn)), "", "parent none at the place's limit: kept");
		Check(ParentWhy(ParentBody(5, "WPDISC1", AvPxRules::kParentNone, zeros, far, noTurn)).find("past 16777216 units") != std::string::npos,
		      "parent none one past the place's limit: refused");

		// a child named by an earlier link (none or not) is kept by the first only
		AvPxRules::ParentRecord first;

		ParentWhy(ParentBody(5, "WPDISC1", AvPxRules::kParentNone, zeros, place, noTurn), {}, &first);
		Check(ParentWhy(ParentBody(5, "WPDISC1", 2, Field("TROLLEY", AvPxRules::kParentNameBytes), place, noTurn), { first }).find("from an earlier link") !=
		      std::string::npos, "a child with no parent named again by a later link: the later one refused");

		// A link whose parent is a child with no parent (it stands still, nothing rides it) is left out; the link with no parent itself is kept
		AvPxRules::ParentRecord carried;

		ParentWhy(ParentBody(6, "SCREEN", 5, Field("WPDISC1", AvPxRules::kParentNameBytes), place, noTurn), {}, &carried);
		std::vector<std::string> const chains = AvPxRules::ParentChainsWhy({ first, carried });

		Check(chains.size() == 2 && chains[0].empty() && !chains[1].empty(), "a link on a child with no parent: left out (it stands still, nothing rides it); the none link kept");
	}

	// CHAINS (asked for on 2026-12-17: "Allow chains"): a carried track object may carry its own riders. A loop, and a chain of more than
	// kParentMostDepth links (ours: a hostile map must not make the game walk without end), are left out, in words, whatever the order of the links
	{
		auto link = [](int child, int parent)
		{
			AvPxRules::ParentRecord r;

			r.childIndex = child;
			r.childName = "O" + std::to_string(child);
			r.parentIndex = parent;
			r.parentName = "O" + std::to_string(parent);
			return r;
		};

		auto kept = [](std::vector<std::string> const &why)
		{
			for (std::string const &one : why)
			{
				if (!one.empty())
				{
					return false;
				}
			}

			return true;
		};

		// a chain of two: a carried track object with a rider of its own
		Check(kept(AvPxRules::ParentChainsWhy({ link(2, 1), link(3, 2) })), "a chain of two links: both kept");
		Check(kept(AvPxRules::ParentChainsWhy({ link(3, 2), link(2, 1) })), "the same, the links in the other order: both kept");

		// a loop of two, of three, and a link hanging off a loop
		std::vector<std::string> const two = AvPxRules::ParentChainsWhy({ link(1, 2), link(2, 1) });

		Check(two.size() == 2 && two[0].find("loop") != std::string::npos && two[1].find("loop") != std::string::npos, "a loop of two links: both left out, in words");

		std::vector<std::string> const three = AvPxRules::ParentChainsWhy({ link(1, 2), link(2, 3), link(3, 1) });

		Check(three.size() == 3 && three[0].find("loop") != std::string::npos && three[1].find("loop") != std::string::npos &&
		      three[2].find("loop") != std::string::npos, "a loop of three links: all left out, in words");

		std::vector<std::string> const hanging = AvPxRules::ParentChainsWhy({ link(1, 2), link(2, 1), link(3, 1) });

		Check(hanging.size() == 3 && !hanging[0].empty() && !hanging[1].empty() && hanging[2].find("loop") != std::string::npos,
		      "a link whose parent's chain runs into a loop: left out too, in words");

		// the depth: kParentMostDepth links in a chain are kept, one more is left out (and so is whatever hangs from it)
		std::vector<AvPxRules::ParentRecord> deep;

		for (int i = 2; i <= AvPxRules::kParentMostDepth + 1; i++)
		{
			deep.push_back(link(i, i - 1));
		}

		Check(deep.size() == (size_t)AvPxRules::kParentMostDepth && kept(AvPxRules::ParentChainsWhy(deep)), "a chain of the most links: all kept");

		deep.push_back(link(AvPxRules::kParentMostDepth + 2, AvPxRules::kParentMostDepth + 1));
		deep.push_back(link(100, AvPxRules::kParentMostDepth + 2));

		std::vector<std::string> const tooDeep = AvPxRules::ParentChainsWhy(deep);

		Check(tooDeep.size() == deep.size() && tooDeep[tooDeep.size() - 2].find("more than") != std::string::npos &&
		      !tooDeep[tooDeep.size() - 1].empty() && kept(std::vector<std::string>(tooDeep.begin(), tooDeep.end() - 2)),
		      "a chain one link past the most: that link and the one hanging from it left out, in words; the rest kept");
	}

	printf("%d checks, %d failed\n", checks, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
