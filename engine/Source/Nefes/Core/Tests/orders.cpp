#ifdef NEFES_TESTS
#include "Test.h"
#include "../Because.h"
#include "../Customs.h"
#include "../Goods.h"
#include "../Lives.h"
#include <chrono>
#include <cmath>

/** How the Emberfolk live and decide (docs/WINTER.md, "Trust, leaning, customs"): Customs.cpp. */
using namespace nefes;
static Defs D;
static Craft C;

static Town town(int houses)
{
	Town t;
	t.start(D, C, 5, Folk::Kor, 0, 1);
	t.day = 10.4;
	const int x = t.land.hearthX, y = t.land.hearthY;
	WANT(t.place(D.building("ocak"), x, y, 0).empty());
	for (int i = 0; i < 200 && int(t.buildings.size()) <= houses; ++i) t.place(D.building("kor_ev1"), x - 14 + i * 7 % 33, y - 14 + i * 11 % 31, 0);
	for (Building& b : t.buildings) b.built = 1, b.done = true;
	for (size_t i = 0, k = 1; i < t.households.size() && k < t.buildings.size(); ++i, ++k) { t.households[i].home = t.buildings[k].id; for (int m : t.households[i].members) t.person(m)->home = t.buildings[k].id, t.buildings[k].people.push_back(m); }
	return t;
}
static float moved(const Town& t, const std::string& text) { float n = 0; for (const Opinion& o : t.opinions) if (o.text.find(text) != std::string::npos) n += o.much; return n; }

