#include "Goods.h"
#include "Because.h"
#include "People.h"
#include "Save.h"
#include "Work.h"
#include <algorithm>
#include <cmath>

namespace nefes
{
static auto found(auto& all, int id) -> decltype(all.data())
{
	const auto i = std::lower_bound(all.begin(), all.end(), id, [](const Pile& p, int k) { return p.id < k; });
	return i != all.end() && i->id == id ? &*i : nullptr;
}
Pile* pile(Town& t, int id) { return found(t.piles, id); }
const Pile* pile(const Town& t, int id) { return found(t.piles, id); }
Spot middleOf(const Town& t, int place)
{
	if (const Building* b = t.building(place)) return middle(t, *b);
	const Yard* y = t.yard(place);
	if (!y || y->tiles.empty()) return { t.land.hearthX + 2.5f, t.land.hearthY + 2.5f };
	Spot m;
	for (int i : y->tiles) m.x += float(i % MapSize) + .5f, m.y += float(i / MapSize) + .5f;
	return { m.x / float(y->tiles.size()), m.y / float(y->tiles.size()) };
}
/** Town::store is always the sum of the heaps, added up anew: a sum kept in step would differ in its last digits from the one after loading, and the two towns would part. */
static void count(Town& t, int good) { float n = 0; for (const Pile& p : t.piles) if (p.good == good) n += p.n; t.store[size_t(good)] = n; }
int put(Town& t, int good, float n, Spot at, int place, float fresh, float wet)
{
	if (good < 0 || n <= 0) return -1;
	const bool house = t.building(place) != nullptr, yard = !house && t.yard(place) != nullptr;
	if (!house && !yard) at = t.walk.ground(at);                            // never where nobody can fetch it
	const int tile = int(Land::at(std::clamp(int(at.x), 0, MapSize - 1), std::clamp(int(at.y), 0, MapSize - 1)));
	t.seenGoods[size_t(good)] = 1;
	for (Pile& p : t.piles)
	{
		if (p.good != good || std::fabs(p.fresh - fresh) >= .2f || std::fabs(p.wet - wet) >= .2f) continue;
		if (house ? p.building != place : p.building >= 0 || p.yard != (yard ? place : -1) || int(p.y) * MapSize + int(p.x) != tile) continue;
		p.fresh = (p.fresh * p.n + fresh * n) / (p.n + n); p.wet = (p.wet * p.n + wet * n) / (p.n + n); p.n += n;
		count(t, good);
		return p.id;
	}
	Pile p;
	p.id = t.nextPile++; p.good = good; p.n = n; p.fresh = fresh; p.wet = wet;
	if (house) p.building = place; else if (yard) p.yard = place;
	const Spot m = house ? middleOf(t, place) : Spot{ float(tile % MapSize) + .5f, float(tile / MapSize) + .5f };
	p.x = m.x; p.y = m.y;
	t.piles.push_back(p);
	count(t, good);
	return p.id;
}
/** So much is left there now. Whoever is on the way and would find nothing, or less than half of what they come for, hears of it at once and looks for something else. */
static void hear(Town& t, int id, float left)
{
	for (Person& p : t.people)
	{
		if (p.task.what == Do::None || p.task.pile != id) continue;
		if (left <= 0 || left < p.task.n * .5f) { drop(t, p); continue; }
		p.task.n = std::min(p.task.n, left); left -= p.task.n;
	}
}
Load take(Town& t, int id, float n)
{
	Pile* p = pile(t, id);
	if (!p || n <= 0) return {};
	Load l{ p->good, std::min(n, p->n), p->fresh, p->wet };
	if (p->n - l.n < .001f) l.n = p->n;                                    // no crumbs
	p->n -= l.n;
	const float left = p->n;
	if (left <= 0) t.piles.erase(t.piles.begin() + (p - t.piles.data()));
	count(t, l.good);
	hear(t, id, left);
	return l;
}
float spend(Town& t, int good, float n, Spot from)
{
	float had = 0;
	while (n - had > .0005f)
	{
		const Pile* best = nullptr;
		float near = 1e9f;
		for (const Pile& p : t.piles) if (p.good == good) if (const float d = std::hypot(p.x - from.x, p.y - from.y); d < near) near = d, best = &p;
		if (!best) break;
		had += take(t, best->id, n - had).n;
	}
	return had;
}
void goodsAside(Town& t, const Building& b)
{
	const Spot m = middle(t, b);
	for (Pile& p : t.piles) if (p.building == b.id) p.building = -1, p.x = m.x, p.y = m.y;
	if (b.done) for (const Amount& a : t.def(b).cost) put(t, a.good, a.n, m);
}
void goodsUnder(Town& t, const Building& b)
{
	const int x1 = b.x + Town::width(t.def(b), b.turn), y1 = b.y + Town::depth(t.def(b), b.turn);
	auto aside = [&](float& x, float& y)
	{
		if (x < float(b.x) || y < float(b.y) || x >= float(x1) || y >= float(y1)) return false;
		float near = 1e9f;
		const Spot from{ x, y };
		for (int k = 0; k < 2 * (x1 - b.x + y1 - b.y); ++k)
			if (const Spot s = peopleBeside(t, b, k); std::hypot(s.x - from.x, s.y - from.y) < near) near = std::hypot(s.x - from.x, s.y - from.y), x = s.x, y = s.y;
		return true;
	};
	for (Pile& p : t.piles) if (p.building < 0 && aside(p.x, p.y)) p.yard = -1;
	for (FireAt& f : t.fires) if (f.building < 0) aside(f.x, f.y);         // the fire of the first evening burns beside the new hearth until that takes it in
}
float lies(const Town& t, int place, int good)
{
	float n = 0;
	if (place >= 0) for (const Pile& p : t.piles) if (placeOf(p) == place && (good < 0 || p.good == good)) n += p.n;
	return n;
}
float promised(const Town& t, int id)
{
	const Pile* q = pile(t, id);
	// Brought to a building site for its walls: no fire takes it, unless nothing else is left to burn. Nobody freezes beside a heap of beams.
	auto site = [&](const Pile& p) { const Building* b = t.building(p.building); return b && !b->done; };
	auto burns = [&](const Pile& p) { return t.defs->goods[size_t(p.good)].burns > 0; };
	if (q && site(*q) && (!burns(*q) || std::any_of(t.piles.begin(), t.piles.end(), [&](const Pile& p) { return burns(p) && p.n >= .2f && !site(p); }))) return q->n;
	float n = 0;
	for (const Person& p : t.people) if (p.task.what != Do::None && p.task.pile == id) n += p.task.n;
	return n;
}
float coming(const Town& t, int place, int good)
{
	float n = 0;
	for (const Person& p : t.people) if (p.task.what == Do::Carry && p.task.place == place && (good < 0 || p.task.good == good)) n += p.task.n;
	return n;
}
float roomOf(const Town& t, int place, int good)
{
	if (const Building* b = t.building(place))
	{
		const BuildingDef& d = t.def(*b);
		if (b->done && ((d.stores.empty() && good != t.defs->good("tomruk")) || std::find(d.stores.begin(), d.stores.end(), good) != d.stores.end())) return float(d.room);
	}
	else if (const Yard* y = t.yard(place); y && (y->kind == YardKind::Store || y->kind == YardKind::Drying) && ((y->takes.empty() && good != t.defs->good("tomruk")) || (size_t(good) < y->takes.size() && y->takes[size_t(good)]))) return TileRoom * float(y->tiles.size());
	return 0;
}
float roomFor(const Town& t, int place, int good)
{
	const float room = roomOf(t, place, good);
	return room > 0 ? std::max(0.f, room - lies(t, place) - coming(t, place)) : 0;
}
void goodsStart(Town& t)
{
	// What they carried over the pass: data/peoples.json, "start".
	const Json& all = t.defs->file("peoples")["peoples"][FolkIds[size_t(t.folk)]]["start"];
	const Spot m{ t.land.hearthX + 2.5f, t.land.hearthY + 2.5f };
	int k = 0;
	auto bring = [&](const std::string& id, float n)
	{
		if (const int g = t.defs->good(id); g >= 0 && n > 0) put(t, g, n, { m.x - 2 + float(k % 4) * 1.3f, m.y + 4 + float(k / 4) * 1.2f });
		++k;
	};
	auto load = [&](const std::string& id) { const int g = t.defs->good(id); return g >= 0 && portions(t, g) > 0 ? portions(t, g) : 1.f; };
	const float eaten = 2 * all["people"].num() * all["food"].num();          // portions of a full ration for so many days
	bring("odun", all["fuel"].num());
	for (const auto& [id, share] : all["of"].fields) bring(id, eaten * share.num() / load(id));
	for (const auto& [id, tiles] : all["seed"].fields) bring(id, tiles.num() / load(id));      // a portion sows a tile
	bring("alet", all["tools"].num() / 4);
	for (const auto& [id, n] : all["goods"].fields) bring(id, n.num());
}
static float ageing(const Good& g, const Pile& p) { return (1 + 3 * p.wet) / g.keeps; }      // of its freshness, a day: damp grain lasts a quarter as long
float daysLeft(const Town& t, const Pile& p) { const Good& g = t.defs->goods[size_t(p.good)]; return g.keeps > 0 ? p.fresh / ageing(g, p) : 1000; }
void goodsHour(Town& t)
{
	const Weather w = t.weather();
	for (Pile& p : t.piles)
	{
		const Good& g = t.defs->goods[size_t(p.good)];
		if (g.keeps <= 0 && g.burns <= 0) continue;
		const Building* b = t.building(p.building);
		const bool roof = b && b->done, wasDry = p.wet < .5f;
		// Rain wets what lies open in half a day; sun and wind take five days to dry it again. Snow stays on top.
		p.wet = std::clamp(p.wet + (!roof && w.rain > .05f && w.cold <= .5f ? w.rain * .1f : -(.5f + .5f * w.sun + .5f * w.wind) / 120), 0.f, 1.f);
		if (g.burns > 0 && wasDry && p.wet >= .5f && !roof && p.n >= 1)
			because(t, { .key = "wood_wet", .building = p.building, .yard = p.yard, .good = p.good, .because = because(t, { .key = "wood_open", .building = p.building, .yard = p.yard }) });
		if (g.keeps <= 0) continue;
		p.fresh = std::max(0.f, p.fresh - ageing(g, p) / 24);
		if (p.fresh > 0 || p.n < .5f) continue;                                // a few crumbs are nobody's trouble
		const int why = p.wet > .3f || !roof ? because(t, { .key = "stored_badly", .building = p.building, .yard = p.yard, .good = p.good }) : g.id == "balik" ? because(t, { .key = "unsmoked", .good = p.good }) : -1;
		because(t, { .key = "spoiled", .building = p.building, .yard = p.yard, .good = p.good, .much = p.n, .because = why });
	}
	for (size_t i = 0; i < t.piles.size(); ++i) if (t.piles[i].fresh <= 0) hear(t, t.piles[i].id, 0);
	if (std::erase_if(t.piles, [](const Pile& p) { return p.fresh <= 0; })) goodsWake(t);
}
void goodsWake(Town& t)
{
	std::fill(t.store.begin(), t.store.end(), 0.f);
	for (const Pile& p : t.piles) t.store[size_t(p.good)] += p.n;
}
Json goodsWrite(const Town& t)
{
	Json all = Json::array();
	for (const Pile& p : t.piles)
		all.push(Json::object().set("id", p.id).set("good", t.defs->goods[size_t(p.good)].id).set("n", p.n).set("x", p.x).set("y", p.y).set("building", p.building).set("yard", p.yard).set("fresh", p.fresh).set("wet", p.wet));
	return Json::object().set("next", t.nextPile).set("piles", all);
}
void goodsRead(Town& t, const Json& j)
{
	t.piles.clear();
	for (const Json& q : j["piles"].list)
	{
		Pile p;
		p.id = saved::id(q["id"]); p.good = t.defs->good(q["good"].str()); p.n = std::max(0.f, q["n"].num());
		if (p.good < 0 || p.n <= 0) { t.lost += p.good < 0; continue; }
		p.x = std::clamp(q["x"].num(64), .01f, MapSize - .01f); p.y = std::clamp(q["y"].num(64), .01f, MapSize - .01f); p.fresh = std::clamp(q["fresh"].num(1), 0.f, 1.f); p.wet = std::clamp(q["wet"].num(), 0.f, 1.f);
		p.building = t.building(q["building"].whole(-1)) ? q["building"].whole() : -1; p.yard = p.building < 0 && t.yard(q["yard"].whole(-1)) ? q["yard"].whole() : -1;
		t.piles.push_back(p);
	}
	t.nextPile = std::max(1, j["next"].whole(1));
	saved::order(t.piles, t.nextPile);
}
}
