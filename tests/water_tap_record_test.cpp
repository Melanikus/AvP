// The test for a level's own water sources and drains as the level file keeps them (avpx/game/weather-water/water_tap_record.h: one AVPXTAPS item a tap, its
// writer and its hostile reader). Written 2026-12-27 for the AvP port.
// The rows write taps and read them back; then make every field bad in turn, in the writer's hands and in the bytes, and check that each such item is refused
// whole, with words that name the field, and that nothing of it is kept; then fill a level past its caps and give two taps one id; then make taps the flood's
// asks (water_taps.h FromTap) at a level's scale and inside its box, join them to a run's launch words (AllAsked), and lay them on a made map, where a
// level's source gets its falling column as a launch word's does (water_column.h MakeFalls).
//
// Each check prints "ok" or "FAILED"; the last line says "<n> checks, <m> failed", and the test gives back 1 when any failed.

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <string>
#include <vector>

#include "water_tap_record.h"
#include "water_taps.h"   // FromTap and AllAsked: a level's taps as the flood takes them
#include "water_column.h"   // MakeFalls: the falling column of each source laid

using namespace WaterTapRecord;

static int checks = 0, checksFailed = 0;

static void Check(bool ok, std::string const &what)
{
	checks++;
	checksFailed += ok ? 0 : 1;
	printf("  %s  %s\n", ok ? "ok    " : "FAILED", what.c_str());
}

static bool Says(std::string const &why, char const *word)
{
	return !why.empty() && why.find(word) != std::string::npos;
}

// A good source: a round portal 2 m up from a floor at y 0, pouring 25 litres a second, turned a quarter round its own x
static Tap ASource()
{
	Tap tap;

	tap.id = 7;
	tap.kind = kSource;
	tap.shape = kCircle;
	tap.place[0] = 12000;
	tap.place[1] = -2000;
	tap.place[2] = -3500;
	tap.across = 500;
	tap.along = 0;
	tap.turn[0] = 0.70710678f;
	tap.turn[1] = 0.0f;
	tap.turn[2] = 0.0f;
	tap.turn[3] = 0.70710678f;
	tap.flow = 25000;
	tap.onAtStart = 1;
	tap.name = "pipe in the hall";
	return tap;
}

// A good drain: a rectangle 4 m by 2 m, 300 above a floor at y 0, taking 40 litres a second at most, off at the start
static Tap ADrain()
{
	Tap tap;

	tap.id = 8;
	tap.kind = kDrain;
	tap.shape = kRectangle;
	tap.place[0] = -6000;
	tap.place[1] = -300;
	tap.place[2] = 800;
	tap.across = 2000;
	tap.along = 1000;
	tap.flow = 40000;
	tap.onAtStart = 0;
	tap.name = "";
	return tap;
}

static bool Same(Tap const &a, Tap const &b)
{
	bool same = a.id == b.id && a.kind == b.kind && a.shape == b.shape && a.across == b.across && a.along == b.along && a.flow == b.flow
		&& a.onAtStart == b.onAtStart && a.name == b.name;

	for (int i = 0; i < 3; i++)
	{
		same = same && a.place[i] == b.place[i];
	}

	for (int i = 0; i < 4 && a.kind == kSource; i++)
	{
		same = same && fabs((double)a.turn[i] - (double)b.turn[i]) < 1.0e-6;
	}

	return same;
}

static std::vector<unsigned char> Written(Tap const &tap)
{
	std::vector<unsigned char> body((size_t)kBodyBytes, 0xEE);
	std::string why;

	Write(tap, body.data(), &why);
	return body;
}

static void PutFloat(std::vector<unsigned char> *body, int at, float value)
{
	int32_t bits = 0;

	memcpy(&bits, &value, sizeof(bits));
	PutNumber(body->data(), at, bits);
}

static bool IsUnread(Tap const &tap)
{
	return Same(tap, Tap()) && tap.turn[3] == 1.0f && tap.turn[0] == 0.0f;
}

