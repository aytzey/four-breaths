#include "Here.h"
#include "Elements.h"
#include "Goods.h"
#include "Story.h"
#include "Yards.h"
#include <algorithm>
#include <cmath>

namespace nefes
{
/** "3.1", "14" */
static std::string number(float n)
{
	const int tenths = int(std::lround(n * 10));
	return n >= 10 || tenths % 10 == 0 ? std::to_string(int(std::lround(n))) : std::to_string(tenths / 10) + (turkish() ? "," : ".") + std::to_string(tenths % 10);
}
static std::string loads(float n) { const std::string s = number(n); return tr(s == "1" ? "{0} load" : "{0} loads", s); }
static std::string of(float n, const std::string& good) { return tr("{0} of {1}", loads(n), lowered(good)); }
static std::string days(double n) { const int d = std::max(1, int(std::ceil(n - 1e-6))); return tr(d == 1 ? "{0} day" : "{0} days", inWords(size_t(d))); }
static std::string seasonOf(double day) { static const char* const Names[4] = { "spring", "summer", "autumn", "winter" }; return Names[int(day / 5 + 1e-6) % 4]; }
static int tileOf(float x, float y) { return int(Land::at(std::clamp(int(x), 0, MapSize - 1), std::clamp(int(y), 0, MapSize - 1))); }

static std::string untilNext(const Town& t) { return tr("until {0}", seasonOf(5 * (std::floor(t.day / 5) + 1))); }
/** What a patch or, `fish`, a fishing spot on this ground has this season: "0.3 loads of wild eggs, 0.5 loads of wild herbs", or "". */
static std::string listed(const Town& t, const std::vector<Find>& all, bool fish)
{
	std::string s;
	for (const Find& f : all) if (f.left > 0 && (f.good == t.defs->good("balik")) == fish) s += (s.empty() ? "" : ", ") + of(f.left, t.defs->goods[size_t(f.good)].name);
	return s;
}
/** What free hands find here. What is left is a number of the whole town, and says so: marked ground has a stock of its own. */
static void finds(const Town& t, Here& h)
{
	std::string now, wanted, later;
	for (const Loose& f : looseAt(t, h.tile))
	{
		// The card of a tree is about its wood; only the leaves of the tea stand there, too.
		if (h.what == Here::Tree && (!f.tree || f.good == t.defs->good("odun"))) continue;
		if (h.what == Here::Plants && f.asked) continue;                 // stone and clay lie in the ground, not under the bush
		const std::string name = f.good == t.defs->good("odun") ? "fallen wood" : t.defs->goods[size_t(f.good)].name;
		if (f.endless) h.more.push_back(tr("{0} lies here, and it doesn't run out.", name));
		else if (f.now) { std::string& to = f.asked ? wanted : now; to += (to.empty() ? "" : ", ") + of(f.left, tr(name)); }
		else if (!f.asked) later += (later.empty() ? "" : ", ") + tr(f.left <= .1f * f.most ? "{0} again in {1}" : "{0} in {1}", lowered(tr(name)), seasonOf(f.again));
	}
	if (const Yard* y = t.yard(h.yard); !now.empty() && !(y && (y->kind == YardKind::Gather || y->kind == YardKind::Fish))) h.more.push_back(tr("Free hands still find around the town {1}: {0}.", now, untilNext(t)));
	if (!wanted.empty()) h.more.push_back(tr("People fetch it when it's needed: {0}.", wanted));
	if (!later.empty()) h.more.push_back(h.what == Here::Plants && h.more.empty() ? tr("Nothing to gather here today. {0}.", raised(later)) : tr("Later: {0}.", later));
}
static void plantsAt(const Town& t, Here& h)
{
	const Yard* y = t.yard(h.yard);
	const bool patch = y && y->kind == YardKind::Gather;
	const std::vector<Find> all = findsAt(t, { h.tile });
	h.what = Here::Plants;
	const std::string here = listed(t, all, false), no = y ? "" : yardsMay(t, YardKind::Gather, h.tile);
	if (patch && !here.empty()) h.says = tr("Still here {1}: {0}.", here, untilNext(t));
	else if (!y && no.empty() && !here.empty()) h.says = tr("As part of a patch, it gives {0} {1}.", here, untilNext(t)), h.may.push_back(YardKind::Gather);
	else if (patch && !all.empty()) h.says = tr("Picked clean. There's more in {0}.", seasonOf(std::min_element(all.begin(), all.end(), [](const Find& a, const Find& b) { return a.back < b.back; })->back));
	finds(t, h);
	const std::vector<Loose> free = looseAt(t, h.tile);
	if (!patch && std::all_of(free.begin(), free.end(), [](const Loose& f) { return f.asked; })) h.more.push_back(!no.empty() ? no : h.may.empty() ? "Too far from the hearth for free hands." : "Too far for free hands. Draw a patch, and somebody goes.");
	if (h.says.empty() && h.more.empty()) h.says = "Nothing to gather here today.";
	if (h.says.empty()) h.says = h.more.front(), h.more.erase(h.more.begin());
}
static void treeAt(const Town& t, Here& h)
{
	const Plant& p = t.land.plants[size_t(h.plant)];
	const auto f = std::find_if(t.felled.begin(), t.felled.end(), [&](const Felled& q) { return q.plant == h.plant; });
	const Yard* y = t.yard(h.yard);
	const bool wood = y && y->kind == YardKind::Wood, grown = !p.gone && f == t.felled.end();
	h.loads = p.gone ? 0 : treeGives(p.size);
	if (f == t.felled.end())
	{
		h.what = Here::Tree; h.kind = "full-grown";
		h.says = tr("Felled now, it gives {0} of wood.", loads(h.loads));
	}
	else
	{
		h.what = p.gone ? Here::Stump : Here::Tree;
		h.kind = p.gone ? "felled" : p.size < .65f * f->size ? "young" : "growing";
		h.says = y && !wood ? "Nothing grows back here: the ground is kept open." : tr(p.gone ? "In {0} a tree stands here again and gives {1} of wood." : "In {0} it is full-grown and gives {1} of wood. Nobody fells it before then.", days(grownAgain(*f) - t.day), loads(treeGives(f->size)));
		if (wood && !f->planted) h.more.push_back(t.season() == 3 ? "Hands in this wood would plant it from spring on. Then it takes half as long." : "Hands in this wood plant it. Then it takes half as long.");
	}
	if (wood)
	{
		const Stand s = standOf(t, *y);
		h.place = tr(s.trees > 1 ? "{0}, {1} trees, {2} left" : s.trees == 1 ? "{0}, {1} tree, {2} left" : grown ? "{0}, no tree within reach" : "{0}, nothing left to fell", h.place, s.trees, loads(s.loads));
		if (grown) h.more.push_back(y->spare ? "Nobody fells it: this wood is left to grow." : !onFoot(t, h.tile) ? "Nobody gets there on foot." : y->hands < 1 ? "It is marked for felling, but nobody has been sent." : "It is marked for felling.");
	}
	else if (!y && grown) h.more.push_back("Nobody cuts it yet. For that it has to stand in a wood you draw.");
	if (!y && yardsMay(t, YardKind::Wood, h.tile).empty() && grown) h.may.push_back(YardKind::Wood);
}
static void heapAt(const Town& t, Here& h)
{
	const Pile& p = *pile(t, h.pile);
	const Good& g = t.defs->goods[size_t(p.good)];
	h.what = Here::Heap; h.name = g.name; h.loads = p.n;
	const float meals = p.n * g.portions;
	h.says = meals < 1 ? loads(p.n) + "." : tr(p.good == t.defs->good("su") ? "{0}, {1} cups." : "{0}, {1} meals.", loads(p.n), number(std::floor(meals)));
	if (const float left = daysLeft(t, p); left < 999) h.more.push_back(p.fresh < .15f ? "It has gone bad." : tr(p.wet > .3f ? "It goes bad in {0}, because it is damp." : "It goes bad in {0}.", days(left)));
	if (g.burns > 0) h.more.push_back(p.wet < .1f ? "Dry." : tr("Wet. It smokes, and {0}% of its warmth is lost.", int(std::lround(50 * p.wet))));
	const Building* b = t.building(p.building);
	const Yard* y = t.yard(p.yard);
	h.more.push_back(b ? tr(b->done ? "It is kept in the {0}." : "It is for the {0} that is being built here.", t.def(*b).name) : y ? "It is kept here." : "It lies out in the open.");
	if (const float going = promised(t, p.id); going > .05f) h.more.push_back(tr("Somebody is coming to fetch {0} of it.", loads(going)));
}
/** Where the dirt in this water comes from: the foulest tile of the river within forty tiles upstream. */
static std::string source(const Town& t, int tile)
{
	int most = tile;
	std::vector<int> now{ tile };
	const std::vector<int>& to = t.land.lie.stream;
	for (int k = 0; k < 40 && !now.empty() && to[size_t(tile)] >= 0; ++k)
	{
		std::vector<int> next;
		for (int i : now)
			for (int b = -1; b <= 1; ++b) for (int a = -1; a <= 1; ++a)
				if (const int x = i % MapSize + a, y = i / MapSize + b; Land::inside(x, y) && (a || b)) if (const int j = int(Land::at(x, y)); to[size_t(j)] == i) { next.push_back(j); if (t.fields.foul[size_t(j)] > t.fields.foul[size_t(most)]) most = j; }
		now = std::move(next);
	}
	const Building* near = nullptr;
	float least = 10;
	for (const Building& b : t.buildings) if (const float d = std::hypot(float(b.x) + 1.5f - float(most % MapSize), float(b.y) + 1.5f - float(most / MapSize)); d < least) least = d, near = &b;
	if (!near) return tr(most == tile ? "The dirt gets in right here." : "The dirt comes from upstream.");
	return tr(most == tile ? "The dirt gets in right here, near the {0}." : "The dirt comes from upstream, near the {0}.", t.def(*near).name);
}
static void waterAt(const Town& t, Here& h)
{
	const int x = h.tile % MapSize, y = h.tile / MapSize;
	const size_t i = size_t(h.tile);
	const float bed = t.land.heightAt(float(x) + .5f, float(y) + .5f);
	if (h.yard < 0 && bed < .05f && t.land.whose(float(x), float(y)) == Folk::Esin && !t.land.pond[i] && !t.land.fresh(x, y) && t.land.abyss(float(x), float(y)) > 0) { h.what = Here::Nothing; return; }      // clouds
	float top = 0;
	if (t.land.pond[i]) for (const Pool& p : t.land.pools) if (std::hypot(p.x - float(x) - .5f, p.y - float(y) - .5f) < p.r + 1) top = p.z;
	const bool fresh = t.land.fresh(x, y);
	h.what = Here::Water; h.name = t.land.lie.stream[i] >= 0 ? "River" : t.land.pond[i] ? "Pool" : fresh ? "Water" : "Salt Water";
	h.says = tr(fresh ? "Water to drink, {0} m deep." : "Nobody can drink this. It is {0} m deep.", number(std::max(.1f, top - bed)));
	if (fresh)
	{
		const float foul = t.fields.foul[i];
		h.more.push_back(foul < .05f ? "It is clean." : tr(foul < .2f ? "It is a little foul." : "It is foul, and whoever drinks it may fall ill.") + " " + source(t, h.tile));
		h.more.push_back(streamOpen(t.weather().cold) ? "It freezes only on the coldest days." : "It is frozen over today.");
	}
	// One fishes from the bank: the ground beside the water counts, up to three tiles away.
	std::vector<int> banks;
	for (int b = -3; b <= 3; ++b) for (int a = -3; a <= 3; ++a)
		if (Land::inside(x + a, y + b))
		{
			const int k = int(Land::at(x + a, y + b));
			if (const Yard* o = t.yard(t.yardOf[size_t(k)]); o && o->kind == YardKind::Fish && h.yard < 0)
			{
				const std::string left = listed(t, findsOf(t, *o), true);
				h.yard = o->id; h.place = left.empty() ? tr("{0}, nothing left {1}", raised(o->name), untilNext(t)) : tr("{0}, {1} left", raised(o->name), left);
			}
			if (yardsMay(t, YardKind::Fish, k).empty()) banks.push_back(k);
		}
	if (const std::string fish = listed(t, findsAt(t, banks), true); h.yard < 0 && !fish.empty()) h.more.push_back(tr("A fishing spot on the bank here gives {0} {1}.", fish, untilNext(t))), h.may.push_back(YardKind::Fish);
	finds(t, h);
}
static void mayDig(const Town& t, Here& h) { if (h.yard < 0 && yardsMay(t, YardKind::Dig, h.tile).empty()) h.may.push_back(YardKind::Dig); }
static void soilAt(const Town& t, Here& h)
{
	const size_t i = size_t(h.tile);
	const Fields& f = t.fields;
	const Lie& l = t.land.lie;
	h.what = Here::Soil;
	if (t.land.ground[i] == Ground::Lav) { h.name = "Lava"; h.says = "Too hot for anybody."; return; }
	const std::string no = yardsMay(t, YardKind::Field, h.tile);
	if (f.depth[i] < .15f) h.name = "Bare Rock", h.says = "Nothing can be sown here.";
	else
	{
		static const char* const Soils[3] = { "Thin Soil", "Fair Soil", "Deep Soil" };
		h.name = Soils[std::clamp(int(f.depth[i] * 3), 0, 2)];
		std::string all;
		for (size_t c = 0; c < t.crops.size(); ++c)
			if (!t.crops[c].warm || l.warm[i] > .4f) all += (all.empty() ? "" : ", ") + lowered(t.crops[c].name) + " " + number(yieldIf(t, h.tile, int(c)));
		h.says = no.empty() || h.yard >= 0 ? tr("Meals from one tile of field, if it stays this damp: {0}.", all) : no;
		if (no.empty()) h.may.push_back(YardKind::Field);
		if (const float lost = 1 - f.strength[i] / std::max(.01f, l.strength[i]); lost > .1f) h.more.push_back(tr("Tired: {0}% of its strength is gone. A summer of rest gives some of it back.", int(std::lround(100 * lost))));
		const char* const damp = f.damp[i] < .2f ? "Dry" : f.damp[i] < .6f ? "Damp" : f.damp[i] < .85f ? "Wet" : "Nothing but mud";
		h.more.push_back(tr(f.lee[i] > .6f ? "{0}, and sheltered from today's wind." : f.lee[i] < .2f ? "{0}, and open to today's wind." : "{0}.", damp));
	}
	if (f.water[i] > .02f) h.more.push_back(tr("Flooded: {0} cm of water stand here.", int(std::lround(100 * f.water[i]))));
	if (l.warm[i] > .4f) h.more.push_back("The ground is warm: no frost stays here.");
	else if (l.hollow[i] > .5f && f.depth[i] >= .15f) h.more.push_back("Cold gathers in this hollow: the frost comes earlier than higher up.");
	mayDig(t, h);
	finds(t, h);
}
Here hereAt(const Town& t, int tile, int plant, int pile_)
{
	Here h;
	if (!t.winter || tile < 0 || tile >= int(t.yardOf.size())) return h;
	h.tile = tile; h.yard = t.yardOf[size_t(tile)];
	const auto& plants = t.land.plants;
	if (pile(t, pile_)) h.pile = pile_;
	else if (plant >= 0 && size_t(plant) < plants.size()) h.plant = plant, h.tile = tileOf(plants[size_t(plant)].x, plants[size_t(plant)].y), h.yard = t.yardOf[size_t(h.tile)];
	else for (const Felled& f : t.felled) if (const Plant& p = plants[size_t(f.plant)]; stump(t, f) && tileOf(p.x, p.y) == tile) h.plant = f.plant;
	if (const Yard* y = t.yard(h.yard)) h.place = raised(y->name);
	if (h.pile >= 0) { heapAt(t, h); return h; }
	if (h.plant >= 0)
	{
		const Plant& p = plants[size_t(h.plant)];
		h.name = t.defs->file("here")["names"][p.mesh].str();
		if (tree(p)) { treeAt(t, h); if (h.what == Here::Tree) finds(t, h); }
		else if (stone(p))
		{
			h.what = Here::Boulder; h.loads = rockLeft(t, h.plant);
			h.says = h.loads <= 0 ? "It drifts, and it melts before anybody gets there." : tr("It holds {0}, and then it's gone.", of(h.loads, tr(t.defs->goods[size_t(t.defs->good("tas"))].name)));
			if (h.loads > 0) h.more.push_back("A field or a house clears it away.");
			mayDig(t, h);
		}
		else plantsAt(t, h);
	}
	else if (t.land.wet(tile % MapSize, tile / MapSize)) waterAt(t, h);
	else soilAt(t, h);
	if (h.more.size() > 4) h.more.resize(4);
	return h;
}
}
