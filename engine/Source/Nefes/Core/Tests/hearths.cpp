#ifdef NEFES_TESTS
#include "Village.h"

/** The Common Hearth is nobody's job and everybody's: ten days, and the first three in twelve valleys. */
/** Everybody is ordered away, the wood lies 25 tiles off: the Common Hearth burns all the same, for ten days. */
static void common(double from)
{
	Town t;
	t.start(D, C, 7, Folk::Kor, 0, 1);
	const int wood = D.good("odun");
	WANT(t.place(D.building("ocak"), t.land.hearthX, t.land.hearthY, 0).empty());
	t.buildings.back().built = 1; t.buildings.back().done = true;
	const int hearth = t.buildings.back().id;
	WANT(t.place(D.building("kor_firin"), t.land.hearthX + 9, t.land.hearthY + 9, 0).empty() || t.place(D.building("kor_firin"), t.land.hearthX - 9, t.land.hearthY - 9, 0).empty());     // a big thing to build, and nothing to build it with
	t.day = from;
	t.tick(1. / 1440);
	for (const Pile& p : std::vector<Pile>(t.piles)) if (D.goods[size_t(p.good)].burns > 0) take(t, p.id, p.n);
	Spot far{ -1, -1 };
	for (int k = 0; k < 64 && far.x < 0; ++k)
		if (const Spot s{ t.land.hearthX + 25 * std::cos(float(k) * .0982f), t.land.hearthY + 25 * std::sin(float(k) * .0982f) }; t.walk.open(int(s.x), int(s.y)) && t.walk.piece(s) == t.walk.piece({ t.people[0].x, t.people[0].y })) far = s;
	WANT(far.x > 0);
	put(t, wood, 90, far);
	std::vector<int> tiles;
	for (int y = t.land.hearthY + 6; y < MapSize; ++y) for (int x = t.land.hearthX - 12; x < t.land.hearthX + 12; ++x) if (tiles.size() < 150 && Land::inside(x, y) && t.walk.open(x, y)) tiles.push_back(int(Land::at(x, y)));
	t.draw(YardKind::Field, tiles);
	WANT(!t.yards.empty());
	for (const Yard& y : t.yards) t.ask(y.id, 24, 2);
	int out = 0, trips = 0;
	for (int m = 0; m < 10 * 1440; ++m)
	{
		for (Person& p : t.people) p.body.fed = p.body.watered = p.body.warm = 1, p.body.ate = t.day, p.body.ill.fill(0), p.body.strength = p.stage == Stage::New ? 0.f : 1.f;
		const bool was = std::any_of(t.people.begin(), t.people.end(), [&](const Person& p) { return p.task.what == Do::Feed && p.task.place == hearth; });
		t.tick(1. / 1440);
		trips += !was && std::any_of(t.people.begin(), t.people.end(), [&](const Person& p) { return p.task.what == Do::Feed && p.task.place == hearth; });
		out += std::none_of(t.fires.begin(), t.fires.end(), [](const FireAt& f) { return f.state != FireAt::Out; });      // in the first hour it is still the pot of coal
	}
	printf("the Common Hearth from day %.0f to %.0f: %d minutes out, %d times somebody went for it, %.1f loads eaten\n", from, t.day, out, trips, fireOf(t, hearth) ? fireOf(t, hearth)->ate : 0.f);
	WANT(out == 0);
	// When no grown person can stand, a child goes.
	FireAt& f = *fireOf(t, hearth);
	f.fuel = .1f;
	const Person* child = nullptr;
	for (Person& p : t.people) { p.task = {}; if (p.stage == Stage::Child) child = &p; else p.body.strength = 0; }
	WANT(child && elementsTask(t, *child).what == Do::Feed && elementsTask(t, *child).urgency == 2);
	for (Person& p : t.people) if (p.stage == Stage::Grown) { p.body.strength = 1; WANT(elementsTask(t, *child).what == Do::None && elementsTask(t, p).place == hearth); break; }
}
/** The first three days as they really are: the hearth is built around or beside the pot of coal, the Keeper asks for a fire every hour, and between the two it never goes out. */
static void firstDays(uint32_t seed)
{
	Town t;
	t.start(D, C, seed, Folk::Kor, int(seed % 3), 1);
	WANT(!t.fires.empty());
	bool stands = false;
	for (int r = 0; r < 14 && !stands; ++r) for (int y = -r; y <= r && !stands; ++y) for (int x = -r; x <= r && !stands; ++x) stands = t.place(D.building("ocak"), t.land.hearthX + x, t.land.hearthY + y, 0).empty();
	WANT(stands);
	const int hearth = t.buildings.back().id;
	int out = 0, late = 0;
	for (int m = 0; m < 3 * 1440; ++m)
	{
		if (m % 60 == 0) t.light(hearth, -1);
		t.tick(1. / 1440);
		const FireAt* f = fireOf(t, hearth);
		const bool burns = f && f->state != FireAt::Out;
		out += std::none_of(t.fires.begin(), t.fires.end(), [](const FireAt& g) { return g.state != FireAt::Out; });
		late += t.building(hearth)->done && !burns;
	}
	if (out || late > 60) printf("seed %u: no fire at all for %d minutes, the hearth without one for %d\n", seed, out, late);
	WANT(out == 0 && late <= 60 && t.building(hearth)->done);
}
/** A house that goes out at eight in the evening stays cold until morning; with a word of the Keeper somebody still goes before lying down (UI/NefesOrders.cpp offers it). */
static void asked()
{
	Town t;
	t.start(D, C, 7, Folk::Kor, 0, 1);
	const int hearth = house(t, "ocak"), homes[] = { house(t, "kor_ev1"), house(t, "kor_ev1") };
	put(t, D.good("odun"), 12, { t.land.hearthX + 4.f, t.land.hearthY + 8.f });
	int soon[2] = { 0, 0 }, nights = 0;
	for (int day = 1; day <= 5; ++day)
	{
		while (t.day < day + 20.05 / 24) t.tick(1. / 1440);
		for (int home : homes)
		{
			++nights;
			for (int word = 0; word < 2; ++word)
			{
				Town u = t;
				FireAt* f = fireOf(u, home);
				if (!f) continue;
				f->state = FireAt::Out; f->asked = false; f->fuel = f->coal = 0;
				if (word) WANT(elementsMayLight(u, home, hearth).empty() && u.light(home, hearth).empty() && fireOf(u, home)->asked);
				for (int m = 0; m < 180 && fireOf(u, home)->state == FireAt::Out; ++m) u.tick(1. / 1440);
				soon[word] += fireOf(u, home)->state != FireAt::Out;
			}
		}
	}
	printf("cold at eight in the evening: within three hours %d of %d houses burn again without a word, %d with one\n", soon[0], nights, soon[1]);
	WANT(soon[1] >= nights - 2 && soon[0] <= soon[1] / 2);
}
/** Nobody has a house and all sleep around the Common Hearth, on the first night of frost: it burns through it when wood lies near; when the wood lies far off nobody walks through the night for it, and when it does not last until the thaw it is saved. */
static void nights()
{
	for (const auto& [near, loads] : { std::pair{ true, 60.f }, std::pair{ false, 60.f }, std::pair{ true, 12.f } })
	{
		Town t;
		t.start(D, C, 7, Folk::Kor, 0, 1);
		WANT(t.place(D.building("ocak"), t.land.hearthX, t.land.hearthY, 0).empty());
		t.buildings.back().built = 1; t.buildings.back().done = true;
		const int hearth = t.buildings.back().id;
		t.day = 16.5;
		t.tick(1. / 1440);
		for (const Pile& p : std::vector<Pile>(t.piles)) if (D.goods[size_t(p.good)].burns > 0) take(t, p.id, p.n);
		Spot far{ -1, -1 };
		for (int k = 0; k < 64 && far.x < 0; ++k)
			if (const Spot s{ t.land.hearthX + 25 * std::cos(float(k) * .0982f), t.land.hearthY + 25 * std::sin(float(k) * .0982f) }; t.walk.open(int(s.x), int(s.y)) && t.walk.piece(s) == t.walk.piece({ t.people[0].x, t.people[0].y })) far = s;
		WANT(far.x > 0);
		put(t, D.good("odun"), loads, near ? Spot{ t.land.hearthX + 4.f, t.land.hearthY + 8.f } : far);
		int asleep = 0, cold = 0, walks = 0, burns = 0, hours = 0;
		for (int m = 0; m < 1080; ++m)
		{
			for (Person& p : t.people) p.body.fed = p.body.watered = 1, p.body.ate = t.day, p.body.ill.fill(0);
			t.tick(1. / 1440);
			if (t.hour() < 1 || t.hour() >= 5 || m % 60) continue;
			++hours; burns += fireOf(t, hearth)->state >= FireAt::Low;
			for (const Person& p : t.people)
			{
				if (p.task.what == Do::Sleep && p.task.there && p.task.place == hearth) ++asleep, cold += p.body.warm < .5f;
				walks += p.task.what == Do::Feed && std::hypot(p.x - t.land.hearthX, p.y - t.land.hearthY) > 15;
			}
		}
		printf("a night of frost around the Common Hearth, %.0f loads of wood %s: it burns in %d of %d hours, %d of %d sleepers are cold, %d on the way for wood\n", loads, near ? "beside it" : "25 steps off", burns, hours, cold, asleep, walks);
		WANT(asleep > 4 * hours);
		if (!near) WANT(walks <= hours); else if (loads > 20) WANT(burns == hours && cold * 4 < asleep); else WANT(burns == 0);
	}
}
/** Nobody has a bed yet: the first night they lie around the Common Hearth, not all on one spot. */
static void around()
{
	int slept = 0;
	for (uint32_t seed = 1; seed <= 4; ++seed)
	{
		Town t;
		t.start(D, C, seed, Folk::Kor, 0, 1);
		WANT(t.place(D.building("ocak"), t.land.hearthX, t.land.hearthY, 0).empty());
		t.buildings.back().built = 1; t.buildings.back().done = true;
		const int hearth = t.buildings.back().id;
		while (t.day < 1 + 1 / 24.) t.tick(1. / 1440);
		std::vector<const Person*> lie;
		for (const Person& p : t.people) if (p.task.what == Do::Sleep && p.task.there && p.task.place == hearth) lie.push_back(&p);
		for (const Person* p : lie)
		{
			WANT(std::count_if(lie.begin(), lie.end(), [&](const Person* q) { return std::hypot(q->x - p->x, q->y - p->y) < .3f; }) <= 3);
			WANT(awayFrom(t, *t.building(hearth), p->x, p->y) < 1);
		}
		slept += int(lie.size());
	}
	printf("the first night: %d people sleep around four Common Hearths\n", slept);
	WANT(slept >= 40);
}
int main(int, char** a)
{
	D = readData(a[1]);
	C.read(D);
	auto first = [](uint32_t from) { return [from] { for (uint32_t seed = from; seed < from + 3; ++seed) firstDays(seed); }; };
	together([] { common(0); }, [] { common(8); }, asked, nights, around, first(1), first(4), first(7), first(10));
	return Wrong != 0;
}
#endif
