#ifdef NEFES_TESTS
#include "Test.h"
#include "../Because.h"
#include "../Elements.h"
#include "../Goods.h"
#include "../Here.h"
#include "../Tongue.h"
#include "../Work.h"
#include "../Yards.h"
#include <chrono>
#include <cmath>
#include <functional>
#include <map>
#include <set>

/** What is drawn on the land (Yards.cpp). Soil, damp and days are set by hand where it matters; the work is done by one pair of hands that need no way. */
using namespace nefes;
static Defs D;
static Craft C;
static Town begin(uint32_t seed, double day = 0)
{
	Town t;
	t.start(D, C, seed, Folk::Kor, int(seed % 3), 1);
	t.day = day;
	return t;
}
static bool says(const Town& t, int cause, const char* key) { for (const Cause* c = causeAt(t, cause); c; c = causeAt(t, c->because)) if (c->key == key) return true; return false; }
static int cropOf(const Town& t, const char* id) { for (size_t i = 0; i < t.crops.size(); ++i) if (t.crops[i].id == id) return int(i); return -1; }
static bool may(Town& t, YardKind kind, int tile) { return t.draw(kind, { tile }).empty() && t.rub({ tile }).empty(); }
/** So many tiles near the hearth where such a yard may be; `warm`: only on warm ground. */
static std::vector<int> patch(Town& t, YardKind kind, size_t n, bool warm = false)
{
	std::vector<int> all;
	for (int r = 6; r < 60 && all.size() < n; ++r)
		for (int y = -r; y <= r; ++y) for (int x = -r; x <= r; ++x)
		{
			const int a = t.land.hearthX + x, b = t.land.hearthY + y;
			if (std::max(std::abs(x), std::abs(y)) == r && Land::inside(a, b) && all.size() < n && (t.land.lie.warm[Land::at(a, b)] > .4f) == warm && may(t, kind, int(Land::at(a, b)))) all.push_back(int(Land::at(a, b)));
		}
	WANT(all.size() == n);
	return all;
}
static int yard(Town& t, YardKind kind, const std::vector<int>& tiles, const char* crop = "arpa")
{
	WANT(t.draw(kind, tiles) == "");
	if (kind == YardKind::Field) WANT(t.setCrop(t.yards.back().id, cropOf(t, crop)) == "");
	return t.yards.back().id;
}
static void soil(Town& t, int yard, float strength, float depth, float damp) { for (int i : t.yard(yard)->tiles) t.fields.strength[size_t(i)] = strength, t.fields.depth[size_t(i)] = depth, t.fields.damp[size_t(i)] = damp; }
/** So many hours of work by somebody. Answers how many were needed. */
static float work(Town& t, int yard, float hours = 1e9f, Do only = Do::None)
{
	Person& p = t.people[0];
	float spent = 0;
	while (spent < hours)
	{
		const Task k = yardsTask(t, *t.yard(yard), p);
		if (k.what == Do::None || (only != Do::None && k.what != only)) break;
		WANT(k.tile >= 0 && k.hours > 0 && k.place == yard && k.skill != Skill::Count);
		yardsDone(t, p, k);
		spent += k.hours;
	}
	return spent;
}
static void hours(Town& t, int n, float damp = -1)
{
	for (int h = 0; h < n; ++h)
	{
		if (damp >= 0) std::fill(t.fields.damp.begin(), t.fields.damp.end(), damp);
		t.day += 1. / 24;
		yardsHour(t);
	}
}
/** From sowing to harvest; answers portions a tile. */
static float year(Town& t, int yard, float damp, bool tend = true)
{
	const Yard& y = *t.yard(yard);
	const Crop& c = t.crops[size_t(y.crop)];
	work(t, yard);
	for (int i : y.tiles) WANT(t.sown[size_t(i)].crop == y.crop);
	const float before = t.store[size_t(c.good)];
	for (int h = 0; h < 24 * 14; ++h) { hours(t, 1, damp); if (tend && h % 24 == 12) work(t, yard); else work(t, yard, 1e9f, Do::Harvest); }
	return (t.store[size_t(c.good)] - before) * portions(t, c.good) / float(y.tiles.size());
}

