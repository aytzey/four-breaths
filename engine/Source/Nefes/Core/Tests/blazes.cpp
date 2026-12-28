#ifdef NEFES_TESTS
#include "Village.h"

/** The fires people keep, loose fire, smoke, dirt in the river, roofs under snow, and how long a minute takes. */
/** Burns a meadow; answers how many tiles. */
static int burnt(Town t, float damp, double day, int at, bool gap, bool beat)
{
	t.day = day; t.fires.clear();
	std::fill(t.fields.damp.begin(), t.fields.damp.end(), damp);
	if (gap) for (int y = -7; y <= 7; ++y) for (int x = -7; x <= 7; ++x) if (const int r = std::max(std::abs(x), std::abs(y)); (r == 5 || r == 6 || r == 7) && Land::inside(at % MapSize + x, at / MapSize + y)) t.path[size_t(at + y * MapSize + x)] = 1;
	elementsLook(t, 1, 1, MapSize - 1, MapSize - 1);
	t.fields.blaze[size_t(at)] = .5f; t.fields.burns = { at };
	std::set<int> all;
	const Defs& d = *t.defs;
	if (beat) put(t, d.good("su"), 60, { float(at % MapSize) + 3, float(at / MapSize) + 3 });
	for (int64_t k = int64_t(t.day * 1440), to = k + 1440; k < to && !t.fields.burns.empty(); ++k)
	{
		t.day = double(k + 1) / 1440;
		elementsMinute(t, k + 1);
		all.insert(t.fields.burns.begin(), t.fields.burns.end());
		if (!beat || k % 8 || k < int64_t(day * 1440) + 40) continue;
		std::fill(t.about.begin(), t.about.end(), 0);
		for (int n = 0; n < 10; ++n)
		{
			Person& p = t.people[size_t(n)];
			if (p.task.what != Do::Quench) p.x = float(at % MapSize) + 2, p.y = float(at / MapSize) + 2;
			p.task = {}; p.body.strength = 1; p.stage = Stage::Grown;
			const Task q = elementsTask(t, p);
			if (q.what != Do::Quench) continue;
			if (q.pile >= 0) p.load = take(t, q.pile, q.n);
			elementsDone(t, p, q); p.task = q;
			if (q.tile >= 0) ++t.about[size_t(q.tile)];          // as Work does it
			p.x = q.x; p.y = q.y;
		}
	}
	return int(all.size());
}
static void blazes()
{
	Town t;
	t.start(D, C, 7, Folk::Kor, 0, 1);
	// The middle of the largest meadow.
	int at = -1, most = 0;
	for (int y = 12; y < MapSize - 12; ++y) for (int x = 12; x < MapSize - 12; ++x)
	{
		int n = 0;
		for (int b = -8; b <= 8; b += 2) for (int a = -8; a <= 8; a += 2) n += t.land.ground[Land::at(x + a, y + b)] == Ground::Cimen && !t.land.wet(x + a, y + b);
		if (n > most) most = n, at = int(Land::at(x, y));
	}
	double day = 6;
	while (day < 40 && !(weatherAt(7, day).wind > .3f && weatherAt(7, day).wind < .6f && weatherAt(7, day).rain <= 0 && weatherAt(7, day + .3).rain <= 0)) day += .05;
	const int dry = burnt(t, .12f, day, at, false, false), damp = burnt(t, .5f, day, at, false, false), gap = burnt(t, .12f, day, at, true, false), beaten = burnt(t, .12f, day, at, false, true);
	printf("a spark on the meadow: %d tiles when it is dry, %d when it is damp, %d inside a ring of three bare tiles, %d with ten people and water\n", dry, damp, gap, beaten);
	WANT(dry > 60 && damp < 8 && gap <= 81 && gap < dry && beaten < dry / 2);

	// A house without anybody burns down to its foot, takes the one next door along, and every loss has its reason.
	int lost = 0, jumped = 0, told = 0;
	float hours = 0;
	for (uint32_t k = 0; k < 6; ++k)
	{
		Town v = village();
		v.dice = Dice(k + 77); v.day = day; std::fill(v.fields.damp.begin(), v.fields.damp.end(), .3f); elementsLook(v, 1, 1, MapSize - 1, MapSize - 1);
		const size_t before = v.buildings.size();
		Building* b = v.building(v.households[1].home);
		v.fields.blaze[Land::at(b->x + 1, b->y + 1)] = .5f; v.fields.burns = { int(Land::at(b->x + 1, b->y + 1)) };
		because(v, { .key = "blaze", .building = b->id, .because = because(v, { .key = "left_alone", .building = b->id, .because = because(v, { .key = "hands_few" }) }) });
		for (int64_t m = int64_t(v.day * 1440), to = m + 1440; m < to; ++m)
		{
			v.day = double(m + 1) / 1440;
			elementsMinute(v, m + 1);
			if ((m + 1) % 60 == 0) elementsHour(v);
			if (v.building(v.households[1].home)) hours += 1 / 360.f;
		}
		lost += int(before - v.buildings.size());
		jumped += std::any_of(v.causes.begin(), v.causes.end(), [](const Cause& c) { return c.key == "jumped"; });
		told += std::any_of(v.notices.begin(), v.notices.end(), [](const Notice& n) { return n.text.find("stone foot") != std::string::npos; });
		sound(v);
		Town w;
		WANT(w.load(D, C, v.save()) && w.fields.burns.size() == v.fields.burns.size() && w.buildings.size() == v.buildings.size());
	}
	printf("six houses left to burn: down after %.1f hours, %d buildings lost, the fire jumped in %d of them\n", hours, lost, jumped);
	WANT(lost >= 6 && told >= 6 && hours > 2 && hours < 10);

	// Snow bends a worn roof until somebody shovels it.
	Town v = village();
	Building* b = v.building(v.households[1].home);
	b->wear = .97f; v.day = 17.4;
	std::fill(v.fields.snow.begin(), v.fields.snow.end(), .8f);
	Person& p = v.people[3];
	p.stage = Stage::Grown; p.x = float(b->x) - 1; p.y = float(b->y) - 1; p.task = {};
	for (FireAt& f : v.fires) f.fuel = 5, f.asked = false;
	const Task k = elementsTask(v, p);
	WANT(k.what == Do::Shovel);
	Town left = v;
	p.task = k; elementsDone(v, p, k);
	for (int h = 0; h < 10; ++h) v.day += 1 / 24., left.day += 1 / 24., elementsHour(v), elementsHour(left);
	WANT(left.buildings.size() < v.buildings.size() || k.place != b->id);
	WANT(std::any_of(left.causes.begin(), left.causes.end(), [](const Cause& c) { return c.key == "roof_fell"; }));
}
/** Smoke in the air and dirt in the river. */
static void air()
{
	Town t;
	t.start(D, C, 7, Folk::Kor, 0, 1);
	// Smoke goes with the wind and stays when there is none; green wood gives more of it.
	auto smoke = [&](float green, double day)
	{
		Town s = t;
		s.day = day; s.fires[0].state = FireAt::Burning; s.fires[0].banked = false; s.fires[0].fuel = 1000; s.fires[0].green = green;
		days(s, .15);
		return *std::max_element(s.fields.smoke.begin(), s.fields.smoke.end());
	};
	double calm = 0, windy = 0;
	for (double d = 1; d < 80; d += .1) { const float a = weatherAt(7, d).wind, b = weatherAt(7, d + .15).wind; if (!calm && a < .16f && b < .16f) calm = d; if (!windy && a > .6f && b > .6f) windy = d; }
	WANT(calm > 0 && windy > 0);
	const float dry = smoke(0, windy), green = smoke(1, windy), still = smoke(0, calm);
	printf("smoke over a burning fire: %.2f in the wind, %.2f with green wood, %.2f in still air\n", dry, green, still);
	WANT(green > 2.5f * dry && still > 1.5f * dry && dry < .2f);

	// Dirt goes down with the water and never up.
	{
		Town s = t;
		int top = -1;
		std::vector<int> below;
		for (int i = 0; i < MapSize * MapSize; ++i)
		{
			std::vector<int> way;
			for (int k = i; k >= 0 && s.land.lie.stream[size_t(k)] >= 0 && way.size() < 500; k = s.land.lie.stream[size_t(k)]) way.push_back(k);
			if (way.size() > below.size()) below = way, top = i;
		}
		WANT(top >= 0);
		s.people.clear(); s.piles.clear();
		s.fields.foul[size_t(top)] = 1;
		days(s, .2);
		float down = 0, up = 0;
		for (size_t i = 0; i < s.fields.foul.size(); ++i) (std::find(below.begin(), below.end(), int(i)) != below.end() ? down : up) += s.fields.foul[i];
		printf("dirt in the river: %zu tiles below, %.2f on them, %.3f elsewhere\n", below.size(), down, up);
		WANT(below.size() > 20 && down > .1f && up < .05f);
		days(s, 5);
		WANT(*std::max_element(s.fields.foul.begin(), s.fields.foul.end()) < .06f);
	}
}
static void speed()
{
	using Clock = std::chrono::steady_clock;
	Town t = village();
	double most = 0, all = 0;
	for (int k = 1; k <= 1440; ++k)
	{
		const auto from = Clock::now();
		t.day += 1. / 1440;
		elementsMinute(t, k);
		if (k % 60 == 0) elementsHour(t);
		const double ms = std::chrono::duration<double, std::milli>(Clock::now() - from).count();
		all += ms; most = std::max(most, ms);
	}
	printf("elements: mean %.3f ms a minute, worst %.2f\n", all / 1440, most);
}
static void fires()
{
	Town t = village();
	const int home = t.households[1].home, wood = D.good("odun");
	// Coal comes from the hearth without a word, to every house somebody lives in; the pot in the open has moved into the hearth.
	hours(t, .5);
	WANT(t.fires.size() == 4);
	for (const FireAt& f : t.fires) WANT(f.building >= 0 && f.state >= FireAt::Low && f.why < 0);
	const Building& h = *t.building(home);
	auto at = [&](float x, float y) { return t.fields.fire[Land::at(int(x), int(y))]; };
	WANT(at(h.x + 1.5f, h.y + 1.5f) > .25f);
	WANT(at(t.land.hearthX + 2.5f, t.land.hearthY + 2.5f) > .3f && at(t.land.hearthX + 2.5f, t.land.hearthY - 7.5f) < .31f);
	WANT(t.fields.light[Land::at(int(h.x) + 1, int(h.y) + 1)] > .3f);
	WANT(std::any_of(t.households.begin(), t.households.end(), [](const Household& q) { return !q.coalKin.empty(); }) || fireOf(t, home)->from == fireOf(t, t.buildings[0].id)->building);
	WANT(!elementsLight(t, home, -1).empty() && !elementsLight(t, 9999, -1).empty());

	// They eat what the Count reckons with, in every season; nobody has to light one again.
	for (const double day : { 2., 7., 12., 17. })
	{
		t.day = day;
		hours(t, .5);
		float before = t.store[size_t(wood)], reckoned = 0;
		for (const FireAt& f : t.fires) before += f.fuel;
		const double from = t.day;
		for (int k = 0; k < 2; ++k)
		{
			float cold = 0;
			for (int q = 0; q < 24; ++q) cold += weatherAt(t.seed, t.day + q / 24., t.hardness).cold / 24;
			for (const Building& b : t.buildings) reckoned += eatsADay(t, b, cold, true);
			hours(t, 1);
		}
		float after = t.store[size_t(wood)];
		for (const FireAt& f : t.fires) { after += f.fuel; WANT(f.state != FireAt::Out && f.why < 0); }
		printf("day %4.1f: four fires ate %.1f loads in two days, reckoned %.1f\n", from, before - after, reckoned);
		WANT(std::fabs(before - after - reckoned) < reckoned * .15f);
		if (t.store[size_t(wood)] < 200) put(t, wood, 200, { t.land.hearthX + 7.5f, t.land.hearthY + 7.5f });
	}

	// A house whose people sleep at the neighbors' by order needs no fire at all, and nobody writes a trouble down for it.
	{
		Town u = t;
		u.day = 17; u.customs.hearths = 1;
		Building& b = *u.building(home);
		b.night = u.households[2].home;
		hours(u, 1);
		WANT(eatsADay(u, b, .8f, false) == 0 && eatsADay(u, b, .8f, true) > 4);
		WANT(fireOf(u, home)->state == FireAt::Out && fireOf(u, home)->why < 0 && fireOf(u, b.night)->state != FireAt::Out);
	}

	// In the cold one of the household sees to their own hearth before anything else, wherever they are; a log that lies on it is enough. At the neighbors' by order they leave it cold.
	{
		Town u = t;
		u.day = 17.5;
		WANT(u.weather().cold > .45f);
		hours(u, .05);
		FireAt& own = *fireOf(u, home);
		Person& p = *u.person(u.households[1].members[0]);
		for (Person& q : u.people) q.task = {};
		p.stage = Stage::Grown; p.body.strength = 1; p.x = u.land.hearthX + 7.f; p.y = u.land.hearthY + 7.f;
		own.state = FireAt::Out; own.fuel = .5f; own.green = 0; own.asked = true;
		const Task k = elementsTask(u, p);
		WANT(k.what == Do::Light && k.place == home && k.urgency == 2 && k.pile < 0);
		elementsDone(u, p, k);
		WANT(own.state >= FireAt::Low && own.fuel == .5f);
		own.state = FireAt::Out; own.asked = true; u.customs.hearths = 1; u.building(home)->night = u.households[2].home;
		elementsHour(u);
		WANT(elementsTask(u, p).place != home && fireOf(u, home)->state == FireAt::Out);
	}
	// Wood that lies half a day away is told as the reason, by the house and by whoever freezes in it.
	{
		Town u = t;
		u.day = 17.5;
		for (size_t i = u.piles.size(); i-- > 0;) take(u, u.piles[i].id, 1e6f);
		put(u, wood, 100, { u.land.hearthX + 38.5f, u.land.hearthY + 20.5f });
		FireAt& own = *fireOf(u, home);
		own.state = FireAt::Out; own.fuel = 0; own.asked = false; own.why = -1;
		hours(u, .05, false);
		own.asked = false; own.state = FireAt::Embers; own.fuel = .01f; own.banked = false;
		hours(u, .05, false);
		const Cause* c = causeAt(u, own.why);
		WANT(c && causeAt(u, c->because) && causeAt(u, c->because)->key == "wood_far" && u.building(home)->says.find("too far") != std::string::npos);
	}

	// The reason is the one that was decisive, down to what the Keeper could have done.
	{
		auto told = [&](Town u, auto&& set)
		{
			u.day = 17.5;
			for (size_t i = u.piles.size(); i-- > 0;) take(u, u.piles[i].id, 1e6f);
			for (Person& p : u.people) p.task = {}, p.body.strength = 1;
			hours(u, .05, false);
			for (FireAt& f : u.fires) f.ate = f.blown = 0;
			FireAt& f = *fireOf(u, home);
			set(u, f);
			f.asked = false; f.state = FireAt::Embers; f.fuel = .01f; f.banked = false; f.why = -1;
			hours(u, .05, false);
			std::string all;
			for (const Cause* c = causeAt(u, fireOf(u, home)->why); c; c = causeAt(u, c->because)) all += c->key + (c->ours ? "! " : " ");
			return all;
		};
		const Spot near{ t.land.hearthX + 7.5f, t.land.hearthY + 7.5f };
		auto yard = [&](Town& u) { u.yards.push_back({}); u.yards.back().id = 900; u.yards.back().kind = YardKind::Wood; };
		WANT(told(t, [&](Town& u, FireAt&) { yard(u); }) == "fire_out wood_short wood_uncut! hands_free! ");
		WANT(told(t, [&](Town& u, FireAt&) { yard(u); put(u, D.good("cali"), 9, near); }) == "fire_out wood_brush wood_uncut! hands_free! ");
		WANT(told(t, [&](Town& u, FireAt&) { yard(u); u.building(home)->hands = int(u.people.size()) / 2; }).ends_with("wood_uncut! hands_away! "));
		WANT(told(t, [&](Town& u, FireAt&) { yard(u); const int site = house(u, "kor_ev1"); u.building(site)->built = .5f; u.building(site)->done = false; put(u, wood, 60, { u.building(site)->x + 1.5f, u.building(site)->y + 1.5f }, site); }) == "fire_out wood_short wood_in_sites! ");
		WANT(told(t, [&](Town& u, FireAt&) { put(u, wood, 100, near); }) == "fire_out wood_late! ");
		WANT(told(t, [&](Town& u, FireAt& f) { yard(u); f.ate = 20; f.blown = 4; }) == "fire_out wood_short wind_ate! windy_spot! ");
	}
	// In the open wind a fire eats more, and only that is counted as the wind's part.
	for (const float lee : { 0.f, 1.f })
	{
		Town u = t;
		u.day = 16;
		for (FireAt& f : u.fires) f.ate = f.blown = 0;
		for (int k = 0; k < 48; ++k)
		{
			std::fill(u.fields.lee.begin(), u.fields.lee.end(), lee);
			for (FireAt& f : u.fires) f.fuel = 2;
			u.day += 1. / 24;
			elementsHour(u);
		}
		const FireAt& f = *fireOf(u, home);
		WANT(f.ate > 4 && (lee > 0 ? f.blown == 0 : f.blown > .05f * f.ate && f.blown < .4f * f.ate));
		std::printf("a house %s: %.1f loads in two days, %.1f of them for the wind\n", lee > 0 ? "in the lee" : "in the open wind", f.ate, f.blown);
	}

	// Without anybody they glow on and go out, each with its reason.
	t.day = 16.1; t.customs.watch = 0;
	hours(t, .05);
	for (Person& p : t.people) p.x = 5, p.y = 5;
	hours(t, 3.6, false);
	for (const FireAt& f : t.fires)
	{
		WANT(f.state == FireAt::Out && f.why > 0 && hoursLeft(f) == 0);
		std::set<std::string> keys;
		bool ours = false;
		for (const Cause* c = causeAt(t, f.why); c; c = causeAt(t, c->because)) keys.insert(c->key), ours = ours || c->ours;
		WANT(keys.count("fire_out") && (keys.count("no_watch") || keys.count("hands_free") || keys.count("hands_away")) && keys.size() >= 2);
	}
	for (Person& p : t.people) p.x = t.land.hearthX + 7.f, p.y = t.land.hearthY + 7.f;
	// The Keeper says from whose coal.
	WANT(!elementsLight(t, home, t.buildings[0].id).empty());
	WANT(elementsLight(t, t.buildings[0].id, -1).empty() && hands(t) > 0 && fireOf(t, t.buildings[0].id)->state >= FireAt::Low);
	fireOf(t, home)->state = FireAt::Out;
	WANT(elementsLight(t, home, t.buildings[0].id).empty() && hands(t) > 0 && fireOf(t, home)->state >= FireAt::Low && fireOf(t, home)->from == t.buildings[0].id);

	// Wood that ran out has another reason.
	for (size_t i = t.piles.size(); i-- > 0;) take(t, t.piles[i].id, 1e6f);
	t.day = 38.3;
	hours(t, 1.4);
	const Cause* c = causeAt(t, fireOf(t, home)->why);
	WANT(c && causeAt(t, c->because) && causeAt(t, c->because)->key == "wood_short");

	// A house that is taken down takes its fire along; a loaded town goes on in the same way.
	Town u = village();
	hours(u, .7);
	Town v;
	WANT(v.load(D, C, u.save()) && v.fires.size() == u.fires.size());
	for (Person& p : u.people) p.task = {};
	for (Person& p : v.people) p.task = {};
	hours(u, .5); hours(v, .5);
	for (size_t i = 0; i < u.fires.size() && i < v.fires.size(); ++i) WANT(u.fires[i].state == v.fires[i].state && std::fabs(u.fires[i].fuel - v.fires[i].fuel) < .01f && u.fires[i].want == v.fires[i].want);
	WANT(u.remove(u.households[1].home).empty() && u.fires.size() == 3);
}
int main(int, char** a)
{
	D = readData(a[1]);
	C.read(D);
	together(fires, blazes, air);
	speed();
	return Wrong != 0;
}
#endif
