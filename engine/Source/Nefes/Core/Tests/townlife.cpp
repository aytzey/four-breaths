#ifdef NEFES_TESTS
#include "Test.h"
#include "../Story.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <set>
using namespace nefes;

static Defs D;
static Craft C;
static void run(Town& t, double days) { for (int i = 0, n = int(days * 1440 + .5); i < n; ++i) t.tick(1. / 1440); }
static void rich(Town& t) { for (float& s : t.store) s = 500; std::fill(t.openBuildings.begin(), t.openBuildings.end(), uint8_t(1)); }
static int def(const char* id) { return D.building(id); }

/** The nearest place to (x, y) where it may stand, with a tile of air around it; -1: none. */
static bool find(const Town& t, int d, float ax, float ay, int turn, int& bx, int& by, float reach = 45)
{
	const int w = Town::width(D.buildings[size_t(d)], turn), e = Town::depth(D.buildings[size_t(d)], turn);
	float best = reach * reach;
	bool found = false;
	for (const Amount& a : D.buildings[size_t(d)].cost) if (t.store[size_t(a.good)] < a.n) return false;
	for (int y = std::max(1, int(ay - reach)); y < std::min(MapSize - e - 1, int(ay + reach)); ++y)
		for (int x = std::max(1, int(ax - reach)); x < std::min(MapSize - w - 1, int(ax + reach)); ++x)
		{
			const float a = x + w / 2.f - ax, b = y + e / 2.f - ay, m = a * a + b * b;
			if (m >= best) continue;
			bool air = true;
			for (int v = y - 1; air && v <= y + e; ++v) for (int u = x - 1; air && u <= x + w; ++u) air = t.taken[Land::at(u, v)] < 0 && !t.path[Land::at(u, v)];
			if (air && t.mayPlace(d, x, y, turn).empty()) best = m, bx = x, by = y, found = true;
		}
	return found;
}
static const float Quarter[5][2] = { { 80, 82 }, { 50, 82 }, { 48, 50 }, { 82, 50 }, { 66, 74 } };   // where the bot settles each folk
static int put(Town& t, int d, float ax = -1, float ay = -1)
{
	const int f = int(D.buildings[size_t(d)].folk);
	int x, y;
	if (!find(t, d, ax < 0 ? Quarter[f][0] : ax, ax < 0 ? Quarter[f][1] : ay, 0, x, y)) return -1;
	if (!t.place(d, x, y, 0).empty()) return -1;
	return t.buildings.back().id;
}

