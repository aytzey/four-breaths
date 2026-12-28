#include "Walk.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace nefes
{
void Walk::look(const Land& land, const std::vector<uint8_t>& path, const std::vector<int>& taken, int x0, int y0, int x1, int y1)
{
	cost.resize(size_t(MapSize) * MapSize, 1);
	++version;
	for (int y = std::max(y0, 0); y <= std::min(y1, MapSize - 1); ++y)
		for (int x = std::max(x0, 0); x <= std::min(x1, MapSize - 1); ++x)
		{
			const size_t i = Land::at(x, y);
			const int hx = x - land.hearthX, hy = y - land.hearthY;
			if (taken[i] >= 0 && hx >= 0 && hy >= 0 && hx < 5 && hy < 5) cost[i] = !(hx % 4) != !(hy % 4) ? 2.5f : 60;       // the stones around the fire are for everybody, but not the shrines at the corners
			else if (taken[i] >= 0) cost[i] = 60;
			else if (path[i]) cost[i] = 1 + std::max(0.f, land.steep(x, y) - 1) * .5f;
			else if (land.wet(x, y)) cost[i] = Wade;
			else if (land.ground[i] == Ground::Lav) cost[i] = 40;
			else { const float s = land.steep(x, y); cost[i] = std::min(1.8f + s * (s < 1 ? .6f : 5.f), Blocked - 1); }
		}
}
/** Whether one may go from a to b over nothing worse than `most`, with a shoulder's width on both sides. */
bool Walk::straight(Spot a, Spot b, float most) const
{
	const float dx = b.x - a.x, dy = b.y - a.y, d = std::hypot(dx, dy) + .001f;
	const int n = int(d * 3) + 1;
	for (int i = 0; i <= n; ++i)
		for (float side : { -.32f, .32f })
		{
			const float x = a.x + dx * i / n - dy / d * side, y = a.y + dy * i / n + dx / d * side;
			if (!Land::inside(int(x), int(y)) || cost[Land::at(int(x), int(y))] > most) return false;
		}
	return true;
}
static int tileOf(Spot s) { return int(Land::at(std::clamp(int(s.x), 0, MapSize - 1), std::clamp(int(s.y), 0, MapSize - 1))); }
std::vector<Spot> Walk::find(Spot from, Spot to, Spot aside)
{
	const int start = tileOf(from), goal = tileOf(to);
	std::vector<int> tiles;
	if (start == goal) return { to };
	search(start, goal, tiles);
	return smooth(from, to, aside, tiles);
}
/** The tiles between start and goal, without both. */
bool Walk::search(int start, int goal, std::vector<int>& between)
{
	far.resize(cost.size()); before.resize(cost.size()); seen.resize(cost.size());
	round += 2;                        // seen == round: reached; round + 1: done
	using Open = std::pair<float, int>;
	std::vector<Open> open;
	auto less = [](const Open& a, const Open& b) { return a.first > b.first || (a.first == b.first && a.second > b.second); };
	// A little more than the cheapest tile: the search looks at far fewer tiles and the way is hardly worse.
	auto rest = [&](int i) { const float dx = std::fabs(float(i % MapSize - goal % MapSize)), dy = std::fabs(float(i / MapSize - goal / MapSize)); return 1.6f * (std::max(dx, dy) + .4142f * std::min(dx, dy)); };
	far[size_t(start)] = 0; seen[size_t(start)] = round; before[size_t(start)] = -1;
	open.push_back({ rest(start), start });
	while (!open.empty())
	{
		std::pop_heap(open.begin(), open.end(), less);
		const int i = open.back().second;
		open.pop_back();
		if (seen[size_t(i)] == round + 1) continue;
		seen[size_t(i)] = round + 1;
		--left;
		if (i == goal) break;
		const int x = i % MapSize, y = i / MapSize;
		for (int dy = -1; dy <= 1; ++dy)
			for (int dx = -1; dx <= 1; ++dx)
			{
				if ((!dx && !dy) || !Land::inside(x + dx, y + dy)) continue;
				const size_t k = Land::at(x + dx, y + dy);
				if (seen[k] == round + 1) continue;
				float c = (cost[size_t(i)] + cost[k]) / 2;
				if (dx && dy) c = std::max({ c, cost[Land::at(x + dx, y)] >= Blocked ? Blocked : 0, cost[Land::at(x, y + dy)] >= Blocked ? Blocked : 0 }) * 1.4142f;      // not through the corner of a house
				if (cost[k] > Wade && int(k) != goal) c += Shut;
				const float f = far[size_t(i)] + c;
				if (seen[k] == round && far[k] <= f) continue;
				seen[k] = round; far[k] = f; before[k] = i;
				open.push_back({ f + rest(int(k)), int(k) });
				std::push_heap(open.begin(), open.end(), less);
			}
	}
	const size_t first = between.size();
	for (int i = before[size_t(goal)]; i >= 0 && i != start; i = before[size_t(i)]) between.push_back(i);
	std::reverse(between.begin() + long(first), between.end());
	return seen[size_t(goal)] == round + 1;
}
std::vector<Spot> Walk::smooth(Spot from, Spot to, Spot aside, const std::vector<int>& steps) const
{
	std::vector<Spot> way;
	std::vector<Spot> tiles;
	std::vector<float> costs;
	for (int i : steps) tiles.push_back({ i % MapSize + .5f + aside.x, i / MapSize + .5f + aside.y }), costs.push_back(cost[size_t(i)]);
	// Stairs of single tiles become straight lines where the ground is no worse than on the way itself.
	std::vector<Spot> line{ from };
	for (size_t i = 0; i < tiles.size();)
	{
		size_t k = i;
		float most = costs[i], least = costs[i];
		for (size_t q = i + 1; q < tiles.size() && q < i + 12; ++q)
		{
			most = std::max(most, costs[q]); least = std::min(least, costs[q]);
			if (most > least + .5f || most >= Blocked) break;
			if (straight(line.back(), tiles[q], most + .05f)) k = q;
		}
		line.push_back(tiles[k]);
		i = k + 1;
	}
	line.push_back(to);
	// Corners become small curves.
	for (size_t i = 1; i + 1 < line.size(); ++i)
	{
		const Spot a = line[i - 1], b = line[i], c = line[i + 1];
		const float in = std::hypot(b.x - a.x, b.y - a.y), out = std::hypot(c.x - b.x, c.y - b.y);
		if (in < .05f || out < .05f) continue;
		const float p = std::min(.6f, in / 2) / in, q = std::min(.6f, out / 2) / out;
		const Spot u{ b.x + (a.x - b.x) * p, b.y + (a.y - b.y) * p }, v{ b.x + (c.x - b.x) * q, b.y + (c.y - b.y) * q };
		const bool turns = std::fabs((b.x - a.x) * (c.y - b.y) - (b.y - a.y) * (c.x - b.x)) > .1f * in * out || (b.x - a.x) * (c.x - b.x) + (b.y - a.y) * (c.y - b.y) < 0;
		if (!turns) { way.push_back(b); continue; }
		for (float t : { 0.f, .25f, .5f, .75f, 1.f }) { const float s = 1 - t; way.push_back({ s * s * u.x + 2 * s * t * b.x + t * t * v.x, s * s * u.y + 2 * s * t * b.y + t * t * v.y }); }
	}
	way.push_back(to);
	return way;
}
Spot Walk::ground(Spot s) const
{
	auto good = [&](Spot q) { return open(int(std::floor(q.x)), int(std::floor(q.y))) && !shut(q); };
	if (good(s)) return s;
	for (int r = 1; r < 12; ++r)
	{
		Spot best = s;
		float near = 1e9f;
		for (int y = -r; y <= r; ++y) for (int x = -r; x <= r; ++x)
			if (const Spot q{ std::floor(s.x) + float(x) + .5f, std::floor(s.y) + float(y) + .5f }; good(q))
				if (const float d = std::hypot(q.x - s.x, q.y - s.y); d < near) near = d, best = q;
		if (near < 1e9f) return best;
	}
	return s;
}
int Walk::piece(Spot s) const
{
	if (piecesOf != version)
	{
		piecesOf = version;
		pieces.assign(cost.size(), 0);
		sizes.assign(1, 0);
		std::vector<int> todo;
		uint16_t n = 0;
		for (int i = 0; i < int(cost.size()); ++i)
		{
			if (pieces[size_t(i)] || cost[size_t(i)] >= Blocked) continue;
			pieces[size_t(i)] = ++n;
			sizes.push_back(1);
			todo.push_back(i);
			while (!todo.empty())
			{
				const int x = todo.back() % MapSize, y = todo.back() / MapSize;
				todo.pop_back();
				for (const auto& [dx, dy] : { std::pair(1, 0), { -1, 0 }, { 0, 1 }, { 0, -1 } })      // round a corner one always gets over the two sides, or not at all
					if (open(x + dx, y + dy) && !pieces[Land::at(x + dx, y + dy)]) pieces[Land::at(x + dx, y + dy)] = n, ++sizes.back(), todo.push_back(int(Land::at(x + dx, y + dy)));
			}
		}
	}
	return pieces[size_t(tileOf(s))];
}
const Walk::Map& Walk::around(int place, Spot at)
{
	const int goal = tileOf(at);
	auto m = std::find_if(maps.begin(), maps.end(), [&](const Map& o) { return o.place == place; });
	if (m == maps.end()) { maps.push_back({}); m = maps.end() - 1; m->place = place; }
	if (m->version == version && m->goal == goal) return *m;
	m->version = version; m->goal = goal;
	left -= 400;                                                           // as dear as looking for a long way
	m->far.assign(cost.size(), Never);
	// Whole numbers and a ring of buckets instead of a heap: the whole valley takes a third of a millisecond.
	constexpr size_t Ring = 512;                                           // more than the dearest step
	static thread_local std::array<std::vector<int>, Ring> ring;
	for (std::vector<int>& b : ring) b.clear();
	m->far[size_t(goal)] = 0;
	ring[0].push_back(goal);
	size_t waiting = 1;
	for (uint32_t now = 0; waiting && now < Never; ++now)
	{
		std::vector<int>& here = ring[now % Ring];
		for (size_t k = 0; k < here.size(); ++k)
		{
			const int i = here[k];
			--waiting;
			if (m->far[size_t(i)] != now) continue;                        // reached on a better way since
			const int x = i % MapSize, y = i / MapSize;
			const float mine = std::min(cost[size_t(i)], Wade);            // the goal itself may be a doorstep
			for (int dy = -1; dy <= 1; ++dy)
				for (int dx = -1; dx <= 1; ++dx)
				{
					if ((!dx && !dy) || !passes(x + dx, y + dy) || (dx && dy && (!passes(x + dx, y) || !passes(x, y + dy)))) continue;
					const size_t to = Land::at(x + dx, y + dy);
					const bool corner = dx && dy && (!open(x + dx, y) || !open(x, y + dy));       // the same price as in search
					const uint32_t f = now + uint32_t(std::max(mine + cost[to], corner ? 2 * Blocked : 0) * (dx && dy ? 7.071f : 5.f) + .5f);
					if (f >= m->far[to]) continue;
					m->far[to] = uint16_t(f);
					ring[f % Ring].push_back(int(to));
					++waiting;
				}
		}
		here.clear();
	}
	return *m;
}
std::vector<Spot> Walk::along(const Map& m, bool back, Spot from, Spot to, Spot aside)
{
	const int start = tileOf(back ? to : from), goal = tileOf(back ? from : to);
	if (start == goal) return { to };
	std::vector<int> tiles;
	int i = start;
	if (m.far[size_t(i)] == Never) return find(from, to, aside);
	auto near = [&](int k) { return std::max(std::abs(k % MapSize - goal % MapSize), std::abs(k / MapSize - goal / MapSize)) <= 3; };
	while (i != m.goal && !near(i))
	{
		const int x = i % MapSize, y = i / MapSize;
		int best = i;
		for (int dy = -1; dy <= 1; ++dy)
			for (int dx = -1; dx <= 1; ++dx)
			{
				if ((!dx && !dy) || !passes(x + dx, y + dy) || (dx && dy && (!passes(x + dx, y) || !passes(x, y + dy)))) continue;
				if (const int k = int(Land::at(x + dx, y + dy)); m.far[size_t(k)] < m.far[size_t(best)]) best = k;
			}
		if (best == i) break;
		if (i != start) tiles.push_back(i);
		i = best;
	}
	// The last few steps to the very place are looked for.
	if (i != goal) { if (i != start) tiles.push_back(i); search(i, goal, tiles); }
	if (back) std::reverse(tiles.begin(), tiles.end());
	return smooth(from, to, aside, tiles);
}
}
