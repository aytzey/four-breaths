#ifdef NEFES_TESTS
#include "Test.h"
#include "../Because.h"
#include "../Customs.h"
#include "../Elements.h"
#include "../Goods.h"
#include "../Lives.h"
#include "../Work.h"
#include "../Yards.h"
#include <chrono>
#include <cmath>
#include <cstring>
#include <functional>
#include <set>

/** Bodies, households, births and deaths (Lives.cpp). What the other parts would say (weather, fires, food at hand) is set by hand where it matters. */
using namespace nefes;
static Defs D;
static Craft C;
static float& ill(Person& p, Ill i) { return p.body.ill[size_t(i)]; }
static Town begin(uint32_t seed, double day = 0)
{
	Town t;
	t.start(D, C, seed, Folk::Kor, int(seed % 3), 1);
	if (day > 0) { t.day = day; for (Person& p : t.people) p.body.ate = day; }
	return t;
}
/** A finished house near the hearth. */
static int house(Town& t, const char* id = "kor_ev1")
{
	const int def = D.building(id);
	for (int r = 3; r < 40; ++r) for (int y = -r; y <= r; ++y) for (int x = -r; x <= r; ++x)
		if (std::max(std::abs(x), std::abs(y)) == r && t.place(def, t.land.hearthX + x, t.land.hearthY + y, 0).empty()) { t.buildings.back().built = 1; t.buildings.back().done = true; return t.buildings.back().id; }
	WANT(!"no room for a house");
	return -1;
}
static void fire(Town& t, int building, FireAt::State s)
{
	FireAt f;
	f.id = t.nextFire++; f.building = building; f.state = s; f.fuel = 1000;
	const Spot m = middleOf(t, building);
	f.x = m.x; f.y = m.y;
	t.fires.push_back(f);
}
/** An hour in which nothing moves but Lives: nobody walks, works or decides. */
static void hour(Town& t)
{
	const int64_t h = int64_t(t.day * 24 + .5) + 1;
	for (int m = 0; m < 60; ++m) livesMinute(t, (h - 1) * 60 + m);
	t.day = double(h) / 24;
	livesHour(t);
	if (h % 24 == 3) causesKeep(t);
	if (h % 24 == 4) livesMorning(t);
}
/** Lets time go by, with every body as well as can be, apart from what `spoil` does to it. */
static void live(Town& t, double days, const std::function<void(Person&)>& spoil = {})
{
	for (int h = 0; h < int(std::lround(days * 24)); ++h)
	{
		for (Person& p : t.people)
		{
			p.body.fed = p.body.watered = p.body.warm = p.body.rested = 1;
			ill(p, Ill::Cold) = 0;
			if (spoil) spoil(p);
		}
		hour(t); t.notices.clear();
	}
}
/** Nobody who is gone is known anywhere, apart from the graves and their kin. */
static void sound(const Town& t)
{
	std::set<int> dead;
	for (const Grave& g : t.graves) { dead.insert(g.person); WANT(g.household < 0 || household(t, g.household) || std::none_of(t.people.begin(), t.people.end(), [&](const Person& p) { return p.kin.household == g.household; })); }
	auto known = [&](int id) { return id < 0 || t.person(id) || dead.count(id); };
	for (const Building& b : t.buildings) for (int i : b.people) WANT(t.person(i) && (t.person(i)->home == b.id || t.person(i)->job == b.id));
	for (const Yard& y : t.yards) for (int i : y.people) WANT(t.person(i));
	for (const FireAt& f : t.fires) WANT(f.minder < 0 || t.person(f.minder));
	std::set<int> once;
	for (const Household& h : t.households) { WANT(!h.members.empty() && (h.home < 0 || t.building(h.home))); for (int m : h.members) WANT(t.person(m) && t.person(m)->kin.household == h.id && once.insert(m).second); for (int k : h.coalKin) WANT(household(t, k)); }
	WANT(once.size() == t.people.size());
	for (const Person& p : t.people)
	{
		WANT(p.friendId < 0 || (t.person(p.friendId) && t.person(p.friendId)->friendId == p.id));
		WANT((p.task.who < 0 || t.person(p.task.who) || dead.count(p.task.who)) && (p.home < 0 || t.building(p.home)));
		WANT(known(p.kin.mother) && known(p.kin.father) && known(p.kin.mate));
		for (int c : p.kin.children) WANT(known(c));
		for (int w : p.body.why) WANT(w <= 0 || causeAt(t, w));
		for (float v : p.body.ill) WANT(v >= 0 && v <= 1);
		WANT(p.kin.household >= 0 && std::isfinite(p.body.strength));
	}
}
static bool says(const Town& t, int cause, const char* key) { for (const Cause* c = causeAt(t, cause); c; c = causeAt(t, c->because)) if (c->key == key) return true; return false; }
static bool ours(const Town& t, int cause) { for (const Cause* c = causeAt(t, cause); c; c = causeAt(t, c->because)) if (c->ours) return true; return false; }

