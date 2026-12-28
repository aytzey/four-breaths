#include "Work.h"
#include "Because.h"
#include "Count.h"
#include "Customs.h"
#include "Elements.h"
#include "Cistern.h"
#include "Goods.h"
#include "Lives.h"
#include "People.h"
#include "Save.h"
#include "Story.h"
#include "Yards.h"
#include <algorithm>
#include <cmath>

/**
 * What it costs, whole game, bodies, fields and fires with it (Tests/working.cpp, many(); processor time of the laptop, 28 December 2026):
 * 400 people .6 ms a game minute, at worst 5, one or two minutes in two days above 4 ms; 1000 people 1.6 ms, at worst 10, and 150 to 220 of 2880 minutes above 4 ms, all through the morning.
 * With 400 people seven tenths of it are the work (workStep), two fifths of that the board (fill), made anew in each step in which somebody looks. A game minute is some 15 frames. Phase 1 has about a hundred people;
 * for a thousand let the board live for some frames before anything else is tried.
 */
namespace nefes
{
constexpr float Hearing = 45;              // tiles, of the bell
static float between(Spot a, Spot b) { return std::hypot(a.x - b.x, a.y - b.y); }
static Spot spot(const Person& p) { return { p.x, p.y }; }
static int tileOf(Spot s) { return int(Land::at(std::clamp(int(s.x), 0, MapSize - 1), std::clamp(int(s.y), 0, MapSize - 1))); }
static Spot tileSpot(int i) { return { float(i % MapSize) + .5f, float(i / MapSize) + .5f }; }
/** Where one stands to take from a heap: before it, or at the door of the house it is in. */
static Spot reachOf(const Town& t, const Pile& p) { const Building* b = t.building(p.building); return b ? peopleDoor(t, *b) : Spot{ p.x, p.y }; }
/** So many go there that a map of the ways pays. */
static bool common(const Town& t, const Building& b) { return b.done && (t.def(b).room >= 20 || t.def(b).id == "ocak"); }
float bears(const Person& p) { static constexpr float ByAge[5] = { 0, .3f, .8f, 1, .6f }; return ByAge[size_t(p.stage)] * std::max(.4f, p.body.strength); }
bool held(const Town& t, int tile) { return tile >= 0 && size_t(tile) < t.about.size() && t.about[size_t(tile)] > 0; }
int doing(const Town& t, Do what, int place, int who)
{
	return int(std::count_if(t.people.begin(), t.people.end(), [&](const Person& p)
	{
		const Task& k = p.task;
		return k.what != Do::None && (what == Do::None ? k.what != Do::Carry : k.what == what) && (place < 0 || k.place == place) && (who < 0 || k.who == who);
	}));
}

// ---- the board: what lies where, what is wanted, what is on its way. Made anew in each step in which somebody looks for something to do, so that nothing in it can go stale.

namespace
{
struct Open { int place; int good; float n; int urgency; Spot at; int piece; int from; float least, sooner; };       // from: Town::piles, the nearest heap that has some; -1 none, -2 not looked for yet
struct Site { int place; int urgency; int most; Do what = Do::Build; Spot at{}; int pile = -1, good = -1, crew = 0; };      // most: hands that find something to do there now; without a place it is a heap of logs in the open
struct Store { int place; size_t at; Spot m; };                                              // at: its number in the board
struct Board
{
	size_t goods = 0;
	std::vector<float> stock, coming, wants;       // place x good, places in the order of Town::buildings and then Town::yards
	std::vector<float> full;                       // by place: all that lies there or comes
	std::vector<float> free;                       // by heap: what nobody has been promised and its place does not need
	std::vector<std::vector<int>> of;              // by good: Town::piles that have something free
	std::vector<std::vector<int>> loose;           // by good: those of them that do not lie well where they are
	std::vector<float> room;                       // store x good: roomOf, -1 not asked for yet
	std::vector<Open> open;
	std::vector<Site> sites;
	std::vector<Store> stores;                     // places that take what lies about
	std::vector<Want> asked;
	int splitting = 0, tidying = 0;                // people at the logs, and those who bring under a roof what nobody waits for
};
}
static int placeAt(const Town& t, int place)
{
	if (const Building* b = t.building(place)) return int(b - t.buildings.data());
	if (const Yard* y = t.yard(place)) return int(t.buildings.size() + size_t(y - t.yards.data()));
	return -1;
}
/** What a tree goes through on its way to the fire. */
struct Timber
{
	int logs, wood, planks, sledge;
	explicit Timber(const Town& t) : logs(t.defs->good("tomruk")), wood(t.defs->good("odun")), planks(t.defs->good("tahta")), sledge(t.defs->good("kizak")) {}
};
constexpr float OnSledge = 3, PlanksASledge = 1;
/** Where the saw stands: a yard that keeps logs. */
static bool sawsAt(const Town& t, const Building& b, int logs) { const std::vector<int>& s = t.def(b).stores; return b.done && std::find(s.begin(), s.end(), logs) != s.end(); }
/** From autumn on one sledge for eight people. */
static float sledgesLacking(const Town& t, const Timber& w)
{
	return w.sledge < 0 || t.season() < 2 ? 0 : std::max(0.f, std::ceil(float(t.people.size()) / 8) - t.store[size_t(w.sledge)]);
}
/** Work in the open, around the building and not in it. */
static bool beforeIt(const Task& k) { return k.what == Do::Build || k.what == Do::Repair || k.what == Do::Split || (k.what == Do::Work && k.good >= 0); }
constexpr float Crumb = .05f;              // so much may lack: nobody walks for it, and it must not hold up a house
static float ready(const BuildingDef& d, auto lain)
{
	float r = 1;
	for (const Amount& a : d.cost) if (a.n > 0) r = std::min(r, (lain(a.good) + Crumb) / a.n);
	return r;
}
static void ask(Town& t, Board& b, const Building& h, size_t at)
{
	const BuildingDef& d = t.def(h);
	b.asked.clear();
	size_t own = 99;                                                           // from there on it is for the fire and the jars: brought when it is worth a walk
	if (!h.done)
	{
		if (h.built >= 1) return;                                          // finished; what it was made of is no longer needed
		for (const Amount& a : d.cost) b.asked.push_back({ a.good, a.n, h.urgency });
		const bool on = h.built < ready(d, [&](int good) { return b.stock[at * b.goods + size_t(good)]; });
		b.sites.push_back({ h.id, h.urgency, on ? std::max(2, d.w * d.d / 3) : 0, Do::Build, middle(t, h) });
	}
	else
	{
		if (h.hands > 0 && h.pattern < 0 && h.recipe >= 0 && h.recipe < int(d.recipes.size())) for (const Amount& a : d.recipes[size_t(h.recipe)].in) b.asked.push_back({ a.good, a.n * float(std::max(2, h.hands)), h.urgency });
		else if (h.hands > 0 && h.pattern >= 0) for (const Amount& a : batchOf(t, h).in) b.asked.push_back({ a.good, a.n, h.urgency });
		if (h.wear > .25f) b.sites.push_back({ h.id, h.wear > .6f ? 2 : h.urgency, 1, Do::Repair, middle(t, h) });
		own = b.asked.size();
		elementsWant(t, h, b.asked);
		livesWant(t, h, b.asked);
	}
	for (const Want& w : b.asked)
		if (w.good >= 0 && w.n > 0) b.wants[at * b.goods + size_t(w.good)] += w.n;
	for (const Want& w : b.asked)
	{
		if (w.good < 0) continue;
		const size_t k = at * b.goods + size_t(w.good);
		const float least = size_t(&w - b.asked.data()) >= own ? std::min(.8f, w.n * (w.urgency < 2 ? .5f : .25f)) : Crumb;
		if (const float n = b.wants[k] - b.stock[k] - b.coming[k]; n >= least) b.open.push_back({ h.id, w.good, n, w.urgency, {}, 0, -2, least, h.done ? 0 : 25 * h.built });      // what is nearly finished goes first
	}
}
/** Two people and a saw where one stands, for the logs that were carried there. All others may always be split with an axe where the tree fell: if they had to wait for somebody to carry them, they would lie, and felling would wait with them (choose). */
static void timber(Town& t, Board& b)
{
	const Timber w(t);
	if (w.logs < 0 || w.wood < 0) return;
	const float had = t.store[size_t(w.wood)], many = float(t.people.size());
	const int urgency = had < many * .5f ? 2 : had < many ? 1 : 0;             // 0: for the woodcutters, for one in ten, and for whoever finds nothing else
	const float sledges = sledgesLacking(t, w);
	for (size_t i = 0; i < t.buildings.size(); ++i)
	{
		const Building& h = t.buildings[i];
		if (!sawsAt(t, h, w.logs)) continue;
		if (b.stock[i * b.goods + size_t(w.logs)] > Crumb) b.sites.push_back({ h.id, sledges * PlanksASledge > t.store[size_t(w.planks)] ? std::max(1, urgency) : urgency, 2, Do::Split, middle(t, h) });
		if (sledges > 0 && b.stock[i * b.goods + size_t(w.planks)] >= PlanksASledge) b.sites.push_back({ h.id, 1, 1, Do::Work, middle(t, h), -1, w.sledge });
	}
	for (int i : b.of[size_t(w.logs)]) if (const Pile& p = t.piles[size_t(i)]; !t.building(p.building)) b.sites.push_back({ -1, urgency, 1, Do::Split, { p.x, p.y }, p.id });
}
static void fill(Town& t, Board& b)
{
	const size_t places = t.buildings.size() + t.yards.size();
	b.goods = t.defs->goods.size();
	for (std::vector<float>* v : { &b.stock, &b.coming, &b.wants }) v->assign(places * b.goods, 0);
	b.full.assign(places, 0); b.free.resize(t.piles.size());
	for (auto* of : { &b.of, &b.loose }) { of->resize(b.goods); for (std::vector<int>& v : *of) v.clear(); }
	b.open.clear(); b.sites.clear(); b.stores.clear();
	for (size_t i = 0; i < t.piles.size(); ++i)
	{
		const Pile& p = t.piles[i];
		const int at = placeOf(p) >= 0 ? placeAt(t, placeOf(p)) : -1;
		b.free[i] = at >= 0 && size_t(at) < t.buildings.size() && !t.buildings[size_t(at)].done ? 0 : p.n;
		if (at >= 0) b.stock[size_t(at) * b.goods + size_t(p.good)] += p.n, b.full[size_t(at)] += p.n;
	}
	t.about.assign(size_t(MapSize) * MapSize, 0);
	for (const Person& p : t.people)
	{
		const Task& k = p.task;
		if (k.what == Do::None) continue;
		if (k.tile >= 0) ++t.about[size_t(k.tile)];
		if (const Pile* q = k.pile >= 0 ? pile(t, k.pile) : nullptr) b.free[size_t(q - t.piles.data())] -= k.n;
		if (const int at = k.what == Do::Carry ? placeAt(t, k.place) : -1; at >= 0) b.coming[size_t(at) * b.goods + size_t(k.good)] += k.n, b.full[size_t(at)] += k.n;
	}
	for (size_t i = 0; i < t.buildings.size(); ++i)
	{
		const Building& h = t.buildings[i];
		ask(t, b, h, i);
		if (h.done && t.def(h).kind == "ambar" && t.def(h).room > 0 && !isCistern(t, t.def(h))) b.stores.push_back({ h.id, i, middle(t, h) });
	}
	for (size_t i = 0; i < t.yards.size(); ++i) if (const Yard& y = t.yards[i]; y.kind == YardKind::Store) b.stores.push_back({ y.id, t.buildings.size() + i, middleOf(t, y.id) });
	b.room.assign(b.stores.size() * b.goods, -1);
	// What a place wants for itself is not for others.
	std::vector<float>& keep = b.wants;
	for (size_t i = 0; i < t.piles.size(); ++i)
	{
		const Pile& p = t.piles[i];
		if (const int at = placeOf(p) >= 0 ? placeAt(t, placeOf(p)) : -1; at >= 0)
			if (float& k = keep[size_t(at) * b.goods + size_t(p.good)]; k > 0) { const float n = std::min(k, b.free[i]); k -= n; b.free[i] -= n; }
		if (b.free[i] <= .04f) continue;
		b.of[size_t(p.good)].push_back(int(i));
		const Building* h = t.building(p.building);
		const Yard* y = t.yard(p.yard);
		if (!(h && h->done && (t.def(*h).kind == "ambar" || b.free[i] < 1)) && !(y && y->kind != YardKind::Field)) b.loose[size_t(p.good)].push_back(int(i));
	}
	timber(t, b);
	b.splitting = doing(t, Do::Split, -1);
	b.tidying = int(std::count_if(t.people.begin(), t.people.end(), [](const Person& p) { return p.task.what == Do::Carry && p.task.urgency == 0; }));
	for (Site& s : b.sites) s.crew = s.place >= 0 ? doing(t, s.what, s.place) : int(held(t, tileOf(s.at)));
}

// ---- tasks

/** A place to stand beside a building where nobody has something to do yet. */
static Spot besideFree(const Town& t, const Building& b, int first)
{
	Spot best = peopleBeside(t, b, first);
	for (int k = 0; k < 2 * (t.def(b).w + t.def(b).d); ++k)
		if (const Spot s = peopleBeside(t, b, first + k); !held(t, tileOf(s))) return s;
	return best;
}
/** Where a load is put down in a yard: on its like, else on the first tile with room. */
static int heapTile(const Town& t, const Yard& y, int good, float n)
{
	std::vector<std::pair<int, float>> on;
	for (const Pile& p : t.piles) if (p.yard == y.id) on.push_back({ tileOf({ p.x, p.y }), p.good == good ? p.n : -p.n });
	auto lain = [&](int tile, bool& like) { float s = 0; for (const auto& [at, m] : on) if (at == tile) s += std::fabs(m), like |= m > 0; return s; };
	int first = -1;
	for (int i : y.tiles)
	{
		bool like = false;
		if (lain(i, like) + n > TileRoom) continue;
		if (like) return i;
		if (first < 0) first = i;
	}
	return first >= 0 ? first : y.tiles.empty() ? -1 : y.tiles[0];
}
/** A sledge that nobody draws at the moment, and snow or a path nearly all the way. Lent like the tools: shortcut: nobody fetches it from its yard first, until sledges are seen standing about. */
static bool sledgeFor(const Town& t, Spot a, Spot b)
{
	const int sledge = t.defs->good("kizak");
	if (sledge < 0 || t.store[size_t(sledge)] < .9f || t.store[size_t(sledge)] - float(std::count_if(t.people.begin(), t.people.end(), [](const Person& p) { return p.sledge; })) < .9f) return false;
	const int n = 2 + int(between(a, b));
	int bare = 0;
	for (int i = 0; i <= n; ++i) { const float s = float(i) / float(n); const size_t k = size_t(tileOf({ a.x + (b.x - a.x) * s, a.y + (b.y - a.y) * s })); bare += !t.path[k] && t.taken[k] < 0 && t.fields.snow[k] < .05f; }
	return bare * 5 <= n;
}
bool give(Town& t, Person& p, Task k)
{
	drop(t, p);
	if (k.what == Do::None) return false;
	const Building* b = t.building(k.place);
	const Yard* y = t.yard(k.place);
	if (k.place >= 0 && !b && !y) return false;
	const bool shut = t.walk.shut(spot(p));                                // nobody dies between two walls: they climb over
	if (k.pile >= 0)
	{
		const Pile* q = pile(t, k.pile);
		if (!q) return false;
		k.good = q->good; k.n = std::min(k.n, q->n - promised(t, k.pile));
		if (std::min(k.n, bears(p)) < .001f) return false;                                     // half a bowl for a child is a fiftieth of a load
		if (!shut && t.walk.piece(reachOf(t, *q)) != t.walk.piece(spot(p))) return false;
	}
	if (y && k.tile < 0 && k.what == Do::Carry) k.tile = heapTile(t, *y, k.good, k.n);
	if (k.x < 0)
	{
		Spot s = spot(p);
		if (k.tile >= 0)
		{
			s = tileSpot(k.tile);
			if (const float d = between(s, spot(p)); (k.what == Do::Fell || k.what == Do::Split) && d > 1) s = { s.x + (p.x - s.x) / d * .9f, s.y + (p.y - s.y) / d * .9f };      // before the trunk, not in it
			s = t.walk.ground(s);                                          // a boulder in a field is cleared from beside it
		}
		else if (b && k.what == Do::Sleep && t.def(*b).id == "ocak") s = peopleRound(t, p, *b);      // it has no inside: at its door all would lie on one spot
		else if (b) s = beforeIt(k) || t.def(*b).outside ? besideFree(t, *b, p.id * 7) : peopleDoor(t, *b);
		k.x = s.x; k.y = s.y;
	}
	if (!shut && t.walk.piece({ k.x, k.y }) != t.walk.piece(spot(p))) return false;
	if (beforeIt(k) && k.tile < 0) k.tile = tileOf({ k.x, k.y });
	const Pile* from = pile(t, k.pile);
	p.sledge = k.what == Do::Carry && k.n > bears(p) + .01f && sledgeFor(t, from ? reachOf(t, *from) : spot(p), { k.x, k.y });
	if (from && !p.sledge) k.n = std::min(k.n, bears(p));
	k.there = false;
	if (k.tile >= 0 && size_t(k.tile) < t.about.size()) ++t.about[size_t(k.tile)];
	p.task = k; p.inside = false; p.way.clear(); p.step = 0;
	return true;
}
void drop(Town& t, Person& p)
{
	if (p.load.n > 0) put(t, p.load.good, p.load.n, spot(p), -1, p.load.fresh, p.load.wet);
	p.load = {}; p.task = {}; p.sledge = false; p.carries = -1; p.way.clear(); p.step = 0; p.speed = 0; p.until = t.day;
}

// ---- what to do now

static float effort(const BuildingDef& d) { return 1.2f * float(d.w * d.d); }                // hours for one grown person
static Skill craftOf(const BuildingDef& d) { return d.id == "kor_firin" ? Skill::Oven : d.hearth ? Skill::Fire : Skill::Craft; }
/** Tools are lent, never given: everybody has as much of them as there are for all. */
static float toolsOf(const Town& t)
{
	const int tools = t.defs->good("alet");
	const auto grown = std::count_if(t.people.begin(), t.people.end(), [](const Person& p) { return p.stage != Stage::New && p.stage != Stage::Child; });
	return tools < 0 || !grown ? 1 : 1 + .5f * std::min(1.f, t.store[size_t(tools)] / float(grown));
}
/** What one hour of this person is worth. */
static float worth(const Person& p, Skill s, float tools)
{
	return std::max(.1f, handsOf(p, s)) * (s == Skill::Field || s == Skill::Wood || s == Skill::Build || s == Skill::Craft ? tools : 1);
}
float usesAnHour(const Town& t, const Building& b, int good)
{
	const BuildingDef& d = t.def(b);
	if (!b.done || b.hands <= 0 || b.recipe < 0 || b.recipe >= int(d.recipes.size())) return 0;
	const Recipe& r = d.recipes[size_t(b.recipe)];
	float n = 0, hands = 0;
	int there = 0;
	for (const Amount& a : r.in) if (a.good == good) n += a.n;
	if (n <= 0) return 0;
	for (int i : b.people) if (const Person* p = t.person(i); p && p->job == b.id) hands += worth(*p, craftOf(d), toolsOf(t)), ++there;
	return n / std::max(.1f, r.hours) * (hands + float(std::max(0, b.hands - there)));
}
/** What a workshop can do at this moment, for one who belongs there. */
static Task shopTask(Town& t, Board& b, const Building& h)
{
	const BuildingDef& d = t.def(h);
	Task k;
	const Batch a = batchOf(t, h);
	if (a.in.empty()) return k;                                            // in this game nothing comes from nothing
	const size_t at = size_t(&h - t.buildings.data()) * b.goods;
	float made = 0;
	for (const Amount& o : a.out) made += b.stock[at + size_t(o.good)];
	if (!h.busy && (made >= float(std::max(d.room, 4)) * .5f || std::any_of(a.in.begin(), a.in.end(), [&](const Amount& i) { return b.stock[at + size_t(i.good)] < i.n - Crumb; }))) return k;
	k.what = d.id == "kor_firin" ? Do::Bake : Do::Work; k.place = h.id; k.hours = std::min(1.f, a.hours); k.urgency = h.urgency; k.skill = craftOf(d);
	return k;
}
/** What a store still takes of a good, with all that is on its way. */
static float roomIn(const Town& t, Board& b, size_t store, int good)
{
	float& r = b.room[store * b.goods + size_t(good)];
	if (r < 0) r = roomOf(t, b.stores[store].place, good);
	return r - b.full[b.stores[store].at];
}
static Task taskAt(const Town& t, const Site& s)
{
	return { .what = s.what, .place = s.place, .tile = t.building(s.place) ? -1 : tileOf(s.at), .good = s.good, .urgency = s.urgency, .hours = s.what == Do::Work ? 3.f : 1.f, .skill = s.what == Do::Split ? Skill::Wood : s.what == Do::Work ? Skill::Craft : Skill::Build };
}
constexpr float Weight[3] = { 8, 40, 110 };
/** Takes it, and the board knows it at once, for whoever comes next in this step. */
static bool start(Town& t, Person& p, Board& b, const Task& task)
{
	if (task.what == Do::None || !give(t, p, task)) return false;
	const Task& k = p.task;
	b.splitting += k.what == Do::Split; b.tidying += k.what == Do::Carry && k.urgency == 0;
	if (k.what != Do::Carry) { for (Site& s : b.sites) if (s.place == k.place && s.what == k.what && (s.place >= 0 || tileOf(s.at) == k.tile)) ++s.crew; return true; }
	if (const Pile* q = pile(t, k.pile)) b.free[size_t(q - t.piles.data())] -= k.n;
	if (k.place >= 0) b.full[size_t(placeAt(t, k.place))] += k.n;
	for (Open& o : b.open) if (o.place == k.place && o.good == k.good) o.n -= k.n;
	return true;
}
/** The ground one works on there; beside the logs when a tree has grown up again over them. */
static int pieceOf(const Town& t, const Site& s) { const Building* h = t.building(s.place); return t.walk.piece(h ? peopleDoor(t, *h) : t.walk.ground(s.at)); }
/** The nearest logs that wait for an axe or a saw. */
static bool splitSome(Town& t, Person& p, Board& b)
{
	Site* best = nullptr;
	float near = 60;
	for (Site& s : b.sites)
		if (s.what == Do::Split && s.crew < s.most && p.stage != Stage::Child) if (const float d = between(spot(p), s.at); d < near && pieceOf(t, s) == t.walk.piece(spot(p))) near = d, best = &s;
	return best && start(t, p, b, taskAt(t, *best));
}
constexpr int AtSites = -2;
/** The best thing to bring or build that somebody waits for. `only`: for this place, or AtSites: for houses that are being built. */
static bool lendAHand(Town& t, Person& p, Board& b, int only)
{
	const float most = bears(p);
	const Spot me = spot(p);
	const int mine = t.walk.piece(me);
	Task best;
	float value = -45;                                                     // nobody runs across the valley for nothing much
	if (most <= 0) return false;
	auto other = [&](int place) { const Building* h = only == AtSites ? t.building(place) : nullptr; return only == AtSites ? !h || h->done : only >= 0 && place != only; };
	for (Open& o : b.open)
	{
		if (other(o.place) || o.n < o.least) continue;
		if (o.from == -2)
		{
			const Building* h = t.building(o.place);
			o.at = h ? peopleDoor(t, *h) : middleOf(t, o.place); o.piece = t.walk.piece(o.at);
		}
		if (o.from == -2 || (o.from >= 0 && b.free[size_t(o.from)] <= .04f))
		{
			o.from = -1;
			float near = 1e9f;
			for (int i : b.of[size_t(o.good)])
			{
				const Pile& q = t.piles[size_t(i)];
				if (b.free[size_t(i)] <= .04f || placeOf(q) == o.place) continue;
				if (const float d = between({ q.x, q.y }, o.at) - std::min(b.free[size_t(i)], 1.f) * 4; d < near && t.walk.piece(reachOf(t, q)) == o.piece) near = d, o.from = i;
			}
		}
		if (o.from < 0 || o.piece != mine) continue;
		const Pile& q = t.piles[size_t(o.from)];
		const float n = std::min({ most, o.n, b.free[size_t(o.from)] });
		const float v = Weight[std::clamp(o.urgency, 0, 2)] + o.sooner + 15 * n / most - .8f * (between(me, { q.x, q.y }) + between({ q.x, q.y }, o.at));
		if (v > value) value = v, best = { .what = Do::Carry, .place = o.place, .pile = q.id, .good = o.good, .n = std::min({ most * OnSledge, o.n, b.free[size_t(o.from)] }), .urgency = o.urgency };
	}
	for (Site& s : b.sites)
	{
		if (other(s.place) || s.crew >= s.most || p.stage == Stage::Child || (s.what == Do::Split && s.urgency == 0 && b.splitting >= int(t.people.size()) / 10)) continue;
		if (const float v = Weight[std::clamp(s.urgency, 0, 2)] + 10 - 1.2f * between(me, s.at); v > value && pieceOf(t, s) == mine)
			value = v, best = taskAt(t, s);
	}
	return start(t, p, b, best);
}
constexpr float Beside = 14;                // steps: wood that lies so near the Common Hearth is at hand in the frost
static Spot hearthOf(const Town& t) { return { float(t.land.hearthX) + 2.5f, float(t.land.hearthY) + 2.5f }; }
/** What lies about goes under the nearest roof that takes it. */
static bool tidy(Town& t, Person& p, Board& b)
{
	const float most = bears(p);
	const Spot me = spot(p);
	Task best;
	float value = -45;
	if (most > 0 && !b.stores.empty())
		for (size_t g = 0; g < b.goods; ++g)
		{
			if (b.loose[g].empty()) continue;
			thread_local std::vector<const Store*> takes;
			takes.clear();
			for (size_t k = 0; k < b.stores.size(); ++k) if (roomIn(t, b, k, int(g)) > .1f) takes.push_back(&b.stores[k]);
			if (takes.empty()) continue;
			for (int i : b.loose[g])
			{
				const Pile& q = t.piles[size_t(i)];
				const float n = std::min(most, b.free[size_t(i)]);
				float v = Weight[0] + (t.defs->goods[g].keeps > 0 ? 24.f : 12.f) * n / most - .8f * between(me, { q.x, q.y });
				if (v <= value || n <= .04f) continue;
				const Store* to = nullptr;
				float near = 1e9f;
				for (const Store* s : takes) if (const float away = between({ q.x, q.y }, s->m); away < near) near = away, to = s;
				if (int(g) == t.defs->good("odun") && between({ q.x, q.y }, hearthOf(t)) <= Beside && between(to->m, hearthOf(t)) > Beside) continue;      // firewood at the hearth stays there
				if ((v -= .4f * near) <= value) continue;
				value = v; best = { .what = Do::Carry, .place = to->place, .pile = q.id, .good = int(g), .n = std::min({ most * OnSledge, b.free[size_t(i)], roomIn(t, b, size_t(to - b.stores.data()), int(g)) }), .urgency = 0 };
			}
		}
	return start(t, p, b, best);
}
/** Nobody comes home from the woods with empty hands: whoever stands by firewood far out and goes to the Common Hearth to eat, drink or sleep takes a load along, until as much lies there as all the fires eat in five days of frost. That costs little more than the way they go in any case. */
static bool homeward(Town& t, Person& p, Board& b, const Task& own)
{
	const Spot hearth = hearthOf(t), me = spot(p);
	const int wood = t.defs->good("odun");
	if ((own.what != Do::Eat && own.what != Do::Drink && own.what != Do::Sleep) || p.body.warm < .3f || wood < 0 || between(me, hearth) <= 2 * Beside) return false;
	const Pile* meal = pile(t, own.pile);
	const Building* h = t.building(own.place);
	if (between(meal ? Spot{ meal->x, meal->y } : h ? middle(t, *h) : Spot{ own.x, own.y }, hearth) > 2 * Beside) return false;
	const Pile* from = nullptr;
	float near = 8, lacks = 0;
	for (int i : b.loose[size_t(wood)]) if (const Pile& q = t.piles[size_t(i)]; b.free[size_t(i)] > .2f) if (const float d = between(me, { q.x, q.y }); d < near) near = d, from = &q;
	if (!from) return false;
	for (const Building& f : t.buildings) lacks += 5 * eatsADay(t, f, .7f, true);
	for (const Pile& q : t.piles) if (const Building* f = t.building(q.building); q.good == wood && between({ q.x, q.y }, hearth) <= Beside && (!f || f->done)) lacks -= q.n;      // what lies in a building site is not for the fire
	for (const Person& q : t.people) if (q.task.what == Do::Carry && q.task.good == wood && between({ q.task.x, q.task.y }, hearth) <= Beside) lacks -= q.task.n;
	if (lacks < .5f) return false;
	Task k{ .what = Do::Carry, .pile = from->id, .good = wood, .n = bears(p), .urgency = 0 };
	float best = Beside;
	for (size_t i = 0; i < b.stores.size(); ++i) if (const float d = between(b.stores[i].m, hearth); d <= best && roomIn(t, b, i, wood) >= k.n) best = d, k.place = b.stores[i].place;
	if (k.place < 0) { const Spot s = t.walk.ground({ hearth.x - 2 + float(wood * 7 % 5), hearth.y + 4 + float(wood * 3 % 4) }); k.x = s.x; k.y = s.y; }      // where putAway lays it
	return start(t, p, b, k);
}
/** Water for the field they belong to goes there. */
static bool pours(Town& t, Person& p)
{
	const Load l = p.load;
	const Task k = pourTask(t, p);
	if (k.what == Do::None) return false;
	p.load = {};                                                           // give() lays down what is on the back
	const bool goes = give(t, p, k);
	p.load = l;
	return goes;
}
/** Loads on the back and nothing to do with them: to where they are wanted or kept, else down. */
static bool putAway(Town& t, Person& p, Board& b)
{
	const Load l = p.load;
	int to = -1;
	float near = 60;
	if (const Building* h = t.building(p.job); h && usesAnHour(t, *h, l.good) > 0 && between(spot(p), middle(t, *h)) < near) to = h->id;      // it is what they went out for
	else for (size_t k = 0; k < b.stores.size(); ++k) if (const float d = between(spot(p), b.stores[k].m); d < near && roomIn(t, b, k, l.good) >= l.n) near = d, to = b.stores[k].place;
	Task k{ .what = Do::Carry, .place = to, .good = l.good, .n = l.n };
	if (to < 0)
	{
		// No roof takes it: to its like by the hearth, so that it does not lie about in the woods.
		const Spot home{ float(t.land.hearthX) + .5f + float(l.good * 7 % 5), float(t.land.hearthY) + 6.5f + float(l.good * 3 % 4) };
		if (between(spot(p), home) < 12) return false;
		const Pile* like = nullptr;
		for (const Pile& q : t.piles) if (q.good == l.good && placeOf(q) < 0 && between({ q.x, q.y }, home) < 8) like = &q;
		const Spot s = t.walk.ground(like ? Spot{ like->x, like->y } : home);
		k.x = s.x; k.y = s.y;
	}
	p.load = {};
	if (!give(t, p, k)) { p.load = l; return false; }
	p.load = l;
	if (to >= 0) b.full[size_t(placeAt(t, to))] += l.n;
	return true;
}
static void choose(Town& t, Person& p, Board& b)
{
	if (p.load.n > 0) { if (pours(t, p) || putAway(t, p, b)) return; drop(t, p); fill(t, b); }      // a new heap: the board does not know it yet
	else drop(t, p);
	auto takes = [&](const Task& k)
	{
		if (k.what == Do::None || !give(t, p, k)) return false;
		if (const Pile* q = pile(t, p.task.pile)) b.free[size_t(q - t.piles.data())] -= p.task.n;
		return true;
	};
	const bool up = p.body.strength > 0 && p.stage != Stage::New;           // whoever lies down eats, drinks and sleeps, no more
	const bool called = up && t.ringing.what != Do::None && t.day < t.ringing.until && between(spot(p), { t.ringing.x, t.ringing.y }) < Hearing;
	if (called)
	{
		// To one building when the bell calls to build or carry, else to fire and water.
		if (t.ringing.what == Do::Build || t.ringing.what == Do::Carry)
		{
			int to = -1;
			float near = Hearing;
			for (const Site& s : b.sites) if (const float d = between(s.at, { t.ringing.x, t.ringing.y }); s.place >= 0 && d < near) near = d, to = s.place;
			if (to >= 0 && lendAHand(t, p, b, to)) return;
		}
		else if (takes(elementsTask(t, p))) return;
	}
	const Task fire = up ? elementsTask(t, p) : Task{};
	// Whoever is parched or has not eaten for a day drinks and eats before lighting a fire, unless it is loose. That takes minutes; looking for food takes hours and comes after it: else nobody in a hungry town lights the hearth by day.
	const Task own = livesTask(t, p);
	// And whoever has packed leaves the fire to those who stay: the boat waits until all of them are there.
	const bool first = own.what == Do::Leave || (own.what == Do::Drink && p.body.watered < .1f) || (own.what == Do::Eat && t.day - p.body.ate >= 1);
	if ((fire.urgency >= 2 && (!first || fire.what == Do::Quench) && takes(fire)) || (up && !first && homeward(t, p, b, own)) || takes(own)) return;
	if (up && takes(customsTask(t, p))) return;
	if (takes(fire)) return;
	if (up && workTime(t, p))
	{
		if (const Yard* y = t.yard(p.job))
		{
			// Woodcutters split what they have felled, and let the next tree stand as long as too much lies about.
			const int logs = t.defs->good("tomruk");
			const bool wood = y->kind == YardKind::Wood && logs >= 0;
			if ((wood && splitSome(t, p, b)) || ((!wood || t.store[size_t(logs)] < 4 * float(std::max(1, y->hands))) && takes(yardsTask(t, *y, p)))) return;
		}
		else if (const Building* h = t.building(p.job)) if (h->done && (takes(shopTask(t, b, *h)) || takes(netsTask(t, p)) || lendAHand(t, p, b, h->id))) return;      // they fetch only when nobody has brought enough
		// Every fourth one tidies up; nobody else does as long as there is something to be found out there.
		const Task find = gatherTask(t, p);                                    // 2: the store is nearly empty
		if (find.urgency >= 2 && portions(t, find.good) > 0 && sitesFirst(t) && lendAHand(t, p, b, AtSites)) return;
		if ((find.urgency >= 2 && takes(find)) || lendAHand(t, p, b, -1) || (b.tidying < int(t.people.size() + 3) / 4 && tidy(t, p, b)) || takes(find) || splitSome(t, p, b) || tidy(t, p, b)) return;
	}
	if (takes(livesIdle(t, p))) return;
	p.until = t.day + t.dice.between(.15f, .4f) / 24;                      // nothing: a breath, then a look around
	p.inside = false;
}

// ---- on the way and there

/** What the views have always read. */
static void show(Person& p)
{
	const Do w = p.task.what;
	p.carries = p.load.n > 0 ? p.load.good : -1;
	if (!p.task.there) { p.doing = p.carries >= 0 ? Doing::Tasiyor : w == Do::None ? Doing::Geziyor : Doing::Yolda; return; }
	p.doing = w == Do::Sleep ? Doing::Uyuyor : w == Do::Talk ? Doing::Sohbette : w == Do::Eat || w == Do::Drink || w == Do::WarmUp || w == Do::Mourn ? Doing::Oturuyor : w == Do::Play || w == Do::None ? Doing::Geziyor : w == Do::Call ? Doing::Cagiriyor : Doing::Isinde;
}
static void finish(Town& t, Person& p);
/** The fires have come to the wood of a house that is still being built. Told once in such a time of need: a cause is kept for two days, and each load renews it. */
static void burnsBeams(Town& t, int site)
{
	const bool told = std::any_of(t.causes.begin(), t.causes.end(), [](const Cause& c) { return c.key == "beams"; });
	const int c = because(t, { .key = "beams", .building = site, .because = elementsShort(t) });
	if (told) return;
	std::string text;
	for (const Part& s : chainOf(t, c)) text += (text.empty() ? "" : " ") + s.text;
	tell(t, Notice::Say, "The last wood", text, site);
}
/** The end of the way: at the heap, or where the work is. */
static void arrived(Town& t, Person& p)
{
	Task& k = p.task;
	if (k.pile >= 0)
	{
		const int from = k.pile;
		const Building* site = t.building(pile(t, from) ? pile(t, from)->building : -1);
		k.pile = -1;                                                       // redeemed: from here on it is no promise any more
		const Spot was = pile(t, from) ? Spot{ pile(t, from)->x, pile(t, from)->y } : spot(p);
		p.load = take(t, from, k.n);
		if (t.defs->goods[size_t(std::max(0, p.load.good))].burns > 0) p.load.far = farOut(t, was);
		if (site && !site->done && p.load.n > 0 && (k.what == Do::Light || k.what == Do::Feed)) burnsBeams(t, site->id);
		k.good = p.load.good; k.n = p.load.n;
		if (p.load.n <= 0) { drop(t, p); return; }
		show(p);
		return;                                                            // and on to where it is needed
	}
	k.there = true; p.speed = 0;
	const Building* b = t.building(k.place);
	p.inside = b && !beforeIt(k) && k.what != Do::Carry && !t.def(*b).outside && t.def(*b).id != "ocak";
	Spot m = b ? middle(t, *b) : tileSpot(k.tile >= 0 ? k.tile : tileOf(spot(p)));
	if (float least = 4; !b && (k.what == Do::Fish || k.what == Do::Draw))              // they stand on the bank and look at the water
		for (int y = int(p.y) - 2; y <= int(p.y) + 2; ++y) for (int x = int(p.x) - 2; x <= int(p.x) + 2; ++x)
			if (const Spot w{ float(x) + .5f, float(y) + .5f }; Land::inside(x, y) && t.land.wet(x, y) && between(w, spot(p)) < least) least = between(w, spot(p)), m = w;
	if (between(m, spot(p)) > .3f) p.face = std::atan2(m.y - p.y, m.x - p.x) * 57.29578f; else p.face = p.dir;
	show(p);
	if (k.hours <= 0) finish(t, p);
}
static void raise(Town& t, Building& h, float hours)
{
	const BuildingDef& d = t.def(h);
	h.built = std::max(h.built, std::min(h.built + hours / effort(d), ready(d, [&](int good) { return lies(t, h.id, good); })));
	if (h.built < .999f) return;
	h.built = 1;
	h.urgency = 1;                                                             // it was said of the building, not of the work in it
	for (const Amount& a : d.cost) for (float left = a.n; left > .001f;)
	{
		const auto q = std::find_if(t.piles.begin(), t.piles.end(), [&](const Pile& x) { return x.building == h.id && x.good == a.good; });
		if (q == t.piles.end()) break;
		left -= take(t, q->id, left).n;
	}
}
static void shop(Town& t, Building& h)
{
	const Batch a = batchOf(t, h);
	if (!h.busy)
	{
		if (std::any_of(a.in.begin(), a.in.end(), [&](const Amount& i) { return lies(t, h.id, i.good) < i.n - Crumb; })) return;
		for (const Amount& i : a.in) for (float left = i.n; left > .001f;)
		{
			const auto q = std::find_if(t.piles.begin(), t.piles.end(), [&](const Pile& x) { return x.building == h.id && x.good == i.good; });
			if (q == t.piles.end()) break;
			left -= take(t, q->id, left).n;
		}
		h.busy = true;
	}
	h.work += std::min(1.f, a.hours) / std::max(.1f, a.hours);             // one task, as shopTask gives it
	if (h.work < .999f) return;
	h.work = 0; h.busy = false;
	for (const Amount& o : a.out) put(t, o.good, o.n, middle(t, h), h.id);
	if (a.item) a.item->stock += 2;
}
/** An hour with the saw, or with the axe beside a felled tree: firewood, and planks as long as a sledge waits for them. Alone at the saw one gets a third as far. */
static void split(Town& t, const Task& k)
{
	const Timber w(t);
	const Building* yard = t.building(k.place);
	const bool two = yard && std::any_of(t.people.begin(), t.people.end(), [&](const Person& q) { return q.task.what == Do::Split && q.task.there && q.task.place == k.place; });
	const bool flat = yard && sledgesLacking(t, w) * PlanksASledge > t.store[size_t(w.planks)];
	const Spot at = yard ? middle(t, *yard) : tileSpot(k.tile);
	for (float n = !yard ? 1.5f : two ? 3.f : 1.f; n > .01f;)
	{
		const auto q = std::find_if(t.piles.begin(), t.piles.end(), [&](const Pile& x) { return x.good == w.logs && (yard ? x.building == yard->id : x.building < 0 && between({ x.x, x.y }, at) < 1.5f) && x.n - promised(t, x.id) > .01f; });
		if (q == t.piles.end()) break;
		const Load l = take(t, q->id, std::min(n, q->n - promised(t, q->id)));
		n -= l.n;
		if (flat) put(t, w.planks, l.n * .6f, at, k.place, 1, l.wet);
		put(t, w.wood, l.n * (flat ? .4f : 1), at, k.place, 1, l.wet);
	}
}
static void makeSledge(Town& t, const Building& h, int sledge)
{
	const int planks = t.defs->good("tahta");
	if (lies(t, h.id, planks) < PlanksASledge) return;
	for (float left = PlanksASledge; left > .001f;)
	{
		const auto q = std::find_if(t.piles.begin(), t.piles.end(), [&](const Pile& x) { return x.building == h.id && x.good == planks; });
		if (q == t.piles.end()) break;
		left -= take(t, q->id, left).n;
	}
	put(t, sledge, 1, middle(t, h), h.id);
}
/** It is done: whoever knows what comes of it says so. The person may be gone afterwards. */
static void finish(Town& t, Person& p)
{
	const Task k = p.task;
	p.task = {}; p.until = t.day; p.speed = 0; p.sledge = false;
	Building* b = t.building(k.place);
	if (p.load.far > 0 && (!b || b->done)) countHauled(t, p.load, { k.x, k.y });      // what goes into a wall warms nobody
	switch (k.what)
	{
	case Do::Carry:
		put(t, p.load.good, p.load.n, { k.x, k.y }, b || t.yard(k.place) ? k.place : -1, p.load.fresh, p.load.wet);
		p.load = {}; p.carries = -1;
		break;
	case Do::Build: if (b && !b->done) raise(t, *b, 1); break;
	case Do::Repair: if (b) b->wear = std::max(0.f, b->wear - .1f); break;
	case Do::Work: case Do::Bake: if (b && b->done) { if (k.what == Do::Work && k.good >= 0) makeSledge(t, *b, k.good); else shop(t, *b); } break;
	case Do::Split: split(t, k); break;
	case Do::Till: case Do::Sow: case Do::Tend: case Do::Harvest: case Do::Fell: case Do::Gather: case Do::Fish: case Do::Draw: yardsDone(t, p, k); break;
	case Do::Light: case Do::Watch: case Do::Quench: case Do::Feed: case Do::Shovel: elementsDone(t, p, k); break;
	default: livesDone(t, p, k); break;
	}
}
static float speedOf(const Town& t, const Person& p)
{
	static constexpr float ByAge[5] = { .5f, 1.1f, 1, .95f, .75f };
	const size_t i = size_t(tileOf(spot(p)));
	const float ground = t.path[i] ? 1.25f : t.fields.damp[i] > .85f ? .75f : 1;
	return ByAge[size_t(p.stage)] * (.5f + .5f * p.body.strength) * ground * (1 - .5f * std::min(1.f, t.fields.snow[i] / .4f)) * (p.load.n > 0 ? .85f : 1);
}
static void setOut(Town& t, Person& p)
{
	const Task& k = p.task;
	const Pile* q = pile(t, k.pile);
	if (k.pile >= 0 && !q) { drop(t, p); return; }
	const Spot from = spot(p), to = q ? reachOf(t, *q) : Spot{ k.x, k.y }, aside{ float(p.id * 29 % 32) / 64 - .25f, float(p.id * 13 % 32) / 64 - .25f };
	p.inside = false;
	if (between(from, to) < .2f) { p.way = { to }; p.step = 0; show(p); return; }
	// Whoever goes to a place where many go, or comes from one, follows its map.
	const Building* goal = t.building(q ? q->building : k.tile < 0 ? k.place : -1);
	const int here = t.taken[size_t(tileOf(from))];
	const Building* start = nullptr;
	if (goal && common(t, *goal)) p.way = t.walk.along(t.walk.around(goal->id, peopleDoor(t, *goal)), false, from, to, aside);
	else
	{
		if (here < 0 && p.at >= 0 && (start = t.building(p.at)) && (!common(t, *start) || between(peopleDoor(t, *start), from) > 1.5f)) start = nullptr;
		p.way = start ? t.walk.along(t.walk.around(start->id, peopleDoor(t, *start)), true, from, to, aside) : t.walk.find(from, to, aside);
	}
	p.step = 0;
	p.at = goal ? goal->id : -1;
	show(p);
}
void workStep(Town& t, double days)
{
	const float s = float(days * 360), hours = float(days * 24);
	thread_local std::vector<int> waiting;
	waiting.clear();
	const float tools = toolsOf(t);
	for (Person& p : t.people)
	{
		if (!p.way.empty()) { p.speed = speedOf(t, p); if (peopleAlong(p, s)) waiting.push_back(p.id); continue; }
		if (p.task.what == Do::None) { if (t.day >= p.until || p.until - t.day > .5) waiting.push_back(p.id); continue; }
		if (!p.task.there) { waiting.push_back(p.id); continue; }
		if (!p.inside) peopleTurn(p, p.face, s);
		const float hands = p.task.skill == Skill::Count ? 1 : worth(p, p.task.skill, tools);
		if (p.task.skill != Skill::Count) learn(t, p, p.task.skill, hours);
		if ((p.task.hours -= hours * hands) <= 0) waiting.push_back(p.id);
	}
	if (waiting.empty()) return;
	// One after the other, beginning with whoever had to wait the last time, as long as there is time for it in this step.
	thread_local Board board;
	bool made = false;
	t.walk.left = 1200;
	const size_t n = waiting.size(), first = size_t(std::lower_bound(waiting.begin(), waiting.end(), t.nextUp) - waiting.begin());
	int chosen = 0;
	for (const int id : waiting)
	{
		Person* p = t.person(id);
		if (!p || p->task.what == Do::None) continue;
		if (p->task.there) finish(t, *p);
		else if (p->speed > 0) arrived(t, *p);
	}
	for (size_t k = 0; k < n; ++k)
	{
		const int id = waiting[(first + k) % n];
		if (t.walk.left <= 0 || chosen >= 8) { t.nextUp = id; return; }
		Person* p = t.person(id);
		if (!p) continue;
		if (p->task.what == Do::None)
		{
			if (!made) fill(t, board), made = true;
			++chosen;
			choose(t, *p, board);
		}
		if (p->task.what != Do::None && !p->task.there && p->way.empty()) setOut(t, *p);
	}
}
/** Who works where: once a minute one place gets one more or lets one go. */
static void appoint(Town& t, int64_t m)
{
	const size_t places = t.buildings.size() + t.yards.size();
	if (!places) return;
	const size_t at = size_t(m) % places;
	const bool house = at < t.buildings.size();
	const int id = house ? t.buildings[at].id : t.yards[at - t.buildings.size()].id;
	std::vector<int>& crew = house ? t.buildings[at].people : t.yards[at - t.buildings.size()].people;
	const Yard* yard = house ? nullptr : &t.yards[at - t.buildings.size()];
	const int wanted = house ? t.buildings[at].hands : idleWood(t, *yard) ? 0 : yard->hands, urgency = house ? t.buildings[at].urgency : t.yards[at - t.buildings.size()].urgency;
	const Spot m0 = middleOf(t, id);
	const Skill skill = !house ? (yard->kind == YardKind::Wood ? Skill::Wood : yard->kind == YardKind::Gather || yard->kind == YardKind::Fish || yard->kind == YardKind::Dig ? Skill::Gather : Skill::Field) : craftOf(t.def(t.buildings[at]));
	std::vector<int> there;
	for (int i : crew) if (const Person* p = t.person(i); p && p->job == id) there.push_back(i);
	auto urgencyOf = [&](int place) { const Building* b = t.building(place); const Yard* y = t.yard(place); return b ? b->urgency : y ? y->urgency : -1; };
	auto fits = [&](const Person& p) { const Building* h = t.building(p.home); return 25 * p.skill[size_t(skill)] + 10 * p.body.strength - between(h ? middle(t, *h) : spot(p), m0); };
	if (int(there.size()) > wanted)
	{
		const int out = *std::min_element(there.begin(), there.end(), [&](int a, int b) { return fits(*t.person(a)) < fits(*t.person(b)); });
		t.person(out)->job = -1; std::erase(crew, out);
		return;
	}
	if (int(there.size()) >= wanted) return;
	Person* best = nullptr;
	float most = -1e9f;
	for (Person& p : t.people)
	{
		if (p.stage == Stage::New || p.stage == Stage::Child || p.body.strength < .3f || p.job == id || (p.job >= 0 && urgencyOf(p.job) >= urgency)) continue;
		if (const float f = fits(p) - (p.job >= 0 ? 60 : 0) - (p.stage == Stage::Old ? 20 : 0); f > most) most = f, best = &p;
	}
	if (!best) return;
	if (Building* b = t.building(best->job)) std::erase(b->people, best->id); else if (Yard* y = t.yard(best->job)) std::erase(y->people, best->id);
	best->job = id; crew.push_back(best->id);
}
void workMinute(Town& t, int64_t m)
{
	bool changed = false;
	for (Building& b : t.buildings)
	{
		if (b.done || b.built < 1) continue;
		b.done = changed = true; t.builtBefore[size_t(b.def)] = 1;
		const auto n = std::count_if(t.buildings.begin(), t.buildings.end(), [&](const Building& o) { return o.def == b.def && o.done; });
		tell(t, Notice::Built, t.def(b).name, (n > 1 ? tr("That makes {0}.", inWords(size_t(n))) : t.def(b).note) + (t.def(b).hands > 0 && b.hands == 0 && t.def(b).id != "ocak" ? " " + tr("Nobody works here yet. Click it and send somebody.") : ""), b.id);
	}
	if (changed) feel(t);
	appoint(t, m);
	if (t.ringing.what != Do::None && t.day >= t.ringing.until) t.ringing = {};
}
void workAside(Town& t, int x0, int y0, int x1, int y1, int building)
{
	auto within = [&](Spot s) { return s.x > float(x0) - .1f && s.y > float(y0) - .1f && s.x < float(x1) + .1f && s.y < float(y1) + .1f; };
	t.walk.forget(building);
	for (Person& p : t.people)
	{
		if (p.job == building && !t.building(building)) p.job = -1;
		if (p.home == building && !t.building(building)) p.home = -1;
		if (!t.walk.open(int(p.x), int(p.y)))
		{
			// A house stands here now, or the one it was in is gone: out to the next free ground.
			const Spot out = t.walk.ground(spot(p));
			p.x = out.x; p.y = out.y;
			p.way.clear(); p.step = 0; p.speed = 0;
		}
		if (p.task.what != Do::None && ((building >= 0 && p.task.place == building) || within({ p.task.x, p.task.y }))) drop(t, p), p.inside = false;
		if (std::any_of(p.way.begin() + long(std::min(p.step, p.way.size())), p.way.end(), within)) p.way.clear(), p.step = 0, p.speed = 0;      // looks for another way in the next step
	}
}
void workStart(Town& t) { t.about.assign(size_t(MapSize) * MapSize, 0); }
void workWake(Town& t)
{
	t.about.assign(size_t(MapSize) * MapSize, 0);
	for (const Person& p : t.people) if (p.task.what != Do::None && p.task.tile >= 0) ++t.about[size_t(p.task.tile)];
}
std::string workAsk(Town& t, int place, int hands, int urgency)
{
	Building* b = t.building(place);
	Yard* y = t.yard(place);
	if (!b && !y) return "There's nobody to ask for here.";
	if (b && hands > 0 && t.def(*b).hands <= 0) return "There's no work to give out here.";
	(b ? b->hands : y->hands) = std::clamp(hands, 0, b ? t.def(*b).hands : 200);
	(b ? b->urgency : y->urgency) = std::clamp(urgency, 0, 2);
	return "";
}
std::string workRing(Town& t, float x, float y, Do what)
{
	if (what == Do::None) { t.ringing = {}; return ""; }
	t.ringing.what = what; t.ringing.x = x; t.ringing.y = y; t.ringing.until = t.day + .25;
	for (Person& p : t.people) if (between(spot(p), { x, y }) < Hearing && p.stage != Stage::New && p.body.strength > .2f) drop(t, p), p.inside = false;
	return "";
}

Json workWrite(const Town& t)
{
	Json people = Json::array(), places = Json::array();
	auto good = [&](int g) { return g >= 0 ? t.defs->goods[size_t(g)].id : std::string(); };
	for (const Person& p : t.people)
	{
		Json j = Json::object().set("id", p.id);
		if (p.load.n > 0) j.set("load", Json::object().set("good", good(p.load.good)).set("n", p.load.n).set("fresh", p.load.fresh).set("wet", p.load.wet).set("far", p.load.far));
		if (const Task& k = p.task; k.what != Do::None)
			j.set("task", Json::object().set("what", int(k.what)).set("place", k.place).set("tile", k.tile).set("x", k.x).set("y", k.y).set("pile", k.pile).set("good", good(k.good)).set("n", k.n).set("who", k.who).set("urgency", k.urgency).set("hours", k.hours).set("skill", int(k.skill)).set("there", k.there).set("cause", k.cause));
		if (p.sledge) j.set("sledge", true);
		if (j.size() > 1) people.push(std::move(j));
	}
	for (const Building& b : t.buildings) if (b.hands || b.urgency != 1) places.push(Json::array().push(b.id).push(b.hands).push(b.urgency));
	return Json::object().set("people", people).set("places", places).set("turn", t.nextUp).set("ring", Json::array().push(int(t.ringing.what)).push(t.ringing.x).push(t.ringing.y).push(t.ringing.until));
}
void workRead(Town& t, const Json& j)
{
	auto what = [](const Json& q) { return Do(std::clamp(q.whole(), 0, int(Do::Count) - 1)); };
	for (Person& p : t.people) p.task = {}, p.load = {}, p.sledge = false;
	for (const Json& q : j["people"].list)
	{
		Person* p = t.person(q["id"].whole(-1));
		if (!p) continue;
		const Json& l = q["load"], &k = q["task"];
		if (const int g = t.defs->good(l["good"].str()); g >= 0 && l["n"].num() > 0) p->load = { g, l["n"].num(), std::clamp(l["fresh"].num(1), 0.f, 1.f), std::clamp(l["wet"].num(), 0.f, 1.f), std::clamp(l["far"].num(), 0.f, 1.f) };
		Task a;
		a.what = what(k["what"]); a.place = k["place"].whole(-1); a.tile = k["tile"].whole(-1); a.x = k["x"].num(-1); a.y = k["y"].num(-1); a.pile = k["pile"].whole(-1); a.good = t.defs->good(k["good"].str()); a.n = std::max(0.f, k["n"].num()); a.who = k["who"].whole(-1);
		a.urgency = std::clamp(k["urgency"].whole(1), 0, 2); a.hours = std::clamp(k["hours"].num(), 0.f, 100.f); a.skill = Skill(std::clamp(k["skill"].whole(int(Skill::Count)), 0, int(Skill::Count))); a.there = k["there"].yes(); a.cause = k["cause"].whole(-1);
		if ((a.place >= 0 && !t.building(a.place) && !t.yard(a.place)) || a.tile >= MapSize * MapSize || (a.pile >= 0 && !pile(t, a.pile))) continue;      // it was about something that is not there
		p->task = a; p->sledge = q["sledge"].yes();
	}
	for (const Json& q : j["places"].list) if (Building* b = t.building(q[size_t(0)].whole(-1))) b->hands = std::clamp(q[1].whole(), 0, t.def(*b).hands), b->urgency = std::clamp(q[2].whole(1), 0, 2);
	t.nextUp = j["turn"].whole();
	const Json& r = j["ring"];
	t.ringing.what = what(r[size_t(0)]); t.ringing.x = r[1].num(); t.ringing.y = r[2].num(); t.ringing.until = r[3].number;
}
}
