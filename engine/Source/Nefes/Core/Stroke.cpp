#include "Stroke.h"
#include <algorithm>
#include <cmath>

namespace nefes
{
const char* const ShapeIds[5] = { "none", "line", "circle", "wave", "zigzag" };
Shape shapeOf(std::string_view id) { for (int i = 1; i < 5; ++i) if (id == ShapeIds[i]) return Shape(i); return Shape::None; }

constexpr int N = 64;                      // points every stroke is brought to
static float gap(Spot a, Spot b) { return std::hypot(a.x - b.x, a.y - b.y); }
/** N points equally far apart, a little smoothed: a quick hand and a slow one leave the same. Empty: nothing was drawn. */
static std::vector<Spot> even(const std::vector<Spot>& in)
{
	std::vector<float> to{ 0 };
	for (size_t i = 1; i < in.size(); ++i) to.push_back(to.back() + gap(in[i - 1], in[i]));
	if (in.size() < 2 || to.back() <= 0) return {};
	std::vector<Spot> p, out;
	size_t s = 1;
	for (int i = 0; i < N; ++i)
	{
		const float at = to.back() * float(i) / float(N - 1);
		while (s + 1 < in.size() && to[s] < at) ++s;
		const float d = to[s] - to[s - 1], k = d > 0 ? std::clamp((at - to[s - 1]) / d, 0.f, 1.f) : 0;
		p.push_back({ in[s - 1].x + (in[s].x - in[s - 1].x) * k, in[s - 1].y + (in[s].y - in[s - 1].y) * k });
	}
	for (int i = 0; i < N; ++i) { const Spot a = p[size_t(std::max(i - 1, 0))], b = p[size_t(i)], c = p[size_t(std::min(i + 1, N - 1))]; out.push_back({ (a.x + b.x * 2 + c.x) / 4, (a.y + b.y * 2 + c.y) / 4 }); }
	return out;
}
/** What can be measured on a stroke. */
struct Look { float straight = 0, round = 0, closed = 9, sharp = 0; int turns = 0; };
static Look measure(const std::vector<Spot>& drawn)
{
	Look l;
	const std::vector<Spot> p = even(drawn);
	if (p.empty()) return l;
	float length = 0, bent = 0, bends = 0, wide = 0;
	for (size_t i = 1; i < N; ++i) length += gap(p[i - 1], p[i]);
	// How much it bends at a point, seen `r` points to each side: near for corners, far for the way it goes round.
	auto bend = [&](size_t i, size_t r) { const float ax = p[i].x - p[i - r].x, ay = p[i].y - p[i - r].y, bx = p[i + r].x - p[i].x, by = p[i + r].y - p[i].y; return std::atan2(ax * by - ay * bx, ax * bx + ay * by); };
	for (size_t i = 7; i + 7 < N; i += 7) { const float t = bend(i, 7); bent += t; bends += std::abs(t); }
	for (const Spot& a : p) for (const Spot& b : p) wide = std::max(wide, gap(a, b));
	l.straight = gap(p.front(), p.back()) / length;
	l.closed = gap(p.front(), p.back()) / wide;
	l.round = bends > 0 && std::abs(bent) / bends > .75f ? std::abs(bent) : 0;
	// To and fro across the way it takes: how often it turns back, and whether at a corner or in a bow.
	const float ux = (p.back().x - p.front().x) / std::max(gap(p.front(), p.back()), 1e-6f), uy = (p.back().y - p.front().y) / std::max(gap(p.front(), p.back()), 1e-6f), least = wide * .07f;
	auto off = [&](size_t i) { return (p[i].y - p.front().y) * ux - (p[i].x - p.front().x) * uy; };
	size_t top = 0; int way = 0; float corners = 0;
	for (size_t i = 1; i < N; ++i)
	{
		const float d = off(i) - off(top);
		if (!way) { if (std::abs(d) > least) way = d > 0 ? 1 : -1, top = i; }
		else if (d * float(way) > 0) top = i;
		else if (std::abs(d) > least)
		{
			// A corner is as sharp from near as from far; a bow looks flat from near.
			const float near = std::abs(bend(std::clamp<size_t>(top, 3, N - 4), 3)), all = std::abs(bend(std::clamp<size_t>(top, 6, N - 7), 6));
			corners += all > 0 ? near / all : 0; ++l.turns;
			way = -way; top = i;
		}
	}
	l.sharp = l.turns ? corners / float(l.turns) : 0;
	return l;
}
static bool passes(Shape want, const Look& l)
{
	switch (want)
	{
	case Shape::Line: return l.straight > .84f;
	case Shape::Circle: return l.round > 3.8f && l.closed < .62f;           // three quarters of the way round is round enough
	case Shape::Wave: return l.turns >= 2 && l.straight > .2f && l.straight <= .96f && l.sharp < .9f;
	case Shape::Zigzag: return l.turns >= 2 && l.straight > .12f && l.straight <= .96f && l.sharp > .72f;
	default: return false;
	}
}
bool passesFor(Shape want, const std::vector<Spot>& drawn) { return passes(want, measure(drawn)); }
Shape looksLike(const std::vector<Spot>& drawn)
{
	const Look l = measure(drawn);
	if (l.turns >= 2 && l.straight <= .96f && !passes(Shape::Circle, l)) return l.sharp > .81f ? Shape::Zigzag : Shape::Wave;
	for (const Shape s : { Shape::Circle, Shape::Line }) if (passes(s, l)) return s;
	return Shape::None;
}
std::vector<Spot> example(Shape s, int n)
{
	std::vector<Spot> all;
	for (int i = 0; i < n; ++i)
	{
		const float k = float(i) / float(n - 1), a = k * 6.2832f;
		if (s == Shape::Line) all.push_back({ k * 2 - 1, .5f - k });
		else if (s == Shape::Circle) all.push_back({ std::sin(a) * .8f, -std::cos(a) * .8f });
		else if (s == Shape::Wave) all.push_back({ k * 2 - 1, std::sin(a * 2) * -.4f });
		else if (s == Shape::Zigzag) { const float z = k * 4, f = z - std::floor(z); all.push_back({ k * 2 - 1, (int(z) & 1 ? 1 - f * 2 : f * 2 - 1) * -.5f }); }
	}
	return all;
}
}
