#ifdef NEFES_TESTS
#include "Test.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <ctime>
#include <mutex>
#include <thread>
using namespace nefes;
// valleys data [first] [last]   Every seed is another valley, and each of them can be lived in. Seeds run side by side.
constexpr int N = MapSize;
static double busy() { timespec t; clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t); return double(t.tv_sec) * 1e3 + double(t.tv_nsec) * 1e-6; }
static float far(float x, float y, float a, float b) { return std::hypot(x - a, y - b); }
/** All tiles one gets to from some, through those that are `open`. */
template <class F> static std::vector<uint8_t> flood(const std::vector<int>& from, F&& open)
{
	std::vector<uint8_t> seen(size_t(N) * N, 0);
	std::vector<int> todo;
	for (int i : from) if (!seen[size_t(i)]) seen[size_t(i)] = 1, todo.push_back(i);
	while (!todo.empty())
	{
		const int x = todo.back() % N, y = todo.back() / N;
		todo.pop_back();
		for (int d = 0; d < 4; ++d)
			if (const int a = x + (d == 0) - (d == 1), b = y + (d == 2) - (d == 3); Land::inside(a, b) && !seen[Land::at(a, b)] && open(a, b)) seen[Land::at(a, b)] = 1, todo.push_back(int(Land::at(a, b)));
	}
	return seen;
}
/** What one sees of it at first glance: 32 x 32 patches, each a folk's land, water or cloud. */
static std::vector<char> glance(const Land& l)
{
	std::vector<char> all;
	for (int y = 2; y < N; y += 4) for (int x = 2; x < N; x += 4) all.push_back(l.abyss(x + .5f, y + .5f) > 0 ? 'c' : l.wet(x, y) ? 'w' : char('0' + int(l.region[Land::at(x, y)])));
	return all;
}
static std::string look(const Land& l)
{
	std::string no;
	auto want = [&](bool is, const std::string& what) { if (!is) no += (no.empty() ? "" : "; ") + what; };
	for (float h : l.height) if (!(std::isfinite(h) && h > -20 && h < 70)) { want(false, "a height of " + std::to_string(h)); break; }
	auto walks = [&](int x, int y) { return !l.wet(x, y) && l.steep(x, y) < 1.2f; };
	const std::vector<uint8_t> foot = flood({ int(Land::at(64, 70)) }, walks);

	// Every land is reached on foot from the middle, and so from every other.
	int room[5] = {};
	for (int i = 0; i < N * N; ++i) if (foot[size_t(i)] && l.steep(i % N, i / N) < .8f) ++room[int(l.region[size_t(i)])];
	static const char* const Names[] = { "Kor", "Akar", "Kaya", "Esin", "the middle" };
	for (int f = 0; f < 5; ++f) want(room[f] > (f == int(Folk::Akar) || f == int(Folk::Ortak) ? 350 : 1000), std::string("only ") + std::to_string(room[f]) + " tiles on foot in the land of " + Names[f]);

	// Water to drink is water, neither lava nor cloud, and there is some wherever the way to it ends.
	int drunk = 0;
	for (int i = 0; i < N * N; ++i) if (l.fresh(i % N, i / N)) { ++drunk; if (!l.wet(i % N, i / N) || l.ground[size_t(i)] == Ground::Lav || l.abyss(i % N + .5f, i / N + .5f) > 0) { want(false, "something else than water to drink"); break; } }
	want(drunk > 150 && !l.fresh(-1, 0), "hardly any water to drink");

	for (int y = 60; y < 70; ++y) for (int x = 60; x < 70; ++x) if (l.wet(x, y) || l.steep(x, y) > .8f) { want(false, "the middle is not level"); y = x = N; }

	// No pocket of land is shut in. Tables of rock, pillars, ice and the fire mountain itself are not meant to be climbed; islands are islands.
	auto apart = [&](int x, int y)
	{
		const float X = x + .5f, Y = y + .5f;
		const Point q = l.plan.of[size_t(Folk::Kaya)].at(X, Y), e = l.plan.of[size_t(Folk::Esin)].at(X, Y), m = l.mountain(), s = l.plan.of[size_t(Folk::Akar)].at(X, Y);
		return l.glacier(X, Y) > -2 || far(X, Y, m[0], m[1]) < 30 || std::any_of(l.plan.isles.begin(), l.plan.isles.end(), [&](const Round& r) { return far(s[0], s[1], r.x, r.y) < r.r + 2; }) || std::any_of(l.plan.mesas.begin(), l.plan.mesas.end(), [&](const Round& r) { return far(q[0], q[1], r.x, r.y) < r.r + 1.5f; }) || std::any_of(l.plan.pillars.begin(), l.plan.pillars.end(), [&](const Round& r) { return far(e[0], e[1], r.x, r.y) < r.r + 3; });
	};
	if (!l.plan.hand)
	{
		std::vector<int> from; for (int i = 0; i < N * N; ++i) if (foot[size_t(i)]) from.push_back(i);
		const std::vector<uint8_t> dry = flood(from, [&](int x, int y) { return !l.wet(x, y) && !apart(x, y); });
		std::vector<uint8_t> done = foot;
		for (int i = 0; i < N * N; ++i)
			if (dry[size_t(i)] && !done[size_t(i)] && walks(i % N, i / N))
			{
				const std::vector<uint8_t> part = flood({ i }, [&](int x, int y) { return walks(x, y) && !apart(x, y); });
				const long much = std::count(part.begin(), part.end(), 1);
				for (size_t k = 0; k < part.size(); ++k) done[k] |= part[k];
				want(much < 60, std::to_string(much) + " tiles shut in at " + std::to_string(i % N) + " " + std::to_string(i / N));
			}
	}

	// The river runs all the way, but for its fords, and ends in the open sea.
	std::vector<int> end;
	for (const Point& p : l.plan.river)
	{
		if (p[1] < 1) continue;
		const Point m = l.out(Folk::Ortak, p[0], p[1]);
		const bool ford = std::any_of(l.plan.fords.begin(), l.plan.fords.end(), [&](const auto& f) { return far(p[0], p[1], (f[0][0] + f[1][0]) / 2, (f[0][1] + f[1][1]) / 2) < 8; });
		want(ford || l.heightAt(m[0], m[1]) < 0, "the river is dry at " + std::to_string(int(m[0])) + " " + std::to_string(int(m[1])));
		end = { int(Land::at(std::clamp(int(m[0]), 0, N - 1), std::clamp(int(m[1]), 0, N - 1))) };
	}
	const std::vector<uint8_t> sea = flood(end, [&](int x, int y) { return l.wet(x, y) && !l.pond[Land::at(x, y)] && l.abyss(x + .5f, y + .5f) < 0; });
	int rim = 0;
	for (int i = 0; i < N * N; ++i) if (sea[size_t(i)] && l.plan.of[size_t(Folk::Ortak)].at(i % N + .5f, i / N + .5f)[1] > N - 1) ++rim;
	want(rim > 15, "the river does not end in the sea");

	// The water of a pool lies in the ground and not over a step.
	want(l.pools.size() >= 4, "hardly a pool");
	for (const Pool& p : l.pools)
		for (int k = 0; k < 16; ++k)
		{
			const float a = float(k) * .3927f, x = p.x + std::cos(a) * (p.r + 1), y = p.y + std::sin(a) * (p.r + 1), h = l.natural(x, y);
			if (h < p.z - .02f || h > p.z + 1) { want(false, "a pool over a step at " + std::to_string(int(p.x)) + " " + std::to_string(int(p.y))); break; }
		}
	for (const Plant& p : l.plants) if (!(p.x > 0 && p.y > 0 && p.x < N && p.y < N)) { want(false, "a plant outside"); break; }

	// Three places for each folk to begin in, and what is said about them is true: counted here in another way than Land does.
	auto tiles = [&](auto&& is) { std::vector<int> all; for (int i = 0; i < N * N; ++i) if (is(i % N, i / N, size_t(i))) all.push_back(i); return all; };
	auto near = [&](const std::vector<int>& all, float x, float y) { float d = 999; for (int i : all) d = std::min(d, far(i % N + .5f, i / N + .5f, x, y)); return d; };
	const std::vector<int> drink = tiles([&](int x, int y, size_t i) { return (l.pond[i] && l.ground[i] != Ground::Lav) || (l.wet(x, y) && l.river(x + .5f, y + .5f) < 7 && l.abyss(x + .5f, y + .5f) < 0); });
	std::vector<int> woods;
	for (const Plant& p : l.plants) if (int(p.mesh.find("doga_")) == 0 && !stone(p) && (p.mesh.find("mese") != std::string::npos || p.mesh.find("hus") != std::string::npos || p.mesh.find("kamelya") != std::string::npos || p.mesh.find("karacam") != std::string::npos || p.mesh.find("ladin") != std::string::npos || p.mesh.find("hurma") != std::string::npos || p.mesh.find("ginkgo") != std::string::npos || p.mesh.find("ardic") != std::string::npos)) woods.push_back(int(Land::at(int(p.x), int(p.y))));
	want(l.landings.size() == 12, std::to_string(l.landings.size()) + " landing places");
	for (size_t k = 0; k < l.landings.size(); ++k)
	{
		const Landing& p = l.landings[k];
		const std::string at = " at " + std::to_string(int(p.x)) + " " + std::to_string(int(p.y));
		const int x = int(p.x), y = int(p.y);
		want(int(p.folk) == int(k / 3) && (l.region[Land::at(x, y)] == p.folk || (k % 3 == 2 && l.region[Land::at(x, y)] == Folk::Ortak)) && foot[Land::at(x, y)], "a landing in the wrong land" + at);
		want(near(drink, p.x, p.y) <= 12 && p.water <= 12, "no water" + at);
		want(std::count_if(woods.begin(), woods.end(), [&](int i) { return far(i % N + .5f, i / N + .5f, p.x, p.y) < 25; }) >= 12 && p.wood <= 25, "no wood" + at);
		want(p.folk != Folk::Akar || p.shore <= 15, "Tidefolk far from the sea" + at);
		want(tiles([&](int a, int b, size_t i) { return far(a + .5f, b + .5f, p.x, p.y) < 20 && foot[i] && l.steep(a, b) < .7f && l.lie.depth[i] > .4f && l.lie.strength[i] > .3f; }).size() >= 60, "nothing to till" + at);
		want(p.room >= 20 && p.soil >= 60, "no room" + at);
		for (size_t o = k / 3 * 3; o < k; ++o) want(far(l.landings[o].x, l.landings[o].y, p.x, p.y) >= 10, "two landings side by side" + at);
	}
	for (size_t i = 0; i < l.lie.depth.size(); ++i)
		for (float v : { l.lie.depth[i], l.lie.strength[i], l.lie.warm[i], l.lie.leak[i], l.lie.clay[i], l.lie.copper[i], l.lie.iron[i], l.lie.sand[i], l.lie.wood[i], l.lie.bare[i] }) if (!(v >= 0 && v <= 1)) { want(false, "a number of the ground is out of bounds"); i = l.lie.depth.size() - 1; break; }
	for (const std::vector<float>* v : { &l.lie.clay, &l.lie.copper, &l.lie.iron, &l.lie.sand, &l.lie.warm }) want(*std::max_element(v->begin(), v->end()) > .5f, "something is missing in the ground");
	// Water runs down until it reaches water, a pit or the edge: never in a ring.
	for (int i = 0; i < N * N; ++i) if (const int d = l.lie.down[size_t(i)]; d >= 0 && l.heightAt(d % N + .5f, d / N + .5f) >= l.heightAt(i % N + .5f, i / N + .5f)) { want(false, "water runs up"); break; }
	const Climate& c = l.plan.year;
	want(c.from >= 0 && c.from <= 360 && c.steady > 0 && c.steady < 1 && c.wind > 0 && c.wind < 1, "no weather");
	return no;
}
int main(int argc, char** a)
{
	WANT(seedOf("7") == 7); WANT(seedOf(" 0042\n") == 42); WANT(seedOf("Willow") == seedOf("  wILLOW ")); WANT(seedOf("willow") != seedOf("willows")); WANT(seedOf("willow") == 0xbddea4a3u); WANT(seedOf("") == seedOf("  "));

	const uint32_t first = argc > 2 ? uint32_t(std::atoi(a[2])) : 1, last = argc > 3 ? uint32_t(std::atoi(a[3])) : 210;
	std::atomic<uint32_t> next{ first };
	std::mutex one;
	std::vector<double> took;
	std::vector<std::vector<char>> seen(20);
	std::vector<uint32_t> ember(60, 0);
	std::vector<std::thread> all;
	for (unsigned t = 0; t < std::clamp(std::thread::hardware_concurrency(), 2u, 10u); ++t)
		all.emplace_back([&]
		{
			for (uint32_t s; (s = next++) <= last;)
			{
				Land l;
				const double from = busy();
				l.make(s);
				const double ms = busy() - from;
				const std::string no = look(l);
				std::vector<char> g; if (s - first < 20) g = glance(l);
				std::lock_guard hold(one);
				if (s >= 1 && s <= ember.size()) for (const Landing& p : l.landings) if (p.folk == Folk::Kor) ember[s - 1] = ember[s - 1] * 16777619u + uint32_t(p.x) * MapSize + uint32_t(p.y);
				took.push_back(ms);
				if (!g.empty()) seen[s - first] = std::move(g);
				if (!no.empty()) std::printf("seed %u: %s\n", s, no.c_str()), ++Wrong;
			}
		});
	for (std::thread& t : all) t.join();

	// Where the Ember people land in the first sixty valleys. Whoever has begun a game there finds the same place again: this number changes only on purpose.
	uint32_t places = 0;
	for (uint32_t e : ember) places = (places ^ e) * 16777619u;
	if (first == 1 && last >= ember.size() && places != 2256620716u) std::printf("the Ember people land elsewhere: %u\n", places), ++Wrong;

	// Two valleys are told apart at first glance.
	double least = 1;
	for (size_t i = 0; i < seen.size(); ++i)
		for (size_t k = 0; k < i; ++k)
		{
			if (seen[i].empty() || seen[k].empty()) continue;
			int other = 0;
			for (size_t c = 0; c < seen[i].size(); ++c) other += seen[i][c] != seen[k][c];
			least = std::min(least, double(other) / double(seen[i].size()));
		}
	WANT(least > .15);
	// The same seed is the same valley, whatever was there before.
	Land x, y; x.make(3); x.make(12); y.make(12);
	WANT(x.lie.depth == y.lie.depth); WANT(x.lie.iron == y.lie.iron); WANT(x.landings.size() == y.landings.size() && x.landings[5].x == y.landings[5].x && x.landings[11].soil == y.landings[11].soil); WANT(x.plan.year.from == y.plan.year.from);
	const Chart chart = x.chart();
	WANT(chart.height.size() == size_t(Chart::Size) * Chart::Size); for (int kind = 0; kind <= Chart::Lava; ++kind) WANT(std::count(chart.water.begin(), chart.water.end(), Chart::Kind(kind)) > 20);
	// The lee of one hill: behind it, not before it, and no further than its shadow.
	std::vector<float> flat(size_t(N) * N, 0), hill = flat, lee;
	for (int b = 50; b < 80; ++b) hill[Land::at(64, b)] = 6;
	shelter(flat, hill, 180, lee); WANT(lee[Land::at(67, 65)] > .9f && lee[Land::at(61, 65)] == 0 && lee[Land::at(100, 65)] == 0);
	shelter(flat, hill, 0, lee); WANT(lee[Land::at(61, 65)] > .9f && lee[Land::at(67, 65)] == 0);
	WANT(x.height == y.height); WANT(x.region == y.region); WANT(x.ground == y.ground); WANT(x.plants.size() == y.plants.size()); WANT(x.streams.size() == y.streams.size());

	std::sort(took.begin(), took.end());
	std::printf("%zu valleys: the two most alike of twenty differ in %.0f%% of what one sees; one is made in %.0f ms of the processor, the slowest in %.0f (this build is some 20 times slower than the game)\n", took.size(), least * 100, took[took.size() / 2], took.back());
	return Wrong != 0;
}
#endif
