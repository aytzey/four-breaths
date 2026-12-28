#ifdef NEFES_TESTS
#include "Test.h"
#include "../Because.h"
#include "../Customs.h"
#include "../Goods.h"
#include "../Lives.h"
#include "../Work.h"
#include <chrono>
#include <cmath>
#include <set>

/** The ground the new game stands on (docs/WINTER.md): a town can begin anywhere, every part comes back out of a save as it went in, and goods and causes add up. */
using namespace nefes;
static Defs D;
static Craft C;

/** What must hold at any time. */
static void sound(const Town& t)
{
	std::vector<float> sum(D.goods.size(), 0);
	std::set<int> ids;
	for (const Building& b : t.buildings) WANT(ids.insert(b.id).second);
	for (const Yard& y : t.yards) { WANT(ids.insert(y.id).second); for (int i : y.tiles) WANT(t.yardOf[size_t(i)] == y.id && t.taken[size_t(i)] < 0); }
	for (size_t i = 1; i < t.piles.size(); ++i) WANT(t.piles[i - 1].id < t.piles[i].id);
	for (const Pile& p : t.piles)
	{
		WANT(p.n > 0 && std::isfinite(p.n) && p.fresh >= 0 && p.fresh <= 1);
		WANT(p.building < 0 || t.building(p.building)); WANT(p.yard < 0 || t.yard(p.yard));
		WANT(promised(t, p.id) <= p.n + .01f);
		sum[size_t(p.good)] += p.n;
	}
	for (size_t g = 0; g < sum.size(); ++g) WANT(std::fabs(sum[g] - t.store[g]) < .05f + sum[g] * .001f);
	for (const Household& h : t.households) { WANT(!h.members.empty()); for (int m : h.members) WANT(t.person(m) && t.person(m)->kin.household == h.id); }
	for (const Person& p : t.people)
	{
		WANT(std::isfinite(p.x) && std::isfinite(p.y) && Land::inside(int(p.x), int(p.y)));
		WANT(p.task.pile < 0 || pile(t, p.task.pile)); WANT(p.task.place < 0 || t.building(p.task.place) || t.yard(p.task.place));
		WANT(p.kin.household < 0 || household(t, p.kin.household));
	}
	for (size_t i = 1; i < t.causes.size(); ++i) WANT(t.causes[i - 1].id < t.causes[i].id && t.causes[i].because < t.causes[i].id);
}
static void begin()
{
	for (const uint32_t seed : { 1u, 4u, 7u })
		for (int l = 0; l < 3; ++l)
		{
			Town t;
			t.start(D, C, seed, Folk::Kor, l, 1);
			WANT(t.winter && t.landing == l && t.people.size() == 24 && t.households.size() == 7 && t.people[0].name == "Orukan");
			const Spot m{ t.land.hearthX + 2.5f, t.land.hearthY + 2.5f };
			WANT(t.land.region[Land::at(int(m.x), int(m.y))] == Folk::Kor && !t.land.wet(int(m.x), int(m.y)));
			for (const Person& p : t.people) WANT(t.walk.open(int(p.x), int(p.y)));
			WANT(t.fires.size() == 1 && t.store[size_t(D.good("odun"))] == 30 && t.count().foodDays > 6 && t.count({ .ration = 2 }).foodDays > 12);
			const int house = D.building("kor_ev1");
			WANT(t.mayPlace(house, t.land.hearthX - 4, t.land.hearthY - 4, 0).empty() || t.mayPlace(house, t.land.hearthX + 6, t.land.hearthY, 0).empty());
			WANT(!t.mayPlace(D.building("akar_ev1"), int(m.x), int(m.y), 0).empty());
			sound(t);
		}
	// The calm one goes on as it was and does not know the new verbs.
	Town t;
	t.start(D, C, 7);
	WANT(!t.winter && t.people.size() == 4 && t.piles.empty() && !t.draw(YardKind::Field, { 1, 2 }).empty() && t.why("food").empty());
}
static void goods()
{
	Town t;
	t.start(D, C, 3, Folk::Kor, 0, 1);
	const int wood = D.good("odun"), bread = D.good("ekmek");
	const Spot a{ 50.2f, 50.2f };
	const int p = put(t, wood, 3, a);
	WANT(put(t, wood, 2, { 50.8f, 50.6f }) == p && std::fabs(pile(t, p)->n - 5) < .001f);       // the same tile is the same heap
	WANT(put(t, wood, 2, a, -1, 1, .9f) != p);                                                  // but not wet wood with dry
	const Load l = take(t, p, 1.5f);
	WANT(l.good == wood && l.n == 1.5f && std::fabs(pile(t, p)->n - 3.5f) < .001f);
	WANT(take(t, p, 99).n == 3.5f && !pile(t, p) && take(t, p, 1).n == 0);
	WANT(std::fabs(spend(t, wood, 1000, a) - 32) < .01f && t.store[size_t(wood)] < .01f);
	// Four days in the dry; soaked, hardly more than one.
	const int loaf = put(t, bread, 1, a), soaked = put(t, bread, 1, { 60, 50 }, -1, 1, 1);
	const float last = daysLeft(t, *pile(t, soaked));
	WANT(std::fabs(daysLeft(t, *pile(t, loaf)) - 4) < .01f && std::fabs(last - 1) < .01f);
	t.people.clear(); t.households.clear();                                                       // nobody there to eat it
	t.tick(1.3);
	WANT(pile(t, loaf) && pile(t, loaf)->fresh < .7f && !pile(t, soaked));
	sound(t);
}
static void causes()
{
	Town t;
	t.start(D, C, 3, Folk::Kor, 0, 1);
	const int who = t.people[3].id;
	const std::string name = t.people[3].name;
	const int off = because(t, { .key = "watch_off" }), watch = because(t, { .key = "no_watch", .because = off }), fire = because(t, { .key = "fire_out", .building = 1, .because = watch });
	WANT(because(t, { .key = "fire_out", .building = 1, .because = watch }) == fire && causeAt(t, off)->ours && !causeAt(t, fire)->ours);                          // the same trouble on the same day
	const int cold = because(t, { .key = "cold", .person = who, .much = 3, .because = fire }), end = because(t, { .key = "died_cold", .person = who, .because = cold });
	die(t, who, end);
	WANT(t.people.size() == 23 && !t.person(who) && t.graves.size() == 1 && t.graves[0].why == end);
	const int loose = because(t, { .key = "nobody_needs_this" });
	for (int i = 0; i < 5; ++i) t.tick(1);
	const std::vector<Part> chain = t.chain(t.graves[0].why);
	WANT(chain.size() == 5 && chain[0].text == name + " died of cold." && chain[1].text == "They hadn't been warm for days." && !chain[4].would.empty());
	WANT(!causeAt(t, loose));                                                                   // forgotten: nothing points to it
	sound(t);
}
/** A town with something in every list. */
static Town full()
{
	Town t;
	t.start(D, C, 5, Folk::Kor, 1, 2);
	const int x = t.land.hearthX, y = t.land.hearthY;
	t.place(D.building("ocak"), x, y, 0);
	for (int i = 0; i < 40; ++i) t.place(D.building(i % 3 ? "kor_ev1" : "ambar"), x - 12 + i * 7 % 29, y - 12 + i * 11 % 27, i);
	for (Building& b : t.buildings) b.built = 1, b.done = true;
	Yard f;
	f.id = t.nextId++; f.kind = YardKind::Store; f.name = "upper yard"; f.hands = 3; f.urgency = 2;
	for (int i = 0; i < 9; ++i) if (const int k = int(Land::at(x + 6 + i % 3, y + 8 + i / 3)); t.taken[size_t(k)] < 0) f.tiles.push_back(k), t.yardOf[size_t(k)] = f.id;
	f.people = { t.people[4].id }; t.people[4].job = f.id;
	t.yards.push_back(f);
	t.sown[Land::at(x + 6, y + 8)] = { 1, true, .4f, .2f, -1 };
	put(t, D.good("arpa"), 4, middleOf(t, f.id), f.id); put(t, D.good("odun"), 6, {}, t.buildings.back().id, 1, .7f);
	t.buildings.back().hands = 0; t.buildings.back().heat = 1.25f; t.buildings.back().wear = .1f;
	t.fields.snow[5] = .123456f; t.fields.depth[77] = .3333333f;
	t.people[2].body.ill[size_t(Ill::Lung)] = .37f; t.people[2].body.why[size_t(Ill::Lung)] = because(t, { .key = "cough", .person = t.people[2].id });
	t.people[5].load = { D.good("odun"), .7f, 1, .2f };
	t.people[6].task = { .what = Do::Carry, .place = f.id, .x = 3, .y = 4, .pile = t.piles[0].id, .good = t.piles[0].good, .n = 1 };
	t.decided.push_back({ { .ration = 1, .grey = true }, t.day + 1, { t.people[1].id } });
	t.requests.push_back({ t.nextId++, "boat", "A boat", "Three of them.", -1, -1, t.day + 2 });
	trust(t, -4, "Rations cut", -1);
	t.ring(1, 2, Do::Quench);
	die(t, t.people[9].id, because(t, { .key = "died_cold", .person = t.people[9].id }));
	return t;
}
static void saves()
{
	Town t = full();
	const std::string text = t.save();
	Town u;
	WANT(u.load(D, C, text) && u.winter && !u.lost && u.save() == text);
	const Reckoning now = t.count();                                            // the bar shows this town, not the new one the load began with
	WANT(u.reckoning.until == now.until && u.reckoning.foodDays == now.foodDays && u.reckoning.fuelNights == now.fuelNights);
	Town fresh;
	fresh.start(D, C, t.seed, t.folk, t.landing, t.hardness);
	WANT(fresh.reckoning.foodDays != now.foodDays);
	WANT(u.fields.snow == t.fields.snow && u.fields.depth == t.fields.depth && u.yards.size() == 1 && u.person(t.people[4].id)->job == t.yards[0].id && u.graves.size() == 1);
	sound(u);
	for (int i = 0; i < 1500; ++i) t.tick(1. / 1440), u.tick(1. / 1440), t.notices.clear(), u.notices.clear();
	WANT(u.save() == t.save());                                                                 // and it goes on the same way
	// Neither game takes the other's save for its own.
	Town calm;
	calm.start(D, C, 5);
	WANT(calm.save().find("dort-nefes") != std::string::npos && text.find("dort-nefes") == std::string::npos);
	WANT(u.load(D, C, calm.save()) && !u.winter && u.piles.empty());
	// Damaged ones are read as far as they go.
	Dice dice(9);
	for (int i = 0; i < 12; ++i)
	{
		std::string bad = text;
		for (int k = 0; k < 6; ++k) { const size_t at = size_t(dice.below(int(bad.size()))); if (bad[at] >= '0' && bad[at] <= '9') bad[at] = char('0' + dice.below(10)); }
		if (Town v; v.load(D, C, bad)) { for (int k = 0; k < 200; ++k) v.tick(1. / 1440); (void)v.save(); (void)v.count(); for (const Cause& c : v.causes) (void)v.chain(c.id); }
	}
}
/** Nobody is left: such a save opens as what it is, with its own count. */
static void emptied()
{
	Town t = full();
	for (size_t n = t.people.size(); n > 0 && !t.people.empty(); --n) die(t, t.people.back().id, because(t, { .key = "died_cold", .person = t.people.back().id }));
	Town u;
	WANT(t.people.empty() && t.ending.day >= 0 && u.load(D, C, t.save()) && u.people.empty() && u.ending.day == t.ending.day);
	const Reckoning now = t.count();
	WANT(u.reckoning.until == now.until && u.reckoning.foodDays == now.foodDays && u.reckoning.fuelNights == now.fuelNights);
}
int main(int, char** a)
{
	D = readData(a[1]);
	C.read(D);
	for (const std::string& p : D.problems) std::printf("data: %s\n", p.c_str()), ++Wrong;
	begin(); goods(); causes(); saves(); emptied();
	return Wrong != 0;
}
#endif