/** Nothing can get stuck: whatever is open at a bond can be paid with goods that can be had at that bond, from an empty store. */
static void reach()
{
	std::set<std::string> told;
	for (int bond = 10; bond <= 100; ++bond)
	{
		std::set<int> goods;
		for (const Recipe& r : D.buildings[size_t(def("ocak"))].recipes) for (const Amount& a : r.out) goods.insert(a.good);
		auto can = [&](const std::vector<Amount>& a) { return std::all_of(a.begin(), a.end(), [&](const Amount& x) { return goods.count(x.good); }); };
		for (size_t before = 0; before != goods.size();)
		{
			before = goods.size();
			for (const BuildingDef& b : D.buildings) if (b.bond <= bond && b.jobs && can(b.cost)) for (const Recipe& r : b.recipes) if (can(r.in)) for (const Amount& a : r.out) goods.insert(a.good);
		}
		for (const BuildingDef& b : D.buildings)
			if (b.bond <= bond && !can(b.cost) && told.insert(b.id).second) { std::printf("at bond %d nobody can pay for %s\n", bond, b.id.c_str()); ++Wrong; }
		if (bond < 100) continue;
		const std::set<std::string> guests{ "ipek", "kehribar", "gok_demiri", "safran", "altin", "ay_tasi" };
		for (size_t g = 0; g < D.goods.size(); ++g)
			if (D.goods[g].compound < 0 && !D.goods[g].phase && !goods.count(int(g)) && !guests.count(D.goods[g].id)) { std::printf("nobody makes %s\n", D.goods[g].id.c_str()); ++Wrong; }
	}
	Town t;
	t.start(D, C, 3);
	for (const BuildingDef& b : D.buildings) for (const Amount& a : b.cost) if (a.n > t.room(a.good)) { std::printf("%s asks for %.0f %s, more than there is room for\n", b.id.c_str(), a.n, D.goods[size_t(a.good)].id.c_str()); ++Wrong; }
	std::fill(t.store.begin(), t.store.end(), 0.f);
	run(t, 2);
	for (const char* g : { "odun", "tas", "kil", "su" }) { if (t.store[size_t(D.good(g))] < 6) std::printf("after two days from nothing: %s %.0f\n", g, t.store[size_t(D.good(g))]); WANT(t.store[size_t(D.good(g))] >= 6); }
}
static void verbs()
{
	Town t;
	t.start(D, C, 1);
	const int house = def("kor_ev1"), odun = D.good("odun");
	WANT(t.people.size() == 4); WANT(t.def(t.buildings[0]).id == "ocak");
	WANT(t.place(house, t.land.hearthX, t.land.hearthY, 0) != ""); WANT(t.place(def("kor_kule"), 80, 80, 0) != ""); WANT(t.place(house, -3, 5, 0) != ""); WANT(t.place(-1, 5, 5, 0) != "");
	const std::vector<float> store = t.store;
	const int a = put(t, house);
	WANT(a >= 0); WANT(t.store[size_t(odun)] < store[size_t(odun)]);
	const Building one = *t.building(a);
	for (int y = one.y; y <= one.y + 3; ++y) for (int x = one.x; x <= one.x + 3; ++x) WANT(std::fabs(t.land.corner(x, y) - one.height) < .001f);
	for (const Plant& p : t.land.plants) WANT(p.gone || p.x < one.x || p.y < one.y || p.x > one.x + 3 || p.y > one.y + 3);
	// A neighbour does not move the ground below it.
	rich(t);
	WANT(t.place(house, one.x + 3, one.y, 1) == "" || t.place(house, one.x, one.y + 3, 1) == "" || t.place(house, one.x - 3, one.y, 1) == "");
	for (int y = one.y; y <= one.y + 3; ++y) for (int x = one.x; x <= one.x + 3; ++x) WANT(std::fabs(t.land.corner(x, y) - one.height) < .001f);
	t.remove(t.buildings.back().id);
	t.store = store; for (const Amount& c : D.buildings[size_t(house)].cost) t.store[size_t(c.good)] -= c.n;
	WANT(t.remove(a) == ""); WANT(t.store == store); WANT(t.building(a) == nullptr); WANT(t.remove(a) != ""); WANT(t.remove(t.buildings[0].id) != "");
	for (int i : t.taken) WANT(i < 0 || i == t.buildings[0].id);

	// The first night: people move in, the breath of the house is felt, a move takes it along.
	rich(t);
	const int home = put(t, house), pit = put(t, def("kor_komur"));
	const Breath before = t.breath[Land::at(t.building(pit)->x, t.building(pit)->y)];
	run(t, .3);
	WANT(t.building(home)->done); WANT(t.person(t.building(home)->people.at(0))->elder == "orukan"); WANT(!t.building(pit)->people.empty());
	WANT(t.breath[Land::at(t.building(pit)->x, t.building(pit)->y)][Fire] >= before[Fire] + 1.9f);
	int x, y;
	WANT(find(t, def("kor_komur"), 50, 82, 1, x, y)); WANT(t.move(pit, x, y, 1) == ""); WANT(t.building(pit)->x == x); WANT(t.taken[Land::at(x, y)] == pit);
	WANT(t.breath[Land::at(x, y)][Fire] >= t.land.breath[Land::at(x, y)][Fire] + 1.9f);
	WANT(t.setRecipe(pit, 9) != ""); WANT(t.setRecipe(pit, -1) == ""); run(t, .1); WANT(t.building(pit)->people.empty()); WANT(!t.building(pit)->says.empty()); WANT(t.setRecipe(pit, 0) == "");
	// Water: a pier may go there, a house only if it is made for it.
	bool pier = false;
	for (int q = 0; q < MapSize * MapSize && !pier; ++q) if (const int px = q % MapSize, py = q / MapSize; t.land.wet(px, py) && !t.land.pond[size_t(q)] && t.land.heightAt(px + .5f, py + .5f) > -3) pier = t.layPath(px, py, 1) == "" && t.path[size_t(q)] == 3;
	WANT(pier);
	// Barter by value; what he wants counts for more.
	WANT(t.barter({ { odun, 3 } }, { { odun, 1 } }) != "");
	const int silk = D.good("ipek"), salt = D.good("tuz");
	t.visitor = { "x", "Deneme", "", { { silk, 2 } }, { { salt, 100 } }, 0, true };
	WANT(t.barter({}, { { silk, 1 } }) != ""); WANT(t.barter({ { odun, 400 } }, { { silk, 3 } }) != "");
	const float fair = D.goods[size_t(silk)].value / D.goods[size_t(salt)].value;
	WANT(t.barter({ { salt, fair * .6f } }, { { silk, 1 } }) != ""); WANT(t.barter({ { salt, fair * .7f } }, { { silk, 1 } }) == ""); WANT(t.store[size_t(silk)] == 501);
	// Bonds open things and say so.
	t.notices.clear();
	WANT(D.buildings[size_t(def("kor_camci"))].bond > t.bond[0]);
	std::fill(t.openBuildings.begin(), t.openBuildings.end(), uint8_t(0));
	t.bond[0] = 90; run(t, .01);
	WANT(t.openBuildings[size_t(def("kor_camci"))]); WANT(!t.openBuildings[size_t(def("akar_konak"))]);
	WANT(std::any_of(t.notices.begin(), t.notices.end(), [](const Notice& n) { return n.kind == Notice::Unlock; }));
}
/** Two breaths side by side make a union, and what longs for it works better. */
static void unions()
{
	Town t;
	t.start(D, C, 1);
	rich(t);
	const int bath = put(t, def("kor_kaplica"), 74, 84);
	run(t, .2);
	WANT(bath >= 0 && t.building(bath)->power > 0);
	const float alone = t.building(bath)->power;
	const Union was = t.building(bath)->unity;
	bool told = false;
	for (int i = 0; i < 4; ++i)
	{
		int x, y;
		if (!find(t, def("akar_tuz"), float(t.building(bath)->x + 2), float(t.building(bath)->y + 2), 0, x, y)) break;
		const Town::Guess g = t.guess(def("akar_tuz"), x, y, 0);
		t.place(def("akar_tuz"), x, y, 0); t.tick(.1);
		const bool now = t.building(bath)->unity == Union::Buhar;
		if (now && !told) { told = true; std::printf("%s\n", g.line.c_str()); WANT(g.line.find("Hot Springs") != std::string::npos); }       // the ghost had said so
	}
	run(t, .1);
	std::printf("bath: %s %.2f -> %s %.2f (%s)\n", UnionIds[int(was)], alone, UnionIds[int(t.building(bath)->unity)], t.building(bath)->power, t.building(bath)->says.c_str());
	WANT(was != Union::Buhar); WANT(t.building(bath)->unity == Union::Buhar || t.building(bath)->unity == Union::Four); WANT(t.building(bath)->power > alone * 1.8f);
}

