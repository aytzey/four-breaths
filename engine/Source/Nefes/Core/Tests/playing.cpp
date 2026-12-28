#ifdef NEFES_TESTS
// The story in the true town: somebody who does what is asked, with goods the town has really made. Only what the workshop would make comes out of the air.
// playing data: one town to the last chapter. playing data 5: the first five.
#define main townlife
#include "townlife.cpp"
#undef main
#include <map>

struct Player
{
	Town& t;
	Bot bot{ t };
	std::map<int, double> since;                                           // wish -> the day it was first seen
	std::set<int> busy, asked;                                             // this hour: workplaces with an order, goods looked after

	bool affords(int d, int depth)
	{
		bool pay = true;
		for (const Amount& a : D.buildings[size_t(d)].cost) if (t.store[size_t(a.good)] < a.n) pay = false, order(a.good, depth);
		return pay;
	}
	/** Sees that somebody makes this good, and all it is made of. */
	void order(int good, int depth = 0)
	{
		if (depth > 6 || !asked.insert(good).second) return;
		const auto recipe = [&](int d) { const auto& r = D.buildings[size_t(d)].recipes; for (size_t k = 0; k < r.size(); ++k) for (const Amount& o : r[k].out) if (o.good == good) return int(k); return -1; };
		const Building* at = nullptr;
		for (const Building& b : t.buildings) if (const int k = recipe(b.def); k >= 0 && t.def(b).jobs && !busy.count(b.id) && (!at || (at->recipe != recipe(at->def) && b.recipe == k))) at = &b;
		if (at)
		{
			const int id = at->id, k = recipe(at->def);
			busy.insert(id);
			for (const Amount& a : t.def(*at).recipes[size_t(k)].in) if (t.store[size_t(a.good)] < a.n) order(a.good, depth + 1);
			if (t.building(id)->recipe != k) t.setRecipe(id, k);
			return;
		}
		for (int d = 0; d < int(D.buildings.size()); ++d) if (t.openBuildings[size_t(d)] && D.buildings[size_t(d)].jobs && recipe(d) >= 0)
		{
			if (std::count_if(t.buildings.begin(), t.buildings.end(), [&](const Building& b) { return b.def == d; }) < 3 + int(t.people.size()) / 50 && affords(d, depth + 1)) bot.build(d);
			return;
		}
	}
	/** After half a day at the bench. */
	void craft(const Wish& w)
	{
		Item i;
		i.id = t.nextId++; i.blueprint = std::max(0, w.blueprint); i.quality = std::max(60.f, w.quality); i.traits = w.traits; i.name = C.blueprints[size_t(i.blueprint)].name;
		Substance s; s.compound = w.compound; i.parts.push_back(s);
		t.items.push_back(i);
		storyEvent(t, "made", i.id);
	}
	/** One shadow of the notebook a day, the oldest first. */
	void solve()
	{
		int next = -1;
		for (int i = 0; i < int(C.compounds.size()); ++i) if (!t.foundCompounds[size_t(i)] && C.hinted(i, t.bond) && (next < 0 || C.compounds[size_t(i)].bond < C.compounds[size_t(next)].bond)) next = i;
		if (next >= 0) t.foundCompounds[size_t(next)] = 1, storyEvent(t, "compound", next);
	}
	void hour()
	{
		busy.clear(); asked.clear();
		bool saving = false;
		for (const Wish& w : std::vector<Wish>(t.wishes))
		{
			if (w.building >= 0 && !storyCan(t, w) && !affords(w.building, 0)) saving = true;
			for (const Amount& a : w.goods) if (D.goods[size_t(a.good)].compound < 0 && t.store[size_t(a.good)] < a.n) order(a.good);
		}
		if (!saving || int(t.hour()) % 4 == 0) bot.think();
		if (t.day > 2.5 && !bot.first.count(def("iskele"))) bot.build(def("iskele"));
		for (const Wish& w : std::vector<Wish>(t.wishes))
		{
			const bool rested = t.day - since.emplace(w.id, t.day).first->second > .5;
			if (!storyCan(t, w))
			{
				if (w.building >= 0 && w.near == 0) bot.build(w.building);
				else if (w.near > 0)
				{
					const Building* h = t.building(t.person(w.person)->home); const Person* o = t.person(w.other); const Building* k = o ? t.building(o->home) : h;
					if (h && k) put(t, w.building >= 0 ? w.building : def("kaya_direk"), (h->x + k->x) / 2.f, (h->y + k->y) / 2.f);
				}
				else if (rested && (w.blueprint >= 0 || !w.traits.empty() || w.compound >= 0)) craft(w);
				else if (rested) for (const Amount& a : w.goods) if (D.goods[size_t(a.good)].compound >= 0) t.store[size_t(a.good)] = std::max(t.store[size_t(a.good)], a.n);
			}
			if (!storyCan(t, w)) continue;
			int item = -1;
			for (const Item& i : t.items) if (i.building < 0 && i.person < 0 && storyFits(t, w, i)) item = i.id;
			WANT(t.fulfil(w.id, item).empty());
		}
	}
};
#ifndef NEFES_PLAYER_ONLY
int main(int argc, char** a)
{
	D = readData(a[1]); C.read(D);
	for (uint32_t seed = 1, last = argc > 2 ? uint32_t(std::atoi(a[2])) : 1; seed <= last; ++seed)
	{
		Town t;
		t.start(D, C, seed);
		Player player{ t };
		put(t, def("zanaat"));
		std::map<int, double> far;                                         // what only visitors bring -> the last day somebody did
		for (const char* id : { "kehribar", "gok_demiri", "safran", "altin", "ay_tasi" }) far[D.good(id)] = 0;
		std::set<int> read, pieces, matters;
		std::map<int, int> lessons;                                        // day -> how many things were asked for the first time
		std::printf("seed %u: chapters on day", seed);
		for (int m = 0, chapter = 1; m < 60 * 1440 && t.chapter < 6; ++m)
		{
			t.tick(1. / 1440); t.notices.clear();
			if (m == 600) { Wish first; first.blueprint = C.blueprint("fener"); player.craft(first); }
			if (m % 1440 == 900) player.solve();
			if (m % 60 == 30 && t.hour() > 7 && t.hour() < 22) player.hour();
			if (t.chapter != chapter) chapter = t.chapter, std::printf(" %.0f", t.day);
			if (t.visitor.here) for (const Amount& x : t.visitor.brings) if (far.count(x.good)) far[x.good] = t.day;
			for (auto& [g, day] : far) if (t.day - day > 24) std::printf("\nnobody has brought %s since day %.0f", D.goods[size_t(g)].id.c_str(), day), ++Wrong, day = t.day;
			for (const Wish& w : t.wishes) if (read.insert(w.id).second)
			{
				if (w.blueprint >= 0)
				{
					const Blueprint& b = C.blueprints[size_t(w.blueprint)];
					if (b.bond > t.bondWith(b.folk)) std::printf("\n%s asks for %s too early", w.key.c_str(), b.id.c_str()), ++Wrong;
					lessons[int(t.day)] += pieces.insert(w.blueprint).second;
				}
				int c = w.compound;
				for (const Amount& x : w.goods) if (D.goods[size_t(x.good)].compound >= 0) c = D.goods[size_t(x.good)].compound;
				if (c >= 0) lessons[int(t.day)] += matters.insert(c).second;
			}
		}
		int most = 0, all = 0;
		for (const auto& [day, n] : lessons) most = std::max(most, n), all += n;
		std::printf(", %zu people, joy %.0f; %d things asked for the first time, %d on one day\n", t.people.size(), t.calm(), all, most);
		WANT(most <= 3 && all > .6 * t.day && all < 1.5 * t.day);
		if (t.chapter < 6) for (const Wish& w : t.wishes) std::printf("  open since day %.0f: %s, %s\n", w.born, w.key.c_str(), w.need.c_str());
		WANT(t.chapter == 6);
	}
	return Wrong != 0;
}
#endif
#endif
