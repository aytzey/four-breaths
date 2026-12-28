#include "Yards.h"
#include "Because.h"
#include "Customs.h"
#include "Elements.h"
#include "Goods.h"
#include "Lives.h"
#include "People.h"
#include "Save.h"
#include "Story.h"
#include "Work.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace nefes
{
static Spot middleOf(int tile) { return { float(tile % MapSize) + .5f, float(tile / MapSize) + .5f }; }
static int tileOf(const Plant& p) { return int(Land::at(std::clamp(int(p.x), 0, MapSize - 1), std::clamp(int(p.y), 0, MapSize - 1))); }
static float year(const Town& t) { return float(std::fmod(t.day, 20.)); }

void yardsStart(Town& t)
{
	for (const Json& j : t.defs->file("crops").list)
	{
		Crop c;
		c.id = j["id"].str(); c.name = j["name"].str(); c.note = j["note"].str(); c.good = t.defs->good(j["good"].str()); c.seed = t.defs->good(j["seed"].str());
		c.days = j["days"].num(8); c.yield = j["yield"].num(5); c.takes = j["takes"].num(.1f); c.damp = j["damp"].num(.5f); c.hardy = j["hardy"].num(.3f); c.sowFrom = j["sowFrom"].whole(); c.sowTo = j["sowTo"].whole(5); c.warm = j["warm"].yes();
		t.crops.push_back(std::move(c));
	}
}

// ---- what can be known of a field, and where things are on the land

float seedKept(const Town& t, int good)
{
	float n = 0;
	for (const Yard& y : t.yards)
		if (y.kind == YardKind::Field && y.crop >= 0 && t.crops[size_t(y.crop)].seed == good)
			for (int i : y.tiles) n += t.sown[size_t(i)].crop < 0;
	return n;
}
/** 0 to 1: how well this soil is for this crop just now. */
static float suits(const Town& t, const Crop& c, size_t i)
{
	const float off = std::fabs(t.fields.damp[i] - c.damp);
	return std::clamp(1.15f - 2 * off, .1f, 1.f);
}
static float brings(const Town& t, size_t i, const Sown& s)
{
	if (s.crop < 0) return 0;
	const Crop& c = t.crops[size_t(s.crop)];
	const float left = std::max(0.f, 1 - s.grown), fair = std::clamp(s.fair + left * suits(t, c, i), 0.f, 1.f);
	return c.yield * 1.6f * std::sqrt(t.fields.strength[i] * t.fields.depth[i]) * fair * (.6f + .2f * std::min(2.f, s.tended)) * std::min(1.f, 1.5f - .5f * s.grown);      // of barley 8 on the best soil and 5 on an ordinary field, as years are
}
float yieldOf(const Town& t, int tile) { return brings(t, size_t(tile), t.sown[size_t(tile)]); }
float yieldIf(const Town& t, int tile, int crop) { return brings(t, size_t(tile), { .crop = int8_t(crop), .tended = 2 }); }
/** Below this an hour takes from what has grown (yardsHour), and below that it brings little. */
constexpr float Parched = .1f, Thirsty = .15f, Parching = .008f, Withered = .15f;
/** What a load of water, two buckets, adds to the damp of the tile it is poured on. */
constexpr float Pours = .5f;
bool thirsty(const Town& t, int tile) { return t.sown[size_t(tile)].crop >= 0 && t.sown[size_t(tile)].grown < 1 && t.fields.damp[size_t(tile)] < Thirsty; }
float lasts(const Town& t, int tile)
{
	const Sown& s = t.sown[size_t(tile)];
	if (s.crop < 0) return 99;
	const Crop& c = t.crops[size_t(s.crop)];
	const float suit = suits(t, c, size_t(tile));
	float grown = s.grown, fair = s.fair;
	for (int h = 0; grown < 1; ++h)
	{
		if (grown > .08f && fair < Withered * grown) return float(h) / 24;
		const float much = (.7f + .3f * suit) / (24 * c.days);
		grown += much; fair += much * suit - Parching * grown;
	}
	return 99;
}
float ripeIn(const Town& t, int tile)
{
	const Sown& s = t.sown[size_t(tile)];
	return s.crop < 0 ? -1 : std::max(0.f, 1 - s.grown) * t.crops[size_t(s.crop)].days;
}
Growth growthOf(const Town& t, const std::vector<int>& tiles, int crop)
{
	Growth g;
	auto seed = [&](int c) { return t.crops[size_t(c)].seed == t.crops[size_t(c)].good ? 1.f : 0.f; };
	for (int i : tiles)
	{
		Sown s = t.sown[size_t(i)];
		if (s.crop < 0) { if (crop >= 0) g.could += std::max(0.f, yieldIf(t, i, crop) - seed(crop)); continue; }
		g.days = g.sown++ ? std::min(g.days, ripeIn(t, i)) : ripeIn(t, i);
		g.ripe += s.grown >= 1; g.grown += std::min(1.f, s.grown);
		s.tended = std::min(2.f, s.tended + 2 * std::max(0.f, 1 - s.grown));
		g.brings += std::max(0.f, brings(t, size_t(i), s) - seed(s.crop));
	}
	if (g.sown) g.grown /= float(g.sown);
	return g;
}
float eatenADay(const Town& t) { float n = 0; for (const Person& p : t.people) n += rationOf(t, p, t.customs); return n; }
/** Downhill on a map of distances (Land::lie), to where it cannot get nearer. */
static int follow(const std::vector<uint8_t>& far, Spot from, int most)
{
	int x = std::clamp(int(from.x), 0, MapSize - 1), y = std::clamp(int(from.y), 0, MapSize - 1);
	// Whoever stands on a rock or a floor begins beside it.
	for (int r = 1; r < 6 && far[Land::at(x, y)] == 255; ++r)
		for (int k = 0; k < 9; ++k) { const int a = x + r * (k % 3 - 1), b = y + r * (k / 3 - 1); if (Land::inside(a, b) && far[Land::at(a, b)] < 255) { x = a; y = b; break; } }
	if (far[Land::at(x, y)] > most) return -1;
	for (bool nearer = true; nearer;)
	{
		nearer = false;
		int to = int(Land::at(x, y));
		for (int j = -1; j <= 1; ++j) for (int i = -1; i <= 1; ++i) if (Land::inside(x + i, y + j) && far[Land::at(x + i, y + j)] < far[size_t(to)]) to = int(Land::at(x + i, y + j)), nearer = true;
		x = to % MapSize; y = to / MapSize;
	}
	return int(Land::at(x, y));
}
int bankNear(const Town& t, Spot from, int most)
{
	const int at = follow(t.land.lie.toWater, from, std::min(most, 254));
	const int mine = t.walk.piece(from);
	if (at < 0 || t.walk.shut(from) || t.walk.piece(middleOf(at)) == mine) return at;
	// Something was built in between: any other bank.
	const int x = int(from.x), y = int(from.y), foot = t.land.lie.toWater[size_t(at)];
	for (int r = 1; r <= std::min(most, MapSize); ++r)
		for (int b = y - r; b <= y + r; ++b)
			for (int a = x - r; a <= x + r; a += b == y - r || b == y + r ? 1 : 2 * r)
				if (Land::inside(a, b) && t.land.lie.toWater[Land::at(a, b)] <= foot && t.walk.piece({ float(a) + .5f, float(b) + .5f }) == mine) return int(Land::at(a, b));
	return -1;
}
float foulAt(const Town& t, int bank)
{
	float foul = 0;
	for (int j = -2; j <= 2; ++j) for (int i = -2; i <= 2; ++i) if (const int x = bank % MapSize + i, y = bank / MapSize + j; t.land.fresh(x, y)) foul = std::max(foul, t.fields.foul[Land::at(x, y)]);
	return foul;
}
Spot boatFrom(const Town& t)
{
	const Spot home{ t.land.hearthX + 2.5f, t.land.hearthY + 2.5f };
	const int at = follow(t.land.lie.toShore, home, 254);
	return at < 0 ? home : t.walk.ground({ float(at % MapSize) + .5f, float(at / MapSize) + .5f });      // a tree or a boulder can stand on that tile: then beside it, or nobody could ever leave
}

/** What the land gives to whoever goes out with empty hands: so many loads in so many hours, less the more has been taken this season (`most`, loads). */
struct Wild { const char* good; int seasons; float hours, loads, most; };      // seasons: bits, spring 1
static constexpr Wild Wilds[13] = { { "su", 15, .3f, 1, 0 }, { "cali", 7, 1.5f, .8f, 40 }, { "meyve", 2, 1.5f, .25f, 12 }, { "mantar", 4, 1.5f, .25f, 10 }, { "yumurta", 1, 1.5f, .15f, 4 }, { "ot", 3, 1, .25f, 8 }, { "balik", 15, 2, .25f, 8 }, { "tas", 15, 1, .4f, 1e9f }, { "kil", 15, 1, .4f, 1e9f }, { "odun", 7, 1.5f, .6f, 25 },
	{ "kum", 15, 1.5f, .4f, 12 }, { "tuz", 7, 1.5f, .5f, 4 }, { "cay_yapragi", 3, 1, .3f, 12 } };      // sand from the warm ground, salt from the shore, leaves from the camellias. From the stones on only for houses that wait for them: fuel is what the Keeper has cut. In winter what wood lies outside is frozen to the ground
/** So many times as much with nets as with a line. The water has no more in it for that (Wild::most). */
static constexpr float Nets = 3;
/** So deep, metres, that nothing is found under it. */
static constexpr float Covers = .05f;
/** What is found under one bush, under one tree, from one tile of a bank and in one tile of ground, loads a season; in the order in which they look for it. */
struct Yields { int wild; float bush, tree, bank, dig = 0; };
static constexpr Yields Grounds[] = { { 4, .3f, 0, 0 }, { 2, .8f, 0, 0 }, { 3, 0, .4f, 0 }, { 5, .5f, 0, 0 }, { 1, 0, 1, 0 }, { 6, 0, 0, .1f }, { 7, 0, 0, 0, 1 }, { 8, 0, 0, 0, 1 }, { 10, 0, 0, 0, 1 } };
static YardKind kindOf(const Yields& g) { return g.bank > 0 ? YardKind::Fish : g.dig > 0 ? YardKind::Dig : YardKind::Gather; }
/** Stone lies under thin soil, clay in its beds, sand on warm and on black ground. */
static bool inGround(const Town& t, int wild, size_t at) { return wild == 7 ? t.fields.depth[at] < .3f : wild == 8 ? t.land.lie.clay[at] > .2f : t.land.lie.warm[at] > .3f || t.land.ground[at] == Ground::Kum; }

// ---- the verbs

static const char* const Nouns[] = { "{0} field", "{0} wood", "{0} yard", "{0} drying yard", "{0} burial ground", "{0} patch", "{0} fishing spot", "{0} pit" };
static std::string nameOf(const Town& t, YardKind kind, const std::vector<int>& tiles)
{
	Spot m;
	for (int i : tiles) m.x += middleOf(i).x / float(tiles.size()), m.y += middleOf(i).y / float(tiles.size());
	const float dx = m.x - float(t.land.hearthX), dy = m.y - float(t.land.hearthY), up = t.land.heightAt(m.x, m.y) - t.land.heightAt(float(t.land.hearthX), float(t.land.hearthY));
	std::vector<std::string> words{ up > 0 ? "upper" : "lower", std::fabs(dx) > std::fabs(dy) ? (dx > 0 ? "east" : "west") : (dy > 0 ? "south" : "north"), "long", "far", "new", "last" };
	for (int n = 2; ; ++n)
	{
		for (const std::string& w : words) if (const std::string name = tr(Nouns[size_t(kind)], w); std::none_of(t.yards.begin(), t.yards.end(), [&](const Yard& y) { return y.name == name; })) return name;
		for (std::string& w : words) w = tr(n == 2 ? "second {0}" : "other {0}", w);
	}
}
/** Why this tile cannot belong to such a yard, or "". */
static std::string wrong(const Town& t, YardKind kind, int i, int into)
{
	if (i < 0 || i >= int(t.yardOf.size())) return "That's outside the valley.";
	const size_t k = size_t(i);
	const int x = i % MapSize, y = i / MapSize;
	if (t.taken[k] >= 0) return "There's a building in the way.";
	if (const Yard* o = t.yard(t.yardOf[k]); o && o->id != into) return tr("That's the {0} already.", o->name);
	if (kind != YardKind::Burial && liesHere(t, x, y)) return "Somebody lies here.";
	if (t.land.wet(x, y)) return "There's water here.";
	if (t.land.ground[k] == Ground::Lav) return "Whoever works here will never need shoes again.";
	if (t.land.steep(x, y) > Land::Climb) return "Too steep to stand on.";
	if (t.path[k] && kind != YardKind::Wood) return "There's a path here.";
	if (kind == YardKind::Field && t.fields.depth[k] < .15f) return "Nothing but rock under the grass.";
	if (kind == YardKind::Fish && !bank(t, i)) return "Too far from the water.";
	if (kind == YardKind::Dig && !inGround(t, 7, k) && !inGround(t, 8, k) && !inGround(t, 10, k) && rockOn(t, i) < 0) return "Only soil here, no stone or clay.";
	return "";
}
std::string yardsMay(const Town& t, YardKind kind, int tile) { return wrong(t, kind, tile, -1); }
std::string yardsDraw(Town& t, YardKind kind, const std::vector<int>& tiles, int into)
{
	Yard* y = t.yard(into);
	if (into >= 0 && (!y || y->kind != kind)) return "That's another kind of yard.";
	std::vector<int> all;
	std::string no = "Nothing is drawn here yet.";
	for (int i : tiles)
		if (const std::string why = wrong(t, kind, i, into); !why.empty()) no = why;
		else if (t.yardOf[size_t(i)] < 0 && std::find(all.begin(), all.end(), i) == all.end()) all.push_back(i);
	if (all.empty()) return no;
	if (all.size() + (y ? y->tiles.size() : 0) > 200) return "Two hundred tiles are enough for one. Draw a second one.";
	if (!y)
	{
		Yard n;
		n.id = t.nextId++; n.kind = kind; n.name = nameOf(t, kind, all);
		if (kind == YardKind::Field) for (size_t c = 0; c < t.crops.size() && n.crop < 0; ++c) if (!t.crops[c].warm) n.crop = int(c);
		n.hands = kind == YardKind::Field ? int(all.size() + 14) / 15 : kind == YardKind::Wood || kind == YardKind::Gather || kind == YardKind::Fish || kind == YardKind::Dig ? 2 : 0;
		t.yards.push_back(std::move(n));
		y = &t.yards.back();
	}
	for (int i : all) t.yardOf[size_t(i)] = y->id, y->tiles.push_back(i);
	if (kind == YardKind::Burial) for (const Grave& g : t.graves) if (g.tile >= 0 && t.yardOf[size_t(g.tile)] == y->id) t.sown[size_t(g.tile)].name = g.id;
	++t.version;
	return "";
}
/** This tile belongs to no yard any more; a yard without tiles is gone. */
static void off(Town& t, int i)
{
	Yard* y = t.yard(t.yardOf[size_t(i)]);
	if (!y) return;
	std::erase(y->tiles, i);
	const bool all = y->tiles.empty();
	const int id = y->id;
	t.yardOf[size_t(i)] = -1; t.sown[size_t(i)] = {};
	for (Pile& p : t.piles) if (p.yard == id && (all || int(Land::at(int(p.x), int(p.y))) == i)) p.yard = -1;
	for (Person& p : t.people) { if (p.task.place == id && (p.task.tile == i || all)) drop(t, p); if (all && p.job == id) p.job = -1; }
	if (all) t.yards.erase(t.yards.begin() + (y - t.yards.data()));
}
std::string yardsRub(Town& t, const std::vector<int>& tiles)
{
	std::string no = "There's no yard here.";
	bool any = false;
	for (int i : tiles)
	{
		if (i < 0 || i >= int(t.yardOf.size()) || t.yardOf[size_t(i)] < 0) continue;
		if (t.sown[size_t(i)].name >= 0) { no = "Somebody lies here."; continue; }
		off(t, i); any = true;
	}
	if (!any) return no;
	++t.version;
	return "";
}
void yardsUnder(Town& t, const Building& b)
{
	for (int y = b.y; y < b.y + Town::depth(t.def(b), b.turn); ++y) for (int x = b.x; x < b.x + Town::width(t.def(b), b.turn); ++x) off(t, int(Land::at(x, y)));
}
std::string yardsCrop(Town& t, int id, int crop)
{
	Yard* y = t.yard(id);
	if (!y || y->kind != YardKind::Field) return "Nothing is sown here.";
	if (crop >= int(t.crops.size())) return "Nobody here has seed of that.";
	if (crop >= 0 && t.crops[size_t(crop)].warm && std::none_of(y->tiles.begin(), y->tiles.end(), [&](int i) { return t.land.lie.warm[size_t(i)] > .4f; })) return tr("{0} only grow where the ground is warm.", t.crops[size_t(crop)].name);
	y->crop = std::max(-1, crop);                                          // -1: it lies fallow. What is sown stays until it is harvested
	return "";
}
std::string yardsSpare(Town& t, int id, bool yes)
{
	Yard* y = t.yard(id);
	if (!y || y->kind != YardKind::Wood) return "There are no trees to spare here.";
	y->spare = yes;
	return "";
}
std::string yardsFirst(Town& t, int id, int good)
{
	Yard* y = t.yard(id);
	if (!y || (y->kind != YardKind::Gather && y->kind != YardKind::Dig)) return "Nothing is gathered here.";
	if (good >= 0 && std::none_of(std::begin(Grounds), std::end(Grounds), [&](const Yields& g) { return kindOf(g) == y->kind && good == t.defs->good(Wilds[g.wild].good); })) return y->kind == YardKind::Dig ? "Nobody digs that up." : "Nobody finds that under a bush.";
	y->first = std::max(-1, good);
	return "";
}
std::string yardsKeep(Town& t, int id, int loads)
{
	Yard* y = t.yard(id);
	if (!y || y->kind != YardKind::Dig) return "Nothing is dug here.";
	y->keep = std::clamp(loads, -1, 999);
	return "";
}
std::string yardsTakes(Town& t, int id, const std::vector<uint8_t>& goods)
{
	Yard* y = t.yard(id);
	if (!y || (y->kind != YardKind::Store && y->kind != YardKind::Drying)) return "Nothing is stored here.";
	if (!goods.empty() && goods.size() != t.defs->goods.size()) return "That's a list for another town.";
	y->takes = goods;
	return "";
}

// ---- the hour

/** Why nobody did it: everybody was somewhere else, ill, or there are too few. */
static int noHands(Town& t, const Yard& y)
{
	int place = -1;
	size_t most = 3;
	for (const Building& b : t.buildings) if (t.def(b).kind != "ev" && b.people.size() > most) most = b.people.size(), place = b.id;
	const Yard* other = nullptr;
	for (const Yard& o : t.yards) if (o.id != y.id && o.people.size() > most) most = o.people.size(), other = &o;
	if (place >= 0 || other) return because(t, { .key = "hands_away", .building = other ? -1 : place, .yard = other ? other->id : -1 });
	int ill = 0;
	for (const Person& p : t.people) ill += p.body.strength < .4f;
	return because(t, { .key = ill * 4 > int(t.people.size()) ? "hands_ill" : "hands_few" });
}
static bool keyIs(const Town& t, int cause, std::initializer_list<const char*> keys) { const Cause* c = causeAt(t, cause); return c && std::any_of(keys.begin(), keys.end(), [&](const char* k) { return c->key == k; }); }
/** This field gives less than hoped, for this reason. */
static void small(Town& t, Yard& y, int why) { y.why = because(t, { .key = "harvest_small", .yard = y.id, .because = why }); }

/** So many days until a felled tree has seeded itself, and until it is grown again; half of it when somebody plants. */
constexpr float Bare = 20, Again = 60;
/** The trees are looked after at two in the morning of every fifth day (yardsHour). */
constexpr double Every = 5, At = 2 / 24.;
double grownAgain(const Felled& f) { return Every * std::ceil((f.day + Again / (f.planted ? 2 : 1) - At) / Every - 1e-6) + At; }
float treeGives(float size) { return 3 * size; }
bool stump(const Town& t, const Felled& f)
{
	const Plant& p = t.land.plants[size_t(f.plant)];
	const size_t at = size_t(tileOf(p));
	const Yard* y = t.yard(t.yardOf[at]);
	return p.gone && t.taken[at] < 0 && (!y || y->kind == YardKind::Wood);
}
static void woods(Town& t)
{
	bool changed = false;
	for (size_t k = 0; k < t.felled.size();)
	{
		const Felled f = t.felled[k];
		Plant& p = t.land.plants[size_t(f.plant)];
		const Yard* y = t.yard(t.yardOf[size_t(tileOf(p))]);
		const float age = float(t.day - f.day) * (f.planted ? 2 : 1);
		if (age < Bare) { ++k; continue; }
		changed = true;
		if (y && y->kind != YardKind::Wood) { t.felled.erase(t.felled.begin() + long(k)); continue; }      // it is kept open
		p.away = false; p.size = f.size * std::min(1.f, .3f + .7f * (age - Bare) / (Again - Bare));
		clearPlants(t, p.x - .6f, p.y - .6f, p.x + .6f, p.y + .6f);
		look(t, int(p.x), int(p.y), int(p.x), int(p.y));                      // a trunk is walked around
		if (age >= Again) t.felled.erase(t.felled.begin() + long(k)); else ++k;
	}
	if (changed) ++t.version;
}
static std::string woodSays(const Town& t, const Yard& y);
static std::string wildSays(const Town& t, const Yard& y);
static std::string digSays(const Town& t, const Yard& y);
int waterFor(const Town& t, const Yard& y) { return bankNear(t, middleOf(y.tiles[y.tiles.size() / 2]), 60); }
/** How many tiles of a field are thirsty, for how long the first of them last, and what helps. Said once aloud, when it is a tenth of what is sown; on its card as long as there are any. */
static std::string droughtSays(Town& t, Yard& y)
{
	int sown = 0, dry = 0, pale = 0;
	float first = 99;
	for (int i : y.tiles) if (t.sown[size_t(i)].crop >= 0) if (++sown, pale += t.fields.damp[size_t(i)] < 2 * Thirsty; thirsty(t, i)) ++dry, first = std::min(first, lasts(t, i));
	if (10 * pale < sown || !sown) y.thirst = -1;                          // it has rained: the next drought is told again
	if (!dry) return {};
	const int days = int(first);
	const std::string much = tr(dry == 1 ? "{0} tile is thirsty." : "{0} tiles are thirsty.", raised(inWords(size_t(dry)))) + " "
		+ (first >= 99 ? tr("Without rain or water they bring little.") : days < 1 ? tr("Without rain or water the first wither today.") : tr(days == 1 ? "Without rain or water the first wither in {0} day." : "Without rain or water the first wither in {0} days.", inWords(size_t(days))));
	const std::string helps = tr(waterFor(t, y) < 0 ? "The stream is too far away to carry any." : !y.hands ? "It has no hands to carry any." : y.urgency > 1 ? "Its hands carry water from the stream." : "Choose “before all else” for it, and its hands carry water.");
	if (y.thirst < 0 && 10 * dry >= sown)
	{
		y.thirst = t.day;
		tell(t, Notice::Say, raised(y.name), much + " " + helps);
		const Spot at = middleOf(y.tiles[y.tiles.size() / 2]);
		if (!t.notices.empty()) t.notices.back().x = at.x, t.notices.back().y = at.y;
	}
	return much + " " + helps;
}
void yardsHour(Town& t)
{
	constexpr float H = 1 / 24.f;
	const Weather w = t.weather();
	Fields& f = t.fields;
	const float day = year(t);
	const int hour = int(t.day * 24 + .01) % 24;
	if (hour == 6 && int(t.day) % 20 == 13)
	{
		const Person* old = nullptr;
		for (const Person& p : t.people) if (!old || p.born < old->born) old = &p;
		if (old) tell(t, Notice::Say, old->name, "\"The day after tomorrow the brushwood freezes to the ground. What we want of it, we carry home now.\"", -1, old->id);
	}
	if (hour == 2 && int(t.day) % 5 == 0) woods(t);
	if (hour == 0) for (Yard& y : t.yards) y.brought[1] = std::exchange(y.brought[0], {});
	// A new season brings all of it back, but for the boulders.
	if (hour == 1 && int(t.day) % 5 == 0) t.picked.fill(0), std::erase_if(t.bare, [&](const auto& b) { const size_t i = size_t(b.first / 8); return i >= t.land.plants.size() || !stone(t.land.plants[i]); });
	for (Yard& y : t.yards)
	{
		if (y.kind == YardKind::Drying && (w.sun > .25f || w.wind > .3f) && w.rain < .1f)
			for (Pile& p : t.piles) if (p.yard == y.id)
			{
				// On the racks it hardly ages, and wood dries twice as fast.
				if (const float keeps = t.defs->goods[size_t(p.good)].keeps; keeps > 0 && p.fresh > 0) p.fresh = std::min(1.f, p.fresh + .8f * H / keeps);
				p.wet = std::max(0.f, p.wet - H / 5);
			}
		if (y.kind == YardKind::Wood) y.says = woodSays(t, y);
		if (y.kind == YardKind::Gather || y.kind == YardKind::Fish) y.says = wildSays(t, y);
		if (y.kind == YardKind::Dig) y.says = digSays(t, y);
		if (y.kind != YardKind::Field) continue;
		int frost = 0, drown = 0, parch = 0, late = 0, ripe = 0, open = 0;
		for (int i : y.tiles)
		{
			const size_t k = size_t(i);
			Sown& s = t.sown[k];
			if (s.crop < 0)
			{
				// Rest: a summer of it gives back what one harvest takes, and never more than the land had.
				if (y.crop < 0 && w.cold < .5f && f.strength[k] < t.land.lie.strength[k]) f.strength[k] += .012f * H;
				++open;
				continue;
			}
			const Crop& c = t.crops[size_t(s.crop)];
			const bool warm = t.land.lie.warm[k] > .4f;
			if (s.grown >= 1) s.grown += H / 3, ++ripe;                       // three days to bring it in
			else if (w.cold < c.hardy || warm)
			{
				const float suit = suits(t, c, k), much = std::min(1 - s.grown, H / c.days * (.7f + .3f * suit));
				s.grown += much; s.fair += much * suit;
			}
			const float had = std::min(1.f, s.grown), cold = w.cold + .04f * std::clamp(t.land.lie.hollow[k], 0.f, 2.f) - (f.snow[k] > .03f ? .15f : 0);
			int* hit = nullptr;
			if (!warm && had > .08f && cold > c.hardy) s.fair -= .5f * had * (cold - c.hardy), hit = &frost;       // what still lies in the ground does not mind
			if (f.water[k] > .05f) s.fair -= .02f * had, hit = &drown;
			else if (f.damp[k] < Parched) s.fair -= Parching * had, hit = &parch;
			if (hit && s.fair < .8f * had) ++*hit;                            // a cold night is nobody's trouble yet
			s.fair = std::max(0.f, s.fair);
			if (s.grown >= 2) ++late;
			if (s.grown >= 2 || (had > .08f && s.fair < Withered * had)) s = {};
		}
		const int part = int(y.tiles.size()) / 10;
		if (frost > part) y.why = because(t, { .key = "frosted", .yard = y.id, .because = day > 5 && day < 13 ? because(t, { .key = "early_frost" }) : because(t, { .key = "sown_late", .yard = y.id, .because = noHands(t, y) }) });
		else if (drown > part) y.why = because(t, { .key = "drowned", .yard = y.id, .because = longRain(t) });
		else if (parch > part) y.why = because(t, { .key = "parched", .yard = y.id, .because = t.season() ? because(t, { .key = "dry_summer" }) : -1 });
		if (late) small(t, y, because(t, { .key = "harvest_late", .yard = y.id, .because = noHands(t, y) }));
		const Crop* c = y.crop >= 0 ? &t.crops[size_t(y.crop)] : nullptr;
		const std::string dry = droughtSays(t, y);
		y.says = ripe ? !dry.empty() ? tr("Ripe. It has to come in within three days.") + " " + dry : "Ripe. It has to come in within three days." : !dry.empty() ? dry : !open ? "" : !c ? "Lies fallow and gathers strength." : day > float(c->sowTo) + 1 ? "Too late to sow here this year." : t.store[size_t(c->seed)] <= 0 ? "There's no seed left." : "";
	}
}

/** Folk of this kind never touch it. */
static bool never(const Town& t, const char* good) { const Json& all = t.defs->file("peoples")["peoples"][FolkIds[size_t(t.folk)]]["never"]; return std::any_of(all.list.begin(), all.list.end(), [&](const Json& n) { return n.str() == good; }); }

// ---- marked ground

/** Whoever has ground of their own knows where to look: so many times as much on one way as somebody who strays about. */
static constexpr float Known = 2;
/** Digging in one's own pit, where the ground is open, takes this share of the hours. */
static constexpr float Own = .5f;
/** So little, loads, in one place isn't worth the way: it counts as nothing. */
static constexpr float Rest = .05f;
bool bank(const Town& t, int tile) { return tile >= 0 && size_t(tile) < t.land.lie.toWater.size() && std::min(t.land.lie.toWater[size_t(tile)], t.land.lie.toShore[size_t(tile)]) <= 2; }      // Lie.cpp: two tiles from the water one reaches it
/** Which of these tiles one gets to from the hearth: a ledge is often under the same brush, and the nearest one of all. */
static auto onFoot(const Town& t) { return [&t, home = t.walk.piece(t.walk.ground({ t.land.hearthX + 2.5f, t.land.hearthY + 2.5f }))](int tile) { return t.walk.piece(t.walk.ground(middleOf(tile))) == home; }; }
bool onFoot(const Town& t, int tile) { return onFoot(t)(tile); }
/** `give(yields, key of Town::bare, tile, all, left)` for everything these tiles have in this season and somebody can walk to; `mine` says of a tile whether it is one of them. */
static void each(const Town& t, const std::vector<int>& tiles, auto&& mine, auto&& give)
{
	auto one = [&](const Yields& g, float all, int key, int tile) { if (all <= 0) return; key = key * 8 + g.wild % 8; const auto was = t.bare.find(key); const float left = was == t.bare.end() ? all : all - was->second; give(g, key, tile, all, left > Rest ? left : 0); };      // a tile holds the numbers 6, 7, 0 and 2, a plant the others, a boulder 7
	const int plants = int(t.land.plants.size());
	const auto reach = onFoot(t);
	std::vector<const Yields*> now;
	for (const Yields& g : Grounds) if (Wilds[g.wild].seasons >> t.season() & 1 && !never(t, Wilds[g.wild].good)) now.push_back(&g);
	for (int i : tiles) for (const Yields* g : now) if ((g->bank > 0 ? bank(t, i) : g->dig > 0 && inGround(t, g->wild, size_t(i))) && reach(i)) one(*g, g->bank + g->dig, plants + i, i);
	for (int i = 0; i < plants; ++i)
		if (const Plant& q = t.land.plants[size_t(i)]; !q.gone && mine(tileOf(q)) && (stone(q) || t.fields.snow[size_t(tileOf(q))] < Covers) && reach(tileOf(q)))
			for (const Yields* g : now) if (stone(q) ? g->wild == 7 : g->dig <= 0) one(*g, stone(q) ? rockHolds(q) : tree(q) ? g->tree : g->bush, i, tileOf(q));
}
static void each(const Town& t, const Yard& y, auto&& give) { each(t, y.tiles, [&](int i) { return t.yardOf[size_t(i)] == y.id; }, [&](const Yields& g, int key, int tile, float all, float left) { if (kindOf(g) == y.kind) give(g, key, tile, all, left); }); }
/** Adds them up by good. */
static void add(const Town& t, std::vector<Find>& all, const Yields& g, float n, float left)
{
	const Wild& w = Wilds[g.wild];
	const int good = t.defs->good(w.good);
	auto f = std::find_if(all.begin(), all.end(), [&](const Find& o) { return o.good == good; });
	if (f == all.end())
	{
		int next = 1;
		while (!(w.seasons >> (t.season() + next) % 4 & 1)) ++next;
		f = all.insert(f, { good, 0, 0, (std::floor(t.day / 5) + next) * 5 });
	}
	f->all += n; f->left += left;
}
std::vector<Find> findsAt(const Town& t, const std::vector<int>& tiles, YardKind kind)
{
	std::vector<int> in = tiles;
	std::sort(in.begin(), in.end());
	std::vector<Find> all;
	if (kind == YardKind::Dig) for (const Yields& g : Grounds) if (g.dig > 0) add(t, all, g, 0, 0);      // nothing is an answer, too: "stone 60, clay 0"
	each(t, in, [&](int i) { return std::binary_search(in.begin(), in.end(), i); }, [&](const Yields& g, int, int, float n, float left) { if (kind == YardKind::Count ? kindOf(g) != YardKind::Dig : kindOf(g) == kind) add(t, all, g, n, left); });
	return all;
}
std::vector<Find> findsOf(const Town& t, const Yard& y)
{
	std::vector<Find> all;
	if (y.kind == YardKind::Gather || y.kind == YardKind::Fish || y.kind == YardKind::Dig) each(t, y, [&](const Yields& g, int, int, float n, float left) { add(t, all, g, n, left); });
	return all;
}
/** More of it than gets eaten before it spoils lies about already. What hangs on racks isn't counted: it keeps. Of herbs as many as the sick need. */
static bool enough(const Town& t, int good)
{
	const float eaten = portions(t, good), keeps = t.defs->goods[size_t(good)].keeps;
	if (keeps <= 0) return false;
	float n = 0, eats = 0;
	for (const Pile& p : t.piles) if (const Yard* y = p.good == good ? t.yard(p.yard) : nullptr; p.good == good && !(y && y->kind == YardKind::Drying)) n += p.n;
	for (const Person& q : t.people) eats += rationOf(t, q, t.customs);
	return eaten > 0 ? n * eaten >= keeps * eats : n >= 6;
}
static bool gives(const Town& t, const Yard& y)
{
	const std::vector<Find> all = findsOf(t, y);
	return std::any_of(all.begin(), all.end(), [&](const Find& f) { return f.left > 0 && !enough(t, f.good); });
}
static float lacking(const Town& t, int good);
float digKeeps(const Town& t, const Yard& y, int good)
{
	if (y.keep >= 0) return float(y.keep);
	float room = 0;
	for (const Building& b : t.buildings) room += roomOf(t, b.id, good);
	for (const Yard& o : t.yards) room += roomOf(t, o.id, good);
	return std::max(30.f, room / 4);                                       // no more than a quarter: food has to get under a roof, too
}
/** So much of what shall lie ready is there; 1 and more: they dig no more of it, unless a house waits. */
static float dug(const Town& t, const Yard& y, int good) { return lacking(t, good) > 0 ? 0 : t.store[size_t(good)] / std::max(.1f, digKeeps(t, y, good)); }
static bool digs(const Town& t, const Yard& y)
{
	const std::vector<Find> all = findsOf(t, y);
	return std::any_of(all.begin(), all.end(), [&](const Find& f) { return dug(t, y, f.good) < 1; });
}
/** "eleven portions and two loads of brushwood"; less than half a load is "some herbs" */
static std::string lotOf(const Town& t, const std::map<int, float>& lot)
{
	float food = 0;
	std::vector<std::string> all;
	auto many = [](float n, const char* one, const char* more) { const size_t k = size_t(std::max(1.f, std::round(n))); return tr(k == 1 ? one : more, inWords(k)); };
	for (const auto& [good, n] : lot) food += n * portions(t, good);
	if (food > 0) all.push_back(many(food, "{0} portion", "{0} portions"));
	for (const auto& [good, n] : lot) if (portions(t, good) <= 0) { const std::string name = lowered(t.defs->goods[size_t(good)].name); all.push_back(n < .5f ? tr("some {0}", name) : tr("{0} of {1}", many(n, "{0} load", "{0} loads"), name)); }
	std::string s;
	for (size_t i = 0; i < all.size(); ++i) s = i == 0 ? all[i] : i + 1 < all.size() ? s + ", " + all[i] : tr("{0} and {1}", s, all[i]);
	return s;
}
static std::string wildSays(const Town& t, const Yard& y)
{
	static const char* const Seasons[4] = { "spring", "summer", "autumn", "winter" };
	const bool fish = y.kind == YardKind::Fish;
	const std::vector<Find> all = findsOf(t, y);
	if (all.empty())
	{
		if (std::none_of(y.tiles.begin(), y.tiles.end(), onFoot(t))) return "Nobody gets there on foot.";
		int bushes = 0, trees = 0;
		for (const Plant& q : t.land.plants) if (!q.gone && !stone(q) && t.yardOf[size_t(tileOf(q))] == y.id) ++(tree(q) ? trees : bushes);
		if (!bushes && !trees) return "Nothing grows here.";
		const bool grows = std::any_of(std::begin(Grounds), std::end(Grounds), [&](const Yields& g) { return Wilds[g.wild].seasons >> t.season() & 1 && ((g.bush > 0 && bushes) || (g.tree > 0 && trees)); });
		return grows ? "What there is lies under the snow." : "Nothing to find before spring. The hands are elsewhere until then.";
	}
	if (std::none_of(all.begin(), all.end(), [](const Find& f) { return f.left > 0; }))
		return tr(fish ? "Fished out. There's more in {0}." : "Picked clean. There's more in {0}.", Seasons[int(std::min_element(all.begin(), all.end(), [](const Find& a, const Find& b) { return a.back < b.back; })->back / 5 + .5) % 4]);
	if (!gives(t, y)) return fish ? "Enough is caught for now. More would spoil." : "Enough is gathered for now. More would spoil.";
	const std::string today = lotOf(t, y.brought[0]), before = lotOf(t, y.brought[1]);
	return (today.empty() ? "" : tr(fish ? "Caught today: {0}." : "Picked today: {0}.", today)) + (today.empty() || before.empty() ? "" : " ") + (before.empty() ? "" : tr("Yesterday: {0}.", before));
}

static std::string digSays(const Town& t, const Yard& y)
{
	const std::vector<Find> all = findsOf(t, y);
	if (all.empty()) return std::none_of(y.tiles.begin(), y.tiles.end(), onFoot(t)) ? "Nobody gets there on foot." : "The boulder is gone, and only soil is left.";
	if (!digs(t, y))
	{
		std::map<int, float> lot;
		for (const Find& f : all) lot[f.good] = t.store[size_t(f.good)];
		return tr("There's enough: {0}. The hands are free for other work.", lotOf(t, lot));
	}
	if (y.hands == 0) return "";                                              // the card says so itself, over the heads
	static const char* const Slow[4] = { "The easy part is dug out. It goes slowly until summer.", "The easy part is dug out. It goes slowly until autumn.", "The easy part is dug out. It goes slowly until winter.", "The easy part is dug out. It goes slowly until spring." };
	static const char* const Until[4] = { "At this pace the easy part lasts until summer.", "At this pace the easy part lasts until autumn.", "At this pace the easy part lasts until winter.", "At this pace the easy part lasts until spring." };
	// By what they brought yesterday: near the hearth that is four times as much as far out. On the first day nobody knows, and the card says that.
	float easy = 0, pace = 0;
	for (const Find& f : all) easy += f.left;
	for (const auto& [good, n] : y.brought[1]) pace += n;
	const int last = pace < 1 ? -1 : int(easy / pace);
	const std::string slow = easy <= 0 ? tr(Slow[t.season()]) : last < 0 ? y.people.empty() ? "" : "By tomorrow it's clear how long the easy part lasts." : last >= int(all[0].back - t.day) ? tr(Until[t.season()]) : !last ? tr("At this pace the easy part is gone by tomorrow.") : tr(last == 1 ? "At this pace the easy part lasts about {0} more day." : "At this pace the easy part lasts about {0} more days.", inWords(size_t(last)));
	const std::string today = lotOf(t, y.brought[0]), before = lotOf(t, y.brought[1]), told = !today.empty() ? tr("Dug today: {0}.", today) : !before.empty() ? tr("Yesterday: {0}.", before) : "";
	return told + (told.empty() || slow.empty() ? "" : " ") + slow;
}

// ---- the work

static Task job(const Yard& y, Do what, int tile, float hours, Skill s) { Task k; k.what = what; k.place = y.id; k.tile = tile; k.hours = hours; k.skill = s; k.urgency = y.urgency; return k; }
static bool grown(const Town& t, const Plant& p, int i) { return !p.gone && tree(p) && std::none_of(t.felled.begin(), t.felled.end(), [&](const Felled& f) { return f.plant == i; }); }
Stand standOf(const Town& t, const Yard& y)
{
	Stand all;
	const auto reach = onFoot(t);
	if (y.kind == YardKind::Wood) for (size_t i = 0; i < t.land.plants.size(); ++i) if (const Plant& p = t.land.plants[i]; t.yardOf[size_t(tileOf(p))] == y.id && grown(t, p, int(i)) && reach(tileOf(p))) ++all.trees, all.loads += treeGives(p.size);
	return all;
}
int standing(const Town& t, const Yard& y) { return y.spare ? 0 : standOf(t, y).trees; }
static bool toPlant(const Town& t, const Yard& y) { return std::any_of(t.felled.begin(), t.felled.end(), [&](const Felled& f) { const int i = tileOf(t.land.plants[size_t(f.plant)]); return !f.planted && t.yardOf[size_t(i)] == y.id && onFoot(t)(i); }); }
static bool gives(const Town& t, const Yard& y);
bool idleWood(const Town& t, const Yard& y) { return y.kind == YardKind::Gather || y.kind == YardKind::Fish ? !gives(t, y) : y.kind == YardKind::Dig ? !digs(t, y) : y.kind == YardKind::Wood && !standing(t, y) && (t.season() == 3 || !toPlant(t, y)); }
static std::string woodSays(const Town& t, const Yard& y)
{
	if (y.spare || standing(t, y)) return "";
	for (size_t i = 0; i < t.land.plants.size(); ++i) if (const Plant& p = t.land.plants[i]; t.yardOf[size_t(tileOf(p))] == y.id && grown(t, p, int(i))) return "Nobody gets to the trees here on foot.";
	if (std::none_of(t.felled.begin(), t.felled.end(), [&](const Felled& f) { return t.yardOf[size_t(tileOf(t.land.plants[size_t(f.plant)]))] == y.id; })) return "No tree stands here.";
	if (!toPlant(t, y)) return "Every tree here is down, and it takes a year and a half until they're back. The hands are free.";
	return t.season() == 3 ? "Every tree here is down, and new ones are only planted from spring on." : y.hands ? "Every tree here is down. The hands are planting new ones." : "Every tree here is down. Hands would plant new ones.";
}
int rockOn(const Town& t, int tile)
{
	for (size_t i = 0; i < t.land.plants.size(); ++i) if (const Plant& q = t.land.plants[i]; !q.gone && tileOf(q) == tile && stone(q)) return int(i);
	return -1;
}
float rockHolds(const Plant& p) { return p.mesh.find("buz") == std::string::npos ? std::round(1 + p.size * 4) : 0; }      // as with Walk Stone; ice holds none
float rockLeft(const Town& t, int plant) { const auto was = t.bare.find(plant * 8 + 7); return rockHolds(t.land.plants[size_t(plant)]) - (was == t.bare.end() ? 0 : was->second); }
/** Nothing stands in the way there any more. */
static void clear(Town& t, Plant& p)
{
	p.away = p.gone = true;
	elementsLook(t, int(p.x), int(p.y), int(p.x), int(p.y));
	look(t, int(p.x) - 2, int(p.y) - 2, int(p.x) + 2, int(p.y) + 2);
	++t.version;
}
float rockTake(Town& t, int plant, float most)
{
	Plant& p = t.land.plants[size_t(plant)];
	if (p.gone || !stone(p)) return 0;
	const float left = rockLeft(t, plant), n = std::clamp(most, 0.f, left);
	if (left - n > Rest) t.bare[plant * 8 + 7] += n;
	else t.bare.erase(plant * 8 + 7), clear(t, p);
	return n;
}
/** The driest tile nobody is about; -1: none is thirsty. */
static int driest(const Town& t, const Yard& y)
{
	int best = -1;
	for (int i : y.tiles) if (thirsty(t, i) && !held(t, i) && (best < 0 || t.fields.damp[size_t(i)] < t.fields.damp[size_t(best)])) best = i;
	return best;
}
Task pourTask(const Town& t, const Person& p)
{
	const Yard* y = p.load.n > 0 && p.load.good == t.defs->good("su") ? t.yard(p.job) : nullptr;
	const int at = y && y->kind == YardKind::Field && y->urgency > 1 ? driest(t, *y) : -1;
	if (at < 0) return {};
	Task k = job(*y, Do::Tend, at, .05f, Skill::Field);
	k.good = p.load.good; k.n = p.load.n;
	return k;
}
Task yardsTask(const Town& t, const Yard& y, const Person& p)
{
	if (y.kind == YardKind::Store || y.kind == YardKind::Drying || y.kind == YardKind::Burial) return {};
	const auto reach = onFoot(t);
	Task best;
	int first = 9;
	float near = 1e9f;
	auto offer = [&](int rank, int tile, Do what, float hours, Skill s, int good = -1)
	{
		const Spot m = middleOf(tile);
		const float d = std::hypot(m.x - p.x, m.y - p.y);
		if (rank > first || (rank == first && d >= near) || held(t, tile) || !reach(tile)) return;
		first = rank; near = d; best = job(y, what, tile, hours, s);
		if (good >= 0) best.good = good, best.n = 1;
	};
	if (y.kind == YardKind::Gather || y.kind == YardKind::Fish)
	{
		std::array<bool, std::size(Grounds)> no{};
		for (size_t g = 0; g < no.size(); ++g) no[g] = enough(t, t.defs->good(Wilds[Grounds[g].wild].good));
		each(t, y, [&](const Yields& g, int, int tile, float, float left)
		{
			const int rank = int(&g - Grounds), good = t.defs->good(Wilds[g.wild].good);
			if (left > 0 && !no[size_t(rank)]) offer(good == y.first ? -1 : rank, tile, y.kind == YardKind::Fish ? Do::Fish : Do::Gather, Wilds[g.wild].hours, Skill::Gather, good);
		});
		return best;
	}
	if (y.kind == YardKind::Dig)
	{
		// What there is least of goes first, and what still comes fast before what comes slowly; a wish goes before both.
		std::array<float, std::size(Grounds)> has{};
		for (size_t g = 0; g < has.size(); ++g) has[g] = Grounds[g].dig > 0 ? dug(t, y, t.defs->good(Wilds[Grounds[g].wild].good)) : 1;
		each(t, y, [&](const Yields& g, int, int tile, float, float left)
		{
			const int good = t.defs->good(Wilds[g.wild].good);
			const float mine = has[size_t(&g - Grounds)];
			const bool wish = good == y.first, slow = left <= 0;
			if (mine < 1) offer(wish ? slow - 2 : slow * 4 + int(std::count_if(has.begin(), has.end(), [&](float h) { return h < mine; })), tile, Do::Gather, Wilds[g.wild].hours * (slow ? 1 : Own), Skill::Gather, good);
		});
		return best;
	}
	const float day = year(t);
	if (y.kind == YardKind::Wood)
	{
		if (!y.spare) for (size_t i = 0; i < t.land.plants.size(); ++i) if (const Plant& q = t.land.plants[i]; t.yardOf[size_t(tileOf(q))] == y.id && grown(t, q, int(i))) offer(1, tileOf(q), Do::Fell, 1.2f, Skill::Wood);
		if (best.what == Do::None && t.season() != 3) for (const Felled& f : t.felled) if (const int i = tileOf(t.land.plants[size_t(f.plant)]); !f.planted && t.yardOf[size_t(i)] == y.id) offer(2, i, Do::Sow, .3f, Skill::Wood);
		return best;
	}
	const Crop* c = y.crop >= 0 && y.crop < int(t.crops.size()) ? &t.crops[size_t(y.crop)] : nullptr;
	// Water for the driest of it, one load for each, before anything else but the harvest; only where the Keeper has put the field before all else, for it costs a hand half a morning.
	if (y.urgency > 1 && std::none_of(y.tiles.begin(), y.tiles.end(), [&](int i) { return t.sown[size_t(i)].crop >= 0 && t.sown[size_t(i)].grown >= 1; }))
	{
		const auto on = std::count_if(t.people.begin(), t.people.end(), [&](const Person& q) { return q.id != p.id && q.task.place == y.id && (q.task.what == Do::Draw || (q.task.what == Do::Tend && q.load.n > 0)); });
		const int at = std::count_if(y.tiles.begin(), y.tiles.end(), [&](int i) { return thirsty(t, i); }) > on ? driest(t, y) : -1;
		if (const int from = at >= 0 ? bankNear(t, middleOf(at), 60) : -1; from >= 0) offer(0, from, Do::Draw, t.weather().cold > .75f ? .8f : .3f, Skill::Field, t.defs->good("su"));
	}
	const bool now = c && day >= float(c->sowFrom) && day < float(c->sowTo) + 1 && t.store[size_t(c->seed)] > .01f;
	for (int i : y.tiles)
	{
		const Sown& s = t.sown[size_t(i)];
		if (s.crop >= 0 && s.grown >= 1) offer(0, i, Do::Harvest, .3f, Skill::Field);
		else if (s.crop >= 0) { if (s.grown > .25f + .35f * s.tended && s.tended < 2) offer(3, i, Do::Tend, .15f, Skill::Field); }
		else if (!now || (c->warm && t.land.lie.warm[size_t(i)] <= .4f)) continue;
		else if (s.tilled) offer(1, i, Do::Sow, .15f, Skill::Field);
		else offer(2, i, Do::Till, .4f, Skill::Field);
	}
	return best;
}
/** A tree comes down. */
static void fell(Town& t, int plant, Spot at)
{
	Plant& p = t.land.plants[size_t(plant)];
	if (tree(p))
	{
		put(t, t.defs->good("tomruk"), treeGives(p.size), at, -1, 1, .9f);           // green: once split it needs five days of sun and wind
		const auto was = std::find_if(t.felled.begin(), t.felled.end(), [&](const Felled& f) { return f.plant == plant; });
		const float size = was == t.felled.end() ? p.size : was->size;
		if (was != t.felled.end()) t.felled.erase(was);
		t.felled.push_back({ plant, t.day, size });
	}
	clear(t, p);
}
static void harvest(Town& t, Yard& y, int tile)
{
	Sown& s = t.sown[size_t(tile)];
	if (s.crop < 0 || s.grown < 1) return;
	const Crop& c = t.crops[size_t(s.crop)];
	const float n = yieldOf(t, tile), soil = std::sqrt(t.fields.strength[size_t(tile)] * t.fields.depth[size_t(tile)]) * 1.6f;
	if (n < .5f * c.yield)
	{
		const float fair = std::min(1.f, s.fair), care = .6f + .2f * std::min(2.f, s.tended);
		int why = -1;
		if (soil <= fair && soil <= care)
			why = t.fields.depth[size_t(tile)] < .3f ? because(t, { .key = "soil_gone", .yard = y.id, .because = because(t, { .key = "slope_bare" }) })
				: because(t, { .key = "soil_tired", .yard = y.id, .much = std::max(2.f, std::round((t.land.lie.strength[size_t(tile)] - t.fields.strength[size_t(tile)]) / std::max(.05f, c.takes))) });
		else if (fair <= care)
			why = keyIs(t, y.why, { "frosted", "drowned", "parched" }) ? y.why : t.fields.damp[size_t(tile)] < c.damp ? because(t, { .key = "parched", .yard = y.id, .because = t.season() ? because(t, { .key = "dry_summer" }) : -1 }) : because(t, { .key = "drowned", .yard = y.id, .because = longRain(t) });
		else why = because(t, { .key = "weeds", .yard = y.id, .because = noHands(t, y) });
		if (!keyIs(t, y.why, { "harvest_small" })) small(t, y, why);
	}
	// It stands in stooks, one for nine tiles.
	const int x = tile % MapSize / 3 * 3 + 1, z = tile / MapSize / 3 * 3 + 1;
	put(t, c.good, n / std::max(1.f, portions(t, c.good)), middleOf(Land::inside(x, z) && t.yardOf[Land::at(x, z)] == y.id ? int(Land::at(x, z)) : tile));
	float& strength = t.fields.strength[size_t(tile)];
	strength = std::clamp(strength - c.takes, .02f, 1.f);
	s = {};
}
bool netter(const Town& t, const Person& p)
{
	const Building* b = t.building(p.job);
	return b && usesAnHour(t, *b, t.defs->good("balik")) > 0;
}
/** Loads of it that unfinished houses and workshops still wait for and nobody has found yet; for fish a workshop has its own hands. */
static float lacking(const Town& t, int good)
{
	float n = -t.store[size_t(good)];
	for (const Building& b : t.buildings)
	{
		if (!b.done) for (const Amount& a : t.def(b).cost) if (a.good == good) n += std::max(a.n, lies(t, b.id, good));
		if (good != t.defs->good("balik") && usesAnHour(t, b, good) > 0) for (const Amount& a : t.def(b).recipes[size_t(b.recipe)].in) if (a.good == good) n += a.n * float(std::max(2, b.hands));
	}
	for (const Person& p : t.people) n -= p.load.good == good ? p.load.n : (p.task.what == Do::Gather || p.task.what == Do::Fish) && p.task.good == good ? p.task.n : 0;
	return n;
}
/** So far from the hearth, tiles, people look under bushes and trees, and for camellias. */
static constexpr float Looks = 30, Picks = 45;
/** The nearest tile where the i-th of the Wilds lies in the ground, or on a camellia; `more` is added to every distance. */
static int digs(const Town& t, Spot home, int i, auto&& more)
{
	const Lie& l = t.land.lie;
	if (i == 11) return follow(l.toShore, home, 250);                           // a journey, but the sea is never out of reach
	float best = 1e9f;
	int tile = -1;
	auto look = [&](int x, int y) { if (t.walk.open(x, y)) if (const float d = std::hypot(float(x) - home.x, float(y) - home.y) + more(); d < best) best = d, tile = int(Land::at(x, y)); };
	if (i == 12) { for (const Plant& q : t.land.plants) if (!q.gone && q.mesh == "doga_kamelya" && std::hypot(q.x - home.x, q.y - home.y) < Picks) look(int(q.x), int(q.y)); return tile; }
	for (int y = std::max(0, int(home.y) - 45); y < std::min(MapSize, int(home.y) + 45); ++y)
		for (int x = std::max(0, int(home.x) - 45); x < std::min(MapSize, int(home.x) + 45); ++x)
			if (inGround(t, i, Land::at(x, y))) look(x, y);
	return tile;
}
/** Food for less than three days. */
static bool scarce(const Town& t)
{
	const int water = t.defs->good("su");
	float food = 0, eats = 0;
	for (const Person& q : t.people) eats += rationOf(t, q, t.customs);
	for (size_t g = 0; g < t.store.size(); ++g) if (int(g) != water) food += t.store[g] * portions(t, int(g));
	return food < 3 * eats;
}
/** What a house or a workshop waits for nobody else brings: one in eight looks for it, however much there is to carry. In a hungry town they go before any food and also build with it: the Smoke Loft is a way out of hunger. Whoever belongs to a drawn place works for that place and doesn't count. */
static bool few(const Town& t, bool hungry)
{
	return std::count_if(t.people.begin(), t.people.end(), [&](const Person& q)
	{
		const Task& k = q.task;
		if ((k.what == Do::Gather || k.what == Do::Fish) && k.urgency == 2 && k.place < 0) return !hungry || portions(t, k.good) <= 0;
		const Building* b = hungry && k.place >= 0 ? t.building(k.place) : nullptr;
		return b && !b->done;
	}) < long(t.people.size() + 7) / 8;
}
bool sitesFirst(const Town& t) { return scarce(t) && few(t, true); }
std::vector<Loose> looseAt(const Town& t, int tile)
{
	const size_t at = size_t(tile);
	const Spot m = middleOf(tile);
	const Lie& l = t.land.lie;
	const float far = std::hypot(m.x - float(t.land.hearthX) - 2.5f, m.y - float(t.land.hearthY) - 2.5f);
	const bool wet = t.land.wet(tile % MapSize, tile / MapSize);
	bool green = false, wood = false, tea = false;
	for (const Plant& q : t.land.plants) if (!q.gone && !stone(q) && tileOf(q) == tile) green = true, wood = wood || tree(q), tea = tea || q.mesh == "doga_kamelya";
	const Json& never = t.defs->file("peoples")["peoples"][FolkIds[size_t(t.folk)]]["never"];
	std::vector<Loose> all;
	for (int i = 1; i < int(std::size(Wilds)); ++i)
	{
		const Wild& w = Wilds[i];
		const bool lies = i < 6 ? green && far < Looks : i == 6 ? wet : i == 7 || i == 8 || i == 10 ? !wet && inGround(t, i, at) : i == 9 ? wood && far < Looks : i == 11 ? wet && !l.fresh[at] : tea && far < Picks;
		if (!lies || std::any_of(never.list.begin(), never.list.end(), [&](const Json& n) { return n.str() == w.good; })) continue;
		Loose f{ .good = t.defs->good(w.good), .left = std::max(0.f, w.most - t.picked[size_t(i)]), .most = w.most, .asked = i > 6, .tree = i == 9 || i == 12 };
		f.endless = w.most > 1e6f;
		f.now = (w.seasons >> t.season() & 1) && f.left > .1f * w.most && ((i > 5 && i != 9) || t.fields.snow[at] < Covers);
		int next = t.season() + 1;
		while (!(w.seasons >> next % 4 & 1)) ++next;
		f.again = 5 * (std::floor(t.day / 5) + next - t.season());
		all.push_back(f);
	}
	return all;
}
/** A pit where this lies; `now`: with hands, and it still comes fast. */
static const Yard* pitFor(const Town& t, int good, bool now)
{
	for (const Yard& y : t.yards)
		if (y.kind == YardKind::Dig && (!now || !y.people.empty()))
			for (const Find& f : findsOf(t, y)) if (f.good == good && (!now || f.left > 0)) return &y;
	return nullptr;
}
/** `foodOnly`: for somebody who goes hungry. */
static Task find(const Town& t, const Person& p, bool foodOnly)
{
	const Spot home{ t.land.hearthX + 2.5f, t.land.hearthY + 2.5f };
	Dice whim(t.seed * 2654435761u ^ uint32_t(p.id) * 40503u ^ uint32_t(t.day * 96) * 69069u);
	whim.next(); whim.next();
	Task k;
	k.skill = Skill::Gather; k.urgency = 0; k.n = 1;
	auto near = [&](const std::vector<uint8_t>& way, float off, int most) { const int i = follow(way, { home.x + whim.between(-off, off), home.y + whim.between(-off, off) }, most); return i >= 0 ? i : follow(way, home, most); };      // not everybody at the same stone
	// Water for a day and a half goes before everything else, for half a day when the food runs out too.
	const int water = t.defs->good("su");
	float need = 0, had = t.store[size_t(water)];
	for (const Person& q : t.people) need += rationOf(t, q, Customs{}) * 1.5f, had += q.task.what == Do::Draw ? 1.f : 0.f;
	const bool hungry = foodOnly || scarce(t);
	if (!foodOnly && had * portions(t, water) < need * (hungry ? .3f : 1.f) && streamOpen(t.weather().cold))
		if (const int bank = near(t.land.lie.toWater, 5, 60); bank >= 0) { k.what = Do::Draw; k.good = water; k.tile = bank; k.hours = t.weather().cold > .75f ? .8f : .3f; k.urgency = 1; return k; }
	// Nets go to the bank that was drawn for it, as long as it gives any.
	const bool low = !foodOnly && netter(t, p) && t.store[size_t(t.defs->good("balik"))] < 9;      // three days' work for the house; more would spoil
	if (low) for (const Yard& y : t.yards) if (y.kind == YardKind::Fish) if (Task at = yardsTask(t, y, p); at.what == Do::Fish) { at.urgency = 2; return at; }
	// Under some bush or tree within thirty tiles, not the furthest one; what lies under snow nobody finds.
	int spots[2] = { -1, -1 };
	float least[2] = { 1e9f, 1e9f };
	for (int n = 0; n < 60 && !t.land.plants.empty(); ++n)
		if (const Plant& q = t.land.plants[size_t(whim.below(int(t.land.plants.size())))]; !q.gone && !stone(q) && t.walk.open(int(q.x), int(q.y)) && std::hypot(q.x - home.x, q.y - home.y) < Looks && t.fields.snow[size_t(tileOf(q))] < Covers)
			for (int i = 0; i <= int(tree(q)); ++i) if (const float d = std::hypot(q.x - p.x, q.y - p.y); d < least[i]) least[i] = d, spots[i] = tileOf(q);
	// From day to day: food for three days and brushwood for the coming night. More is there only when the Keeper asks for it.
	float burn = 1;
	for (const FireAt& f : t.fires) if (const Building* b = t.building(f.building); b && f.want != FireAt::Out) burn += eatsADay(t, *b, t.weather().cold, true);
	const bool asked = !foodOnly && few(t, hungry);
	// Before any food goes only what can be had: else a town where no clay lies would starve for want of it.
	auto within = [&](int i) { const int at = i == 9 ? spots[1] : digs(t, home, i, [] { return 0.f; }); return at >= 0 && t.walk.piece(middleOf(at)) == t.walk.piece({ p.x, p.y }); };
	int pick = -1;
	float most = 0;
	for (int i = 1; i < int(std::size(Wilds)); ++i)
	{
		const Wild& w = Wilds[i];
		const int g = t.defs->good(w.good);
		if (i > 9 && lacking(t, g) <= 0) continue;                                 // asked for by a workshop, or not at all
		if ((i < 6 || i == 9) && spots[i == 9] < 0) continue;
		if (g < 0 || !(w.seasons >> t.season() & 1) || never(t, w.good)) continue;
		if (i > 6 && i != 9 && lacking(t, g) > 0 && pitFor(t, g, true)) continue;      // the last resort: somebody digs for it already
		const float eaten = portions(t, g), want = eaten > 0 && hungry ? 4.f : i > 5 || eaten > 0 ? (lacking(t, g) <= 0 ? 0.f : hungry && asked && within(i) ? 100.f : 1.f) : t.store[size_t(g)] < (i == 1 ? burn : 6.f) ? .6f : 0;
		const float left = 1 - t.picked[size_t(i)] / w.most, good = want * left * whim.between(.5f, 1);
		if (left > .1f && good > most && (!foodOnly || eaten > 0)) most = good, pick = i;
	}
	const bool nets = low && t.picked[6] < .9f * Wilds[6].most;
	if (nets) pick = 6;
	if (pick < 0) return {};
	const Wild& w = Wilds[pick];
	k.good = t.defs->good(w.good); k.hours = w.hours; k.what = pick == 6 ? Do::Fish : Do::Gather;
	if (nets || (hungry && portions(t, k.good) > 0)) k.urgency = 2;                  // goes before every heap that wants tidying
	else if (asked && lacking(t, k.good) > 0) k.urgency = 2;
	if (pick == 6)
	{
		const int stream = near(t.land.lie.toWater, 12, 40), shore = near(t.land.lie.toShore, 12, 40);
		k.tile = stream < 0 || (shore >= 0 && whim.below(2)) ? shore : stream;
		return k.tile >= 0 ? k : Task{};
	}
	if (pick > 6) k.n = w.loads;
	if (pick > 6 && pick != 9)
	{
		k.tile = digs(t, home, pick, [&] { return whim.between(0, 8); });
		return k.tile >= 0 ? k : Task{};
	}
	k.tile = spots[pick == 9];
	return k;
}
Source sourceOf(const Town& t, int good)
{
	const std::string& name = t.defs->goods[size_t(good)].name;
	const Spot home{ t.land.hearthX + 2.5f, t.land.hearthY + 2.5f };
	auto trees = [&](bool drawn) { return std::any_of(t.land.plants.begin(), t.land.plants.end(), [&](const Plant& q) { const Yard* y = !q.gone && tree(q) ? t.yard(t.yardOf[size_t(tileOf(q))]) : nullptr; return !q.gone && tree(q) && (!drawn || (y && y->kind == YardKind::Wood && !y->spare)); }); };
	for (size_t i = 1; i < std::size(Wilds); ++i)
	{
		const Wild& w = Wilds[i];
		if (good != t.defs->good(w.good)) continue;
		const bool wild = i < 7, fish = i == 6;
		if (wild)
			for (const Yard& y : t.yards)
			{
				const std::vector<Find> all = findsOf(t, y);
				if (std::none_of(all.begin(), all.end(), [&](const Find& f) { return f.good == good && f.left > 0; })) continue;
				return y.hands < 1 ? Source{ Source::Asks, tr("Nobody has been sent to the {0} yet.", y.name) } : Source{ Source::Comes, fish ? "It's caught at your fishing spot." : "It comes from your patch." };
			}
		int next = t.season() + (t.picked[i] >= .9f * w.most);
		while (!(w.seasons >> next % 4 & 1)) ++next;
		static const char* const Seasons[4] = { "spring", "summer", "autumn", "winter" };
		if (wild && next != t.season() && w.seasons >> t.season() & 1) return { Source::Asks, fish ? "The water close by is fished out. Draw a fishing spot (The land, Fish)." : "Around the town it's picked clean. Draw a patch (The land, Gather)." };
		if (i != 9 && next != t.season()) return { Source::Nowhere, tr("Nobody finds any before {0}.", Seasons[next % 4]) };
		if (i > 6 && i != 9)
		{
			const int k = digs(t, home, int(i), [] { return 0.f; });
			if (k < 0) return { Source::Nowhere, "Nobody finds any within reach." };
			const int n = int(std::lround(std::hypot(float(k % MapSize) + .5f - home.x, float(k / MapSize) + .5f - home.y)));
			if (i < 11)
			{
				if (const Yard* y = pitFor(t, good, false)) return y->hands < 1 ? Source{ Source::Asks, tr("Nobody has been sent to the {0} yet.", y->name) } : Source{ Source::Comes, pitFor(t, good, true) || y->people.empty() ? "It comes from your pit." : "Your pit gives it slowly now. A second one would be faster (The land, Dig)." };
				return { Source::Comes, i == 7 ? "Free hands look for it. A pit at a boulder or on bare rock is faster (The land, Dig)." : i == 8 ? "Free hands look for it. A pit in a damp hollow or by a stream is faster (The land, Dig)." : "Free hands look for it. A pit on warm or black ground is faster (The land, Dig)." };
			}
			return { Source::Comes, tr(i == 12 ? n < 6 ? "Tea grows close to the hearth." : "Tea grows {1} tiles from the hearth." : n < 6 ? "{0} lies close to the hearth." : "{0} lies {1} tiles from the hearth.", name, inWords(size_t(n))) + " " + tr("Free hands fetch it, but only a few of them while food is short.") };
		}
		if (i != 9) return { Source::Comes, fish ? "Free hands catch a little. Draw a fishing spot for more (The land, Fish)." : "Free hands find a little around the town. Draw a patch for more (The land, Gather)." };
		if (trees(true)) return { Source::Comes, "It is cut in the wood you have drawn." };
		if (next == t.season()) return { Source::Comes, "Fallen wood lies under the trees, enough for a house or two. For more, draw a wood (The land, Wood)." };
		return trees(false) ? Source{ Source::Asks, "Only trees give any now. Draw a wood (The land, Wood)." } : Source{};
	}
	if (good == t.defs->good("su")) return { Source::Comes, "People draw it from the stream." };
	for (size_t c = 0; c < t.crops.size(); ++c)
		if (t.crops[c].good == good) return std::any_of(t.yards.begin(), t.yards.end(), [&](const Yard& y) { return y.crop == int(c); }) ? Source{ Source::Comes, "It grows in your field." } : Source{ Source::Asks, "It has to be sown. Draw a field for it (The land, Field)." };
	for (size_t d = 0; d < t.defs->buildings.size(); ++d)
	{
		const BuildingDef& b = t.defs->buildings[d];
		if (b.phase != 1 || b.hands < 1) continue;
		for (const Recipe& r : b.recipes)
		{
			if (std::none_of(r.out.begin(), r.out.end(), [&](const Amount& a) { return a.good == good; })) continue;
			for (const Amount& a : r.in) if (a.good != good && t.store[size_t(a.good)] < a.n) if (const Source from = sourceOf(t, a.good); from.how == Source::Nowhere) return { Source::Nowhere, tr("The {0} makes it from {1}.", b.name, lowered(t.defs->goods[size_t(a.good)].name)) + " " + tr(from.says) };
			const auto h = std::find_if(t.buildings.begin(), t.buildings.end(), [&](const Building& o) { return o.def == int(d) && o.done; });
			return h == t.buildings.end() ? Source{ Source::Asks, tr("The {0} makes it. There is none yet (Build, {1}).", b.name, b.folk == Folk::Ortak ? "Commons" : "Ember") } : h->hands < 1 ? Source{ Source::Asks, tr("The {0} makes it. Nobody works there yet. Click it and send somebody.", b.name) } : Source{ Source::Comes, tr("The {0} makes it.", b.name) };
		}
	}
	return {};
}
Task gatherTask(const Town& t, const Person& p) { return find(t, p, false); }
Task netsTask(const Town& t, const Person& p)
{
	if (!netter(t, p) || t.store[size_t(t.defs->good("balik"))] >= 3) return {};
	const Task k = find(t, p, false);
	return k.what == Do::Fish ? k : Task{};
}
Task foodTask(const Town& t, const Person& p)
{
	for (const Yard& y : t.yards) if (y.kind == YardKind::Field) if (Task k = yardsTask(t, y, p); k.what == Do::Harvest) { k.urgency = 2; return k; }
	return find(t, p, true);
}
void yardsDone(Town& t, Person& p, const Task& k)
{
	if (k.tile < 0 || k.tile >= int(t.sown.size())) return;
	const size_t i = size_t(k.tile);
	Sown& s = t.sown[i];
	Yard* y = t.yard(k.place);
	const Spot at = middleOf(k.tile);
	auto standing = [&](bool trees) { for (size_t n = 0; n < t.land.plants.size(); ++n) if (const Plant& q = t.land.plants[n]; !q.gone && tileOf(q) == k.tile && (!trees || tree(q))) return int(n); return -1; };
	switch (k.what)
	{
	case Do::Till:
		for (int n; (n = standing(false)) >= 0;) fell(t, n, at);
		if (const int ash = t.defs->good("kul"); ash >= 0 && spend(t, ash, .1f, at) > .05f) t.fields.strength[i] = std::min(1.f, t.fields.strength[i] + .04f);
		s.tilled = true;
		break;
	case Do::Sow:
		if (y && y->kind == YardKind::Wood) { for (Felled& f : t.felled) if (tileOf(t.land.plants[size_t(f.plant)]) == k.tile) f.planted = true; break; }
		if (!y || y->crop < 0 || s.crop >= 0) break;
		// shortcut: the seed for a tile, a sixteenth of a load, comes from the nearest heap without being carried
		if (const int seed = t.crops[size_t(y->crop)].seed; spend(t, seed, 1 / std::max(1.f, portions(t, seed)), at) * portions(t, seed) > .5f) s.crop = int8_t(y->crop), s.grown = s.fair = s.tended = 0;
		else y->why = because(t, { .key = "seed_eaten" });
		break;
	case Do::Tend:
		if (p.load.n <= 0) { s.tended = std::min(2.f, s.tended + 1); break; }
		// Poured at the roots; what runs off is for the tiles beside it.
		for (int n = 0; n < 5; ++n) if (const int x = k.tile % MapSize + (n == 1) - (n == 2), z = k.tile / MapSize + (n == 3) - (n == 4); Land::inside(x, z)) { float& damp = t.fields.damp[Land::at(x, z)]; damp = std::min(1.f, damp + Pours * p.load.n * (n ? .5f : 1.f)); }
		p.load = {};
		break;
	case Do::Harvest: if (y) harvest(t, *y, k.tile); break;
	case Do::Fell: if (const int n = standing(true); n >= 0) fell(t, n, at); break;
	case Do::Draw: p.load = { k.good, 1, 1 - foulAt(t, k.tile), 0 }; break;
	case Do::Gather: case Do::Fish:
		for (size_t n = 1; n < std::size(Wilds); ++n)
			if (k.good == t.defs->good(Wilds[n].good))
			{
				auto brings = [&](float share) { return std::min(1.f, Wilds[n].loads * (k.what == Do::Fish && t.weather().cold > .75f ? 1 / 3.f : 1.f) * (k.what == Do::Fish && netter(t, p) ? Nets : 1) * share * (1 + p.skill[size_t(Skill::Gather)])); };
				float much = 0;
				if (y)
				{
					// From this tile and two around it, the nearest first.
					std::vector<std::pair<float, std::pair<int, float>>> near;
					each(t, *y, [&](const Yields& g, int key, int tile, float, float left) { if (const float d = std::hypot(middleOf(tile).x - at.x, middleOf(tile).y - at.y); g.wild == int(n) && left > 0 && d < 2.5f) near.push_back({ d, { key, left } }); });
					std::sort(near.begin(), near.end());
					for (const auto& [d, one] : near)
					{
						const float take = std::min(one.second, brings(y->kind == YardKind::Dig ? 1 / Wilds[n].loads : Known) - much);      // out of a pit nobody comes with less than they can carry
						if (take <= 0) break;
						if (const size_t q = size_t(one.first / 8); q < t.land.plants.size() && stone(t.land.plants[q])) much += rockTake(t, int(q), take);
						else t.bare[one.first] += take, much += take;
					}
					if (much <= 0 && y->kind == YardKind::Dig && inGround(t, int(n), i)) much = brings(1);      // the easy part is gone, but nobody is ever without stone
					if (much > 0) y->brought[0][k.good] += much;
				}
				else much = brings(std::max(.1f, 1 - t.picked[n] / Wilds[n].most)), t.picked[n] += much;
				if (much > 0) p.load = { k.good, much, 1, 0 };
			}
		break;
	default: break;
	}
}

Json yardsWrite(const Town& t)
{
	Json yards = Json::array(), sown = Json::array();
	for (const Yard& y : t.yards)
	{
		Json takes = Json::array();
		for (size_t g = 0; g < y.takes.size(); ++g) if (y.takes[g]) takes.push(t.defs->goods[g].id);
		Json brought = Json::array();
		for (size_t d = 0; d < 2; ++d) for (const auto& [good, n] : y.brought[d]) brought.push(Json::array().push(int(d)).push(t.defs->goods[size_t(good)].id).push(n));
		yards.push(Json::object().set("id", y.id).set("kind", int(y.kind)).set("name", y.name).set("tiles", saved::list(y.tiles)).set("crop", y.crop >= 0 && y.crop < int(t.crops.size()) ? t.crops[size_t(y.crop)].id : "").set("spare", y.spare)
			.set("all", y.takes.empty()).set("takes", takes).set("hands", y.hands).set("urgency", y.urgency).set("people", saved::list(y.people)).set("says", y.says).set("why", y.why).set("thirst", y.thirst).set("first", y.first >= 0 ? t.defs->goods[size_t(y.first)].id : "").set("brought", brought).set("keep", y.keep));
	}
	for (size_t i = 0; i < t.sown.size(); ++i)
		if (const Sown& s = t.sown[i]; s.tilled || s.crop >= 0 || s.name >= 0)
			sown.push(Json::object().set("at", int(i)).set("crop", s.crop >= 0 && s.crop < int(t.crops.size()) ? t.crops[size_t(s.crop)].id : "").set("tilled", s.tilled).set("grown", s.grown).set("tended", s.tended).set("name", s.name).set("fair", s.fair));
	Json felled = Json::array();
	for (const Felled& f : t.felled) felled.push(Json::array().push(f.plant).push(f.day).push(f.size).push(f.planted).push(t.land.plants[size_t(f.plant)].size));
	Json bare = Json::array();
	for (const auto& [key, n] : t.bare) bare.push(Json::array().push(key).push(n));
	return Json::object().set("yards", yards).set("sown", sown).set("felled", felled).set("picked", saved::list(t.picked)).set("bare", bare);
}
void yardsRead(Town& t, const Json& j)
{
	auto crop = [&](const Json& q) { for (size_t i = 0; i < t.crops.size(); ++i) if (t.crops[i].id == q.str()) return int(i); return -1; };
	t.yards.clear();
	std::fill(t.yardOf.begin(), t.yardOf.end(), -1); std::fill(t.sown.begin(), t.sown.end(), Sown{});
	for (const Json& q : j["yards"].list)
	{
		Yard y;
		y.id = saved::id(q["id"]); y.kind = YardKind(std::clamp(q["kind"].whole(), 0, int(YardKind::Count) - 1)); y.name = q["name"].str(); y.crop = crop(q["crop"]); y.spare = q["spare"].yes();
		y.hands = std::clamp(q["hands"].whole(), 0, 1000); y.urgency = std::clamp(q["urgency"].whole(1), 0, 2); y.people = saved::ids(q["people"]); y.says = q["says"].str(); y.why = q["why"].whole(-1); y.thirst = q.has("thirst") ? q["thirst"].number : -1; y.first = t.defs->good(q["first"].str()); y.keep = std::clamp(q["keep"].whole(-1), -1, 999);
		for (const Json& b : q["brought"].list) if (const int g = t.defs->good(b[size_t(1)].str()); g >= 0) y.brought[size_t(std::clamp(b[size_t(0)].whole(), 0, 1))][g] = std::clamp(b[2].num(), 0.f, 1000.f);
		if (t.building(y.id)) { ++t.lost; continue; }
		for (int i : saved::ids(q["tiles"])) if (i >= 0 && i < int(t.yardOf.size()) && t.yardOf[size_t(i)] < 0 && t.taken[size_t(i)] < 0) t.yardOf[size_t(i)] = y.id, y.tiles.push_back(i);
		if (!q["all"].yes(true)) { y.takes.assign(t.defs->goods.size(), 0); for (const Json& g : q["takes"].list) if (const int k = t.defs->good(g.str()); k >= 0) y.takes[size_t(k)] = 1; }
		if (!y.tiles.empty()) t.yards.push_back(std::move(y));
	}
	saved::order(t.yards, t.nextId);
	for (Yard& y : t.yards) if (!y.name.ends_with(tr(Nouns[size_t(y.kind)], ""))) y.name = nameOf(t, y.kind, y.tiles);      // saved in the other language
	for (Yard& y : t.yards)
	{
		std::erase_if(y.people, [&](int id) { const Person* p = t.person(id); return !p || p->job >= 0; });
		for (int id : y.people) t.person(id)->job = y.id;
	}
	t.felled.clear();
	for (const Json& q : j["felled"].list)
	{
		const Felled f{ q[size_t(0)].whole(-1), q[1].number, std::clamp(q[2].num(1), .1f, 3.f), q[3].yes() };
		if (f.plant < 0 || size_t(f.plant) >= t.land.plants.size()) continue;
		Plant& p = t.land.plants[size_t(f.plant)];
		p.size = std::clamp(q[4].num(1), .1f, 3.f);
		t.felled.push_back(f);
	}
	saved::read(j["picked"], t.picked, 0, 1000);
	t.bare.clear();
	for (const Json& q : j["bare"].list) if (const int key = q[size_t(0)].whole(-1); key >= 0) t.bare[key] = std::clamp(q[1].num(), 0.f, 1000.f);
	for (const Json& q : j["sown"].list)
		if (const int i = q["at"].whole(-1); i >= 0 && i < int(t.sown.size())) t.sown[size_t(i)] = { int8_t(crop(q["crop"])), q["tilled"].yes(), std::clamp(q["grown"].num(), 0.f, 10.f), std::clamp(q["tended"].num(), 0.f, 10.f), q["name"].whole(-1), std::clamp(q["fair"].num(), 0.f, 10.f) };
}
}
