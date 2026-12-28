#ifdef NEFES_TESTS
#include "Test.h"
#include <cmath>
using namespace nefes;
/** The valley composed by hand: room to build, no place out of reach, nothing broken. All others: valleys.cpp. */
int main(int, char**)
{
	for (uint32_t seed : { 7u })
	{
		Land l;
		l.make(seed);
		constexpr int N = MapSize;
		std::vector<char> even(size_t(N) * N), room(even.size()), seen(even.size());
		int dry = 0, good = 0, reached = 0, folks[5] = {};
		for (float h : l.height) WANT(std::isfinite(h) && h > -20 && h < 60);
		for (int y = 0; y < N; ++y) for (int x = 0; x < N; ++x) { even[Land::at(x, y)] = !l.wet(x, y) && l.steep(x, y) < .8f; dry += !l.wet(x, y); }
		for (int y = 0; y + 5 <= N; ++y)
			for (int x = 0; x + 5 <= N; ++x)
			{
				bool all = true;
				for (int k = 0; k < 25; ++k) all = all && even[Land::at(x + k % 5, y + k / 5)];
				for (int k = 0; k < 25 && all; ++k) room[Land::at(x + k % 5, y + k / 5)] = 1;
			}
		std::vector<int> open{ int(Land::at(64, 70)) };
		seen[size_t(open[0])] = 1;
		while (!open.empty())
		{
			const int x = open.back() % N, y = open.back() / N;
			open.pop_back();
			for (int d = 0; d < 4; ++d)
			{
				const int a = x + (d == 0) - (d == 1), b = y + (d == 2) - (d == 3);
				if (Land::inside(a, b) && !seen[Land::at(a, b)] && !l.wet(a, b) && l.steep(a, b) < 1.2f) { seen[Land::at(a, b)] = 1; open.push_back(int(Land::at(a, b))); }
			}
		}
		for (size_t i = 0; i < room.size(); ++i) if (room[i]) { ++good; reached += seen[i]; ++folks[int(l.region[i])]; }
		std::printf("seed %u: %d dry, %.0f%% to build on, %.0f%% of it on foot, %zu plants\n", seed, dry, 100. * good / dry, 100. * reached / good, l.plants.size());
		WANT(good > dry * .58); WANT(reached > good * .9);
		for (int f = 0; f < 5; ++f) WANT(folks[f] > 900);
		for (int y = 60; y < 70; ++y) for (int x = 60; x < 70; ++x) WANT(even[Land::at(x, y)]);
		for (const Plant& p : l.plants) WANT(p.x > 0 && p.y > 0 && p.x < N && p.y < N);
	}
	return Wrong != 0;
}
#endif
