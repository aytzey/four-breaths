#include "Calling.h"
#include "Because.h"
#include "Elements.h"
#include "Goods.h"
#include "People.h"
#include "Story.h"
#include <algorithm>
#include <cmath>
#include <iterator>

namespace nefes
{
/** The twelve of data/callings.json. One that is new there and unknown here is only a show. */
enum Kind { WarmHands, Kindle, EmberRain, DrawWater, StillWater, SmallSpring, WalkStone, Settle, Slabs, Breeze, Seeds, Whistle, Unknown };
static Kind kindOf(const Town& t, int calling)
{
	static const char* const ids[] = { "sicak_eller", "tutustur", "kor_yagmuru", "su_cek", "durgun_su", "kucuk_pinar", "tas_kaldir", "yerlestir", "adim_tasi", "taze_esinti", "tohum_tasi", "uzak_islik" };
	if (calling < 0) return Unknown;
	return Kind(std::find(std::begin(ids), std::end(ids), t.defs->callings[size_t(calling)].id) - std::begin(ids));
}
constexpr double Second = 1. / 360, Hour = 1. / 24;
constexpr float SpringSize = .8f;                                          // tiles: so that just one tile is water
constexpr size_t MostSprings = 12;
static bool keepers(const Called& c) { return c.person < 0 && c.calling >= 0; }

// ---- strokes

static float between(Spot a, Spot b) { return std::hypot(a.x - b.x, a.y - b.y); }
/** How far a point is from the stroke; `along`: how many tiles from its beginning the nearest point of it lies. */
static float beside(const std::vector<Spot>& way, float x, float y, float* along = nullptr)
{
	float best = 1e9f, gone = 0;
	for (size_t i = 0; i < way.size(); ++i)
	{
		const Spot a = way[i], b = way[std::min(i + 1, way.size() - 1)];
		const float dx = b.x - a.x, dy = b.y - a.y, d = std::hypot(dx, dy);
		const float u = d > 0 ? std::clamp(((x - a.x) * dx + (y - a.y) * dy) / (d * d), 0.f, 1.f) : 0;
		if (const float s = std::hypot(x - a.x - dx * u, y - a.y - dy * u); s < best) { best = s; if (along) *along = gone + d * u; }
		gone += d;
	}
	return best;
}
/** The stroke as far as a breath carries, without points on top of each other. */
static std::vector<Spot> cut(const CallingDef& d, const std::vector<Spot>& stroke)
{
	std::vector<Spot> way;
	float left = d.length;
	for (Spot s : stroke)
	{
		if (!std::isfinite(s.x) || !std::isfinite(s.y)) continue;
		if (way.empty()) { way.push_back(s); continue; }
		const Spot a = way.back();
		const float far = between(a, s);
		if (far < .25f) continue;
		if (far >= left) { if (left > .25f) way.push_back({ a.x + (s.x - a.x) * left / far, a.y + (s.y - a.y) * left / far }); break; }
		way.push_back(s); left -= far;
	}
	if (d.length <= 1 && way.size() > 1) way.resize(1);
	return way;
}
static float longOf(const std::vector<Spot>& way) { float n = 0; for (size_t i = 1; i < way.size(); ++i) n += between(way[i - 1], way[i]); return n; }
/** Calls `each` for the tiles whose middle lies within `reach` of the stroke. */
template <class F> static void tiles(const std::vector<Spot>& way, float reach, F each)
{
	float x0 = MapSize, y0 = MapSize, x1 = 0, y1 = 0;
	for (Spot s : way) x0 = std::min(x0, s.x), y0 = std::min(y0, s.y), x1 = std::max(x1, s.x), y1 = std::max(y1, s.y);
	for (int y = std::max(0, int(y0 - reach) - 1); y <= std::min(MapSize - 1, int(y1 + reach) + 1); ++y)
		for (int x = std::max(0, int(x0 - reach) - 1); x <= std::min(MapSize - 1, int(x1 + reach) + 1); ++x)
			if (beside(way, x + .5f, y + .5f) <= reach) each(x, y);
}
static bool touches(const Town& t, const Building& b, const std::vector<Spot>& way, float reach)
{
	for (size_t i = 0; i < way.size(); ++i)
	{
		const Spot a = way[i], e = way[std::min(i + 1, way.size() - 1)];
		for (int k = 0, n = int(between(a, e) * 2) + 1; k <= n; ++k) if (awayFrom(t, b, a.x + (e.x - a.x) * float(k) / float(n), a.y + (e.y - a.y) * float(k) / float(n)) <= reach) return true;
	}
	return false;
}
static bool touches(const Town& t, const Building& b, const Called& c) { return touches(t, b, c.way, t.defs->callings[size_t(c.calling)].reach); }

// ---- what the land allows

/** Water one can call: no lava, no clouds. */
static bool water(const Town& t, int x, int y) { return Land::inside(x, y) && t.land.wet(x, y) && t.land.ground[Land::at(x, y)] != Ground::Lav && t.land.abyss(x + .5f, y + .5f) <= 0; }
static bool freezes(const Town& t, int x, int y)
{
	if (!water(t, x, y) || t.path[Land::at(x, y)] || t.taken[Land::at(x, y)] >= 0) return false;
	return std::none_of(t.land.pools.begin(), t.land.pools.end(), [&](const Pool& p) { return p.folk == Folk::Kor && std::hypot(x + .5f - p.x, y + .5f - p.y) < p.r + 1; });
}
/** Grass and nothing else: neither house nor path nor water. */
static bool bare(const Town& t, float x, float y)
{
	const int a = int(std::floor(x)), b = int(std::floor(y));
	return Land::inside(a, b) && t.taken[Land::at(a, b)] < 0 && !t.path[Land::at(a, b)] && !t.land.wet(a, b) && t.land.ground[Land::at(a, b)] != Ground::Lav;
}
/** The nearest plant that `want` likes, by index; -1: none within reach. */
template <class F> static int plantAt(const Town& t, Spot s, float reach, F want)
{
	int best = -1;
	for (size_t i = 0; i < t.land.plants.size(); ++i)
		if (const Plant& p = t.land.plants[i]; !p.gone && want(p)) if (const float d = std::hypot(p.x - s.x, p.y - s.y); d < reach) reach = d, best = int(i);
	return best;
}
static int boulderAt(const Town& t, Spot s) { return plantAt(t, s, 1.6f, [](const Plant& p) { return stone(p) && p.mesh.find("buz") == std::string::npos; }); }
static int seedsAt(const Town& t, Spot s) { return plantAt(t, s, 2.4f, [](const Plant& p) { return !stone(p); }); }
/** Where something new could take root around a place. */
static std::vector<Spot> roots(const Town& t, Spot m, float reach)
{
	std::vector<Spot> all;
	for (float y = m.y - reach; y <= m.y + reach; y += 1.2f)
		for (float x = m.x - reach; x <= m.x + reach; x += 1.2f)
			if (std::hypot(x - m.x, y - m.y) <= reach && bare(t, x - .4f, y - .4f) && bare(t, x + .4f, y + .4f) && bare(t, x - .4f, y + .4f) && bare(t, x + .4f, y - .4f) && plantAt(t, { x, y }, .8f, [](const Plant&) { return true; }) < 0) all.push_back({ x, y });
	return all;
}
/** Where stones end up in the storehouse. */
static bool store(const Town& t, Spot s)
{
	return std::any_of(t.buildings.begin(), t.buildings.end(), [&](const Building& b) { return b.done && (t.def(b).kind == "ambar" || t.def(b).id == "ocak" || t.def(b).id == "kaya_tas") && awayFrom(t, b, s.x, s.y) < 1; });
}
static const Building* houseAt(const Town& t, Spot s)
{
	for (const Building& b : t.buildings) if (b.done && awayFrom(t, b, s.x, s.y) < 1 && roomOf(t, b.id, t.defs->good("su")) + roomOf(t, b.id, t.defs->good("tas")) > 0) return &b;
	return nullptr;
}
static float smooth(float a, float b, float x) { x = std::clamp((x - a) / (b - a), 0.f, 1.f); return x * x * (3 - 2 * x); }

/** The corners a calling moves, and where to. `height` says how high the ground should be at a point of the stroke, by the tiles from its beginning. Whoever has built there keeps his ground, and so does water. */
using Moved = std::vector<std::pair<int, float>>;
template <class F> static Moved bend(const Town& t, const std::vector<Spot>& way, float full, float soft, float most, F height)
{
	Moved all;
	const Land& l = t.land;
	float x0 = MapSize, y0 = MapSize, x1 = 0, y1 = 0;
	for (Spot s : way) x0 = std::min(x0, s.x), y0 = std::min(y0, s.y), x1 = std::max(x1, s.x), y1 = std::max(y1, s.y);
	const float r = full + soft;
	for (int y = std::max(0, int(y0 - r)); y <= std::min(MapSize, int(y1 + r) + 1); ++y)
		for (int x = std::max(0, int(x0 - r)); x <= std::min(MapSize, int(x1 + r) + 1); ++x)
		{
			float along = 0;
			const float away = beside(way, float(x), float(y), &along);
			if (away >= r) continue;
			bool mine = l.corner(x, y) > .05f;
			for (int k = 0; k < 4 && mine; ++k) if (const int a = x - (k & 1), b = y - (k >> 1); Land::inside(a, b)) mine = bare(t, float(a) + .5f, float(b) + .5f);
			if (!mine) continue;
			const float h = l.corner(x, y), to = h + std::clamp(std::max(height(along), .35f) - h, -most, most) * smooth(r, full, away);
			if (std::fabs(to - h) > .02f) all.push_back({ y * (MapSize + 1) + x, to });
		}
	return all;
}
static Moved levelled(const Town& t, const CallingDef& d, const std::vector<Spot>& way)
{
	const float h = t.land.heightAt(way[0].x, way[0].y);
	return bend(t, way, d.reach - .5f, 1.6f, 3, [&](float) { return h; });
}
/** The tiles a path along the stroke would take, side by side. */
static std::vector<std::array<int, 2>> steps(const std::vector<Spot>& way)
{
	std::vector<std::array<int, 2>> all;
	auto add = [&](int x, int y) { if (Land::inside(x, y) && std::find(all.begin(), all.end(), std::array<int, 2>{ x, y }) == all.end()) all.push_back({ x, y }); };
	for (size_t i = 0; i < way.size(); ++i)
	{
		const Spot a = way[i], b = way[std::min(i + 1, way.size() - 1)];
		for (int k = 0, n = int(between(a, b) * 4) + 1; k <= n; ++k)
		{
			const int x = int(a.x + (b.x - a.x) * float(k) / float(n)), y = int(a.y + (b.y - a.y) * float(k) / float(n));
			if (!all.empty() && all.back()[0] != x && all.back()[1] != y) add(x, all.back()[1]);
			add(x, y);
		}
	}
	return all;
}
static std::string noSlab(const Town& t, int x, int y)
{
	const size_t i = Land::at(x, y);
	return t.taken[i] >= 0 ? "There's a building in the way." : t.path[i] ? "There's a path here already." : t.land.ground[i] == Ground::Lav ? "Whoever walks here will never need shoes again." : t.land.wet(x, y) ? "Slabs lie down on land. For water there are planks." : "";
}
/** So near to the sea, the river or an edge that a whistle carries. */
static bool open(const Town& t, Spot s)
{
	for (int y = int(s.y) - 3; y <= int(s.y) + 3; ++y)
		for (int x = int(s.x) - 3; x <= int(s.x) + 3; ++x)
			if (Land::inside(x, y) && ((t.land.wet(x, y) && !t.land.pond[Land::at(x, y)]) || t.land.steep(x, y) > 1.35f || t.land.abyss(x + .5f, y + .5f) > -1)) return true;
	return false;
}

// ---- whether it goes

/** A heap of water by this place: a jar, a trough, the cistern. */
static const Pile* jars(const Town& t, Spot s, int place = -1)
{
	const Pile* best = nullptr;
	float near = 2.5f;
	for (const Pile& p : t.piles)
		if (p.good == t.defs->good("su") && p.n - promised(t, p.id) > .3f)
		{
			const Building* b = t.building(p.building);
			if (const float d = place >= 0 ? (placeOf(p) == place ? 0.f : 1e9f) : b ? awayFrom(t, *b, s.x, s.y) : between({ p.x, p.y }, s); d < near) near = d, best = &p;
		}
	return best;
}
/** Why not, or empty. A stroke of one point asks whether it can begin there; `whole`: this is all there will be. */
static std::string refuse(const Town& t, int calling, const std::vector<Spot>& stroke, bool whole)
{
	if (size_t(calling) >= t.callings.size()) return "There is no such calling.";
	const Known& k = t.callings[size_t(calling)];
	const CallingDef& d = t.defs->callings[size_t(calling)];
	if (!k.known) return "Nobody has taught you this one yet.";
	if (t.day < k.ready) return "Still out of breath. A little later.";
	if (std::string no = t.winter ? "" : missing(t, d.cost); !no.empty()) return no;
	const Kind kind = kindOf(t, calling);
	if (kind == EmberRain && (t.hour() < 17 || t.hour() >= 23)) return "Sparks want the dusk. Come back after five.";
	if (kind == Whistle && t.winter) return "Nobody out there is listening yet.";
	if (kind == Whistle && t.visitor.here) return "You have a visitor already. Whistling past them would be rude.";
	if (kind == SmallSpring && t.land.pools.size() >= t.land.wildPools + MostSprings) return "Twelve springs are plenty. The ground needs some water for itself.";
	if (stroke.empty()) return whole ? "It needs a place to begin." : "";
	const std::vector<Spot> way = cut(d, stroke);
	if (way.empty()) return "It needs a place to begin.";
	for (Spot s : way) if (s.x < 0 || s.y < 0 || s.x > MapSize - .01f || s.y > MapSize - .01f) return "That's outside the valley.";
	const Spot a = way[0], e = way.back();
	const bool led = longOf(way) > 1;
	switch (kind)
	{
	case Kindle:
		if (whole && std::none_of(t.buildings.begin(), t.buildings.end(), [&](const Building& b) { return b.done && touches(t, b, way, d.reach); })) return "Nothing here to wake. Try lamps, a hearth or a kiln.";
		break;
	case DrawWater:
	{
		bool there = false;
		for (int y = int(a.y) - 1; y <= int(a.y) + 1; ++y) for (int x = int(a.x) - 1; x <= int(a.x) + 1; ++x) there |= water(t, x, y);
		if (!there && !(t.winter && jars(t, a))) return "Begin where there is water.";
		if (whole && !led) return "Lead it somewhere.";
		break;
	}
	case StillWater:
	{
		int n = 0, warm = 0;
		tiles(way, d.reach, [&](int x, int y) { n += freezes(t, x, y); warm += water(t, x, y); });
		if (whole && n < 2) return warm > 1 ? "It won't go stiff here." : "This one is for water. Draw across it.";
		break;
	}
	case SmallSpring:
		if (!Land::inside(int(a.x) - 1, int(a.y) - 1) || !Land::inside(int(a.x) + 1, int(a.y) + 1)) return "That's outside the valley.";
		for (int y = int(a.y) - 1; y <= int(a.y) + 1; ++y)
			for (int x = int(a.x) - 1; x <= int(a.x) + 1; ++x) if (!bare(t, x + .5f, y + .5f)) return t.land.wet(x, y) ? "There is water here already." : "Too close to a building or a path.";
		if (t.land.steep(int(a.x), int(a.y)) > 1.2f) return "Too steep here. It would be a waterfall.";
		break;
	case WalkStone:
		if (boulderAt(t, a) < 0) return "There's no boulder here.";
		if (!whole) break;
		if (!led) return "Lead it to its new place.";
		if (store(t, e)) break;
		if (t.land.wet(int(e.x), int(e.y))) return "Stones don't swim. They walk, and only on land.";
		if (t.path[Land::at(int(e.x), int(e.y))]) return "It would lie in everybody's way there.";
		if (!bare(t, e.x, e.y)) return "It won't fit in there.";
		break;
	case Settle:
		if (t.land.wet(int(a.x), int(a.y))) return "Begin on dry ground.";
		if (whole && levelled(t, d, way).empty())
		{
			bool free = false;
			tiles(way, d.reach, [&](int x, int y) { free |= bare(t, x + .5f, y + .5f); });
			return free ? "It lies level already." : "Buildings, paths and water keep their ground.";
		}
		break;
	case Slabs:
		if (whole)
		{
			std::string no;
			for (const auto& s : steps(way)) { const std::string one = noSlab(t, s[0], s[1]); if (one.empty()) return ""; if (no.empty()) no = one; }
			return no;
		}
		break;
	case Breeze:
		if (whole && !led) return "Draw the way it should go.";
		break;
	case Seeds:
		if (seedsAt(t, a) < 0) return "Begin at a tree or a flower.";
		if (whole && !led) return "Lead them to where something is missing.";
		if (whole && roots(t, e, d.reach).empty()) return "No room for roots there.";
		break;
	case Whistle:
		if (!open(t, a)) return "It won't carry from here. Try the shore or a cliff.";
		break;
	default: break;
	}
	return "";
}
std::string Town::mayCall(int calling, const std::vector<Spot>& stroke) const
{
	std::string no = refuse(*this, calling, stroke, stroke.size() > 1);
	return no.empty() && winter && !stroke.empty() ? callingPrice(*this, calling, stroke).no : no;
}

// ---- what it does

/** The next time the clock shows this hour, but at least so many hours from now. */
static double clock(const Town& t, float hour, float least) { double d = std::floor(t.day) + hour * Hour; while (d - t.day < least * Hour) d += 1; return d; }
/** Corners get their new height; what it was before is kept for Ctrl+Z. */
static void shift(Town& t, Town::Changed& was, const Moved& all)
{
	for (const auto& [c, h] : all) was.ground.push_back({ c, t.land.height[size_t(c)] }), dig(t, c, h);
}
static void grow(Town& t, Town::Changed& was, const std::string& mesh, Spot s, float size)
{
	was.grown.push_back(int(t.land.plants.size()));
	t.land.plants.push_back({ mesh, s.x, s.y, t.dice.unit() * 360, size });
}
/** What a calling does at once. Everything that lasts is read off its entry in `called` as long as that stands there. */
static void work(Town& t, Called& c, Town::Changed& was)
{
	const CallingDef& d = t.defs->callings[size_t(c.calling)];
	const Spot a = c.way[0], e = c.way.back();
	auto shows = [&](double seconds) { c.shown = c.until = t.day + seconds * Second; };
	/** Does those good who stand along the stroke. */
	auto good = [&](Need n, float much, float joy)
	{
		int said = 0;
		for (Person& p : t.people)
		{
			if (p.inside || beside(c.way, p.x, p.y) > d.reach) continue;
			p.needs[size_t(n)] = std::min(1.f, p.needs[size_t(n)] + much); p.joy = std::min(100.f, p.joy + joy);
			if (said++ < 3) peopleSay(t, p, d.id);
		}
	};
	switch (kindOf(t, c.calling))
	{
	case WarmHands: shows(8); c.until = t.day + 5 * Hour; good(Need::Sicaklik, .4f, 3); break;
	case Kindle: shows(8); c.until = clock(t, 20, 3); good(Need::Sicaklik, .2f, 1); break;
	case EmberRain:
		shows(32);
		for (Person& p : t.people) if (std::hypot(p.x - a.x, p.y - a.y) < d.reach + 16) { p.joy = std::min(100.f, p.joy + 5); if (t.dice.below(4) == 0) peopleSay(t, p, d.id); }
		if (!t.winter) peopleStir(t, a, d.reach + 16);
		break;
	case DrawWater:
		shows(9); c.until = clock(t, 20, 3); good(Need::Icecek, .3f, 2);
		if (const int g = t.defs->good("su"); g >= 0 && store(t, e) && !t.winter) was.got = { { g, 6 } };           // straight into the kettle
		break;
	case StillWater: shows(10); c.until = clock(t, 12, 3); break;
	case SmallSpring:
	{
		shows(12);
		Pool p{ std::floor(a.x) + .5f, std::floor(a.y) + .5f, SpringSize, 0, Folk::Akar };
		c.way = { { p.x, p.y } };
		// The bowl of Land::natural, but only where nobody has built.
		const float h = t.land.heightAt(p.x, p.y);
		p.z = h - .22f;
		Moved all = bend(t, c.way, .7f, 1.4f, 3, [&](float) { return h; });
		for (int y = int(p.y); y <= int(p.y) + 1; ++y)
			for (int x = int(p.x); x <= int(p.x) + 1; ++x)
			{
				const int k = y * (MapSize + 1) + x;
				all.erase(std::remove_if(all.begin(), all.end(), [&](const auto& m) { return m.first == k; }), all.end());
				all.push_back({ k, h - .75f });
			}
		shift(t, was, all);
		was.spring = c.way[0];
		t.land.spring(p);
		feel(t);
		break;
	}
	case WalkStone:
	{
		shows(6);
		Plant& p = t.land.plants[size_t(boulderAt(t, a))];
		was.away.push_back(int(&p - t.land.plants.data()));
		p.away = p.gone = true;
		c.way[0] = { p.x, p.y };
		if (const int g = t.defs->good("tas"); g >= 0 && store(t, e)) was.got = { { g, std::round(1 + p.size * 4) } };
		else { const Plant q = p; grow(t, was, q.mesh, e, q.size); }
		break;
	}
	case Settle: shows(7); shift(t, was, levelled(t, d, c.way)); break;
	case Slabs:
	{
		shows(9);
		// The slabs lie down evenly: each at the mean height of the ground five tiles before and behind it.
		const float all = longOf(c.way);
		std::vector<float> h;
		for (float at = 0; at <= all + .25f; at += .5f)
		{
			float left = at; Spot s = c.way[0];
			for (size_t i = 1; i < c.way.size() && left > 0; ++i) { const float one = between(c.way[i - 1], c.way[i]), u = std::min(1.f, left / one); s = { c.way[i - 1].x + (c.way[i].x - c.way[i - 1].x) * u, c.way[i - 1].y + (c.way[i].y - c.way[i - 1].y) * u }; left -= one; }
			h.push_back(t.land.heightAt(s.x, s.y));
		}
		shift(t, was, bend(t, c.way, 1, 1.2f, 1.5f, [&](float along)
		{
			const int m = int(along * 2); float sum = 0; int n = 0;
			for (int i = std::max(0, m - 10); i <= std::min(int(h.size()) - 1, m + 10); ++i) sum += h[size_t(i)], ++n;
			return sum / float(std::max(n, 1));
		}));
		for (const auto& s : steps(c.way)) if (noSlab(t, s[0], s[1]).empty()) { const int i = int(Land::at(s[0], s[1])); was.paths.push_back({ i, t.path[size_t(i)] }); t.path[size_t(i)] = 2; }
		break;
	}
	case Breeze: shows(10); c.until = clock(t, 20, 3); good(Need::Huzur, .1f, 2); break;
	case Seeds:
	{
		shows(9);
		static const char* const flowers[5] = { "doga_egrelti", "doga_ot", "doga_bambu", "doga_gelincik", "doga_cicek" };
		const std::string mesh = t.land.plants[size_t(seedsAt(t, a))].mesh;
		std::vector<Spot> free = roots(t, e, d.reach);
		for (int i = 0, n = std::min(8, int(free.size())); i < n; ++i)
		{
			const size_t k = size_t(t.dice.below(int(free.size())));
			const Spot s{ free[k].x + t.dice.between(-.25f, .25f), free[k].y + t.dice.between(-.25f, .25f) };
			free.erase(free.begin() + long(k));
			grow(t, was, i < 3 ? mesh : flowers[size_t(t.land.region[Land::at(int(s.x), int(s.y))])], s, t.dice.between(.75f, 1.15f));
		}
		break;
	}
	case Whistle: shows(5); storyWhistle(t); break;
	case Unknown: shows(6); break;
	}
	if (const Building* b = t.winter ? houseAt(t, e) : nullptr) for (const Amount& g : was.got) put(t, g.good, g.n, e, b->id); else gain(t, was.got);
}

// ---- what it takes, in the new game

/** Data/peoples.json says when the callers of a people are at their best, and when they have next to nothing in their hands. */
static bool isNow(const Town& t, const std::string& when)
{
	const Weather w = t.weather();
	const int day = int(t.day) % 5;
	if (when == "day") return t.hour() >= 7 && t.hour() < 18;
	if (when == "longest_night") return int(t.day - .5) % 20 == 18 && (t.hour() >= 17 || t.hour() < 8);
	if (when == "full_moon") return day == 3;                                  // the fourth of every season
	if (when == "new_moon") return day == 1;
	if (when == "deep_frost") return w.cold > .7f;
	if (when == "gusts") return w.wind > .6f;
	return when == "still" ? w.wind < .16f : when == "always";
}
/** How hard this breath is to move at this hour: six tenths of it at its best, three times as much when it hardly comes at all. */
static float hardNow(const Town& t, Folk breath)
{
	static const char* const Peoples[4] = { "kor", "akar", "kaya", "esin" };
	const Json& when = t.defs->file("peoples")["peoples"][Peoples[size_t(breath) % 4]]["callers"];
	return isNow(t, when["best"].str()) ? .6f : isNow(t, when["less"].str()) ? 3.f : 1.f;
}
float callingLeft(const Town&, const Person& p) { return p.body.strength < .25f ? 0 : std::clamp((1 - p.body.ill[size_t(Ill::Tired)]) * (.4f + .6f * p.body.rested), 0.f, 1.f); }
/** The nearest caller of this breath who still has something left. */
static const Person* callerOf(const Town& t, Folk f, Spot at)
{
	const Person* best = nullptr;
	float least = 40;
	for (const Person& p : t.people)
		if (calls(p) && breathOf(p) == f && p.body.strength > 0)
			if (const float d = between({ p.x, p.y }, at) + 25 * (1 - p.body.rested) + 30 * p.body.ill[size_t(Ill::Tired)]; d < least + 55 && between({ p.x, p.y }, at) < 40 && (!best || d < least)) least = d, best = &p;
	return best;
}
static std::string told(float n) { const int k = int(n * 2 + .5f); return k <= 1 ? tr("half a load") : k == 2 ? tr("a load") : k == 3 ? tr("a load and a half") : tr(k % 2 ? "{0} and a half loads" : "{0} loads", k / 2); }
Price callingPrice(const Town& t, int calling, const std::vector<Spot>& stroke, int source)
{
	Price is;
	if (!t.winter || size_t(calling) >= t.defs->callings.size()) return is;
	const CallingDef& d = t.defs->callings[size_t(calling)];
	const std::vector<Spot> way = cut(d, stroke);
	if (way.empty()) return is;
	const Kind kind = kindOf(t, calling);
	const Spot a = way[0];
	is.from = a;
	static const char* const What[5] = { "fire", "water", "stone", "wind", "" };
	const Person* p = callerOf(t, d.folk, a);
	if (!p) { is.no = tr("Nobody near here can call {0} now.", What[size_t(d.folk)]); return is; }
	is.person = p->id;

	// Where it comes from.
	std::string from;
	float heavy = 1;
	switch (kind)
	{
	case WarmHands: case Kindle: case EmberRain:
	{
		int cold = 0;
		if (kind == Kindle) for (const Building& b : t.buildings) cold += touches(t, b, way, d.reach) && elementsCold(t, b);
		is.good = t.defs->good("odun"); is.n = kind == WarmHands ? .5f : kind == EmberRain ? 1 : .2f + .25f * float(cold);
		// From their own hearth first, else from the common one, else from the nearest.
		const FireAt* best = nullptr;
		float least = 60;
		for (const FireAt& f : t.fires)
		{
			if (f.state == FireAt::Out || f.fuel < is.n || (source >= 0 && f.building != source)) continue;
			const Building* b = t.building(f.building);
			const float far = between({ f.x, f.y }, a), n = far - (f.building >= 0 && f.building == p->home ? 40 : b && t.def(*b).lee <= 0 ? 20 : 0);
			if (far < 60 && n < least && !(kind == Kindle && b && touches(t, *b, way, d.reach) && far < 1)) least = n, best = &f;
		}
		if (!best) { is.no = source >= 0 ? "That fire has nothing to spare." : "No fire near here has that much to spare."; return is; }
		const Building* b = t.building(best->building);
		is.building = best->building; is.from = { best->x, best->y };
		from = tr(!b ? "It takes {0} off the first fire." : b->id == p->home ? "It takes {0} off their own fire." : "It takes {0} off the fire of the {1}.", told(is.n), b ? t.def(*b).name : "");
		break;
	}
	case DrawWater:
	{
		bool there = false, stiff = false;
		if (source < 0)
			for (int y = int(a.y) - 1; y <= int(a.y) + 1; ++y) for (int x = int(a.x) - 1; x <= int(a.x) + 1; ++x)
				if (water(t, x, y)) (freezes(t, x, y) && !streamOpen(t.weather().cold) ? stiff : there) = true;
		// shortcut: river, bay and pools are far more than a calling takes and do not sink; once a pool has a measure, it goes from there
		if (there) { from = "The water comes from here."; break; }
		const Pile* q = jars(t, a, source);
		if (!q) { is.no = stiff ? "It's frozen stiff here. Begin at a jar or a cistern." : "Begin where there is water."; return is; }
		is.good = q->good; is.n = std::min(4.f, q->n - promised(t, q->id)); is.building = q->building; is.from = { q->x, q->y };
		from = tr("It takes {0} of what was meant for drinking.", told(is.n));
		break;
	}
	case StillWater: heavy = 1.6f - t.weather().cold; from = "It holds until noon."; break;
	case SmallSpring:
	{
		float near = 40;
		for (int y = std::max(0, int(a.y - near)); y < std::min(MapSize, int(a.y + 40)); ++y)
			for (int x = std::max(0, int(a.x) - 40); x < std::min(MapSize, int(a.x) + 40); ++x)
				if (const float r = between({ float(x) + .5f, float(y) + .5f }, a); r < near && water(t, x, y)) near = r, is.from = { float(x) + .5f, float(y) + .5f };
		if (near >= 40) { is.no = "There's no water under here that could come up."; return is; }
		from = "The ground between here and the old water dries out.";
		break;
	}
	case WalkStone: if (const int k = boulderAt(t, a); k >= 0) heavy = std::max(.4f, t.land.plants[size_t(k)].size); from = "It leaves a hole, and loose ground."; break;
	case Settle: from = "The good soil doesn't come along."; break;
	case Slabs:
	{
		int n = 0;
		for (const auto& s : steps(way)) n += noSlab(t, s[0], s[1]).empty();
		is.good = t.defs->good("tas"); is.n = .15f * float(n);
		if (t.store[size_t(is.good)] < is.n) { is.no = "There isn't enough stone lying about for that."; return is; }
		from = tr("It takes {0} of stone from the nearest heaps.", told(is.n));
		break;
	}
	case Breeze: from = "Smoke and sparks go where it goes, and fires on its way eat faster."; break;
	case Seeds: from = "They live on the soil they come down on."; break;
	default: break;
	}

	// How hard it is, for this one, today.
	static constexpr float Base[13] = { .08f, .12f, .30f, .08f, .20f, .55f, .10f, .20f, .06f, .10f, .08f, .1f, .1f }, Each[13] = { .008f, .008f, 0, .010f, .012f, 0, .012f, .012f, .010f, .006f, .005f, 0, 0 };
	is.strain = (Base[kind] + Each[kind] * longOf(way)) * heavy * hardNow(t, d.folk) / (.4f + .6f * p->body.rested);
	if (p->body.strength < .25f || is.strain + p->body.ill[size_t(Ill::Tired)] > 1) { is.no = tr("{0} is worn out, and says no.", p->name); return is; }
	is.words = tr(is.strain < .1f ? "{0} calls, and hardly notices." : is.strain < .25f ? "{0} calls, and will be tired and hungry after it." : is.strain < .5f ? "{0} calls, and will need a long night after it." : "{0} calls, and will hardly get up tomorrow.", p->name) + (from.empty() ? "" : " " + tr(from));
	return is;
}
const Called* callingNow(const Town& t, const Person& p)
{
	if (t.winter && p.caller) for (const Called& c : t.called) if ((c.person == p.id || c.by == p.id) && t.day < c.shown) return &c;
	return nullptr;
}
/** Whoever calls for a day eats for two, and pays with sleep. */
void callingPays(Town& t, Person& p, float strain)
{
	Body& b = p.body;
	b.fed = std::max(0.f, b.fed - .6f * strain); b.rested = std::max(0.f, b.rested - strain);
	float& tired = b.ill[size_t(Ill::Tired)];
	const float before = tired;
	tired = std::min(1.f, tired + .6f * strain);
	if (tired > .25f && (before <= .25f || b.why[size_t(Ill::Tired)] <= 0))
	{
		const int today = int(std::count_if(t.called.begin(), t.called.end(), [&](const Called& o) { return keepers(o) && t.day - o.from < 1; }));
		b.why[size_t(Ill::Tired)] = because(t, { .key = "overcalled", .person = p.id, .because = today >= 3 ? because(t, { .key = "called_much" }) : -1 });
	}
	b.strength = std::min(b.strength, 1 - 1.25f * tired);
}
/** What the new game adds to the pictures: the elements go from one place to another. */
static void moves(Town& t, Called& c, const Price& price, Town::Changed& was)
{
	const CallingDef& d = t.defs->callings[size_t(c.calling)];
	const Spot a = c.way[0], e = c.way.back();
	Fields& f = t.fields;
	Known& k = t.callings[size_t(c.calling)];
	++k.times;

	c.by = price.person;
	if (Person* p = t.person(price.person)) callingPays(t, *p, price.strain);
	FireAt* fire = nullptr;
	for (FireAt& q : t.fires) if (q.building == price.building && between({ q.x, q.y }, price.from) < .1f) fire = &q;
	const int id = fire ? fire->building : -1;
	auto each = [&](float reach, auto&& what) { tiles(c.way, reach, [&](int x, int y) { if (Land::inside(x, y)) what(Land::at(x, y), std::max(0.f, 1 - beside(c.way, float(x) + .5f, float(y) + .5f) / (reach + .5f)), x, y); }); };
	auto heaps = [&](float dry) { for (Pile& p : t.piles) if (p.building < 0 && beside(c.way, p.x, p.y) < d.reach) p.wet = std::clamp(p.wet - dry, 0.f, 1.f); };
	switch (kindOf(t, c.calling))
	{
	case WarmHands:
		if (fire) elementsTake(t, *fire, price.n);
		each(d.reach, [&](size_t i, float much, int, int) { const float melts = std::min(f.snow[i], much); f.snow[i] -= melts; f.damp[i] = std::clamp(f.damp[i] + .4f * melts - .05f * much, 0.f, 1.f); });
		heaps(.4f);
		for (Person& p : t.people) if (!p.inside && beside(c.way, p.x, p.y) < d.reach) p.body.warm = std::min(1.f, p.body.warm + .3f);
		break;
	case Kindle:
		if (fire) elementsTake(t, *fire, price.n);
		for (const Building& b : std::vector<Building>(t.buildings)) if (touches(t, b, c.way, d.reach) && b.id != id) elementsKindle(t, b.id, id);
		break;
	case EmberRain:
	{
		if (fire) elementsTake(t, *fire, price.n);
		int lit = 0;
		each(d.reach, [&](size_t i, float, int, int) { if (lit < 3 && t.dice.below(40) == 0) lit += elementsSpark(t, int(i), because(t, { .key = "ember_rain" })); });
		break;
	}
	case DrawWater:
	{
		// What was in it comes along, and it puts out what burns on its way.
		const float bad = price.good < 0 ? f.foul[Land::at(int(a.x), int(a.y))] : 0;
		float left = price.good < 0 ? 4 : 0;
		if (price.good >= 0) for (const Pile& p : t.piles) if (p.good == price.good && p.building == price.building && between({ p.x, p.y }, price.from) < .1f) { left = take(t, p.id, price.n).n; break; }
		each(d.reach, [&](size_t i, float much, int, int)
		{
			if (f.blaze[i] > 0) f.blaze[i] = .01f, f.damp[i] = 1;
			f.damp[i] = std::max(f.damp[i], std::min(.85f, f.damp[i] + .5f * much)); f.foul[i] = std::max(f.foul[i], bad * much);
		});
		left *= 1 - .02f * longOf(c.way);
		if (const Building* b = houseAt(t, e); b && left > .1f && bad < .3f && roomOf(t, b->id, t.defs->good("su")) > 0) put(t, t.defs->good("su"), left, e, b->id);
		break;
	}
	case SmallSpring:
	{
		const std::vector<Spot> under{ price.from, a };
		tiles(under, 4, [&](int x, int y) { if (Land::inside(x, y)) { float& v = f.damp[Land::at(x, y)]; v = std::max(0.f, v - .35f * std::max(0.f, 1 - beside(under, float(x) + .5f, float(y) + .5f) / 4.5f)); } });
		break;
	}
	case WalkStone:
	{
		const Spot at = c.way[0];
		shift(t, was, bend(t, { at }, .7f, 1, .6f, [&](float) { return t.land.heightAt(at.x, at.y) - .45f; }));
		tiles({ at }, 1.6f, [&](int x, int y) { if (Land::inside(x, y)) f.depth[Land::at(x, y)] *= .7f; });
		break;
	}
	case Settle:
	{
		std::vector<uint8_t> done(size_t(MapSize) * MapSize, 0);
		for (const auto& [corner, h] : was.ground)
			if (std::fabs(t.land.height[size_t(corner)] - h) > .15f)
				for (int q = 0; q < 4; ++q) if (const int x = corner % (MapSize + 1) - (q & 1), y = corner / (MapSize + 1) - (q >> 1); Land::inside(x, y) && !done[Land::at(x, y)]) done[Land::at(x, y)] = 1, f.depth[Land::at(x, y)] *= .8f;
		break;
	}
	case Slabs: was.paid.push_back({ price.good, spend(t, price.good, price.n, a) }); break;
	case Breeze:
	{
		c.until = t.day + 3 * Hour;
		float smoke = 0;
		each(d.reach, [&](size_t i, float, int, int) { smoke += .9f * f.smoke[i]; f.smoke[i] *= .1f; f.damp[i] = std::max(.05f, f.damp[i] - .05f); });
		std::vector<size_t> there;
		tiles({ e }, 3, [&](int x, int y) { if (Land::inside(x, y)) there.push_back(Land::at(x, y)); });
		for (size_t i : there) f.smoke[i] = std::min(1.f, f.smoke[i] + smoke / float(there.size()));
		heaps(.2f);
		break;
	}
	case Seeds:
		for (int g : was.grown) { Plant& p = t.land.plants[size_t(g)]; if (tree(p)) p.size *= .4f; float& s = f.strength[Land::at(int(p.x), int(p.y))]; s = std::max(0.f, s - .25f); }
		break;
	default: break;
	}
	elementsLook(t, 1, 1, MapSize - 1, MapSize - 1);
}
bool callingWind(const Town& t, float x, float y, float& strong, float& from)
{
	for (size_t i = t.called.size(); i-- > 0;)
	{
		const Called& c = t.called[i];
		float along = 0;
		if (!keepers(c) || t.day >= c.until || c.way.size() < 2 || kindOf(t, c.calling) != Breeze || beside(c.way, x, y, &along) > t.defs->callings[size_t(c.calling)].reach) continue;
		// The piece of the stroke that lies nearest says where it blows to.
		size_t k = 0;
		for (float gone = 0; k + 2 < c.way.size() && (gone += between(c.way[k], c.way[k + 1])) < along;) ++k;
		strong = std::max(strong, .55f); from = std::atan2(c.way[k].y - c.way[k + 1].y, c.way[k].x - c.way[k + 1].x) * 180 / 3.14159265f;
		if (from < 0) from += 360;
		return true;
	}
	return false;
}
void callingWarms(const Town& t, std::vector<float>& fire)
{
	for (const Called& c : t.called)
		if (keepers(c) && t.day < c.until && kindOf(t, c.calling) == WarmHands)
			if (const float reach = t.defs->callings[size_t(c.calling)].reach; true)
				tiles(c.way, reach, [&](int x, int y) { if (Land::inside(x, y)) { float& v = fire[Land::at(x, y)]; v = std::min(1.3f, v + .5f * std::min(1.f, 1.5f - beside(c.way, float(x) + .5f, float(y) + .5f) / reach)); } });
}
/** Who can call shows it to the Keeper: the first of the three at once, the others when the first ones have been called often enough. */
static void learns(Town& t)
{
	for (int f = 0; f < 4; ++f)
	{
		const auto who = std::find_if(t.people.begin(), t.people.end(), [&](const Person& p) { return calls(p) && breathOf(p) == Folk(f); });
		if (who == t.people.end()) continue;
		int times = 0, before = 0;
		for (size_t i = 0; i < t.callings.size(); ++i) if (t.defs->callings[i].folk == Folk(f)) times += t.callings[i].times;
		for (size_t i = 0; i < t.callings.size(); ++i)
		{
			const CallingDef& d = t.defs->callings[i];
			if (d.folk != Folk(f)) continue;
			before = int(std::count_if(t.defs->callings.begin(), t.defs->callings.end(), [&](const CallingDef& o) { return o.folk == d.folk && o.bond < d.bond; }));
			static constexpr int Often[3] = { 0, 8, 20 };
			if (t.callings[i].known || before > 2 || times < Often[before]) continue;
			t.callings[i].known = true;
			if (before > 0 || t.day > 1) tell(t, Notice::Called, d.name, tr("{0} has shown you how.", who->name) + " " + d.how, -1, who->id);
		}
	}
}

// ---- two that meet

static bool night(const Town& t) { return t.hour() >= 20 || t.hour() < 5; }
static int seasons(const Town& t) { return int(t.day / 5); }
/** Where two strokes come closest, if they do. */
static bool meet(const Town& t, const Called& a, const Called& b, Spot& where)
{
	float best = t.defs->callings[size_t(a.calling)].reach + t.defs->callings[size_t(b.calling)].reach;
	bool any = false;
	for (size_t i = 0; i < a.way.size(); ++i)
	{
		const Spot p = a.way[i], q = a.way[std::min(i + 1, a.way.size() - 1)];
		for (int k = 0, n = int(between(p, q) * 2) + 1; k <= n; ++k)
		{
			const Spot s{ p.x + (q.x - p.x) * float(k) / float(n), p.y + (q.y - p.y) * float(k) / float(n) };
			if (const float d = beside(b.way, s.x, s.y); d < best || (!any && d <= best)) best = d, where = s, any = true;
		}
	}
	return any;
}
/** Whether what was just called meets another breath: then both make their union for a day. When three breaths meet at night, somebody of the town brings the fourth. */
static bool unite(Town& t, Called& c)
{
	static const Union of[4][4] = { { Union::None, Union::Buhar, Union::Kortasi, Union::Kivilcim }, { Union::Buhar, Union::None, Union::Bereket, Union::Sis }, { Union::Kortasi, Union::Bereket, Union::None, Union::Yanki }, { Union::Kivilcim, Union::Sis, Union::Yanki, Union::None } };
	if (c.folk == Folk::Ortak) return false;
	unsigned there = 1u << int(c.folk);
	for (size_t i = t.called.size(); i-- > 0;)
	{
		const Called& o = t.called[i];
		Spot where;
		if (!keepers(o) || o.folk == c.folk || o.folk == Folk::Ortak || t.day - o.from > 120 * Second || !meet(t, c, o, where)) continue;
		there |= 1u << int(o.folk);
		if (c.unity == Union::None && t.day - o.from <= 40 * Second) c.unity = of[int(c.folk)][int(o.folk)], c.met = where, c.until = std::max(c.until, t.day + 1);
	}
	if (c.unity == Union::None) return false;
	int fourth = 0;
	while (there >> fourth & 1) ++fourth;
	if (t.winter || fourth > 3 || (there | 1u << fourth) != 15 || !night(t) || t.fourSeason == seasons(t) || t.fourBy >= 0) return true;
	Person* best = nullptr;
	float near = 60;
	for (int elders = 0; elders < 2 && !best; ++elders)                    // the nearest caller; without one, an elder remembers
		for (Person& p : t.people) if (p.look != 2 && (elders ? !p.elder.empty() : p.caller)) if (const float d = between({ p.x, p.y }, c.met); d < near) near = d, best = &p;
	if (!best) return true;
	t.fourBy = best->id; t.fourAt = c.met;
	int which = -1;
	for (size_t i = 0; i < t.defs->callings.size(); ++i) if (const CallingDef& d = t.defs->callings[i]; d.folk == Folk(fourth) && (which < 0 || d.bond < t.defs->callings[size_t(which)].bond)) which = int(i);
	peopleCall(t, *best, peopleRoom(t, *best, c.met, 1.5f, 3), c.met, -1, which, .8);
	return true;
}

std::string Town::call(int calling, const std::vector<Spot>& stroke, int whence)
{
	if (std::string no = refuse(*this, calling, stroke, true); !no.empty()) return no;
	const Price price = callingPrice(*this, calling, stroke, whence);
	if (!price.no.empty()) return price.no;
	const CallingDef& d = defs->callings[size_t(calling)];
	Called c;
	c.id = nextId++; c.calling = calling; c.folk = d.folk; c.from = day; c.way = cut(d, stroke);
	Changed was;
	was.id = c.id; was.calling = calling;
	if (!winter) was.paid = d.cost, gain(*this, d.cost, -1);
	work(*this, c, was);
	if (winter) moves(*this, c, price, was);
	callings[size_t(calling)].ready = day + d.rest * Second;
	if (!was.ground.empty() || !was.paths.empty() || !was.away.empty() || !was.grown.empty())
	{
		clearPlants(*this, 0, 0, MapSize, MapSize);
		look(*this);
		++version;
		changed.push_back(std::move(was));
		if (changed.size() > 40) changed.erase(changed.begin());
	}
	const bool two = unite(*this, c);
	called.push_back(std::move(c));
	if (kindOf(*this, calling) == StillWater) look(*this);
	if (two) feel(*this), ++version;
	if (!winter) storyEvent(*this, "called", called.back().id);            // last: it may end a wish or a chapter
	return "";
}
std::string Town::uncall(int id)
{
	const auto i = std::find_if(changed.begin(), changed.end(), [&](const Changed& c) { return c.id == id; });
	if (i == changed.end()) return "There is nothing to take back.";
	const Changed was = std::move(*i);
	changed.erase(i);
	for (size_t k = was.ground.size(); k-- > 0;)
	{
		const auto& [c, h] = was.ground[k];
		const int x = c % (MapSize + 1), y = c / (MapSize + 1);
		bool built = false;
		for (int q = 0; q < 4; ++q) if (const int a = x - (q & 1), b = y - (q >> 1); Land::inside(a, b)) built |= taken[Land::at(a, b)] >= 0;
		if (!built) land.height[size_t(c)] = h;
	}
	for (const auto& [at, kind] : was.paths) if (taken[size_t(at)] < 0 && path[size_t(at)] == 2) path[size_t(at)] = kind;
	for (int p : was.away) land.plants[size_t(p)].away = false;
	for (int p : was.grown) land.plants[size_t(p)].away = true;
	if (was.spring.x > 0) land.dry(was.spring.x, was.spring.y);
	gain(*this, was.paid);
	gain(*this, was.got, -1);
	callings[size_t(was.calling)].ready = day;
	called.erase(std::remove_if(called.begin(), called.end(), [&](const Called& c) { return c.id == id; }), called.end());
	townWake(*this);
	++version;
	return "";
}

// ---- what lasts

float callingBoost(const Town& t, const Building& b)
{
	const BuildingDef& d = t.def(b);
	const bool trade = d.kind == "is" || d.kind == "hizmet";
	for (const Called& c : t.called)
	{
		if (!keepers(c) || t.day >= c.until) continue;
		const Kind k = kindOf(t, c.calling);
		const bool good = k == Kindle ? trade && d.folk == Folk::Kor : k == Breeze ? trade && d.folk == Folk::Esin : k == DrawWater && (grows(t, b) || d.kind == "sus" || (d.kind == "hizmet" && (d.serves == "sicaklik" || d.serves == "icecek")));
		if (good && touches(t, b, c)) return 1.25f;                            // twice the same helps no more
	}
	return 1;
}
bool callingKindled(const Town& t, const Building& b)
{
	return std::any_of(t.called.begin(), t.called.end(), [&](const Called& c) { return keepers(c) && t.day < c.until && kindOf(t, c.calling) == Kindle && touches(t, b, c); });
}
void callingBreath(Town& t)
{
	for (size_t k = t.land.wildPools; k < t.land.pools.size(); ++k)
	{
		const Pool& p = t.land.pools[k];
		tiles({ { p.x, p.y } }, 5, [&](int x, int y) { t.breath[Land::at(x, y)][Water] += 2.2f * smooth(5.5f, 1, std::hypot(x + .5f - p.x, y + .5f - p.y)); });
	}
	static const std::array<uint8_t, 4> made[8] = { {}, { 1, 1, 0, 0 }, { 1, 0, 1, 0 }, { 1, 0, 0, 1 }, { 0, 1, 1, 0 }, { 0, 1, 0, 1 }, { 0, 0, 1, 1 }, { 1, 1, 1, 1 } };
	for (const Called& c : t.called)
		if (c.unity != Union::None)
			tiles({ c.met }, 5, [&](int x, int y)
			{
				Breath& b = t.breath[Land::at(x, y)];
				const float most = std::max(2.2f, *std::max_element(b.begin(), b.end()) + .1f);
				for (size_t e = 0; e < 4; ++e) if (made[size_t(c.unity)][e]) b[e] = most;
			});
}
bool callingClears(const Town& t)
{
	return std::any_of(t.called.begin(), t.called.end(), [&](const Called& c) { return keepers(c) && t.day < c.until && kindOf(t, c.calling) == Breeze; });
}
bool callingIce(const Town& t, int x, int y)
{
	return std::any_of(t.called.begin(), t.called.end(), [&](const Called& c) { return keepers(c) && t.day < c.until && kindOf(t, c.calling) == StillWater && beside(c.way, x + .5f, y + .5f) <= t.defs->callings[size_t(c.calling)].reach && freezes(t, x, y); });
}
void callingLook(Town& t, int x0, int y0, int x1, int y1)
{
	for (const Called& c : t.called)
		if (keepers(c) && t.day < c.until && kindOf(t, c.calling) == StillWater)
			tiles(c.way, t.defs->callings[size_t(c.calling)].reach, [&](int x, int y) { if (x >= x0 && y >= y0 && x <= x1 && y <= y1 && freezes(t, x, y)) t.walk.cost[Land::at(x, y)] = 1.6f; });
}
bool callingSee(Town& t, const Person& p, Spot& to, Spot& see, double& hours)
{
	for (const Called& c : t.called)
	{
		if (t.day >= c.shown || c.person == p.id) continue;
		if (c.unity == Union::Four) see = c.met; else if (keepers(c) && kindOf(t, c.calling) == EmberRain) see = c.way[0]; else continue;
		if (between({ p.x, p.y }, see) > 25) continue;
		hours = (c.shown - t.day) / Hour;
		to = peopleRoom(t, p, see, 2.6f, 7.5f);
		return true;
	}
	return false;
}

// ---- people who call

void callingShow(Town& t, int person, int calling)
{
	Person* p = t.person(person);
	if (!p || size_t(calling) >= t.defs->callings.size()) return;
	const Spot m{ t.land.hearthX + 2.5f, t.land.hearthY + 2.5f };
	peopleCall(t, *p, peopleRoom(t, *p, m, 4.1f, 6), m, -1, calling, .6);
}
void callingArrive(Town& t, Person& p)
{
	Called c;
	c.id = t.nextId++; c.person = p.id; c.building = p.at; c.folk = p.folk; c.from = t.day; c.shown = c.until = p.until;
	const float a = p.face * 3.14159265f / 180, dx = std::cos(a), dy = std::sin(a);
	const Spot front{ p.x + dx * 1.6f, p.y + dy * 1.6f };
	auto side = [&](float s) { return Spot{ front.x - dy * s, front.y + dx * s }; };
	if (size_t(p.with) < t.defs->callings.size())
	{
		c.calling = p.with;
		const CallingDef& d = t.defs->callings[size_t(p.with)];
		c.folk = d.folk;
		c.way = d.shape == "spot" ? std::vector<Spot>{ front } : std::vector<Spot>{ side(-2.2f), side(0), side(2.2f) };
	}
	else c.way = { front };
	const bool four = t.fourBy == p.id;
	if (four)
	{
		t.fourBy = -1; t.fourSeason = seasons(t);
		c.unity = Union::Four; c.met = t.fourAt; c.way = { { p.x, p.y }, t.fourAt }; c.until = t.day + 1; c.shown = p.until = t.day + 45 * Second;
		for (Person& q : t.people) if (between({ q.x, q.y }, c.met) < 25) { q.joy = std::min(100.f, q.joy + 10); if (t.dice.below(3) == 0) peopleSay(t, q, "dort_nefes"); }
		for (int f = 0; f < 4; ++f) t.closer(f, 2);
	}
	const int id = c.id;
	t.called.push_back(std::move(c));
	if (!four) return;
	feel(t); ++t.version;
	peopleStir(t, t.fourAt, 25);
	storyEvent(t, "called", id);
}

// ---- time

void callingStart(Town& t)
{
	t.callings.assign(t.defs->callings.size(), {});
	t.called.clear();
}
void callingMinute(Town& t, int64_t minute)
{
	if (t.winter && minute % 10 == 0) learns(t);
	if (t.fourBy >= 0) if (const Person* p = t.person(t.fourBy); !p || p->errand != Person::Call) t.fourBy = -1;       // somebody built on the way
	for (size_t i = 0; i < t.called.size();)
	{
		const Called c = t.called[i];
		if (t.day < c.until || t.day < c.shown) { ++i; continue; }
		if (keepers(c) && kindOf(t, c.calling) == StillWater)
		{
			// It waits for whoever is still on it, but nobody new steps on.
			look(t);
			bool on = false;
			const float reach = t.defs->callings[size_t(c.calling)].reach + .8f;
			for (const Person& p : t.people) on |= !p.inside && beside(c.way, p.x, p.y) < reach && t.land.wet(int(p.x), int(p.y));
			float x0 = MapSize, y0 = MapSize, x1 = 0, y1 = 0;
			for (Spot s : c.way) x0 = std::min(x0, s.x), y0 = std::min(y0, s.y), x1 = std::max(x1, s.x), y1 = std::max(y1, s.y);
			peopleAside(t, int(x0 - reach), int(y0 - reach), int(x1 + reach) + 1, int(y1 + reach) + 1);
			if (on) { ++i; continue; }
		}
		t.called.erase(t.called.begin() + long(i));
		if (c.unity != Union::None) feel(t), ++t.version;
		const Person* p = t.person(c.person);
		if (p && !p->elder.empty() && c.calling >= 0 && c.unity == Union::None) storyEvent(t, "taught", c.calling);
	}
}
/** By a number of its own, so that nothing else in the town turns out differently because of it. */
bool callingBorn(Town& t, const Person& p)
{
	Dice own(t.seed * 2654435761u ^ uint32_t(p.id) * 40503u);
	own.next(); own.next();
	return own.unit() < (p.look == 2 ? 1 / 6.f : .2f);
}
void callingEvent(Town&, const char*, int) {}

// ---- the save

static Json spots(const std::vector<Spot>& way) { Json j = Json::array(); for (Spot s : way) j.push(s.x).push(s.y); return j; }
static std::vector<Spot> spots(const Json& j) { std::vector<Spot> all; for (size_t i = 0; i + 1 < j.size() && i < 400; i += 2) all.push_back({ std::clamp(j[i].num(), 0.f, MapSize - .01f), std::clamp(j[i + 1].num(), 0.f, MapSize - .01f) }); return all; }
Json callingWrite(const Town& t)
{
	Json known = Json::object(), called = Json::array(), away = Json::array(), grown = Json::array(), springs = Json::array();
	for (size_t i = 0; i < t.callings.size(); ++i) known.set(t.defs->callings[i].id, Json::array().push(int(t.callings[i].known)).push(t.callings[i].ready).push(t.callings[i].times));
	for (const Called& c : t.called)
		called.push(Json::object().set("id", c.id).set("calling", c.calling < 0 ? "" : t.defs->callings[size_t(c.calling)].id).set("folk", int(c.folk)).set("person", c.person).set("building", c.building).set("way", spots(c.way)).set("from", c.from).set("shown", c.shown).set("until", c.until).set("unity", int(c.unity)).set("met", spots({ c.met })).set("aim", int(c.aim)).set("by", c.by));
	const std::vector<Plant>& plants = t.land.plants;
	for (size_t i = 0; i < plants.size(); ++i)
		if (const Plant& p = plants[i]; i >= t.land.wildPlants) grown.push(Json::object().set("mesh", p.mesh).set("x", p.x).set("y", p.y).set("turn", p.turn).set("size", p.size).set("away", p.away));
		else if (p.away) away.push(int(i));
	for (size_t i = t.land.wildPools; i < t.land.pools.size(); ++i) springs.push(Json::object().set("x", t.land.pools[i].x).set("y", t.land.pools[i].y).set("z", t.land.pools[i].z));
	return Json::object().set("known", known).set("called", called).set("away", away).set("grown", grown).set("springs", springs).set("fourSeason", t.fourSeason).set("fourBy", t.fourBy).set("fourAt", spots({ t.fourAt }));
}
void callingRead(Town& t, const Json& j)
{
	callingStart(t);
	for (size_t i = 0; i < t.callings.size(); ++i) { const Json& k = j["known"][t.defs->callings[i].id]; t.callings[i] = { k[size_t(0)].yes(), std::clamp(k[1].number, 0., t.day + 1), std::clamp(k[2].whole(), 0, 1000000) }; }
	for (const Json& i : j["away"].list) if (const int k = i.whole(-1); k >= 0 && size_t(k) < t.land.wildPlants) t.land.plants[size_t(k)].away = true;
	for (const Json& g : j["grown"].list)
		if (t.land.plants.size() < 20000 && !g["mesh"].str().empty()) t.land.plants.push_back({ g["mesh"].str(), std::clamp(g["x"].num(), .01f, MapSize - .01f), std::clamp(g["y"].num(), .01f, MapSize - .01f), g["turn"].num(), std::clamp(g["size"].num(1), .1f, 3.f), false, g["away"].yes() });
	for (const Json& s : j["springs"].list) if (t.land.pools.size() < t.land.wildPools + MostSprings) t.land.spring({ std::clamp(s["x"].num(), 1.f, MapSize - 1.f), std::clamp(s["y"].num(), 1.f, MapSize - 1.f), SpringSize, std::clamp(s["z"].num(), -100.f, 1000.f), Folk::Akar });
	t.fourSeason = j["fourSeason"].whole(-1); t.fourBy = j["fourBy"].whole(-1);
	if (const std::vector<Spot> at = spots(j["fourAt"]); !at.empty()) t.fourAt = at[0];
	for (const Json& q : j["called"].list)
	{
		Called c;
		c.id = std::clamp(q["id"].whole(), 0, 10000000); c.folk = Folk(std::clamp(q["folk"].whole(), 0, 4)); c.person = q["person"].whole(-1); c.building = q["building"].whole(-1); c.way = spots(q["way"]);
		c.from = q["from"].number; c.shown = std::min(q["shown"].number, t.day + 3); c.until = std::min(q["until"].number, t.day + 3); c.unity = Union(std::clamp(q["unity"].whole(), 0, 7)); c.aim = Aim(std::clamp(q["aim"].whole(), 0, int(Aim::Count) - 1)); c.by = q["by"].whole(-1);
		for (size_t i = 0; i < t.defs->callings.size(); ++i) if (t.defs->callings[i].id == q["calling"].str()) c.calling = int(i);
		if (const std::vector<Spot> at = spots(q["met"]); !at.empty()) c.met = at[0];
		if (c.way.empty() || t.called.size() >= 500 || (c.person >= 0 && !t.person(c.person))) continue;
		t.nextId = std::max(t.nextId, c.id + 1);
		t.called.push_back(std::move(c));
	}
}
}
