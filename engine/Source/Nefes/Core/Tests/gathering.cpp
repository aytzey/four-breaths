#ifdef NEFES_TESTS
#include "Test.h"
#include "../Because.h"
#include "../Customs.h"
#include "../Goods.h"
#include "../Lives.h"
#include <cmath>
#include <set>

/** What the town does together (data/rites.json): Rites.cpp, and the food that is hidden when nobody trusts anybody. */
using namespace nefes;
static Defs D;
static Craft C;

static Town town(double day, int houses = 5)
{
	Town t;
	t.start(D, C, 5, Folk::Kor, 0, 1);
	const int x = t.land.hearthX, y = t.land.hearthY;
	t.place(D.building("ocak"), x, y, 0);
	for (int i = 0; i < 200 && int(t.buildings.size()) <= houses; ++i) t.place(D.building("kor_ev1"), x - 14 + i * 7 % 33, y - 14 + i * 11 % 31, 0);
	for (Building& b : t.buildings) b.built = 1, b.done = true;
	for (size_t i = 0; i < t.households.size() && i + 1 < t.buildings.size(); ++i) t.households[i].home = t.buildings[i + 1].id;
	t.day = day;
	return t;
}
static float moved(const Town& t, const std::string& text) { float n = 0; for (const Opinion& o : t.opinions) if (o.text.find(text) != std::string::npos) n += o.much; return n; }
static const Rite* going(const Town& t, const char* key) { for (const Rite& r : t.rites) if (r.key == key) return &r; return nullptr; }
/** Hour after hour; every so many of the people go where they are called, as Work lets them. */
static void live(Town& t, int hours, int every = 1)
{
	for (int h = 0; h < hours; ++h)
	{
		int i = 0;
		for (Person& p : t.people)
		{
			p.task = {};
			if (every > 0 && i++ % every == 0) if (const Task k = customsTask(t, p); k.what != Do::None) p.task = k, p.task.there = true, p.x = k.x, p.y = k.y;
		}
		t.day += 1 / 24.;
		customsHour(t);
	}
}
static void counted()
{
	Town t = town(12 + 5 / 24.);
	live(t, 1);
	WANT(t.requests.size() == 1 && t.requests[0].kind == "rite" && t.requests[0].title == "The Tally" && going(t, "kor_karar"));
	live(t, 4);
	int n = 0, far = 0;
	const Rite pile = *going(t, "kor_karar");
	for (Person& p : t.people) p.x = pile.x, p.y = pile.y, n += customsTask(t, p).what != Do::None;
	WANT(t.requests.empty() && n == 3);                                                         // the three counters
	for (Person& p : t.people) p.x = pile.x > 40 ? pile.x - 20 : pile.x + 20, far += customsTask(t, p).what != Do::None;
	WANT(far == int(t.people.size()));                                                          // who has three hours to go sets out now
	live(t, 2);
	n = 0;
	for (const Person& p : t.people) n += customsTask(t, p).what == Do::Talk;
	WANT(n == int(t.people.size()) && t.word.ration < 0);                                       // and then all of them
	Town u;
	WANT(u.load(D, C, t.save()) && u.rites.size() == t.rites.size() && u.save() == t.save());
	live(t, 1);
	WANT(t.word.ration == 0 && t.word.until == 20 && !going(t, "kor_karar") && std::fabs(moved(t, "piles") - 1) < .01f);
	// Not now.
	Town v = town(12 + 5 / 24.);
	live(v, 1);
	WANT(!v.answer(999, true).empty() && v.answer(v.requests[0].id, false).empty() && v.requests.empty());
	live(v, 10);
	WANT(v.word.ration < 0 && moved(v, "Tally") == -3);
	// Every other day there is none.
	Town w = town(5 / 24.);
	for (int d = 0; d < 12; ++d) { w.day = d + 5 / 24.; live(w, 2, 0); WANT(!going(w, "kor_karar") && !going(w, "kor_senlik")); }
}
static void night()
{
	for (int every : { 1, 2, 0 })
	{
		Town t = town(17 + 5 / 24.);
		live(t, 12, every);
		WANT(going(t, "kor_senlik") && going(t, "kor_senlik")->begun);
		std::set<std::pair<int, int>> spots;
		if (every == 1) for (const Person& p : t.people) { const Task k = customsTask(t, p); WANT(k.what == Do::WarmUp && spots.insert({ int(k.x * 4), int(k.y * 4) }).second); }
		live(t, 1, every);
		WANT(!going(t, "kor_senlik") && std::fabs(moved(t, "one ring") - (every ? 5.f / float(every) : 0)) < .3f);
	}
	Town t = town(17 + 5 / 24.);
	live(t, 12);
	t.ringing = { Do::Quench, 5, 5, t.day + 1 };
	live(t, 1);
	WANT(moved(t, "one ring") == 0 && moved(t, "broke off") == -1);
}
static void rows()
{
	Town t = town(3 / 24.);
	for (Person& p : t.people) p.body.ill[size_t(Ill::Lung)] = .3f, p.caller = true, p.skill[size_t(Skill::Fire)] = .5f;
	live(t, 10, 2);
	WANT(moved(t, "sunrise") > .05f && moved(t, "sunrise") < .15f && !going(t, "sunrise"));
	int better = 0, weaker = 0;
	for (const Person& p : t.people) better += p.body.ill[size_t(Ill::Lung)] < .29f, weaker += p.skill[size_t(Skill::Fire)] < .49f;
	WANT(better >= 11 && better <= 13 && weaker == int(t.people.size()) - better);
}
static void quarrels()
{
	int came = 0;
	float with = 0, without = 0;
	for (uint32_t seed = 1; seed < 40; ++seed)
		for (bool yes : { true, false })
		{
			Town t = town(6.2);
			t.dice = Dice(seed);
			for (int h = 0; h < 72; ++h)
			{
				if (yes && !t.requests.empty()) t.answer(t.requests[0].id, true);
				live(t, 1);
				for (const Rite& r : t.rites) if (r.person >= 0) { WANT(r.person != r.other && t.person(r.person)->leaning < t.person(r.other)->leaning); if (!yes && h % 7 == 0 && !r.begun) WANT(t.requests.size() == 1 && t.requests[0].text.find('{') == std::string::npos); }
			}
			came += moved(t, "quarrel") != 0;
			(yes ? with : without) += moved(t, "quarrel");
		}
	std::printf("78 times three days: %d quarrels, trust %+.0f where they were settled and %+.0f where nobody answered\n", came, with, without);
	WANT(came > 5 && came < 60 && with > 0 && without < 0);
}
static void sorrow()
{
	Town t = town(8.5);
	const int family = t.people[1].kin.household;
	for (Person& p : t.people) p.body.ill[size_t(Ill::Grief)] = .8f;
	die(t, t.people[1].id, -1);
	farewell(t, t.graves[0].id);
	for (const Person& p : t.people) WANT(std::fabs(p.body.ill[size_t(Ill::Grief)] - (p.kin.household == family ? .48f : .8f)) < .01f);
	WANT(!t.notices.empty() && t.notices.back().text.find("{") == std::string::npos && moved(t, "had their fire") == 1);
}
static void hidden()
{
	Town t = town(8.5);
	auto food = [&] { float n = 0; for (const Pile& p : t.piles) if (t.defs->goods[size_t(p.good)].id != "su") n += p.n * portions(t, p.good); return n; };
	auto away = [&] { float n = 0; for (const Household& h : t.households) for (const Amount& a : h.hidden) n += a.n * portions(t, a.good); return n; };
	const float all = food();
	customsMorning(t);
	WANT(away() == 0);
	t.trust = 30;
	for (int i = 0; i < 4; ++i) customsMorning(t), t.trust = 30;
	WANT(away() > 8 && std::fabs(food() + away() - all) < .1f);
	const float before = away();
	int whose = -1;
	for (const Household& h : t.households) if (!h.hidden.empty()) whose = h.members[0];
	hiddenFound(t, whose);
	WANT(away() < before && std::fabs(food() + away() - all) < .1f && moved(t, "was hidden") == -1);
	const std::vector<Part> chain = t.chain(t.opinions.back().cause);
	WANT(chain.size() == 2 && chain[0].text.find("Food was hidden in ") == 0);
	t.trust = 60;
	customsMorning(t);
	WANT(away() == 0 && std::fabs(food() - all) < .1f);
}
int main(int, char** a)
{
	D = readData(a[1]);
	C.read(D);
	counted(); night(); rows(); quarrels(); sorrow(); hidden();
	return Wrong != 0;
}
#endif
