#include "Cistern.h"
#include "Customs.h"
#include "Elements.h"
#include "Goods.h"
#include "Story.h"
#include "Tongue.h"
#include "Yards.h"
#include <algorithm>
#include <cmath>

namespace nefes
{
constexpr int Channel = 12;                // so far a channel goes at most
constexpr int Foot = 40;                   // tiles of slope that make a place worth it without a stream
constexpr float Runs = 16;                 // loads a day through a channel of one tile; one of eight brings what 24 people drink
constexpr float Drip = .014f;              // loads a tile brings in an hour of heavy rain
constexpr float RainADay = 3.2f;           // hours of heavy rain, the mean of the year
constexpr float SnowAnHour = .022f;        // metres of snow in an hour of heavy snowfall (Elements.cpp, snowField)
constexpr float Frost = .5f;               // colder than this a shallow channel stands still, long before the stream does

bool Feed::enough() const { return stream() || int(above.size()) >= Foot; }
float Feed::days(float room) const { return room / (stream() ? Runs / std::max(2.f, way) : Drip * RainADay * float(std::max(size_t(1), above.size()))); }

bool isCistern(const Town& t, const BuildingDef& d) { return t.winter && d.hands == 0 && d.room > 10 && d.stores.size() == 1 && d.stores[0] == t.defs->good("su"); }
Feed feedOf(const Town& t, const BuildingDef& d, int x, int y, int turn)
{
	const Land& l = t.land;
	const int w = Town::width(d, turn), e = Town::depth(d, turn);
	auto off = [](int a, int from, int wide) { return a < from ? from - a : a >= from + wide ? a - from - wide + 1 : 0; };
	const float floor = l.heightAt(float(x) + float(w) / 2, float(y) + float(e) / 2);
	Feed f;
	for (int b = y - Channel; b < y + e + Channel; ++b)
		for (int a = x - Channel; a < x + w + Channel; ++a)
			if (l.fresh(a, b))
				if (const float way = float(std::hypot(off(a, x, w), off(b, y, e))) + 2 * std::max(0.f, floor - std::max(0.f, l.heightAt(float(a) + .5f, float(b) + .5f))); way <= Channel && way < f.way) f.way = way, f.from = int(Land::at(a, b));
	// Whose rain comes past here: from each tile around, down the hill. What another cistern has caught doesn't come any further.
	constexpr int Around = 15;
	auto caught = [&](int at) { const Building* o = t.building(t.taken[size_t(at)]); return o && o->done && (o->x != x || o->y != y) && isCistern(t, t.def(*o)); };
	for (int b = std::max(0, y - Around); b < std::min(MapSize, y + e + Around); ++b)
		for (int a = std::max(0, x - Around); a < std::min(MapSize, x + w + Around); ++a)
		{
			int at = int(Land::at(a, b));
			for (int k = 0; k < 2 * Around && at >= 0 && !caught(at); ++k, at = l.lie.down[size_t(at)]) if (!off(at % MapSize, x, w) && !off(at / MapSize, y, e)) { f.above.push_back(int(Land::at(a, b))); break; }
		}
	return f;
}
/** Loads that come in this hour. The channel freezes long before the stream does; snow stays where it is until it thaws. */
static void brings(const Town& t, const BuildingDef& d, const Feed& f, float& stream, float& sky)
{
	const Weather w = t.weather();
	const float melts = thawing(w);
	stream = f.stream() && w.cold <= Frost ? float(d.room) / f.days(float(d.room)) / 24 : 0; sky = 0;
	for (int i : f.above) sky += Drip * ((w.cold <= Frost ? w.rain : 0) + std::min(t.fields.snow[size_t(i)], melts) / SnowAnHour);
}
void cisternsHour(Town& t)
{
	const int water = t.defs->good("su");
	for (size_t i = 0; i < t.buildings.size(); ++i)
	{
		const Building& b = t.buildings[i];
		const BuildingDef& d = t.def(b);
		if (!b.done || !isCistern(t, d)) continue;
		const Feed f = feedOf(t, d, b.x, b.y, b.turn);
		float stream, sky;
		brings(t, d, f, stream, sky);
		const float room = std::max(0.f, float(d.room) - lies(t, b.id, water)), n = std::min(room, stream + sky);
		if (n > .001f) put(t, water, n, middleOf(t, b.id), b.id, 1 - (stream > 0 ? foulAt(t, f.from) * stream / (stream + sky) : 0));
	}
}

static std::string lasting(float n) { const int d = std::max(1, int(std::lround(n))); return tr(d == 1 ? "{0} day" : "{0} days", inWords(size_t(d))); }
std::string cisternHint(const Town& t, int def, int x, int y, int turn)
{
	if (def < 0 || !isCistern(t, t.defs->buildings[size_t(def)])) return {};
	const BuildingDef& d = t.defs->buildings[size_t(def)];
	const Feed f = feedOf(t, d, x, y, turn);
	return tr(f.stream() ? "Fills from the stream in {0}." : "Rain and snow only: full in about {0}.", lasting(f.days(float(d.room))));
}
float cisternLevel(const Town& t, const Building& b) { return std::min(1.f, lies(t, b.id, t.defs->good("su")) / float(std::max(1, t.def(b).room))); }
std::vector<std::string> cisternSays(const Town& t, const Building& b)
{
	const BuildingDef& d = t.def(b);
	if (!b.done || !isCistern(t, d)) return {};
	const int water = t.defs->good("su");
	const float n = lies(t, b.id, water);
	const Feed f = feedOf(t, d, b.x, b.y, b.turn);
	float day = 0;
	for (const Person& p : t.people) day += rationOf(t, p, Customs{});
	std::vector<std::string> all;
	all.push_back(n < .5f ? tr("It's empty.") : tr("Water for the whole town for {0}.", lasting(n * portions(t, water) / std::max(1.f, day))));
	all.push_back(f.stream() && t.weather().cold > Frost ? tr("The channel from the stream is frozen. The water in the Cistern stays.") : cisternHint(t, b.def, b.x, b.y, b.turn));
	// Whoever keeps water in the house fetches it from the nearest heap that isn't in another house.
	int drink = 0;
	for (const Person& p : t.people)
		if (const Building* h = t.building(p.home))
		{
			const Spot m = middleOf(t, h->id);
			const Pile* near = nullptr;
			for (const Pile& q : t.piles) if (const Building* in = t.building(q.building); q.good == water && (!in || t.def(*in).beds == 0) && (!near || std::hypot(q.x - m.x, q.y - m.y) < std::hypot(near->x - m.x, near->y - m.y))) near = &q;
			drink += near && near->building == b.id;
		}
	if (n >= .5f) all.push_back(drink == 0 ? tr("Nobody fetches water here yet.") : drink == 1 ? tr("One person fetches water here.") : tr("{0} people fetch their water here.", raised(inWords(size_t(drink)))));
	return all;
}
}