static void verbs()
{
	Town t = begin(7);
	const std::vector<int> a = patch(t, YardKind::Field, 30);
	const int f = yard(t, YardKind::Field, a);
	WANT(t.yard(f)->tiles == a && t.yard(f)->hands == 2 && t.yardOf[size_t(a[0])] == f && !t.yard(f)->name.empty());
	WANT(t.draw(YardKind::Wood, a) != "" && t.draw(YardKind::Field, a) != "" && t.draw(YardKind::Field, {}) != "" && t.draw(YardKind::Field, { -1, 1 << 20 }) != "" && t.draw(YardKind::Field, a, 99999) != "");
	WANT(t.setCrop(f, 99) != "" && t.setCrop(f, cropOf(t, "kok")) != "" && t.setSpare(f, true) != "" && t.setTakes(f, {}) != "" && t.setCrop(-5, 0) != "");
	const std::vector<int> more = patch(t, YardKind::Field, 5);
	WANT(t.draw(YardKind::Field, more, f) == "" && t.yard(f)->tiles.size() == 35);
	WANT(t.draw(YardKind::Field, patch(t, YardKind::Field, 180), f) != "" && t.yard(f)->tiles.size() == 35);
	std::set<std::string> names{ t.yard(f)->name };
	for (int i = 0; i < 14; ++i) names.insert(t.yard(yard(t, YardKind::Field, patch(t, YardKind::Field, 1)))->name);
	WANT(names.size() == 15);
	// What lay in a store lies on the ground when the store is gone.
	const std::vector<int> s = patch(t, YardKind::Store, 4);
	const int store = yard(t, YardKind::Store, s);
	std::vector<uint8_t> takes(t.defs->goods.size(), 0);
	takes[size_t(D.good("odun"))] = 1;
	WANT(t.setTakes(store, takes) == "" && t.setTakes(store, { 1 }) != "");
	const int heap = put(t, D.good("odun"), 5, middleOf(t, store), store);
	WANT(t.rub(s) == "" && !t.yard(store) && pile(t, heap) && placeOf(*pile(t, heap)) == -1 && t.rub(s) != "");
	// Nobody rubs out a grave.
	const std::vector<int> g = patch(t, YardKind::Burial, 2);
	const int bed = yard(t, YardKind::Burial, g);
	t.sown[size_t(g[0])].name = 1;
	WANT(t.rub({ g[0] }) != "" && t.rub(g) == "" && t.yard(bed)->tiles.size() == 1);
	t.people[0].job = f; t.yard(f)->people = { t.people[0].id };
	WANT(t.rub(a) == "" && t.rub(more) == "" && !t.yard(f) && t.people[0].job == -1);
	for (size_t i = 0; i < t.yardOf.size(); ++i) WANT(t.yardOf[i] < 0 || t.yard(t.yardOf[i]));
}
static void bread()
{
	Town t = begin(7, .5);
	put(t, D.good("arpa"), 20, { t.land.hearthX + 2.5f, t.land.hearthY + 2.5f });
	const int best = yard(t, YardKind::Field, patch(t, YardKind::Field, 20));
	soil(t, best, 1, 1, .45f);
	WANT(std::fabs(seedKept(t, D.good("arpa")) - 20) < .01f);
	const std::vector<int> ground = t.yard(best)->tiles;
	const Growth bare = growthOf(t, ground, t.yard(best)->crop);
	WANT(bare.sown == 0 && bare.brings == 0 && bare.could > 0);
	const float sum = work(t, best);
	const Growth green = growthOf(t, ground, t.yard(best)->crop);
	WANT(green.sown == 20 && green.ripe == 0 && green.grown < .01f && green.could == 0 && std::fabs(green.days - 9) < .01f);
	WANT(std::fabs(sum - 20 * .55f) < .01f && seedKept(t, D.good("arpa")) == 0 && ripeIn(t, t.yard(best)->tiles[0]) == 9);
	const float good = year(t, best, .45f);
	std::printf("twenty tiles: %.0f portions promised before sowing, %.0f when sown, %.0f came in, less the seed\n", bare.could, green.brings, (good - 1) * 20);
	WANT(std::fabs(green.brings - bare.could) < .1f * bare.could && std::fabs(green.brings - (good - 1) * 20) < .15f * good * 20);      // what the card says is what comes in
	t = begin(7, .5);
	put(t, D.good("arpa"), 20, { t.land.hearthX + 2.5f, t.land.hearthY + 2.5f });
	const int plain = yard(t, YardKind::Field, patch(t, YardKind::Field, 20));
	soil(t, plain, .6f, .6f, .45f);
	std::array<float, 5> ordinary{};
	for (float& y : ordinary) { const double from = t.day; y = year(t, plain, .45f); WANT(t.season() == 2 || t.season() == 1); t.day = from + 20; }      // the same five years later
	const float tired = t.fields.strength[size_t(t.yard(plain)->tiles[0])];
	const Yard& y = *t.yard(plain);
	std::printf("barley: %.1f portions a tile on the best soil; on an ordinary field %.1f, %.1f, %.1f, %.1f, %.1f in five years, strength then %.2f\n", good, ordinary[0], ordinary[1], ordinary[2], ordinary[3], ordinary[4], tired);
	WANT(good > 12 && good < 14.5f && ordinary[0] > 7.5f && ordinary[0] < 9.5f && ordinary[4] < .6f * ordinary[0] && tired < .1f);
	WANT(says(t, y.why, "harvest_small") && says(t, y.why, "soil_tired"));
	// Beans give a little back, rest gives more.
	put(t, D.good("fasulye"), 10, { t.land.hearthX + 2.5f, t.land.hearthY + 2.5f });
	const double from = t.day = std::floor(t.day / 20) * 20 + 1.2;
	t.setCrop(plain, cropOf(t, "fasulye"));
	year(t, plain, .5f);
	const float beans = t.fields.strength[size_t(y.tiles[0])];
	t.day = from + 20; t.setCrop(plain, -1);
	hours(t, 24 * 15);
	const float rest = t.fields.strength[size_t(y.tiles[0])];
	std::printf("after beans %.2f, after a year of rest %.2f\n", beans, rest);
	WANT(beans > tired + .04f && rest > beans + .08f);
	// Nobody tends it, nobody comes for it.
	t = begin(7, .5);
	put(t, D.good("arpa"), 20, { t.land.hearthX + 2.5f, t.land.hearthY + 2.5f });
	const int left = yard(t, YardKind::Field, patch(t, YardKind::Field, 20));
	soil(t, left, 1, 1, .45f);
	const float weeds = year(t, left, .45f, false);
	WANT(weeds < .65f * good && weeds > .5f * good);
	t = begin(7, .5);
	const int rots = yard(t, YardKind::Field, patch(t, YardKind::Field, 20));
	soil(t, rots, 1, 1, .45f);
	work(t, rots);
	int days = 0;
	while (days < 20 && ripeIn(t, t.yard(rots)->tiles[0]) > 0) hours(t, 24, .45f), ++days;
	std::printf("sown on the first day it is ripe after %d\n", days);
	WANT(days >= 9 && days <= 12 && !says(t, t.yard(rots)->why, "harvest_late"));
	WANT(!says(t, t.yard(rots)->why, "frosted"));
	hours(t, 24 * 4, .45f);
	WANT(says(t, t.yard(rots)->why, "harvest_late") && t.sown[size_t(t.yard(rots)->tiles[0])].crop < 0);
}
static void frost()
{
	int with = 0, froze = 0, lived = 0;
	for (uint32_t seed = 1; seed <= 6; ++seed)
	{
		// Sown in late summer, barley and beans stand in the field when the frost comes.
		Town t = begin(seed, 8);
		const int beans = yard(t, YardKind::Field, patch(t, YardKind::Field, 12), "fasulye"), barley = yard(t, YardKind::Field, patch(t, YardKind::Field, 12));
		for (const auto& [id, c] : { std::pair{ beans, "fasulye" }, { barley, "arpa" } }) for (int i : t.yard(id)->tiles) { Sown& s = t.sown[size_t(i)]; s.crop = int8_t(cropOf(t, c)); s.tilled = true; s.grown = s.fair = .2f; }
		int roots = -1;
		std::vector<int> warm;
		for (size_t i = 0; i < t.land.lie.warm.size() && warm.size() < 6; ++i) if (t.land.lie.warm[i] > .45f) if (may(t, YardKind::Field, int(i))) warm.push_back(int(i));
		if (!warm.empty()) { roots = yard(t, YardKind::Field, warm, "kok"); put(t, D.good("kok"), 5, { 64, 64 }); ++with; }
		for (int d = 0; d < 9; ++d) { hours(t, 24, .5f); if (d == 5 && roots >= 0) work(t, roots); }
		const Sown& a = t.sown[size_t(t.yard(beans)->tiles[0])], &b = t.sown[size_t(t.yard(barley)->tiles[0])];
		froze += a.crop < 0; WANT(a.crop < 0 || a.fair < b.fair);
		if (a.crop < 0) WANT(says(t, t.yard(beans)->why, "frosted"));
		if (roots >= 0) { const Sown& r = t.sown[size_t(warm[0])]; WANT(r.crop >= 0 && r.fair > .8f * r.grown && r.grown > .3f); ++lived; }
	}
	std::printf("frost: beans sown on day 8 are dead by day 17 in %d of 6 valleys; roots in warm ground live in %d of %d\n", froze, lived, with);
	WANT(froze >= 5 && with > 0 && lived == with);
}
static void woods()
{
	Town t = begin(7, 2);
	const int wood = D.good("tomruk");                                         // logs; what becomes of them is in working.cpp
	std::vector<int> tiles;
	for (const Plant& p : t.land.plants) if (const int i = int(Land::at(int(p.x), int(p.y))); !p.gone && t.land.lie.wood[size_t(i)] > .5f && tiles.size() < 60) if (std::find(tiles.begin(), tiles.end(), i) == tiles.end() && may(t, YardKind::Wood, i)) tiles.push_back(i);
	const int w = yard(t, YardKind::Wood, tiles);
	const float before = t.store[size_t(wood)];
	t.setSpare(w, true);
	WANT(work(t, w) == 0);
	t.setSpare(w, false);
	const float h = work(t, w, 1e9f, Do::Fell), got = t.store[size_t(wood)] - before;
	const size_t trees = t.felled.size();
	std::printf("a wood of %zu tiles: %zu trees, %.0f loads in %.0f hours\n", tiles.size(), trees, got, h);
	WANT(trees > 20 && got > 1.5f * float(trees) && yardsTask(t, *t.yard(w), t.people[0]).what == Do::Sow);
	const auto idle = [&] { return idleWood(t, *t.yard(w)); };
	WANT(nefes::standing(t, *t.yard(w)) == 0 && !idle());                       // its hands stay to plant, and go when that is done
	{ const std::vector<Felled> was = t.felled; for (Felled& f : t.felled) f.planted = true; WANT(idle()); t.felled = was; }
	for (const Felled& f : t.felled) WANT(t.land.plants[size_t(f.plant)].gone);
	// Half of it is planted again; these stand first, and a save in the middle knows it.
	work(t, w, .3f * float(trees / 2) - .01f, Do::Sow);
	auto standing = [&](const Town& x) { size_t n = 0; for (const Felled& f : t.felled) n += !x.land.plants[size_t(f.plant)].gone; return n; };
	const std::vector<Felled> all = t.felled;
	hours(t, 24 * 15);
	const size_t young = standing(t);
	Town u = begin(7);
	WANT(u.load(D, C, t.save()) && u.felled.size() == t.felled.size());
	for (const Felled& f : t.felled) { const Plant& p = t.land.plants[size_t(f.plant)], &q = u.land.plants[size_t(f.plant)]; WANT(p.gone == q.gone && std::fabs(p.size - q.size) < .001f); }
	hours(t, 24 * 10); hours(u, 24 * 10);
	size_t back = 0, small = 0;
	for (const Felled& f : all) { const Plant& p = t.land.plants[size_t(f.plant)]; back += !p.gone; small += !p.gone && p.size < .9f * f.size; WANT(p.gone == u.land.plants[size_t(f.plant)].gone); }
	WANT(young > trees / 3 && young < trees * 2 / 3 && back == trees && small > trees / 2);
	hours(t, 24 * 45);
	for (const Felled& f : all) WANT(!t.land.plants[size_t(f.plant)].gone && std::fabs(t.land.plants[size_t(f.plant)].size - f.size) < .001f);
	WANT(t.felled.empty() && nefes::standing(t, *t.yard(w)) >= int(trees) && !idle());
}
/** The food for the first days is gone. */
static void bare(Town& t) { for (size_t g = 0; g < t.store.size(); ++g) if (int(g) != D.good("su") && portions(t, int(g)) > 0 && t.store[g] > 0) spend(t, int(g), t.store[g], { 64, 64 }); }
/** Trees across the water: nobody is sent to them, the card says so, and the trees on this side are felled all the same. */
static void islet()
{
	const Town t = begin(3);
	const auto piece = [&](int i) { return t.walk.piece(t.walk.ground({ float(i % MapSize) + .5f, float(i / MapSize) + .5f })); };
	const int home = piece(int(Land::at(t.land.hearthX + 2, t.land.hearthY + 2)));
	std::vector<int> there, here;
	for (const Plant& q : t.land.plants) if (const int i = int(Land::at(int(q.x), int(q.y))); !q.gone && tree(q))
		if (std::vector<int>& to = piece(i) == home ? here : there; to.size() < 10 && std::find(to.begin(), to.end(), i) == to.end()) if (Town u = t; may(u, YardKind::Wood, i)) to.push_back(i);
	WANT(there.size() == 10 && here.size() == 10);
	Town u = t;
	const int out = yard(u, YardKind::Wood, there);
	hours(u, 1);
	std::printf("an islet: %s\n", u.yard(out)->says.c_str());
	WANT(nefes::standing(u, *u.yard(out)) == 0 && idleWood(u, *u.yard(out)) && u.yard(out)->says == "Nobody gets to the trees here on foot.");
	const auto card = [&](int i) { size_t n = 0; while (!tree(u.land.plants[n]) || int(Land::at(int(u.land.plants[n].x), int(u.land.plants[n].y))) != i) ++n; return hereAt(u, i, int(n)); };
	const Here h = card(there[0]), mine = card(here[0]);
	WANT(h.what == Here::Tree && !h.more.empty() && h.more.back() == "Nobody gets there on foot." && h.place.ends_with(", no tree within reach") && onFoot(u, here[0]) && !onFoot(u, there[0]));
	WANT(mine.what == Here::Tree && !mine.more.empty() && mine.more.back() != h.more.back());
	Town v = t;
	std::vector<int> both = there;
	both.insert(both.end(), here.begin(), here.end());
	const int w = yard(v, YardKind::Wood, both);
	v.people[0].x = float(there[0] % MapSize) + .5f; v.people[0].y = float(there[0] / MapSize) + .5f;      // the ones across the water are the nearest
	WANT(nefes::standing(v, *v.yard(w)) >= 10 && std::find(here.begin(), here.end(), yardsTask(v, *v.yard(w), v.people[0]).tile) != here.end());
	work(v, w, 1e9f, Do::Fell);
	WANT(v.felled.size() >= 10 && nefes::standing(v, *v.yard(w)) == 0);
	for (const Felled& f : v.felled) WANT(piece(int(Land::at(int(v.land.plants[size_t(f.plant)].x), int(v.land.plants[size_t(f.plant)].y)))) == home);
}
static void wild()
{
	for (int season = 0; season < 4; ++season)
	{
		Town t = begin(7, season * 5 + 2.4);
		// From day to day: with food for five days nobody lays in more.
		for (int n = 0; n < 40; ++n) { const Task k = gatherTask(t, t.people[size_t(n) % t.people.size()]); WANT(k.what == Do::None || k.what == Do::Draw || portions(t, k.good) <= 0); t.day += .001; }
		bare(t);
		std::map<std::string, float> got, spent;
		put(t, D.good("su"), 100, { 64, 64 });
		for (int n = 0; n < 220; ++n)                                 // brushwood comes last, when the hungry have picked the rest nearly clean
		{
			Person& p = t.people[size_t(n) % t.people.size()];
			t.day += .011;
			const Task k = gatherTask(t, p);
			if (k.what == Do::None) { WANT(n > 60); break; }                  // picked clean until the next season
			WANT(k.tile >= 0 && k.hours > 0);
			yardsDone(t, p, k);
			WANT(p.load.good == k.good && p.load.n > 0 && p.load.n <= 1);
			got[D.goods[size_t(k.good)].id] += p.load.n * std::max(1.f, portions(t, k.good)); spent[D.goods[size_t(k.good)].id] += k.hours;
			p.load = {};
		}
		std::printf("season %d, a hand for two days and more:", season);
		for (const auto& [id, n] : got) std::printf(" %s %.0f in %.0f h", id.c_str(), n, spent[id]);
		std::printf("\n");
		WANT(got.count("balik") && got.count("cali") == (season < 3) && got.count("meyve") == (season == 1) && got.count("mantar") == (season == 2) && got.count("yumurta") == (season == 0));
	}
	// A house that waits for stone sends one in eight, however much food there is. For the Smoke Loft only its own hands go, with nets, and the water sets the limit.
	{
		Town t = begin(7, 2.4);
		Building b; b.id = t.nextId++; b.def = D.building("kor_isli"); b.x = t.land.hearthX + 6; b.y = t.land.hearthY + 6;
		t.buildings.push_back(b);
		put(t, D.good("su"), 100, { 64, 64 }); put(t, D.good("cali"), 200, { 64, 64 }); put(t, D.good("ot"), 20, { 64, 64 });
		auto sent = [&](const char* good) { int n = 0; for (Person& p : t.people) if (const Task k = gatherTask(t, p); k.urgency == 2) p.task = k, n += k.good == D.good(good); for (Person& p : t.people) p.task = {}; return n; };
		WANT(sent("tas") >= 1 && sent("tas") <= 3 && sent("balik") == 0);
		t.buildings.back().built = 1; t.buildings.back().done = true;
		Person& p = t.people[0];
		p.job = b.id;
		WANT(!netter(t, p) && sent("balik") == 0);                             // nobody was asked for
		t.building(b.id)->hands = 3;
		WANT(netter(t, p) && !netter(t, t.people[1]) && sent("balik") == 1);
		auto haul = [&](Person& q) { Task k = netsTask(t, p); q.load = {}; yardsDone(t, q, k); return q.load.n; };
		const float line = haul(t.people[1]), net = haul(p);
		WANT(line > .2f && net > 2 * line);
		float all = line + net;
		while (netsTask(t, p).what == Do::Fish && all < 20) all += haul(p);
		std::printf("a net brings %.2f loads where a line brings %.2f; the water gives %.1f until the next season\n", net, line, all);
		WANT(all > 6 && all < 8.5f);
	}
	// Nor does hunger hold up the Smoke Loft: one in eight fetches its stones and builds with them, the others bring food as if there were no loft.
	{
		float brought[2] = {};
		for (uint32_t seed = 1; seed <= 3; ++seed)
			for (const bool loft : { false, true })
			{
				Town t = begin(seed, 2.25);
				bare(t);
				const int stone = D.good("tas");
				if (t.store[size_t(stone)] > 0) spend(t, stone, t.store[size_t(stone)], { 64, 64 });
				bool placed = !loft;
				for (int r = 4; r < 30 && !placed; ++r) for (int x = -r; x <= r && !placed; ++x) placed = t.place(D.building("kor_isli"), t.land.hearthX + x, t.land.hearthY + r, 0).empty();
				WANT(placed);
				for (const auto& [good, n] : { std::pair{ "su", 100.f }, { "cali", 60.f }, { "odun", 60.f }, { "arpa", 5.f } }) put(t, D.good(good), n, { t.people[0].x, t.people[0].y });
				if (loft)
				{
					Town u = t;                                                  // no more than one in eight, builders and stone fetchers together
					const int id = u.buildings.back().id, n = int(u.people.size() + 7) / 8;
					for (int i = 0; i < n; ++i) { WANT(sitesFirst(u)); Task& k = u.people[size_t(i)].task; if (i % 2) k.what = Do::Build, k.place = id; else k.what = Do::Gather, k.good = stone, k.urgency = 2; }
					WANT(!sitesFirst(u) && portions(u, gatherTask(u, u.people.back()).good) > 0);
					for (Person& p : u.people) p.task = {}, p.task.what = Do::Gather, p.task.place = id + 1, p.task.good = D.good("cali"), p.task.urgency = 2;
					WANT(sitesFirst(u));                                         // the hands of an urgent place with brushwood take nobody away from the stones
				}
				int stones = -1;
				for (int m = 0; m < 2 * 1440; ++m)
				{
					t.tick(1. / 1440);
					if (loft && stones < 0 && lies(t, t.buildings.back().id, stone) + t.store[size_t(stone)] >= 6) stones = m;
				}
				WANT(t.count().foodDays < 3);
				for (const auto& [wild, good] : { std::pair{ 2, "meyve" }, { 3, "mantar" }, { 4, "yumurta" }, { 6, "balik" } }) brought[loft] += t.picked[size_t(wild)] * portions(t, D.good(good));
				if (!loft) continue;
				std::printf("a hungry town, valley %u: the stones for the Smoke Loft are there after %d minutes, after two days it is built to %.2f; food for %.1f days\n", seed, stones, t.buildings.back().built, t.count().foodDays);
				WANT(stones >= 0 && stones < 1440 && t.buildings.back().built > .3f);
			}
		std::printf("its food of two days %.0f portions; %.0f without a loft\n", brought[1], brought[0]);
		WANT(brought[1] > brought[0] * (1 - 1 / 8.f));
	}
	// Where no clay lies an oven house that waits for it lets nobody starve.
	{
		Town t = begin(7, 2.4);
		bare(t);
		std::fill(t.land.lie.clay.begin(), t.land.lie.clay.end(), 0.f);
		Building b; b.id = t.nextId++; b.def = D.building("kor_firin"); b.x = t.land.hearthX + 6; b.y = t.land.hearthY + 6;
		t.buildings.push_back(b);
		for (const char* good : { "su", "tas", "odun" }) put(t, D.good(good), 100, { 64, 64 });
		for (const Person& p : t.people) { const Task k = gatherTask(t, p); WANT(k.urgency == 2 && portions(t, k.good) > 0); }
	}
	// Under an early snow there is nothing to find, only what swims.
	{
		Town t = begin(7, 13.4);
		bare(t);
		put(t, D.good("su"), 100, { 64, 64 });
		std::fill(t.fields.snow.begin(), t.fields.snow.end(), .2f);
		for (int n = 0; n < 60; ++n) { const Task k = gatherTask(t, t.people[size_t(n) % t.people.size()]); WANT(k.what == Do::None || k.what == Do::Fish); t.day += .01; }
	}
	// Two days before the winter one of the old ones says what it takes, once a year; from then on no wood is found outside.
	{
		Town t = begin(7, 10);
		int told = 0;
		while (t.day < 40)
		{
			t.day += 1 / 24.;
			yardsHour(t);
			for (const Notice& n : t.notices) if (n.text.find("freezes to the ground") != std::string::npos) { ++told; WANT(std::fabs(std::fmod(t.day, 20.) - 13.25) < .05 && t.person(n.person)); }
			t.notices.clear();
		}
		WANT(told == 2);
	}
	// Thirst first.
	Town t = begin(7, 2.4);
	if (const float had = t.store[size_t(D.good("su"))]; had > 0) spend(t, D.good("su"), had, { 64, 64 });
	const Task k = gatherTask(t, t.people[0]);
	WANT(k.what == Do::Draw && k.tile >= 0 && t.walk.open(k.tile % MapSize, k.tile / MapSize));
	// Stones, clay and wood for a house that waits for them, and no more than it needs.
	spend(t, D.good("odun"), 1000, { 64, 64 });
	put(t, D.good("su"), 100, { 64, 64 });
	int def = D.building("kor_firin"), placed = 0;
	for (int r = 4; r < 30 && !placed; ++r) for (int x = -r; x <= r && !placed; ++x) placed = t.place(def, t.land.hearthX + x, t.land.hearthY + r, 0).empty();
	WANT(placed);
	float stone = 0, clay = 0, wood = 0;
	for (int n = 0; n < 200; ++n)
	{
		Person& p = t.people[0];
		const Task g = gatherTask(t, p);
		t.day += .0105;
		if (g.what != Do::Gather) continue;
		yardsDone(t, p, g);
		for (const auto& [id, sum] : { std::pair{ "tas", &stone }, { "kil", &clay }, { "odun", &wood } }) if (g.good == D.good(id)) *sum += p.load.n;
		put(t, p.load.good, p.load.n, { 64, 64 }); p.load = {};
	}
	std::printf("for an oven house: %.1f loads of stones, %.1f of clay, %.1f of wood\n", stone, clay, wood);
	WANT(stone >= 18 && stone < 19 && clay >= 8 && clay < 9 && wood >= 10 && wood < 11.2f);
}
/** The stretch of 9 x 7 tiles within thirty of the hearth where most stands that `counts`, as somebody with a brush would see it. */
static std::vector<int> stretch(Town& t, YardKind kind, const std::function<float(int)>& counts)
{
	std::vector<int> best;
	float most = 0;
	for (int y = std::max(0, t.land.hearthY - 30); y < std::min(MapSize - 7, t.land.hearthY + 30); y += 2) for (int x = std::max(0, t.land.hearthX - 30); x < std::min(MapSize - 9, t.land.hearthX + 30); x += 2)
	{
		std::vector<int> all;
		float n = 0;
		for (int j = 0; j < 7; ++j) for (int i = 0; i < 9; ++i) if (const int k = int(Land::at(x + i, y + j)); t.yardOf[size_t(k)] < 0 && t.taken[size_t(k)] < 0) all.push_back(k), n += counts(k);
		if (n > most) most = n, best = all;
	}
	WANT(!best.empty());
	const std::string no = t.draw(kind, best);
	if (!no.empty()) std::printf("not drawn: %s\n", no.c_str());
	WANT(no.empty());
	return best;
}
/** So many ways of one pair of hands on marked ground; answers what they brought, by good, and in how many hours. */
static std::map<int, float> bring(Town& t, int yard, Person& p, int ways, float* hours = nullptr)
{
	std::map<int, float> all;
	for (int n = 0; n < ways; ++n)
	{
		const Task k = yardsTask(t, *t.yard(yard), p);
		if (k.what == Do::None) break;
		p.load = {};
		yardsDone(t, p, k);
		WANT(p.load.good == k.good && p.load.n > 0 && p.load.n <= 1 && k.place == yard && k.skill == Skill::Gather && t.yardOf[size_t(k.tile)] == yard);
		all[p.load.good] += p.load.n;
		if (hours) *hours += k.hours;
		p.load = {};
	}
	return all;
}
static void marked()
{
	const int eggs = D.good("yumurta"), berries = D.good("meyve"), mushrooms = D.good("mantar"), herbs = D.good("ot"), brush = D.good("cali"), fish = D.good("balik");
	// A patch gives what the season has for the bushes and trees on it; the ground sets the limit, and a second one has its own.
	for (int season = 0; season < 4; ++season)
	{
		Town t = begin(7, season * 5 + 2.4);
		std::vector<float> plants(size_t(MapSize) * MapSize, 0);
		for (const Plant& q : t.land.plants) if (!q.gone && !stone(q)) plants[Land::at(int(q.x), int(q.y))] += 1;
		const std::vector<int> tiles = stretch(t, YardKind::Gather, [&](int i) { return plants[size_t(i)]; });
		const int first = t.yards.back().id;
		stretch(t, YardKind::Gather, [&](int i) { return plants[size_t(i)]; });
		const int second = t.yards.back().id;
		WANT(t.yard(first)->hands == 2 && t.yard(first)->name.find(" patch") != std::string::npos);
		std::map<int, float> has;
		for (const Find& f : findsOf(t, *t.yard(first))) { WANT(f.left == f.all && f.all > 0 && f.back > t.day && f.back <= t.day + 20); has[f.good] = f.all; }
		WANT(has.count(eggs) == (season == 0) && has.count(berries) == (season == 1) && has.count(mushrooms) == (season == 2) && has.count(herbs) == (season < 2) && has.count(brush) == (season < 3));
		WANT(findsAt(t, tiles).size() == has.size() && idleWood(t, *t.yard(first)) == (season == 3));
		yardsHour(t);
		WANT(t.yard(first)->says.empty() == (season < 3));
		if (season == 3) continue;
		// What was asked for comes first, though it would be the last without a word.
		WANT(!t.setFirst(first, fish).empty() && t.setFirst(first, brush).empty() && t.setFirst(second, -1).empty());
		Person& p = t.people[0];
		WANT(yardsTask(t, *t.yard(first), p).good == brush && yardsTask(t, *t.yard(second), p).good != brush);
		const std::array<float, 13> free = t.picked;
		const std::map<int, float> got = bring(t, first, p, 1000);
		std::printf("season %d, a patch of %zu tiles:", season, tiles.size());
		for (const auto& [good, n] : got) { std::printf(" %s %.1f of %.1f", D.goods[size_t(good)].id.c_str(), n, has[good]); WANT(n > .9f * has[good] && n < has[good] + .01f); }
		std::printf("\n");
		WANT(got.size() == has.size() && t.picked == free && idleWood(t, *t.yard(first)) && !idleWood(t, *t.yard(second)));
		yardsHour(t);
		WANT(t.yard(first)->says.starts_with("Picked clean. There's more in ") && t.yard(first)->says.ends_with(season == 2 ? "spring." : season == 0 ? "summer." : "autumn."));
		// The card tells in numbers what it brought.
		{
			Town v = t;
			v.bare.clear();
			yardsHour(v);
			float food = 0;
			for (const auto& [good, n] : got) food += n * portions(v, good);
			const std::string says = v.yard(first)->says, portion = std::to_string(int(std::lround(food))) + " portions";
			if (season == 1) std::printf("%s\n", says.c_str());
			WANT(says.starts_with("Picked today: ") && says.ends_with(" loads of brushwood.") && (food < 12.5f || says.find(portion) != std::string::npos));
			Town u = begin(7);
			WANT(u.load(D, C, v.save()) && u.yard(first)->brought == v.yard(first)->brought && u.save() == v.save());
			hours(v, 24);
			WANT(v.yard(first)->says.starts_with("Yesterday: ") && v.yard(first)->brought[0].empty());
			hours(v, 24);
			WANT(v.yard(first)->says.empty());
		}
		// Rubbed out and drawn again it is as empty as before, and so it is in a save.
		WANT(t.rub(tiles).empty() && t.draw(YardKind::Gather, tiles).empty() && idleWood(t, t.yards.back()));
		Town u = begin(7);
		WANT(t.setFirst(second, herbs).empty() && u.load(D, C, t.save()) && u.yard(second)->first == herbs && u.yard(second)->kind == YardKind::Gather && u.bare == t.bare && u.save() == t.save());
		hours(t, 24 * 5);
		if (season == 0) WANT(!idleWood(t, t.yards.back()));
	}
	// A bank: only where the water is near, all year, a third under ice, three times as much with nets, and more than somebody gets who strays about.
	double frost = 15;
	while (weatherAt(7, frost, 1).cold <= .8f) frost += .05;
	for (const double day : { 7.4, frost })
	{
		Town t = begin(7, day);
		WANT(t.draw(YardKind::Fish, { int(Land::at(t.land.hearthX, t.land.hearthY)) }) == "Too far from the water.");
		stretch(t, YardKind::Fish, [&](int i) { return float(bank(t, i)); });
		const int at = t.yards.back().id;
		const std::vector<Find> has = findsOf(t, *t.yard(at));
		WANT(has.size() == 1 && has[0].good == fish && has[0].all > 2 && !t.setFirst(at, fish).empty());
		for (int i : t.yard(at)->tiles) WANT(bank(t, i));
		Person &line = t.people[0], &net = t.people[1];
		line.skill = net.skill = {};
		Building b; b.id = t.nextId++; b.def = D.building("kor_isli"); b.x = t.land.hearthX + 6; b.y = t.land.hearthY + 6; b.built = 1; b.done = true; b.hands = 3;
		t.buildings.push_back(b);
		net.job = b.id;
		put(t, D.good("su"), 100, { 64, 64 });
		const bool ice = day == frost;
		const float one = bring(t, at, line, 1)[fish], three = [&] { const Task k = netsTask(t, net); WANT(k.what == Do::Fish && k.place == at); yardsDone(t, net, k); const float n = net.load.n; net.load = {}; return n; }();
		std::printf("day %.1f, a bank of %zu tiles: %.1f loads; one way brings %.2f with a line and %.2f with nets%s\n", day, t.yard(at)->tiles.size(), has[0].all, one, three, ice ? ", under ice" : "");
		WANT(std::fabs(one - (ice ? .5f / 3 : .5f)) < .01f && three > 1.9f * one);
		bring(t, at, line, 1000);
		yardsHour(t);
		WANT(idleWood(t, *t.yard(at)) && t.yard(at)->says.starts_with("Fished out. There's more in "));
		WANT(netsTask(t, net).what == Do::Fish && netsTask(t, net).place != at);      // then the nets go where they always went
		put(t, fish, 40, { 64, 64 }); t.bare.clear(); yardsHour(t);
		WANT(idleWood(t, *t.yard(at)) && t.yard(at)->says == "Enough is caught for now. More would spoil.");
	}
	// On a ledge nobody can climb there is nothing to be had, and it doesn't keep anybody from what lies below.
	{
		Town t = begin(3, 7.4);
		const auto piece = [&](float x, float y) { return t.walk.piece(t.walk.ground({ x, y })); };
		std::vector<int> ledge, all;
		for (const Plant& q : t.land.plants)
			if (const int i = int(Land::at(int(q.x), int(q.y))); !q.gone && !stone(q) && std::hypot(q.x - float(t.land.hearthX), q.y - float(t.land.hearthY)) < 45 && may(t, YardKind::Gather, i))
				(piece(float(int(q.x)) + .5f, float(int(q.y)) + .5f) == piece(t.land.hearthX + 2.5f, t.land.hearthY + 2.5f) ? all : ledge).push_back(i);
		WANT(ledge.size() > 5 && t.draw(YardKind::Gather, ledge).empty());
		const int at = t.yards.back().id;
		yardsHour(t);
		WANT(findsOf(t, *t.yard(at)).empty() && idleWood(t, *t.yard(at)) && t.yard(at)->says == "Nobody gets there on foot.");
		all.resize(20);
		WANT(t.draw(YardKind::Gather, all, at).empty());
		t.people[0].x = float(ledge[0] % MapSize) + .5f; t.people[0].y = float(ledge[0] / MapSize) + .5f;      // so near and yet
		const Task k = yardsTask(t, *t.yard(at), t.people[0]);
		WANT(k.what == Do::Gather && std::find(all.begin(), all.end(), k.tile) != all.end());
	}
	// A town left to itself does the rest: two hands go there and carry home what they find.
	float home[2];
	for (const bool with : { false, true })
	{
		Town t = begin(7, 5.2);
		std::vector<float> bushes(size_t(MapSize) * MapSize, 0);
		for (const Plant& q : t.land.plants) if (!q.gone && !stone(q) && !tree(q)) bushes[Land::at(int(q.x), int(q.y))] += 1;
		if (with) stretch(t, YardKind::Gather, [&](int i) { return bushes[size_t(i)]; }), t.ask(t.yards.back().id, 2, 1);
		put(t, D.good("arpa"), 40, { t.land.hearthX + 2.5f, t.land.hearthY + 6.f });      // nobody is hungry: free hands leave the berries alone
		float most = 0;
		while (t.day < 7.2) { t.tick(1. / 1440); t.notices.clear(); most = std::max(most, t.store[size_t(berries)]); }
		home[with] = most;
		if (with) WANT(t.yards.back().people.size() == 2 || idleWood(t, t.yards.back()));
	}
	std::printf("two hands on a patch: %.1f loads of berries at home within two days, %.1f without it\n", home[1], home[0]);
	WANT(home[0] < .5f && home[1] > 1.5f);
}
static void saves()
{
	Town t = begin(7, .5);
	put(t, D.good("arpa"), 20, { 64, 64 });
	const int f = yard(t, YardKind::Field, patch(t, YardKind::Field, 40));
	work(t, f, 30);
	hours(t, 24 * 4);
	work(t, f, 2);
	Town u;
	WANT(u.load(D, C, t.save()) && u.lost == 0 && u.save() == t.save());
	for (Town* x : { &t, &u }) for (int d = 0; d < 8; ++d) { hours(*x, 24); work(*x, f, 3); }
	WANT(u.save() == t.save());
}
static void many()
{
	Town t = begin(7, .5);
	put(t, D.good("arpa"), 200, { 64, 64 });
	std::vector<int> all;
	for (int i = 0; i < 20; ++i)
	{
		std::vector<int> tiles;
		for (size_t k = 0; k < t.yardOf.size() && tiles.size() < 200; ++k) if (t.yardOf[k] < 0 && t.taken[k] < 0 && t.fields.depth[k] > .3f && !t.land.wet(int(k) % MapSize, int(k) / MapSize) && t.land.steep(int(k) % MapSize, int(k) / MapSize) <= Land::Climb && !t.path[k]) tiles.push_back(int(k));
		all.push_back(yard(t, i % 4 == 0 ? YardKind::Wood : i % 4 == 2 ? YardKind::Gather : YardKind::Field, tiles));
		if (i % 2) work(t, all.back());
	}
	while (t.people.size() < 400) { Person p = t.people[t.people.size() % 24]; p.id = t.nextId++; p.task = {}; t.people.push_back(p); }
	using Clock = std::chrono::steady_clock;
	auto ms = [](Clock::time_point a) { return std::chrono::duration<double, std::milli>(Clock::now() - a).count(); };
	double sum = 0, worst = 0;
	for (int h = 0; h < 480; ++h) { const auto a = Clock::now(); hours(t, 1); const double m = ms(a); sum += m; worst = std::max(worst, m); }
	t.day = 2;
	const auto a = Clock::now();
	for (int i = 0; i < 400; ++i) yardsTask(t, *t.yard(all[size_t(i) % 20]), t.people[size_t(i)]);
	const double task = ms(a) / 400;
	const auto b = Clock::now();
	for (int i = 0; i < 400; ++i) gatherTask(t, t.people[size_t(i)]);
	std::printf("twenty yards of 200 tiles, 400 people: an hour %.2f ms (worst %.2f), a task %.4f, gathering %.4f\n", sum / 480, worst, task, ms(b) / 400);
}