// One item's bytes made bad: read, and expected to be left out whole with words holding `word`
static void RefusedBytes(std::vector<unsigned char> const &body, char const *word, std::string const &what)
{
	Tap tap = ASource();
	std::string why;
	bool const read = Read(body.data(), (int)body.size(), &tap, &why);

	Check(!read && Says(why, word) && IsUnread(tap), "the reader leaves out " + what + " whole, saying \"" + why + "\"");
}

// One tap made bad in the editor's hands: the writer refuses it, names it, and writes nothing but zeros
static void RefusedTap(Tap const &tap, char const *word, std::string const &what)
{
	std::vector<unsigned char> body((size_t)kBodyBytes, 0xEE);
	std::string why;
	bool const written = Write(tap, body.data(), &why);
	bool zeros = true;

	for (unsigned char const b : body)
	{
		zeros = zeros && b == 0;
	}

	Check(!written && Says(why, word) && zeros, "the writer refuses " + what + ", saying \"" + why + "\", and writes only zeros");
}

static void BothRefuse(void (*spoil)(Tap *), int at, int32_t number, char const *word, std::string const &what)
{
	Tap tap = ASource();

	spoil(&tap);
	RefusedTap(tap, word, what);

	std::vector<unsigned char> body = Written(ASource());

	PutNumber(body.data(), at, number);
	RefusedBytes(body, word, what);
}

