#ifdef NEFES_TESTS
// Saves that something has happened to, and towns that go on for a long time.
// enduring data: what is damaged is refused or survived. enduring data 0: many more of them. enduring data 200 10 1: ten towns for 200 days, with restless hands (minutes).
#define NEFES_PLAYER_ONLY
#include "playing.cpp"

static void sound(const Town& t)
{
	std::set<int> ids, houses;
	for (const Person& p : t.people) { WANT(p.x > 0 && p.y > 0 && p.x < MapSize && p.y < MapSize && p.joy >= 0 && p.joy <= 100); WANT(p.home < 0 || t.building(p.home)); WANT(p.job < 0 || t.building(p.job)); WANT(ids.insert(p.id).second); }
	for (const Building& b : t.buildings) { WANT(houses.insert(b.id).second); for (int p : b.people) WANT(t.person(p)); WANT(std::isfinite(b.height) && std::isfinite(b.work) && b.built >= 0 && b.built <= 1); }
	for (int i : t.taken) WANT(i < 0 || t.building(i));
	for (float s : t.store) WANT(s >= 0 && std::isfinite(s));
}
/** A town in the middle of its life: people under way, wishes, letters, things. */
static std::string alive(uint32_t seed, double days)
{
	Town t;
	t.start(D, C, seed);
	Player player{ t };
	put(t, def("zanaat"));
	for (int m = 0; m < int(days * 1440); ++m) { t.tick(1. / 1440); t.notices.clear(); if (m % 60 == 30 && t.hour() > 7) player.hour(); }
	rich(t);
	const int lamp = make(t, "fener");
	for (const Building& b : t.buildings) if (t.def(b).kind == "sus" && t.showItem(lamp, b.id).empty()) break;
	return t.save();
}
/** One value somewhere in it becomes another one. */
static void harm(Json& j, Dice& dice)
{
	Json* at = &j;
	while (at->size() && dice.below(9)) at = at->kind == Json::Object ? &at->fields[size_t(dice.below(int(at->fields.size())))].second : &at->list[size_t(dice.below(int(at->list.size())))];
	static const Json odd[] = { Json(), Json(-1), Json(0), Json(1e12), Json(-1e300), Json(2147483648.), Json(.5), Json(true), Json(""), Json("nobody"), Json::array(), Json::object(), Json(7), Json(129) };
	switch (dice.below(5))
	{
	case 0: if (at->kind == Json::Array && at->size()) { at->list.erase(at->list.begin() + dice.below(int(at->list.size()))); break; } [[fallthrough]];
	case 1: if (at->kind == Json::Array && at->size() > 1) { std::swap(at->list[0], at->list[size_t(dice.below(int(at->list.size())))]); break; } [[fallthrough]];
	case 2: if (at->kind == Json::Array && at->size()) { const Json twice = at->list[size_t(dice.below(int(at->list.size())))]; at->list.push_back(twice); break; } [[fallthrough]];
	case 3: if (at->kind == Json::Object && at->size()) { at->fields.erase(at->fields.begin() + dice.below(int(at->fields.size()))); break; } [[fallthrough]];
	default: *at = odd[dice.below(int(std::size(odd)))];
	}
}
static void damaged(int times)
{
	const std::string good = alive(3, 6);
	Town t;
	for (const std::string& bad : { std::string(), std::string("\0\0\0\0", 4), std::string(5000, '['), good + good, std::string("{\"oyun\":\"baska\"}") }) WANT(!t.load(D, C, bad));
	for (size_t cut = 0; cut < good.size(); cut += good.size() / 97 + 1) WANT(!t.load(D, C, good.substr(0, cut)));
	WANT(!t.defs);
	std::string no;
	const Json whole = Json::parse(good, no);
	int taken = 0;
	for (int i = 0; i < times; ++i)
	{
		Dice dice(uint32_t(2027 + i));
		Json j = whole;
		for (int k = 1 + dice.below(12); k > 0; --k) harm(j, dice);
		Town u;
		if (!u.load(D, C, j.write())) continue;
		++taken;
		run(u, .4);
		for (int k = 0; k < 6; ++k) { u.place(dice.below(int(D.buildings.size())), 40 + dice.below(50), 40 + dice.below(50), dice.below(4)); if (!u.buildings.empty()) { u.move(u.buildings[size_t(dice.below(int(u.buildings.size())))].id, 40 + dice.below(50), 40 + dice.below(50), 0); u.remove(u.buildings.back().id); } }
		run(u, .7);
		const int before = Wrong;
		sound(u);
		Town v;
		WANT(v.load(D, C, u.save()));
		if (Wrong != before) { std::printf("damage %d\n", i); break; }
	}
	std::printf("%d damaged saves, %d of them opened\n", times, taken);
	WANT(taken > times / 2);
}
static void enduring(uint32_t seed, int days)
{
	Town t;
	t.start(D, C, seed);
	Player player{ t };
	put(t, def("zanaat"));
	Dice dice(seed * 77 + 1);
	const auto from = std::chrono::steady_clock::now();
	for (int day = 0; day < days; ++day)
	{
		for (int m = 0; m < 1440; ++m)
		{
			t.tick(1. / 1440); t.notices.clear();
			if (m == 900) player.solve();
			if (m % 60 == 30 && t.hour() > 7 && t.hour() < 22) player.hour();
			if (m % 60 != 50 || t.buildings.size() < 12) continue;
			// Hands that are never content.
			const Building b = t.buildings[size_t(1 + dice.below(int(t.buildings.size()) - 1))];
			const int item = t.items.empty() ? -1 : t.items[size_t(dice.below(int(t.items.size())))].id, x = b.x + dice.below(9) - 4, y = b.y + dice.below(9) - 4;
			switch (dice.below(9))
			{
			case 0: if (t.def(b).kind != "zanaat") t.remove(b.id); break;
			case 1: case 2: t.move(b.id, x, y, dice.below(4)); break;
			case 3: t.setPattern(b.id, dice.below(3) ? item : -1); break;
			case 4: t.setTool(b.id, dice.below(3) ? item : -1); break;
			case 5: t.showItem(dice.below(3) ? item : -1, b.id); break;
			case 6: if (dice.below(4) == 0) t.give(item, t.people[size_t(dice.below(int(t.people.size())))].id); break;
			case 7: t.setRecipe(b.id, dice.below(5) - 1); break;
			default: for (int k = 0; k < 6; ++k) t.layPath(x + k, y, dice.below(4));
			}
		}
		sound(t);
		if (day % 5 == 4) { const std::string s = t.save(); Town u; WANT(u.load(D, C, s)); WANT(u.save() == s); t = std::move(u); }
		if (day % 50 == 49) std::printf("seed %u day %d: %zu people, joy %.0f, %zu buildings, %zu things, %zu letters, chapter %d; save %zu KB\n", seed, day + 1, t.people.size(), t.calm(), t.buildings.size(), t.items.size(), t.letters.size(), t.chapter, t.save().size() / 1024), std::fflush(stdout);
		if (Wrong) { std::printf("seed %u, day %d\n", seed, day); return; }
	}
	std::printf("seed %u: %.0f s\n", seed, std::chrono::duration<double>(std::chrono::steady_clock::now() - from).count());
}
int main(int argc, char** a)
{
	D = readData(a[1]); C.read(D);
	if (argc != 5) damaged(argc > 2 ? 4000 : 60);
	const int days = argc > 2 ? std::atoi(a[2]) : 0;
	for (uint32_t seed = argc > 4 ? uint32_t(std::atoi(a[4])) : 1, last = argc > 3 ? uint32_t(std::atoi(a[3])) : 1; days && seed <= last && !Wrong; ++seed) enduring(seed, days);
	return Wrong != 0;
}
#endif
