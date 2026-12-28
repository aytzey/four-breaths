#include "UI/NefesValley.h"
#include <algorithm>
#include <cmath>

using namespace nefes;
namespace valley
{
namespace
{
// The land seen from the south, from above at an angle. One sheet is 1920 x 1080 of these units.
constexpr float Wide = 1920, High = 1080, Kx = 9.2f, Ky = 5.0f, Kz = 6.4f, MidX = 960, MidY = 606;
constexpr float Fine = .4f, FromX = -44, FromY = -30, ToX = 172, ToY = 158;     // the grid of heights, in tiles

struct Tone { float r, g, b; };
constexpr Tone Paper{ .955f, .918f, .838f }, InkTone{ .20f, .155f, .15f };
/** What each folk's land is washed with; the last one is the meadow. */
constexpr Tone Wash[5] = { { .60f, .505f, .475f }, { .735f, .82f, .815f }, { .865f, .73f, .525f }, { .885f, .845f, .72f }, { .735f, .765f, .575f } };
constexpr Tone Water{ .44f, .60f, .665f }, Distance{ .63f, .69f, .735f };

float mix(float a, float b, float t) { return a + (b - a) * t; }
Tone mix(Tone a, Tone b, float t) { return { mix(a.r, b.r, t), mix(a.g, b.g, t), mix(a.b, b.b, t) }; }
float smooth(float a, float b, float x) { x = std::clamp((x - a) / (b - a), 0.f, 1.f); return x * x * (3 - 2 * x); }
/** Several waves of the same noise, about -1 to 1. */
float cloud(float x, float y, uint32_t seed) { return noise(x, y, seed) * .55f + noise(x * 1.6f - y * 1.3f, x * 1.3f + y * 1.6f, seed + 1) * .28f + noise(x * 1.2f + y * 4.1f, y * 1.2f - x * 4.1f, seed + 2) * .17f; }
/** How far paint reached from the edge of the sheet, in units of it: the edge is ragged and bare. */
float reached(float u, float v) { return std::min({ u - 96, Wide - 96 - u, (v - 40) * 1.2f, (High - 118 - v) * 1.1f }) + cloud(u / 210 + 3, v / 210, 903) * 74 + noise(u / 27 + v / 60, v / 27, 904) * 6; }
/** The paper itself: fibres, a little age toward the corners, folded once each way. */
Tone bareAt(float u, float v)
{
	const float fibre = noise(u / 2.3f + v / 9, v / 1.7f, 901) * .009f + noise(u / 60, v / 45, 902) * .010f;
	const float fold = .022f * smooth(5, 0, std::fabs(u - Wide / 3)) + .022f * smooth(5, 0, std::fabs(u - Wide * 2 / 3)) + .022f * smooth(4, 0, std::fabs(v - High / 2)) - .012f * smooth(26, 5, std::fabs(u - Wide / 3 - 14)) - .012f * smooth(26, 5, std::fabs(u - Wide * 2 / 3 - 14));
	const float old = .055f * smooth(.72f, 1.25f, std::hypot(u / Wide * 2 - 1, v / High * 2 - 1)) + fold;
	return { Paper.r + fibre - old, Paper.g + fibre - old * 1.15f, Paper.b + fibre * 1.2f - old * 1.5f };
}
uint8_t byte(float k) { return uint8_t(std::clamp(k, 0.f, 1.f) * 255 + .5f); }
/** The colour of a crown, by the plant; nothing for what is no tree. */
const Tone* crown(const std::string& mesh)
{
	static const std::pair<const char*, Tone> All[] = { { "ladin", { .31f, .41f, .36f } }, { "karacam", { .29f, .37f, .32f } }, { "ardic", { .40f, .47f, .36f } }, { "mese", { .50f, .53f, .31f } }, { "hus", { .66f, .65f, .42f } }, { "hurma", { .74f, .47f, .27f } }, { "ginkgo", { .82f, .66f, .30f } }, { "bambu", { .52f, .60f, .38f } }, { "kamelya", { .63f, .25f, .24f } } };
	for (const auto& [name, tone] : All) if (mesh.find(name) != std::string::npos) return &tone;
	return nullptr;
}

struct Grid
{
	int w, h;
	std::vector<float> z, shore;         // metres; tiles to the nearest shore, below 0 in the water
	std::vector<std::array<float, 5>> lives;     // whose land, soft at the edges
	float at(const std::vector<float>& of, float x, float y) const
	{
		const float i = std::clamp((x - FromX) / Fine, 0.f, float(w) - 1.001f), j = std::clamp((y - FromY) / Fine, 0.f, float(h) - 1.001f);
		const int a = int(i), b = int(j); const float u = i - float(a), v = j - float(b);
		const float* p = &of[size_t(b) * size_t(w) + size_t(a)];
		return mix(mix(p[0], p[1], u), mix(p[w], p[w + 1], u), v);
	}
};
/** Tiles to the nearest place where `is` holds, by two sweeps. */
std::vector<float> away(const std::vector<uint8_t>& is, int w, int h)
{
	std::vector<float> d(is.size());
	for (size_t i = 0; i < is.size(); ++i) d[i] = is[i] ? 0.f : 1e4f;
	auto step = [&](int x, int y, int dx, int dy, float far) { if (x + dx >= 0 && x + dx < w && y + dy >= 0 && y + dy < h) { float& m = d[size_t(y) * size_t(w) + size_t(x)]; m = std::min(m, d[size_t(y + dy) * size_t(w) + size_t(x + dx)] + far); } };
	for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) { step(x, y, -1, 0, Fine); step(x, y, 0, -1, Fine); step(x, y, -1, -1, Fine * 1.414f); step(x, y, 1, -1, Fine * 1.414f); }
	for (int y = h - 1; y >= 0; --y) for (int x = w - 1; x >= 0; --x) { step(x, y, 1, 0, Fine); step(x, y, 0, 1, Fine); step(x, y, 1, 1, Fine * 1.414f); step(x, y, -1, 1, Fine * 1.414f); }
	return d;
}
float down(float y, float z) { return MidY + (y - 64) * Ky - z * Kz; }
/** The sea of clouds has no floor. */
float floor_(float z) { return std::max(z, -3.f); }
}