static void WritingAndReadingBack()
{
	printf("Writing a tap and reading it back\n");

	Tap const source = ASource(), drain = ADrain();
	std::vector<unsigned char> const s = Written(source), d = Written(drain);
	Tap back;
	std::string why;

	Check(Read(s.data(), (int)s.size(), &back, &why) && why.empty() && Same(back, source), "a round source reads back as it was written");
	Check(Read(d.data(), (int)d.size(), &back, &why) && why.empty() && Same(back, drain), "a rectangular drain reads back as it was written");
	Check(kBodyBytes == 92 && (kBodyBytes + 12) % 4 == 0, "the item is 92 bytes, 104 with the heading: a multiple of 4");
	Check(NumberAt(s.data(), 0) == 1 && NumberAt(s.data(), 4) == 7 && NumberAt(s.data(), 8) == kSource && NumberAt(s.data(), 12) == kCircle,
		"the bytes are where the layout says: version 1, id, kind, shape");
	Check(NumberAt(s.data(), 16) == 12000 && NumberAt(s.data(), 20) == -2000 && NumberAt(s.data(), 24) == -3500 && NumberAt(s.data(), 28) == 500
		&& NumberAt(s.data(), 32) == 0 && NumberAt(s.data(), 52) == 25000 && NumberAt(s.data(), 56) == 1, "x, y, z, across, along, flow and on at the start are where the layout says");
	Check(memcmp(s.data() + 60, "pipe in the hall", 16) == 0 && s[76] == 0 && s[91] == 0, "the name is at 60, then a NUL, then zeros");

	Tap turned = ADrain();

	turned.turn[0] = 0.5f;
	turned.turn[3] = 0.5f;

	std::vector<unsigned char> const t = Written(turned);

	Check(NumberAt(t.data(), 36) == 0 && NumberAt(t.data(), 40) == 0 && NumberAt(t.data(), 44) == 0 && NumberAt(t.data(), 48) == 0,
		"a drain's turn is written as four 0, whatever the editor held");
	Check(Read(t.data(), (int)t.size(), &back, &why) && back.turn[0] == 0.0f && back.turn[3] == 1.0f, "and read as unturned");

	Tap rect = ASource();

	rect.shape = kRectangle;
	rect.across = 50;
	rect.along = 100000;
	rect.name = std::string(31, 'a');

	std::vector<unsigned char> const r = Written(rect);

	Check(Read(r.data(), (int)r.size(), &back, &why) && Same(back, rect), "a rectangle at the least and the most sizes, with a 31-letter name, reads back");

	Tap edge = ADrain();

	edge.id = 2147483647;
	edge.place[0] = kFarthest;
	edge.place[1] = -kFarthest;
	edge.shape = kCircle;
	edge.along = 0;
	edge.flow = kMostFlow;

	std::vector<unsigned char> const e = Written(edge);

	Check(Read(e.data(), (int)e.size(), &back, &why) && Same(back, edge), "the largest id, the farthest places and the most flow read back");

	Tap none = ASource();

	none.flow = 0;

	std::vector<unsigned char> const n = Written(none);

	Check(Read(n.data(), (int)n.size(), &back, &why) && back.flow == 0, "a flow of 0 is a tap that pours nothing, and is kept");

	// a turn a tool saved a rounding step off 1 long: kept as it is stored, and made 1 long where it is used
	std::vector<unsigned char> o = Written(ASource());
	double q[4] = { 0.0, 0.0, 0.0, 0.0 };

	PutFloat(&o, kTurnAt + 0, 0.0f);
	PutFloat(&o, kTurnAt + 12, 1.009f);
	Check(Read(o.data(), (int)o.size(), &back, &why) && back.turn[3] == 1.009f && back.turn[0] == 0.0f, "a turn 1.009 long is kept as it is stored");
	TurnOneLong(back, q);
	Check(fabs(q[3] - 1.0) < 1.0e-9 && q[0] == 0.0 && q[1] == 0.0 && q[2] == 0.0, "and TurnOneLong makes it 1 long");
	TurnOneLong(ADrain(), q);
	Check(q[0] == 0.0 && q[1] == 0.0 && q[2] == 0.0 && q[3] == 1.0, "a drain's turn, used, is unturned");

	// READ, THEN WRITTEN BACK, CHANGES NO BYTE: the editor writes back what it did not touch
	{
		std::vector<std::vector<unsigned char> > const items = { s, d, o, r, e, n };
		bool same = true;

		for (std::vector<unsigned char> const &item : items)
		{
			std::vector<unsigned char> again((size_t)kBodyBytes, 0xEE);

			same = same && Read(item.data(), (int)item.size(), &back, &why) && Write(back, again.data(), &why) && again == item;
		}

		Check(same, "six taps read and written back are the same bytes, a turn 1.009 long among them");
	}

	// a drain's turn of -0: the writer never writes it, and written back it would change a byte
	std::vector<unsigned char> z = Written(ADrain());

	PutNumber(z.data(), kTurnAt + 8, (int32_t)0x80000000u);
	RefusedBytes(z, "drain", "a drain whose turn's z is -0");

	// A NEWER LAYOUT: read for the fields this game knows, the rest skipped by the item's size
	std::vector<unsigned char> newer = Written(ASource());

	PutNumber(newer.data(), 0, 2);
	newer.insert(newer.end(), 8, 0x5A);
	Check(Read(newer.data(), (int)newer.size(), &back, &why) && Same(back, ASource()), "a layout 2 item of 100 bytes is read for layout 1's fields");
}

static void SpoilId0(Tap *t) { t->id = 0; }
static void SpoilIdBelow(Tap *t) { t->id = -5; }
static void SpoilKind0(Tap *t) { t->kind = 0; }
static void SpoilKind3(Tap *t) { t->kind = 3; }
static void SpoilShape0(Tap *t) { t->shape = 0; }
static void SpoilShape3(Tap *t) { t->shape = 3; }
static void SpoilX(Tap *t) { t->place[0] = kFarthest + 1; }
static void SpoilY(Tap *t) { t->place[1] = -kFarthest - 1; }
static void SpoilZ(Tap *t) { t->place[2] = 2147483647; }
static void SpoilAcrossSmall(Tap *t) { t->across = kLeastSize - 1; }
static void SpoilAcrossLarge(Tap *t) { t->across = kMostSize + 1; }
static void SpoilCircleAlong(Tap *t) { t->along = 1; }
static void SpoilFlowBelow(Tap *t) { t->flow = -1; }
static void SpoilFlowPast(Tap *t) { t->flow = kMostFlow + 1; }
static void SpoilOn2(Tap *t) { t->onAtStart = 2; }
static void SpoilOnBelow(Tap *t) { t->onAtStart = -1; }

