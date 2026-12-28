#ifdef NEFES_TESTS
#include "Village.h"
#include "../Cistern.h"
#include "../Lives.h"

static int def() { return D.building("kor_sarnic"); }
static const BuildingDef& tank() { return D.buildings[size_t(def())]; }
/** Free ground around the hearth where a cistern would be fed like this; -1: none. */
static int spotFor(const Town& t, auto&& good)
{
	for (int r = 5; r < 45; ++r) for (int y = t.land.hearthY - r; y <= t.land.hearthY + r; ++y) for (int x = t.land.hearthX - r; x <= t.land.hearthX + r; x += y == t.land.hearthY - r || y == t.land.hearthY + r ? 1 : 2 * r)
		if (const std::string no = Land::inside(x, y) ? t.mayPlace(def(), x, y, 0) : "outside"; (no.empty() || no.starts_with("No water")) && good(feedOf(t, tank(), x, y, 0))) return int(Land::at(x, y));
	return -1;
}
static int stand(Town& t, int at)
{
	// A loft that becomes a cistern: the verb refuses one far from water, an old save may still have it.
	WANT(t.place(D.building("kor_isli"), at % MapSize, at / MapSize, 0).empty());
	t.buildings.back().def = def(); t.buildings.back().built = 1; t.buildings.back().done = true;
	return t.buildings.back().id;
}
static float level(const Town& t, int id) { return lies(t, id, D.good("su")); }
/** So many days of filling and nothing else: nobody could have walked. */
static void fill(Town& t, double days) { for (double end = t.day + days; t.day < end; t.day += 1 / 24.) cisternsHour(t); }

int main(int, char** a)
{
	D = readData(a[1]);
	C.read(D);
	Town t = village();
	const int far = spotFor(t, [](const Feed& f) { return !f.enough(); }), near = spotFor(t, [](const Feed& f) { return f.stream() && f.way < 4; }), wide = spotFor(t, [](const Feed& f) { return f.stream() && f.way > 9; }), slope = spotFor(t, [](const Feed& f) { return !f.stream() && f.enough(); });
	WANT(far >= 0 && near >= 0 && wide >= 0 && slope >= 0);

	// The place decides.
	WANT(t.mayPlace(def(), far % MapSize, far / MapSize, 0) == "No water reaches this place. Build it by the stream, or at the foot of a slope.");
	WANT(t.mayPlace(def(), near % MapSize, near / MapSize, 0).empty() && t.mayPlace(def(), slope % MapSize, slope / MapSize, 0).empty());
	WANT(cisternHint(t, def(), near % MapSize, near / MapSize, 0).starts_with("Fills from the stream in ") && cisternHint(t, def(), slope % MapSize, slope / MapSize, 0).starts_with("Rain and snow only"));
	WANT(cisternHint(t, D.building("kor_ev1"), near % MapSize, near / MapSize, 0).empty());

	// It fills by itself, faster the nearer it is; frost stops the channel, and what is in it stays.
	auto after = [&](int at, double day, double days, float had = 0)
	{
		Town u = t; u.day = day;
		const int id = stand(u, at);
		if (had > 0) put(u, D.good("su"), had, middleOf(u, id), id);
		fill(u, days);
		return level(u, id);
	};
	const float by = after(near, 6, 1), off = after(wide, 6, 1), full = after(near, 6, 9);
	printf("after a day in summer: %.1f loads by the stream, %.1f at the end of a long channel; after nine days %.1f of %d\n", by, off, full, tank().room);
	WANT(by > 2 * off && off > .5f && std::fabs(full - float(tank().room)) < .1f);
	double cold = 16; while (cold < 19 && (weatherAt(7, cold).cold < .55f || weatherAt(7, cold + .25).cold < .55f || weatherAt(7, cold + .5).cold < .55f)) cold += .05;
	WANT(cold < 19 && std::fabs(after(near, cold, .5, 5) - 5) < .01f);
	{
		Town u = t; u.day = cold;
		const int id = stand(u, near);
		put(u, D.good("su"), 5, middleOf(u, id), id);
		const std::vector<std::string> says = cisternSays(u, *u.building(id));
		WANT(says.size() == 3 && says[0].starts_with("Water for the whole town for ") && says[1].starts_with("The channel from the stream is frozen"));
	}

	// What one has caught doesn't come to the next one down the hill.
	{
		Town u = t;
		const Feed one = feedOf(u, tank(), slope % MapSize, slope / MapSize, 0);
		int above = -1;
		for (int i : one.above) if (const int x = i % MapSize, y = i / MapSize; above < 0 && (x < slope % MapSize - 2 || x > slope % MapSize + 2 || y < slope / MapSize - 2 || y > slope / MapSize + 2)) if (const std::string no = u.mayPlace(def(), x, y, 0); no.empty() || no.starts_with("No water")) above = i;
		WANT(above >= 0);
		stand(u, above);
		WANT(feedOf(u, tank(), slope % MapSize, slope / MapSize, 0).above.size() < one.above.size());
	}

	// One from an old save that stands far from water stays, and lives on what falls from the sky.
	{
		Town u = t; u.day = 6;
		const int id = stand(u, far);
		WANT(cisternSays(u, *u.building(id))[1].starts_with("Rain and snow only"));
		fill(u, 20);
		WANT(level(u, id) > .5f);
	}

	// While the stream is frozen to the bottom nobody draws from it: with a cistern the town still drinks.
	double shut = 0;
	uint32_t seed = 0;
	for (uint32_t s = 1; s < 400 && !seed; ++s) for (double d = 15; d < 20 && !seed; d += 1 / 24.) { bool all = true; for (int k = 0; k < 10 && all; ++k) all = !streamOpen(weatherAt(s, d + k / 24., 2).cold); if (all) seed = s, shut = d; }
	WANT(seed > 0);
	auto dry = [&](bool has)
	{
		Town u;
		u.start(D, C, seed, Folk::Kor, 0, 2);
		WANT(u.place(D.building("ocak"), u.land.hearthX, u.land.hearthY, 0).empty());
		u.buildings.back().built = 1; u.buildings.back().done = true;
		u.day = shut;
		if (has) { const int at = spotFor(u, [](const Feed& f) { return f.stream(); }), id = stand(u, at); put(u, D.good("su"), 16, middleOf(u, id), id); }
		for (Person& p : u.people) p.body.watered = .25f;
		for (int m = 0; m < 10 * 60; ++m) u.tick(1. / 1440);
		float sum = 0;
		for (const Person& p : u.people) sum += p.body.watered / float(u.people.size());
		return sum;
	};
	const float with = dry(true), without = dry(false);
	printf("after ten hours of a frozen stream they have drunk %.2f with a cistern, %.2f without\n", with, without);
	WANT(with > without + .15f);
	return Wrong != 0;
}
#endif
