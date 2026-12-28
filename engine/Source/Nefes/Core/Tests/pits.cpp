#ifdef NEFES_TESTS
#include "Test.h"
#include "../Goods.h"
#include "../Here.h"
#include "../Yards.h"
#include <algorithm>
#include <cmath>
#include <ctime>

/** Pits (Yards.cpp, YardKind::Dig): stone, clay and sand because the Keeper wants them, not because a house waits. */
using namespace nefes;
static Defs D;
static Craft C;
static Town begin(uint32_t seed)
{
	Town t;
	t.start(D, C, seed, Folk::Kor, int(seed % 3), 1);
	WANT(t.place(D.building("ocak"), t.land.hearthX, t.land.hearthY, 0).empty());
	return t;
}
static void days(Town& t, double n) { for (int m = 0; m < int(n * 1440); ++m) t.tick(1. / 1440), t.notices.clear(); }
static bool lies(const Town& t, const char* good, int i)
{
	const size_t k = size_t(i);
	const std::string g = good;
	return g == "tas" ? t.fields.depth[k] < .3f : g == "kil" ? t.land.lie.clay[k] > .2f : t.land.lie.warm[k] > .3f || t.land.ground[k] == Ground::Kum;
}
static bool only(const Town& t, const char* good, int i) { for (const char* g : { "tas", "kil", "kum" }) if (lies(t, g, i) != (std::string(g) == good)) return false; return true; }
/** The nearest tiles with this good in the ground and nothing else, as the brush would find them; the pit's number, or -1. */
static int pit(Town& t, const char* good, size_t n)
{
	std::vector<std::pair<float, int>> all;
	for (int i = 0; i < int(t.yardOf.size()); ++i)
		if (const float d = std::hypot(float(i % MapSize) - t.land.hearthX - 2, float(i / MapSize) - t.land.hearthY - 2); d < 60 && only(t, good, i) && yardsMay(t, YardKind::Dig, i).empty() && onFoot(t, i)) all.push_back({ d, i });
	std::sort(all.begin(), all.end());
	std::vector<int> tiles;
	for (size_t k = 0; k < std::min(n, all.size()); ++k) tiles.push_back(all[k].second);
	return !tiles.empty() && t.draw(YardKind::Dig, tiles).empty() ? t.yards.back().id : -1;
}
static float left(const std::vector<Find>& all, int good) { for (const Find& f : all) if (f.good == good) return f.left; return -1; }

