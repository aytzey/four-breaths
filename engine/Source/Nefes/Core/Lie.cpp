#if defined(NEFES_TESTS) && defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("O2")            // tests make hundreds of valleys, with every check on
#endif
#include "Lie.h"
#include "Land.h"
#include <algorithm>
#include <cmath>

/** Soil, ore, warmth and ways of a valley, and where a town can begin. */
namespace nefes
{
namespace
{
constexpr int N = MapSize, All = N * N;
float mix(float a, float b, float t) { return a + (b - a) * t; }
float smooth(float a, float b, float x) { x = std::clamp((x - a) / (b - a), 0.f, 1.f); return x * x * (3 - 2 * x); }
float far(float x, float y, float a, float b) { return std::sqrt((x - a) * (x - a) + (y - b) * (y - b)); }

/** Ways on foot from some tiles to all others: a step costs 5, one across the corner 7. */
struct Spread
{
	std::vector<uint16_t> cost;
	std::vector<int> order, ring[8];      // the tiles reached, the nearest first
	void go(const std::vector<uint8_t>& walk, const std::vector<int>& from, int most)
	{
		cost.assign(size_t(All), 0xFFFF); order.clear();
		for (std::vector<int>& r : ring) r.clear();
		for (int i : from) cost[size_t(i)] = 0, ring[0].push_back(i);
		for (int c = 0, idle = 0; c <= most * 5 && idle < 8; ++c)
		{
			std::vector<int>& now = ring[c % 8];
			idle = now.empty() ? idle + 1 : 0;
			for (size_t n = 0; n < now.size(); ++n)
			{
				const int i = now[n], x = i % N, y = i / N;
				if (cost[size_t(i)] != c) continue;
				order.push_back(i);
				for (int k = 0; k < 8; ++k)
				{
					static constexpr int Dx[] = { 1, -1, 0, 0, 1, 1, -1, -1 }, Dy[] = { 0, 0, 1, -1, 1, -1, 1, -1 };
					const int a = x + Dx[k], b = y + Dy[k], to = c + (k < 4 ? 5 : 7);
					if (!Land::inside(a, b) || !walk[Land::at(a, b)] || to >= cost[Land::at(a, b)] || (k > 3 && !walk[Land::at(a, y)] && !walk[Land::at(x, b)])) continue;
					cost[Land::at(a, b)] = uint16_t(to); ring[to % 8].push_back(int(Land::at(a, b)));
				}
			}
			now.clear();
		}
	}
	/** In tiles, 255 where there is no way. */
	std::vector<uint8_t> tiles() const { std::vector<uint8_t> d(cost.size()); for (size_t i = 0; i < d.size(); ++i) d[i] = uint8_t(std::min((cost[i] + 4) / 5, 255)); return d; }
};
std::vector<uint8_t> ways(const std::vector<uint8_t>& walk, const std::vector<int>& from) { Spread s; s.go(walk, from, 254); return s.tiles(); }
/** The mean of a square around each tile. */
std::vector<float> around(const std::vector<float>& v, int r)
{
	std::vector<double> sum(size_t(N + 1) * (N + 1), 0);
	auto s = [&](int x, int y) -> double& { return sum[size_t(y) * (N + 1) + size_t(x)]; };
	for (int y = 0; y < N; ++y) for (int x = 0; x < N; ++x) s(x + 1, y + 1) = double(v[Land::at(x, y)]) + s(x, y + 1) + s(x + 1, y) - s(x, y);
	std::vector<float> mean(v.size());
	for (int y = 0; y < N; ++y)
		for (int x = 0; x < N; ++x)
		{
			const int a = std::max(0, x - r), b = std::max(0, y - r), c = std::min(N, x + r + 1), d = std::min(N, y + r + 1);
			mean[Land::at(x, y)] = float((s(c, d) - s(a, d) - s(c, b) + s(a, b)) / ((c - a) * (d - b)));
		}
	return mean;
}
/** Beds of something in the ground: the `many` tiles where a noise is highest, out of those that will do. So every valley has them, and no two in the same place. */
std::vector<float> beds(const std::vector<uint8_t>& may, size_t many, float wide, uint32_t salt)
{
	std::vector<float> v(size_t(All), 0), all;
	for (int i = 0; i < All; ++i) if (may[size_t(i)]) v[size_t(i)] = 2 + noise(float(i % N) / wide, float(i / N) / wide, salt) + noise(float(i % N) / 2.6f, float(i / N) / 2.6f, salt + 1) * .3f, all.push_back(v[size_t(i)]);
	if (all.empty()) return v;
	many = std::min(many, all.size() - 1);
	std::nth_element(all.begin(), all.begin() + long(many), all.end(), std::greater<>());
	const float least = all[many], most = std::max(*std::max_element(all.begin(), all.end()), least + .01f);
	for (float& f : v) f = f > least ? .3f + .7f * (f - least) / (most - least) : 0;
	return v;
}
}
bool tree(const Plant& p)
{
	for (const char* w : { "kamelya", "karacam", "ladin", "hurma", "ginkgo", "ardic", "mese", "hus" }) if (p.mesh.find(w) != std::string::npos) return true;
	return false;
}

void shelter(const std::vector<float>& ground, const std::vector<float>& top, float from, std::vector<float>& lee)
{
	lee.assign(size_t(All), 0);
	const float r = from * 3.14159265f / 180, u = std::cos(r), v = std::sin(r);          // to where it comes from
	const bool flat = std::fabs(u) >= std::fabs(v);                                       // it runs along x: go column by column
	const float major = flat ? u : v, off = (flat ? v : u) / std::fabs(major), drop = 2 * std::sqrt(1 + off * off) / 9;          // a shadow comes down one metre in nine
	auto tile = [&](int along, int across) { return flat ? Land::at(along, across) : Land::at(across, along); };
	std::vector<float> line(size_t(N), -99.f), last;                                      // the edge of the shadow over the row before
	for (int k = 0; k < N; ++k)
	{
		const int a = major > 0 ? N - 1 - k : k;
		last = line;
		for (int c = 0; c < N; ++c)
		{
			const float at = std::clamp(float(c) + off, 0.f, float(N - 1) - .001f);
			const float edge = mix(last[size_t(at)], last[size_t(at) + 1], at - std::floor(at)) - drop;
			const size_t i = tile(a, c);
			lee[i] = std::clamp((edge - ground[i]) / 3, 0.f, 1.f);
			line[size_t(c)] = std::max(edge, top[i]);
		}
	}
}

void Land::survey()
{
	lie = Lie{};
	const std::vector<uint8_t> foot = onFoot();
	std::vector<float> h(pond.size()), low(pond.size());
	std::vector<uint8_t> dry(size_t(All), 0), slope(size_t(All), 0);                        // dry land; steep land one stands beneath or upon
	std::vector<int> drink, salt;
	const Point fire = mountain();
	for (int y = 0; y < N; ++y)
		for (int x = 0; x < N; ++x)
		{
			const size_t i = at(x, y);
			const float X = x + .5f, Y = y + .5f;
			h[i] = heightAt(X, Y); low[i] = std::max(h[i], -.5f); dry[i] = !wet(x, y);
			if (dry[i] || ground[i] == Ground::Lav || abyss(X, Y) > -.5f) continue;
			// The river is good to drink down to where the bay begins.
			(pond[i] || (river(X, Y) < 5 * plan.wide && drawn(Folk::Ortak, X, Y)[1] < plan.river.back()[1] - 5) ? drink : salt).push_back(int(i));
		}
	const std::vector<float> mean = around(low, 5);
	for (int y = 1; y < N - 1; ++y) for (int x = 1; x < N - 1; ++x) for (int k = 0; k < 9 && !slope[at(x, y)]; ++k) if (steep(x + k % 3 - 1, y + k / 3 - 1) > 1.35f) slope[at(x, y)] = 1;

	// The fire in the ground: around the mountain, at the hot pools, and where the drawing has a vent.
	for (const Pool& p : pools) if (p.folk == Folk::Kor) lie.vents.push_back({ p.x, p.y });
	for (const Point& p : plan.vents) if (const Point m = out(Folk::Kor, p[0], p[1]); inside(int(m[0]), int(m[1])) && foot[at(int(m[0]), int(m[1]))]) lie.vents.push_back(m);

	for (std::vector<float>* v : { &lie.depth, &lie.strength, &lie.warm, &lie.leak, &lie.wood, &lie.bare, &lie.hollow, &lie.fall, &lie.sand }) v->assign(size_t(All), 0);
	lie.down.assign(size_t(All), -1);
	// Trees, spread over three tiles.
	for (const Plant& p : plants)
		if (tree(p)) for (int b = int(p.y) - 3; b <= int(p.y) + 3; ++b) for (int a = int(p.x) - 3; a <= int(p.x) + 3; ++a) if (inside(a, b)) lie.wood[at(a, b)] += p.size * smooth(3.8f, .5f, far(a + .5f, b + .5f, p.x, p.y)) * .3f;
	for (float& w : lie.wood) w = std::min(w, 1.f);

	struct Soil { float depth, strength, leak; };
	static const Soil soils[] = { { .74f, .6f, .35f }, { .16f, .14f, .8f }, { .34f, .52f, .9f }, { .3f, .26f, .5f }, { .7f, .5f, .32f }, { .42f, .42f, .62f }, { .05f, .1f, .7f }, { 0, 0, 1 } };          // as in Ground
	std::vector<uint8_t> clay(size_t(All), 0), ore(size_t(All), 0), red(size_t(All), 0);
	for (int y = 0; y < N; ++y)
		for (int x = 0; x < N; ++x)
		{
			const size_t i = at(x, y);
			const float X = x + .5f, Y = y + .5f, s = steep(x, y);
			lie.hollow[i] = mean[i] - low[i];
			if (dry[i])
				for (int k = 0; k < 4; ++k)
					if (const int a = x + (k == 0) - (k == 1), b = y + (k == 2) - (k == 3); inside(a, b) && h[i] - h[at(a, b)] > lie.fall[i]) lie.fall[i] = h[i] - h[at(a, b)], lie.down[i] = int(at(a, b));
			for (const Point& v : lie.vents) lie.warm[i] = std::max(lie.warm[i], smooth(7.5f, 1.5f, far(X, Y, v[0], v[1])));
			lie.warm[i] = std::max(lie.warm[i], smooth(27, 14, far(X, Y, fire[0], fire[1])));

			// Soil gathers in hollows and beside the river, and never stayed on a slope.
			const Soil& of = soils[size_t(ground[i])];
			const float stream = river(X, Y), silt = smooth(15, 5, stream) * (region[i] == Folk::Akar ? .4f : 1);
			lie.depth[i] = dry[i] ? std::clamp((of.depth + noise(X / 11, Y / 11, seed + 211) * .2f + silt * .22f + std::clamp(lie.hollow[i] * .07f, -.12f, .15f)) * plan.soil[size_t(region[i])] * smooth(1.25f, .25f, s), 0.f, 1.f) : 0;
			lie.strength[i] = dry[i] ? std::clamp((of.strength + noise(X / 14, Y / 14, seed + 212) * .16f + silt * .2f + lie.warm[i] * .12f + lie.wood[i] * .06f) * std::sqrt(plan.soil[size_t(region[i])]), 0.f, 1.f) : 0;
			lie.leak[i] = of.leak;
			lie.bare[i] = dry[i] ? smooth(.35f, 1.1f, s) * (1 - lie.wood[i]) : 0;
			lie.sand[i] = ground[i] == Ground::Kum ? .5f + .5f * smooth(9, 4, stream) : 0;
			clay[i] = foot[i] && s < .7f && region[i] != Folk::Esin && ground[i] != Ground::Kum && ground[i] != Ground::Bazalt && (lie.hollow[i] > .1f || stream < 14);
			ore[i] = foot[i] && slope[i] && region[i] != Folk::Akar && region[i] != Folk::Ortak;
			red[i] = foot[i] && (region[i] == Folk::Kaya || region[i] == Folk::Kor) && s < 1;
		}
	// The kinds of ground lie in patches; the soil on them runs into each other.
	lie.depth = around(lie.depth, 1); lie.strength = around(lie.strength, 1); lie.leak = around(lie.leak, 1);
	lie.clay = beds(clay, 190, 7, mouldy(221)); lie.copper = beds(ore, 60, 9, mouldy(223)); lie.iron = beds(red, 110, 8, mouldy(225));
	for (int i = 0; i < All; ++i)
	{
		for (std::vector<float>* v : { &lie.depth, &lie.strength, &lie.leak }) (*v)[size_t(i)] = std::clamp((*v)[size_t(i)], 0.f, 1.f);
		lie.leak[size_t(i)] *= 1 - .8f * lie.clay[size_t(i)];
		if (!dry[size_t(i)]) lie.depth[size_t(i)] = lie.strength[size_t(i)] = 0;
	}

	std::vector<int> woods, warms;
	for (int i = 0; i < All; ++i) { if (foot[size_t(i)] && lie.wood[size_t(i)] > .55f) woods.push_back(i); if (foot[size_t(i)] && lie.warm[size_t(i)] > .4f) warms.push_back(i); }
	// Banks are often too steep to stand on: whoever is two tiles away and hardly higher reaches the water.
	auto bank = [&](const std::vector<int>& water)
	{
		std::vector<int> all;
		std::vector<uint8_t> is(size_t(All), 0);
		for (int w : water)
			for (int k = 0; k < 25; ++k)
				if (const int a = w % N + k % 5 - 2, b = w / N + k / 5 - 2; inside(a, b) && foot[at(a, b)] && !is[at(a, b)] && h[at(a, b)] - std::max(h[size_t(w)], 0.f) < 2.4f) is[at(a, b)] = 1, all.push_back(int(at(a, b)));
		return all;
	};
	lie.fresh.assign(size_t(All), 0);
	for (int w : drink) lie.fresh[size_t(w)] = 1;
	// The river, from the bay upwards: every tile knows the next one on its way down.
	lie.stream.assign(size_t(All), -1);
	std::vector<uint8_t> runs(size_t(All), 0);
	for (int w : drink) runs[size_t(w)] = !pond[size_t(w)];
	for (int y = 0; y < N; ++y) for (int x = 0; x < N; ++x) if (dry[at(x, y)] && river(x + .5f, y + .5f) < 2.5f) runs[at(x, y)] = 1;      // through the gravel of the fords, too
	std::vector<int> up = salt;
	for (size_t n = 0; n < up.size(); ++n)
		for (int k = 0; k < 4; ++k)
			if (const int a = up[n] % N + (k == 0) - (k == 1), c = up[n] / N + (k == 2) - (k == 3); inside(a, c) && runs[at(a, c)]) runs[at(a, c)] = 0, lie.stream[at(a, c)] = up[n], up.push_back(int(at(a, c)));
	lie.toWater = ways(foot, bank(drink)); lie.toShore = ways(foot, bank(salt));
	for (std::vector<uint8_t>* v : { &lie.toWater, &lie.toShore }) for (uint8_t& d : *v) d = uint8_t(std::min(d + 2, 255));
	lie.toWood = ways(foot, woods); lie.toWarm = ways(foot, warms);
	settle(foot, h);
}
/** Three places for each folk to begin in, in its own land: one for the field, one for wood and shelter, one for its own element. */
void Land::settle(const std::vector<uint8_t>& foot, const std::vector<float>& h)
{
	landings.clear();
	std::vector<float> top = h, lee;
	for (int i = 0; i < All; ++i) top[size_t(i)] += lie.wood[size_t(i)] * 5;
	shelter(h, top, plan.year.from, lee);
	const std::vector<uint8_t> middle = ways(foot, { int(at(hearthX + 2, hearthY + 2)) });
	std::vector<uint16_t> trees(size_t(All), 0);
	for (const Plant& p : plants) if (tree(p)) ++trees[at(int(p.x), int(p.y))];

	Spread reach;
	/** What is true about a place. */
	auto look = [&](int x, int y, Folk f)
	{
		Landing l;
		const size_t i = at(x, y);
		l.folk = f; l.x = x + .5f; l.y = y + .5f; l.height = h[i];
		l.water = lie.toWater[i]; l.shore = lie.toShore[i]; l.wood = lie.toWood[i]; l.warm = lie.toWarm[i]; l.middle = middle[i];
		reach.go(foot, { int(i) }, 20);
		std::vector<int>& near = reach.order;
		std::vector<float> best;
		for (int o : near)
		{
			if (lie.tillable(size_t(o)) && steep(o % N, o / N) < .7f) best.push_back(lie.strength[size_t(o)]);
			l.trees += trees[size_t(o)];
		}
		l.soil = int(best.size());
		std::sort(best.begin(), best.end(), std::greater<>());
		if (best.size() > 60) best.resize(60);
		for (float s : best) l.strength += s / float(best.size());
		// Level ground for eight buildings of four by four tiles, and for others of three by three, with a lane between them.
		std::vector<uint8_t> full(size_t(All), 0);
		std::sort(near.begin(), near.end());
		for (size_t n = 0, wide = 5; wide > 3; ++n)
		{
			if (n == near.size() || (wide == 5 && l.room == 8)) { n = size_t(-1); --wide; continue; }
			const int a = near[n] % N, b = near[n] / N, s = int(wide);
			float lowest = 99, highest = -99;
			bool stands = a + s <= N && b + s <= N;
			for (int k = 0; k < s * s && stands; ++k) { const size_t o = at(a + k % s, b + k / s); stands = foot[o] && !full[o]; lowest = std::min(lowest, h[o]); highest = std::max(highest, h[o]); }
			if (!stands || highest - lowest > 1.6f) continue;
			for (int k = 0; k < s * s; ++k) full[at(a + k % s, b + k / s)] = 1;
			++l.room;
		}
		for (int k = 0; k < 49; ++k) l.lee += lee[at(x + k % 7 - 3, y + k / 7 - 3)] / 49;
		return l;
	};
	/** Another way out into the valley, that has nothing to do with the first one. */
	auto twice = [&](int x, int y)
	{
		std::vector<uint8_t> walk = foot;
		std::vector<int> from(size_t(All), -1), open;
		for (int way = 0; way < 2; ++way)
		{
			open.assign(1, int(at(x, y))); std::fill(from.begin(), from.end(), -1); from[at(x, y)] = int(at(x, y));
			int end = -1;
			for (size_t n = 0; n < open.size() && end < 0; ++n)
			{
				const int a = open[n] % N, b = open[n] / N;
				if (far(float(a), float(b), float(x), float(y)) > 34) end = open[n];
				for (int k = 0; k < 4; ++k) if (const int c = a + (k == 0) - (k == 1), d = b + (k == 2) - (k == 3); inside(c, d) && walk[at(c, d)] && from[at(c, d)] < 0) from[at(c, d)] = open[n], open.push_back(int(at(c, d)));
			}
			if (end < 0) return false;
			for (int i = end; i != int(at(x, y)); i = from[size_t(i)])
				if (far(float(i % N), float(i / N), float(x), float(y)) > 7)
					for (int k = 0; k < 49; ++k) if (const int a = i % N + k % 7 - 3, b = i / N + k / 7 - 3; inside(a, b)) walk[at(a, b)] = 0;
		}
		return true;
	};
	auto nearest = [&](const std::vector<float>& bed, const Landing& l) { float d = 255; for (int i = 0; i < All; ++i) if (bed[size_t(i)] > 0) d = std::min(d, far(i % N + .5f, i / N + .5f, l.x, l.y)); return int(d); };
	constexpr float Beach = 15;               // the Tidefolk carry nets and boats: so far on foot from salt water at most.
	for (Folk f : { Folk::Kor, Folk::Akar, Folk::Kaya, Folk::Esin })
	{
		std::vector<Landing> may;
		const size_t before = landings.size();
		auto good = [&](const Landing& l, int kind)
		{
			const float soil = std::min(l.soil, 260) / 260.f * l.strength * 2.4f, wood = smooth(25, 2, float(l.wood)) * .5f + std::min(l.trees, 60) / 60.f * .6f, water = smooth(12, 3, float(l.water)) * .4f, room = std::min(l.room, 40) / 40.f * .3f;
			const float own = f == Folk::Kor ? smooth(26, 4, float(l.warm)) : f == Folk::Akar ? smooth(24, 3, float(l.shore)) : f == Folk::Kaya ? smooth(4, 14, l.height) * .5f + l.lee * .5f : smooth(5, 16, l.height);
			return soil * (kind == 0 ? 2.f : .7f) + (wood + l.lee * .5f) * (kind == 1 ? 1.8f : .6f) + own * (kind == 2 ? 2.2f : .5f) + water + room;
		};
		// Every fourth tile is looked at, more of them only where that was not enough, then the meadow too, and at the very last every tile.
		for (int go = 0; go < 6 && landings.size() < before + 3; ++go)
		{
			landings.resize(before);
			const int step = go < 5 ? 4 : 1;
			for (int y = 6 + go / 2 % 2 * 2; y < N - 6; y += step)
				for (int x = 6 + go % 2 * 2; x < N - 6; x += step)
				{
					const size_t i = at(x, y);
					if ((region[i] != f && (go < 4 || region[i] != Folk::Ortak)) || !foot[i] || lie.toWater[i] > 11 || lie.toWood[i] > 25 || (f == Folk::Akar && lie.toShore[i] > Beach) || glacier(x + .5f, y + .5f) > -4) continue;
					float lowest = 99, highest = -99;
					bool level = true;
					for (int k = 0; k < 25 && level; ++k) { const size_t o = at(x + k % 5 - 2, y + k / 5 - 2); level = foot[o] && !pond[o]; lowest = std::min(lowest, h[o]); highest = std::max(highest, h[o]); }
					if (!level || highest - lowest > 1.3f || lowest < .5f) continue;
					if (const Landing l = look(x, y, f); l.soil >= 60 && l.room >= 20) may.push_back(l);
				}
			for (int kind = 0; kind < 3; ++kind)
			{
				// As far from each other as the land allows.
				const Landing* best = nullptr;
				std::vector<const Landing*> order;
				for (const Landing& l : may) order.push_back(&l);
				std::sort(order.begin(), order.end(), [&](const Landing* a, const Landing* b) { const float x = good(*a, kind), y = good(*b, kind); return x != y ? x > y : a < b; });
				for (float apart = 26; apart > 9 && !best; apart -= 4)
					for (const Landing* l : order)
						if (std::none_of(landings.begin(), landings.end(), [&](const Landing& o) { return o.folk == f && far(o.x, o.y, l->x, l->y) < apart; }) && twice(int(l->x), int(l->y))) { best = l; break; }
				if (!best) break;
				landings.push_back(*best);
				Landing& l = landings.back();
				l.clay = nearest(lie.clay, l); l.copper = nearest(lie.copper, l); l.iron = nearest(lie.iron, l);
			}
		}
	}
}
}