static void hoursOfWork()
{
	Town t = town(0);
	Person p = t.people[1];
	p.stage = Stage::Grown;
	auto hours = [&](int day) { int n = 0; for (int m = 0; m < 1440; ++m) t.day = day + m / 1440., n += workTime(t, p); return float(n) / 60; };
	WANT(std::fabs(hours(17) - 9) < .3f && std::fabs(hours(7) - 14.5f) < .3f);                 // the shortest and the longest day
	for (int d = 0; d < 20; ++d) WANT(std::fabs(hours(d) - hours(d + 1)) < 1.2f);              // no jump from one season to the next
	const float dark = hours(17);
	std::fill(t.fields.light.begin(), t.fields.light.end(), 1.f);
	WANT(std::fabs(hours(17) - dark - 2) < .1f);                                               // two hours more where there is light
	p.stage = Stage::New;
	WANT(hours(7) == 0);
}
static void bowls()
{
	const Town t = town(0);
	Person p = t.people[1];
	auto eats = [&](Stage s, int ration, int first) { p.stage = s; return rationOf(t, p, { .ration = ration, .first = first }); };
	using enum Stage;
	WANT(eats(Grown, 0, 1) == 2 && eats(Child, 0, 1) == 1 && eats(Old, 0, 1) == 1.5f && eats(Child, 0, 2) == 1);        // nothing is less when there is enough for all
	WANT(eats(Grown, 1, 0) == 1.5f && eats(Child, 1, 0) == .75f && eats(Child, 1, 1) == 1 && eats(Grown, 1, 1) == 1.5f);
	WANT(eats(Grown, 2, 2) == 1.5f && eats(Child, 2, 2) == .5f && eats(Child, 1, 2) == .5f && eats(Grown, 1, 2) == 2);
}
static void hearths()
{
	Town t = town(7);
	WANT(t.buildings.size() == 8);
	auto lit = [&](const Customs& so) { int n = 0; for (const Building& b : t.buildings) n += keptAtNight(t, b, so); return n; };
	const int all = lit({}), half = lit({ .hearths = 1 }), one = lit({ .hearths = 2 });
	WANT(all == 8 && half < all && half >= 5 && one == 1);                                      // the Common Hearth is always kept; seven houses make three pairs at most
	for (int h : { 1, 2, 0 })
	{
		Customs to = t.customs;
		to.hearths = h;
		WANT(t.decide(to).empty() && t.decided.size() == 1);
		customsHour(t);
		WANT(t.decided.empty() && t.customs.hearths == h && lit(t.customs) == (h == 0 ? all : h == 1 ? half : one));
		for (const Household& k : t.households) WANT(keptAtNight(t, *t.building(nightHome(t, *t.building(k.home))), t.customs));       // everybody sleeps by a fire
	}
	Town u = town(0);
	u.buildings.clear();
	WANT(!u.decide({ .hearths = 2 }).empty() && u.decided.empty());
}
static void orders()
{
	Town t = town(4);
	for (Person& p : t.people) p.leaning = p.id % 2 ? .8f : -.8f;
	const float before = t.trust;
	auto stock = [](Town& w) { for (const char* g : { "odun", "arpa" }) put(w, D.good(g), 300, { float(w.land.hearthX) - 2.5f, float(w.land.hearthY) + .5f }); };      // where the dead lie nobody praises the Tally
	stock(t);
	// What has not begun yet can be taken back.
	t.decide({ .ration = 2 }); t.decide({ .ration = 1 });
	WANT(t.decided.size() == 1 && !t.decided[0].against.empty() && t.trust == before);
	for (int id : t.decided[0].against) WANT(t.person(id)->leaning > 0);
	t.decide(t.customs);
	WANT(t.decided.empty());
	t.decide({ .ration = 1 });
	customsHour(t);
	WANT(t.customs.ration == 1 && std::fabs(moved(t, "smaller") + 4) < .01f && t.trust < before);
	// The Tally binds: the first change costs once, the second double; better bowls cost nothing.
	while (t.day < 12.6) t.tick(1. / 1440), t.notices.clear();
	WANT(t.word.ration == 1 && t.word.until == 20);
	auto change = [&](int ration) { t.decide({ .ration = ration }); customsHour(t); };
	change(0);
	WANT(moved(t, "after the Tally") == 0);
	change(1);
	WANT(moved(t, "after the Tally") == 0);
	change(2);
	WANT(moved(t, "after the Tally") == -4 && t.opinions.back().day == t.day);
	change(1); change(2);
	WANT(moved(t, "after the Tally") == -12 && t.word.broken == 2);
	for (const Opinion& o : t.opinions) if (o.text.find("after the Tally") != std::string::npos) WANT(causeAt(t, o.cause) && causeAt(t, o.cause)->ours);
	Town u;
	WANT(u.load(D, C, t.save()) && u.word.broken == 2 && u.save() == t.save());
	while (t.day < 20.5) t.tick(1. / 1440), t.notices.clear();
	WANT(t.word.ration < 0 && moved(t, "Tally was right") == 0);
	// And one that is kept.
	Town v = town(4);
	stock(v);
	v.decide({ .ration = 1 });
	while (v.day < 20.5) v.tick(1. / 1440), v.notices.clear();
	WANT(moved(v, "Tally was right") == 3 && moved(v, "lean week") >= 2);
}
static void sides()
{
	// The same order in a town of the ash side and in one of the flame side.
	float trusts[2];
	for (int k : { 0, 1 })
	{
		Town t = town(4);
		for (Person& p : t.people) p.leaning = k ? 1.f : -1.f;
		t.decide({ .hearths = 1 });
		customsHour(t);
		const float order = t.trust;
		const int why = because(t, { .key = "died_cold", .person = t.people[3].id, .because = because(t, { .key = "cold", .person = t.people[3].id, .because = because(t, { .key = "no_fire", .because = because(t, { .key = "every_second" }) }) }) });
		die(t, t.people[3].id, why);
		t.graves[0].burnt = true;
		customsMorning(t);
		WANT(std::fabs(order - (k ? 59 : 61)) < .01f && std::fabs(t.trust - order + (k ? 6 : 3)) < .01f);      // what was annoyed counts double when it goes wrong
		trusts[k] = t.trust;
	}
	WANT(trusts[1] < trusts[0]);
	// The dead without a fire, and those who wait for spring.
	for (bool spring : { false, true })
	{
		Town t = town(4);
		t.day = 16.2; t.customs.spring = spring;
		die(t, t.people[3].id, -1);
		for (int i = 0; i < 9; ++i) customsMorning(t), t.day += 1;
		WANT(moved(t, "a last fire") == -6 && moved(t, "wait for spring") == (spring ? -2 : 0));
	}
	// Hunger that was agreed on weighs a third, less the less trust there is, and never takes all of it; also after the thaw, when the promise was kept.
	for (int agreed : { -1, 1 })
		for (bool over : { false, true })
		{
			Town t = town(4);
			t.day = 11;                                                                 // no day on which a lean week is counted
			t.customs.ration = 1;
			if (agreed > 0) (over ? t.word.kept : t.word.ration) = agreed;
			t.word.until = 99;
			auto day = [&] { for (Person& p : t.people) p.body.ill[size_t(Ill::Hunger)] = .5f; customsMorning(t); return moved(t, "hungry"); };
			WANT(std::fabs(day() - (agreed > 0 ? -1.f : -3.f)) < .01f);
			for (int i = 0; i < 40; ++i) day(), t.day += .01;
			WANT(agreed > 0 ? t.trust > 20 && t.trust < 40 : t.trust == 0);
			t.customs.ration = 2;                                                       // thinner than what was agreed
			t.trust = 50;
			const float before = moved(t, "hungry");
			WANT(std::fabs(day() - before + 3) < .01f);
		}
	// The town counts itself at the thaw: everybody there, one missing, one in five; and one who left is missing, too.
	for (int lost : { 0, 1, 5, -1 })
	{
		Town t = town(4);
		t.day = 15.2;
		t.trust = 40;
		customsMorning(t);
		WANT(t.word.there == int(t.people.size()));
		for (int i = 0; i < std::abs(lost); ++i)
		{
			if (lost > 0) t.graves.push_back({ .id = t.nextId++, .name = "Somebody", .died = 17, .burnt = true });
			t.people.pop_back();
		}
		Town u;
		WANT(u.load(D, C, t.save()) && u.word.there == t.word.there);
		t.day = 20.2;
		customsMorning(t);
		const float much = moved(t, "at the thaw");
		WANT(lost == 0 ? much == 15 && moved(t, "Nobody was missing") == 15 : lost == 5 ? much == 0 : much > 11 && much < 13 && moved(t, "One of us was missing") == much);
		t.day = 21.2;
		customsMorning(t);
		WANT(moved(t, "at the thaw") == much);                                          // once
	}
	// Two of twenty-four are bad luck; half of them is a word that wasn't kept, whatever they died of. The old don't count.
	for (const auto& [lost, key, much] : { std::tuple(2, "died_cold", 0.f), { 12, "died_cold", -50.f }, { 12, "died_old", 0.f } })
	{
		Town t = town(4);
		t.day = 17.2;
		for (int i = 0; i < lost; ++i) t.graves.push_back({ .id = t.nextId++, .name = "Somebody", .died = 16.9, .why = because(t, { .key = key, .because = because(t, { .key = "hard_winter" }) }), .burnt = true }), t.people.pop_back();
		customsMorning(t);
		WANT(std::fabs(moved(t, "Too many of us") - much) < .1f && moved(t, "didn't have to die") == 0);
		for (Person& p : t.people) p.body.chilled = 16.5;                                // a cold evening and a cold night: nothing to be glad of
		t.day = 25.2; customsMorning(t);
		WANT(moved(t, "Nobody went to bed cold") == 0);
	}
	// A child that is cold leans to the ash side for good.
	Town t = town(4);
	Person* child = nullptr;
	for (Person& p : t.people) if (p.stage == Stage::Child) child = &p;
	child->leaning = .5f; child->body.ill[size_t(Ill::Cold)] = .8f;
	const float other = t.people[1].leaning;
	for (int i = 0; i < 5; ++i) customsMorning(t);
	WANT(std::fabs(child->leaning - .1f) < .01f && t.people[1].leaning == other && moved(t, "cold") < 0);
}
static void speed()
{
	Town t = town(60);
	while (t.households.size() < 60) arrive(t, Stage::Grown, -1, { 60, 60 });
	for (int i = 0; t.people.size() < 400; ++i) arrive(t, Stage::Grown, t.households[size_t(i) % t.households.size()].id, { 60, 60 });
	for (size_t i = 0; i < t.households.size() && i + 1 < t.buildings.size(); ++i) t.households[i].home = t.buildings[i + 1].id;
	t.decide({ .hearths = 1 });
	customsHour(t);
	const auto from = std::chrono::steady_clock::now();
	float n = 0;
	for (int i = 0; i < 100; ++i) { for (const Person& p : t.people) n += float(workTime(t, p)) + rationOf(t, p, t.customs); for (const Building& b : t.buildings) n += keptAtNight(t, b, t.customs); }
	const double us = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - from).count() / 100;
	std::printf("customs of 400 people and %zu buildings asked once each: %.0f us\n", t.buildings.size(), us);
	WANT(n > 0 && us < 600);                                                                    // with all the checks of a test build
}
int main(int, char** a)
{
	D = readData(a[1]);
	C.read(D);
	hoursOfWork(); bowls(); hearths(); orders(); sides(); speed();
	return Wrong != 0;
}
#endif