static void EveryFieldBad()
{
	printf("Every field made bad in turn, by the editor and in the bytes\n");

	BothRefuse(SpoilId0, kIdAt, 0, "id", "an id of 0");
	BothRefuse(SpoilIdBelow, kIdAt, -5, "id", "an id below 0");
	BothRefuse(SpoilKind0, kKindAt, 0, "kind", "a kind of 0");
	BothRefuse(SpoilKind3, kKindAt, 3, "kind", "a kind of 3");
	BothRefuse(SpoilShape0, kShapeAt, 0, "shape", "a shape of 0");
	BothRefuse(SpoilShape3, kShapeAt, 3, "shape", "a shape of 3");
	BothRefuse(SpoilX, kPlaceAt, kFarthest + 1, "x", "an x past the farthest place");
	BothRefuse(SpoilY, kPlaceAt + 4, -kFarthest - 1, "y", "a y past the farthest place");
	BothRefuse(SpoilZ, kPlaceAt + 8, 2147483647, "z", "a z of the largest number");
	BothRefuse(SpoilAcrossSmall, kAcrossAt, kLeastSize - 1, "radius", "a radius under 50");
	BothRefuse(SpoilAcrossLarge, kAcrossAt, kMostSize + 1, "radius", "a radius past 100000");
	BothRefuse(SpoilCircleAlong, kAlongAt, 1, "circle", "a circle with a half length");
	BothRefuse(SpoilFlowBelow, kFlowAt, -1, "flow", "a flow below 0");
	BothRefuse(SpoilFlowPast, kFlowAt, kMostFlow + 1, "flow", "a flow past 100,000 litres a second");
	BothRefuse(SpoilOn2, kOnAt, 2, "start", "an on-at-the-start of 2");
	BothRefuse(SpoilOnBelow, kOnAt, -1, "start", "an on-at-the-start below 0");

	// a rectangle's sizes
	{
		Tap tap = ADrain();

		tap.across = 49;
		RefusedTap(tap, "half width", "a rectangle's half width under 50");
		tap = ADrain();
		tap.along = 0;
		RefusedTap(tap, "half length", "a rectangle with no half length");
		tap = ADrain();
		tap.along = kMostSize + 1;
		RefusedTap(tap, "half length", "a rectangle's half length past 100000");

		std::vector<unsigned char> body = Written(ADrain());

		PutNumber(body.data(), kAlongAt, 0);
		RefusedBytes(body, "half length", "a rectangle with no half length");
		body = Written(ADrain());
		PutNumber(body.data(), kAcrossAt, -2000);
		RefusedBytes(body, "half width", "a rectangle's half width below 0");
	}

	// a source's turn: each part a number, from -2 to 2, and the four a turn
	{
		char const parts[] = "xyzw";

		for (int i = 0; i < 4; i++)
		{
			std::vector<unsigned char> body = Written(ASource());

			PutNumber(body.data(), kTurnAt + 4 * i, (int32_t)0x7FC00000);   // a quiet none
			RefusedBytes(body, "turn", std::string("a turn whose ") + parts[i] + " is no number");
			body = Written(ASource());
			PutNumber(body.data(), kTurnAt + 4 * i, (int32_t)0xFF800000u);  // minus endless
			RefusedBytes(body, "turn", std::string("a turn whose ") + parts[i] + " is minus endless");
			body = Written(ASource());
			PutFloat(&body, kTurnAt + 4 * i, 2.5f);
			RefusedBytes(body, "turn", std::string("a turn whose ") + parts[i] + " is 2.5");

			Tap tap = ASource();

			tap.turn[i] = NotANumberFloat();
			RefusedTap(tap, "turn", std::string("a turn whose ") + parts[i] + " is no number");
		}

		std::vector<unsigned char> body = Written(ASource());

		for (int i = 0; i < 4; i++)
		{
			PutFloat(&body, kTurnAt + 4 * i, 0.0f);
		}

		RefusedBytes(body, "turn", "a source's turn of four 0");
		body = Written(ASource());
		PutFloat(&body, kTurnAt + 0, 0.0f);
		PutFloat(&body, kTurnAt + 12, 1.03f);
		RefusedBytes(body, "turn", "a turn 1.03 long (its squares 1.061)");

		Tap tap = ASource();

		tap.turn[0] = 0.5f;
		tap.turn[3] = 0.5f;
		RefusedTap(tap, "turn", "a turn 0.71 long");
	}

	// a drain's turn is four 0
	for (int i = 0; i < 4; i++)
	{
		std::vector<unsigned char> body = Written(ADrain());

		PutFloat(&body, kTurnAt + 4 * i, 1.0f);
		RefusedBytes(body, "drain", std::string("a drain whose turn's ") + "xyzw"[i] + " is 1");
	}

	// the name: plain letters, a NUL, then only zeros
	{
		std::vector<unsigned char> body = Written(ASource());

		body[kNameAt + 3] = 0x7F;
		RefusedBytes(body, "name", "a name with a byte that is not a plain letter (127)");
		body = Written(ASource());
		body[kNameAt + 0] = 0x09;
		RefusedBytes(body, "name", "a name with a tab");
		body = Written(ASource());
		body[kNameAt + 30] = 'x';
		RefusedBytes(body, "name", "a name with a letter after its NUL");

		for (int i = 0; i < kNameBytes; i++)
		{
			body[kNameAt + i] = 'n';
		}

		RefusedBytes(body, "name", "a name of 32 letters with no NUL");

		Tap tap = ASource();

		tap.name = std::string(32, 'n');
		RefusedTap(tap, "name", "a name of 32 letters");
		tap.name = "caf\xe9";
		RefusedTap(tap, "name", "a name with a letter past plain ASCII");
		tap.name = std::string("a\0b", 3);
		RefusedTap(tap, "name", "a name holding a NUL");
	}
}