Spot on(const Land& land, float x, float y) { return { (MidX + (x - 64) * Kx) / Wide, down(y, floor_(land.natural(x, y))) / High }; }

static Sheet draw(const Land& land, int w, int h, const Share& share)
{
	const float unit = Wide / float(w);
	Grid g{ int((ToX - FromX) / Fine) + 1, int((ToY - FromY) / Fine) + 1, {}, {}, {} };
	const size_t cells = size_t(g.w) * size_t(g.h);
	g.z.resize(cells);
	share(g.h, [&](int j) { for (int i = 0; i < g.w; ++i) g.z[size_t(j) * size_t(g.w) + size_t(i)] = land.natural(FromX + float(i) * Fine, FromY + float(j) * Fine); });
	{
		std::vector<uint8_t> wet(cells), dry(cells);
		for (size_t i = 0; i < cells; ++i) wet[i] = g.z[i] < .05f, dry[i] = !wet[i];
		const std::vector<float> toWater = away(wet, g.w, g.h), toLand = away(dry, g.w, g.h);
		g.shore.resize(cells);
		for (size_t i = 0; i < cells; ++i) g.shore[i] = toWater[i] - toLand[i];
	}
	// Whose land it is, washed out over some tiles.
	std::array<std::vector<float>, 5> lives;
	share(5, [&](int f)
	{
		std::vector<float> a(land.region.size()), b(a.size());
		for (size_t i = 0; i < a.size(); ++i) a[i] = int(land.region[i]) == f;
		constexpr int R = 4;
		for (int turn = 0; turn < 4; ++turn)
		{
			for (int y = 0; y < MapSize; ++y) for (int x = 0; x < MapSize; ++x) { float s = 0; for (int k = -R; k <= R; ++k) s += a[Land::at(turn & 1 ? x : std::clamp(x + k, 0, MapSize - 1), turn & 1 ? std::clamp(y + k, 0, MapSize - 1) : y)]; b[Land::at(x, y)] = s / (2 * R + 1); }
			a.swap(b);
		}
		lives[size_t(f)] = std::move(a);
	});
	auto livesAt = [&](int f, float x, float y)
	{
		x = std::clamp(x, 0.f, MapSize - 1.01f); y = std::clamp(y, 0.f, MapSize - 1.01f);
		const int i = int(x), j = int(y); const std::vector<float>& a = lives[size_t(f)];
		return mix(mix(a[Land::at(i, j)], a[Land::at(i + 1, j)], x - float(i)), mix(a[Land::at(i, j + 1)], a[Land::at(i + 1, j + 1)], x - float(i)), y - float(j));
	};

	// What each point of the sheet shows: a place of the land, found column by column from the front to the back.
	const size_t all = size_t(w) * size_t(h);
	std::vector<float> back(all, -1e3f);
	struct Rim { float row, front, gap; };          // where the land in front ends, and how far behind it the next begins
	std::vector<std::vector<Rim>> rims(static_cast<size_t>(w));
	share(w, [&](int c)
	{
		const float x = 64 + (float(c) * unit + unit / 2 - MidX) / Kx;
		float top = float(h), frontY = ToY, wasY = ToY, wasS = down(ToY, floor_(g.at(g.z, x, ToY))) / unit;
		for (float y = ToY; y > FromY; y -= .2f)
		{
			const float s = down(y, floor_(g.at(g.z, x, y))) / unit;
			if (s < top)
			{
				for (int r = std::min(int(std::ceil(top)) - 1, h - 1); r >= std::max(0, int(std::ceil(s))); --r) back[size_t(r) * size_t(w) + size_t(c)] = wasS > s ? mix(y, wasY, std::clamp((float(r) - s) / std::max(wasS - s, .01f), 0.f, 1.f)) : y;
				if (frontY - y > .75f && top < float(h)) rims[size_t(c)].push_back({ top, frontY, frontY - y });
				top = s; frontY = y;
			}
			wasY = y; wasS = s;
		}
	});
	auto backAt = [&](int c, int r) { return back[size_t(std::clamp(r, 0, h - 1)) * size_t(w) + size_t(std::clamp(c, 0, w - 1))]; };

	Sheet out{ w, h, std::vector<uint8_t>(all * 4, 255) };
	std::vector<Tone> page(all);
	const uint32_t seed = land.seed;
	// The mouth of the fire mountain.
	float fireX = 0, fireY = 0, fires = 0;
	for (int y = 0; y < MapSize; ++y) for (int x = 0; x < MapSize; ++x) if (land.ground[Land::at(x, y)] == Ground::Lav) fireX += float(x) + .5f, fireY += float(y) + .5f, ++fires;
	if (fires > 0) fireX /= fires, fireY /= fires;
	const float smokeU = MidX + (fireX - 64) * Kx, smokeV = down(fireY, land.heightAt(fireX, fireY)) - 34;
	share(h, [&](int r)
	{
		for (int c = 0; c < w; ++c)
		{
			const float u = (float(c) + .5f) * unit, v = (float(r) + .5f) * unit;
			Tone t = bareAt(u, v);
			const float edge = reached(u, v), wetness = smooth(0, 74, edge), rim = smooth(0, 6, edge) * smooth(30, 7, edge);
			const float y = backAt(c, r), x = 64 + (u - MidX) / Kx, north = smooth(-10, -23, y);
			if (wetness <= 0) { page[size_t(r) * size_t(w) + size_t(c)] = t; continue; }
			// Mountains nobody has been to: three washes, one behind the other.
			if (north > 0)
				for (int k = 0; k < 3; ++k)
				{
					const float n = 1 - std::fabs(noise(u / (150 - float(k) * 22) + float(k) * 9, 3, seed + 20 + uint32_t(k)));
					const float top = 142 + float(k) * 26 - (n * n * 62 + noise(u / 38, 5, seed + 30 + uint32_t(k)) * 9 + noise(u / 11, 6, seed + 40) * 2.5f), in = v - top;
					const float k1 = smooth(-.8f, .8f, in) * smooth(105, 0, in) * (.26f + .12f * float(k)) * wetness * north;
					t = { t.r * mix(1, Distance.r, k1), t.g * mix(1, Distance.g, k1), t.b * mix(1, Distance.b, k1) };
				}
			if (y > FromY + 1 && north < 1)
			{
				const float here = wetness * (1 - north), z = g.at(g.z, x, y), shore = g.at(g.shore, x, y);
				const float dx = g.at(g.z, x + .5f, y) - g.at(g.z, x - .5f, y), dy = g.at(g.z, x, y + .5f) - g.at(g.z, x, y - .5f), steep = std::sqrt(dx * dx + dy * dy);
				const float outside = std::max({ -x, x - MapSize, -y, y - MapSize, 0.f });
				const float blot = cloud(u / 150, v / 110, seed + 5), grit = noise(u / 3.1f, v / 3.1f, 905) * .5f + noise(u / 1.6f, v / 1.6f, 906) * .5f;
				float pool = 9;
				for (const Pool& p : land.pools) pool = std::min(pool, std::hypot(x - p.x, y - p.y) - p.r + .35f);
				Tone paint{ 0, 0, 0 };
				float strong = 0, rock = 1;
				if (z < .05f && land.abyss(x, y) > -2.5f)
				{
					// The sea of clouds: bare paper, with the curls of it in thin blue.
					const float curl = cloud(u / 170, v / 62, seed + 7) * 2.6f, line = std::fabs(curl - std::floor(curl) - .5f);
					paint = Distance; strong = .08f + .32f * smooth(.07f, .0f, line) + .15f * smooth(.5f, .0f, line); rock = 0;
				}
				else if (z < .05f || pool < 0)
				{
					// Water: deeper away from the shore, and lines of the brush that follow it.
					const float off = (z < .05f ? -shore : -pool) + noise(u / 24, v / 24, seed + 8) * .3f;
					paint = Water; strong = .40f + .32f * smooth(0, 10, off) + blot * .18f + .34f * smooth(.5f, .05f, off); rock = 0;
					for (const float k : { 1.4f, 2.7f, 4.4f }) strong += (.24f - k * .035f) * smooth(.2f, .04f, std::fabs(off - k)) * smooth(-.3f, .3f, noise(u / 46, v / 46, seed + 9));
				}
				else
				{
					const float wx = x + cloud(u / 60, v / 60, seed + 10) * 5, wy = y + cloud(u / 60, v / 60, seed + 11) * 5;
					float sum = 0;
					for (int f = 0; f < 5; ++f) { const float k = livesAt(f, wx, wy); paint.r += Wash[f].r * k; paint.g += Wash[f].g * k; paint.b += Wash[f].b * k; sum += k; }
					paint = { paint.r / sum, paint.g / sum, paint.b / sum };
					strong = .70f + blot * .42f;
					// Light from the upper left, in two soft steps.
					const float shade = dx * .6f + dy * .8f + noise(u / 16, v / 16, seed + 12) * .14f;
					strong += .20f * smooth(.10f, .34f, shade) + .30f * smooth(.75f, 1.15f, shade) - .26f * smooth(-.05f, -.5f, shade);
					// Ice is bare paper with blue in its shade; high and far ground turns pale.
					const float ice = smooth(-1, 1.5f, land.glacier(x, y)); rock = 1 - .82f * ice;
					paint = mix(paint, Tone{ .70f, .82f, .87f }, ice); strong = mix(strong, .22f + .66f * smooth(.1f, .9f, shade) + blot * .12f, ice);
					paint = mix(paint, Distance, std::clamp(smooth(9, 34, z) * .25f + smooth(0, 36, outside) * .8f, 0.f, 1.f) * (1 - ice));
				}
				strong = std::clamp(strong + grit * .06f, 0.f, 1.35f) * here + rim * .20f;
				t = { t.r * mix(1, paint.r, strong), t.g * mix(1, paint.g, strong), t.b * mix(1, paint.b, strong) };
				// Walls of rock: strokes of a half dry brush, downward.
				const float wall = smooth(.8f, 2.4f, steep) * here * rock * (1 - .55f * smooth(0, 30, outside));
				if (wall > 0)
				{
					const float lean = u + noise(u / 34, v / 34, seed + 13) * 9, stroke = smooth(-.05f, .5f, noise(lean / 3.1f, v / 26, seed + 14)) * smooth(-.7f, .2f, noise(u / 26, v / 15, seed + 15)), fine = smooth(.1f, .5f, noise(lean / 1.4f, v / 13, seed + 18));
					t = mix(t, Tone{ t.r * .52f, t.g * .46f, t.b * .46f }, wall * std::min(1.f, .22f + .50f * stroke + .22f * fine));
				}
			}
			page[size_t(r) * size_t(w) + size_t(c)] = t;
		}
	});

	// Ridges: where the land behind begins further away than the land in front ends. Ink on the edge, mist above it.
	std::vector<float> ink(all, 0.f), mist(all, 0.f);
	share(w, [&](int c)
	{
		const float u = float(c) * unit;
		for (const auto& [row, front, gap] : rims[size_t(c)])
		{
			const int r = int(row);
			const float x = 64 + (u - MidX) / Kx, outside = std::max({ -x, x - MapSize, -front, 0.f });
			const float hand = .66f + .5f * noise(u / 41, front / 6, seed + 16), bold = std::max(0.f, smooth(.75f, 8, gap) * hand * (1 - .6f * smooth(0, 40, outside)) * (1 - .8f * smooth(-1, 1.5f, land.glacier(x, front))) * (1 - smooth(-12, -22, front)));
			const float thick = (.7f + 1.5f * bold) / unit;
			for (int k = -int(thick * 2) - 1; k <= int(thick * 2) + 1; ++k) if (r + k >= 0 && r + k < h) { float& i = ink[size_t(r + k) * size_t(w) + size_t(c)]; i = std::max(i, std::min(1.f, 2.2f * bold) * (.35f + .6f * bold) * smooth(thick + .9f, thick * .25f, std::fabs(float(r + k) + .5f - row))); }
			const float rise = (18 + 92 * smooth(1, 16, gap)) / unit, veil = .20f + .74f * smooth(1.2f, 13, gap);
			for (int k = 1; k < int(rise) && r - k >= 0; ++k)
			{
				float& m = mist[size_t(r - k) * size_t(w) + size_t(c)];
				m = std::max(m, veil * smooth(rise, 0, float(k)));
			}
		}
	});
	// The mist drifts to the sides, the ink a little: no column stands out.
	auto drift = [&](std::vector<float>& of, int far, int turns)
	{
		for (int turn = 0; turn < turns; ++turn)
			share(h, [&](int r)
			{
				std::vector<float> line(of.begin() + long(r) * w, of.begin() + long(r + 1) * w);
				float s = 0; int n = 0;
				for (int k = 0; k < std::min(far, w); ++k) s += line[size_t(k)], ++n;
				for (int c = 0; c < w; ++c)
				{
					if (c + far < w) s += line[size_t(c + far)], ++n;
					if (c - far - 1 >= 0) s -= line[size_t(c - far - 1)], --n;
					of[size_t(r) * size_t(w) + size_t(c)] = s / float(n);
				}
			});
	};
	drift(mist, int(16 / unit), 2);
	drift(ink, 1, 1);

	share(h, [&](int r)
	{
		for (int c = 0; c < w; ++c)
		{
			const size_t i = size_t(r) * size_t(w) + size_t(c);
			const float u = float(c) * unit, v = float(r) * unit, here = smooth(0, 60, reached(u, v));
			// Mist stands behind every ridge and lies in long banks over the low ground.
			const float bank = .52f * smooth(.16f, .62f, cloud(u / 330, v / 58, seed + 19)) * here;
			page[i] = mix(page[i], Paper, std::max(std::min(mist[i], .94f) * (.78f + .22f * noise(u / 60, v / 18, seed + 17)), bank));
			page[i] = mix(page[i], InkTone, std::min(ink[i], .90f) * here * (1 - bank));
			// The mountain breathes: a glow, and smoke that leans with the wind.
			if (fires > 0)
			{
				const float up = (smokeV - v) / 230, lean = smokeU + up * up * 150 + cloud(up * 2.2f, 4, seed + 50) * 60 * up, wide = 10 + 56 * up;
				if (up > -.03f && up < 1.2f)
				{
					const float in = smooth(1, .1f, std::fabs(u - lean + noise(u / 17, v / 17, seed + 51) * 10 * up) / wide) * smooth(1.2f, .25f, up) * smooth(-.03f, .05f, up) * (.62f + .38f * cloud(u / 40, v / 34, seed + 52)) * here;
					page[i] = mix(page[i], Tone{ .46f, .40f, .40f }, in * .86f);
				}
				const float glow = smooth(1, 0, std::hypot((u - smokeU) / 30, (v - smokeV - 6) / 15)) * here;
				page[i] = mix(page[i], Tone{ .80f, .27f, .13f }, glow * .85f);
			}
		}
	});
	// Small things with the tip of the brush. A stroke goes over what is there, softer at its rim; one hidden by a ridge is left out.
	auto dab = [&](float u, float v, float a, float b, Tone tone, float k)
	{
		for (int r = std::max(0, int((v - b - 1) / unit)); r <= std::min(h - 1, int((v + b + 1) / unit)); ++r)
			for (int c = std::max(0, int((u - a - 1) / unit)); c <= std::min(w - 1, int((u + a + 1) / unit)); ++c)
			{
				const float q = std::hypot((float(c) * unit - u) / a, (float(r) * unit - v) / b) + noise(float(c) * unit / 2.7f, float(r) * unit / 2.7f, 907) * .22f;
				Tone& t = page[size_t(r) * size_t(w) + size_t(c)];
				t = mix(t, tone, k * smooth(1.05f, .62f, q));
			}
	};
	auto seen = [&](float x, float y, float u, float v) { return reached(u, v) > 34 && std::fabs(backAt(int(u / unit), int(v / unit)) - y) < 1.6f && x > 0; };
	for (const Stream& f : land.streams)
		for (size_t i = 0; i + 1 < f.line.size(); ++i)
			for (int k = 0; k < 12; ++k)
			{
				const float x = mix(f.line[i][0], f.line[i + 1][0], float(k) / 12), y = mix(f.line[i][1], f.line[i + 1][1], float(k) / 12), u = MidX + (x - 64) * Kx, v = down(y, land.heightAt(x, y));
				if (seen(x, y, u, v)) dab(u, v, 1.7f + f.width * (1 + .6f * noise(x, y, seed + 21)), 1.3f + f.width, Tone{ .40f, .55f, .62f }, .26f);
			}
	// Tufts of grass, three strokes each, where the meadow and the slopes are soft.
	for (int j = 0; j < 90; ++j)
		for (int i = 0; i < 130; ++i)
		{
			const float a = noise(float(i) * 3.3f, float(j) * 3.7f, seed + 60), x = float(i) - 1 + a * 1.4f, y = float(j) * 1.45f + noise(float(i) * 3.9f, float(j) * 3.1f, seed + 61) * 1.6f;
			if (!Land::inside(int(x), int(y)) || cloud(x / 9, y / 9, seed + 62) < .24f || a > .45f) continue;
			const Ground ground = land.ground[Land::at(int(x), int(y))];
			if (ground == Ground::Kaya || ground == Ground::Lav || ground == Ground::Buz || land.wet(int(x), int(y))) continue;
			const float u = MidX + (x - 64) * Kx, v = down(y, land.heightAt(x, y));
			if (!seen(x, y, u, v)) continue;
			Tone tone = page[size_t(v / unit) * size_t(w) + size_t(u / unit)]; tone = { tone.r * .66f, tone.g * .68f, tone.b * .62f };
			for (int k = -1; k <= 1; ++k) dab(u + float(k) * 2.1f, v - 1.6f + .6f * float(k * k), .75f, 2.6f, tone, .55f);
		}
	std::vector<const Plant*> grove;
	for (const Plant& p : land.plants) if (crown(p.mesh)) grove.push_back(&p);
	std::sort(grove.begin(), grove.end(), [](const Plant* a, const Plant* b) { return a->y < b->y; });
	for (const Plant* p : grove)
	{
		const float u = MidX + (p->x - 64) * Kx, v = down(p->y, land.heightAt(p->x, p->y)), own = noise(p->x * 3.1f, p->y * 3.7f, 908), size = 4.5f * std::clamp(p->size, .6f, 1.5f) * (1 + .4f * own), veil = 1 - .75f * std::min(1.f, mist[size_t(std::clamp(int(v / unit), 0, h - 1)) * size_t(w) + size_t(std::clamp(int(u / unit), 0, w - 1))]);
		if (!seen(p->x, p->y, u, v)) continue;
		const float lit = 1 + .13f * noise(p->x * 2.3f, p->y * 2.9f, 909); const Tone of = *crown(p->mesh), tone{ of.r * lit, of.g * lit, of.b * lit }, dark{ tone.r * .58f, tone.g * .55f, tone.b * .58f };
		if (p->mesh.find("ladin") != std::string::npos || p->mesh.find("karacam") != std::string::npos)
			for (int k = 0; k < 4; ++k) dab(u, v - size * (.5f + float(k) * .62f), size * (1 - float(k) * .23f), size * .42f, k & 1 ? tone : dark, .72f * veil);
		else if (p->mesh.find("kamelya") != std::string::npos) dab(u, v - 1, 1.5f, 1.2f, tone, .75f * veil);
		else
		{
			dab(u, v - size * .5f, .7f, size * .7f, InkTone, .6f * veil);
			dab(u + size * .2f, v - size * 1.25f, size, size * .72f, dark, .62f * veil);
			dab(u - size * .25f, v - size * 1.55f, size * .82f, size * .62f, tone, .85f * veil);
			dab(u + size * .5f, v - size * 1.7f, size * .5f, size * .4f, tone, .7f * veil);
		}
	}
	for (size_t i = 0; i < all; ++i) { out.bgra[i * 4] = byte(page[i].b); out.bgra[i * 4 + 1] = byte(page[i].g); out.bgra[i * 4 + 2] = byte(page[i].r); }
	return out;
}
Sheet bare(int w, int h, const Share& share)
{
	Sheet out{ w, h, std::vector<uint8_t>(size_t(w) * size_t(h) * 4, 255) };
	share(h, [&](int r) { for (int c = 0; c < w; ++c) { const Tone t = bareAt((float(c) + .5f) * Wide / float(w), (float(r) + .5f) * High / float(h)); uint8_t* p = &out.bgra[(size_t(r) * size_t(w) + size_t(c)) * 4]; p[0] = byte(t.b); p[1] = byte(t.g); p[2] = byte(t.r); } });
	return out;
}
/** Painted half as big again and laid down smaller, so that no line has steps. */
Sheet paint(const Land& land, int w, int h, const Share& share)
{
	const Sheet big = draw(land, w * 3 / 2, h * 3 / 2, share);
	Sheet out{ w, h, std::vector<uint8_t>(size_t(w) * size_t(h) * 4, 255) };
	share(h, [&](int r)
	{
		// Two of the small points lie on three of the big ones: weights 2, 1 or 1, 2.
		const size_t a = size_t(r / 2) * 3 + size_t(r & 1), va = r & 1 ? 1 : 2;
		for (int c = 0; c < w; ++c)
			for (size_t k = 0; k < 3; ++k)
			{
				const size_t b = size_t(c / 2) * 3 + size_t(c & 1), vb = c & 1 ? 1 : 2, W = size_t(big.w);
				auto p = [&](size_t y, size_t x) { return size_t(big.bgra[(y * W + x) * 4 + k]); };
				out.bgra[(size_t(r) * size_t(w) + size_t(c)) * 4 + k] = uint8_t((va * (vb * p(a, b) + (3 - vb) * p(a, b + 1)) + (3 - va) * (vb * p(a + 1, b) + (3 - vb) * p(a + 1, b + 1)) + 4) / 9);
			}
	});
	return out;
}
}