static void morning()
{
	std::set<std::string> towns;
	for (uint32_t seed = 1; seed <= 12; ++seed)
	{
		Town t = begin(seed);
		sound(t);
		int stages[5]{}, callers = 0, mates = 0, lonely = 0;
		std::array<float, 8> best{};
		std::string all;
		for (const Person& p : t.people)
		{
			++stages[size_t(p.stage)]; callers += p.caller; lonely += p.friendId < 0; mates += p.kin.mate >= 0; all += p.name;
			for (size_t s = 0; s < 8; ++s) best[s] = std::max(best[s], p.skill[s]);
			for (int c : p.kin.children) WANT(t.person(c)->born - p.born > 100 && (t.person(c)->kin.mother == p.id || t.person(c)->kin.father == p.id));
			WANT(t.day - p.born < 19 * 20);
		}
		WANT(t.people.size() == 24 && t.households.size() == 7 && stages[1] == 5 && stages[4] == 3 && stages[0] == 0 && mates == 14 && callers >= 2 && callers <= 3 && lonely <= 4 && t.people[0].name == "Orukan");
		for (float b : best) WANT(b >= .4f);
		towns.insert(all);
	}
	WANT(towns.size() == 12);
}
/** Without a bite: two days on what is left, five more until the end; the first ones are the old. */
static void hunger()
{
	Town t = begin(3, 6);
	t.piles.clear(); std::fill(t.store.begin(), t.store.end(), 0.f);
	float first = 0, felt = 0, last = 0, half = 0;
	const double from = t.day;
	for (Person& p : t.people) p.body.fed = 1;
	for (int h = 0; h < 24 * 12 && !t.people.empty(); ++h)
	{
		for (Person& p : t.people) p.body.watered = p.body.warm = p.body.rested = 1, ill(p, Ill::Cold) = ill(p, Ill::Fever) = 0;
		hour(t);
		const float d = float(t.day - from);
		for (const Person& p : t.people) if (p.stage == Stage::Grown) { if (!felt && p.body.ill[0] > 0) felt = d; if (!half && p.body.strength < .5f) half = d; }
		for (const Grave& g : t.graves) if (g.stage == Stage::Grown) { if (!first) first = d; last = d; }
		sound(t);
	}
	std::printf("hunger: felt after %.1f days, half as strong after %.1f, grown ones die after %.1f to %.1f\n", felt, half, first, last);
	WANT(felt > 1.9f && felt < 2.2f && half < first - 2 && first > 6.7f && last < 8.5f && t.people.empty());
	for (const Grave& g : t.graves) WANT(says(t, g.why, "died_hunger") && says(t, g.why, "hungry") && says(t, g.why, "store_empty") && ours(t, g.why) && g.died - from > 4.5);
	// On Gentle they get weak, and nobody dies of it.
	Town u;
	u.start(D, C, 3, Folk::Kor, 0, 0);
	live(u, 14, [](Person& p) { p.body.fed = 0; });
	WANT(u.graves.empty() && u.people.size() == 24 && u.people[0].body.strength == 0);
}
/** One house has a fire and one has none. */
static void cold()
{
	Town t = begin(5, 16.8);
	const int warm = house(t), dark = house(t);
	fire(t, warm, FireAt::Burning);
	std::vector<int> in[2] = { t.households[1].members, t.households[2].members };
	t.households[1].home = warm; t.households[2].home = dark;
	t.households[1].proud = t.households[2].proud = false;      // a proud one says "It keeps." and not that there was no fire
	const double from = t.day;
	double feltAt = 0;
	for (int h = 0; h < 24 * 6; ++h)
	{
		for (Person& p : t.people)
		{
			p.body.fed = p.body.watered = p.body.rested = 1; ill(p, Ill::Fever) = 0;
			const int b = p.kin.household == t.households[1].id ? warm : p.kin.household == t.households[2].id ? dark : -1;
			if (b < 0) { p.body.warm = 1; ill(p, Ill::Cold) = 0; continue; }
			p.home = b; p.task = {}; p.task.what = Do::Sleep; p.task.place = b; p.task.there = true; p.task.hours = 99;
		}
		const Spot m = middleOf(t, warm);
		t.fields.fire[Land::at(int(m.x), int(m.y))] = .8f;
		hour(t);
		for (int i : in[1]) if (Person* p = t.person(i); p && !feltAt && ill(*p, Ill::Cold) > .1f) feltAt = t.day - from;
		if (h == 60)
		{
			for (int i : in[0]) WANT(ill(*t.person(i), Ill::Cold) == 0 && t.person(i)->body.warm > .7f);
			for (int i : in[1]) if (Person* p = t.person(i)) WANT(ill(*p, Ill::Cold) > .3f && says(t, p->body.why[2], "no_fire") && ours(t, p->body.why[2]) && p->body.strength < .7f);
		}
	}
	std::printf("cold: felt after %.1f days in a dark house in winter, %zu of %zu dead after 6\n", feltAt, t.graves.size(), in[1].size());
	WANT(!t.graves.empty());
	for (const Grave& g : t.graves) { WANT(says(t, g.why, "died_cold")); if (&g == &t.graves[0]) for (const Part& p : t.chain(g.why)) std::printf("  %s\n", p.text.c_str()); }
}
/** A town without any fire in deep winter: the first grave is a warning. Half a day later more than half still live, and the strongest outlive it by more than a day. */
static void unequal()
{
	const double from = 16.8;
	Town t = begin(5, from);
	double first = 0, last = 0;
	size_t then = 0;
	for (int h = 0; h < 24 * 6 && !t.people.empty(); ++h)
	{
		for (Person& p : t.people) p.body.fed = p.body.watered = p.body.rested = 1, p.body.warm = 0, ill(p, Ill::Fever) = 0;
		const size_t had = t.people.size();
		hour(t);
		if (t.people.size() < had) last = t.day, first = first > 0 ? first : t.day;
		if (first > 0 && t.day < first + .5) then = t.people.size();
	}
	std::printf("unequal: without a fire the first dies after %.1f days, half a day later %zu live, the last dies after %.1f\n", first - from, then, last - from);
	WANT(first > from + .5 && then > 12 && last > first + 1);
}
/** What is said of somebody who is cold is where the warmth of the last day was lost. */
static void whereCold()
{
	auto why = [](int place, int hearths, bool lit, bool proud, float wear)       // place: 0 out in the open, 1 the Common Hearth, 2 their house
	{
		Town t = begin(5, 16.8);
		const int hearth = house(t, "ocak"), home = house(t);
		fire(t, hearth, FireAt::Burning); fire(t, home, lit ? FireAt::Low : FireAt::Out);
		t.customs.hearths = hearths; t.building(home)->wear = wear;
		if (hearths == 2) t.building(home)->night = hearth;
		Household& h = t.households[1];
		h.home = home; h.proud = proud;
		const int who = h.members[0];
		for (int i = 0; i < 48; ++i)
		{
			for (Person& p : t.people)
			{
				p.body.fed = p.body.watered = p.body.rested = 1; p.task = {};
				if (p.id != who) { p.body.warm = 1; ill(p, Ill::Cold) = 0; continue; }
				p.home = home; p.x = t.land.hearthX + 9.5f; p.y = t.land.hearthY + 9.5f;
				if (place > 0) p.task.what = Do::Sleep, p.task.place = place == 1 ? hearth : home, p.task.there = true, p.task.hours = 99;
			}
			std::fill(t.fields.fire.begin(), t.fields.fire.end(), 0.f);
			hour(t);
			if (Person* p = t.person(who); !p || ill(*p, Ill::Cold) > .35f) break;
		}
		const Person* p = t.person(who);
		std::string all;
		for (const Cause* c = p ? causeAt(t, p->body.why[size_t(Ill::Cold)]) : nullptr; c; c = causeAt(t, c->because)) all += c->key + " ";
		return all;
	};
	const std::string got[] = { why(0, 0, true, false, 0), why(1, 2, false, true, 0), why(2, 2, false, true, 0), why(2, 0, false, true, 0), why(2, 0, false, false, 0), why(2, 0, true, false, .6f) };
	const std::string want[] = { "cold out_long ", "cold open_hearth one_hearth ", "cold no_fire one_hearth ", "cold keeps ", "cold no_fire unlit ", "cold leaky worn " };
	for (int i = 0; i < 6; ++i) { if (got[i] != want[i]) std::printf("cold %d: %s\n", i, got[i].c_str()); WANT(got[i] == want[i]); }
}
/** The first two nights, before anybody can have a bed: beside a fire that burns low everybody lives, however hard the valley; without one it is the weakest who die first, and not before the second night. */
static void firstNights()
{
	size_t dead = 0;
	for (int hard = 0; hard < 3; ++hard) for (uint32_t seed = 1; seed < 7; ++seed) for (const bool lit : { true, false })
	{
		Town t;
		t.start(D, C, seed, Folk::Kor, int(seed % 3), hard);
		int hearth = -1;
		if (lit)
		{
			WANT(t.place(D.building("ocak"), t.land.hearthX, t.land.hearthY, 0).empty());
			t.buildings.back().built = 1; t.buildings.back().done = true; hearth = t.buildings.back().id;
			fire(t, hearth, FireAt::Low);
		}
		while (t.day < 2.25)
		{
			const int h = int(t.day * 24 + .5) % 24;
			const bool dark = h >= 20 || h < 6;
			for (Person& p : t.people)
			{
				p.body.fed = p.body.watered = p.body.rested = 1; p.task = {};
				if (dark || (lit && p.body.warm < .5f)) p.task.what = dark ? Do::Sleep : Do::WarmUp, p.task.place = hearth, p.task.there = true, p.task.hours = 99;
			}
			if (lit) { const Spot m = middleOf(t, hearth); t.fields.fire[Land::at(int(m.x), int(m.y))] = .4f; }
			hour(t);
			if (lit) for (const Person& p : t.people) WANT(p.body.ill[size_t(Ill::Cold)] < .5f);
		}
		WANT(!lit || t.graves.empty());
		if (!lit) dead += t.graves.size();
		for (const Grave& g : t.graves)
		{
			WANT(g.died >= 1.75 && (g.stage == Stage::New || g.stage == Stage::Old || g.died > 2));
			WANT(says(t, g.why, "no_hearth") && ours(t, g.why));
		}
	}
	std::printf("two nights without any fire: %zu dead in 18 towns\n", dead);
}
/** Everybody is sent into the woods as the urgent thing, the store and the jars are empty: they look for food and water all the same, and the woods say so. */
static void atWork()
{
	size_t dead = 0, ill = 0, felled = 0;
	for (uint32_t seed = 1; seed < 5; ++seed)
	{
		Town t = begin(seed, 5.25);
		WANT(t.place(D.building("ocak"), t.land.hearthX, t.land.hearthY, 0).empty());
		t.buildings.back().built = 1; t.buildings.back().done = true;
		fire(t, t.buildings.back().id, FireAt::Burning);
		std::vector<int> tiles;
		for (const Plant& p : t.land.plants) if (const int i = int(Land::at(int(p.x), int(p.y))); !p.gone && tree(p) && std::hypot(p.x - t.land.hearthX, p.y - t.land.hearthY) < 40 && tiles.size() < 100 && std::find(tiles.begin(), tiles.end(), i) == tiles.end()) tiles.push_back(i);
		WANT(t.draw(YardKind::Wood, tiles).empty() && t.ask(t.yards[0].id, 24, 2).empty());
		for (const Pile& q : std::vector<Pile>(t.piles)) if (portions(t, q.good) > 0) take(t, q.id, q.n);
		// Whoever had no bowl for a day goes, whatever was ordered, and stays at work after a meal.
		Person& hand = *std::find_if(t.people.begin(), t.people.end(), [](const Person& q) { return q.stage == Stage::Grown; });
		hand.job = t.yards[0].id; hand.body.ate = t.day - .5; hand.body.watered = 1;
		WANT(livesTask(t, hand).what == Do::None && goneForFood(t, hand.job).empty());
		hand.body.ate = t.day - 1.1;
		const Task k = livesTask(t, hand);
		WANT((k.what == Do::Gather || k.what == Do::Fish) && k.tile >= 0 && portions(t, k.good) > 0);
		hand.task = k;
		WANT(goneForFood(t, hand.job) == "One has gone to look for food." && goneForFood(t, 99999).empty());
		hand.task = {}; hand.body.ate = t.day;
		while (t.day < 15.25)
		{
			t.tick(1 / 1440.); t.notices.clear();
			// There is always one more tree to fell.
			if (int64_t(t.day * 1440 + .5) % 720 == 0) { felled += t.felled.size(); for (const Felled& f : t.felled) { Plant& p = t.land.plants[size_t(f.plant)]; p.gone = false; p.size = f.size; } t.felled.clear(); }
		}
		for (const Grave& g : t.graves) dead += says(t, g.why, "died_hunger") || says(t, g.why, "died_thirst"), ill += says(t, g.why, "died_fever");
	}
	std::printf("ten days in the woods without a store: %zu dead of it in 4 valleys, %zu of fever, %zu trees felled\n", dead, ill, felled);
	WANT(dead == 0 && felled > 400);
	// Far from any water, but there is snow and a fire: they melt it.
	Town t = begin(7, 16.5);
	fire(t, house(t), FireAt::Burning);
	std::fill(t.land.lie.toWater.begin(), t.land.lie.toWater.end(), uint8_t(255));
	for (const Pile& q : std::vector<Pile>(t.piles)) if (q.good == D.good("su")) take(t, q.id, q.n);
	Person& p = *std::find_if(t.people.begin(), t.people.end(), [](const Person& q) { return q.stage == Stage::Grown; });
	p.body.fed = p.body.warm = p.body.rested = 1; p.body.watered = .1f;
	WANT(livesTask(t, p).what != Do::Drink);
	std::fill(t.fields.snow.begin(), t.fields.snow.end(), .2f);
	const Task k = livesTask(t, p);
	WANT(k.what == Do::Drink && k.tile >= 0);
	livesDone(t, p, k);
	WANT(p.body.watered > .9f && p.load.good == D.good("su"));
}
/** Whoever lies ill three steps from the stream still drinks; further away it is the body that did not get there, and that is what is told. */
static void thirsty()
{
	Town t = begin(5, 6.3);
	Person& p = *std::find_if(t.people.begin(), t.people.end(), [](const Person& q) { return q.stage == Stage::Grown; });
	for (const Pile& q : std::vector<Pile>(t.piles)) if (q.good == D.good("su")) take(t, q.id, q.n);
	const int bank = bankNear(t, { p.x, p.y }, 254);
	WANT(bank >= 0);
	const Spot edge{ float(bank % MapSize) + .5f, float(bank / MapSize) + .5f }, home{ p.x, p.y };
	p.body.fed = p.body.warm = p.body.rested = 1; p.body.watered = .05f; p.body.strength = 0;
	ill(p, Ill::Belly) = .95f; p.body.why[size_t(Ill::Belly)] = because(t, { .key = "belly", .person = p.id, .because = because(t, { .key = "foul" }) });
	p.x = edge.x; p.y = edge.y;
	WANT(livesTask(t, p).what == Do::Drink);
	p.x = home.x; p.y = home.y;
	WANT(std::hypot(home.x - edge.x, home.y - edge.y) < 6 || livesTask(t, p).what != Do::Drink);
	for (int h = 0; h < 30 && p.body.ill[size_t(Ill::Thirst)] < .2f; ++h) { p.body.watered = 0; hour(t); }
	const int why = p.body.why[size_t(Ill::Thirst)];
	WANT(says(t, why, "too_weak") && says(t, why, "foul") && !says(t, why, "water_far") && !says(t, why, "cistern_empty"));
	// Days on the thinnest bowls are counted, and forgotten as slowly.
	auto drunk = [&] { for (Person& q : t.people) q.body.watered = 1; hour(t); };      // else nobody of this dry town is left to count for
	t.customs.ration = 2;
	for (int h = 0; h < 48; ++h) drunk();
	const float days = t.people.back().body.thin;
	t.customs.ration = 1;
	for (int h = 0; h < 24; ++h) drunk();
	WANT(std::fabs(days - 2) < .05f && std::fabs(t.people.back().body.thin - 1) < .05f);
}
/** What the Keeper hears of deaths, and what is not done on graves. */
static void told()
{
	Town t = begin(5);
	const int at = int(Land::at(t.land.hearthX + 4, t.land.hearthY + 4));
	const std::string first = t.people[0].name;
	auto freeze = [&](float days) { Person& p = t.people[0]; p.x = float(at % MapSize) + .5f; p.y = float(at / MapSize) + .5f; die(t, p.id, because(t, { .key = "died_cold", .person = p.id, .because = because(t, { .key = "cold", .person = p.id, .much = days }) })); std::erase_if(t.notices, [](const Notice& n) { return n.grave < 0; }); };      // who takes the children in is told too
	t.notices.clear();
	freeze(.4f);
	WANT(t.notices.size() == 1 && t.notices[0].title == first && t.notices[0].text.find("They hadn't been warm for hours.") != std::string::npos);
	freeze(3); freeze(3);
	WANT(t.notices.size() == 1 && t.notices[0].title == first && t.notices[0].grave == t.graves[0].id && t.notices[0].text.find(first + " and two others died of cold.") == 0);
	die(t, t.people[0].id, because(t, { .key = "died_hunger", .person = t.people[0].id }));
	WANT(t.notices.size() >= 2 && t.notices[1].grave == t.graves[3].id);                                               // of something else
	t.day += 1; freeze(3);
	WANT(t.notices.size() == 3 && t.notices[2].text.find("for days") != std::string::npos && t.notices[2].text.find("more") == std::string::npos);
	// What was behind it, not that whoever died of the fever had caught it.
	Town u = begin(5);
	const int sick = u.people[0].id;
	die(u, sick, because(u, { .key = "died_fever", .person = sick, .because = because(u, { .key = "fever", .person = sick, .because = because(u, { .key = "still_air" }) }) }));
	WANT(!u.notices.empty() && u.notices.back().text.find(" died of the fever. The air had stood still") != std::string::npos);
	const int roof = house(u);
	Person& last = u.people[0];
	last.home = roof;
	for (Building& b : u.buildings) if (b.id == roof) b.people = { last.id };
	die(u, last.id, because(u, { .key = "died_cold", .person = last.id, .because = because(u, { .key = "cold", .person = last.id, .much = 3, .because = because(u, { .key = "leaky", .building = roof }) }) }));
	WANT(u.notices.back().text.find(" died of cold. The wind went straight through the walls of their house.") != std::string::npos);
	const std::string no = "Somebody lies here.";
	const int x = at % MapSize, y = at / MapSize;
	WANT(t.mayPlace(D.building("kor_ev1"), x - 1, y - 1, 0) == no && t.layPath(x, y, 1) == no && t.draw(YardKind::Wood, { at }) == no);
	WANT(t.draw(YardKind::Burial, { at }).empty());
}
/** Both parents die: somebody takes the children in, and nobody asks for the dead any more. */
static void orphans()
{
	for (uint32_t seed = 1; seed <= 8; ++seed)
	{
		Town t = begin(seed);
		house(t); house(t);
		live(t, .1);
		std::vector<int> kids;
		for (const Person& p : t.people) if (p.stage == Stage::Child) kids.push_back(p.id);
		// In front of everybody: tasks, friends, fires and yards that know them.
		Yard y;
		y.id = t.nextId++; y.kind = YardKind::Store; y.tiles = { int(Land::at(3, 3)) }; t.yardOf[Land::at(3, 3)] = y.id;
		std::vector<int> minds;
		for (const Person& p : t.people) if (p.stage == Stage::Grown || p.stage == Stage::Old) minds.push_back(p.id);
		y.people = minds; t.yards.push_back(y);
		for (int i : minds) t.person(i)->job = y.id;
		t.fires[0].minder = minds[0];
		t.people.back().task.what = Do::Nurse; t.people.back().task.who = minds[1];
		for (size_t i = 0; i + 1 < minds.size(); ++i) { die(t, minds[i], because(t, { .key = "died_fever", .person = minds[i] })); sound(t); }
		const Person& last = *t.person(minds.back());
		for (int k : kids) WANT(t.person(k)->kin.household == last.kin.household);
		WANT(t.households.size() == 1 && ill(*t.person(kids[0]), Ill::Grief) > .3f && t.graves.size() == minds.size() - 1);
		WANT(t.yards[0].people.size() == 1 && t.fires[0].minder == -1);
	}
}
/** It jumps in a full room, whoever is kept well gets over it, and does not catch it again at once. */
static void fever()
{
	Town t = begin(2, 12);
	const int room = house(t, "kor_ev2");
	auto night = [&](bool well)
	{
		for (Person& p : t.people)
		{
			p.body.fed = p.body.watered = well ? 1.f : .05f; p.body.rested = 1; p.body.warm = 1; ill(p, Ill::Cold) = ill(p, Ill::Hunger) = ill(p, Ill::Thirst) = 0;
			p.task = {}; p.task.what = Do::Sleep; p.task.place = room; p.task.there = true;
		}
		hour(t);
	};
	ill(t.people[3], Ill::Fever) = .6f;
	float most = 0;
	for (int h = 0; h < 24 * 8; ++h) { night(true); int n = 0; for (Person& p : t.people) n += ill(p, Ill::Fever) > .05f; most = std::max(most, float(n)); }
	int had = 0;
	for (Person& p : t.people) had += ill(p, Ill::Fever) > 0;
	std::printf("fever: %d of 24 had it in a house of ten beds, at most %.0f at once, %zu died\n", had, most, t.graves.size());
	WANT(had > 12 && t.people.size() >= 23);
	sound(t);
	// Nobody looks after them: it kills.
	Town u = begin(2, 12);
	for (Person& p : u.people) ill(p, Ill::Fever) = .5f;
	for (int h = 0; h < 24 * 6; ++h) { for (Person& p : u.people) p.body.fed = .05f, p.body.watered = .05f, p.body.warm = p.body.rested = 1; hour(u); }
	WANT(u.graves.size() > 12);
}
/** Two years with full bowls: some are born, some grow up, hardly anybody dies. */
static void years()
{
	int born = 0, grown = 0, old = 0, weddings = 0;
	for (uint32_t seed = 1; seed <= 4; ++seed)
	{
		Town t = begin(seed);
		for (int i = 0; i < 7; ++i) house(t);
		const int bread = D.good("ekmek");
		std::set<int> kids;
		for (const Person& p : t.people) if (p.stage < Stage::Young) kids.insert(p.id);
		const int first = t.nextId;
		const size_t homes = t.households.size();
		for (int d = 0; d < 40; ++d)
		{
			t.trust = 80;
			if (t.store[size_t(bread)] < 200) put(t, bread, 200, { 60, 60 });
			live(t, 1, [](Person& p) { ill(p, Ill::Fever) = 0; });
		}
		for (const Person& p : t.people) born += p.id >= first, grown += kids.count(p.id) && p.stage >= Stage::Young;
		old += int(t.graves.size()); weddings += t.households.size() > homes;
		for (const Household& h : t.households) WANT(h.home >= 0);
		sound(t);
	}
	std::printf("two years, four towns: %d born, %d children grew, %d died of age, new households in %d\n", born, grown, old, weddings);
	WANT(born >= 6 && born <= 30 && grown >= 4 && old < 12);
}
/** Lives alone, without ways and work: whatever a body asks for is done at once, sleep and warmth last as long as they last. Answers how often each thing was done. */
static std::array<int, 40> alone(Town& t, int hours)
{
	std::array<int, 40> did{};
	for (int h = 0; h < hours; ++h)
	{
		for (size_t i = 0; i < t.people.size(); ++i)
			for (int tries = 0; tries < 6; ++tries)
			{
				Person& p = t.people[i];
				if (p.task.what != Do::None && (p.task.hours -= tries ? 0.f : 1.f) > 0) break;
				if (const Task was = p.task; was.what != Do::None) { livesDone(t, p, was); WANT(p.load.n <= 0); p.task = {}; p.load = {}; }
				Task k = livesTask(t, p);
				if (k.what == Do::None) k = livesIdle(t, p);
				if (k.what == Do::None) break;
				++did[size_t(k.what)];
				if (k.pile >= 0) { WANT(pile(t, k.pile) && k.n > 0 && k.n <= pile(t, k.pile)->n + .001f); p.load = take(t, k.pile, k.n); k.pile = -1; }
				if (k.x >= 0) p.x = k.x, p.y = k.y; else if (k.tile >= 0) p.x = float(k.tile % MapSize) + .5f, p.y = float(k.tile / MapSize) + .5f; else if (k.place >= 0) p.x = middleOf(t, k.place).x, p.y = middleOf(t, k.place).y;
				k.there = true; p.task = k;
				if (k.hours >= 1 || k.what == Do::Leave) break;
				livesDone(t, p, k);
				WANT(p.load.n <= 0 || (k.what == Do::Drink && k.tile >= 0));       // a full bucket from the stream
				p.task = {}; p.load = {};
			}
		hour(t); t.notices.clear();
	}
	return did;
}
/** What the bowls are worth when they stay the same for twelve days, where they are filled, and what one bad heap can do. */
static void bowls()
{
	const int barley = D.good("arpa"), fish = D.good("balik");
	float left[3];
	for (const int ration : { 0, 1, 2 })
	{
		Town t = begin(7, 6.25);
		for (int i = 0; i < 7; ++i) fire(t, house(t), FireAt::Burning);
		for (int m = 0; m < 10; ++m) livesMinute(t, m);
		t.customs.ration = ration;
		put(t, barley, 200, middleOf(t, t.buildings[0].id), t.buildings[0].id);
		for (Person& p : t.people) if (p.stage == Stage::Grown) ill(p, Ill::Hunger) = .6f;        // and whoever was worse off gets over it
		for (int h = 0; h < 24 * 12; ++h)
		{
			for (Person& p : t.people) { const float had = ill(p, Ill::Hunger); p.body.ill = {}; ill(p, Ill::Hunger) = had; }       // only the bowls count
			alone(t, 1);
		}
		float sum = 0; int n = 0;
		for (const Person& p : t.people) if (p.stage == Stage::Grown) sum += p.body.strength, ++n;
		left[ration] = sum / float(std::max(1, n));
		WANT(t.graves.empty());
	}
	std::printf("after twelve days of full, lean and thin bowls a grown one has %.2f, %.2f and %.2f of its strength\n", left[0], left[1], left[2]);
	WANT(left[0] > .95f && left[1] > .6f && left[1] < .9f && left[2] > .45f && left[2] < .6f);

	Town t = begin(4, 6.4);
	const int hearth = house(t, "ocak");
	t.piles.clear(); std::fill(t.store.begin(), t.store.end(), 0.f);
	std::vector<Want> asked;
	const Spot far{ t.land.hearthX + 20.5f, t.land.hearthY + .5f };
	put(t, barley, 30, far); put(t, fish, 2, far);
	livesWant(t, *t.building(hearth), asked);
	float day = 0, all = 0;
	for (const Person& p : t.people) day += rationOf(t, p, t.customs);
	for (const Want& w : asked) { all += w.n * portions(t, w.good); WANT(w.urgency == 2); }
	WANT(asked.size() == 2 && asked[0].good == fish && std::fabs(all - 2 * day) < .1f);      // what spoils goes first
	put(t, barley, day / portions(t, barley), middleOf(t, hearth), hearth); asked.clear();
	livesWant(t, *t.building(hearth), asked);
	WANT(!asked.empty() && asked[0].urgency == 1);

	// A bad heap: weak for days, but they all still get to the water.
	for (Person& p : t.people)
	{
		for (int meal = 0; meal < 8; ++meal) { p.load = { barley, .05f, .05f, 1 }; Task k; k.what = Do::Eat; livesDone(t, p, k); }
		WANT(p.body.ill[size_t(Ill::Belly)] > .5f && (p.stage == Stage::New || p.stage == Stage::Old || p.body.ill[size_t(Ill::Belly)] <= .6f));
	}
	for (Person& p : t.people) p.body.watered = p.body.warm = p.body.fed = 1;
	hour(t);
	for (const Person& p : t.people) WANT(p.stage == Stage::New || p.stage == Stage::Old || p.body.strength > .15f);
}
/** Bowls, beds and sick beds: with enough of everything nobody is in need, with less one can say for how long. */
static void chores()
{
	const int bread = D.good("ekmek"), wood = D.good("odun");
	for (const int ration : { 0, 1, 2 })
	{
		Town t = begin(7, 6.25);
		for (int i = 0; i < 7; ++i) fire(t, house(t), FireAt::Burning);
		for (int m = 0; m < 10; ++m) livesMinute(t, m);
		t.customs.ration = ration;
		Spot free{ t.land.hearthX + .5f, t.land.hearthY + .5f };                // the seven houses stand close
		while (t.walk.piece(free) != t.walk.piece({ float(bankNear(t, free, 254) % MapSize) + .5f, float(bankNear(t, free, 254) / MapSize) + .5f })) free.y += 1;
		put(t, bread, 200, free);
		const float before = t.store[size_t(bread)];
		const std::array<int, 40> did = alone(t, 24 * 6);
		float fed = 0, hungry = 0, drank = 1, rested = 1;
		for (const Person& p : t.people) fed += p.body.fed / 24, hungry += p.body.ill[0] / 24, drank = std::min(drank, p.body.watered), rested = std::min(rested, p.body.rested);
		std::printf("ration %d, six days: fed %.2f, hunger %.2f, %.1f portions a day; water at least %.2f, rest %.2f; %d meals, %d drinks, %d sleeps\n", ration, fed, hungry, (before - t.store[size_t(bread)]) * 12 / 6, drank, rested, did[size_t(Do::Eat)], did[size_t(Do::Drink)], did[size_t(Do::Sleep)]);
		WANT(t.graves.empty() && drank > .1f && rested > .25f && did[size_t(Do::Eat)] >= 24 * 11 && did[size_t(Do::Eat)] <= 24 * 12);
		WANT(ration == 0 ? fed > .7f && hungry == 0 : ration == 1 ? fed < .7f && hungry < .1f : fed < .2f && hungry > .05f && hungry < .4f);
		sound(t);
	}
	// The bowl of whoever lies ill comes to them, and they get well; without anybody to bring it they do not.
	Town t = begin(7, 6.25);
	const int home = house(t);
	fire(t, home, FireAt::Burning);
	put(t, bread, 20, middleOf(t, home)); put(t, D.good("su"), 20, middleOf(t, home));
	Person& ill_ = t.people[1];
	ill(ill_, Ill::Fever) = .75f;
	const int who = ill_.id;
	const std::array<int, 40> did = alone(t, 24 * 2);
	WANT(did[size_t(Do::Nurse)] >= 4 && t.person(who) && ill(*t.person(who), Ill::Fever) < .3f && t.person(who)->body.fed > .3f);
	// The dead get their fire and a bed, and the ones who are left mourn.
	const size_t k = Land::at(t.land.hearthX + 9, t.land.hearthY - 9);
	Yard y;
	y.id = t.nextId++; y.kind = YardKind::Burial; y.tiles = { int(k) }; t.yardOf[k] = y.id; t.yards.push_back(y);
	die(t, who, because(t, { .key = "died_fever", .person = who }));
	const float before = t.store[size_t(wood)];
	const std::array<int, 40> after = alone(t, 24 * 2);
	WANT(t.graves[0].burnt && t.graves[0].tile == int(k) && t.sown[k].name == t.graves[0].id && t.fields.strength[k] == 1 && std::fabs(before - t.store[size_t(wood)] - 6) < .01f && after[size_t(Do::Bury)] == 1 && after[size_t(Do::Mourn)] > 0);
	WANT(std::count_if(t.opinions.begin(), t.opinions.end(), [](const Opinion& o) { return o.text == "The dead had their fire." && std::fabs(o.much - 1) < .01f; }) == 1);      // said once, and it counts once
	sound(t);
	// Whoever has had enough goes with the boat, all of a household together.
	const size_t had = t.people.size(), with = t.households[0].members.size();
	t.households[0].packs = because(t, { .key = "trust_gone" });
	t.trust = 20;
	alone(t, 20);
	WANT(t.people.size() <= had - with && t.graves.size() == 1);
	sound(t);
	// They say so the evening before, and why; nobody goes in the night, and in the morning they are gone.
	{
		Town u = begin(4, 6);
		u.trust = 20;
		because(u, { .key = "trust_gone" });
		int said = 0;
		double at = 0;
		size_t left = 0;
		for (int m = 0; m < 4 * 1440 && !left; ++m)
		{
			const size_t here = u.people.size() + u.graves.size();
			u.trust = 20;
			u.tick(1. / 1440);
			for (const Notice& n : u.notices) if (n.title.find("is packing") != std::string::npos)
			{
				++said; at = u.day;
				WANT(n.text.find("lost its trust") != std::string::npos && n.person >= 0);
			}
			u.notices.clear();
			left = here - u.people.size() - u.graves.size();
			WANT(!left || (said == 1 && u.day - at > .4 && u.day - at < 1));
		}
		WANT(said == 1 && left > 0);
	}
	// Whoever is already at the boat waits for the last of the house, also when it gets six: turning round they would never get away.
	{
		Town u = begin(1, 6.7);
		Household& h = *std::find_if(u.households.begin(), u.households.end(), [](const Household& q) { return q.members.size() > 2; });
		h.packs = because(u, { .key = "trust_gone" });
		u.trust = 30;
		const Spot boat = boatFrom(u);
		for (size_t i = 1; i < h.members.size(); ++i) u.person(h.members[i])->x = boat.x, u.person(h.members[i])->y = boat.y;
		while (u.day < 6.86) u.tick(1. / 1440);
		WANT(u.ending.left > 2);
	}
	// The boat lies where one can walk to, also where a tree or a boulder stands on the nearest tile of the shore, as in these four.
	for (const uint32_t seed : { 15u, 17u, 24u, 40u })
	{
		Town u;
		u.start(D, C, seed, Folk::Kor, 0, 1);
		while (u.day < .3) u.tick(1. / 1440);
		WANT(u.walk.piece(boatFrom(u)) == u.walk.piece({ u.people[0].x, u.people[0].y }));
	}
	// With somebody lying down nobody promises the morning, and nobody goes.
	{
		Town u = begin(4, 6);
		because(u, { .key = "trust_gone" });
		double at = 0;
		while (u.day < 16 && (at <= 0 || u.day < at + 1))
		{
			u.trust = 20;
			for (Person& p : u.people) ill(p, Ill::Fever) = .75f;
			u.tick(1. / 1440);
			for (const Notice& n : u.notices) if (n.title.find("is packing") != std::string::npos) { WANT(n.text.find("The boat waits until") == 0); if (at <= 0) at = u.day; }
			u.notices.clear();
		}
		WANT(at > 0 && !u.ending.left);
	}
	// Whoever has packed leaves a low fire to those who stay: the boat waits until all of them stand there.
	for (uint32_t seed = 1; seed <= 6; ++seed)
	{
		Town u = begin(seed, 6.2);
		fire(u, house(u), FireAt::Burning);
		put(u, D.good("odun"), 30, { float(u.land.hearthX), float(u.land.hearthY) });
		u.trust = 30;
		u.households[0].packs = because(u, { .key = "trust_gone" });
		int feeds = 0;
		while (u.day < 6.7)
		{
			u.fires[0].fuel = std::min(u.fires[0].fuel, .1f);
			u.tick(1. / 1440); u.notices.clear();
			if (u.day > 6.3) for (const Person& p : u.people) feeds += (p.task.what == Do::Feed || p.task.what == Do::Light) && household(u, p.kin.household)->packs >= 0;
		}
		WANT(!feeds && u.ending.left > 0);
	}
	// An empty valley goes on without them.
	while (!t.people.empty()) leave(t, t.people[0].id, -1);
	WANT(t.households.empty());
	live(t, 20);
}
static void saves()
{
	Town t = begin(4, 13);
	const int a = house(t);
	house(t);
	fire(t, a, FireAt::Low);
	for (int h = 0; h < 40; ++h) t.tick(1. / 24);
	ill(t.people[2], Ill::Fever) = .5f; ill(t.people[4], Ill::Lung) = .45f; t.people[6].body.fed = 0; t.households[3].packs = because(t, { .key = "trust_gone" });
	die(t, t.people[9].id, because(t, { .key = "died_lung", .person = t.people[9].id }));
	for (int m = 0; m < 700; ++m) t.tick(1. / 1440);
	const std::string text = t.save();
	Town u;
	WANT(u.load(D, C, text) && u.save() == text);
	for (int m = 0; m < 2 * 1440; ++m) t.tick(1. / 1440), u.tick(1. / 1440), t.notices.clear(), u.notices.clear();
	WANT(u.save() == t.save());
	sound(u);
}
/** Four hundred, in the middle of winter. */
static void many()
{
	Town t = begin(1, 16);
	for (int i = 0; i < 30; ++i) house(t, "kor_ev2");
	for (size_t i = 0; i < t.buildings.size(); i += 2) fire(t, t.buildings[i].id, FireAt::Low);
	Dice dice(5);
	int home = -1;
	while (t.people.size() < 400)
	{
		Person& p = arrive(t, Stage(1 + dice.below(4)), t.people.size() % 5 ? home : -1, { t.land.hearthX + dice.between(-9, 9), t.land.hearthY + dice.between(-9, 9) });
		home = p.kin.household; p.body.fed = dice.unit(); p.body.watered = dice.unit(); p.body.warm = dice.unit(); ill(p, Ill::Lung) = dice.unit() * .8f;
		p.body.strength = 1;
	}
	for (int i = 0; i < 200; ++i) put(t, D.good(i % 3 ? "arpa" : "su"), 2, { t.land.hearthX + dice.between(-20, 20), t.land.hearthY + dice.between(-20, 20) });
	using Clock = std::chrono::steady_clock;
	auto ms = [](Clock::time_point a) { return std::chrono::duration<double, std::milli>(Clock::now() - a).count(); };
	double hours = 0, minute = 0, task = 0, worst = 0;
	for (int k = 0; k < 24; ++k) { const auto a = Clock::now(); livesHour(t); const double d = ms(a); hours += d; worst = std::max(worst, d); }
	for (int k = 0; k < 1440; ++k) { const auto a = Clock::now(); livesMinute(t, k); minute += ms(a); }
	int n = 0;
	for (const float h : { 3.f, 7.f, 12.f, 18.f, 23.f }) for (const Person& p : t.people) { t.day = 16 + h / 24; const auto a = Clock::now(); Task k = livesTask(t, p); if (k.what == Do::None) k = livesIdle(t, p); task += ms(a); ++n; }
	std::printf("400 people, an hour %.2f ms (worst %.2f), a minute %.4f, one task %.4f\n", hours / 24, worst, minute / 1440, task / n);
}
/** Town::toFire: whoever is told lets go of the work, walks to the fire and stays until they are warm. */
static void toTheFire()
{
	Town t = begin(3, 15.4);
	Person& p = *std::find_if(t.people.begin(), t.people.end(), [](const Person& q) { return q.stage == Stage::Grown; });
	const int id = p.id;
	WANT(t.toFire(id) == "No fire burns in the whole valley." && t.toFire(99999) != "");
	WANT(t.place(D.building("ocak"), t.land.hearthX, t.land.hearthY, 0).empty());
	const int hearth = t.buildings.back().id;
	t.buildings.back().built = 1; t.buildings.back().done = true;
	fire(t, hearth, FireAt::Burning);
	put(t, D.good("odun"), 30, middleOf(t, hearth), hearth);
	const Spot out = t.walk.ground({ t.land.hearthX + 16.5f, t.land.hearthY + 2.5f });
	p.x = out.x; p.y = out.y;
	WANT(give(t, p, { .what = Do::Talk, .x = p.x, .y = p.y, .hours = 9 }));
	p.body = {}; p.body.fed = p.body.watered = p.body.rested = p.body.strength = 1; p.body.ate = t.day; p.body.warm = .4f;      // not cold enough to go by themselves
	p.body.strength = 0;
	WANT(t.toFire(id).starts_with("Too weak") && p.task.what == Do::Talk);
	p.body.strength = 1;
	WANT(t.toFire(id).empty() && p.task.what == Do::WarmUp && p.task.place == hearth && p.task.urgency == 2 && p.task.hours > 1.5f && t.toFire(id) == "They're on their way to a fire already.");
	double sat = 0;
	for (int m = 0; m < 360 && t.person(id)->task.what == Do::WarmUp; ++m) { t.tick(1 / 1440.); t.notices.clear(); if (t.person(id)->task.there) sat += 1 / 60.; }
	const Person& q = *t.person(id);
	std::printf("told to go to the fire: sat there %.1f hours, warm %.2f, and does something else after it\n", sat, q.body.warm);
	WANT(sat > 1.5 && q.body.warm > .7f && q.task.what != Do::WarmUp);
}
int main(int, char** a)
{
	D = readData(a[1]);
	C.read(D);
	morning(); hunger(); cold(); unequal(); whereCold(); firstNights(); atWork(); thirsty(); bowls(); told(); toTheFire(); orphans(); chores(); fever(); years(); saves(); many();
	return Wrong != 0;
}
#endif
