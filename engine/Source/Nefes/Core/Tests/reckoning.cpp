#ifdef NEFES_TESTS
#include "Test.h"
#include "../Because.h"
#include "../Count.h"
#include "../Customs.h"
#include "../Elements.h"
#include "../Goods.h"
#include "../Hours.h"
#include "../Lives.h"
#include "../People.h"
#include "../Story.h"
#include "../Yards.h"
#include <algorithm>
#include <ctime>
#include <cmath>

/** The Count says when wood and food really end (docs/WINTER.md, "The Tally"): Count.cpp. */
using namespace nefes;
static Defs D;
static Craft C;

/** The Tally in a town with a house for each household and so many loads. */
static Town town(uint32_t seed, float wood, float barley, int hardness = 1)
{
	Town t;
	t.start(D, C, seed, Folk::Kor, int(seed % 3), hardness);
	t.day = 12.3;
	const int x = t.land.hearthX, y = t.land.hearthY;
	t.place(D.building("ocak"), x, y, 0);
	for (int i = 0; i < 400 && t.buildings.size() < 9; ++i) t.place(D.building(t.buildings.size() < 8 ? "kor_ev1" : "kor_firin"), x - 14 + i * 7 % 33, y - 14 + i * 11 % 31, 0);
	WANT(t.buildings.size() == 9);
	for (Building& b : t.buildings) b.built = 1, b.done = true;
	for (size_t i = 0; i < t.households.size() && i + 1 < t.buildings.size(); ++i) t.households[i].home = t.buildings[i + 1].id;
	const std::vector<Pile> all = t.piles;
	for (const Pile& p : all) take(t, p.id, p.n);
	put(t, D.good("odun"), wood, { float(x) - 2.5f, float(y) + .5f }); put(t, D.good("arpa"), barley, { float(x) - 3.5f, float(y) + .5f }); put(t, D.good("su"), 4, { float(x) - 4.5f, float(y) + .5f });
	return t;
}
static bool has(const std::string& s, const char* what) { return s.find(what) != std::string::npos; }
/** What burns the wood is named as the town calls it: no oven where there is only a Smoke Loft. */
static void names()
{
	Town t = town(7, 60, 200);
	Building& b = t.buildings.back();                                       // the Oven House
	const int id = b.id, loft = D.building("kor_isli");
	for (const int def : { b.def, loft })
	{
		t.building(id)->def = def;
		WANT(t.ask(id, 3, 1).empty());
		std::string all;
		for (const Part& p : t.count().whyFuel) all += p.text + "; ";
		if (def == loft) printf("what burns the wood: %s\n", all.c_str());
		WANT(has(all, ("The " + D.buildings[size_t(def)].name).c_str()) && !has(all, "The oven"));
	}
}
/** Nothing but a household moving into its new house: the nights in the bar do not fall because of it. */
static void movesIn()
{
	Town t = town(7, 60, 200);
	t.customs.hearths = 2;
	for (int m = 0; m < 60; ++m) t.tick(1. / 1440);                             // until everybody lives where they belong
	const int house = t.households[0].home;
	for (Building& b : t.buildings) if (t.def(b).kind == "ev" && std::none_of(t.households.begin() + 1, t.households.end(), [&](const Household& h) { return h.home == b.id; })) b.built = 0, b.done = false;      // no bed is left over for them, and no stone to build one
	while (t.hour() < 16) t.tick(1. / 1440);                                    // at three it is settled who sleeps where
	WANT(t.households[0].home < 0);
	t.building(house)->built = 1; t.building(house)->done = true;
	const float before = t.count().fuelNights;
	for (int m = 0; m < 60 && t.households[0].home < 0; ++m) t.tick(1. / 1440);
	WANT(t.households[0].home == house);
	const float after = t.count().fuelNights;
	printf("a household moves in: the wood lasts %.1f nights, before it %.1f\n", after, before);
	WANT(std::fabs(after - before) < 1.5f);
}