static void TheItemItself()
{
	printf("The item's own size and version\n");

	std::vector<unsigned char> const good = Written(ASource());
	Tap tap = ASource();
	std::string why;

	Check(!Read(nullptr, kBodyBytes, &tap, &why) && Says(why, "short") && IsUnread(tap), "no bytes at all are left out");
	Check(!Read(good.data(), 3, &tap, &why) && Says(why, "version") && IsUnread(tap), "3 bytes, no room for a version, are left out");
	bool shortOut = true;

	for (int bytes = 4; bytes < kBodyBytes; bytes++)
	{
		std::vector<unsigned char> const cut(good.begin(), good.begin() + bytes);

		tap = ASource();
		shortOut = shortOut && !Read(cut.data(), (int)cut.size(), &tap, &why) && Says(why, "shorter than layout 1's 92") && IsUnread(tap);
	}

	Check(shortOut, "every size from 4 to 91 bytes of layout 1 is left out, before any field is read");

	std::vector<unsigned char> newerCut = good;

	PutNumber(newerCut.data(), 0, 2);
	newerCut.resize(88);
	RefusedBytes(newerCut, "92", "a layout 2 item of 88 bytes");

	std::vector<unsigned char> body = good;

	PutNumber(body.data(), 0, 0);
	RefusedBytes(body, "layout", "a layout of 0");
	body = good;
	PutNumber(body.data(), 0, (1 << 16) | 1);
	RefusedBytes(body, "breaking", "a breaking number of 1");
	body = good;
	PutNumber(body.data(), 0, -1);
	RefusedBytes(body, "breaking", "a version of -1 (breaking number 65535)");
	body = good;
	body.insert(body.end(), 4, 0);
	RefusedBytes(body, "92", "a layout 1 item of 96 bytes");
	body = good;
	PutNumber(body.data(), 0, 2);
	body.insert(body.end(), 2, 0);
	RefusedBytes(body, "multiple of 4", "a layout 2 item of 94 bytes");
}

