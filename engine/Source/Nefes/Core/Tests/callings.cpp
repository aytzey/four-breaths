#ifdef NEFES_TESTS
#include "Test.h"
#include "../Calling.h"
#include "../Elements.h"
#include "../Goods.h"
#include "../People.h"
#include "../Story.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <functional>
#include <numeric>
using namespace nefes;

/** Calling: every one of the twelve does what docs/CALLING.md says, says why not, can be taken back, and is in the save. */
static Defs D;
static Craft C;
using Way = std::vector<Spot>;
static void run(Town& t, double days) { for (int i = 0, n = int(days * 1440 + .5); i < n; ++i) t.tick(1. / 1440); }
static int one(const char* id) { for (size_t i = 0; i < D.callings.size(); ++i) if (D.callings[i].id == id) return int(i); return -1; }
static void fresh(Town& t, uint32_t seed, float hour = 10)
{
	t.start(D, C, seed);
	for (float& s : t.store) s = 200;
	std::fill(t.openBuildings.begin(), t.openBuildings.end(), uint8_t(1));
	for (Known& k : t.callings) k.known = true;
	t.day = 2 + hour / 24;
}
static void rested(Town& t) { for (Known& k : t.callings) k.ready = 0; }
/** The first place from the middle outwards that `good` likes. */
static bool spiral(const Town& t, Spot& s, const std::function<bool(int, int)>& good)
{
	float best = 1e9f;
	for (int y = 2; y < MapSize - 2; ++y) for (int x = 2; x < MapSize - 2; ++x) if (const float d = std::hypot(float(x) - 64, float(y) - 64); d < best && good(x, y)) best = d, s = { x + .5f, y + .5f };
	(void)t;
	return best < 1e9f;
}
static bool meadow(const Town& t, int x, int y, int r)
{
	for (int b = y - r; b <= y + r; ++b) for (int a = x - r; a <= x + r; ++a) if (!Land::inside(a, b) || t.land.wet(a, b) || t.taken[Land::at(a, b)] >= 0 || t.path[Land::at(a, b)] || t.land.steep(a, b) > .8f) return false;
	return true;
}
static int build(Town& t, const char* id, float ax, float ay)
{
	const int d = D.building(id);
	float best = 1e9f; int bx = 0, by = 0;
	for (int y = 2; y < MapSize - 8; ++y) for (int x = 2; x < MapSize - 8; ++x) if (const float m = std::hypot(float(x) - ax, float(y) - ay); m < best && t.mayPlace(d, x, y, 0).empty()) best = m, bx = x, by = y;
	if (best > 1e8f || !t.place(d, bx, by, 0).empty()) { std::printf("no place for %s\n", id); ++Wrong; return -1; }
	return t.buildings.back().id;
}
struct Look { std::vector<float> height; std::vector<uint8_t> path, pond, gone; std::vector<float> cost; bool operator==(const Look&) const = default; };
static Look lookOf(const Town& t)
{
	Look g{ t.land.height, t.path, t.land.pond, {}, t.walk.cost };
	for (size_t i = 0; i < t.land.plants.size(); ++i) if (i < t.land.wildPlants || !t.land.plants[i].away) g.gone.push_back(t.land.plants[i].gone);
	return g;
}
#define SAYS(a) do { const std::string no_ = (a); if (no_.empty()) { std::printf("%s:%d: goes, but should not: %s\n", __FILE__, __LINE__, #a); ++Wrong; } else if (no_.size() > 80 || no_.back() != '.') { std::printf("%s:%d: not a line for the player: %s\n", __FILE__, __LINE__, no_.c_str()); ++Wrong; } } while (0)
#define GOES(a) do { const std::string no_ = (a); if (!no_.empty()) { std::printf("%s:%d: %s: %s\n", __FILE__, __LINE__, #a, no_.c_str()); ++Wrong; } } while (0)

