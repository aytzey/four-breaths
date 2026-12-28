#if defined(NEFES_TESTS) && defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("O2")            // tests make hundreds of valleys, with every check on
#endif
#include "Land.h"
#include <algorithm>
#include <cmath>

/** Ground, water and plants of the valley that is drawn in Plan. */
namespace nefes
{
namespace
{
float mix(float a, float b, float t) { return a + (b - a) * t; }
float smooth(float a, float b, float x) { x = std::clamp((x - a) / (b - a), 0.f, 1.f); return x * x * (3 - 2 * x); }
float grain(int x, int y, uint32_t seed)
{
	uint32_t h = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u + seed * 2246822519u;
	h = (h ^ h >> 13) * 1274126177u;
	return float((h ^ h >> 16) & 0xFFFFFF) / float(0xFFFFFF) * 2 - 1;
}
float far(float x, float y, float a, float b) { return std::sqrt((x - a) * (x - a) + (y - b) * (y - b)); }
struct Near { float d; bool right; };
/** To the nearest place on a line of points, and on which side of it one is, looking along the line. */
Near along(const Point* line, size_t n, float x, float y)
{
	Near best{ 1e9f, false };
	for (size_t i = 0; i + 1 < n; ++i)
	{
		const float ax = line[i][0], ay = line[i][1], dx = line[i + 1][0] - ax, dy = line[i + 1][1] - ay;
		const float t = std::clamp(((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy), 0.f, 1.f), ex = x - ax - dx * t, ey = y - ay - dy * t, d = ex * ex + ey * ey;
		if (d < best.d) best = { d, dx * (y - ay) - dy * (x - ax) > 0 };
	}
	return { std::sqrt(best.d), best.right };
}
/** Blocks with straight edges, 0 to 1: broken basalt, split stone. */
float blocks(float x, float y, uint32_t seed) { return grain(int(std::floor(x + .35f * y)), int(std::floor(y - .35f * x)), seed) * .5f + .5f; }

const char* const Stones[] = { "kaya", "tas", "bazalt", "buz", "asi", "solgun" };

/** The step of a terrace, 0 to 1: a cliff, or a slope to walk where `ramp` is 1. */
float step(float d, float ramp, float wide = 7.5f) { const float w = mix(.42f, wide, ramp) * .5f; return smooth(-w, w, d); }

/** Each folk's hills in its own drawing. `calm`: so many tiles they stay back; `room`: no further in than this, so that beside river and meadow the steps lie as far apart as elsewhere; `made`: where one always gets up. */
struct Shape
{
	const Plan& p;
	uint32_t seed = p.mould;
	/** Contours around a place, folded by noise. Ways up lie where the wave of `turns` peaks, moved from step to step. */
	float terraces(const Terraces& t, float f, float around, float radius, float made, float x, float y, uint32_t salt) const
	{
		float h = 0;
		for (size_t i = 0; i < 4; ++i)
		{
			// Nothing is worked out where it changes nothing: before a step begins and after it is done.
			const float d = f - t.at[i], reach = t.up[i] * 1.35f + .3f;
			if (t.up[i] <= 0 || d < -reach) continue;
			if (d > reach) { h += t.up[i]; continue; }
			const float wave = std::cos(around * t.turns + t.shift + float(i) * 2.3f);
			// Ways up are some tiles wide wherever they lie on the arc.
			const float way = smooth(1 - 4.5f * t.turns * t.turns / std::max(radius * radius, 60.f) * 6, 1, wave);
			const float soft = smooth(.22f, .5f, noise(x / 11 + float(i) * 7, y / 11, salt + 5));
			h += t.up[i] * step(d, std::max({ way, soft, made }), t.up[i] * 2.7f);
		}
		return h;
	}
	float kor(float x, float y, float calm, float room, float made) const
	{
		const Terraces& t = p.terraces[0];
		const float r = far(x, y, t.x, t.y), a = std::atan2(y - t.y, x - t.x);
		const float f = std::min(t.reach - r - calm, room) + noise(x / 19, y / 19, seed + 11) * t.fold + noise(x / 6, y / 6, seed + 12) * 1.1f + blocks(x * .95f, y * .95f, seed) * .9f;
		float h = terraces(t, f, a, r, made, x, y, seed + 13);
		if (r > 36 && std::all_of(p.summits.begin(), p.summits.end(), [&](const Round& o) { return far(x, y, o.x, o.y) > o.r + 3; })) return h;
		// The mountain: a wide foot, broken bands of rock, a ragged rim that is open to the valley, and a bowl; two old summits behind it.
		const float u = std::cos(a), v = std::sin(a), q = r + noise(x / 7, y / 7, seed + 14) * 1.6f + noise(u * 3, v * 3 + r / 9, seed + 15) * 1.6f, cone = std::clamp(1 - (q - 5.5f) / 25, 0.f, 1.f), rough = noise(x / 5, y / 5, seed + 19) * 2.5f;
		float rise = p.high * std::pow(cone, 1.6f);
		for (const Round& o : p.summits) rise = std::max(rise, o.h * smooth(o.r, 0, far(x, y, o.x, o.y) + rough));
		const float slide = noise(x / 6, y / 6, seed + 16) * 1.1f + noise(x / 2, y / 2, seed + 17) * .15f, band = rise / 4.6f + slide;
		rise = mix(rise, (std::floor(band) + smooth(.30f, .58f, band - std::floor(band)) - slide) * 4.6f, .85f * smooth(5, 9, rise));
		rise += (noise(u * 1.8f + 9, v * 1.8f, seed + 18) * 3.5f - 6 * smooth(.88f, .99f, std::cos(a - p.rim))) * smooth(15, 7, r) - 7 * smooth(5.6f, 3.4f, q);
		return h + rise;
	}
	float kaya(float x, float y, float calm, float room, float made) const
	{
		const Terraces& t = p.terraces[2];
		const float r = far(x, y, t.x, t.y), a = std::atan2(y - t.y, x - t.x);
		const float f = std::min(t.reach - r - calm, room) + noise(x / 21, y / 21, seed + 21) * t.fold + noise(x / 7, y / 7, seed + 22) * 1.3f + noise(x / 2.2f, y / 2.2f, seed + 23) * .3f;
		float h = terraces(t, f, a, r, made, x, y, seed + 24);
		for (const Round& m : p.mesas)
		{
			const float d = m.r - far(x, y, m.x, m.y) + noise(x / 4.5f, y / 4.5f, seed + 25) * 1.3f + noise(x / 1.7f, y / 1.7f, seed + 26) * .35f;
			h += m.h * (step(d, 0) * .62f + step(d - 1.7f, 0) * .38f);
		}
		return h;
	}
	float esin(float x, float y, float calm, float room, float made) const
	{
		const Terraces& t = p.terraces[3];
		const float r = far(x, y, t.x, t.y), a = std::atan2(y - t.y, x - t.x);
		const float f = std::min(t.reach - r - calm, room) + noise(x / 18, y / 18, seed + 31) * t.fold + noise(x / 5, y / 5, seed + 32) * 1.1f + blocks(x * .6f, y * .6f, seed + 33) * .9f;
		return terraces(t, f, a, r, made, x, y, seed + 34);
	}
	/** How far into the bay or the open sea, in tiles; places on the drawing. */
	float bay(float x, float y) const
	{
		// Two waters that touch become one: without this a wall of sand stays between them.
		auto join = [&](float a, float b) { const float k = p.hand ? 0 : std::max(0.f, 1 - std::fabs(a - b) / 6); return std::max(a, b) + k * k * 1.5f; };
		const float south = y - p.coast + (p.hand || y < 100 ? 0 : noise(x / 15, 5, seed + 43) * 5);          // a drawn coast does not run along the edge of the map
		float in = join(std::min(south, p.cape - x + (south - .5f) * .8f), std::min(y - 104.f, 24 - x));
		for (const auto& [a, b, rx, ry] : p.bay) in = join(in, (1 - std::sqrt((x - a) * (x - a) / (rx * rx) + (y - b) * (y - b) / (ry * ry))) * std::min(rx, ry));
		for (const Plan::Arm& a : p.arms)
		{
			const float dx = a.to[0] - a.from[0], dy = a.to[1] - a.from[1], t = std::clamp(((x - a.from[0]) * dx + (y - a.from[1]) * dy) / (dx * dx + dy * dy), 0.f, 1.f);
			in = join(in, mix(a.r0, a.r1, t) - far(x, y, a.from[0] + dx * t, a.from[1] + dy * t));
		}
		return in < -5 ? in : in + noise(x / 13, y / 13, seed + 41) * 2.6f + noise(x / 4.5f, y / 4.5f, seed + 42) * .8f;
	}
};
}

float noise(float x, float y, uint32_t seed)
{
	const int i = int(std::floor(x)), j = int(std::floor(y));
	const float u = smooth(0, 1, x - float(i)), v = smooth(0, 1, y - float(j));
	return mix(mix(grain(i, j, seed), grain(i + 1, j, seed), u), mix(grain(i, j + 1, seed), grain(i + 1, j + 1, seed), u), v);
}
float Land::river(float X, float Y) const { const auto [x, y] = plan.of[size_t(Folk::Ortak)].at(X, Y); return along(plan.river.data(), plan.river.size(), x, y).d; }
Point Land::course(float y) const
{
	size_t i = 0;
	while (i + 2 < plan.river.size() && plan.river[i + 1][1] < y) ++i;
	const Point &a = plan.river[i], &b = plan.river[i + 1];
	return out(Folk::Ortak, mix(a[0], b[0], (y - a[1]) / (b[1] - a[1])), y);
}
float Land::abyss(float X, float Y) const
{
	const auto [x, y] = plan.of[size_t(Folk::Esin)].at(X, Y);
	const uint32_t mould = plan.mould;
	const Round& c = plan.cloud;
	// By hand it follows the edge of the map to a ridge; drawn it swings out over that edge.
	const float bend = plan.hand ? 0 : 15 * smooth(c.h - 30, c.h + 8, y), south = plan.hand ? c.h - y : c.h + 14 - y;
	const float bare = c.r - far(x, y, c.x, c.y), line = std::max(bare, std::min(x - plan.brink - bend, south));
	if (line < -12) return line;
	const float edge = bare + noise(x / 9, y / 9, mould + 51) * 2.6f + blocks(x * .7f, y * .7f, mould + 52) * .8f;
	float d = std::max(edge, std::min(x - plan.brink - bend + noise(y / 6, 3, mould + 53) * 1.5f + (plan.hand ? 0 : noise(y / 11, 6, mould + 59) * 4), south + noise(x / 7, 5, mould + 58) * 4));                     // also along the edge of the map, down to the ridge
	if (!plan.hand && d > -8) d = std::min(d, river(X, Y) - 21);          // the floor of the river valley lies lower than the clouds
	if (d < -3) return d;
	for (const Round& p : plan.pillars) d = std::min(d, far(x, y, p.x, p.y) - p.r - noise(x / 3, y / 3, mould + 54) * .8f - blocks(x * .8f, y * .8f, mould + 55) * .6f);
	for (const auto& b : plan.bridges) d = std::min(d, along(b.data(), 2, x, y).d - 1.7f - noise(x / 3, y / 3, mould + 56) * .4f);
	return d;
}
Folk Land::whose(float X, float Y) const
{
	// The river parts the north-west of the drawing from the rest, a line to the east the north-east from the south-east.
	const auto [a, b] = plan.of[size_t(Folk::Ortak)].at(X, Y);
	if (plan.middle(a, b) + noise(a / 7, b / 7, seed + 91) * 3 < plan.meadow - 5) return Folk::Ortak;
	const float rough = plan.hand ? 0 : noise(a / 10, b / 10, seed + 98) * 7 + noise(a / 3.5f, b / 3.5f, seed + 99) * 2;
	const float east = 64 + noise(a / 9, 4, seed + 92) * 4 + rough, south = 64 + noise(b / 7, 9, seed + 96) * 6 + rough;
	const float north = 62 + noise(a / 8, 7, seed + 93) * 3 + rough * .5f;          // where Akar begins
	const bool west = a < 47 + rough * .5f || (b < 40 + rough * 1.6f ? along(plan.river.data(), plan.river.size(), a, b).right : a < south);
	return west && b < north ? plan.lives[2] : a < south - 2 && b >= std::min(60 + rough * .5f, north) ? Folk::Akar : b < east ? plan.lives[3] : plan.lives[0];
}
float Land::glacier(float X, float Y) const
{
	const auto [x, y] = plan.of[size_t(Folk::Akar)].at(X, Y);
	return plan.ice - x + noise(y / 9, x / 14, plan.mould + 45) * 2.6f + blocks(y * .22f, x * .10f, plan.mould + 46) * 1.6f - .8f + std::min(0.f, (y - plan.iceFrom) * .7f);
}
float Land::natural(float X, float Y) const
{
	const Shape s{ plan };
	const uint32_t mould = plan.mould;
	const auto [x, y] = plan.of[size_t(Folk::Ortak)].at(X, Y);          // on the drawing; what belongs to one folk is on its own
	const float middle = plan.middle(x, y), stream = along(plan.river.data(), plan.river.size(), x, y).d, calm = plan.hand ? std::max(0.f, 11 - stream) * 1.3f + std::max(0.f, plan.meadow - middle) * 1.5f : 0;
	const float room = plan.hand ? 1e9f : std::min(stream - 9, middle - plan.meadow + 4);
	const float outside = std::max({ -x, x - MapSize, -y, y - MapSize, 0.f });
	float made = 0;
	for (const Round& w : plan.ramps) made = std::max(made, smooth(w.r + 2, w.r - 1, far(X, Y, w.x, w.y)));
	float h = 2 + noise(x / 16, y / 16, seed) * .35f * smooth(8, 20, middle) + noise(x / 7, y / 7, seed + 1) * .13f * smooth(8, 20, middle);
	const Point k = plan.of[size_t(Folk::Kor)].at(X, Y), q = plan.of[size_t(Folk::Kaya)].at(X, Y), e = plan.of[size_t(Folk::Esin)].at(X, Y);
	h += std::max({ k[0] + k[1] > 116 && k[1] > 48 ? s.kor(k[0], k[1], calm, room, made) : 0.f, q[0] + q[1] < 140 && q[0] < 78 ? s.kaya(q[0], q[1], calm, room, made) : 0.f, e[1] < 90 && e[0] > 48 ? s.esin(e[0], e[1], calm, room, made) : 0.f });

	// Akar: low humps of rock, higher to the west, and the glacier at the edge.
	if (plan.hand ? x < 64 && y > 58 : x < 66 && y > 54)
	{
		const float hump = noise(x / 9, y / 9, mould + 61) + noise(x / 4, y / 4, mould + 62) * .3f, near = plan.hand ? 1 : smooth(66, 61, x + noise(y / 6, 5, mould + 66) * 3), eased = plan.hand ? 0 : made;          // the valley by hand ends straight here and has no ways up
		h += near * smooth(22, 34, middle) * smooth(58, 67, y + noise(x / 6, 2, mould + 65) * 3) * (1.6f * step(hump - .32f, std::max(.12f, eased)) + 2.6f * step(12 - x + noise(x / 8, y / 8, mould + 63) * 4 - std::max(0.f, y - 84), std::max(eased, smooth(8, 4, std::fabs(y - 70)))) + 1.4f * step(7 - x + noise(x / 5, y / 5, mould + 64) * 3 - std::max(0.f, y - 80), eased));
	}
	// The dry canyon of Kaya.
	if (float d = q[0] > 64 || q[1] > 64 ? 99 : along(plan.gorge.data(), plan.gorge.size(), q[0], q[1]).d; d < (plan.hand ? 9.5f : 15))
	{
		// The deeper it is, the longer the slope one gets out by.
		const float wide = plan.hand ? 7.5f : std::clamp((h - 2.1f) * 1.7f, 7.5f, 20.f);
		d += noise(q[0] / 5, q[1] / 5, mould + 27) * 1.2f;
		h = mix(2.1f, h, step(d - 3.4f, made, wide) * .55f + step(d - 4.4f, made, wide) * .45f);
	}
	// Mountains close the north and the west; a lower ridge between the two in the east. Where the sea of clouds lies and behind the fire mountain it is open.
	if (outside > 0)
	{
		const float ridge = 1 - std::fabs(noise(x / 31, y / 31, mould + 71)), rough = 1 - std::fabs(noise(x / 12, y / 12, mould + 72));
		const float open = std::max(smooth(108, 84, e[0]), smooth(50, 66, e[1])) * (plan.lives[0] == Folk::Kor ? 1 : smooth(34, 62, far(k[0], k[1], plan.terraces[0].x, plan.terraces[0].y)));
		const float north = smooth(10, -30, y), west = smooth(6, -30, x) * smooth(96, 74, y), east = smooth(124, 150, x) * smooth(100, 84, y);
		h += (north + west * (1 - north)) * open * smooth(0, 70, outside) * (50 * ridge * ridge * ridge + 9 * rough) * smooth(4, 16, stream) + east * open * smooth(0, 40, outside) * (26 * ridge + 8 * rough);
	}
	// River: a flat valley floor, banks that are not walls, a bed.
	if (stream < 7 || y < -8)
	{
		const float w = (1.75f + smooth(20, 80, y) * .8f) * plan.wide, d = stream + noise(x / 6, y / 6, mould + 81) * .55f, bed = mix(-1.25f, 13 + outside * .25f, smooth(-9.2f, -10, y));
		// In the north it leaps over a cliff that goes from one mountain to the other.
		const float shelf = smooth(-9.4f, -10.4f, y + noise(x / 4, y / 4, mould + 84) * .9f * smooth(3, 7, stream)) * smooth(30, 12, stream);
		h = std::max(h, mix(h, 15.5f + outside * .3f + noise(x / 5, y / 5, mould + 85) * 1.6f, shelf));
		h = mix(bed, h, smooth(w - .9f, w + 1.7f, d));
	}
	// The bay, its shelf and its islets.
	if (y > 52)
	{
		const float d = s.bay(x, y), low = mix(-5.5f, -1.3f, smooth(9, 1.2f, d));
		h = mix(h, low, x + y < 210 && x < 104 ? smooth(-1.6f, .9f, d) : smooth(-.2f, .3f, d));
		for (const Round& i : plan.isles) h = std::max(h, mix(-5, i.h + noise(x / 5, y / 5, mould + 43) * .25f, smooth(-2.2f, .5f, i.r - far(x, y, i.x, i.y) + noise(x / 4, y / 4, mould + 44) * 1.3f)));
	}
	if (x < 12)
	{
		const float ice = glacier(X, Y);
		if (ice > -1) h = std::max(h, smooth(-.4f, .6f, ice) * (9 + blocks(x * .13f, y * .15f, mould + 47) * 4) + step(ice - 5 - blocks(x * .11f, y * .19f, mould + 48) * 3, 0) * 5 + std::max(0.f, ice - 9) * .3f);          // tall calm faces, not many small ones
	}
	if (stream < 15) for (const auto& f : plan.fords) if (const float d = along(f.data(), 2, x, y).d; d < 4) h = mix(h, mix(.2f, 2.1f, smooth(.8f, 6.5f, stream)), smooth(3.6f, 1.4f, d + noise(x, y, mould + 82) * .4f));
	for (const Pool& p : pools)
	{
		float d = p.r - far(X, Y, p.x, p.y);
		if (d < -3) continue;
		d += noise(X / 1.6f, Y / 1.6f, mould + 83) * .3f;
		// Around the pool the ground is level, so that its water never hangs over a step.
		h = mix(h, p.z + .22f, smooth(-2.6f, -1, d));
		h -= 1.1f * smooth(-.35f, .7f, d);
	}
	const float deep = abyss(X, Y);
	// In a drawn valley the land comes up to the clouds, never under them, and a pillar is flat all over, with a slope up from its bridge.
	if (!plan.hand && deep > -10) h = std::max(h, mix(h, 6.6f, smooth(-10, -3.5f, deep) * smooth(8, 16, stream)));
	if (deep > (plan.hand ? -1 : -12))
	{
		float top = h;
		for (size_t i = 0; i < plan.pillars.size(); ++i) { const Round& p = plan.pillars[i]; top = mix(top, p.h + noise(e[0] / 4, e[1] / 4, mould + 57) * .3f, smooth(p.r + (plan.hand || i >= plan.bridges.size() ? 2.4f : 7), p.r + 1.2f, far(e[0], e[1], p.x, p.y))); }
		h = mix(top, -16.f, smooth(-.15f, 1.35f, deep));
	}
	return h;
}
float Land::heightAt(float x, float y) const
{
	x = std::clamp(x, 0.f, float(MapSize) - .001f); y = std::clamp(y, 0.f, float(MapSize) - .001f);
	const int i = int(x), j = int(y);
	return mix(mix(corner(i, j), corner(i + 1, j), x - float(i)), mix(corner(i, j + 1), corner(i + 1, j + 1), x - float(i)), y - float(j));
}
float Land::steep(int x, int y) const
{
	const float a = corner(x, y), b = corner(x + 1, y), c = corner(x, y + 1), d = corner(x + 1, y + 1);
	return std::max({ a, b, c, d }) - std::min({ a, b, c, d });
}

/** The corners around a place, made again after the drawing has changed there. */
void Land::again(float x, float y, float r)
{
	for (int b = std::max(0, int(y - r)); b <= std::min(MapSize, int(y + r) + 1); ++b) for (int a = std::max(0, int(x - r)); a <= std::min(MapSize, int(x + r) + 1); ++a) corner(a, b) = natural(float(a), float(b));
}
std::vector<uint8_t> Land::onFoot() const
{
	std::vector<uint8_t> seen(size_t(MapSize) * MapSize, 0);
	std::vector<int> open{ int(at(hearthX + 2, hearthY + 2)) };
	seen[size_t(open[0])] = 1;
	while (!open.empty())
	{
		const int x = open.back() % MapSize, y = open.back() / MapSize;
		open.pop_back();
		for (int d = 0; d < 4; ++d)
			if (const int a = x + (d == 0) - (d == 1), b = y + (d == 2) - (d == 3); inside(a, b) && !seen[at(a, b)] && !wet(a, b) && steep(a, b) < Climb) { seen[at(a, b)] = 1; open.push_back(int(at(a, b))); }
	}
	return seen;
}
/** Where a piece of land is shut in between steps, the lowest way out becomes a slope. Tables, pillars and islands stay alone. */
void Land::mend()
{
	std::vector<uint8_t> alone(pond.size(), 0);
	for (int y = 0; y < MapSize; ++y)
		for (int x = 0; x < MapSize; ++x)
		{
			const Point q = plan.of[size_t(Folk::Kaya)].at(x + .5f, y + .5f), e = plan.of[size_t(Folk::Esin)].at(x + .5f, y + .5f);
			for (const Round& m : plan.mesas) if (far(q[0], q[1], m.x, m.y) < m.r + 1.5f) alone[at(x, y)] = 1;
			for (const Round& m : plan.pillars) if (far(e[0], e[1], m.x, m.y) < m.r + 3) alone[at(x, y)] = 1;
		}
	for (int round = 0; round < 6; ++round)
	{
		// From everywhere one gets on foot over dry ground, and what stands in the way: climbing costs most, so the lowest place is found first.
		std::vector<uint8_t> seen = onFoot();
		std::vector<float> cost(seen.size(), 1e9f);
		std::vector<int> from(seen.size(), -1);
		using Step = std::pair<float, int>;
		std::vector<Step> open;
		const auto later = [](const Step& a, const Step& b) { return a > b; };
		for (int i = 0; i < int(seen.size()); ++i) if (seen[size_t(i)]) cost[size_t(i)] = 0, open.push_back({ 0.f, i });
		std::vector<Round> found;
		while (!open.empty())
		{
			std::pop_heap(open.begin(), open.end(), later);
			const auto [c, i] = open.back();
			open.pop_back();
			if (c > cost[size_t(i)]) continue;
			const int x = i % MapSize, y = i / MapSize;
			if (!seen[size_t(i)] && steep(x, y) < Climb)
			{
				// Land beyond a step: is it worth a way up?
				std::vector<int> part{ i };
				seen[size_t(i)] = 1;
				for (size_t n = 0; n < part.size(); ++n)
					for (int d = 0; d < 4; ++d)
						if (const int a = part[n] % MapSize + (d == 0) - (d == 1), b = part[n] / MapSize + (d == 2) - (d == 3); inside(a, b) && !seen[at(a, b)] && !wet(a, b) && !alone[at(a, b)] && steep(a, b) < Climb) { seen[at(a, b)] = 1; part.push_back(int(at(a, b))); }
				if (part.size() >= 25)
				{
					std::vector<int> way{ i };
					while (from[size_t(way.back())] >= 0) way.push_back(from[size_t(way.back())]);
					const int m = way[way.size() / 2];
					found.push_back({ m % MapSize + .5f, m / MapSize + .5f, std::max(float(way.size()) / 2, 2.f) + 5 + float(round), 0 });
				}
			}
			for (int d = 0; d < 4; ++d)
				if (const int a = x + (d == 0) - (d == 1), b = y + (d == 2) - (d == 3); inside(a, b) && !wet(a, b) && !alone[at(a, b)])
					if (const float to = c + 1 + 4 * std::max(0.f, steep(a, b) - Climb); to < cost[at(a, b)] && to < 200) cost[at(a, b)] = to, from[at(a, b)] = i, open.push_back({ to, int(at(a, b)) }), std::push_heap(open.begin(), open.end(), later);
		}
		if (found.empty()) return;
		for (const Round& r : found) plan.ramps.push_back(r);
		for (const Round& r : found) again(r.x, r.y, r.r + 3);
	}
}
void Land::make(uint32_t withSeed)
{
	const int n = MapSize + 1;
	seed = withSeed; plan.draw(seed);
	hearthX = hearthY = 62;
	height.assign(size_t(n) * n, 0); ground.assign(size_t(MapSize) * MapSize, Ground::Cimen); region.assign(ground.size(), Folk::Ortak); breath.assign(ground.size(), Breath{}); pond.assign(ground.size(), 0);
	plants.clear(); pools.clear(); streams.clear();
	for (int y = 0; y < n; ++y) for (int x = 0; x < n; ++x) corner(x, y) = natural(float(x), float(y));
	if (!plan.hand) mend();
	// Every pool finds its height in the valley without pools, and in a drawn one a level place near where it was meant.
	std::vector<Pool> found;
	for (Pool p : plan.pools)
	{
		const Point o = out(p.folk, p.x, p.y);
		p.x = o[0]; p.y = o[1];
		auto level = [&](float x, float y, float most)
		{
			if (x < 8 || y < 8 || x > MapSize - 8 || y > MapSize - 8 || far(x, y, 64.5f, 64.5f) < 15 || std::any_of(found.begin(), found.end(), [&](const Pool& q) { return far(x, y, q.x, q.y) < p.r + q.r + 4; })) return false;
			float low = 99, top = -99;
			for (int k = 0; k < 17 && top - low < most; ++k) { const float a = float(k) * .7854f, r = k == 16 ? 0 : k < 8 ? p.r : p.r + 2.4f, h = heightAt(x + std::cos(a) * r, y + std::sin(a) * r); low = std::min(low, h); top = std::max(top, h); }
			return top - low < most && low > 1.2f && river(x, y) > p.r + 6 && abyss(x, y) < -5;
		};
		bool stands = plan.hand;
		for (int k = 0; k < 900 && !stands; ++k)          // a spiral
		{
			const float a = float(k) * 2.4f, r = std::sqrt(float(k)) * .9f, x = o[0] + std::cos(a) * r, y = o[1] + std::sin(a) * r;
			if ((p.folk == Folk::Ortak || whose(x, y) == p.folk) && level(x, y, .7f + float(std::min(k, 400)) * .0015f)) p.x = x, p.y = y, stands = true;
		}
		if (!stands) continue;
		p.z = natural(p.x, p.y) - .22f;
		found.push_back(p);
	}
	pools = std::move(found);
	for (const Pool& p : pools) again(p.x, p.y, p.r + 4);

	const Terraces &kor = plan.terraces[0], &kaya = plan.terraces[2], &esin = plan.terraces[3];
	for (int y = 0; y < MapSize; ++y)
		for (int x = 0; x < MapSize; ++x)
		{
			const float X = x + .5f, Y = y + .5f, h = heightAt(X, Y);
			const auto [a, b] = plan.of[size_t(Folk::Ortak)].at(X, Y);          // on the drawing
			const float middle = plan.middle(a, b) + noise(a / 7, b / 7, seed + 91) * 3, stream = river(X, Y);
			const size_t i = at(x, y);
			for (const Pool& p : pools) if (far(X, Y, p.x, p.y) < p.r + .1f) pond[i] = 1;
			region[i] = whose(X, Y);
			const Folk f = region[i];
			// What nature breathes: the mountain and the hot pools, water near the water, the canyon, the heights.
			Breath& e = breath[i];
			auto from = [&](const Terraces& t, Folk of) { const Point p = plan.of[size_t(of)].at(X, Y); return far(p[0], p[1], t.x, t.y); };
			const float volcano = from(kor, Folk::Kor);
			e[Fire] = 5 * smooth(64, 26, volcano); e[Earth] = 5 * smooth(66, 28, from(kaya, Folk::Kaya)); e[Air] = 5 * smooth(64, 26, from(esin, Folk::Esin)) + smooth(5, 14, h) * .8f;
			e[Water] = f == Folk::Akar ? 2 + 3 * smooth(26, 44, middle) : 2.6f * smooth(9, 2, stream);
			for (const Pool& p : pools) { const float near = smooth(p.r + 5, p.r, far(X, Y, p.x, p.y)); if (p.folk == Folk::Kor) e[Fire] += near; e[Water] += near * 2.2f; }
			if (b > 112) e[Water] = std::max(e[Water], 4 * smooth(112, 122, b) * smooth(108, 96, a));
			if (f == Folk::Akar) e[Fire] *= .5f;
			for (float& v : e) v = std::clamp(v, 0.f, 5.f);

			const float patch = noise(a / 5, b / 5, seed + 94) + noise(a / 2, b / 2, seed + 95) * .4f;
			Ground g = Ground::Cimen;
			if (f == Folk::Kor && patch > -.35f + smooth(56, 40, volcano) * -.5f) g = Ground::Bazalt;
			if (f == Folk::Kaya && patch > -.12f) g = Ground::Asi;
			if (f == Folk::Esin && patch > -.1f) g = Ground::Solgun;
			if (f == Folk::Akar && (patch > -.45f + smooth(40, 28, middle) * .6f || glacier(X, Y) > -1)) g = Ground::Buz;
			if (h < .62f && f != Folk::Esin) g = Ground::Kum;
			if (steep(x, y) > 1.35f) g = Ground::Kaya;
			if (volcano < 4.6f) g = Ground::Lav, pond[i] = 1;
			ground[i] = g;
		}
	pour();
	wildPools = pools.size();
	grow();
	wildPlants = plants.size();
	survey();
}
Chart Land::chart() const
{
	Chart c;
	const size_t all = size_t(Chart::Size) * Chart::Size;
	c.height.resize(all); c.ground.resize(all); c.region.resize(all); c.water.resize(all); c.wood.resize(all);
	const Point fire = mountain();
	constexpr float Tiles = float(MapSize) / Chart::Size;
	for (int j = 0; j < Chart::Size; ++j)
		for (int i = 0; i < Chart::Size; ++i)
		{
			const size_t k = size_t(j) * Chart::Size + size_t(i);
			const float x = (float(i) + .5f) * Tiles, y = (float(j) + .5f) * Tiles, h = heightAt(x, y);
			const size_t t = at(int(x), int(y));
			c.height[k] = h; c.ground[k] = ground[t]; c.region[k] = region[t]; c.wood[k] = uint8_t(lie.wood[t] * 255);
			c.water[k] = ground[t] == Ground::Lav && far(x, y, fire[0], fire[1]) < 4.6f ? Chart::Lava : abyss(x, y) > 0 ? Chart::Clouds : glacier(x, y) > 0 ? Chart::Ice : h < 0 && !pond[t] ? river(x, y) < 5 * plan.wide && drawn(Folk::Ortak, x, y)[1] < plan.river.back()[1] ? Chart::River : Chart::Sea
				: std::any_of(pools.begin(), pools.end(), [&](const Pool& p) { return far(x, y, p.x, p.y) < p.r; }) ? Chart::Pool : Chart::Dry;
		}
	return c;
}
/** Warm streams from the foot of the mountain, a fall into the canyon, meltwater, and one that jumps into the clouds. */
void Land::pour()
{
	auto flow = [&](Folk f, float width, const std::vector<Point>& p)
	{
		if (p.size() < 2) return;
		Stream s{ {}, width, f };
		for (size_t i = 0; i + 1 < p.size(); ++i)
			for (int k = 0; k < 8; ++k)
			{
				const Point &a = p[i ? i - 1 : 0], &b = p[i], &c = p[i + 1], &d = p[std::min(i + 2, p.size() - 1)];
				const float t = float(k) / 8;
				Point q;
				for (size_t e = 0; e < 2; ++e) q[e] = .5f * (2 * b[e] + (c[e] - a[e]) * t + (2 * a[e] - 5 * b[e] + 4 * c[e] - d[e]) * t * t + (3 * b[e] - a[e] - 3 * c[e] + d[e]) * t * t * t);
				s.line.push_back(q);
			}
		s.line.push_back(p.back());
		streams.push_back(std::move(s));
	};
	if (plan.hand)
	{
		flow(Folk::Kor, .55f, { { 109, 103 }, { 104, 99 }, { 97.5f, 95.5f }, { 93, 98.5f }, { 90, 100 }, { 82, 103 }, { 75, 109 }, { 68, 117 }, { 64, 123 } });
		flow(Folk::Kor, .45f, { { 116, 97 }, { 111, 90 }, { 106.5f, 84 }, { 98, 81 }, { 91, 83 }, { 84, 84.5f }, { 78, 91 }, { 72, 98 }, { 65, 104 }, { 58, 108 } });
		flow(Folk::Kor, .45f, { { 110, 113 }, { 105, 110 }, { 101, 108.5f }, { 95, 113 }, { 91, 119 }, { 88, 125 } });
		flow(Folk::Kaya, .6f, { { 15, 13 }, { 19, 16.5f }, { 24, 20 }, { 27, 25 }, { 31, 30 }, { 37, 33.5f }, { 43, 38 }, { 46.5f, 41 } });
		flow(Folk::Kaya, .4f, { { 22, 40 }, { 27, 44 }, { 32, 47 }, { 37, 49 }, { 42.5f, 50.5f } });
		flow(Folk::Akar, .5f, { { 59, 86 }, { 56, 90 }, { 53, 93 }, { 47, 95 }, { 41, 99 } });
		flow(Folk::Esin, .5f, { { 84, 20 }, { 87.5f, 23.5f }, { 91, 26 }, { 96, 24 }, { 100, 19 }, { 104, 14 } });
		return;
	}
	std::vector<float> around(pond.size()), level(pond.size());               // so much it winds, and how high it lies
	for (int y = 0; y < MapSize; ++y) for (int x = 0; x < MapSize; ++x) around[at(x, y)] = 1 + (noise(x / 3.f, y / 3.f, seed + 97) + 1) * 1.2f + 3 * smooth(20, 14, far(x + .5f, y + .5f, 64.5f, 64.5f)), level[at(x, y)] = heightAt(x + .5f, y + .5f);
	// How water would run from everywhere: for each tile the next one, down to the river, the bay or the clouds. Up costs so much that it goes around.
	auto down = [&](bool clouds)
	{
		std::vector<int> next(pond.size(), -1);
		std::vector<float> cost(pond.size(), 1e9f);
		using Step = std::pair<float, int>;
		std::vector<Step> open;
		for (int y = 0; y < MapSize; ++y) for (int x = 0; x < MapSize; ++x) if (const bool deep = abyss(x + .5f, y + .5f) > .5f; clouds ? deep : !deep && !pond[at(x, y)] && level[at(x, y)] < -.2f) cost[at(x, y)] = 0, next[at(x, y)] = int(at(x, y)), open.push_back({ 0.f, int(at(x, y)) });
		const auto later = [](const Step& a, const Step& b) { return a > b; };
		std::make_heap(open.begin(), open.end(), later);
		while (!open.empty())
		{
			std::pop_heap(open.begin(), open.end(), later);
			const auto [c, i] = open.back();
			open.pop_back();
			if (c > cost[size_t(i)]) continue;
			const int x = i % MapSize, y = i / MapSize;
			for (int k = 0; k < 9; ++k)
			{
				const int a = x + k % 3 - 1, b = y + k / 3 - 1;
				if (k == 4 || !inside(a, b)) continue;
				const float up = level[size_t(i)] - level[at(a, b)], to = c + (k % 2 ? 1 : 1.42f) * around[at(a, b)] + 14 * std::max(0.f, up - .04f);
				if (to < cost[at(a, b)]) cost[at(a, b)] = to, next[at(a, b)] = i, open.push_back({ to, int(at(a, b)) }), std::push_heap(open.begin(), open.end(), later);
			}
		}
		return next;
	};
	const std::vector<int> water = down(false), clouds = down(true);
	int hot = 0;
	for (const Pool& p : pools)
	{
		if (p.folk == Folk::Ortak || (p.folk == Folk::Kor && ++hot > 3)) continue;
		// It rises uphill of the pool, runs through it, and on to where all water goes.
		const Terraces& t = plan.terraces[size_t(p.folk)];
		std::vector<Point> way;
		if (p.folk != Folk::Akar)
		{
			const Point top = out(p.folk, t.x, t.y);
			const float dx = top[0] - p.x, dy = top[1] - p.y, d = std::sqrt(dx * dx + dy * dy), long_ = std::clamp(d - (p.folk == Folk::Kor ? 24 : 8), 5.f, 15.f);
			for (float k : { 1.f, .5f }) way.push_back({ p.x + dx / d * long_ * k - dy / d * 2.2f * (k == .5f ? 1 : 0), p.y + dy / d * long_ * k + dx / d * 2.2f * (k == .5f ? 1 : 0) });
		}
		way.push_back({ p.x, p.y });
		const std::vector<int>& next = p.folk == Folk::Esin ? clouds : water;
		int i = int(at(int(p.x), int(p.y))), since = 0;
		for (int k = 0; k < 220 && next[size_t(i)] >= 0 && next[size_t(i)] != i; ++k) if (i = next[size_t(i)]; ++since == 5) way.push_back({ i % MapSize + .5f, i / MapSize + .5f }), since = 0;
		if (since) way.push_back({ i % MapSize + .5f, i / MapSize + .5f });
		flow(p.folk, hot == 1 || p.folk == Folk::Kaya ? .55f : .45f, way);
	}
}
void Land::spring(const Pool& p)
{
	pools.push_back(p);
	pond[at(int(p.x), int(p.y))] = 1;
}
void Land::dry(float x, float y)
{
	const auto i = std::find_if(pools.begin() + long(wildPools), pools.end(), [&](const Pool& p) { return p.x == x && p.y == y; });
	if (i == pools.end()) return;
	pond[at(int(x), int(y))] = 0;
	pools.erase(i);
}
bool stone(const Plant& p) { return std::any_of(std::begin(Stones), std::end(Stones), [&](const char* w) { return p.mesh.find(w) != std::string::npos; }); }
/** Groves and clearings, stones at the feet of cliffs, reeds at the water: where a plant would go by itself. */
void Land::grow()
{
	Dice dice(seed * 77 + 5);
	const Point fire = mountain();
	std::vector<uint8_t> full(size_t(MapSize) * MapSize * 4, 0);         // half tiles that something stands on
	auto put = [&](const char* mesh, float x, float y, float size, float room)
	{
		const int a = int(x * 2), b = int(y * 2), r = int(std::ceil(room * 2)) - 1;
		for (int j = b - r; j <= b + r; ++j) for (int i = a - r; i <= a + r; ++i) if (i < 0 || j < 0 || i >= MapSize * 2 || j >= MapSize * 2 || full[size_t(j) * MapSize * 2 + i]) return;
		full[size_t(b) * MapSize * 2 + a] = 1;
		plants.push_back({ mesh, x, y, dice.unit() * 360, size });
	};
	struct Kinds { const char *tree, *second, *bush, *flower, *stone1, *stone2; };
	static const Kinds kinds[5] = {
		{ "doga_kamelya", "doga_karacam", "doga_egrelti", "doga_egrelti", "doga_bazalt1", "doga_bazalt2" }, { "doga_ladin", "doga_ladin", "doga_ladin", "doga_ot", "doga_karkaya", "doga_kaya2" },
		{ "doga_hurma", "doga_ginkgo", "doga_cali", "doga_bambu", "doga_asi1", "doga_asi2" }, { "doga_ardic", "doga_ardic", "doga_yaylaotu", "doga_gelincik", "doga_solgun1", "doga_solgun2" },
		{ "doga_mese", "doga_hus", "doga_cali", "doga_cicek", "doga_kaya1", "doga_kaya2" } };
	for (int y = 1; y < MapSize - 1; ++y)
		for (int x = 1; x < MapSize - 1; ++x)
		{
			const float a = float(x) + dice.unit(), b = float(y) + dice.unit(), middle = far(a, b, 64.5f, 64.5f), h = heightAt(a, b), stream = river(a, b), roll = dice.unit();
			const Folk f = region[at(x, y)];
			const Kinds& k = kinds[int(f)];
			if (const auto [u, v] = plan.of[size_t(Folk::Akar)].at(a, b); h < -.6f && f == Folk::Akar && u < 58)
			{
				// Ice drifts where the glacier breaks, and thins out towards the mouth.
				const float drift = smooth(30, 4, u) * smooth(82, 100, v);
				if (roll < .012f + drift * .07f) put(roll < .02f ? "doga_buz1" : "doga_buz2", a, b, dice.between(.45f, 1) * (.6f + drift * .9f), 2);
				continue;
			}
			if (wet(x, y) || middle < 9 || glacier(a, b) > -1.5f || far(a, b, fire[0], fire[1]) < 15) continue;
			float lowest = h, highest = h;
			for (int j = -1; j <= 1; ++j) for (int i = -1; i <= 1; ++i) { const float q = heightAt(a + float(i) * 1.3f, b + float(j) * 1.3f); lowest = std::min(lowest, q); highest = std::max(highest, q); }
			const float grove = noise(a / 8, b / 8, seed + 101) + noise(a / 3, b / 3, seed + 102) * .3f;
			if (ground[at(x, y)] == Ground::Lav) continue;
			const float stones = smooth(-.05f, .3f, noise(a / 6, b / 6, seed + 104));          // they lie in groups, not one by one
			if (steep(x, y) > 1.35f) { if (roll < .07f * stones) put(k.stone1, a, b, dice.between(.7f, 1.2f), 1.5f); continue; }
			if (highest - h > 1.6f)          // at the foot of a cliff
			{
				if (roll < .3f * stones) put(roll < .12f * stones ? k.stone1 : k.stone2, a, b, dice.between(.6f, 1.35f), 1);
				else if (roll > .88f) put(k.bush, a, b, dice.between(.7f, 1.1f), 1);
				continue;
			}
			if (h - lowest > 1.6f)           // on its lip
			{
				if (roll < .16f * stones) put(k.stone2, a, b, dice.between(.45f, .8f), 1);
				else if (roll > .90f) put(k.tree, a, b, dice.between(.75f, 1.05f), 1.5f);
				continue;
			}
			if (lowest < -.1f && f != Folk::Esin && roll > 1 - .2f * stones) { put(k.stone2, a, b, dice.between(.5f, 1.2f), 1); continue; }          // boulders along the shore
			if (h < .75f && f != Folk::Esin) { if (stream < 6 && roll < .16f) put("doga_sazlik", a, b, dice.between(.7f, 1.1f), .5f); continue; }
			const float open = f == Folk::Ortak ? .24f : f == Folk::Kor ? .34f : .2f;
			if (grove > open) { if (roll < .34f) put(noise(a / 13, b / 13, seed + 103) > (f == Folk::Ortak ? -.25f : 0) ? k.tree : k.second, a, b, dice.between(.8f, 1.25f), 1.5f); else if (roll < .5f) put(k.bush, a, b, dice.between(.7f, 1.15f), 1); }
			else if (roll < .012f) put(k.tree, a, b, dice.between(1, 1.35f), 2);
			else if (roll < .012f + .03f * stones) put(k.stone2, a, b, dice.between(.35f, .8f), 1);
			else if (grove < -.2f && roll < .1f) put(k.flower, a, b, dice.between(.7f, 1.1f), 1);
			else if (roll > .985f) put(k.bush, a, b, dice.between(.7f, 1), 1);
		}
}
}