static void TheLevelsList()
{
	printf("The level's list: its caps and one id a tap\n");

	Level level;
	std::string why;
	bool all = true;

	for (int i = 0; i < kMostSources; i++)
	{
		Tap tap = ASource();

		tap.id = 100 + i;

		std::vector<unsigned char> const body = Written(tap);

		all = all && Take(&level, body.data(), (int)body.size(), &why);
	}

	for (int i = 0; i < kMostDrains; i++)
	{
		Tap tap = ADrain();

		tap.id = 1000 + i;

		std::vector<unsigned char> const body = Written(tap);

		all = all && Take(&level, body.data(), (int)body.size(), &why);
	}

	Check(all && level.sources == 64 && level.drains == 64 && level.taps.size() == 128u && level.leftOut == 0, "64 sources and 64 drains are taken");

	Tap more = ASource();

	more.id = 5000;

	std::vector<unsigned char> body = Written(more);

	Check(!Take(&level, body.data(), (int)body.size(), &why) && Says(why, "64 water sources") && level.sources == 64 && level.leftOut == 1,
		"a 65th source is left out, counted, saying \"" + why + "\"");

	more = ADrain();
	more.id = 5001;
	body = Written(more);
	Check(!Take(&level, body.data(), (int)body.size(), &why) && Says(why, "64 water drains") && level.drains == 64 && level.leftOut == 2,
		"a 65th drain is left out, counted, saying \"" + why + "\"");

	Level two;
	Tap first = ASource(), second = ADrain();

	second.id = first.id;

	std::vector<unsigned char> const a = Written(first), b = Written(second);

	Check(Take(&two, a.data(), (int)a.size(), &why), "a first tap with id 7 is taken");
	Check(Says(WhyNotIn(two, second), "id 7") && WhyNotIn(two, ADrain()).empty(), "the editor's own question (WhyNotIn) refuses a second id 7 and lets id 8 join");
	Check(Says(WhyNotIn(level, more), "64 water drains") && Says(WhyNotIn(level, ASource()), "64 water sources"), "and refuses a 65th source or drain in the reader's words");
	Check(!Take(&two, b.data(), (int)b.size(), &why) && Says(why, "id 7") && two.taps.size() == 1u && two.drains == 0 && two.leftOut == 1,
		"a second tap with id 7 is left out, counted, saying \"" + why + "\"");

	std::vector<unsigned char> bad = Written(ASource());

	PutNumber(bad.data(), kKindAt, 9);
	Check(!Take(&two, bad.data(), (int)bad.size(), &why) && Says(why, "kind") && two.sources == 1 && two.leftOut == 2, "a bad item is left out, counted, and not added");
}

static bool Near(double a, double b)
{
	return a >= b - 1.0e-6 && a <= b + 1.0e-6;
}

