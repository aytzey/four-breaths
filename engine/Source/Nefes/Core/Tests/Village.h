#pragma once
#ifdef NEFES_TESTS
#include "Test.h"
#include "../Because.h"
#include "../Elements.h"
#include "../Goods.h"
#include "../People.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <numeric>
#include <set>
#include <thread>

/** What seasons, thaws, blazes and hearths share: they test Elements.cpp (docs/WINTER.md, "The order of an hour", 1 to 3) side by side, and none waits for another. */
using namespace nefes;
inline Defs D;
inline Craft C;
/** Side by side: with everything checked each of these takes a minute. Nothing in the core is shared between towns. */
template <class... F> void together(F... parts) { std::thread all[] = { std::thread(parts)... }; for (std::thread& t : all) t.join(); }

/** Whoever is asked does it at once: the tasks of the fires without anybody walking. Answers how many were done. */
inline int hands(Town& t, bool feed = true)
{
	int done = 0;
	for (size_t i = 0; i < t.people.size(); ++i)
	{
		Person& p = t.people[i];
		p.task = {};
		const Task k = elementsTask(t, p);
		if (k.what == Do::Watch) { p.task = k; p.task.there = true; continue; }
		if ((k.what != Do::Feed && k.what != Do::Light) || !feed) continue;
		WANT((k.place >= 0 ? t.building(k.place) != nullptr : k.tile >= 0) && k.hours > 0 && (k.pile < 0 || (pile(t, k.pile) && k.n > 0 && k.good >= 0)));       // a log may lie on the hearth already
		if (k.pile >= 0) p.load = take(t, k.pile, k.n);
		elementsDone(t, p, k);
		WANT(p.load.n <= 0);
		++done;
	}
	return done;
}
inline int house(Town& t, const char* id)
{
	const int def = D.building(id);
	for (int r = 3; r < 30; ++r) for (int y = t.land.hearthY - r; y <= t.land.hearthY + r; ++y) for (int x = t.land.hearthX - r; x <= t.land.hearthX + r; ++x)
		if (t.mayPlace(def, x, y, 0).empty() && t.place(def, x, y, 0).empty()) { t.buildings.back().built = 1; t.buildings.back().done = true; return t.buildings.back().id; }
	return -1;
}
inline Town village(int hard = 1)
{
	Town t;
	t.start(D, C, 7, Folk::Kor, 0, hard);
	WANT(t.place(D.building("ocak"), t.land.hearthX, t.land.hearthY, 0).empty());
	t.buildings.back().built = 1; t.buildings.back().done = true;
	for (int k = 0; k < 3; ++k)
	{
		const int id = house(t, "kor_ev1");
		WANT(id >= 0);
		t.households[size_t(k + 1)].home = id;
		for (int m : t.households[size_t(k + 1)].members) if (Person* p = t.person(m)) { const Spot s{ t.building(id)->x + 1.5f, t.building(id)->y + 1.5f }; p->home = id; p->x = s.x; p->y = s.y; }
	}
	put(t, D.good("odun"), 400, { t.land.hearthX + 7.5f, t.land.hearthY + 7.5f });
	return t;
}
inline void hours(Town& t, double days, bool feed = true)
{
	for (int64_t k = int64_t(t.day * 1440), to = k + int64_t(days * 1440); k < to; ++k)
	{
		t.day = double(k + 1) / 1440;
		elementsMinute(t, k + 1);
		if ((k + 1) % 10 == 0) hands(t, feed);
		if ((k + 1) % 60 == 0) elementsHour(t);
	}
}
/** Lets the fields run without people or fires, as fast as they go. */
inline void days(Town& t, double much)
{
	for (int64_t k = int64_t(t.day * 1440), to = k + int64_t(much * 1440); k < to; ++k) t.day = double(k + 1) / 1440, elementsMinute(t, k + 1);
}
inline float mean(const Town& t, const std::vector<float>& f, auto&& where)
{
	double sum = 0;
	int n = 0;
	for (int i = 0; i < MapSize * MapSize; ++i) if (!t.land.wet(i % MapSize, i / MapSize) && where(size_t(i))) sum += f[size_t(i)], ++n;
	return n ? float(sum / n) : 0;
}
inline void sound(const Town& t)
{
	const Fields& f = t.fields;
	for (const std::vector<float>* v : { &f.fire, &f.light, &f.blaze, &f.fuel, &f.damp, &f.water, &f.snow, &f.foul, &f.depth, &f.strength, &f.smoke, &f.lee })
	{
		WANT(v->size() == size_t(MapSize) * MapSize);
		const float most = v == &f.water ? 3 : v == &f.snow ? 2 : v == &f.fire ? 1.4f : 1;
		int bad = 0;
		for (float x : *v) bad += !(x >= 0 && x <= most);
		if (bad) printf("field %d: %d wrong, %.3f to %.3f\n", int(v - &f.fire), bad, *std::min_element(v->begin(), v->end()), *std::max_element(v->begin(), v->end()));
		WANT(bad == 0);
	}
}
/** One year in two valleys: what is damp when, how much snow, how high the river comes. The two together are neither dry nor wet ones. */
inline void fields(uint32_t one, uint32_t other)
{
	auto all = [](size_t) { return true; };
	struct Seen { float seasons[4] = {}, highest = 0; } seen[2];
	auto valley = [&](uint32_t seed, Seen& s)
	{
		Town t;
		t.start(D, C, seed, Folk::Kor, 0, 1);
		t.fires.clear();
		float damp[4] = {}, snow = 0, high = 0, flooded = 0, left = 0;
		auto meadow = [&](size_t i) { return t.land.ground[i] == Ground::Cimen; };
		const float before = mean(t, t.fields.depth, all);
		for (int d = 0; d < 23; ++d)
		{
			days(t, 1);
			if (d < 20) damp[d / 5] += mean(t, t.fields.damp, meadow) / 5;
			if (d < 20) snow = std::max(snow, mean(t, t.fields.snow, meadow));
			if (d == 22) left = mean(t, t.fields.snow, meadow);
			for (int i = 0; i < MapSize * MapSize; ++i) if (t.land.lie.stream[size_t(i)] >= 0) high = std::max(high, t.fields.water[size_t(i)]);
			float under = 0;
			for (int i = 0; i < MapSize * MapSize; ++i) under += t.fields.water[size_t(i)] > .05f && !t.land.wet(i % MapSize, i / MapSize);
			flooded = std::max(flooded, under);
			sound(t);
		}
		const float gone = 1 - mean(t, t.fields.depth, all) / before;
		const Year y = yearOf(seed, 0);
		printf("seed %2u: grass damp in spring %.2f summer %.2f autumn %.2f winter %.2f; snow %.2f m, on day 23 %.3f; river up to %.2f m higher, %.0f tiles under water; %.1f%% of the soil lost (dry %.2f wet %.2f)\n", seed, damp[0], damp[1], damp[2], damp[3], snow, left, high, flooded, gone * 100, y.dry, y.wet);
		for (int k = 0; k < 4; ++k) s.seasons[k] = damp[k];
		s.highest = high;
		WANT(snow > .05f && snow < 1.2f && left < .03f && high < 1.7f && gone > 0 && gone < .1f);
	};
	together([&] { valley(one, seen[0]); }, [&] { valley(other, seen[1]); });
	float seasons[4];
	for (int k = 0; k < 4; ++k) seasons[k] = (seen[0].seasons[k] + seen[1].seasons[k]) / 2;
	const float highest = std::max(seen[0].highest, seen[1].highest);
	WANT(highest > .3f && seasons[0] > .35f && seasons[0] < .65f && seasons[1] > .15f && seasons[1] < seasons[0] && seasons[2] > seasons[1]);
}
#endif