/** Two hands and no house: the stone lies there on the third day, and no more than was asked for. */
static void ready()
{
	const int stone = D.good("tas");
	for (uint32_t seed : { 1u, 2u, 3u, 5u })
	{
		Town with = begin(seed), without = begin(seed);
		const int at = pit(with, "tas", 40);
		WANT(at >= 0 && with.yard(at)->hands == 2 && with.yard(at)->name.ends_with(" pit"));
		days(with, 2); days(without, 2);
		std::printf("valley %u: after two days %.0f loads of stone with a pit, %.0f without; %s\n", seed, with.store[size_t(stone)], without.store[size_t(stone)], with.yard(at)->says.c_str());
		WANT(with.store[size_t(stone)] > without.store[size_t(stone)] + 8);
		// It stops at the number and goes on when that is raised.
		const int now = int(with.store[size_t(stone)]) + 5;
		WANT(with.setKeep(at, now).empty() && digKeeps(with, *with.yard(at), stone) == float(now));
		days(with, 2);
		WANT(with.store[size_t(stone)] >= float(now) - .1f && with.store[size_t(stone)] < float(now) + 3 && idleWood(with, *with.yard(at)) && with.yard(at)->people.empty() && with.yard(at)->says.starts_with("There's enough: "));
		WANT(with.setKeep(at, now + 60).empty());
		days(with, .5);
		WANT(!idleWood(with, *with.yard(at)) && with.yard(at)->people.size() == 2);
		Town u;
		WANT(u.load(D, C, with.save()) && u.lost == 0 && u.yard(at)->keep == now + 60 && u.yard(at)->kind == YardKind::Dig && u.save() == with.save());
	}
}
/** The card says how long the easy part lasts, by what was brought yesterday. */
static void lasting()
{
	for (uint32_t seed : { 1u, 3u })
	{
		Town t = begin(seed);
		const int at = pit(t, "tas", 60);
		WANT(at >= 0 && t.setKeep(at, 900).empty());
		days(t, .5);
		WANT(t.yard(at)->says.ends_with("By tomorrow it's clear how long the easy part lasts."));
		days(t, 1.5);
		std::printf("  two hands, valley %u: %s\n", seed, t.yard(at)->says.c_str());
		WANT(t.yard(at)->says.find("At this pace the easy part") != std::string::npos);
		// Three tiles are left: they are gone sooner than the new season is there.
		int n = 0;
		for (int i : t.yard(at)->tiles) if (const int key = (int(t.land.plants.size()) + i) * 8 + 7; !t.bare.count(key) && n++ > 2) t.bare[key] = 1;
		for (Plant& q : t.land.plants) if (stone(q) && t.yardOf[Land::at(int(q.x), int(q.y))] == at) q.gone = true;
		yardsHour(t);
		std::printf("  three tiles left: %s\n", t.yard(at)->says.c_str());
		WANT(t.yard(at)->says.ends_with("At this pace the easy part is gone by tomorrow."));
	}
}
/** What one hand brings in an hour, the way included: from a pit, from one that is dug out, and by free hands for a house that waits. */
static void pace()
{
	const int stone = D.good("tas");
	float by[3] = {}, hours[3] = {};
	for (uint32_t seed : { 1u, 2u, 3u, 5u }) for (int k = 0; k < 3; ++k)
	{
		Town t = begin(seed);
		days(t, .3);                                                       // the hearth stands, and everybody is awake
		if (k < 2) { const int at = pit(t, "tas", 40); WANT(t.ask(at, 4, 2).empty() && t.setKeep(at, 900).empty()); if (k == 1) for (int i : t.yard(at)->tiles) t.bare[(int(t.land.plants.size()) + i) * 8 + 7] = 1; }
		else for (int n = 0, r = 6; r < 24 && n < 5; ++r) for (int y = -r; y <= r && n < 5; ++y) for (int x = -r; x <= r && n < 5; ++x) if (std::max(std::abs(x), std::abs(y)) == r) n += t.place(D.building("ambar"), t.land.hearthX + x, t.land.hearthY + y, 0).empty();
		for (int m = 0; m < 1440; ++m)
		{
			std::vector<std::pair<int, float>> had;
			for (const Person& p : t.people) if (p.task.what == Do::Gather && p.task.good == stone) hours[k] += 1 / 60.f, had.push_back({ p.id, 0 });
			t.tick(1. / 1440); t.notices.clear();
			for (const auto& [id, n] : had) if (const Person* p = t.person(id); p && p->load.good == stone) by[k] += p->load.n;
		}
	}
	for (int k = 0; k < 3; ++k) by[k] /= std::max(.1f, hours[k]);
	std::printf("one hand digs in an hour, the way there included: %.2f loads in a pit, %.2f when it is dug out, %.2f without one\n", by[0], by[1], by[2]);
	WANT(by[0] > 2.5f * by[2] && by[1] > .1f && by[1] < .6f * by[0]);
}
/** A boulder gives its stone once, load by load, also over a season, and is gone with the last. */
static void boulder()
{
	const int stones = D.good("tas");
	int seen = 0;
	for (uint32_t seed = 1; seed <= 6; ++seed)
	{
		Town t = begin(seed);
		int k = -1, tile = -1;
		for (size_t i = 0; i < t.land.plants.size() && k < 0; ++i)
			if (const Plant& q = t.land.plants[i]; !q.gone && stone(q) && rockHolds(q) > 2)
				if (const int at = int(Land::at(int(q.x), int(q.y))); only(t, "", at) && yardsMay(t, YardKind::Dig, at).empty() && onFoot(t, at) && rockOn(t, at) == int(i)) k = int(i), tile = at;
		if (k < 0) continue;
		++seen;
		const float holds = rockHolds(t.land.plants[size_t(k)]);
		const Here h = hereAt(t, tile, k, -1);
		WANT(h.what == Here::Boulder && h.loads == holds && h.says.starts_with("It holds ") && std::count(h.may.begin(), h.may.end(), YardKind::Dig) == 1);
		WANT(left(findsAt(t, { tile }, YardKind::Dig), stones) == holds && findsAt(t, { tile }, YardKind::Dig).size() == 3);
		WANT(t.draw(YardKind::Dig, { tile }).empty());
		const int at = t.yards.back().id;
		float got = 0;
		for (int n = 0; n < 40 && !t.land.plants[size_t(k)].gone; ++n)
		{
			Person& p = t.people[0];
			const Task w = yardsTask(t, *t.yard(at), p);
			WANT(w.what == Do::Gather && w.good == stones && w.tile == tile);
			yardsDone(t, p, w); got += p.load.n; p.load = {};
			if (n == 0)
			{
				// Half done it stays half done: over the change of a season and in a save.
				t.day = 5 + 1 / 24.; yardsHour(t);
				WANT(std::fabs(rockLeft(t, k) - (holds - got)) < .01f);
				Town u;
				WANT(u.load(D, C, t.save()) && u.lost == 0 && std::fabs(rockLeft(u, k) - rockLeft(t, k)) < .01f && u.save() == t.save());
			}
		}
		WANT(std::fabs(got - holds) < .1f && rockOn(t, tile) < 0 && yardsTask(t, *t.yard(at), t.people[0]).what == Do::None);
		yardsHour(t);
		WANT(idleWood(t, *t.yard(at)) && t.yard(at)->says == "The boulder is gone, and only soil is left.");
		Town u;
		WANT(u.load(D, C, t.save()) && u.land.plants[size_t(k)].gone);
	}
	WANT(seen > 2);
}
/** Several things in one pit: what there is least of, or what was wished for. And whoever draws on soil hears why not. */
static void kinds()
{
	int mixed = 0;
	for (uint32_t seed = 1; seed <= 8; ++seed)
	{
		Town t = begin(seed);
		const int stones = D.good("tas"), clay = D.good("kil");
		std::vector<int> some, soil;
		for (int i = 0, a = 0, b = 0; i < int(t.yardOf.size()); ++i)
			if (yardsMay(t, YardKind::Dig, i).empty() && onFoot(t, i)) { if (only(t, "tas", i) ? a++ < 20 : only(t, "kil", i) && b++ < 20) some.push_back(i); }
			else if (yardsMay(t, YardKind::Dig, i) == "Only soil here, no stone or clay.") soil.push_back(i);
		WANT(!soil.empty() && t.draw(YardKind::Dig, { soil[0] }) == "Only soil here, no stone or clay.");
		WANT(t.draw(YardKind::Dig, some).empty());
		const Yard& y = t.yards.back();
		const std::vector<Find> all = findsOf(t, y);
		if (left(all, stones) < 5 || left(all, clay) < 5) continue;
		++mixed;
		const auto next = [&] { return yardsTask(t, t.yards.back(), t.people[0]).good; };
		t.store[size_t(stones)] = 20; t.store[size_t(clay)] = 3;
		WANT(next() == clay);
		WANT(t.setFirst(y.id, stones).empty() && next() == stones && t.setFirst(y.id, D.good("meyve")) == "Nobody digs that up.");
		t.store[size_t(stones)] = 31;
		WANT(next() == clay);                                              // enough of it: the wish has been granted
		WANT(t.setFirst(y.id, -1).empty() && t.setKeep(y.id, 0).empty() && next() == -1);
	}
	WANT(mixed > 2);
}
/** Four hundred people, eight pits of up to two hundred tiles and houses that wait: what a minute takes, with the pits and without. */
static void many()
{
	auto ms = [] { timespec s; clock_gettime(CLOCK_THREAD_CPUTIME_ID, &s); return double(s.tv_sec) * 1e3 + double(s.tv_nsec) / 1e6; };
	double mean[2] = {}, worst[2] = {};
	for (int with = 0; with < 2; ++with)
	{
		Town t = begin(3);
		while (t.people.size() < 400) { Person p = t.people[t.people.size() % 24]; p.id = t.nextId++; p.task = {}; t.people.push_back(p); }
		int pits = 0;
		if (with) for (int k = 0; k < 8; ++k) if (const int at = pit(t, k % 2 ? "kil" : "tas", 200); at >= 0) pits += t.ask(at, 25, 1).empty() && t.setKeep(at, 900).empty();
		for (int n = 0, r = 6; r < 40 && n < 12; ++r) for (int y = -r; y <= r && n < 12; ++y) for (int x = -r; x <= r && n < 12; ++x) if (std::max(std::abs(x), std::abs(y)) == r) n += t.place(D.building("ambar"), t.land.hearthX + x, t.land.hearthY + y, 0).empty();
		for (int m = 0; m < 1440; ++m) { const double a = ms(); t.tick(1. / 1440); const double n = ms() - a; mean[with] += n / 1440; worst[with] = std::max(worst[with], n); t.notices.clear(); }
		if (with) std::printf("400 people, %d pits: a minute takes %.2f ms, at worst %.1f; without pits %.2f and %.1f\n", pits, mean[1], worst[1], mean[0], worst[0]);
	}
#ifndef __SANITIZE_ADDRESS__
	WANT(mean[1] < 3);                                                     // measured .3; room for a slow machine
#endif
}
int main(int, char** a)
{
	D = readData(a[1]); C.read(D);
	ready(); lasting(); pace(); boulder(); kinds(); many();
	return Wrong ? 1 : 0;
}
#endif