static void same(const Town& a, const Town& b)
{
	const std::string x = a.save(), y = b.save();
	if (x == y) return;
	size_t i = 0;
	while (x[i] == y[i]) ++i;
	const size_t f = i > 200 ? i - 200 : 0;
	std::printf("two towns differ at %zu:\n%s\n%s\n", i, x.substr(f, 300).c_str(), y.substr(f, 300).c_str()); ++Wrong;
}
/** Makes the item of a pattern out of single goods, whatever fits best. */
static int make(Town& t, const char* id)
{
	const int b = C.blueprint(id);
	std::vector<Substance> parts;
	for (const Slot& slot : C.blueprints[size_t(b)].slots)
	{
		Substance best; float most = -1;
		for (size_t g = 0; g < D.goods.size(); ++g) if (const Substance s = C.begin(D, { { int(g), 2 } }); !s.empty() && C.fits(s, slot) > most) most = C.fits(s, slot), best = s;
		parts.push_back(best);
	}
	t.openBlueprints[size_t(b)] = 1;
	int made;
	const std::string no = t.finish(b, parts, made);
	if (!no.empty()) std::printf("%s: %s\n", id, no.c_str());
	return made;
}
/** On any evening some sit on the benches by the fire. A festival calls everybody to the fire, not into it and not onto each other's feet. */
static void feast()
{
	Town t;
	t.start(D, C, 4);
	rich(t);
	for (int k = 0; k < 6; ++k) for (const char* h : { "kor_ev1", "akar_ev1", "kaya_ev1", "esin_ev1" }) put(t, def(h));
	for (int day = 0; day < 20 && t.people.size() < 40; ++day) { rich(t); run(t, 1); }
	const float x = t.land.hearthX + 2.5f, y = t.land.hearthY + 2.5f;
	auto sitting = [&] { return std::count_if(t.people.begin(), t.people.end(), [&](const Person& p) { return p.doing == Doing::Oturuyor && std::hypot(p.x - x, p.y - y) < 2.2f && t.feet(p) > t.land.heightAt(x, y) + .8f; }); };
	t.day = std::floor(t.day) + 17. / 24;
	auto cosy = sitting();
	for (int evening = 0; evening < 4; ++evening) { run(t, 2.7 / 24); cosy = std::max(cosy, sitting()); run(t, 21.3 / 24); }      // when it rains nobody comes
	t.festival = "senlik"; run(t, 3.5 / 24);
	size_t came = 0; int burnt = 0, tight = 0;
	for (const Person& p : t.people) if (!p.inside)
	{
		const float far = std::hypot(p.x - x, p.y - y);
		came += far < 14; burnt += far < 1.1f;
		for (const Person& q : t.people) tight += q.id > p.id && !q.inside && p.speed == 0 && q.speed == 0 && std::hypot(p.x - q.x, p.y - q.y) < .4f;
	}
	std::printf("on the benches %d in the evening, %d at the festival; %zu of %zu came to it\n", int(cosy), int(sitting()), came, t.people.size());
	WANT(cosy >= 1 && cosy <= 8);
	WANT(t.people.size() > 20); WANT(came * 10 >= t.people.size() * 7); WANT(burnt == 0); WANT(tight <= 1);
}
/** What the hands make comes back to the town: as a tool, on the street, in every house, as a gift. */
static void things()
{
	Town t;
	t.start(D, C, 2);
	rich(t);
	for (const char* h : { "kor_ev1", "akar_ev1", "kaya_ev1", "esin_ev1", "kor_ev1" }) put(t, def(h));
	const int quarry = put(t, def("kaya_tas")), lamps = put(t, def("kor_fener")), pole = put(t, def("kor_direk"));
	run(t, 1.1);
	const float odun = t.store[size_t(D.good("odun"))];
	const int hammer = make(t, "cekic"), lantern = make(t, "fener"), second = make(t, "fener");
	WANT(hammer >= 0 && lantern >= 0 && second >= 0); WANT(t.item(hammer)->parts.size() == C.blueprints[size_t(C.blueprint("cekic"))].slots.size());
	float spent = 0; for (size_t g = 0; g < D.goods.size(); ++g) spent += 500 - std::min(500.f, t.store[g]);
	WANT(spent > 0 && odun <= 500);
	WANT(!t.building(quarry)->people.empty());
	const float before = t.building(quarry)->power;
	WANT(t.setTool(quarry, lantern) != ""); WANT(t.setTool(quarry, hammer) == ""); WANT(t.building(quarry)->power > before * 1.05f); WANT(t.setTool(lamps, hammer) != "");
	WANT(t.showItem(hammer, pole) != ""); WANT(t.showItem(lantern, quarry) != "");
	const Building post = *t.building(pole);
	const Breath still = t.breath[Land::at(post.x, post.y)];
	WANT(t.showItem(lantern, pole) == ""); WANT(t.item(lantern)->building == pole);
	WANT(t.breath[Land::at(post.x, post.y)] != still);
	WANT(t.give(lantern, t.people[0].id) != "");
	WANT(t.showItem(-1, pole) == ""); WANT(t.breath[Land::at(post.x, post.y)] == still); WANT(t.item(lantern)->building < 0);
	const float joy = t.people[0].joy, bond = t.bond[0];
	WANT(t.give(lantern, t.people[0].id) == ""); WANT(t.people[0].joy > joy && t.bond[0] > bond); WANT(t.give(lantern, t.people[1].id) != "");
	std::printf("%s: %s\n", t.people[0].name.c_str(), t.people[0].thought.c_str());
	WANT(t.setPattern(quarry, second) != ""); WANT(t.setPattern(lamps, second) == "");
	for (Building& b : t.buildings) if (b.id == lamps && b.people.empty()) for (Person& p : t.people) if (p.look != 2 && p.job < 0) { p.job = b.id; b.people.push_back(p.id); break; }
	rich(t);
	float most = 0; bool used = false;
	for (int m = 0; m < 1440 * 2; ++m) { const float was = t.item(second)->stock; t.tick(1. / 1440); most = std::max(most, t.item(second)->stock); used |= t.item(second)->stock < was; }
	WANT(most > 0); WANT(used);
	WANT(t.remove(quarry) == ""); WANT(t.item(hammer)->building < 0);
	Town again;
	WANT(again.load(D, C, t.save())); same(t, again); run(t, .5); run(again, .5); same(t, again);
}