static void rules()
{
	Town t;
	t.start(D, C, 1);
	const Way hearth{ { 64.5f, 69 } };
	SAYS(t.mayCall(-1, {})); SAYS(t.mayCall(99, {}));
	for (int i = 0; i < 12; ++i) { SAYS(t.mayCall(i, {})); SAYS(t.call(i, hearth)); }
	const int warm = one("sicak_eller"), spring = one("kucuk_pinar"), salt = D.good("tuz");
	t.callings[size_t(warm)].known = t.callings[size_t(spring)].known = true;
	GOES(t.mayCall(warm, {})); SAYS(t.call(warm, {})); SAYS(t.mayCall(warm, { { -3, 5 } })); SAYS(t.mayCall(warm, { { NAN, 5 } }));
	SAYS(t.mayCall(spring, {}));                                           // no salt in the first hour
	t.store[size_t(salt)] = 3; GOES(t.mayCall(spring, {}));
	GOES(t.call(warm, hearth)); SAYS(t.mayCall(warm, {})); SAYS(t.call(warm, hearth));
	t.day += 44. / 360; SAYS(t.mayCall(warm, {})); t.day += 2. / 360; GOES(t.mayCall(warm, {}));
	SAYS(t.uncall(12345)); SAYS(t.uncall(t.called.at(0).id));              // warmth is no change of the land
	// Asked every frame, with a stroke in the hand.
	fresh(t, 1);
	Way line; for (int i = 0; i < 32; ++i) line.push_back({ 50 + i * .5f, 72 + (i % 5) * .3f });
	const auto a = std::chrono::steady_clock::now();
	for (int k = 0; k < 100; ++k) for (int i = 0; i < 12; ++i) t.mayCall(i, line);
	std::printf("mayCall with a stroke of 32 points: %.3f ms\n", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count() / 1200);
}
/** The lesson on the meadow: no field, no snow, only the hearth and the pond. */
static void lesson()
{
	Town t;
	t.start(D, C, 7);           // places by number are those of the valley that was composed by hand
	run(t, .01);
	const int warm = one("sicak_eller"), draw = one("su_cek");
	t.callings[size_t(warm)].known = t.callings[size_t(draw)].known = true;
	const Person& p = t.people[0];
	const float was = p.needs[3], joy = p.joy;
	GOES(t.call(warm, { { p.x + 1, p.y + 1 }, { p.x - 1, p.y } }));
	WANT(p.needs[3] > was + .3f && p.joy > joy); WANT(t.called.size() == 1 && t.called[0].person == -1 && t.called[0].folk == Folk::Kor && t.called[0].until > t.day);
	t.story.set("used", Json::object().set("su_cek", 1));                  // or the first water is thanked for with a present
	const float before = t.store[size_t(D.good("su"))];
	SAYS(t.mayCall(draw, { { 70, 70 } })); GOES(t.mayCall(draw, { { 80, 62 } })); SAYS(t.call(draw, { { 80, 62 } }));
	GOES(t.call(draw, { { 80, 62 }, { 74, 63 }, { 67, 64 } }));
	WANT(t.store[size_t(D.good("su"))] == before + 6);
	// An elder shows one, known or not.
	const int id = t.people[1].id, still = one("durgun_su");
	callingShow(t, id, still); callingShow(t, t.people[2].id, one("tas_kaldir")); callingShow(t, 999, 0); callingShow(t, id, 77);
	bool seen = false, stands = false;
	for (int m = 0; m < 400; ++m)
	{
		t.tick(1. / 1440);
		for (const Called& c : t.called) if (c.person == id && c.calling == still) { seen = true; stands |= t.person(id)->doing == Doing::Cagiriyor && c.folk == Folk::Akar; }
	}
	WANT(seen); WANT(stands); WANT(!t.callings[size_t(still)].known); WANT(std::none_of(t.called.begin(), t.called.end(), [](const Called& c) { return c.person >= 0 && c.calling >= 0; }));
}
/** One after the other, on the land, and back again. */
static void twelve()
{
	Town t;
	fresh(t, 7);
	Spot s, e;
	auto back = [&](const char* id, const Way& way, const std::function<bool()>& done)
	{
		rested(t);
		const Look was = lookOf(t);
		const int v = t.version;
		GOES(t.mayCall(one(id), way)); GOES(t.call(one(id), way));
		WANT(t.version > v); WANT(!(lookOf(t) == was));
		if (!done()) { std::printf("%s does not do it\n", id); ++Wrong; }
		const int call = t.changed.empty() ? -1 : t.changed.back().id;
		const Town with = t;
		Town again; WANT(again.load(D, C, t.save())); WANT(again.save() == t.save()); WANT(lookOf(again) == lookOf(t));
		GOES(t.uncall(call)); SAYS(t.uncall(call));
		const Look now = lookOf(t);
		if (!(now == was)) { std::printf("%s leaves something behind:%s%s%s%s%s\n", id, now.height == was.height ? "" : " ground", now.path == was.path ? "" : " paths", now.pond == was.pond ? "" : " water", now.gone == was.gone ? "" : " plants", now.cost == was.cost ? "" : " ways"); ++Wrong; }
		WANT(t.callings[size_t(one(id))].ready <= t.day);
		t = with;                                                          // and go on with it
	};
	WANT(spiral(t, s, [&](int x, int y) { return meadow(t, x, y, 3); }));
	const float height = t.land.heightAt(s.x, s.y);
	back("kucuk_pinar", { s }, [&] { return t.land.wet(int(s.x), int(s.y)) && !t.walk.open(int(s.x), int(s.y)) && t.land.pools.back().z < height && t.breath[Land::at(int(s.x), int(s.y))][Water] >= 2; });
	{ const float salt = t.store[size_t(D.good("tuz"))]; const Spot far{ s.x + 2, s.y + 2 }; rested(t); GOES(t.call(one("kucuk_pinar"), { far })); WANT(t.store[size_t(D.good("tuz"))] == salt - 2); GOES(t.uncall(t.changed.back().id)); WANT(t.store[size_t(D.good("tuz"))] == salt); }
	rested(t); SAYS(t.mayCall(one("kucuk_pinar"), { s })); SAYS(t.mayCall(one("kucuk_pinar"), { { 64, 64 } }));

	const Plant* rock = nullptr;
	for (const Plant& p : t.land.plants) if (!p.gone && stone(p) && p.mesh.find("buz") == std::string::npos && std::hypot(p.x - 64, p.y - 64) < 50) { rock = &p; if (spiral(t, e, [&](int x, int y) { return meadow(t, x, y, 0) && std::hypot(x + .5f - p.x, y + .5f - p.y) < 15 && std::hypot(x + .5f - p.x, y + .5f - p.y) > 4; })) break; }
	WANT(rock);
	const Spot from{ rock->x, rock->y };
	SAYS(t.call(one("tas_kaldir"), { from })); if (Spot w; spiral(t, w, [&](int x, int y) { return t.land.wet(x, y) && std::hypot(x + .5f - from.x, y + .5f - from.y) < 23; })) SAYS(t.call(one("tas_kaldir"), { from, w }));
	back("tas_kaldir", { from, e }, [&] { const Plant& p = t.land.plants.back(); return p.x == e.x && p.y == e.y && stone(p) && !p.gone; });
	// Into the store it becomes stone.
	const float stones = t.store[size_t(D.good("tas"))];
	t.land.plants.push_back({ "doga_kaya1", 64.5f, 72, 0, 1 });
	rested(t); GOES(t.call(one("tas_kaldir"), { { 64.5f, 72 }, { 64.5f, 67.5f } })); WANT(t.store[size_t(D.good("tas"))] == stones + 5);
	t.land.plants.back().away = t.land.plants.back().gone = true;

	// Up a slope, everything at the height of its beginning; a house keeps its ground.
	WANT(spiral(t, s, [&](int x, int y) { return meadow(t, x, y, 1) && meadow(t, x + 6, y, 1) && std::fabs(t.land.heightAt(x + 6.5f, y + .5f) - t.land.heightAt(x + .5f, y + .5f)) > 1; }));
	const float level = t.land.heightAt(s.x, s.y);
	back("yerlestir", { s, { s.x + 6, s.y } }, [&] { return std::fabs(t.land.heightAt(s.x + 5, s.y) - level) < .15f; });
	rested(t); SAYS(t.mayCall(one("yerlestir"), { { 64, 64 }, { 65, 64 } })); SAYS(t.mayCall(one("yerlestir"), { { 81, 62 }, { 78, 62 } }));

	WANT(spiral(t, s, [&](int x, int y) { for (int k = 0; k < 9; ++k) if (!meadow(t, x + k, y + k / 2, 0)) return false; return true; }));
	back("adim_tasi", { s, { s.x + 4, s.y + 2 }, { s.x + 8, s.y + 3 } }, [&] { int n = 0; for (uint8_t p : t.path) n += p == 2; return n >= 9 && t.path[Land::at(int(s.x), int(s.y))] == 2; });
	rested(t); SAYS(t.mayCall(one("adim_tasi"), { s, { s.x + 1, s.y + .4f } }));

	const Plant* tree = nullptr;
	for (const Plant& p : t.land.plants) if (!p.gone && !stone(p) && std::hypot(p.x - 64, p.y - 64) < 40 && spiral(t, e, [&](int x, int y) { return meadow(t, x, y, 1) && std::hypot(x - p.x, y - p.y) < 20 && std::hypot(x - p.x, y - p.y) > 6; })) { tree = &p; break; }
	WANT(tree);
	const Spot leaves{ tree->x, tree->y };
	const size_t plants = t.land.plants.size();
	back("tohum_tasi", { leaves, e }, [&] { size_t n = 0; for (size_t i = plants; i < t.land.plants.size(); ++i) n += !t.land.plants[i].gone; return n >= 3; });

	// What only lasts a while.
	const int kiln = build(t, "kor_komur", 80, 82), mill = build(t, "esin_degirmen", 80, 45), field = build(t, "kaya_teras", 45, 45), lamp = build(t, "kor_direk", 78, 78);
	run(t, .1);
	auto over = [&](int id) { const Building& b = *t.building(id); return Way{ { b.x - 1.f, b.y + 1.f }, { b.x + 5.f, b.y + 1.f } }; };
	auto wins = [&](const char* id, int b, const Way& way) { rested(t); const float was = callingBoost(t, *t.building(b)); GOES(t.call(one(id), way)); WANT(was == 1); WANT(callingBoost(t, *t.building(b)) > 1.2f); };
	SAYS(t.mayCall(one("tutustur"), { { 64, 100 }, { 66, 100 } }));
	wins("tutustur", kiln, over(kiln)); wins("taze_esinti", mill, over(mill)); (void)lamp;
	{ const Building& b = *t.building(field); Spot w; float near = 25; for (int y = 0; y < MapSize; ++y) for (int x = 0; x < MapSize; ++x) if (t.land.wet(x, y) && std::hypot(x - b.x, y - b.y) < near) near = std::hypot(float(x - b.x), float(y - b.y)), w = { x + .5f, y + .5f }; wins("su_cek", field, { w, { b.x + 2.f, b.y + 2.f } }); }
	WANT(t.building(kiln)->built >= 1); run(t, 1); WANT(callingBoost(t, *t.building(kiln)) == 1);
	t.day = std::floor(t.day) + .5; rested(t); SAYS(t.mayCall(one("kor_yagmuru"), {}));
	fresh(t, 7, 21.9f); run(t, .01);
	GOES(t.call(one("kor_yagmuru"), { { 64.5f, 70 } }));
	size_t most = 0;
	for (int m = 0; m < 100; ++m) { t.tick(1. / 1440); size_t out = 0; for (const Person& p : t.people) out += !p.inside && p.way.empty() && std::hypot(p.x - 64.5f, p.y - 70) < 10; most = std::max(most, out); }
	WANT(most * 3 >= t.people.size() * 2);
	std::printf("ember rain: %zu of %zu came to look\n", most, t.people.size());
	// The mist goes for a day.
	double foggy = 0;
	for (int k = 6; k < 900 && !foggy; ++k) if (t.skyAt(k / 3. + .1) == Sky::Sis && k % 3 == 1) foggy = k / 3. + .1;
	WANT(foggy > 0); t.day = foggy; t.called.clear(); rested(t); WANT(t.sky() == Sky::Sis);
	GOES(t.call(one("taze_esinti"), { { 60, 72 }, { 66, 72 } })); WANT(t.sky() != Sky::Sis);
	// Somebody turns around.
	rested(t); t.visitor.here = false;
	SAYS(t.mayCall(one("uzak_islik"), { { 64, 70 } }));
	WANT(spiral(t, s, [&](int x, int y) { return !t.land.wet(x, y) && t.land.wet(x + 1, y) && !t.land.pond[Land::at(x + 1, y)]; }));
	GOES(t.call(one("uzak_islik"), { s })); WANT(t.visitor.here); rested(t); SAYS(t.mayCall(one("uzak_islik"), {}));
}
/** A path over the water until noon; it lets nobody down. */
static void ice()
{
	Town t;
	fresh(t, 7, 8);
	// Across the river at the meadow's height: from bank to bank.
	int y = 0, a = 0, b = 0;
	for (y = 44; y < 60; ++y) { for (a = 60; a > 30 && !t.land.wet(a, y); --a) {} for (b = a; b > 20 && t.land.wet(b, y); --b) {} if (a - b > 3 && a - b < 15 && t.walk.open(b, y) && t.walk.open(a + 1, y)) break; }
	WANT(y < 60);
	const Way way{ { a + 1.5f, y + .5f }, { b + .5f, y + .5f } };
	const auto far = [&] { t.walk.left = 100000; float n = 0; const Way w = t.walk.find(way[0], way[1]); Spot at = way[0]; for (Spot s : w) n += std::hypot(s.x - at.x, s.y - at.y), at = s; return n; };
	const std::vector<float> cost = t.walk.cost;
	const Way before = t.walk.find(way[0], way[1]);
	const float was = far();
	SAYS(t.mayCall(one("durgun_su"), { { 64, 70 }, { 66, 70 } })); SAYS(t.mayCall(one("durgun_su"), { { 88, 100 }, { 91, 100 } }));
	GOES(t.call(one("durgun_su"), way));
	std::printf("over the ice %.0f tiles, around it %.0f\n", far(), was);
	WANT(t.walk.cost != cost); WANT(t.walk.open((a + b) / 2, y));
	Person& p = t.people[0];
	p.x = (a + b) / 2 + .5f; p.y = y + .5f; p.way.clear(); p.errand = Person::Stroll; p.until = t.day + 3.9 / 24; p.inside = false;
	WANT(t.feet(p) >= 0);
	Town again; WANT(again.load(D, C, t.save())); WANT(again.walk.cost == t.walk.cost);
	run(t, 3.8 / 24); WANT(!t.called.empty());
	t.person(p.id)->x = (a + b) / 2 + .5f; t.person(p.id)->y = y + .5f; t.person(p.id)->way.clear(); t.person(p.id)->until = t.day + 1;
	run(t, .1);
	WANT(t.called.empty()); WANT(t.walk.cost == cost); WANT(!t.land.wet(int(p.x), int(p.y)) || t.path[Land::at(int(p.x), int(p.y))]);
}
/** Two that meet make their union for a day; three at night, and somebody brings the fourth. */
static void unions()
{
	Town t;
	fresh(t, 7);
	const int house = build(t, "akar_ev1", 72, 74);
	run(t, .2);
	const Building h = *t.building(house);
	const Spot m = middle(t, h);
	const int fire = one("sicak_eller"), air = one("taze_esinti"), water = one("su_cek"), earth = one("yerlestir");
	rested(t);
	GOES(t.call(fire, { { m.x - 2.2f, m.y } })); WANT(t.called.back().unity == Union::None);
	GOES(t.call(air, { { m.x - 5, m.y + 2 }, { m.x + 3, m.y + 2 } }));
	const Called spark = t.called.back();
	WANT(spark.unity == Union::Kivilcim); WANT(std::hypot(spark.met.x - m.x, spark.met.y - m.y) < 6); WANT(t.building(house)->unity == Union::Kivilcim || t.building(house)->unity == Union::Four);
	Town again; WANT(again.load(D, C, t.save())); WANT(again.breath == t.breath);
	run(t, .9); WANT(t.building(house)->unity == Union::Kivilcim || t.building(house)->unity == Union::Four);
	run(t, .2); WANT(t.building(house)->unity == h.unity); WANT(t.called.empty());
	// Too late is two single ones.
	rested(t); GOES(t.call(fire, { m })); run(t, 60. / 360); rested(t); GOES(t.call(air, { { m.x - 5, m.y + 1 }, { m.x + 3, m.y + 1 } })); WANT(t.called.back().unity == Union::None);
	// Night at the pond, with nobody else who calls: an elder remembers.
	for (int callers = 0; callers < 2; ++callers)
	{
		fresh(t, 7, 22);
		run(t, .02);
		if (callers) t.people[2].caller = true, t.people[2].x = 78;
		const float joy = t.calm();
		GOES(t.call(water, { { 80, 62 }, { 74, 62 } })); GOES(t.call(fire, { { 75, 62 } })); WANT(t.called.back().unity == Union::Buhar);
		run(t, 10. / 360);
		const float height = t.land.heightAt(73, 64);
		(void)height; (void)earth;
		GOES(t.call(air, { { 70, 60 }, { 77, 63 } }));
		int four = 0;
		for (int k = 0; k < 400 && !four; ++k) { t.tick(1. / 1440); for (const Called& c : t.called) if (c.unity == Union::Four) { four = c.id; WANT(c.person >= 0 && c.folk == Folk::Kaya); WANT(!callers || c.person == t.people[2].id); } }
		WANT(four); WANT(t.calm() > joy);
		WANT(unionOf(t.breath[Land::at(75, 62)]) == Union::Four);
		// Once a season.
		run(t, 1.2); rested(t);
		GOES(t.call(water, { { 80, 62 }, { 74, 62 } })); GOES(t.call(fire, { { 75, 62 } })); GOES(t.call(air, { { 70, 60 }, { 77, 63 } })); run(t, .1);
		WANT(std::none_of(t.called.begin(), t.called.end(), [](const Called& c) { return c.unity == Union::Four; }));
	}
}
/** Whatever the hand draws: nothing breaks, and what is saved is what there is. */
static void monkey(int steps)
{
	Town t;
	fresh(t, 9);
	Dice dice(4);
	int went = 0, taken = 0;
	std::array<int, 12> each{};
	for (int i = 0; i < steps; ++i)
	{
		if (i % 3 == 0) rested(t);
		if (i % 60 == 0) for (float& s : t.store) s = 300;
		if (i % 7 == 0) t.place(dice.below(int(D.buildings.size())), 35 + dice.below(60), 35 + dice.below(60), dice.below(4));
		if (i % 11 == 0) for (int k = 0, x = 30 + dice.below(60), y = 30 + dice.below(60); k < 9; ++k) t.layPath(x + k, y, dice.below(4));
		if (i % 13 == 0 && t.buildings.size() > 3) t.remove(t.buildings[size_t(1 + dice.below(int(t.buildings.size()) - 1))].id);
		if (i % 29 == 0) t.day = std::floor(t.day) + dice.unit();
		const int c = dice.below(12);
		Spot s{ dice.between(20, 108), dice.between(20, 108) };
		if (dice.below(2) && !t.land.plants.empty()) { const Plant& p = t.land.plants[size_t(dice.below(int(t.land.plants.size())))]; s = { p.x, p.y }; }
		if (dice.below(4) == 0) s = { 81, 62 };
		Way way{ s };
		for (int k = dice.below(12); k-- > 0;) way.push_back({ way.back().x + dice.between(-3, 3), way.back().y + dice.between(-3, 3) });
		if (dice.below(50) == 0) way.push_back({ dice.between(-400, 400), dice.unit() < .1f ? NAN : 1e9f });
		const std::string may = t.mayCall(c, way), no = t.call(c, way);
		if (way.size() > 1) WANT(may == no);
		if (no.empty()) ++went, ++each[size_t(c)];
		if (dice.below(9) == 0 && !t.changed.empty()) t.uncall(t.changed[size_t(dice.below(int(t.changed.size())))].id), ++taken;
		t.tick(dice.unit() * .03);
		if (i % 40) continue;
		for (float h : t.land.height) if (!std::isfinite(h)) { ++Wrong; std::printf("no height\n"); return; }
		for (const Person& p : t.people) WANT(p.x > 0 && p.y > 0 && p.x < MapSize && p.y < MapSize && std::isfinite(t.feet(p)));
		for (const Building& b : t.buildings) WANT(b.power >= 0 && b.power < 20);
		const std::string save = t.save();
		Town again; WANT(again.load(D, C, save));
		if (again.save() != save || again.walk.cost != t.walk.cost || again.breath != t.breath || again.land.pond != t.land.pond) 
		{
			const std::string two = again.save(); size_t k = 0; while (k < save.size() && k < two.size() && save[k] == two[k]) ++k;
			std::printf("step %d: a loaded town is another one: cost %d breath %d pond %d\n%s\n%s\n", i, again.walk.cost != t.walk.cost, again.breath != t.breath, again.land.pond != t.land.pond, save.substr(k > 150 ? k - 150 : 0, 220).c_str(), two.substr(k > 150 ? k - 150 : 0, 220).c_str()); ++Wrong; return;
		}
	}
	std::printf("%d strokes, %d went, %d taken back:", steps, went, taken);
	for (int n : each) { std::printf(" %d", n); WANT(steps < 1000 || n > 0); }
	std::printf("; %zu plants, %zu springs, %zu buildings, %zu KB\n", t.land.plants.size(), t.land.pools.size() - t.land.wildPools, t.buildings.size(), t.save().size() / 1024);
}
/** The new game: a calling moves what is there, and somebody pays for it with sleep and bread. */
static void costs()
{
	Town t;
	t.start(D, C, 7, Folk::Kor, 0, 1);
	for (int m = 0; m < 30; ++m) t.tick(1. / 1440);
	const int warm = one("sicak_eller"), kindle = one("tutustur"), rain = one("kor_yagmuru"), draw = one("su_cek"), stone = one("tas_kaldir"), breeze = one("taze_esinti");
	WANT(t.callings[size_t(warm)].known && !t.callings[size_t(kindle)].known && !t.callings[size_t(draw)].known);
	const Spot m{ t.land.hearthX + 2.5f, t.land.hearthY + 2.5f };
	const Way snow{ { m.x + 4, m.y + 4 }, { m.x + 8, m.y + 5 } };
	auto caller = [&](Folk f, bool more = true) -> Person& { static Person none; for (Person& p : t.people) if (p.stage == Stage::Grown && (more ? p.caller : !p.caller)) { p.folk = f; p.caller = true; p.x = m.x + 3; p.y = m.y + 3; p.body = {}; return p; } ++Wrong; return none; };
	WANT(!t.fires.empty());
	auto fuel = [&] { float n = 0; for (const FireAt& f : t.fires) n += f.fuel; return n; };
	auto wet = [&] { return std::accumulate(t.fields.snow.begin(), t.fields.snow.end(), 0.f); };

	// Warm Hands: half a load of the fire, the snow is gone, whoever called is hungrier and more tired.
	caller(Folk::Kor);
	std::fill(t.fields.snow.begin(), t.fields.snow.end(), .3f);
	t.fires[0].fuel = 2; t.fires[0].state = FireAt::Burning;
	const Price p = callingPrice(t, warm, snow);
	std::printf("%s\n", p.words.c_str());
	WANT(p.no.empty() && p.person >= 0 && p.strain > 0 && p.good == D.good("odun") && !p.words.empty());
	const float had = fuel(), lay = wet();
	GOES(t.call(warm, snow));
	WANT(std::fabs(had - fuel() - .5f) < .01f && wet() < lay - 1);
	{ const Person& q = *t.person(p.person); WANT(q.body.rested < 1 && q.body.fed < 1 && q.body.ill[size_t(Ill::Tired)] > 0); }
	// Its warmth is a field for hours, and gone afterwards.
	std::vector<float> fire(t.fields.fire.size(), 0.f); callingWarms(t, fire); WANT(fire[Land::at(int(snow[0].x), int(snow[0].y))] > .3f);

	// Without a fire there is nothing to call, and without anybody to call neither.
	rested(t); { Town u = t; u.fires.clear(); SAYS(u.mayCall(warm, snow)); SAYS(u.call(warm, snow)); }
	{ Town u = t; for (Person& q : u.people) q.caller = false; SAYS(u.call(warm, snow)); }
	// Again and again: then they say no, and it is written down why they are tired.
	{
		Town u = t; int n = 0;
		for (Person& q : u.people) if (q.id != p.person) q.caller = false;
		for (; n < 60; ++n) { rested(u); u.fires[0].fuel = 3; u.fires[0].state = FireAt::Burning; const std::string no = u.call(warm, snow); if (!no.empty()) { std::printf("after %d times: %s\n", n, no.c_str()); break; } }
		WANT(n > 2 && n < 30);
		WANT(std::any_of(u.causes.begin(), u.causes.end(), [](const Cause& c) { return c.key == "overcalled" && c.because >= 0; }));
	}

	// Kindle lights every cold hearth on its way from one fire. It is known after eight callings.
	t.callings[size_t(warm)].times = 8; for (int k = 0; k < 11; ++k) t.tick(1. / 1440);
	WANT(t.callings[size_t(kindle)].known);
	std::fill(t.fields.snow.begin(), t.fields.snow.end(), 0.f);
	const int a = build(t, "kor_ev1", m.x + 9, m.y), b = build(t, "kor_ev1", m.x + 9, m.y + 6);
	for (int id : { a, b }) if (Building* h = t.building(id)) h->done = true, h->built = 1, put(t, D.good("odun"), 3, middleOf(t, id), id);
	caller(Folk::Kor); rested(t); t.fires[0].fuel = 4; t.fires[0].state = FireAt::Burning;
	GOES(t.call(kindle, { middleOf(t, a), middleOf(t, b) }));
	WANT(fireOf(t, a) && fireOf(t, a)->state != FireAt::Out && fireOf(t, b) && fireOf(t, b)->state != FireAt::Out && t.fires[0].fuel < 3.6f);

	// Embers on dry grass are a fire, on snow a sight.
	for (Known& k : t.callings) k.known = true;
	t.day = std::floor(t.day) + 18. / 24;
	{
		int burns = 0;
		for (int k = 0; k < 12; ++k)
		{
			Town u = t; u.dice = Dice(uint32_t(k) + 5); rested(u); u.fires[0].fuel = 4; u.fires[0].state = FireAt::Burning;
			std::fill(u.fields.damp.begin(), u.fields.damp.end(), .1f); elementsLook(u, 1, 1, MapSize - 1, MapSize - 1);
			GOES(u.call(rain, { { m.x + 12, m.y + 12 } })); burns += !u.fields.burns.empty();
			WANT(u.fields.burns.empty() || std::any_of(u.causes.begin(), u.causes.end(), [](const Cause& c) { return c.key == "blaze" && c.because >= 0; }));
		}
		std::printf("ember rain on dry grass: %d of 12 set something on fire\n", burns);
		WANT(burns > 3);
	}

	// Water puts out what burns, at the price of what was meant for drinking.
	caller(Folk::Akar); rested(t);
	const int jar = put(t, D.good("su"), 5, { m.x + 6, m.y + 6 });
	const size_t hot = Land::at(int(m.x + 11), int(m.y + 6));
	t.fields.blaze[hot] = .8f; t.fields.burns = { int(hot) };
	GOES(t.call(draw, { { m.x + 6, m.y + 6 }, { m.x + 12, m.y + 6 } }));
	WANT(t.fields.blaze[hot] < .05f && pile(t, jar) && std::fabs(pile(t, jar)->n - 1) < .01f);

	// A stone that walks leaves a hole.
	caller(Folk::Kaya); rested(t);
	int which = -1;
	float near = 30;
	for (size_t i = 0; i < t.land.plants.size(); ++i) if (const Plant& q = t.land.plants[i]; nefes::stone(q) && !q.gone && q.mesh.find("buz") == std::string::npos && !t.land.wet(int(q.x), int(q.y))) if (const float d = std::hypot(q.x - m.x, q.y - m.y); d < near) near = d, which = int(i);
	if (which >= 0)
	{
		const Spot from{ t.land.plants[size_t(which)].x, t.land.plants[size_t(which)].y };
		const float h = t.land.heightAt(from.x, from.y), soil = t.fields.depth[Land::at(int(from.x), int(from.y))];
		std::string no = "?";
		for (int k = 0; k < 16 && !no.empty(); ++k) no = t.call(stone, { from, { from.x + 5 * std::cos(float(k) * .39f), from.y + 5 * std::sin(float(k) * .39f) } });
		GOES(no); WANT(t.land.heightAt(from.x, from.y) < h - .1f); WANT(t.fields.depth[Land::at(int(from.x), int(from.y))] < soil);
	}

	// A breeze takes the smoke along to where it ends, and blows there for a while.
	caller(Folk::Esin); rested(t);
	std::fill(t.fields.smoke.begin(), t.fields.smoke.end(), 0.f);
	const size_t here = Land::at(int(m.x - 6), int(m.y + 6)), there = Land::at(int(m.x - 6), int(m.y + 16));
	t.fields.smoke[here] = 1;
	GOES(t.call(breeze, { { m.x - 6, m.y + 4 }, { m.x - 6, m.y + 16 } }));
	float strong = 0, from = 0;
	WANT(t.fields.smoke[here] < .2f && t.fields.smoke[there] > .01f && callingWind(t, m.x - 6, m.y + 8, strong, from) && strong > .5f && std::fabs(from - 270) < 1);

	// All of it is in the save.
	Town u;
	WANT(u.load(D, C, t.save()) && u.save() == t.save());
}
int main(int argc, char** a)
{
	D = readData(a[1]);
	C.read(D);
	for (const std::string& p : D.problems) std::printf("%s\n", p.c_str());
	const char* only = argc > 2 ? a[2] : "";
	auto on = [&](const char* name) { return !*only || !std::strcmp(only, name); };
	if (on("rules")) rules();
	if (on("lesson")) lesson();
	if (on("twelve")) twelve();
	if (on("ice")) ice();
	if (on("unions")) unions();
	if (on("costs")) costs();
	if (on("monkey")) monkey(argc > 3 ? std::atoi(a[3]) : 1500);
	return Wrong != 0;
}
#endif