static void AsTheFloodTakesThem()
{
	printf("A level's taps as the flood takes them (water_taps.h FromTap, AllAsked)\n");

	double const least[3] = { -20000.0, -10000.0, -20000.0 }, most[3] = { 20000.0, 4000.0, 20000.0 };
	AvPxWaterTaps::Ask ask, untouched;
	std::string why;
	Tap const source = ASource();

	untouched.x = 123.0;
	Check(AvPxWaterTaps::FromTap(source, 1.0, least, most, &ask, &why) && why.empty() && ask.kind == AvPxWaterTaps::kSource && ask.id == 7 && Near(ask.x, 12000.0)
		&& Near(ask.y, -2000.0) && Near(ask.z, -3500.0) && Near(ask.litres, 25.0) && ask.shape == AvPxWaterTaps::kRound && Near(ask.radius, 500.0),
		"a round source at a scale of 1: its place, 25 litres a second, a radius of 500");
	Check(Near(ask.turn[0], 0.70710678) && Near(ask.turn[3], 0.70710678) && ask.turn[1] == 0.0 && ask.turn[2] == 0.0, "and its turn, 1 long");
	Check(AvPxWaterTaps::FromTap(source, 0.8, least, most, &ask, &why) && Near(ask.x, 9600.0) && Near(ask.y, -1600.0) && Near(ask.z, -2800.0) && Near(ask.radius, 400.0)
		&& Near(ask.litres, 25.0), "at a scale of 0.8 its place and radius are 0.8 of the file's, its flow the same");

	Check(AvPxWaterTaps::FromTap(ADrain(), 1.0, least, most, &ask, &why) && ask.kind == AvPxWaterTaps::kDrain && ask.shape == AvPxWaterTaps::kFourSided && Near(ask.halfX, 2000.0)
		&& Near(ask.halfZ, 1000.0) && ask.radius == 0.0 && Near(ask.litres, 40.0) && ask.turn[3] == 1.0 && ask.turn[0] == 0.0, "a rectangular drain: its half sizes, unturned, 40 litres a second at most");

	Tap outside = ASource();

	outside.place[0] = 20001;
	ask = untouched;
	Check(!AvPxWaterTaps::FromTap(outside, 1.0, least, most, &ask, &why) && Says(why, "outside the level's box") && ask.x == 123.0, "a source past the level's box is left out, saying \"" + why + "\"");

	outside = ASource();
	outside.place[1] = 4001;
	Check(!AvPxWaterTaps::FromTap(outside, 1.0, least, most, &ask, &why) && Says(why, "its y"), "a source under the level's lowest floor is left out, saying \"" + why + "\"");

	Tap far = ASource();
	double const wide[3] = { -2.0e7, -2.0e7, -2.0e7 }, wider[3] = { 2.0e7, 2.0e7, 2.0e7 };

	far.place[0] = kFarthest;
	Check(!AvPxWaterTaps::FromTap(far, 16.0, wide, wider, &ask, &why) && Says(why, "10 km"), "a place past 10 km at a scale of 16 is left out, saying \"" + why + "\"");
	Check(!AvPxWaterTaps::FromTap(source, 1.0 / 16.0, least, most, &ask, &why) && Says(why, "radius at the level's scale"), "a radius of 500 at a scale of 1/16 (31 mm) is left out, saying \"" + why + "\"");

	Tap smallRect = ADrain();

	smallRect.along = 600;
	Check(!AvPxWaterTaps::FromTap(smallRect, 0.08, least, most, &ask, &why) && Says(why, "size at the level's scale"), "a rectangle 48 mm long at a scale of 0.08 is left out, saying \"" + why + "\"");

	bool scales = true;

	for (double const scale : { 0.0, -1.0, 17.0, (double)NotANumberFloat() })
	{
		scales = scales && !AvPxWaterTaps::FromTap(source, scale, least, most, &ask, &why) && Says(why, "scale");
	}

	Check(scales, "a scale of 0, -1, 17 or no number leaves every tap out");

	double const noBox[3] = { (double)NotANumberFloat(), -10000.0, -20000.0 };

	Check(!AvPxWaterTaps::FromTap(source, 1.0, noBox, most, &ask, &why) && Says(why, "box"), "a box with no number in it holds no tap");

	Tap broken = ASource();

	broken.id = 0;
	Check(!AvPxWaterTaps::FromTap(broken, 1.0, least, most, &ask, &why) && Says(why, "id"), "a tap that breaks a rule of its record is no ask either");

	// the launch words' asks first, then the level's own
	AvPxWaterTaps::Asked().clear();
	AvPxWaterTaps::LevelAsked().clear();

	AvPxWaterTaps::Ask word, level;

	word.x = 1.0;
	level.x = 2.0;
	AvPxWaterTaps::Asked().push_back(word);
	AvPxWaterTaps::LevelAsked().push_back(level);
	AvPxWaterTaps::LevelAsked().push_back(level);

	std::vector<AvPxWaterTaps::Ask> const all = AvPxWaterTaps::AllAsked();

	Check(all.size() == 3u && all[0].x == 1.0 && all[1].x == 2.0 && all[2].x == 2.0, "every tap laid: the launch word's first, then the level's two");
	AvPxWaterTaps::Asked().clear();
	AvPxWaterTaps::LevelAsked().clear();

	// LAID AND FALLING: a map of 8 x 8 cells of 1 m from (0, 0), one sheet, every cell a ground at y 0; a launch word's drain, then a level's round source 2 m
	// above the floor at (3500, 3500). The source gets its cells and its foot, and its column, as a launch word's source does
	{
		int const side = 8;
		std::vector<std::vector<float> > sheets(1u, std::vector<float>((size_t)side * side * 4u, 0.0f));

		for (size_t c = 0; c < (size_t)side * side; c++)
		{
			sheets[0][c * 4u + 0u] = 1.0f;      // a ground
			sheets[0][c * 4u + 1u] = 1.0f;      // under the sky
			sheets[0][c * 4u + 2u] = 300.0f;    // holds 300 mm
			sheets[0][c * 4u + 3u] = 0.0f;      // at y 0
		}

		double const levelLeast[3] = { 0.0, -5000.0, 0.0 }, levelMost[3] = { 8000.0, 0.0, 8000.0 };
		Tap round = ASource();

		round.place[0] = 3500;
		round.place[1] = -2000;
		round.place[2] = 3500;
		round.turn[0] = 0.0f;
		round.turn[3] = 1.0f;

		AvPxWaterTaps::Ask fromRecord, word;
		std::vector<std::vector<float> > taps;
		std::vector<AvPxWaterTaps::Laid> laid;
		std::vector<AvPxWaterColumn::Fall> falls;

		word.kind = AvPxWaterTaps::kDrain;
		word.x = 6500.0;
		word.y = 0.0;
		word.z = 6500.0;
		word.litres = 10.0;
		word.radius = 1000.0;
		AvPxWaterTaps::Asked().push_back(word);

		bool const made = AvPxWaterTaps::FromTap(round, 1.0, levelLeast, levelMost, &fromRecord, &why);

		if (made)
		{
			AvPxWaterTaps::LevelAsked().push_back(fromRecord);
		}

		std::vector<AvPxWaterTaps::Ask> const both = AvPxWaterTaps::AllAsked();
		bool const layed = made && AvPxWaterTaps::Lay(side, side, 0.0, 0.0, 1000.0, sheets, both, &taps, &laid);

		Check(layed && laid.size() == 2u && laid[1].cells >= 1 && laid[1].hasFoot && laid[1].footY == 0.0 && laid[0].cells >= 1,
			"the level's source is laid on its cells with its foot at y 0, beside the launch word's drain");
		AvPxWaterColumn::MakeFalls(both, laid, &falls);
		Check(falls.size() == 1u && falls[0].x == 3500.0 && falls[0].y == -2000.0 && falls[0].footY == 0.0 && falls[0].litres == 25.0,
			"and it falls as a column, from its mouth at y -2000 to its floor, 25 litres a second (the drain has none)");
		AvPxWaterTaps::Asked().clear();
		AvPxWaterTaps::LevelAsked().clear();
	}
}

int main()
{
	WritingAndReadingBack();
	EveryFieldBad();
	TheItemItself();
	TheLevelsList();
	AsTheFloodTakesThem();

	printf("%d checks, %d failed\n", checks, checksFailed);
	return checksFailed ? 1 : 0;
}
