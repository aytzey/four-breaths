#ifdef NEFES_TESTS
#include "Test.h"
#include "../Goods.h"
#include "../Lives.h"
#include "../People.h"
#include "../Work.h"
#include "../Yards.h"
#include <ctime>
#include <cmath>
#include <map>

/** Everything is carried by somebody (docs/WINTER.md, "Work"): houses rise from what is brought, heaps come under a roof, nothing is lost or promised twice, and four hundred people cost less than a millisecond. */
using namespace nefes;
static Defs D;
static Craft C;

/** What this program itself has worked, whatever else the machine does. */
static double clockMs() { timespec s; clock_gettime(CLOCK_THREAD_CPUTIME_ID, &s); return double(s.tv_sec) * 1e3 + double(s.tv_nsec) / 1e6; }
/** What the fires have been given, in loads of dry wood: damp wood gives less. */
static float burnt(const Town& t) { float n = 0; for (const FireAt& f : t.fires) n += f.fuel + f.ate; return n; }
static float total(const Town& t, int good) { float n = t.store[size_t(good)]; for (const Person& p : t.people) if (p.load.good == good) n += p.load.n; return n; }
/** Beside the hearth and further out, where there is room. */
static int build(Town& t, const char* what, bool now = false)
{
	const int d = D.building(what);
	for (int r = 4; r < 40; ++r)
		for (int k = 0; k < 8 * r; ++k)
		{
			const int x = t.land.hearthX + (k < 2 * r ? k - r : k < 4 * r ? r : k < 6 * r ? 5 * r - k : -r), y = t.land.hearthY + (k < 2 * r ? -r : k < 4 * r ? k - 3 * r : k < 6 * r ? r : 7 * r - k);
			const Spot door{ float(x) + 1.5f, float(y) + float(D.buildings[size_t(d)].d) + .5f };
			if (!Land::inside(x, y) || !t.mayPlace(d, x, y, 0).empty() || t.walk.piece(door) != t.walk.piece({ t.people[0].x, t.people[0].y })) continue;
			bool free = true;                                                  // a way around every house
			for (int b = y - 1; b <= y + D.buildings[size_t(d)].d; ++b) for (int a = x - 1; a <= x + D.buildings[size_t(d)].w; ++a) free &= Land::inside(a, b) && t.taken[Land::at(a, b)] < 0;
			if (!free || !t.place(d, x, y, 0).empty()) continue;
			if (now) t.buildings.back().built = 1, t.buildings.back().done = true;
			return t.buildings.back().id;
		}
	return -1;
}
/** Nobody walks to a heap for something that is not there: neither to one that is gone, nor for more than lies in it. */
static void kept(const Town& t)
{
	std::map<int, float> asked;
	for (const Person& p : t.people) if (p.task.what != Do::None && p.task.pile >= 0) asked[p.task.pile] += p.task.n;
	for (const auto& [id, n] : asked)
	{
		const Pile* p = pile(t, id);
		WANT(p && n <= p->n + .01f);
		if (p && n > p->n + .01f) std::printf("%s at %d: %.2f lie there, %.2f are promised\n", D.goods[size_t(p->good)].id.c_str(), placeOf(*p), p->n, n);
	}
}
static void sound(const Town& t)
{
	for (const Pile& p : t.piles) WANT(p.n > 0);
	kept(t);
	for (const Plant& p : t.land.plants) if (!p.gone && p.size > .6f && p.mesh.starts_with("doga_ba") && p.mesh != "doga_bambu") WANT(t.path[Land::at(int(p.x), int(p.y))] || !t.walk.open(int(p.x), int(p.y)));      // nobody inside a boulder
	for (const Person& p : t.people)
	{
		WANT(Land::inside(int(p.x), int(p.y)) && std::isfinite(p.x));
		WANT(p.task.place < 0 || t.building(p.task.place) || t.yard(p.task.place));
		if (p.task.what != Do::None && p.task.tile >= 0) WANT(held(t, p.task.tile));
		if (p.task.what == Do::Carry && p.task.pile < 0) WANT(p.load.n > 0 && p.load.good == p.task.good);
		if (!p.inside && p.way.empty()) WANT(t.walk.open(int(p.x), int(p.y)));
	}
}
/** Here only the work is looked at: nobody is cold, ill or touches the grain. */
static void well(Town& t) { for (Person& p : t.people) p.body.fed = p.body.watered = p.body.warm = p.body.rested = 1, p.body.ate = t.day, p.body.ill.fill(0); }
static void first()
{
	Town t;
	t.start(D, C, 4, Folk::Kor, 0, 1);
	const int wood = D.good("odun"), stone = D.good("tas");
	put(t, stone, 60, { t.land.hearthX - 1.5f, t.land.hearthY + 1.5f });
	put(t, wood, 60, { t.land.hearthX - 1.5f, t.land.hearthY + 3.5f });
	const float w0 = total(t, wood), b0 = burnt(t), s0 = total(t, stone);
	const int a = build(t, "kor_ev1"), b = build(t, "kor_ev1"), store = build(t, "ambar");
	WANT(a >= 0 && b >= 0 && store >= 0);
	WANT(t.store[size_t(wood)] == w0);                                         // giving an order costs nothing yet
	double done = 0;
	for (int m = 0; m < 3 * 1440; ++m)
	{
		well(t);
		t.tick(1. / 1440);
		if (m % 60 == 0) sound(t);
		if (!done && t.building(a)->done && t.building(b)->done) done = t.day;
	}
	std::printf("two houses stand after %.1f hours, the storehouse is %s\n", (done - .25) * 24, t.building(store)->done ? "done" : "not done");
	WANT(done && done < 1.2); WANT(t.building(store)->done);
	const float cost = 2 * D.buildings[size_t(D.building("kor_ev1"))].cost[0].n + D.buildings[size_t(D.building("ambar"))].cost[0].n;
	const float left = total(t, wood), gone = w0 - cost - left, ate = burnt(t) - b0;
	WANT(gone > ate * .8f && gone < ate * 1.4f + .1f);                         // the fires, and nobody else; they get some brushwood, too
	WANT(std::fabs(total(t, stone) - (s0 - 2 * 8 - 12)) < .1f);
	// What lay about lies in the storehouse now.
	WANT(lies(t, store) > 40);
	// Taken down again, it is all there.
	t.remove(a);
	WANT(std::fabs(total(t, wood) - left - 12) < .1f);
	sound(t);
}
/** Of three houses the one laid last stands first when the Keeper says so, and the first last. */
static void firstOfAll()
{
	Town t;
	t.start(D, C, 4, Folk::Kor, 1, 1);
	const Spot by{ t.land.hearthX - 1.5f, t.land.hearthY + 1.5f };
	put(t, D.good("odun"), 60, by); put(t, D.good("tas"), 8, by);              // the stone is enough for one of them
	const int ids[3] = { build(t, "kor_ev1"), build(t, "kor_ev1"), build(t, "kor_ev1") };
	WANT(ids[0] >= 0 && ids[1] >= 0 && ids[2] >= 0 && t.ask(ids[2], 0, 2).empty() && t.ask(ids[0], 0, 0).empty());
	int up[3] = {}, n = 0;
	for (int m = 0; m < 1440 * 6 && n < 3; ++m)
	{
		well(t);
		t.tick(1. / 1440);
		for (int k = 0; k < 3; ++k) if (!up[k] && t.building(ids[k])->built >= 1) up[k] = ++n, std::printf("house %d stands after %.1f hours\n", k, m / 60.);
	}
	WANT(up[2] == 1 && up[0] == 3);
	WANT(t.building(ids[2])->urgency == 1);                                    // and its work is no more urgent than any other
}
/** An oven bakes what is brought to it, by those who were asked. */
static void shop()
{
	Town t;
	t.start(D, C, 4, Folk::Kor, 1, 1);
	const int store = build(t, "ambar", true), oven = build(t, "kor_firin", true), bread = D.good("ekmek"), barley = D.good("arpa");
	WANT(store >= 0 && oven >= 0);
	put(t, barley, 10, middleOf(t, store), store); put(t, D.good("su"), 10, middleOf(t, store), store);
	float had;
	WANT(t.ask(oven, 2, 2).empty() && !t.ask(store, 2, 1).empty() && !t.ask(9999, 1, 1).empty());
	put(t, barley, 20, middleOf(t, store), store); put(t, D.good("su"), 12, middleOf(t, store), store);
	had = total(t, barley);
	for (int m = 0; m < 1440; ++m)
	{
		well(t);
		t.tick(1. / 1440);
		if (m % 60 == 0) sound(t);
	}
	WANT(t.building(oven)->people.size() == 2);
	// What the Count is told is an hour at the oven; half of a working day goes in fetching grain, water and wood, and the oven is to be lit first.
	const float hour = usesAnHour(t, *t.building(oven), barley);
	std::printf("the oven is said to take %.2f loads of barley an hour, and took %.1f in a day\n", hour, had - total(t, barley));
	WANT(had - total(t, barley) > hour * 3 && had - total(t, barley) < hour * 13);
	const float baked = total(t, bread) ;
	std::printf("two at the oven bake %.1f loads of bread on the first day\n", baked);
	WANT(baked >= 3); WANT(std::fabs(had - total(t, barley) - baked / 1.5f - (t.building(oven)->busy ? 1 : 0)) < .1f);
	t.ask(oven, 0, 1);
	for (int m = 0; m < 60; ++m) t.tick(1. / 1440);
	WANT(t.building(oven)->people.empty());
}
/** A river between: nobody swims for a load of wood. */
static void apart()
{
	Town t;
	t.start(D, C, 7, Folk::Kor, 0, 1);
	const int wood = D.good("odun"), here = t.walk.piece({ t.people[0].x, t.people[0].y });
	Spot far{};
	for (int i = 0; i < MapSize * MapSize; ++i) if (const Spot s{ float(i % MapSize) + .5f, float(i / MapSize) + .5f }; t.walk.open(int(s.x), int(s.y)) && t.walk.piece(s) != here) far = s;
	if (far.x <= 0) return;
	spend(t, wood, 1000, far);
	put(t, wood, 50, far);
	build(t, "kor_ev1");
	for (int m = 0; m < 600; ++m) t.tick(1. / 1440);
	WANT(lies(t, t.buildings.back().id, wood) == 0);
}
/** A tree in the snow: split where it lies as long as there is no saw, sawn by two in the yard, and from autumn on planks and a sledge that takes three loads at once. */
static void timber()
{
	const int logs = D.good("tomruk"), wood = D.good("odun"), planks = D.good("tahta"), sledge = D.good("kizak");
	Town t;
	t.start(D, C, 4, Folk::Kor, 0, 1);
	const Spot out = t.walk.ground({ t.land.hearthX + 13.5f, t.land.hearthY + 5.5f });
	auto all = [&] { return total(t, logs) + total(t, wood) + total(t, planks) + total(t, sledge); };
	auto run = [&](int minutes, bool snow, auto each) { for (int m = 0; m < minutes; ++m) { well(t); if (snow) std::fill(t.fields.snow.begin(), t.fields.snow.end(), .3f); t.tick(1. / 1440); each(); if (m % 60 == 0) sound(t); } };
	put(t, logs, 6, out, -1, 1, .9f);
	t.walk.cost[size_t(Land::at(int(out.x), int(out.y)))] = 60; ++t.walk.version;                   // a tree has grown up again over them
	const float before = all();
	run(660, false, [] {});
	std::printf("an axe leaves %.2f of 6 loads of logs after a day\n", total(t, logs));
	WANT(total(t, logs) < 1); WANT(total(t, planks) == 0);
	WANT(std::fabs(all() - before) < 3);                                       // the fires may have had some of it; nothing else has
	t.day = 11 + 7. / 24;                                                      // autumn
	const int yard = build(t, "kor_odunluk", true);
	WANT(yard >= 0);
	put(t, logs, 12, out, -1, 1, .9f);
	int two = 0;
	run(2 * 1440, false, [&] { two = std::max(two, doing(t, Do::Split, yard)); });
	std::printf("two days at the saw: %.2f loads of logs left, %.2f of planks, %.0f sledges\n", total(t, logs), total(t, planks), total(t, sledge));
	WANT(two == 2); WANT(total(t, sledge) == std::ceil(float(t.people.size()) / 8)); WANT(total(t, logs) < .1f);
	put(t, D.good("tas"), 12, out);
	put(t, D.good("tas"), 12, out);
	t.day = std::floor(t.day) + 8. / 24;
	const int store = build(t, "ambar", true);
	for (int m = 0; m < 480 && std::none_of(t.people.begin(), t.people.end(), [](const Person& p) { return p.sledge && p.load.n > 1.5f; }); ++m) run(1, true, [] {});
	Town u;                                                                    // a save in the middle of it goes on the same
	WANT(u.load(D, C, t.save())); WANT(u.save() == t.save());
	WANT(std::any_of(u.people.begin(), u.people.end(), [](const Person& p) { return p.sledge && p.load.n > 1.5f; }));
	for (int m = 0; m < 200; ++m) for (Town* x : { &t, &u }) { std::fill(x->fields.snow.begin(), x->fields.snow.end(), .3f); x->tick(1. / 1440); }
	WANT(u.save() == t.save());
	int drawn = 0;
	float most = 0, bare = 0;
	run(480, true, [&]
	{
		int now = 0;
		for (const Person& p : t.people) { now += p.sledge; if (p.sledge) most = std::max(most, p.load.n / bears(p)); else if (p.load.good == D.good("tas")) bare = std::max(bare, p.load.n / bears(p)); }
		drawn = std::max(drawn, now);
	});
	std::printf("up to %d sledges are drawn over the snow, with %.1f times what a back bears; %.1f of 24 loads of stone are in\n", drawn, most, lies(t, store, D.good("tas")));
	WANT(drawn > 0 && drawn <= int(t.store[size_t(sledge)])); WANT(most > 2.9f && most < 4); WANT(bare < 1.01f); WANT(lies(t, store, D.good("tas")) > 6);
}
/** The nearest trees that can be felled, so many, as a wood with so many hands. */
static int woodOf(Town& t, size_t trees, int hands)
{
	const Spot home{ t.land.hearthX + 2.5f, t.land.hearthY + 2.5f };
	std::map<float, int> near;
	for (const Plant& p : t.land.plants) if (const Spot s{ p.x, p.y }; !p.gone && tree(p) && t.walk.piece(t.walk.ground(s)) == t.walk.piece(home)) if (const float d = std::hypot(s.x - home.x, s.y - home.y); d > 8) near[d] = int(Land::at(int(p.x), int(p.y)));
	std::vector<int> tiles;
	for (const auto& [d, tile] : near) if (tiles.size() < trees) tiles.push_back(tile);
	WANT(t.draw(YardKind::Wood, tiles).empty());
	const int id = t.yards.back().id;
	WANT(t.ask(id, hands, 1).empty());
	return id;
}
/** A Wood Yard never costs firewood: what is felled is split, whether there is a saw or not, and logs that nobody carries to it don't keep the next tree standing. */
static void sawOrNone()
{
	const int logs = D.good("tomruk"), wood = D.good("odun");
	for (uint32_t seed : { 2u, 3u })
	{
		float has[2][2];
		for (int saw = 0; saw < 2; ++saw)
		{
			Town t;
			t.start(D, C, seed, Folk::Kor, 0, 1);
			woodOf(t, 30, 8);
			if (saw) WANT(build(t, "kor_odunluk", true) >= 0);
			for (int m = 0; m <= 3 * 1440 + 360; ++m) { well(t); t.tick(1. / 1440); if (m == 360) has[saw][0] = total(t, wood); }
			has[saw][1] = total(t, wood);
		}
		std::printf("seed %u: %.0f loads of firewood on the first noon without a Wood Yard, %.0f with one; three days later %.0f and %.0f\n", seed, has[0][0], has[1][0], has[0][1], has[1][1]);
		for (int k = 0; k < 2; ++k) WANT(has[1][k] > .85f * has[0][k]);
	}
	Town t;                                                                    // logs of old woods all over the valley, a new wood, and everybody else has a post: day 48 of a careful town
	t.start(D, C, 2, Folk::Kor, 0, 1);
	WANT(build(t, "kor_odunluk", true) >= 0);
	const int id = woodOf(t, 14, 3), had = standing(t, *t.yard(id));
	int heaps = 0;
	for (int k = 0; heaps < 14 && k < 400; ++k)
		if (const Spot s = t.walk.ground({ t.land.hearthX + 2.5f + float(24 + k % 14) * std::cos(float(k)), t.land.hearthY + 2.5f + float(24 + k % 14) * std::sin(float(k)) }); t.walk.piece(s) == t.walk.piece({ t.people[0].x, t.people[0].y })) put(t, logs, 3, s, -1, 1, .2f), ++heaps;
	WANT(heaps == 14);
	for (Person& p : t.people) if (p.id % 3) p.stage = Stage::Child;            // few hands are free to carry
	for (int m = 0; m < 2 * 1440; ++m) well(t), t.tick(1. / 1440);
	std::printf("42 loads of logs far off: %d of %d trees still stand after two days, %.0f loads of logs lie about\n", standing(t, *t.yard(id)), had, total(t, logs));
	WANT(standing(t, *t.yard(id)) < had);
}
/** Who was in the woods until the evening brings firewood home, when it lies by them and there is too little at the hearth. */
static void emptyHands()
{
	const int wood = D.good("odun");
	Town t;
	t.start(D, C, 4, Folk::Kor, 0, 1);
	WANT(build(t, "ocak", true) >= 0);
	const Spot hearth{ t.land.hearthX + 2.5f, t.land.hearthY + 2.5f };
	auto beside = [&] { float n = 0; for (const Pile& q : t.piles) if (q.good == wood && std::hypot(q.x - hearth.x, q.y - hearth.y) <= 14) n += q.n; return n; };
	for (const Pile& q : std::vector<Pile>(t.piles)) if (D.goods[size_t(q.good)].burns > 0) take(t, q.id, q.n);
	Spot far{ -1, -1 };
	for (int k = 0; k < 64 && far.x < 0; ++k)
		if (const Spot s{ hearth.x + 36 * std::cos(float(k) * .0982f), hearth.y + 36 * std::sin(float(k) * .0982f) }; Land::inside(int(s.x), int(s.y)) && t.walk.open(int(s.x), int(s.y)) && t.walk.piece(s) == t.walk.piece({ t.people[0].x, t.people[0].y })) far = s;
	WANT(far.x > 0);
	put(t, wood, 40, far);
	t.day = 6 + 21.5 / 24;
	for (Person& p : t.people) p.x = far.x, p.y = far.y, p.body.rested = .2f;
	for (int m = 0; m < 600; ++m) { for (Person& p : t.people) p.body.fed = p.body.watered = p.body.warm = 1, p.body.ate = t.day; t.tick(1. / 1440); }
	std::printf("twenty-four come home from the woods in the evening: %.1f loads of firewood beside the hearth in the morning\n", beside());
	WANT(beside() > 8);
}
/** Four hundred at work, on the clock. Only the build without sanitizers says something about the pace (tools/pace.sh does the same for the calm game). */
static void many(int people, uint32_t seed = 4)
{
	Town t;
	t.start(D, C, seed, Folk::Kor, 0, 1);
	const Spot m{ t.land.hearthX + 2.5f, t.land.hearthY + 6.5f };
	while (int(t.people.size()) < people) { Household* h = &t.households[t.people.size() % t.households.size()]; arrive(t, t.people.size() % 5 ? Stage::Grown : Stage::Child, h->id, { m.x + float(t.people.size() % 7) - 3, m.y }); }
	for (const char* d : { "ambar", "kor_odunluk", "kor_firin", "kor_sarnic" }) build(t, d, true);
	for (int i = 0; i < people / 8; ++i) build(t, i % 9 == 8 ? "ambar" : "kor_ev1", i % 3 == 0);
	for (const Building& b : t.buildings) if (t.def(b).id == "kor_firin") t.ask(b.id, 3, 2);
	// Work without end: every hour somebody has cut wood and broken stone somewhere, and houses are ordered as long as there is room.
	auto more = [&](int n) { for (int i = 0; i < n; ++i) put(t, D.good(i % 2 ? "odun" : "tas"), 2, { m.x + t.dice.between(-22, 22), m.y + t.dice.between(-22, 22) }); };
	more(people * 2);
	put(t, D.good("arpa"), 60, m); put(t, D.good("su"), 60, m);
	double sum = 0, worst = 0;
	int n = 0, noon = 0, busy = 0, slow = 0;
	for (int k = 0; k < 2 * 1440; ++k)
	{
		if (k % 60 == 0)                                                       // they eat, drink and sleep, but none of them freezes for want of a house
		{
			for (Person& p : t.people) p.body.warm = 1, p.body.ill.fill(0);
			if (k % 480 == 0) put(t, D.good("arpa"), float(people) * .3f, m), put(t, D.good("su"), float(people) * .3f, m);
		}
		const double from = clockMs();
		t.tick(1. / 1440);
		const double ms = clockMs() - from;
		sum += ms; worst = std::max(worst, ms); ++n; slow += ms > 4;
		if (k % 60 == 0 && t.hour() > 7 && t.hour() < 18) { more(people); build(t, "kor_ev1"); for (const Person& p : t.people) busy += p.task.what != Do::None, ++noon; }
		if (k % 60 == 0) kept(t);
		if (k % 240 == 0) sound(t);
	}
	int done = 0;
	for (const Building& b : t.buildings) done += b.done;
	std::printf("%d people, %d of %d buildings done, %zu heaps, %d%% have something to do by day: a minute takes %.3f ms, at worst %.1f, %d of %d above 4\n", int(t.people.size()), done, int(t.buildings.size()), t.piles.size(), 100 * busy / std::max(1, noon), sum / n, worst, slow, n);
}
/** Houses wall to wall around the hearth: some place is refused before anybody is shut in, and whoever is shut in all the same climbs out. */
static void wallToWall()
{
	for (const uint32_t seed : { 3u, 4u, 5u })
	{
		Town t;
		t.start(D, C, seed, Folk::Kor, int(seed % 3), 1);
		WANT(t.place(D.building("ocak"), t.land.hearthX, t.land.hearthY, 0).empty());
		int stand = 0, no = 0, apart = 0;
		const int home = D.building("kor_ev1");
		for (int r = 3; r < 14; ++r) for (int y = t.land.hearthY + 1 - r; y <= t.land.hearthY + 1 + r; ++y) for (int x = t.land.hearthX + 1 - r; x <= t.land.hearthX + 1 + r; ++x)
		{
			if (std::string why = t.place(home, x, y, 0); why.empty()) ++stand; else { no += why.find("last way") != std::string::npos; continue; }
			const int all = t.walk.piece(peopleDoor(t, t.buildings[0]));
			for (const Building& b : t.buildings) apart += t.walk.piece(peopleDoor(t, b)) != all;
			for (const Person& p : t.people) apart += t.walk.piece({ p.x, p.y }) != all;
		}
		std::printf("seed %u: %d houses wall to wall, %d places refused\n", seed, stand, no);
		WANT(stand > 20 && no > 0 && apart == 0);
	}
	Town t;
	t.start(D, C, 4, Folk::Kor, 0, 1);
	const int x = int(t.people[0].x), y = int(t.people[0].y), who = t.people[0].id;
	for (int b = y - 1; b <= y + 1; ++b) for (int a = x - 1; a <= x + 1; ++a) if (a != x || b != y) t.walk.cost[Land::at(a, b)] = 60;
	++t.walk.version;
	WANT(t.walk.shut({ t.people[0].x, t.people[0].y }));
	WANT(give(t, *t.person(who), { .what = Do::Talk, .x = float(x) + 5.5f, .y = float(y) + .5f, .hours = 1 }));
	for (int m = 0; m < 60; ++m) t.tick(1. / 1440);
	WANT(!t.walk.shut({ t.person(who)->x, t.person(who)->y }));
}
/** A stream beside the hearth, dry in two places, and a house stands in the near one: to the hearth and away from it people wade at the same price. Where it is deep, by nature or in a flood, all go round. */
static void across()
{
	Town t;
	t.start(D, C, 4, Folk::Kor, 0, 1);
	WANT(t.place(D.building("ocak"), t.land.hearthX, t.land.hearthY, 0).empty());
	const int x = t.land.hearthX + 9, y = t.land.hearthY + 1, home = t.buildings[0].id;
	auto stream = [&](float deep)
	{
		for (int b = y - 40; b <= y + 40; ++b) for (int a = x; a <= x + 3; ++a) if (Land::inside(a, b)) t.land.height[size_t(b) * (MapSize + 1) + size_t(a)] = (b >= y && b <= y + 3) || (b >= y - 24 && b <= y - 20) ? .06f : -deep;
		look(t);
	};
	auto way = [&](bool back, bool map)
	{
		const Spot wood = t.walk.ground({ float(x) + 7.5f, float(y) + 1.5f }), door = peopleDoor(t, t.buildings[0]), from = back ? wood : door, to = back ? door : wood;
		float n = 0; Spot was = from;
		for (const Spot& s : map ? t.walk.along(t.walk.around(home, door), !back, from, to) : t.walk.find(from, to)) n += std::hypot(s.x - was.x, s.y - was.y), was = s;
		return n;
	};
	auto all = [&](const char* what, float least, float most)
	{
		std::printf("%s: %.0f steps out and %.0f back, by the map of the hearth %.0f and %.0f\n", what, way(false, false), way(true, false), way(false, true), way(true, true));
		for (const bool back : { false, true }) for (const bool map : { false, true }) WANT(way(back, map) > least && way(back, map) < most);
	};
	stream(.3f);
	all("a dry gap", 8, 25);
	const int ember = D.building("kor_ev1");
	WANT(t.longer(ember, x, y, 0).empty());                                       // one wades past it
	stream(2);
	WANT(t.longer(ember, x, y, 0).find("closes the short way") != std::string::npos && t.longer(ember, x + 5, y, 0).empty());
	std::printf("%s\n", t.longer(ember, x, y, 0).c_str());
	stream(.3f);
	WANT(t.place(ember, x, y, 0).empty());
	stream(.3f);
	all("a house in it", 8, 30);
	stream(2);
	all("deep water", 45, 200);
	stream(.3f);
	for (int b = 0; b < MapSize; ++b) for (int a = 0; a < MapSize; ++a) if (t.land.wet(a, b)) t.fields.water[Land::at(a, b)] = .8f;
	look(t);
	all("a flood", 45, 200);
	for (int h = 0; h < 48; ++h) t.tick(1 / 24.);
	all("the flood is over", 8, 30);
}
/** Saved in the middle of it, loaded again: everybody goes on as if nothing had been. */
static void goesOn()
{
	Town t, u;
	t.start(D, C, 9, Folk::Kor, 1, 1);
	put(t, D.good("tas"), 40, { t.land.hearthX - 1.5f, t.land.hearthY + 1.5f });
	put(t, D.good("odun"), 40, { t.land.hearthX - 1.5f, t.land.hearthY + 3.5f });
	const int oven = build(t, "kor_firin", true);
	build(t, "ambar", true); build(t, "kor_ev1"); build(t, "kor_ev1"); build(t, "kor_ev1");
	t.ask(oven, 2, 1);
	for (int m = 0; m < 150; ++m) t.tick(1. / 1440);
	int under = 0;
	for (const Person& p : t.people) under += p.load.n > 0;
	WANT(under > 0);
	WANT(u.load(D, C, t.save()));
	if (const std::string x = t.save(), y = u.save(); x != y)
	{
		const size_t i = size_t(std::mismatch(x.begin(), x.end(), y.begin(), y.end()).first - x.begin());
		std::printf("saved: ...%s\nagain: ...%s\n", x.substr(i < 150 ? 0 : i - 150, 300).c_str(), y.substr(i < 150 ? 0 : i - 150, 300).c_str()); ++Wrong;
	}
	for (int m = 0; m < 1500; ++m) { t.tick(1. / 1440); u.tick(1. / 1440); if (m % 100 == 0 && u.save() != t.save()) { std::printf("not the same after %d minutes\n", m); ++Wrong; break; } }
}
/** A worn roof is seen to; what is left in the rain is damp and goes bad sooner; tools speed things up. */
static void rest()
{
	Town t;
	t.start(D, C, 4, Folk::Kor, 0, 1);
	const int house = build(t, "kor_ev1", true), store = build(t, "ambar", true), found = D.good("mantar");      // mushrooms: nobody finds any in spring
	t.building(house)->wear = .5f;
	put(t, found, 2, middleOf(t, store), store);
	for (int m = 0; m < 4 * 1440; ++m) t.trust = 100, t.tick(1. / 1440);    // without trust they would hide some
	WANT(t.building(house)->wear <= .25f);
	WANT(t.store[size_t(found)] == 0);
	WANT(std::any_of(t.causes.begin(), t.causes.end(), [](const Cause& c) { return c.key == "spoiled"; }));
}
/** A winter morning, the hearth is out. Nobody who is parched lights it before drinking; people who have had nothing to eat for two days light it all the same. */
static void needs()
{
	for (const bool parched : { true, false })
	{
		Town t;
		t.start(D, C, 4, Folk::Kor, 0, 1);
		t.day = 17 + 9.9 / 24;
		for (int m = 0; m < 12; ++m) well(t), t.tick(1. / 1440);               // over the full hour: only then a fire knows how it should burn
		if (!parched) for (int g = 0; g < int(D.goods.size()); ++g) if (D.goods[size_t(g)].portions > 0 && g != D.good("su")) spend(t, g, 1000, { 64, 64 });
		for (Person& p : t.people) { drop(t, p); p.body.rested = p.body.warm = 1; p.body.ate = t.day - (parched ? 0 : 2); p.body.fed = parched ? 1 : .3f; p.body.watered = parched ? 0 : 1; }
		t.fires[0].state = FireAt::Out; t.fires[0].asked = true;
		int lit = 0, dry = 0, m = 0;
		for (; m < 90 && !lit; ++m)
		{
			t.tick(1. / 1440);
			for (const Person& p : t.people) if (p.task.what == Do::Light) { ++lit; dry += p.body.watered < .1f; WANT(p.task.urgency == 2); }
		}
		std::printf("the hearth is out and all are %s: after %d minutes %d light it, %d of them parched\n", parched ? "parched" : "hungry", m, lit, dry);
		WANT(lit > 0 && dry == 0);
	}
	// The wood of a building site is for its walls, until there is no other: then the hearth gets it.
	Town t;
	t.start(D, C, 4, Folk::Kor, 0, 1);
	const int house = build(t, "kor_ev1", false), wood = put(t, D.good("odun"), 3, middle(t, *t.building(house)), house), stone = put(t, D.good("tas"), 3, middle(t, *t.building(house)), house);
	WANT(promised(t, wood) == 3 && promised(t, stone) == 3);
	for (Pile& p : t.piles) if (p.building != house && D.goods[size_t(p.good)].burns > 0) p.n = .1f;
	WANT(promised(t, wood) == 0 && promised(t, stone) == 3);
	t.day = 17 + 9.9 / 24;
	t.fires[0].fuel = .2f;
	int told = 0;
	std::string said;
	for (int m = 0; m < 1440; ++m)
	{
		well(t);
		for (Pile& p : t.piles) if (p.building != house && D.goods[size_t(p.good)].burns > 0) p.n = std::min(p.n, .1f);      // and nobody finds any
		t.tick(1. / 1440);
	}
	for (const Notice& n : t.notices) if (n.title == "The last wood") ++told, said = n.text;
	std::printf("the fires took %.1f of 3 loads from the building site; told %d times: %s\n", 3 - lies(t, house, D.good("odun")), told, said.c_str());
	WANT(told == 1 && lies(t, house, D.good("odun")) < 2.5f && lies(t, house, D.good("tas")) >= 3);
}
/** Three are on the way to one heap when somebody else takes from it, and when it goes bad: whoever would come for nothing does not go on walking there. */
static void heard()
{
	Town t;
	t.start(D, C, 4, Folk::Kor, 0, 1);
	const Spot far = t.walk.ground({ t.land.hearthX + 18.5f, t.land.hearthY + 6.5f });
	const int fish = D.good("balik"), heap = put(t, fish, 1.2f, far);
	std::vector<int> three;
	for (const Person& p : t.people) if (p.stage == Stage::Grown && three.size() < 3) three.push_back(p.id);
	auto going = [&] { int n = 0; for (int id : three) n += t.person(id)->task.pile == heap; return n; };
	for (int id : three) WANT(give(t, *t.person(id), { .what = Do::Eat, .pile = heap, .n = .4f, .hours = 1 }));
	WANT(going() == 3 && promised(t, heap) > 1.19f);
	take(t, heap, .5f);                                                        // .7 are left: for one, and for one who comes back with a little less
	kept(t); WANT(going() == 2);
	pile(t, heap)->fresh = 0;
	goodsHour(t);
	kept(t); WANT(!pile(t, heap) && going() == 0);
	t.tick(1. / 1440);
	for (int id : three) WANT(t.person(id)->task.pile != heap);
}
/** Whoever fishes or draws water at the bank looks at the water, not inland. */
static void bank()
{
	int all = 0, at = 0;
	for (uint32_t seed : { 3u, 4u, 5u })
	{
		Town t;
		t.start(D, C, seed, Folk::Kor, 0, 1);
		for (int m = 0; m < 3 * 1440; ++m)
		{
			t.tick(1. / 1440);
			if (m % 5 == 0) for (const Person& p : t.people)
			{
				if (!p.task.there || p.task.place >= 0 || (p.task.what != Do::Fish && p.task.what != Do::Draw)) continue;
				bool sees = false;
				for (float far = .25f; far < 4; far += .25f) { const int x = int(p.x + far * std::cos(p.face / 57.29578f)), y = int(p.y + far * std::sin(p.face / 57.29578f)); sees |= Land::inside(x, y) && t.land.wet(x, y); }
				++all, at += sees;
			}
		}
	}
	std::printf("%d of %d at the bank look at the water\n", at, all);
	WANT(all > 50 && at == all);
}
int main(int n, char** a)
{
	D = readData(a[1]);
	C.read(D);
	if (n > 2) return many(std::atoi(a[2]), n > 3 ? uint32_t(std::atoi(a[3])) : 4), Wrong != 0;      // one size, for a profile
	first(); firstOfAll(); shop(); apart(); wallToWall(); across(); goesOn(); rest(); timber(); sawOrNone(); emptyHands(); bank(); needs(); heard(); for (uint32_t s : { 1u, 2u, 3u, 5u }) many(60, s);
	many(120);
#ifndef __SANITIZE_ADDRESS__
	many(400); many(1000);
#endif
	return Wrong != 0;
}
#endif
