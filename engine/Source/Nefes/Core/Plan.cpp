#include "Plan.h"
#include "Land.h"
#include <algorithm>
#include <cmath>

namespace nefes
{
namespace
{
constexpr float Middle = 64.5f, Pi = 3.14159265f;
Point operator+(Point a, Point b) { return { a[0] + b[0], a[1] + b[1] }; }
Point operator-(Point a, Point b) { return { a[0] - b[0], a[1] - b[1] }; }
Point operator*(Point a, float k) { return { a[0] * k, a[1] * k }; }
float length(Point a) { return std::sqrt(a[0] * a[0] + a[1] * a[1]); }
float smooth(float a, float b, float x) { x = std::clamp((x - a) / (b - a), 0.f, 1.f); return x * x * (3 - 2 * x); }

/** From one corner of a square to another, straight or in a mirror. */
Turn carry(Point from, Point to, bool mirror)
{
	for (int k = 0; k < 8; ++k)
	{
		Turn t = k & 1 ? Turn{ 0, -1, 1, 0 } : Turn{};
		if (k & 2) t = t.then({ -1, 0, 0, -1 });
		if (k & 4) t = Turn{ -1, 0, 0, 1 }.then(t);
		if (t.at(from[0], from[1]) == to && (k >> 2 != 0) == mirror) return t;
	}
	return {};
}
}

float Turn::bearing(float yaw) const
{
	const float r = yaw * Pi / 180, x = std::sin(r), y = -std::cos(r);
	return std::atan2(a * x + b * y, -(c * x + d * y)) * 180 / Pi;
}
float Plan::middle(float x, float y) const
{
	const float u = x - Middle, v = y - Middle;
	if (broad == 1) return std::sqrt(u * u + v * v);
	const float s = std::sin(slant), c = std::cos(slant), a = (u * c + v * s) / broad, b = (v * c - u * s) * broad;
	return std::sqrt(a * a + b * b);
}

Plan::Plan()
{
	for (const auto& [x, y, r, top] : { Round{ -10, 34, 3.4f, 36 }, { -18, 27, 4.6f, 48 }, { -13, 12, 3.0f, 39 }, { -21, 8, 5.2f, 58 }, { -9, 2, 3.6f, 44 }, { -17, -8, 4.4f, 55 }, { -4, -11, 3.2f, 40 }, { -9, -24, 6.0f, 66 }, { 5, -20, 4.2f, 50 }, { 14, -28, 5.2f, 60 }, { 31, -13, 3.0f, 35 }, { 37, -21, 4.4f, 47 }, { 26, -24, 3.4f, 43 }, { 48, -17, 3.2f, 34 }, { 54, -31, 4.8f, 48 }, { -30, 20, 6.4f, 68 }, { -14, 47, 4.4f, 38 }, { -27, 42, 5.2f, 52 }, { -34, -6, 7.0f, 74 }, { 44, -40, 6.0f, 62 } })
		crags.push_back({ x, y, r, top, Folk::Kaya });
	for (const auto& [x, y, r, top] : { Round{ 143, -4, 3.4f, 31 }, { 146, 24, 3.0f, 23 }, { 118, -12, 3.0f, 27 }, { 131, -20, 3.8f, 36 }, { 154, 13, 4.0f, 34 }, { 151, 37, 3.4f, 24 }, { 110, -26, 3.6f, 33 }, { 146, -30, 5.0f, 46 }, { 163, -12, 4.8f, 44 }, { 141, 5, 2.0f, 20 }, { 168, 27, 4.6f, 36 }, { 160, 50, 4.2f, 28 }, { 178, 8, 6.0f, 50 }, { 126, -40, 5.4f, 52 }, { 170, -34, 6.4f, 60 }, { 186, 42, 6.2f, 44 }, { 139, 31, 1.9f, 16 } })
		crags.push_back({ x, y, r, top, Folk::Esin });
}

void Plan::draw(uint32_t seed)
{
	*this = Plan{};
	if (seed == 7) return;
	// Seeds next to each other have to begin far apart.
	uint32_t h = seed ^ 0x9E3779B9u; h = (h ^ h >> 16) * 0x85EBCA6Bu; h = (h ^ h >> 13) * 0xC2B2AE35u;
	Dice dice(h ^ h >> 16);
	hand = false; mould = dice.next() >> 12;
	auto between = [&](float a, float b) { return dice.between(a, b); };
	auto coin = [&](float p) { return dice.unit() < p; };

	// Who lives where. The drawing is laid on the map in one of eight ways; at the bay lives Akar, beyond the river, far from it and at the open sea the others. The sea of clouds cannot be beside the sea.
	const Point corners[4] = { { 128, 128 }, { 0, 128 }, { 0, 0 }, { 128, 0 } };         // Kor, Akar, Kaya, Esin in the drawing by hand
	const Point bayAt = corners[size_t(dice.below(4))];                                  // the dice are always thrown one by one: compilers do not agree on the order inside one call
	const Turn paper = carry(corners[1], bayAt, coin(.5f)).back();
	static const uint8_t ways[4][4] = { { 0, 1, 2, 3 }, { 2, 1, 0, 3 }, { 0, 1, 3, 2 }, { 3, 1, 0, 2 } };   // whose corner each folk takes
	const auto& way = ways[dice.below(4)];
	of.fill(paper);
	for (size_t f : { size_t(0), size_t(2), size_t(3) }) { of[f] = paper.then(carry(corners[way[f]], corners[f], way[f] != f && coin(.5f))); lives[way[f]] = Folk(f); }

	// The middle: a wide meadow, or a narrow one between the feet of the hills.
	meadow = between(19.5f, 31); slant = between(0, Pi); broad = between(1, meadow > 26 ? 1.12f : 1.34f);

	// The river: it comes in further to one side or the other, bends nearer to the meadow or further away, and winds.
	{
		const float in = between(-13, 8), belly = between(-7, 7), out = between(-6, 8), amp = between(0, 4.2f), wave = between(24, 42), phase = between(0, 2 * Pi);
		for (Point& p : river)
		{
			const Point away = (p - Point{ Middle, Middle }) * (1 / length(p - Point{ Middle, Middle }));
			p = p + Point{ in * smooth(42, 8, p[1]) + out * smooth(58, 82, p[1]), 0 } + away * (belly * smooth(14, 40, p[1]) * smooth(76, 56, p[1]));
		}
		std::vector<Point> fine(river.begin(), river.begin() + 4);
		float gone = 0;
		for (size_t i = 4; i + 1 < river.size(); ++i)
			for (int k = 0; k < 2; ++k)
			{
				const Point go = river[i + 1] - river[i], side = Point{ -go[1], go[0] } * (1 / length(go));
				gone += length(go) / 2;
				fine.push_back(river[i] + go * (float(k) / 2) + side * (amp * std::sin(phase + gone * 2 * Pi / wave) * smooth(0, 14, gone) * smooth(82, 70, river[i][1])));
			}
		fine.push_back(river.back());
		river = std::move(fine);
		wide = between(.85f, 1.35f);
		fords.clear();
		for (float y : { between(9, 19), between(33, 39), between(47, 54), between(64, 68) })
		{
			size_t i = 5;
			while (i + 2 < river.size() && river[i][1] < y) ++i;
			const Point go = river[i + 1] - river[i - 1], side = Point{ -go[1], go[0] } * (between(7.5f, 9) / length(go));
			fords.push_back({ river[i] + side, river[i] - side });
		}
	}

	// The bay, with one, two or three arms: one is always the mouth of the river.
	const Point mouth = river.back();
	bay = { { between(16, 25), between(97, 103), between(20, 27), between(15, 20) }, { between(38, 52), between(118, 125), between(19, 29), between(9, 15) }, { mouth[0] + 2, mouth[1] + 2, 7, 9 } };
	coast = between(121, 126); cape = between(92, 110);
	const int first = dice.below(3), more = dice.below(3);
	for (int k = 0; k < more; ++k)
		switch ((first + k) % 3)
		{
		case 0: { const float a = between(.62f, 1.05f), far = meadow * 1.05f + between(4, 9); arms.push_back({ { 34, 106 }, { Middle - std::sin(a) * far, Middle + std::cos(a) * far }, 7, between(3.2f, 4.6f) }); break; }          // towards the meadow
		case 1: arms.push_back({ { 44, 116 }, { between(64, 82), between(101, 112) }, 7, between(3, 4.4f) }); break;                                                                                                               // along the open sea
		default: arms.push_back({ { 12, 98 }, { between(8, 13), between(74, 80) }, 6, between(3, 4) }); break;                                                                                                                     // under the ice
		}
	ice = between(2.2f, 7.2f); iceFrom = between(80, 96);
	isles.clear();
	for (int tries = 0, n = 3 + dice.below(6); tries < 120 && int(isles.size()) < n; ++tries)
	{
		const Round i{ between(8, 62), between(88, 142), between(3.6f, 6.6f), between(1.4f, 2.4f) };
		const auto in = [&](const std::array<float, 4>& b) { return (1 - std::hypot((i.x - b[0]) / b[2], (i.y - b[1]) / b[3])) * std::min(b[2], b[3]); };
		if (std::max({ in(bay[0]), in(bay[1]), i.y - coast }) > i.r * .8f + 3 && std::none_of(river.begin(), river.end(), [&](const Point& o) { return length(o - Point{ i.x, i.y }) < i.r + 5; }) && std::none_of(isles.begin(), isles.end(), [&](const Round& o) { return std::hypot(o.x - i.x, o.y - i.y) < o.r + i.r + 4.5f; })) isles.push_back(i);
	}

	// The hills: higher or lower steps, closer or wider, with more or fewer folds.
	for (size_t f : { size_t(0), size_t(2), size_t(3) })
	{
		Terraces& t = terraces[f];
		const float tall = between(.78f, 1.3f), apart = between(.86f, 1.12f);
		t.reach += between(-5, 4); t.fold *= between(.75f, 1.4f); t.turns = float(7 + dice.below(6)); t.shift = between(0, 2 * Pi);
		for (size_t k = 0; k < 3; ++k) t.at[k] *= apart, t.up[k] *= tall * between(.88f, 1.12f);
	}
	Terraces &kor = terraces[0], &esin = terraces[3];
	const Point moved{ between(-9, 2), between(-12, 3) };
	kor.x += moved[0]; kor.y += moved[1]; high = between(24, 35);
	rim = std::atan2(Middle - kor.y, Middle - kor.x) + between(-.35f, .35f);
	for (Round& s : summits) s.x += moved[0] + between(-6, 6), s.y += moved[1] + between(-6, 6), s.r *= between(.85f, 1.15f), s.h *= between(.8f, 1.2f);

	// The dry canyon winds its own way, and the tables of rock stand beside it.
	{
		const float bend = between(-5.5f, 5.5f), more_ = between(-3, 3);
		for (size_t i = 0; i < gorge.size(); ++i) { const float t = float(i) / float(gorge.size() - 1); gorge[i] = gorge[i] + Point{ .67f, -.74f } * (bend * std::sin(Pi * t) + more_ * std::sin(2 * Pi * t)); }
		mesas.clear();
		for (int tries = 0, n = 4 + dice.below(4); tries < 160 && int(mesas.size()) < n; ++tries)
		{
			const float a = between(-.35f, 1.9f), far = between(3, 42), r = between(4.8f, 9);
			const Round m{ std::cos(a) * far, std::sin(a) * far, r, between(7, 12) + (far < 14 ? 3 : 0) };
			float near = 99;
			for (size_t i = 0; i + 1 < gorge.size(); ++i) for (float t : { 0.f, .5f, 1.f }) near = std::min(near, length(gorge[i] + (gorge[i + 1] - gorge[i]) * t - Point{ m.x, m.y }));
			// One walks around each of them: nothing is shut in between two tables, or between a table and the edge of the map.
			const auto edge = [&](float v) { return v > r * .4f && v < r + 6; };
			if (near > r + 7 && !edge(m.x) && !edge(m.y) && std::none_of(mesas.begin(), mesas.end(), [&](const Round& o) { return std::hypot(o.x - m.x, o.y - m.y) < o.r + m.r + 6; })) mesas.push_back(m);
		}
	}

	// The sea of clouds: how far it comes in, and the pillars that stand in it, two or three of them with a back of rock to the land.
	{
		cloud = { cloud.x + between(-3, 5), cloud.y + between(-5, 3), between(31, 41), between(42, 60) }; brink = between(119, 125.5f);
		const float top = 2 + esin.up[0] + esin.up[1] + esin.up[2];
		pillars.clear(); bridges.clear();
		auto stand = [&](float a, float far, float r, float high_) { const Round p{ cloud.x - std::cos(a) * far, cloud.y + std::sin(a) * far, r, high_ }; if (std::any_of(pillars.begin(), pillars.end(), [&](const Round& o) { return std::hypot(o.x - p.x, o.y - p.y) < o.r + p.r + 3; })) return false; pillars.push_back(p); return true; };
		const int n = 2 + dice.below(2);
		for (int k = 0; k < n; ++k)
		{
			const float a = (.32f + (float(k) + between(.15f, .85f)) * 1.05f / float(n)), r = between(5, 6.6f), far = cloud.r - r - between(4, 7), high_ = top + between(-1.5f, .5f);
			if (stand(a, far, r, high_)) bridges.push_back({ Point{ cloud.x - std::cos(a + .08f) * (cloud.r + 2), cloud.y + std::sin(a + .08f) * (cloud.r + 2) }, Point{ pillars.back().x, pillars.back().y } });
		}
		spans.clear();
		if (!pillars.empty()) spans.push_back({ Point{ cloud.x - std::cos(.75f) * (cloud.r + 1), cloud.y + std::sin(.75f) * (cloud.r + 1) }, Point{ pillars[0].x, pillars[0].y } });
		for (int k = 0; k < 5; ++k) { const float a = between(.2f, 3), far = between(4, cloud.r - 6), r = between(3, 6), high_ = top + between(-3, 5); stand(a, far, r, high_); }
	}
	for (size_t k = 1; k < pillars.size() && spans.size() < 3; ++k)
	{
		const Round &p = pillars[k], &o = *std::min_element(pillars.begin(), pillars.begin() + long(k), [&](const Round& a, const Round& b) { return std::hypot(a.x - p.x, a.y - p.y) < std::hypot(b.x - p.x, b.y - p.y); });
		const Point go = Point{ p.x - o.x, p.y - o.y } * (1 / std::hypot(p.x - o.x, p.y - o.y));
		if (std::hypot(p.x - o.x, p.y - o.y) < 26) spans.push_back({ Point{ o.x, o.y } + go * (o.r * .8f), Point{ p.x, p.y } - go * (p.r * .8f) });
	}
	for (Crag& c : crags) c.x += between(-4, 4), c.y += between(-4, 4), c.r *= between(.85f, 1.2f), c.top *= between(.85f, 1.2f);
	// Rock stands around the valley and in the sea, but not in the river, on the fire mountain or on the map.
	std::erase_if(crags, [&](const Crag& c)
	{
		const Point m = of[size_t(c.folk)].back().at(c.x, c.y), d = paper.at(m[0], m[1]), k = of[size_t(Folk::Kor)].at(m[0], m[1]);
		return std::max(std::fabs(m[0] - 64), std::fabs(m[1] - 64)) < 64 + c.r || std::hypot(k[0] - terraces[0].x, k[1] - terraces[0].y) < 44 || std::any_of(river.begin(), river.end(), [&](const Point& r) { return std::fabs(r[0] - d[0]) < c.r + 9 && std::fabs(r[1] - d[1]) < 16; });
	});
	std::erase_if(crags, [&](const Crag& c) { return c.folk == Folk::Esin && std::any_of(pillars.begin(), pillars.end(), [&](const Round& p) { return std::hypot(c.x - p.x, c.y - p.y) < c.r + p.r + 1; }); });

	pools.push_back({ 42, 80, 2.2f, 0, Folk::Akar }); pools.push_back({ 97, 45, 2.1f, 0, Folk::Esin });          // no land with a single place to drink
	for (Pool& p : pools) p.x += between(-6, 6), p.y += between(-6, 6), p.r *= between(.85f, 1.25f);
	ramps.clear();

	// What one does not see at once has dice of its own, so that the shapes above stay as they are whatever comes here.
	Dice still(mould * 7919u + 13);
	auto some = [&](float a, float b) { return still.between(a, b); };
	vents.clear();
	for (int k = 0, n = 2 + still.below(3); k < n; ++k) { const float a = rim + some(-1.1f, 1.1f), far = some(28, 44); vents.push_back({ kor.x + std::cos(a) * far, kor.y + std::sin(a) * far }); }
	for (float& s : soil) s = some(.86f, 1.16f);
	// The wind comes down the pass of the river, up over the cliffs, across the ice or from the open sea.
	const float ways_[] = { 270, 270, 315, 180, 90 }, from = ways_[still.below(5)] + some(-20, 20), r = from * Pi / 180;
	const Turn lay = paper.back();
	year.from = std::fmod(std::atan2(lay.c * std::cos(r) + lay.d * std::sin(r), lay.a * std::cos(r) + lay.b * std::sin(r)) * 180 / Pi + 360, 360.f);
	year.steady = some(.4f, .8f); year.wind = some(.28f, .66f); year.snow = some(.2f, .9f); year.dry = some(.1f, .85f); year.frost = some(.3f, .75f);
}

uint32_t seedOf(std::string_view word)
{
	while (!word.empty() && uint8_t(word.front()) <= 32) word.remove_prefix(1);
	while (!word.empty() && uint8_t(word.back()) <= 32) word.remove_suffix(1);
	if (!word.empty() && word.size() < 10 && std::all_of(word.begin(), word.end(), [](char c) { return c >= '0' && c <= '9'; }))
	{
		uint32_t n = 0;
		for (char c : word) n = n * 10 + uint32_t(c - '0');
		return n;
	}
	uint32_t h = 2166136261u;
	for (char c : word) h = (h ^ uint8_t(c >= 'A' && c <= 'Z' ? c + 32 : c)) * 16777619u;
	return h;
}
}
