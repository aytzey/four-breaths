#include "Town.h"
#include "People.h"
#include "Calling.h"
#include "Cistern.h"
#include "Goods.h"
#include "Elements.h"
#include "Hours.h"
#include "Lives.h"
#include "Story.h"
#include "Yards.h"
#include <algorithm>
#include <cmath>

namespace nefes
{
const char* const NeedIds[6] = { "yuva", "sofra", "icecek", "sicaklik", "huzur", "ustalik" };
static const char* const FolkNames[5] = { "Emberfolk", "Tidefolk", "Stonefolk", "Windfolk", "Commons" };
static const char* const ElementNames[4] = { "fire", "water", "earth", "air" };
static const char* const UnionNames[8] = { "", "Steam", "Emberstone", "Spark", "Bounty", "Mist", "Echo", "Four Breaths" };

// ---- small things

/** Ids only grow and everything is kept in their order. */
static auto find(auto& all, int id) -> decltype(all.data())
{
	const auto i = std::lower_bound(all.begin(), all.end(), id, [](const auto& t, int k) { return t.id < k; });
	return i != all.end() && i->id == id ? &*i : nullptr;
}
Building* Town::building(int id) { return find(buildings, id); }
Person* Town::person(int id) { return find(people, id); }
Item* Town::item(int id) { return find(items, id); }
const Building* Town::building(int id) const { return find(buildings, id); }
const Person* Town::person(int id) const { return find(people, id); }
const Item* Town::item(int id) const { return find(items, id); }
Yard* Town::yard(int id) { return find(yards, id); }
const Yard* Town::yard(int id) const { return find(yards, id); }

int needOf(const std::string& id) { for (int i = 0; i < 6; ++i) if (id == NeedIds[i]) return i; return -1; }
void tell(Town& t, Notice::Kind kind, std::string title, std::string text, int building, int person)
{
	if (t.ending.day >= 0) return;
	Notice n{ kind, std::move(title), std::move(text), building, person };
	if (const Building* b = t.building(building)) { const Spot m = middle(t, *b); n.x = m.x; n.y = m.y; }
	else if (const Person* p = t.person(person)) n.x = p->x, n.y = p->y;
	t.notices.push_back(std::move(n));
}
Spot middle(const Town& t, const Building& b) { const BuildingDef& d = t.def(b); return { b.x + Town::width(d, b.turn) / 2.f, b.y + Town::depth(d, b.turn) / 2.f }; }
float awayFrom(const Town& t, const Building& b, float x, float y)
{
	const BuildingDef& d = t.def(b);
	return std::hypot(std::max({ b.x - x, 0.f, x - b.x - Town::width(d, b.turn) }), std::max({ b.y - y, 0.f, y - b.y - Town::depth(d, b.turn) }));
}
void gain(Town& t, const std::vector<Amount>& what, float times)
{
	for (const Amount& a : what)
	{
		if (t.winter)
		{
			// The bench and the callings only know numbers: what they use leaves the nearest heaps, what they make lies down by the hearth.
			const Spot at{ t.land.hearthX + 2.5f, t.land.hearthY + 6.f };
			if (a.n * times < 0) spend(t, a.good, -a.n * times, at); else put(t, a.good, a.n * times, at);
			continue;
		}
		float& s = t.store[size_t(a.good)];
		s = std::max(0.f, s + a.n * times);
		if (a.n * times > 0) t.seenGoods[size_t(a.good)] = 1;
	}
}
static bool enough(const Town& t, const std::vector<Amount>& what) { return std::all_of(what.begin(), what.end(), [&](const Amount& a) { return t.store[size_t(a.good)] >= a.n - .001f; }); }
/** "Pine Resin" -> "pine resin" */
static std::string small(const std::string& s) { return lowered(s); }
/** "Still missing: 5 wood, 3 stone.", or empty. */
std::string missing(const Town& t, const std::vector<Amount>& what)
{
	std::string s;
	for (const Amount& a : what)
		if (const float lack = a.n - t.store[size_t(a.good)]; lack > .001f) s += (s.empty() ? "" : ", ") + std::to_string(int(std::ceil(lack - .001f))) + " " + small(t.defs->goods[size_t(a.good)].name);
	return s.empty() ? s : tr("Still missing: {0}.", s);
}
static bool onShelf(const Item& i) { return i.building < 0 && i.person < 0; }
static std::string whereabouts(const Item* i) { return !i ? "There is no such piece." : i->person >= 0 ? "You gave it away. Asking for it back would be rude." : i->building >= 0 ? "It already stands somewhere else." : ""; }

Sky Town::sky() const { const Sky s = skyAt(day); return s == Sky::Sis && callingClears(*this) ? Sky::Acik : s; }
float Town::calm() const { float s = 0; for (const Person& p : people) s += p.joy; return people.empty() ? 50 : s / float(people.size()); }
float Town::bondWith(Folk f) const { return f == Folk::Ortak ? (bond[0] + bond[1] + bond[2] + bond[3]) / 4 : bond[size_t(f)]; }
float Town::room(int good) const
{
	int barns = 0;
	for (const Building& b : buildings) barns += b.done && def(b).kind == "ambar";
	return 80.f * float(1 + barns) * std::min(1.f, 4 / std::max(1.f, defs->goods[size_t(good)].value));
}
float Town::feet(const Person& p) const
{
	const float ground = std::max(land.heightAt(p.x, p.y), 0.f);
	if (!Land::inside(int(p.x), int(p.y))) return ground;
	const size_t i = Land::at(int(p.x), int(p.y));
	const Building* b = taken[i] >= 0 ? building(taken[i]) : nullptr;
	if (!b && land.wet(int(p.x), int(p.y)) && callingIce(*this, int(p.x), int(p.y)))
	{
		float h = 0;
		for (const Pool& o : land.pools) if (std::hypot(p.x - o.x, p.y - o.y) < o.r + 1) h = o.z;
		return h + .04f;
	}
	if (!b) return path[i] == 3 ? std::max(ground, .5f) : ground;
	if (def(*b).id != "ocak") return std::max(ground, b->height);
	// Measured on the model: the stones lie at .49 m, the benches at 1.13 m; who sits has the hips .1 m above his feet's height.
	const bool sits = p.doing == Doing::Oturuyor && std::hypot(p.x - land.hearthX - 2.5f, p.y - land.hearthY - 2.5f) < 2.2f;
	return b->height + (sits ? 1.04f : .49f);
}
int Town::firstRiddle(int c) const
{
	const Compound& x = craft->compounds[size_t(c)];
	if (foundCompounds[size_t(c)] || !craft->hinted(c, bond)) return -1;
	for (const Compound::Share& s : x.of)
	{
		bool there = false;
		int first = -1;
		for (size_t g = 0; g < seenGoods.size() && !there; ++g)
		{
			const Good& o = defs->goods[g];
			const bool suits = s.goods.empty() ? std::any_of(FamilyIds, FamilyIds + 12, [&](const char* const& f) { return s.families >> (&f - FamilyIds) & 1 && o.family == f; }) : std::find(s.goods.begin(), s.goods.end(), int(g)) != s.goods.end();
			there = suits && o.bench && seenGoods[g];
			if (suits && !there && first < 0 && o.compound >= 0 && craft->compounds[size_t(o.compound)].stage < x.stage) first = firstRiddle(o.compound);
		}
		if (!there) return first;
	}
	return c;
}
int Town::riddleFor(const Slot& part) const
{
	int best = -1;
	float most = 80;                                       // better than matter without a name can be
	for (size_t i = 0; i < craft->compounds.size(); ++i)
		if (const float f = craft->fits(craft->compounds[i].sample, part); f > most)
			if (const int first = firstRiddle(int(i)); first >= 0) most = f, best = first;
	return best;
}
void Town::closer(int f, float much) { if (f >= 0 && f < 4) bond[size_t(f)] = std::clamp(bond[size_t(f)] + much * std::max(.1f, 1.1f - bond[size_t(f)] / 100), 0.f, 100.f); }
int Town::homesFree(Folk f) const
{
	int n = 0;
	for (const Building& b : buildings) if (b.done && def(b).folk == f) n += std::max(0, def(b).homes - int(b.people.size() * (def(b).kind == "ev")));
	return n;
}

// ---- the breath field

/** How much of a building's breath still reaches a point, 0 to 1. */
static float reaches(const Town& t, const Building& b, float reach, float x, float y) { return std::max(0.f, 1 - awayFrom(t, b, x, y) / (reach + .5f)); }
static void spread(Town& t, const Building& b, const Breath& gives, float reach)
{
	const BuildingDef& d = t.def(b);
	const int r = int(reach) + 1, x1 = b.x + Town::width(d, b.turn) + r, y1 = b.y + Town::depth(d, b.turn) + r;
	for (int y = std::max(0, b.y - r); y < std::min(y1, MapSize); ++y)
		for (int x = std::max(0, b.x - r); x < std::min(x1, MapSize); ++x)
			if (const float s = reaches(t, b, reach, x + .5f, y + .5f); s > 0)
				for (size_t e = 0; e < 4; ++e) t.breath[Land::at(x, y)][e] += gives[e] * s;
}
/** What an item adds to the breath of the place it stands in. */
static Breath breathOf(const Item& i) { Breath b; for (size_t e = 0; e < 4; ++e) b[e] = std::clamp(i.breath[e] * .4f, 0.f, 2.f); return b; }
/** The field is made anew as a whole, so that it never depends on what stood there before. */
void feel(Town& t)
{
	t.breath = t.land.breath;
	t.sourceSeen = t.source;
	for (size_t i = 0; i < t.breath.size(); ++i) if (const Folk f = t.land.region[i]; f != Folk::Ortak && t.source[size_t(f)]) t.breath[i][size_t(f)] += 1.5f;
	for (const Building& b : t.buildings)
	{
		if (!b.done) continue;
		const BuildingDef& d = t.def(b);
		spread(t, b, d.gives, d.reach);
		if (const Item* i = t.item(b.show)) spread(t, b, breathOf(*i), 5);
	}
	callingBreath(t);
	for (Building& b : t.buildings)
	{
		const Spot m = middle(t, b);
		b.at = t.breath[Land::at(int(m.x), int(m.y))];
		b.unity = unionOf(b.at);
	}
}
static bool pleased(Union wants, Union has) { return wants == Union::None || wants == has || has == Union::Four; }
static bool has(Union u, Union wanted) { return u == wanted || u == Union::Four; }
/** The breaths a union is made of. */
static std::array<int, 2> pair(Union u)
{
	static const std::array<int, 2> all[8] = { { 0, 1 }, { 0, 1 }, { 0, 2 }, { 0, 3 }, { 1, 2 }, { 1, 3 }, { 2, 3 }, { 0, 1 } };
	return all[size_t(u)];
}
/** "Longs for Steam: a little more water nearby would do it." */
static std::string longing(Union wants, const Breath& at)
{
	const std::array<int, 2> p = pair(wants);
	std::string lacks;
	for (int e : p) if (at[size_t(e)] < 2) lacks = lacks.empty() ? tr(ElementNames[e]) : tr("{0} and {1}", lacks, ElementNames[e]);
	return tr(lacks.empty() ? "Longs for {0}, but another breath is stronger here." : "Longs for {0}: a little more {1} nearby would do it.", UnionNames[size_t(wants)], lacks);
}

// ---- workplaces

Batch batchOf(Town& t, const Building& b)
{
	Batch a;
	if (Item* i = t.item(b.pattern))
	{
		for (const Substance& s : i->parts)
			for (const Amount& m : s.mix)
			{
				const auto k = std::find_if(a.in.begin(), a.in.end(), [&](const Amount& x) { return x.good == m.good; });
				if (k == a.in.end()) a.in.push_back(m); else k->n += m.n;
			}
		a.item = i;
	}
	else if (const auto& r = t.def(b).recipes; b.recipe >= 0 && b.recipe < int(r.size())) { const Recipe& x = r[size_t(b.recipe)]; a.in = x.in; a.out = x.out; a.hours = x.hours; }
	return a;
}
static bool full(const Town& t, const Batch& a) { return a.item ? a.item->stock >= 12 : !a.out.empty() && std::all_of(a.out.begin(), a.out.end(), [&](const Amount& o) { return t.store[size_t(o.good)] >= t.room(o.good); }); }
bool working(const Town& t) { const float h = t.hour(); return h >= 8 && h < 18 && t.festival.empty(); }
static bool makes(const Building& b, const BuildingDef& d) { return d.jobs > 0 && !d.recipes.empty() && (b.recipe >= 0 || b.pattern >= 0); }
static void begin(Town& t, Building& b)
{
	if (b.busy || !b.done || b.people.empty() || !makes(b, t.def(b))) return;
	const Batch a = batchOf(t, b);
	if (full(t, a) || !enough(t, a.in)) return;
	gain(t, a.in, -1);
	b.busy = true;
}
/** What was taken for a batch that will not be finished goes back. */
static void leaveOff(Town& t, Building& b)
{
	if (b.busy) gain(t, batchOf(t, b).in);
	b.busy = false; b.work = 0;
}
bool grows(const Town& t, const Building& b)
{
	if (b.pattern >= 0 || b.recipe < 0 || b.recipe >= int(t.def(b).recipes.size())) return false;
	for (const Amount& a : t.def(b).recipes[size_t(b.recipe)].out) if (const std::string& f = t.defs->goods[size_t(a.good)].family; f == "bitki" || f == "yiyecek") return true;
	return false;
}
/** Says how well a building works and, in a few words, what would do it good. */
static void weigh(Town& t, Building& b)
{
	const BuildingDef& d = t.def(b);
	b.says.clear();
	if (!b.done) { b.power = 0; return; }
	const Spot m = middle(t, b);
	const bool home = t.land.region[Land::at(int(m.x), int(m.y))] == d.folk, content = pleased(d.wants, b.unity);
	float joy = 0;
	for (int id : b.people) if (const Person* p = t.person(id)) joy += p->joy / float(b.people.size());
	const Item* tool = t.item(b.tool);
	b.power = (d.jobs ? float(b.people.size()) / float(d.jobs) : 1) * (b.people.empty() ? 1 : .7f + joy * .006f) * (home ? 1.15f : 1) * (content ? 1 : .5f) * (tool ? 1.1f + tool->quality * .005f : 1);
	if (has(b.unity, Union::Kortasi) && d.kind == "is") b.power *= 1.3f;
	if (has(b.unity, Union::Bereket) && grows(t, b)) b.power *= 1.5f;
	b.power *= callingBoost(t, b);

	if (d.kind == "ev")
	{
		static const char* const lines[6] = { "", "The same dinner again. Something new on the plate would help.", "Water in the cup, tea on their minds.", "Chilly inside: fire breath, hot springs or a lamp would help.", "Bare all around: something pretty or a bit of music would help.", "Idle hands: they could do with a workplace of their own folk, or a library." };
		if (b.people.empty()) { b.says = "The door is open, the chimney cold. Somebody may come in the morning."; return; }
		int worst = 1;
		std::array<float, 6> sum{};
		for (int id : b.people) if (const Person* p = t.person(id)) for (size_t n = 0; n < 6; ++n) sum[n] += p->needs[n] / float(b.people.size());
		for (int n = 2; n < 6; ++n) if (sum[size_t(n)] < sum[size_t(worst)]) worst = n;
		if (sum[size_t(worst)] < .5f) b.says = lines[worst];
		return;
	}
	if (d.jobs && !d.recipes.empty() && b.recipe < 0 && b.pattern < 0) { b.says = "Taking a rest."; return; }
	if (d.jobs && b.people.empty())
	{
		const bool room = t.homesFree(Folk::Kor) + t.homesFree(Folk::Akar) + t.homesFree(Folk::Kaya) + t.homesFree(Folk::Esin) > 0;
		b.says = room ? "Looking for a pair of hands." : "Looking for a pair of hands. A new house would bring some.";
		return;
	}
	if (makes(b, d) && !b.busy)
	{
		const Batch a = batchOf(t, b);
		if (full(t, a)) { b.says = "The shelves are full, so there's time for a nap. Another Storehouse would make room."; return; }
		for (const Amount& i : a.in)
			if (t.store[size_t(i.good)] < i.n)
			{
				b.says = tr("Waiting for {0}.", small(t.defs->goods[size_t(i.good)].name));
				for (const BuildingDef& maker : t.defs->buildings)
					if (maker.jobs && std::any_of(maker.recipes.begin(), maker.recipes.end(), [&](const Recipe& r) { return std::any_of(r.out.begin(), r.out.end(), [&](const Amount& o) { return o.good == i.good; }); }))
					{ b.says = tr("Waiting for {0} from the {1}.", small(t.defs->goods[size_t(i.good)].name), maker.name); break; }
				return;
			}
	}
	if (!content) { b.says = longing(d.wants, b.at); return; }
	if (d.jobs && int(b.people.size()) < d.jobs) { b.says = "There's room for one more worker."; return; }
	if (d.jobs && joy < 45) { b.says = "Low spirits here, and slow hands."; return; }
	if (d.kind == "is" && !tool && std::any_of(t.items.begin(), t.items.end(), [&](const Item& i) { return onShelf(i) && std::find(t.craft->blueprints[size_t(i.blueprint)].helps.begin(), t.craft->blueprints[size_t(i.blueprint)].helps.end(), b.def) != t.craft->blueprints[size_t(i.blueprint)].helps.end(); }))
		b.says = "There's a tool on your shelf that was made for this.";
}

// ---- time

/** The valley before anybody comes, of either game. */
static void untouched(Town& t, const Defs& d, const Craft& c, uint32_t seed)
{
	t = Town{};
	t.defs = &d; t.craft = &c; t.seed = seed; t.dice = Dice(seed * 2654435761u);
	t.land.make(seed);
	t.path.assign(size_t(MapSize) * MapSize, 0); t.taken.assign(t.path.size(), -1);
	t.store.assign(d.goods.size(), 0); t.seenGoods.assign(d.goods.size(), 0);
	t.openBuildings.assign(d.buildings.size(), 0); t.builtBefore.assign(d.buildings.size(), 0); t.openTechniques.assign(c.techniques.size(), 0); t.openBlueprints.assign(c.blueprints.size(), 0);
	t.foundCompounds.assign(c.compounds.size(), 0); t.foundTraits.assign(c.traits.size(), 0);
	t.bondSeen = t.bond;
	for (size_t i = 0; i < c.techniques.size(); ++i) t.openTechniques[i] = c.knows(int(i), t.bond);
	for (size_t i = 0; i < c.blueprints.size(); ++i) t.openBlueprints[i] = c.blueprints[i].bond <= t.bondWith(c.blueprints[i].folk);
	t.day = 7.8 / 24; t.version = 1;
}
void Town::start(const Defs& d, const Craft& c, uint32_t withSeed, Folk whose, int atLanding, int hard)
{
	untouched(*this, d, c, withSeed);
	winter = true; folk = whose; hardness = std::clamp(hard, 0, 2); day = 6. / 24;
	landing = std::clamp(atLanding, 0, 2);
	int nth = 0;
	for (const Landing& l : land.landings) if (l.folk == whose && nth++ <= landing) land.hearthX = int(l.x) - 2, land.hearthY = int(l.y) - 2;       // the heart of the town: here they put their coal down, and wherever the hearth is built later
	for (size_t i = 0; i < d.buildings.size(); ++i) openBuildings[i] = d.buildings[i].phase == 1 && (d.buildings[i].folk == whose || d.buildings[i].folk == Folk::Ortak);
	look(*this);
	feel(*this);
	hoursStart(*this);
}
void Town::start(const Defs& d, const Craft& c, uint32_t withSeed)
{
	untouched(*this, d, c, withSeed);
	for (size_t i = 0; i < d.buildings.size(); ++i) openBuildings[i] = d.buildings[i].bond <= bondWith(d.buildings[i].folk);
	for (const auto& [good, n] : { std::pair("odun", 60), { "tas", 40 }, { "kil", 24 }, { "meyve", 30 }, { "su", 20 }, { "ot", 8 } }) if (const int g = d.good(good); g >= 0) gain(*this, { { g, float(n) } });
	look(*this);
	if (const int o = d.building("ocak"); o >= 0)
	{
		// It has always stood there.
		for (int y = land.hearthY; y < land.hearthY + 5; ++y) for (int x = land.hearthX; x < land.hearthX + 5; ++x) taken[Land::at(x, y)] = nextId;
		Building b;
		b.id = nextId++; b.def = o; b.x = land.hearthX; b.y = land.hearthY; b.built = 1; b.done = true;
		b.height = land.heightAt(b.x + 2.5f, b.y + 2.5f);
		buildings.push_back(std::move(b));
		look(*this, land.hearthX, land.hearthY, land.hearthX + 5, land.hearthY + 5);
	}
	feel(*this);
	peopleStart(*this);
	callingStart(*this);
	storyStart(*this);
}
/** Bonds that have grown open buildings, techniques and patterns. What opens in the same moment comes in one notice. */
static void unlock(Town& t)
{
	if (t.bond == t.bondSeen) return;
	for (size_t f = 0; f < 4; ++f) t.bond[f] = std::clamp(t.bond[f], 0.f, 100.f);
	const std::array<float, 4> old = t.bondSeen;
	static const char* const One[] = { "New building: {0}", "New technique: {0}", "New blueprint: {0}" }, *const Many[] = { "New buildings: {0}", "New techniques: {0}", "New blueprints: {0}" };
	std::string names[3], note;
	int fresh = 0;
	auto opens = [&](int kind, const std::string& name, const std::string& words) { names[kind] += (names[kind].empty() ? "" : ", ") + name; note = words; ++fresh; };
	for (size_t i = 0; i < t.defs->buildings.size(); ++i)
		if (const BuildingDef& d = t.defs->buildings[i]; !t.openBuildings[i] && d.bond <= t.bondWith(d.folk)) t.openBuildings[i] = 1, opens(0, d.name, d.note);
	for (size_t i = 0; i < t.craft->techniques.size(); ++i)
		if (!t.openTechniques[i] && t.craft->knows(int(i), t.bond)) t.openTechniques[i] = 1, opens(1, t.craft->techniques[i].name, t.craft->techniques[i].note);
	for (size_t i = 0; i < t.craft->blueprints.size(); ++i)
		if (const Blueprint& b = t.craft->blueprints[i]; !t.openBlueprints[i] && b.bond <= t.bondWith(b.folk)) t.openBlueprints[i] = 1, opens(2, b.name, b.note);
	if (fresh == 1) for (int k = 0; k < 3; ++k) { if (!names[k].empty()) tell(t, Notice::Unlock, tr(One[k], names[k]), note); }
	else if (fresh)
	{
		std::string all;
		for (int k = 0; k < 3; ++k) if (!names[k].empty()) all += (all.empty() ? "" : " ") + tr((names[k].find(", ") != std::string::npos ? Many : One)[k], names[k]) + ".";
		tell(t, Notice::Unlock, tr("{0} new things to make", fresh), all);
	}
	t.bondSeen = t.bond;
	for (size_t f = 0; f < 4; ++f) if (int(t.bond[f]) > int(old[f])) storyEvent(t, "bond", int(f));
}
static void minute(Town& t, int64_t m)
{
	if (t.source != t.sourceSeen) feel(t);
	unlock(t);
	const bool work = working(t);
	for (size_t i = 0; i < t.buildings.size(); ++i)
	{
		Building& b = t.buildings[i];
		if (work) begin(t, b);
		if (b.id % 10 == m % 10) weigh(t, b);
	}
	peopleMinute(t, m);
	callingMinute(t, m);
}
static void hour(Town& t, int h)
{
	if (h == 7) peopleMorning(t);
	if (h >= 11 && h <= 20 && h % 3 == 2)
	{
		// A good day brings a folk closer. Each at its own hour, so that not everything opens at once.
		const int f = (h - 11) / 3;
		float joy = 0; int n = 0;
		for (const Person& p : t.people) if (p.folk == Folk(f)) joy += p.joy, ++n;
		if (n) t.closer(f, std::clamp((joy / float(n) - 35) / 40, 0.f, 1.2f) * std::min(1.f, .4f + .1f * float(n)));
	}
	storyHour(t, h);
}
static void step(Town& t, double days)
{
	const int64_t m = int64_t(t.day * 1440), h = int64_t(t.day * 24);
	t.day += days;
	const float s = float(days * 360), hours = float(days * 24);
	bool changed = false;
	for (size_t i = 0; i < t.buildings.size(); ++i)
	{
		Building& b = t.buildings[i];
		if (!b.done)
		{
			const BuildingDef& d = t.def(b);
			b.built = std::min(1.f, b.built + s / (6 + .5f * float(d.w * d.d)));
			if (b.built < 1) continue;
			b.done = changed = true;
			tell(t, Notice::Built, d.name, d.note, b.id);
			if (!t.builtBefore[size_t(b.def)]) t.closer(int(d.folk), 1.5f);       // the first of its kind makes its folk feel at home
			t.builtBefore[size_t(b.def)] = 1;
			storyEvent(t, "built", b.id);
		}
		else if (b.busy && working(t))
		{
			Batch a;
			const float need = b.pattern >= 0 ? 4 : t.def(b).recipes[size_t(b.recipe)].hours;
			if ((b.work += hours * b.power / need) < 1) continue;
			a = batchOf(t, b);
			gain(t, a.out);
			if (a.item) a.item->stock += 2;
			b.work = 0; b.busy = false;
			peopleCarry(t, b, a.out.empty() ? -1 : a.out[0].good);
		}
	}
	if (changed) feel(t);
	peopleMove(t, days);
	for (int64_t k = m + 1; k <= int64_t(t.day * 1440); ++k) minute(t, k);
	for (int64_t k = h + 1; k <= int64_t(t.day * 24); ++k) hour(t, int(k % 24));
}
void Town::tick(double days)
{
	if (!defs) return;
	constexpr double Longest = 1. / 2880;                                  // an eighth of a second at 1x: nobody walks through a corner
	for (; days > 1e-12; days -= Longest) winter ? hoursStep(*this, std::min(days, Longest)) : step(*this, std::min(days, Longest));
	if (notices.size() > 400) notices.erase(notices.begin(), notices.end() - 200);      // nobody reads them (tests, a tape)
}

// ---- verbs: ground

/** Whether the ground takes it; `self` may already stand there. */
static std::string stands(const Town& t, const BuildingDef& d, int x, int y, int turn, int self)
{
	const int w = Town::width(d, turn), e = Town::depth(d, turn);
	if (!Land::inside(x, y) || !Land::inside(x + w - 1, y + e - 1)) return "That's outside the valley.";
	bool wet = false, firm = false;
	float low = 1e9f, high = -1e9f;
	for (int b = y - 1; b <= y + e; ++b)
		for (int a = x - 1; a <= x + w; ++a)
		{
			if (!Land::inside(a, b)) continue;
			const size_t i = Land::at(a, b);
			const bool under = a >= x && b >= y && a < x + w && b < y + e, corner = (a < x || a >= x + w) && (b < y || b >= y + e);
			if (!under) { firm |= !corner && (!t.land.wet(a, b) || t.path[i]); continue; }
			if (t.taken[i] >= 0 && t.taken[i] != self) return tr("This spot belongs to the {0}.", t.def(*t.building(t.taken[i])).name);
			if (liesHere(t, a, b)) return "Somebody lies here.";
			if (t.land.ground[i] == Ground::Lav) return "No building on lava. Let it cool first, a thousand years or so.";
			if (t.land.wet(a, b)) { if (t.land.abyss(a + .5f, b + .5f) > 0) return "Nothing but cloud down there. Pretty, but it won't hold."; if (!d.shore) return "That's water."; wet = true; if (t.land.heightAt(a + .5f, b + .5f) < -4) return "Too deep here."; }
			else { const float h = t.land.heightAt(a + .5f, b + .5f); low = std::min(low, h); high = std::max(high, h); }
		}
	if (wet && !firm) return "It has to touch the shore or a boardwalk.";
	if (high - low > 6) return "Too steep here. A little to the side?";
	if (isCistern(t, d) && !feedOf(t, d, x, y, turn).enough()) return "No water reaches this place. Build it by the stream, or at the foot of a slope.";
	return "";
}
/** The tiles once around a house, one after the other. */
static std::vector<std::pair<int, int>> ringOf(int x, int y, int w, int e)
{
	std::vector<std::pair<int, int>> ring;
	for (int a = x - 1; a < x + w; ++a) ring.push_back({ a, y - 1 });
	for (int b = y - 1; b < y + e; ++b) ring.push_back({ x + w, b });
	for (int a = x + w; a > x - 1; --a) ring.push_back({ a, y + e });
	for (int b = y + e; b > y - 1; --b) ring.push_back({ x - 1, b });
	return ring;
}
/** Into how many stretches of open ground it falls. */
static int stretchesOf(const std::vector<std::pair<int, int>>& ring, auto&& open)
{
	int n = 0;
	for (size_t k = 0; k < ring.size(); ++k) { const auto& [a, b] = ring[k]; const auto& [c, f] = ring[(k + 1) % ring.size()]; n += !open(a, b) && open(c, f); }
	return n;
}
/** Whether a house here would shut somebody or something in: everything people go to has to stay in one piece. Only of the new game, where they walk to what they need. */
static bool cutsOff(const Town& t, const BuildingDef& d, int x, int y, int turn, int self)
{
	const int w = Town::width(d, turn), e = Town::depth(d, turn);
	const Building* old = t.building(self);
	auto in = [](int a, int b, int x0, int y0, int wide, int deep) { return a >= x0 && b >= y0 && a < x0 + wide && b < y0 + deep; };
	auto open = [&](int a, int b) { return Land::inside(a, b) && !in(a, b, x, y, w, e) && (t.walk.open(a, b) || (old && in(a, b, old->x, old->y, Town::width(d, old->turn), Town::depth(d, old->turn)))); };
	auto beside = [&](int x0, int y0, int wide, int deep, auto good)
	{
		for (int a = x0; a < x0 + wide; ++a) if (good(a, y0 - 1) || good(a, y0 + deep)) return true;
		for (int b = y0; b < y0 + deep; ++b) if (good(x0 - 1, b) || good(x0 + wide, b)) return true;
		return false;
	};
	if (!beside(x, y, w, e, open)) return true;
	// Once around it: where the open ground is one single stretch, nothing can be cut in two. That is so nearly everywhere.
	const std::vector<std::pair<int, int>> ring = ringOf(x, y, w, e);
	const int stretches = stretchesOf(ring, open);
	const bool touches = std::any_of(ring.begin(), ring.end(), [&](const auto& s) { return Land::inside(s.first, s.second) && t.taken[Land::at(s.first, s.second)] >= 0; });
	if (stretches < 2 && !touches) return false;
	std::vector<uint8_t> piece(size_t(MapSize) * MapSize, 0);
	std::vector<int> todo;
	int main = 0, most = 0;
	uint8_t n = 0;
	for (const auto& [a, b] : ring)
	{
		if (!open(a, b) || piece[Land::at(a, b)]) continue;
		int size = 0;
		piece[Land::at(a, b)] = ++n;
		todo.push_back(int(Land::at(a, b)));
		while (!todo.empty())
		{
			const int px = todo.back() % MapSize, py = todo.back() / MapSize;
			todo.pop_back(); ++size;
			for (const auto& [dx, dy] : { std::pair(1, 0), { -1, 0 }, { 0, 1 }, { 0, -1 } }) if (open(px + dx, py + dy) && !piece[Land::at(px + dx, py + dy)]) piece[Land::at(px + dx, py + dy)] = n, todo.push_back(int(Land::at(px + dx, py + dy)));
		}
		if (size > most) most = size, main = n;
	}
	auto fine = [&](int a, int b) { return Land::inside(a, b) && piece[Land::at(a, b)] == main; };
	auto lost = [&](int a, int b) { return Land::inside(a, b) && piece[Land::at(a, b)] && piece[Land::at(a, b)] != main; };       // it was in one piece with the rest until now
	if (!beside(x, y, w, e, fine)) return true;
	for (const Person& p : t.people) if (lost(int(p.x), int(p.y))) return true;
	for (const Pile& p : t.piles) if (p.building < 0 && lost(int(p.x), int(p.y))) return true;
	for (const Yard& q : t.yards) for (int i : q.tiles) if (lost(i % MapSize, i / MapSize)) return true;
	for (const Building& b : t.buildings)
	{
		if (b.id == self) continue;
		const int bw = Town::width(t.def(b), b.turn), be = Town::depth(t.def(b), b.turn);
		for (int q = b.y; q < b.y + be; ++q) for (int p = b.x; p < b.x + bw; ++p) if (lost(p, q)) return true;       // the stones around the hearth
		if (beside(b.x, b.y, bw, be, [&](int p, int q) { return Land::inside(p, q) && t.walk.open(p, q); }) && !beside(b.x, b.y, bw, be, fine)
			&& (beside(b.x, b.y, bw, be, lost) || beside(b.x, b.y, bw, be, [&](int p, int q) { return in(p, q, x, y, w, e); }))) return true;
	}
	return false;
}
constexpr const char* NoWay = "That would close the last way through.";
std::string Town::mayPlace(int i, int x, int y, int turn) const
{
	if (i < 0 || i >= int(defs->buildings.size())) return "There is no such building.";
	const BuildingDef& d = defs->buildings[size_t(i)];
	if (d.once && std::any_of(buildings.begin(), buildings.end(), [&](const Building& b) { return b.def == i; })) return "One of these is enough for any valley.";
	if (!openBuildings[size_t(i)] && winter) return "Nobody here knows how to build that.";
	if (!openBuildings[size_t(i)]) return tr(d.folk == Folk::Ortak ? "Opens at bond {0}, all four folks taken together." : "Opens at bond {0} with the {1}.", d.bond, FolkNames[size_t(d.folk)]);
	if (std::string no = stands(*this, d, x, y, turn, -1); !no.empty()) return no;
	if (winter && cutsOff(*this, d, x, y, turn, -1)) return NoWay;
	return winter ? "" : missing(*this, d.cost);                          // in the new game the builders fetch it, when there is some
}
std::string Town::mayMove(int id, int x, int y, int turn) const
{
	const Building* b = building(id);
	if (!b) return "There is no such building.";
	if (def(*b).id == "ocak") return "The hearth stays where it is. Everything else was put around it.";
	if (std::string no = stands(*this, def(*b), x, y, turn, id); !no.empty()) return no;
	return winter && cutsOff(*this, def(*b), x, y, turn, id) ? NoWay : "";
}
/** Trees and stones give way to houses and paths, and come back when those go. */
void clearPlants(Town& t, float x0, float y0, float x1, float y1)
{
	for (Plant& p : t.land.plants)
	{
		if (p.x < x0 || p.y < y0 || p.x > x1 || p.y > y1) continue;
		p.gone = p.away || (Land::inside(int(p.x), int(p.y)) && t.path[Land::at(int(p.x), int(p.y))]);
		for (float dy : { -.4f, .4f }) for (float dx : { -.4f, .4f }) if (const int a = int(p.x + dx), b = int(p.y + dy); Land::inside(a, b) && t.taken[Land::at(a, b)] >= 0) p.gone = true;
	}
}
void look(Town& t, int x0, int y0, int x1, int y1)
{
	t.walk.look(t.land, t.path, t.taken, x0, y0, x1, y1);
	if (t.winter)
	{
		for (int y = std::max(y0, 0); y <= std::min(y1, MapSize - 1); ++y) for (int x = std::max(x0, 0); x <= std::min(x1, MapSize - 1); ++x) if (float& c = t.walk.cost[Land::at(x, y)]; c == Walk::Wade && elementsDeep(t, x, y)) c = 60;
		// Boulders stand in the way, trunks are walked around. How wide the feet of the models are, in tiles.
		static const std::pair<const char*, float> Stones[] = { { "doga_bazalt1", 1.1f }, { "doga_bazalt2", 1.1f }, { "doga_karkaya", .85f }, { "doga_kaya1", .85f }, { "doga_kaya2", 1.05f }, { "doga_asi1", .55f }, { "doga_asi2", 1.05f }, { "doga_solgun1", .65f }, { "doga_solgun2", 1.1f }, { "doga_buz1", .95f }, { "doga_buz2", 1.1f } };
		static const char* const Trunks[] = { "doga_ladin", "doga_ardic", "doga_karacam", "doga_kamelya", "doga_mese", "doga_hus", "doga_hurma", "doga_ginkgo" };
		for (const Plant& p : t.land.plants)
		{
			if (p.gone || p.x < float(x0) - 2 || p.y < float(y0) - 2 || p.x > float(x1) + 3 || p.y > float(y1) + 3) continue;
			auto worse = [&](int x, int y, float cost) { if (x >= x0 && y >= y0 && x <= x1 && y <= y1 && Land::inside(x, y) && !t.path[Land::at(x, y)]) if (float& c = t.walk.cost[Land::at(x, y)]; c < cost) c = cost; };
			const auto stone = std::find_if(std::begin(Stones), std::end(Stones), [&](const auto& s) { return p.mesh == s.first; });
			if (stone == std::end(Stones)) { if (std::find(std::begin(Trunks), std::end(Trunks), p.mesh) != std::end(Trunks)) worse(int(p.x), int(p.y), 9); continue; }
			const float r = stone->second * p.size;
			for (int y = int(p.y - r); y <= int(p.y + r); ++y) for (int x = int(p.x - r); x <= int(p.x + r); ++x) if (std::hypot(float(x) + .5f - p.x, float(y) + .5f - p.y) < r) worse(x, y, 50);
		}
	}
	callingLook(t, x0, y0, x1, y1);
}
void dig(Town& t, int c, float to)
{
	t.land.height[size_t(c)] = to;
	if (const auto k = std::lower_bound(t.dug.begin(), t.dug.end(), c); k == t.dug.end() || *k != c) t.dug.insert(k, c);
}
/** Puts the building on its ground: the floor is level, the land around it leans softly towards it, neighbours keep theirs. */
static void settle(Town& t, Building& b)
{
	const BuildingDef& d = t.def(b);
	const int w = Town::width(d, b.turn), e = Town::depth(d, b.turn), x0 = b.x, y0 = b.y, x1 = x0 + w, y1 = y0 + e;
	Land& l = t.land;
	auto others = [&](int x, int y) -> int
	{
		for (int k = 0; k < 4; ++k) if (const int a = x - (k & 1), c = y - (k >> 1); Land::inside(a, c) && t.taken[Land::at(a, c)] >= 0 && t.taken[Land::at(a, c)] != b.id) return t.taken[Land::at(a, c)];
		return -1;
	};
	float sum = 0, beside = 0;
	int n = 0, neighbours = 0;
	bool wet = false;
	for (int y = y0; y <= y1; ++y)
		for (int x = x0; x <= x1; ++x)
		{
			if (l.corner(x, y) > .05f) sum += l.corner(x, y), ++n; else wet = true;
			if (others(x, y) >= 0) beside += l.corner(x, y), ++neighbours;
		}
	b.height = std::max(n ? sum / float(n) : 0, .6f);
	if (wet) b.height = std::min(b.height, 1.2f);
	else if (neighbours && std::fabs(beside / float(neighbours) - b.height) < 1) b.height = beside / float(neighbours);       // one terrace with the house next door
	constexpr int Ring = 3;
	for (int y = std::max(0, y0 - Ring); y <= std::min(MapSize, y1 + Ring); ++y)
		for (int x = std::max(0, x0 - Ring); x <= std::min(MapSize, x1 + Ring); ++x)
		{
			const float h = l.corner(x, y);
			const float away = std::hypot(float(std::max({ x0 - x, 0, x - x1 })), float(std::max({ y0 - y, 0, y - y1 }))) / (Ring + .5f);
			if (away >= 1 || h <= .05f || others(x, y) >= 0) continue;
			const float s = away * away * (3 - 2 * away);
			// On the shore the house stands on its posts: the ground only may not come through the floor.
			const float to = wet ? std::min(h, b.height - .15f + s * 4) : b.height + (h - b.height) * s;
			if (to != h) dig(t, y * (MapSize + 1) + x, to);
		}
}
void townWake(Town& t)
{
	clearPlants(t, 0, 0, MapSize, MapSize);
	look(t);
	feel(t);
}
/** After a building came or went: what its ground means for everybody else. */
static void around(Town& t, const Building& b)
{
	const BuildingDef& d = t.def(b);
	const int x1 = b.x + Town::width(d, b.turn), y1 = b.y + Town::depth(d, b.turn);
	clearPlants(t, b.x - 1.f, b.y - 1.f, x1 + 1.f, y1 + 1.f);
	look(t, b.x - 4, b.y - 4, x1 + 4, y1 + 4);
	peopleAside(t, b.x, b.y, x1, y1, b.id);
	if (t.winter) elementsLook(t, b.x - 1, b.y - 1, x1, y1);
	++t.version;
}
static void take(Town& t, const Building& b, int id)
{
	const BuildingDef& d = t.def(b);
	for (int y = b.y; y < b.y + Town::depth(d, b.turn); ++y) for (int x = b.x; x < b.x + Town::width(d, b.turn); ++x) { t.taken[Land::at(x, y)] = id; if (id >= 0) t.path[Land::at(x, y)] = 0; }
}
std::string Town::place(int i, int x, int y, int turn)
{
	turn &= 3;
	if (std::string no = mayPlace(i, x, y, turn); !no.empty()) return no;
	if (!winter) gain(*this, defs->buildings[size_t(i)].cost, -1);
	else if (defs->buildings[size_t(i)].id == "ocak") land.hearthX = x, land.hearthY = y;
	Building b;
	b.id = nextId++; b.def = i; b.x = x; b.y = y; b.turn = turn;
	take(*this, b, b.id);
	settle(*this, b);
	buildings.push_back(std::move(b));
	around(*this, buildings.back());
	if (winter) yardsUnder(*this, buildings.back()), goodsUnder(*this, buildings.back());
	return "";
}
std::string Town::move(int id, int x, int y, int turn)
{
	turn &= 3;
	if (std::string no = mayMove(id, x, y, turn); !no.empty()) return no;
	Building& b = *building(id);
	take(*this, b, -1);
	around(*this, b);
	b.x = x; b.y = y; b.turn = turn;
	take(*this, b, id);
	settle(*this, b);
	around(*this, b);
	if (winter) yardsUnder(*this, b), goodsUnder(*this, b);
	feel(*this);
	return "";
}
std::string Town::remove(int id)
{
	Building* b = building(id);
	if (!b) return "There's nothing to take down here.";
	if (def(*b).id == "ocak") return "Not the hearth. Without it these are only houses.";
	leaveOff(*this, *b);
	if (winter) goodsAside(*this, *b); else gain(*this, def(*b).cost);
	for (int i : { b->tool, b->show }) if (Item* it = item(i)) it->building = -1;
	for (int p : b->people) if (Person* q = person(p)) { if (q->home == id) q->home = -1; if (q->job == id) q->job = -1; }
	const Building gone = *b;
	take(*this, gone, -1);
	buildings.erase(buildings.begin() + (b - buildings.data()));
	around(*this, gone);
	feel(*this);
	tell(*this, Notice::Removed, def(gone).name, winter ? "Taken down. What it was made of lies where it stood." : "Taken down. Everything it cost is back in the storehouse.");
	const Spot m = middle(*this, gone);
	notices.back().x = m.x; notices.back().y = m.y;
	return "";
}
std::string Town::layPath(int x, int y, int kind)
{
	if (!Land::inside(x, y)) return "That's outside the valley.";
	const size_t i = Land::at(x, y);
	if (kind)
	{
		if (taken[i] >= 0) return "There's a building in the way.";
		if (liesHere(*this, x, y)) return "Somebody lies here.";
		if (land.ground[i] == Ground::Lav) return "Whoever walks here will never need shoes again.";
		if (land.wet(x, y)) { if (land.abyss(x + .5f, y + .5f) > 0) return "Nothing but cloud down there. Pretty, but it won't hold."; if (land.heightAt(x + .5f, y + .5f) < -4) return "Too deep here."; kind = 3; }
		kind = std::clamp(kind, 1, 3);
	}
	if (path[i] == kind) return "";
	path[i] = uint8_t(kind);
	clearPlants(*this, float(x) - 1, float(y) - 1, float(x) + 2, float(y) + 2);
	look(*this, x, y, x, y);
	++version;
	return "";
}

// ---- verbs: work and things

std::string Town::setRecipe(int id, int r)
{
	Building* b = building(id);
	if (!b || def(*b).recipes.empty()) return "There's no work to choose here.";
	if (r < -1 || r >= int(def(*b).recipes.size())) return "There is no such recipe.";
	if (b->recipe == r && b->pattern < 0) return "";
	leaveOff(*this, *b);
	b->recipe = r; b->pattern = -1;
	weigh(*this, *b);
	return "";
}
std::string Town::setPattern(int id, int i)
{
	Building* b = building(id);
	if (!b || !def(*b).jobs || def(*b).recipes.empty()) return "Only a workplace can copy a piece.";
	if (i >= 0)
	{
		const Item* it = item(i);
		if (!it) return "There is no such piece.";
		const Blueprint& p = craft->blueprints[size_t(it->blueprint)];
		if (std::find(p.makers.begin(), p.makers.end(), b->def) == p.makers.end())
		{
			std::string who;
			for (int m : p.makers) who = who.empty() ? defs->buildings[size_t(m)].name : tr("{0} or the {1}", who, defs->buildings[size_t(m)].name);
			return who.empty() ? "There'll never be a second one. It's yours alone." : tr("For more of these, ask the {0}.", who);
		}
	}
	leaveOff(*this, *b);
	b->pattern = std::max(i, -1);
	weigh(*this, *b);
	return "";
}
std::string Town::setTool(int id, int i)
{
	Building* b = building(id);
	if (!b || !def(*b).jobs) return "Only a workplace can use a tool.";
	Item* it = item(i);
	if (i >= 0)
	{
		if (i == b->tool) return "";
		if (std::string no = whereabouts(it); !no.empty()) return no;
		const std::vector<int>& helps = craft->blueprints[size_t(it->blueprint)].helps;
		if (std::find(helps.begin(), helps.end(), b->def) == helps.end()) return "A fine thing, but no help in this trade.";
	}
	if (Item* before = item(b->tool)) before->building = -1;
	b->tool = it ? i : -1;
	if (it) it->building = id;
	weigh(*this, *b);
	return "";
}
std::string Town::showItem(int i, int id)
{
	Building* b = building(id);
	if (!b || (def(*b).kind != "sus" && def(*b).kind != "anit")) return "Pieces are shown on decorations and monuments.";
	Item* it = item(i);
	if (i >= 0)
	{
		if (i == b->show) return "";
		if (!b->done) return "Not finished yet. Almost.";
		if (std::string no = whereabouts(it); !no.empty()) return no;
		if (def(*b).kind == "anit" && craft->blueprints[size_t(it->blueprint)].monument != def(*b).id) return def(*b).id == "ocak" ? "Whatever stands on the hearth ends up a little burnt. Try a decoration." : "The Source is waiting for something else. Ask the elder.";
	}
	if (Item* before = item(b->show)) before->building = -1;
	b->show = it ? i : -1;
	if (it) it->building = id;
	feel(*this);
	if (it) storyEvent(*this, "shown", i);
	return "";
}
std::string Town::give(int i, int who)
{
	Item* it = item(i);
	Person* p = person(who);
	if (!p) return "There's nobody to give it to.";
	if (std::string no = whereabouts(it); !no.empty()) return no;
	const auto had = std::count_if(items.begin(), items.end(), [&](const Item& o) { return o.person == who; });
	const float love = p->folk == Folk::Ortak ? 0 : it->love[size_t(p->folk)];
	it->person = who;
	p->joy = std::min(100.f, p->joy + 8 + it->quality * .1f + love * 5);
	closer(int(p->folk), std::max(.3f, .5f + it->quality * .02f + love * .5f) / float(1 + had));
	peopleSay(*this, *p, "hediye", it->name);
	tell(*this, Notice::Joy, p->name, p->thought, -1, who);
	storyEvent(*this, "given", i);
	return "";
}
void Town::study(const Substance& s)
{
	if (s.empty()) return;
	for (int i : s.traits)
		if (!foundTraits[size_t(i)]) foundTraits[size_t(i)] = 1, tell(*this, Notice::Discovery, tr("New trait: {0}", craft->traits[size_t(i)].name), craft->traits[size_t(i)].note);
	if (s.compound < 0 || foundCompounds[size_t(s.compound)]) return;
	foundCompounds[size_t(s.compound)] = 1;
	seenGoods[size_t(craft->compounds[size_t(s.compound)].good)] = 1;       // may lie on the bench from now on, for the longer chains
	tell(*this, Notice::Discovery, craft->compounds[size_t(s.compound)].name, craft->compounds[size_t(s.compound)].note);
	storyEvent(*this, "compound", s.compound);
}
std::string Town::keep(const Substance& s)
{
	if (s.compound < 0) return "Matter without a name gets lost on a shelf. Turn it into something first.";
	if (std::string no = missing(*this, s.mix); !no.empty()) return no;
	float all = 0;
	for (const Amount& a : s.mix) all += a.n;
	gain(*this, s.mix, -1);
	gain(*this, { { craft->compounds[size_t(s.compound)].good, all } });
	study(s);
	return "";
}
std::string Town::finish(int b, const std::vector<Substance>& parts, int& made)
{
	made = -1;
	if (b < 0 || b >= int(craft->blueprints.size())) return "Choose a blueprint first.";
	const Blueprint& p = craft->blueprints[size_t(b)];
	if (!openBlueprints[size_t(b)]) return "This blueprint is still closed.";
	std::vector<Amount> all;
	for (size_t i = 0; i < p.slots.size(); ++i)
	{
		if (i >= parts.size() || parts[i].empty()) return tr("Still empty: {0}.", small(p.slots[i].name));
		if (craft->fits(parts[i], p.slots[i]) < 0) return tr("Not the right matter for this part: {0}.", small(p.slots[i].name));
		for (const Amount& a : parts[i].mix)
		{
			const auto k = std::find_if(all.begin(), all.end(), [&](const Amount& x) { return x.good == a.good; });
			if (k == all.end()) all.push_back(a); else k->n += a.n;
		}
	}
	if (std::string no = missing(*this, all); !no.empty()) return no;
	gain(*this, all, -1);
	Item i = craft->assemble(b, parts);
	made = i.id = nextId++;
	tell(*this, Notice::Made, i.name, gradeOf(i.quality));
	items.push_back(std::move(i));
	for (const Substance& s : parts) study(s);
	storyEvent(*this, "made", made);
	return "";
}
std::string Town::fulfil(int wish, int i) { return storyFulfil(*this, wish, i); }
std::string Town::barter(const std::vector<Amount>& gives, const std::vector<Amount>& takes)
{
	if (!visitor.here) return "There's nobody to trade with right now.";
	float ours = 0, theirs = 0;
	for (const Amount& a : gives)
	{
		if (a.good < 0 || a.n < 0) return "That's not a trade.";
		const bool wanted = std::any_of(visitor.wants.begin(), visitor.wants.end(), [&](const Amount& w) { return w.good == a.good; });
		ours += a.n * defs->goods[size_t(a.good)].value * (wanted ? 1.5f : 1);
	}
	for (const Amount& a : takes)
	{
		if (a.good < 0 || a.n < 0) return "That's not a trade.";
		float there = 0;
		for (const Amount& b : visitor.brings) if (b.good == a.good) there += b.n;
		if (there < a.n - .001f) return tr("That's more {0} than {1} brought.", small(defs->goods[size_t(a.good)].name), visitor.name);
		theirs += a.n * defs->goods[size_t(a.good)].value;
	}
	if (theirs <= 0) return "Pick something from the other side first.";
	if (std::string no = missing(*this, gives); !no.empty()) return no;
	if (ours < theirs - .01f) return tr("{0} looks at your side of the scales, then at you. A little more.", visitor.name);
	gain(*this, gives, -1);
	gain(*this, takes);
	for (const Amount& a : takes)
	{
		float left = a.n;
		for (Amount& b : visitor.brings) if (b.good == a.good) { const float n = std::min(left, b.n); b.n -= n; left -= n; }
	}
	visitor.brings.erase(std::remove_if(visitor.brings.begin(), visitor.brings.end(), [](const Amount& a) { return a.n < .01f; }), visitor.brings.end());
	for (const Amount& a : gives) for (Amount& w : visitor.wants) if (w.good == a.good) w.n -= a.n;
	visitor.wants.erase(std::remove_if(visitor.wants.begin(), visitor.wants.end(), [](const Amount& a) { return a.n < .01f; }), visitor.wants.end());
	storyEvent(*this, "barter", 0);
	return "";
}
void Town::rename(int id, const std::string& name)
{
	Item* i = item(id);
	const size_t a = name.find_first_not_of(" \t\n");
	if (!i || a == std::string::npos) return;
	size_t end = std::min(name.size(), a + 60);
	while (end < name.size() && (name[end] & 0xC0) == 0x80) --end;         // not in the middle of a letter
	i->name = name.substr(a, end - a);
}
std::string Town::longer(int i, int x, int y, int turn) const
{
	if (!winter) return "";
	const int w = width(defs->buildings[size_t(i)], turn), e = depth(defs->buildings[size_t(i)], turn);
	const std::vector<std::pair<int, int>> ring = ringOf(x, y, w, e);
	if (stretchesOf(ring, [&](int a, int b) { return walk.open(a, b); }) < 2) return "";       // nothing is cut in two, and so it is nearly everywhere
	Walk now;
	now.cost = walk.cost;                                                  // only the prices: the maps of all places are several MB in a big town
	Walk then = now;
	for (int b = y; b < y + e; ++b) for (int a = x; a < x + w; ++a) if (Land::inside(a, b)) then.cost[Land::at(a, b)] = 60;
	++then.version;
	// From the side of the house where it means the most.
	const Spot hearth = walk.ground({ land.hearthX + 2.5f, land.hearthY + 2.5f });
	const Walk::Map &short_ = now.around(-1, hearth), &long_ = then.around(-1, hearth);
	int worst = 0;
	Spot from;
	for (const auto& [a, b] : ring)
		if (now.open(a, b)) if (const int more = std::min<int>(long_.far[Land::at(a, b)], 60000) - short_.far[Land::at(a, b)]; more > worst) worst = more, from = { float(a) + .5f, float(b) + .5f };
	auto steps = [&](Walk& on, const Walk::Map& m) { float n = 0; Spot was = from; for (const Spot& s : on.along(m, false, from, hearth)) n += std::hypot(s.x - was.x, s.y - was.y), was = s; return int(std::lround(n)); };
	const int was = worst > 300 ? steps(now, short_) : 0, will = worst > 300 ? steps(then, long_) : 0;
	return will >= 3 * was && will >= was + 30 ? tr("Here it closes the short way to the hearth: {0} steps instead of {1}.", will, was) : "";
}
Town::Guess Town::guess(int i, int x, int y, int turn) const
{
	Guess g;
	const BuildingDef& d = defs->buildings[size_t(i)];
	const int a = std::clamp(x + width(d, turn) / 2, 0, MapSize - 1), b = std::clamp(y + depth(d, turn) / 2, 0, MapSize - 1);
	const Union was = unionOf(breath[Land::at(a, b)]);
	g.at = breath[Land::at(a, b)];
	for (size_t e = 0; e < 4; ++e) g.at[e] += d.gives[e];
	g.unity = unionOf(g.at); g.homeland = land.region[Land::at(a, b)] == d.folk; g.wanted = pleased(d.wants, g.unity);
	// What it does to those next door matters more than itself.
	Building ghost;
	ghost.def = i; ghost.x = x; ghost.y = y; ghost.turn = turn;
	std::string gains, loses;
	for (const Building& o : buildings)
	{
		const BuildingDef& e = def(o);
		if (!o.done || e.wants == Union::None) continue;
		const Spot m = middle(*this, o);
		Breath after = o.at;
		for (size_t k = 0; k < 4; ++k) after[k] += d.gives[k] * reaches(*this, ghost, d.reach, m.x, m.y);
		const Union then = unionOf(after);
		if (pleased(e.wants, then) && !pleased(e.wants, o.unity)) gains = tr("Good news for the {0}: {1} at last.", e.name, UnionNames[size_t(e.wants)]);
		if (!pleased(e.wants, then) && pleased(e.wants, o.unity)) loses = tr("Careful: this takes the {0} from the {1}.", UnionNames[size_t(e.wants)], e.name);
	}
	static const char* const does[8] = { "", "homes grow warm and people mellow", "workplaces go faster", "people grow curious", "whatever you plant will grow", "mornings turn soft", "songs carry far", "everything at once" };
	if (!loses.empty()) g.line = loses;
	else if (!gains.empty()) g.line = gains;
	else if (!g.wanted) g.line = longing(d.wants, g.at);
	else if (g.unity != Union::None && (g.unity != was || d.wants != Union::None)) g.line = tr("{0} rises here: {1}.", UnionNames[size_t(g.unity)], does[size_t(g.unity)]);
	else if (g.homeland) g.line = "Home ground. It feels at ease here.";
	return g;
}
}