struct Bot
{
	Town& t;
	int homes = 0, turn = 0;
	std::set<int> first;                                                   // defs built once already
	void path(int id)
	{
		// A path from the new door to the hearth, over what is there already.
		const Building b = *t.building(id);
		const BuildingDef& d = D.buildings[size_t(b.def)];
		Spot from{ b.x + d.w / 2.f, b.y + d.d + .5f };
		for (const Spot s : t.walk.find(from, { 64.5f, 68.5f })) { const float n = std::max(std::fabs(s.x - from.x), std::fabs(s.y - from.y)) * 2 + 1; for (int i = 0; i <= n; ++i) t.layPath(int(from.x + (s.x - from.x) * i / n), int(from.y + (s.y - from.y) * i / n), 2); from = s; }
	}
	bool build(int d) { const int id = put(t, d); if (id < 0) return false; if (D.buildings[size_t(d)].kind != "sus") path(id); first.insert(d); return true; }
	void think()
	{
		int free = 0, idle = 0, grown = 0, open = 0;
		for (int f = 0; f < 4; ++f) free += t.homesFree(Folk(f));
		for (const Building& b : t.buildings) if (!b.done) { const BuildingDef& d = t.def(b); free += d.kind == "ev" ? d.homes : 0; open += d.jobs; } else if (t.def(b).jobs) open += t.def(b).jobs - int(b.people.size());
		for (const Person& p : t.people) if (p.look != 2) ++grown, idle += p.job < 0;
		// It gives, but never the last of anything.
		for (const Wish& w : std::vector<Wish>(t.wishes)) if (storyCan(t, w) && std::all_of(w.goods.begin(), w.goods.end(), [&](const Amount& a) { return a.n * 2 <= t.store[size_t(a.good)]; })) t.fulfil(w.id);
		if (free - int(std::count_if(t.people.begin(), t.people.end(), [](const Person& p) { return p.home < 0; })) < 4)
			for (int k = 0; k < 4; ++k) { const int f = turn++ % 4; bool done = false; for (const char* size : { "_ev2", "_ev1" }) if (!done) done = build(def((std::string(FolkIds[f]) + size).c_str())); if (done) return; }
		auto want = [&](const BuildingDef& d) { return d.kind != "ev" && d.kind != "anit"; };
		if (open < idle - std::max(2, grown / 6) || t.people.size() < 8)
			for (int d = 0; d < int(D.buildings.size()); ++d) if (const BuildingDef& b = D.buildings[size_t(d)]; want(b) && b.jobs && !first.count(d) && t.openBuildings[size_t(d)] && open < 6 && build(d)) return;
		for (int d = 0; d < int(D.buildings.size()); ++d) if (const BuildingDef& b = D.buildings[size_t(d)]; want(b) && !b.jobs && !first.count(d) && t.openBuildings[size_t(d)] && b.id != "iskele" && build(d)) return;
		// A second one of what the town is short of.
		if (open < idle - std::max(2, grown / 6))
			for (const Building& b : t.buildings) if (b.says.find(" from the ") != std::string::npos)
				for (int d = 0; d < int(D.buildings.size()); ++d) if (b.says.find(" from the " + D.buildings[size_t(d)].name + ".") != std::string::npos && t.openBuildings[size_t(d)] && std::count_if(t.buildings.begin(), t.buildings.end(), [&](const Building& o) { return o.def == d; }) < 3 && build(d)) return;
		if (t.hour() < 9)
			// Every workplace makes what there is least of.
			for (const Building& b : std::vector<Building>(t.buildings))
			{
				const auto& r = t.def(b).recipes;
				if (r.size() < 2 || !t.def(b).jobs) continue;
				int best = b.recipe; float least = 1e9f;
				for (size_t i = 0; i < r.size(); ++i) if (std::all_of(r[i].in.begin(), r[i].in.end(), [&](const Amount& a) { return t.store[size_t(a.good)] > a.n * 3; })) if (const float s = t.store[size_t(r[i].out[0].good)] / t.room(r[i].out[0].good) * (int(i) == b.recipe ? .8f : 1); s < least) least = s, best = int(i);
				t.setRecipe(b.id, best);
			}
	}
};
static void play(uint32_t seed, bool table)
{
	constexpr int days = 20;
	Town t;
	t.start(D, C, seed);
	Bot bot{ t };
	int fresh = 0, starved = 0, flooded = 0;
	size_t kinds = 0;
	std::vector<size_t> people{ t.people.size() };
	if (table) std::printf("day ppl joy homes jobs |  kor akar kaya esin | houses kinds new open | odun  tas  kil food drink full empty wish\n");
	std::vector<std::array<float, 2>> at;
	for (int day = 0; day < days; ++day)
	{
		for (int m = 0; m < 1440; ++m)
		{
			at.clear();
			for (const Person& p : t.people) at.push_back({ p.x, p.y });
			t.tick(1. / 1440);
			for (size_t i = 0; i < at.size(); ++i) if (std::hypot(t.people[i].x - at[i][0], t.people[i].y - at[i][1]) > .7f) { std::printf("%s jumps\n", t.people[i].name.c_str()); ++Wrong; }
			if (m % 60 == 30 && t.hour() > 7 && t.hour() < 21) bot.think();
			t.notices.clear();
		}
		int homes = 0, jobs = 0, full = 0, empty = 0, open = 0;
		for (const Building& b : t.buildings) homes += t.def(b).kind == "ev" ? t.def(b).homes : 0, jobs += t.def(b).jobs;
		float food = 0, drink = 0;
		for (size_t g = 0; g < D.goods.size(); ++g) if (t.seenGoods[g]) full += t.store[g] >= t.room(int(g)) * .98f, empty += t.store[g] < 1;
		for (const auto& [id, v] : D.file("needs")["sofra"]["goods"].fields) food += t.store[size_t(D.good(id))];
		for (const auto& [id, v] : D.file("needs")["icecek"]["goods"].fields) drink += t.store[size_t(D.good(id))];
		for (size_t d = 0; d < D.buildings.size(); ++d) open += t.openBuildings[d] && !bot.first.count(int(d)) && D.buildings[d].kind != "anit";
		if (bot.first.size() > kinds) ++fresh;
		starved += food < 3; flooded += full > 12;
		if (table) std::printf("%3d %3d %3.0f %5d %4d | %4.0f %4.0f %4.0f %4.0f | %6d %5d %3d %4d | %4.0f %4.0f %4.0f %4.0f %5.0f %4d %5d %4d\n", day + 1, int(t.people.size()), t.calm(), homes, jobs, t.bond[0], t.bond[1], t.bond[2], t.bond[3], int(t.buildings.size()), int(bot.first.size()), int(bot.first.size() - kinds), open,
			t.store[size_t(D.good("odun"))], t.store[size_t(D.good("tas"))], t.store[size_t(D.good("kil"))], food, drink, full, empty, int(t.wishes.size()));
		kinds = bot.first.size();
		people.push_back(t.people.size());
	}
	std::printf("seed %u: %zu people on day 3, %zu on day 10, %zu on day 20; joy %.0f, a new building on %d days, %d hungry days, %d days of full stores\n", seed, people[3], people[10], people[20], t.calm(), fresh, starved, flooded);
	if (table)
	{
		std::string says;
		for (size_t g = 0; g < D.goods.size(); ++g) if (t.seenGoods[g]) says += D.goods[g].id + " " + std::to_string(int(t.store[g])) + "  ";
		std::printf("%s\n", says.c_str());
		for (const Building& b : t.buildings) if (!b.says.empty() && b.id % 3 == 0) std::printf("  %s: %s (%.2f)\n", t.def(b).name.c_str(), b.says.c_str(), b.power);
		for (const Person& p : t.people) if (p.id % 5 == 0) std::printf("  %s, %s: %s [%.0f: %.1f %.1f %.1f %.1f %.1f %.1f]\n", p.name.c_str(), p.nature.c_str(), p.thought.c_str(), p.joy, p.needs[0], p.needs[1], p.needs[2], p.needs[3], p.needs[4], p.needs[5]);
	}
	WANT(people[3] >= 9 && people[3] <= 19); WANT(people[10] >= 28 && people[10] <= 56); WANT(people[20] > people[10] + 15); WANT(fresh >= 12); WANT(starved <= 1); WANT(flooded == 0); WANT(t.calm() > 55);
}
/** The same seed and the same verbs give the same town, and a saved one goes on as if nothing had been. */
static void saves()
{
	Town a, b;
	for (Town* t : { &a, &b })
	{
		t->start(D, C, 11);
		Bot bot{ *t };
		for (int h = 0; h < 24 * 4; ++h) { run(*t, 1. / 24); if (t->hour() > 7) bot.think(); }
	}
	WANT(a.save() == b.save());
	Town c;
	WANT(!c.load(D, C, "{}")); WANT(!c.load(D, C, "nonsense")); WANT(c.load(D, C, a.save()));
	same(a, c); WANT(c.breath == a.breath); WANT(c.walk.cost == a.walk.cost);
	run(a, 1); run(c, 1);
	same(a, c); WANT(a.people.size() > 4);
	// A save from before the data changed: a building nobody knows any more, and goods, buildings and marks it has not heard of.
	std::string old = a.save();
	for (const std::string gone : { "\"def\":\"kaya_orman\"", "\"kil\":", "\"akar_konak\":", "\"openBuildings\":", "\"openTechniques\":" }) for (size_t at; (at = old.find(gone)) != std::string::npos;) old[at + gone.size() - 3] = 'X';
	const size_t houses = c.buildings.size();
	WANT(!c.load(D, C, old.substr(0, old.size() / 2))); WANT(c.buildings.size() == houses);
	WANT(c.load(D, C, old)); WANT(c.buildings.size() < houses); WANT(c.store[size_t(D.good("kil"))] == 0); WANT(c.people.size() == a.people.size());
	run(c, 1);
	for (size_t i = 0; i < D.buildings.size(); ++i) WANT(D.buildings[i].bond > c.bondWith(D.buildings[i].folk) || c.openBuildings[i]);       // new in the data, but below what the bond had long reached; a wish may have opened more
	// A leap of the bond opens much, but says so once.
	c.notices.clear(); c.bond[0] = 60; run(c, 2. / 1440);
	WANT(std::count_if(c.notices.begin(), c.notices.end(), [](const Notice& n) { return n.kind == Notice::Unlock; }) == 1);
	for (size_t i = 0; i < D.buildings.size(); ++i) WANT(D.buildings[i].folk != Folk::Kor || D.buildings[i].bond > 60 || c.openBuildings[i]);
	std::printf("save: %zu KB for %zu people\n", a.save().size() / 1024, a.people.size());
}
/** Nothing the hand can do breaks it. */
static void monkey()
{
	Town t;
	t.start(D, C, 5);
	Dice dice(99);
	for (int i = 0; i < 2000; ++i)
	{
		if (i % 100 == 0) rich(t);
		if (i % 700 == 0) t.festival = "x";
		if (i % 700 == 80) t.festival.clear();
		const int b = t.buildings.empty() || dice.below(20) == 0 ? dice.below(500) - 2 : t.buildings[size_t(dice.below(int(t.buildings.size())))].id, x = 30 + dice.below(70), y = 30 + dice.below(70);
		const int item = t.items.empty() ? dice.below(9) - 2 : t.items[size_t(dice.below(int(t.items.size())))].id, who = dice.below(4) ? t.people[size_t(dice.below(int(t.people.size())))].id : dice.below(300) - 3;
		switch (dice.below(16))
		{
		case 0: case 1: case 2: case 3: t.place(dice.below(int(D.buildings.size())), x, y, dice.below(4)); break;
		case 4: t.move(b, x, y, dice.below(4)); break;
		case 5: t.remove(b); break;
		case 6: for (int k = 0; k < 12; ++k) t.layPath(x + k, y, dice.below(4)); break;
		case 7: t.setRecipe(b, dice.below(6) - 2); break;
		case 8: t.setPattern(b, item); break;
		case 9: t.setTool(b, dice.below(4) ? item : -1); break;
		case 10: t.showItem(dice.below(4) ? item : -1, b); break;
		case 11: t.give(item, who); break;
		case 12: { std::vector<Amount> one{ { dice.below(int(D.goods.size())), float(dice.below(9)) } }, two{ { dice.below(int(D.goods.size())), float(dice.below(9)) } }; t.barter(one, two); break; }
		case 13:
		{
			const int p = dice.below(int(C.blueprints.size()));
			std::vector<Substance> parts;
			for (size_t k = 0; k < C.blueprints[size_t(p)].slots.size(); ++k)
				for (int tries = 0; tries < 80; ++tries) { Substance s = C.begin(D, { { dice.below(int(D.goods.size())), 2 } }); if (tries == 79 || (!s.empty() && C.fits(s, C.blueprints[size_t(p)].slots[k]) >= 0)) { parts.push_back(s); break; } }
			t.openBlueprints[size_t(p)] = 1;
			int made; t.finish(p, parts, made); t.rename(made, "A Very Long Name… That Goes On… And On… And On… And Still Is Not… Quite… Done"); break;
		}
		case 14: t.fulfil(dice.below(300), item); break;
		default: if (dice.below(8) == 0) { const std::string s = t.save(); WANT(t.load(D, C, s)); if (t.save() != s) { ++Wrong; std::printf("step %d: a loaded town is another one\n", i); return; } } break;
		}
		t.tick(dice.unit() * .02);
		if (i % 50) continue;
		for (const Person& p : t.people) { WANT(p.x > 0 && p.y > 0 && p.x < MapSize && p.y < MapSize && p.joy >= 0 && p.joy <= 100); WANT(p.home < 0 || t.building(p.home)); WANT(p.job < 0 || t.building(p.job)); }
		for (const Building& q : t.buildings) { WANT(int(q.people.size()) <= std::max(t.def(q).homes, t.def(q).jobs)); for (int p : q.people) WANT(t.person(p) && (t.person(p)->home == q.id || t.person(p)->job == q.id)); }
		for (float s : t.store) WANT(s >= 0 && std::isfinite(s));
	}
	std::printf("2000 verbs: %zu buildings, %zu people, %zu items\n", t.buildings.size(), t.people.size(), t.items.size());
}
/** 150 people and 200 buildings. */
static void speed()
{
	Town t;
	t.start(D, C, 7);
	rich(t);
	Dice pick(5);
	for (int k = 0; t.buildings.size() < 200 && k < 900; ++k) { const int d = pick.below(int(D.buildings.size())); if (D.buildings[size_t(d)].kind != "anit" && !D.buildings[size_t(d)].once) put(t, d); if (k % 30 == 0) rich(t); }
	for (int day = 0; day < 40 && t.people.size() < 150; ++day) { t.day = std::floor(t.day) + 6.9 / 24; run(t, .02); rich(t); }
	t.day = std::floor(t.day) + .25;
	run(t, .02);
	std::vector<double> took;
	for (int i = 0; i < 21600; ++i)
	{
		const auto a = std::chrono::steady_clock::now();
		t.tick(1. / 21600);
		took.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count());
	}
	double all = 0; for (double x : took) all += x;
	std::sort(took.begin(), took.end());
	std::printf("%zu of 21600 ticks take more than 0.5 ms; ", size_t(took.end() - std::upper_bound(took.begin(), took.end(), .5)));
	std::printf("one tick, %zu people, %zu buildings: mean %.3f ms, 99%% %.3f, worst %.3f\n", t.people.size(), t.buildings.size(), all / double(took.size()), took[took.size() * 99 / 100], took.back());
#if !defined(__SANITIZE_ADDRESS__) && defined(__OPTIMIZE__)
	WANT(all / double(took.size()) < .1); WANT(took[took.size() * 99 / 100] < .5);
#endif
}
int main(int argc, char** a)
{
	D = readData(a[1]);
	C.read(D);
	for (const std::string& p : D.problems) std::printf("%s\n", p.c_str());
	const char* only = argc > 2 ? a[2] : "";
	auto on = [&](const char* name) { return !*only || !std::strcmp(only, name); };
	if (on("reach")) reach();
	if (on("verbs")) verbs();
	if (on("unions")) unions();
	if (on("feast")) feast();
	if (on("things")) things();
	if (on("saves")) saves();
	if (on("monkey")) monkey();
	if (on("play")) play(7, *only);
	if (!std::strcmp(only, "seeds")) for (uint32_t s = 1; s < 9; ++s) play(s, false);
	if (on("speed")) speed();
	return Wrong != 0;
}
#endif