/** Lives on by the same rules, hour by hour, with the weather this valley really has. */
static void right()
{
	float worst = 0;
	for (uint32_t seed = 1; seed <= 20; ++seed)
		for (int hearths = 0; hearths < 3; ++hearths)
		{
			Town t = town(seed, 40 + float(seed % 4) * 12, 26, int(seed % 3));
			t.customs.hearths = hearths; t.customs.ration = int(seed % 3);
			const Reckoning r = t.count();
			WANT(r.until == 17 && r.food.size() >= 17 && r.fuel.size() >= 17 && r.water.size() >= 17);
			float eats = 0, wood = 0, food = 0;
			for (const Person& p : t.people) eats += rationOf(t, p, t.customs);
			for (int h = 0; h < 24 * 40 && (!wood || !food); ++h, t.day += 1 / 24.)
			{
				const float cold = weatherAt(t.seed, t.day, t.hardness).cold;
				float burns = .2f / 24 * float(t.customs.watch);
				for (const Building& b : t.buildings) burns += eatsADay(t, b, cold, keptAtNight(t, b, t.customs)) / 24;
				if (!wood && spend(t, D.good("odun"), burns, {}) < burns - .001f) wood = float(h) / 24;
				if (!food && spend(t, D.good("arpa"), eats / 16 / 24, {}) < eats / 16 / 24 - .001f) food = float(h) / 24;
			}
			if (r.fuelNights < float(r.sees)) { worst = std::max(worst, std::fabs(r.fuelNights - wood)); WANT(std::fabs(r.fuelNights - wood) < 2); }
			if (r.foodDays < float(r.sees)) { WANT(std::fabs(r.foodDays - food) < 1); }
		}
	std::printf("60 winters: the Count was wrong about the wood by %.1f nights at most\n", worst);
}
/** Finished, with a way around it on every side: houses wall to wall would shut people in. */
static int house(Town& t, const char* id)
{
	const int def = D.building(id);
	const BuildingDef& d = D.buildings[size_t(def)];
	auto free = [&](int x, int y) { for (int j = y - 1; j <= y + d.d; ++j) for (int i = x - 1; i <= x + d.w; ++i) if (!Land::inside(i, j) || t.taken[Land::at(i, j)] >= 0) return false; return true; };
	for (int r = 0; r < 40; ++r) for (int y = -r; y <= r; ++y) for (int x = -r; x <= r; ++x) if (std::max(std::abs(x), std::abs(y)) == r)
		if (const int bx = t.land.hearthX + x, by = t.land.hearthY + y; free(bx, by) && t.mayPlace(def, bx, by, 0).empty()) { t.place(def, bx, by, 0); t.buildings.back().built = 1; return t.buildings.back().id; }
	WANT(false);
	return -1;
}
/** The promise of docs/SURVIVAL.md: from day 13 on everybody lives, burns and eats as they do, nothing is changed, and it ends when the Count said. Free hands find nothing here: what they find is on top (docs/WINTER.md, "The Tally"). */
static void lived(uint32_t seed, float wood, float barley, int hearths, int ration)
{
	Town t;
	t.start(D, C, seed, Folk::Kor, int(seed % 3), 1);
	t.day = 12.3;
	house(t, "ocak"); for (int i = 0; i < 7; ++i) house(t, "kor_ev1");
	const int oven = house(t, "kor_firin"), yard = house(t, "kor_odunluk"), store = house(t, "ambar"), tank = house(t, "kor_sarnic");
	const std::vector<Pile> all = t.piles;
	for (const Pile& p : all) if (D.goods[size_t(p.good)].id != "alet") take(t, p.id, p.n);
	put(t, D.good("odun"), wood, middleOf(t, yard), yard); put(t, D.good("arpa"), barley, middleOf(t, store), store); put(t, D.good("su"), 40, middleOf(t, tank), tank);
	t.ask(oven, 2, 2);
	t.customs.hearths = hearths; t.customs.ration = ration;
	auto hour = [&]
	{
		// A Keeper who sees a dead hearth has it lit again.
		for (size_t i = 0; i < t.buildings.size(); ++i)
		{
			const Building b = t.buildings[i];
			if (!b.done || !t.def(b).hearth) continue;
			const FireAt* f = fireOf(t, b.id);
			if (f ? f->state != FireAt::Out || f->want == FireAt::Out : t.def(b).kind == "ev" && !keptAtNight(t, b, t.customs)) continue;
			if (!t.light(b.id, i ? t.buildings[0].id : -1).empty()) t.light(b.id, -1);
		}
		t.picked.fill(1000);
		for (int m = 0; m < 60; ++m) t.tick(1. / 1440);
	};
	for (int h = 0; h < 17; ++h) hour();                                      // everybody finds a bed
	const Reckoning r = t.count();
	const double from = t.day;
	const size_t people = t.people.size();
	// What ends first has to end when the Count said; afterwards people are too weak to go on as before.
	const bool wood_ = r.fuelNights < r.foodDays;
	const float said = std::min(r.fuelNights, r.foodDays);
	float was = 0;
	for (int h = 0; h < 24 * 14 && !was; ++h)
	{
		hour();
		const Reckoning now = t.count();
		if ((wood_ ? now.fuelNights : now.foodDays) < .25f) was = float(t.day - from);
	}
	std::printf("winter %u, hearths %d, bowls %d: %s for %.1f, it was %.1f; %zu of %zu alive\n", seed, hearths, ration, wood_ ? "wood" : "food", said, was, t.people.size(), people);
	WANT(std::fabs(said - was) < 2);
}
static void sliders()
{
	const Town t = town(3, 50, 20);
	float before = 0;
	for (int h = 0; h < 3; ++h) { const float n = t.count({ .hearths = h }).fuelNights; WANT(n > before + .5f); before = n; }
	before = 0;
	for (int k = 0; k < 3; ++k) { const float n = t.count({ .ration = k }).foodDays; WANT(n > before + 1); before = n; }
	WANT(t.count({ .ration = 1, .first = 1 }).foodDays < t.count({ .ration = 1, .first = 0 }).foodDays);      // children first costs a spoonful
	// Bread reaches further than grain, gray bread further still, and only where somebody bakes.
	Town u = t;
	WANT(u.count({ .grey = true }).foodDays == u.count().foodDays);
	u.buildings.back().hands = 2;
	const float bread = u.count().foodDays, gray = u.count({ .grey = true }).foodDays;
	WANT(bread > t.count().foodDays && gray > bread * 1.25f);
	// Wet wood gives half; what a site still wants is gone.
	Town v = town(3, 1, 20), w = town(3, 50, 20);
	put(v, D.good("odun"), 49, { 60.5f, 60.5f }, -1, 1, 1);
	const std::vector<Part> why = v.why("fuel");
	WANT(v.count().fuelNights < t.count().fuelNights * .75f && std::any_of(why.begin(), why.end(), [](const Part& p) { return has(p.text, "is wet"); }));
	w.buildings.back().done = false; w.buildings.back().built = 0;
	const float bound = w.count().fuelNights;
	put(w, D.good("odun"), 10, {}, w.buildings.back().id);
	WANT(bound < t.count().fuelNights && w.count().fuelNights > bound);
	// What spoils is not eaten, and seed is not food.
	Town f = town(3, 50, 1);
	put(f, D.good("balik"), 40, { 60.5f, 60.5f });
	WANT(f.count().foodDays < 7 && has(f.why("food")[0].text + f.why("food")[1].text, "goes bad"));
	Town s = town(3, 50, 20);
	Yard y;
	y.id = s.nextId++; y.crop = 0;
	for (int i = 0; i < 80; ++i) y.tiles.push_back(int(Land::at(20 + i % 10, 20 + i / 10)));
	s.yards.push_back(y);
	WANT(s.count().foodDays < t.count().foodDays - 1.5f);
	for (int i : y.tiles) s.sown[size_t(i)] = { 0, true, .8f, 2, -1, .8f }, s.fields.strength[size_t(i)] = .6f, s.fields.depth[size_t(i)] = .7f;                          // still standing, ripe in two days
	float stands = 0, eats = 0;
	for (int i : y.tiles) stands += yieldOf(s, i);
	for (const Person& p : s.people) eats += rationOf(s, p, s.customs);
	const float gain = s.count().foodDays - t.count().foodDays;
	WANT(gain > 3 && gain < .85f * stands / eats);                            // some of it falls before it is cut, and some is the next seed
	// Why it is no more: tired soil before thin soil, weeds, and the weather by the name of what happened.
	for (int i : y.tiles) s.sown[size_t(i)].fair = .5f, s.sown[size_t(i)].tended = 0;
	s.yards.back().why = because(s, { .key = "frosted", .yard = y.id });
	const std::vector<Part> poor = s.why("yield", y.id);
	WANT(poor.size() == 4 && poor[0].text == "Weeds" && poor[1].text == "Frost" && poor[1].cause >= 0 && poor[2].text == "Tired soil" && poor[3].text == "Thin soil");
}
static void says()
{
	auto short_ = [](float food, float fuel, float water) { Reckoning r; r.until = 17; r.foodDays = food; r.fuelNights = fuel; r.waterDays = water; return countSays({}, r); };
	WANT(short_(30, 30, 30) == "Everything lasts until the next harvest.");
	WANT(short_(30, 17.5f, 30) == "The wood just about lasts until the next harvest.");
	WANT(short_(12.5f, 8.2f, 30) == "The wood ends nine nights before the harvest, the food five days.");
	WANT(short_(16.5f, 30, 30) == "The food ends one day before the harvest.");
	WANT(short_(.5f, 8.2f, 30) == "The food ends today, and the wood ends nine nights before the harvest.");
	WANT(short_(5, 8.2f, 3) == "There isn't enough water for the days when the stream is frozen." && short_(5, 8.2f, .4f) == "The water ends today." && short_(5, 8.2f, 6) == "The food ends twelve days before the harvest, the wood nine nights.");
	WANT(short_(3.2f, 8.2f, 30) == "The food ends in three days, and the wood ends nine nights before the harvest." && short_(12.5f, .4f, 30) == "Tonight's wood isn't in yet, and the food ends five days before the harvest.");
	auto far_ = [](float near, float all, float food) { Reckoning r; r.until = 12; r.foodDays = food; r.fuelNights = near; r.fuelAll = all; r.waterDays = 30; return countSays({}, r); };
	WANT(far_(4.2f, 15.4f, 30) == "Four nights at the hearth, eleven more far out in the woods." && far_(1.5f, 3, 30) == "One night at the hearth, two more far out in the woods.");
	WANT(far_(.6f, 11, 9) == "Not a night's wood at the hearth, eleven more far out in the woods. The food ends three days before the harvest." && far_(4.2f, 4.6f, 30) == "The wood ends eight nights before the harvest.");
	Town t = town(5, 40, 18);
	WANT(countSays(t, [] { Reckoning r; r.until = 17; r.foodDays = 12.5f; r.fuelNights = .4f; r.waterDays = 30; r.tonight = 2; return r; }()) == "The building takes tonight's wood, and the food ends five days before the harvest.");
	Town w = t;
	w.day = 17;
	WANT(countSays(w, [] { Reckoning r; r.until = 17; r.foodDays = 1.5f; r.waterDays = 30; return r; }()) == "There isn't enough wood for tonight, and the food ends tomorrow.");
	w.winter = true; w.day = 1.3; w.yards.clear();
	WANT(countSays(w, [] { Reckoning r; r.until = 13; r.foodDays = 19.4f; r.fuelNights = .4f; r.waterDays = 30; return r; }()) == "Nothing is sown yet, and the food ends in nineteen days.");
	WANT(countSays(w, [] { Reckoning r; r.until = 13; r.foodDays = r.sees = 19; r.waterDays = 30; return r; }()) == "Nothing is sown yet.");
	w.day = 7;
	WANT(countSays(w, [] { Reckoning r; r.until = 7; r.foodDays = 1.2f; r.fuelNights = 9; r.waterDays = 30; return r; }()) == "Nothing was sown this spring, and the food ends tomorrow.");
	const Reckoning r = t.count();
	std::printf("%s\n", countSays(t, r).c_str());
	for (const auto* parts : { &r.whyFood, &r.whyFuel, &r.whyWater })
	{
		WANT(!parts->empty());
		for (const Part& p : *parts) { WANT(p.much > 0 && !p.text.empty()); std::printf("  %5.1f  %s\n", p.much, p.text.c_str()); }
		for (size_t i = 1; i < parts->size(); ++i) WANT((*parts)[i - 1].much >= (*parts)[i].much);
	}
	Person& p = t.people[4];
	p.body.ill[size_t(Ill::Cold)] = .5f; p.body.ill[size_t(Ill::Lung)] = .2f; p.body.why[size_t(Ill::Cold)] = because(t, { .key = "cold", .person = p.id });
	const std::vector<Part> weak = t.why("strength", p.id);
	WANT(weak.size() == 2 && weak[0].cause == p.body.why[size_t(Ill::Cold)] && !t.chain(weak[0].cause).empty());
	for (const char* what : { "warm", "fed", "watered", "rested", "strength", "trust", "fire", "yield", "nonsense" }) for (int id : { -1, 0, p.id, t.buildings[1].id }) (void)t.why(what, id);
}
static void odd()
{
	// Nobody there, nothing there, any day of the year.
	Town t;
	t.start(D, C, 2, Folk::Kor, 1, 2);
	for (int d = 0; d < 45; ++d) { t.day = d + .3; const Reckoning r = t.count(); WANT(r.until >= 1 && r.until <= 30 && std::isfinite(r.foodDays) && std::isfinite(r.fuelNights) && std::isfinite(r.waterDays) && !countSays(t, r).empty()); }
	t.people.clear(); t.piles.clear(); t.fires.clear(); t.households.clear();
	const Reckoning r = t.count();
	WANT(std::isfinite(r.foodDays) && std::isfinite(r.fuelNights));
	Town u = town(1, 50, 20);
	for (int i = 0; u.people.size() < 400; ++i) { Person p = u.people[size_t(i)]; p.id = u.nextId++; u.people.push_back(p); }
	double ms = 1e9;                                                                            // the processor's time and the best of five: by the clock on the wall a full laptop made 23 ms of 3
	for (int k = 0; k < 5; ++k) { const std::clock_t from = std::clock(); for (int i = 0; i < 20; ++i) (void)u.count({ .hearths = 1 }); ms = std::min(ms, 1000. * double(std::clock() - from) / CLOCKS_PER_SEC / 20); }
	std::printf("one Count of 400 people: %.2f ms\n", ms);
	WANT(ms < 12);                                                                              // with all the checks of a test build; a slider asks again in every frame
}
/** The morning says once that it won't do, and what it proposes is true. */
static void warns()
{
	auto said = [](Town& t, const char* title) { t.notices.clear(); countMorning(t); std::string s; for (const Notice& n : t.notices) if (n.title == title) s = n.text; return s; };
	int second = 0, one = 0, none = 0;
	for (float wood = 0; wood < 44; wood += wood < 8 ? 1 : 4)
	{
		Town t = town(1, wood, 300);
		t.day = 16.25; t.fires.clear();
		const std::string s = said(t, "The woodpile");
		WANT(s.empty() == (t.reckoning.tonight >= 1));
		if (has(s, "second hearth it lasts until")) { ++second; WANT(t.count({ .hearths = 1 }).tonight >= 1); }
		if (has(s, "for everybody it lasts until")) { ++one; WANT(t.count({ .hearths = 1 }).tonight < 1 && t.count({ .hearths = 2 }).tonight >= 1); }
		if (has(s, "hardly any")) { ++none; WANT(t.count({ .hearths = 2 }).tonight < .3f); }
	}
	WANT(second && one && none);
	Town t = town(1, 0, 300);
	t.fires.clear();
	t.day = 14.25; WANT(said(t, "The woodpile").empty());                         // in autumn the Tally is there for it
	t.day = 15.25; WANT(!said(t, "The woodpile").empty());
	Town u = town(1, 0, 300);
	customsRead(u, customsWrite(t)); u.fires.clear(); u.day = 16.25; WANT(said(u, "The woodpile").empty());      // a loaded town does not say it again
	t.day = 17.25; WANT(said(t, "The woodpile").empty());
	t.day = 18.25; WANT(!said(t, "The woodpile").empty());
	put(t, D.good("odun"), 60, { float(t.land.hearthX) - 2.5f, float(t.land.hearthY) + .5f }); t.day = 19.25; WANT(said(t, "The woodpile").empty() && t.word.woodTold < 0);

	Town f = town(1, 600, 15);
	f.day = 12.25; WANT(said(f, "The store").empty());
	f.day = 13.25; const std::string s = said(f, "The store");
	WANT(has(s, "With full bowls it's empty ") && f.count({ .ration = 2 }).foodDays >= f.reckoning.foodDays);
	std::printf("%s\n", s.c_str());
	for (f.day = 14.25; f.day < 20; ++f.day) WANT(said(f, "The store").empty());
	Town lean = town(1, 600, 15), rich = town(1, 600, 300);
	lean.day = rich.day = 13.25; lean.customs.ration = 1; WANT(said(lean, "The store").empty() && said(rich, "The store").empty());
}
/** The bar shows Town::reckoning, the Tally counts on its own: the same at every hour, it moves with the fires, and nothing is said about days the Count doesn't see. */
static void hourly()
{
	Town t;
	t.start(D, C, 3, Folk::Kor, 0, 1);
	const float first = t.reckoning.fuelNights;
	WANT(first > 1 && t.reckoning.sees >= 20 && t.reckoning.fuel.size() == t.reckoning.food.size());
	WANT(t.place(D.building("ocak"), t.land.hearthX, t.land.hearthY, 0).empty());
	float before = first;
	int moved = 0;
	for (int m = 0; m < 2160; ++m)
	{
		t.tick(1. / 1440); t.notices.clear();
		if (m % 60 != 1) continue;                                             // a minute after it was counted
		const Reckoning now = t.count(), &bar = t.reckoning;
		WANT(std::fabs(now.fuelNights - bar.fuelNights) < .5f && std::fabs(now.foodDays - bar.foodDays) < .5f && now.until == bar.until);
		WANT(bar.fuelNights <= float(bar.sees) && bar.foodDays <= float(bar.sees) && bar.waterDays <= float(bar.sees));
		moved += bar.fuelNights != before; before = bar.fuelNights;
	}
	std::printf("the wood of the first morning lasts %.1f nights, after a day and a half with a hearth %.1f; it moved in %d of 36 hours\n", first, before, moved);
	WANT(moved > 20 && before < first);
	Town full = town(1, 5000, 5000);
	WANT(full.count().fuelNights == float(full.count().sees) && full.count().foodDays == float(full.count().sees));
}
/** From the end of summer on the nights are those the fires really get: what lies far out in the woods counts only as fast as it is carried in. In summer all of it counts, and whether more has to be felled goes by all of it at any time. */
static void farOut()
{
	Town t = town(1, 6, 300), u = town(1, 6, 300);
	for (Town* x : { &t, &u }) x->fires.clear();
	const Spot h{ t.land.hearthX + 2.5f, t.land.hearthY + 2.5f };
	const float side = h.x > MapSize / 2 ? -1 : 1;
	put(t, D.good("odun"), 120, { h.x + side * 55, h.y }); put(u, D.good("odun"), 120, { h.x + side * 20, h.y });
	for (const double day : { 6.25, 17.25, 21.25 })
	{
		t.day = u.day = day;
		const Reckoning a = t.count(), b = u.count();
		std::printf("day %.0f: 120 loads 55 tiles off last %.1f nights, tonight %.1f; 20 tiles off %.1f and %.1f. %s\n", day, a.fuelNights, a.tonight, b.fuelNights, b.tonight, countSays(t, a).c_str());
		WANT(std::fabs(a.fuelAll - b.fuelAll) < .1f && b.fuelAll == b.fuelNights);
		if (day < 8) WANT(a.fuelNights == a.fuelAll && a.tonight == b.tonight);
		else WANT(a.fuelNights < .4f * b.fuelNights && a.tonight < .5f * b.tonight);
	}
}
/** In the frost only what really comes in counts, not what could. */
static void hauled()
{
	Town t = town(1, 4, 300);
	const Spot h{ t.land.hearthX + 2.5f, t.land.hearthY + 2.5f }, out{ h.x + (h.x > MapSize / 2 ? -55.f : 55.f), h.y };
	const int wood = D.good("odun");
	put(t, wood, 90, out);
	t.day = 16.25;
	const Reckoning none = t.count();
	std::printf("4 loads at home and 90 far out: %.1f nights when nobody brings any. %s\n", none.fuelNights, countSays(t, none).c_str());
	WANT(farOut(t, out) == 1 && farOut(t, h) == 0 && none.fuelNights < 1 && none.fuelAll > none.fuelNights + 1 && has(countSays(t, none), "more far out in the woods."));
	Load l{ wood, 1 };
	l.far = 1;
	for (int k = 0; k < 24 * 6; ++k) { if (k % 8 == 0) countHauled(t, l, h); countHauled(t, l, out); countHour(t); }
	const float some = t.count().fuelNights;
	std::printf("three loads a day: counted as %.1f, %.1f nights\n", t.word.hauled, some);
	WANT(std::fabs(t.word.hauled - 3) < .6f && some > none.fuelNights);
}
/** Somebody is half frozen and the wood won't do: said once, short enough for the slip (180 letters, NefesBar.cpp), and what it proposes is there. */
static void freezes()
{
	auto said = [](Town& t) { t.notices.clear(); countHour(t); std::string s; for (const Notice& n : t.notices) if (has(n.title, " is freezing ")) { s = n.text; WANT(s.size() <= 180 && n.person == t.people[3].id); } return s; };
	auto freeze = [](Town& t) { t.day = 17.4; t.fires.clear(); for (Person& p : t.people) p.body.warm = .1f, p.body.chilled = 16.8; t.people[3].stage = Stage::Grown; t.people[3].body.ill[size_t(Ill::Cold)] = .5f; };
	int one = 0, down = 0;
	for (float wood = 0; wood < 44; wood += wood < 8 ? 1 : 4)
	{
		Town t = town(1, wood, 300);
		freeze(t);
		const std::string s = said(t);
		WANT(s.empty() == (t.count().tonight >= 1));
		if (has(s, "everybody to the Common Hearth")) { ++one; WANT(t.count({ .hearths = 2 }).tonight >= 1); }
		if (has(s, "Take down the Oven House: ")) { ++down; WANT(t.count({ .hearths = 2 }).tonight < 1); }      // the one house that is nobody's bed
	}
	WANT(one && down);
	{
		Town t = town(1, 200, 300);                                            // wood enough: not on the first evening, but when it is the second day, and with what the matter is
		freeze(t);
		const int home = t.buildings.back().id;
		t.people[3].body.why[size_t(Ill::Cold)] = because(t, { .key = "cold", .person = t.people[3].id, .because = because(t, { .key = "fire_out", .building = home, .because = because(t, { .key = "wood_wet" }) }) });
		WANT(t.count().tonight >= 1);
		for (Person& p : t.people) p.body.chilled = 17.1;
		WANT(said(t).empty() && !t.word.coldWhy);
		for (Person& p : t.people) p.body.chilled = 16.8;
		const std::string s = said(t);
		std::printf("%s\n", s.c_str());
		WANT(has(s, "went out.") && has(s, "The wood was wet.") && !has(s, "Take down") && said(t).empty() && t.word.coldWhy);
		for (const Pile& q : std::vector<Pile>(t.piles)) if (D.goods[size_t(q.good)].burns > 0) take(t, q.id, q.n);
		WANT(has(said(t), "won't live") && t.word.coldTold);                   // now the wood is gone as well: that is said besides
	}
	Town t = town(1, 0, 300);
	freeze(t);
	t.people[3].body.ill[size_t(Ill::Cold)] = .3f; t.people[3].stage = Stage::Child; WANT(said(t).empty());
	freeze(t); WANT(has(said(t), "Nobody has been warm since yesterday") && said(t).empty());
	Town u = town(1, 0, 300);
	freeze(u); customsRead(u, customsWrite(t)); WANT(said(u).empty());      // a loaded town does not say it again
	for (Person& p : t.people) p.body.chilled = -1;
	WANT(said(t).empty() && t.word.coldTold);                                  // an hour of sun
	t.people[3].body.ill[size_t(Ill::Cold)] = .1f; WANT(said(t).empty() && !t.word.coldTold);
	freeze(t); for (size_t i = t.buildings.size(); i-- > 0;) if (t.def(t.buildings[i]).id != "ocak") t.remove(t.buildings[i].id);
	for (const Pile& p : std::vector<Pile>(t.piles)) if (p.good == D.good("odun")) take(t, p.id, p.n);
	const std::string s = said(t);
	WANT(has(s, "before dark"));
	std::printf("%s\n", s.c_str());
}
/** Nobody is left: said once, with what the graves have in common, kept in the save, and silence after it. */
static void ends()
{
	auto start = [] { Town t; t.start(D, C, 4, Folk::Kor, 1, 1); t.day = 18.4; return t; };
	Town t = start();
	for (int i = 0; !t.people.empty(); ++i)
	{
		const int who = t.people[0].id;
		if (i < 2) { leave(t, who, because(t, { .key = "left", .person = who })); continue; }
		const int first = i < 5 ? because(t, { .key = "watch_half" }) : because(t, { .key = "wood_uncut" });
		const int fire = because(t, { .key = "fire_out", .building = i < 5 ? 1 : 2, .because = first });
		WANT(t.ending.day < 0);
		die(t, who, because(t, { .key = "died_cold", .person = who, .because = because(t, { .key = "cold", .person = who, .much = 2, .because = fire }) }));
	}
	const Ending& e = t.ending;
	std::printf("%s. %s\n", e.title.c_str(), e.text.c_str());
	for (const Part& p : e.causes) std::printf("  %2.0f %s %s\n", p.much, p.text.c_str(), p.would.c_str());
	WANT(e.day == t.day && e.grave == t.graves.back().id && e.x > 0 && e.text.size() < 220 && !has(e.text, "{"));
	WANT(has(e.text, "the last of twenty-four, on the fourth day of the first winter: twenty-two died here, two took the boat."));
	WANT(e.causes.size() == 2 && e.causes[0].much == 19 && has(e.causes[0].text, "Too little wood") && e.causes[1].much == 3 && !e.causes[1].would.empty() && t.chain(e.causes[1].cause).size() == 4);
	const std::string saved = t.save();
	Town u; WANT(u.load(D, C, saved)); WANT(u.save() == saved && u.ending.text == e.text && u.ending.causes.size() == 2);
	Json old = hoursWrite(t); old.set("ending", Json()); hoursRead(u, old); WANT(u.ending.day == t.graves.back().died && u.ending.causes.size() == 2 && !has(u.ending.text, "boat"));      // a save from before it was kept
	t.notices.clear();
	t.tick(9);
	WANT(t.notices.empty() && t.requests.empty() && t.rites.empty() && storyNow(t).empty() && t.people.empty() && e.day < 19);
	// One reason for all of them: what came just before it goes along.
	Town w = start();
	while (!w.people.empty()) { const int who = w.people[0].id; die(w, who, because(w, { .key = "died_cold", .person = who, .because = because(w, { .key = "wood_short", .because = because(w, { .key = "wood_uncut" }) }) })); }
	WANT(w.ending.causes.size() == 2 && has(w.ending.causes[0].text, "Too little") && w.ending.causes[1].much == 24);
	Town v = start();
	while (!v.people.empty()) leave(v, v.people[0].id, -1);
	WANT(v.ending.day == v.day && v.ending.grave < 0 && v.ending.causes.empty() && has(v.ending.text, "All of them took the boat."));
	std::printf("%s\n", v.ending.text.c_str());
}
int main(int, char** a)
{
	D = readData(a[1]);
	C.read(D);
	right(); movesIn(); names();
	lived(1, 150, 40, 0, 0); lived(2, 120, 40, 1, 1); lived(4, 40, 40, 2, 0); lived(12, 600, 15, 0, 1);      // of forty such winters 37 were right to within two days, the others to within 3.1: a mild January, bread gone bad
	sliders(); says(); odd();
	warns();
	hourly();
	farOut(); hauled();
	freezes();
	ends();
	return Wrong != 0;
}
#endif