/** Before a house is laid the player hears where its stone comes from, and that is true: laid on the first morning beside nothing but a hearth it stands within a day. */
static void sources()
{
	const int stone = D.good("tas"), clay = D.good("kil"), wood = D.good("odun");
	for (uint32_t seed = 1; seed <= 8; ++seed)
	{
		Town t;
		t.start(D, C, seed, Folk::Kor, int(seed % 3), 1);
		for (const int g : { stone, clay, wood }) WANT(sourceOf(t, g).how == Source::Comes && !sourceOf(t, g).says.empty());
		// Nothing stands on the shelf that this valley can never build, or that would never have anything to do.
		for (const BuildingDef& b : D.buildings)
		{
			if (b.phase != 1 || b.id == "ocak") continue;
			if (b.hands > 0 && b.recipes.empty() && b.beds == 0) std::printf("%s asks for hands and has no work for them\n", b.name.c_str()), ++Wrong;
			auto had = [&](const Amount& a) { if (sourceOf(t, a.good).how == Source::Nowhere) std::printf("%s needs %s: %s\n", b.name.c_str(), D.goods[size_t(a.good)].name.c_str(), sourceOf(t, a.good).says.c_str()), ++Wrong; };
			for (const Amount& a : b.cost) had(a);
			for (const Recipe& r : b.recipes) for (const Amount& a : r.in) had(a);
		}
		if (seed > 1) continue;
		std::vector<char> told(D.goods.size(), 0);
		for (const BuildingDef& b : D.buildings) if (b.phase > 0) for (const Amount& a : b.cost) if (!told[size_t(a.good)]++) std::printf("  %s: %s\n", D.goods[size_t(a.good)].name.c_str(), sourceOf(t, a.good).says.c_str());
		// The coal of the first evening lies where the hearth is laid: it goes on beside it, until the hearth takes it in.
		const int hearth = D.building("ocak"), house = D.building("kor_ev1");
		WANT(t.fires.size() == 1 && t.place(hearth, t.land.hearthX, t.land.hearthY, 0).empty());
		const Building b = t.buildings[0];
		auto beside = [&] { const FireAt& f = t.fires[0]; return f.x < float(b.x) || f.y < float(b.y) || f.x >= float(b.x + 5) || f.y >= float(b.y + 5); };
		WANT(t.fires[0].building < 0 && beside());
		bool laid = false;
		for (int r = 6; r < 16 && !laid; ++r) for (int y = -r; y <= r && !laid; ++y) for (int x = -r; x <= r && !laid; ++x) if (std::max(std::abs(x), std::abs(y)) == r) laid = t.place(house, b.x + x, b.y + y, 0).empty();
		WANT(laid && t.store[size_t(stone)] < 1);
		for (int m = 0; m < 1440; ++m) { t.tick(1. / 1440); if (!t.buildings[0].done) WANT(beside()); }
		std::printf("a house laid on the first morning: %s after a day; the fire of the evening %s\n", t.buildings[1].done ? "it stands" : "unfinished", t.fires[0].building == b.id ? "burns in the hearth" : "still burns beside it");
		WANT(t.buildings[1].done && t.fires[0].building == b.id);
	}
	// Glass, from what lies in the ground to the finished load, by the hands of the workshop.
	{
		Town t = begin(10, .3);                                               // the sea is seventy tiles away there
		WANT(t.place(D.building("ocak"), t.land.hearthX, t.land.hearthY, 0).empty());
		for (const auto& [id, makes] : { std::pair{ "kor_camci", "cam" } })
		{
			const int def = D.building(id), good = D.good(makes);
			bool laid = false;
			for (int r = 6; r < 20 && !laid; ++r) for (int y = -r; y <= r && !laid; ++y) for (int x = -r; x <= r && !laid; ++x) if (std::max(std::abs(x), std::abs(y)) == r) laid = t.place(def, t.land.hearthX + x, t.land.hearthY + y, 0).empty();
			WANT(laid);
			Building& b = t.buildings.back();
			b.built = 1; b.done = true;
			for (size_t i = 0; i < D.buildings[size_t(def)].recipes.size(); ++i) for (const Amount& o : D.buildings[size_t(def)].recipes[i].out) if (o.good == good) b.recipe = int(i);
			put(t, D.good("komur"), 4, { t.land.hearthX + 2.5f, t.land.hearthY + 6.f });
			WANT(t.ask(b.id, 2, 2).empty());
			const double from = t.day;
			while (t.day < from + 5 && t.store[size_t(good)] < 1) t.tick(1. / 1440), t.notices.clear();
			std::printf("%s: the first after %.1f days\n", D.goods[size_t(good)].name.c_str(), t.day - from);
			WANT(t.store[size_t(good)] >= 1);
		}
	}
	Town t = begin(7, 16.4);
	WANT(sourceOf(t, wood).how == Source::Asks && sourceOf(t, stone).how == Source::Comes && sourceOf(t, D.good("ot")).how == Source::Nowhere);
}
/** A field dries out: it is said once and in time, the card counts and foretells, and hands that are told to carry water do. */
static void drought()
{
	Town t = begin(7, .5);
	put(t, D.good("arpa"), 40, { t.land.hearthX + 2.5f, t.land.hearthY + 2.5f });
	const int f = yard(t, YardKind::Field, patch(t, YardKind::Field, 40));
	work(t, f);
	soil(t, f, .6f, .6f, .45f);
	hours(t, 24 * 5, .45f);
	WANT(t.notices.empty() || t.notices.back().title != raised(t.yard(f)->name));
	t.notices.clear();
	const float foretold = [&] { hours(t, 1, .05f); return lasts(t, t.yard(f)->tiles[0]); }();
	WANT(t.notices.size() == 1 && t.notices[0].title == raised(t.yard(f)->name) && t.notices[0].x >= 0 && t.yardOf[Land::at(int(t.notices[0].x), int(t.notices[0].y))] == f && t.yard(f)->says == t.notices[0].text && t.yard(f)->says.starts_with("40 tiles are thirsty."));
	std::printf("a dry field says: %s\n", t.yard(f)->says.c_str());
	// Water is carried only when the field comes before all else.
	Person& p = t.people[0];
	const Spot m = middleOf(t, f);
	p.x = m.x; p.y = m.y; p.job = f; p.load = {};
	work(t, f, 1e9f, Do::Tend);
	WANT(yardsTask(t, *t.yard(f), p).what == Do::None && t.ask(f, 3, 2).empty());
	const Task draws = yardsTask(t, *t.yard(f), p);
	WANT(draws.what == Do::Draw && draws.place == f && t.land.lie.toWater[size_t(draws.tile)] <= 2);
	yardsDone(t, p, draws);
	const Task pours = pourTask(t, p);
	WANT(p.load.n > 0 && pours.what == Do::Tend && pours.tile >= 0 && t.yardOf[size_t(pours.tile)] == f);
	const float tended = t.sown[size_t(pours.tile)].tended;
	yardsDone(t, p, pours);
	WANT(p.load.n <= 0 && !thirsty(t, pours.tile) && t.sown[size_t(pours.tile)].tended == tended);
	// It withers on the day that was foretold, and after a load of the save nothing is said twice.
	const std::string saved = t.save();
	Town u;
	WANT(u.load(D, C, saved) && u.yard(f)->thirst == t.yard(f)->thirst);
	u.notices.clear();
	const int tile = t.yard(f)->tiles[0] == pours.tile ? t.yard(f)->tiles[1] : t.yard(f)->tiles[0];
	int h = 0;
	for (; h < 24 * 9 && u.sown[size_t(tile)].crop >= 0; ++h) hours(u, 1, .05f);
	std::printf("foretold %.1f days, withered after %.1f\n", foretold, float(h) / 24);
	WANT(std::fabs(float(h) / 24 - foretold) < .3f && std::none_of(u.notices.begin(), u.notices.end(), [&](const Notice& n) { return n.title == raised(u.yard(f)->name); }));
}
int main(int, char** a)
{
	D = readData(a[1]); C.read(D);
	verbs(); bread(); drought(); frost(); woods(); islet(); wild(); marked(); sources(); saves(); many();
	return Wrong ? 1 : 0;
}
#endif
