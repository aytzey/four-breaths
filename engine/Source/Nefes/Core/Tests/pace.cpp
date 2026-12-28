#ifdef NEFES_TESTS
// The game at the pace of a hand: somebody who needs ten seconds to put up a house and fifteen to read a letter, who errs at the bench and follows its hints. Three characters.
// pace data: the goals that matter most, in a few seconds. tools/pace.sh: the tables of docs/ZANAAT.md, "Pace", ten real hours of eight valleys.
// pace data <hurries|builds|crafts> <hours> <first seed> <last seed> [log]
#define main townlife
#include "townlife.cpp"
#undef main
#include <functional>
#include <map>

/** Seconds are real ones. A day is 360 of them at 1x; the bench, the notebook, letters and barter stop the clock (UI/NefesHud.cpp). */
struct Kind
{
	const char* name;
	float read, hand;                                                      // a letter; one building
	int go, wait;                                                          // the speed while busy, and while there is nothing to do but wait
	float rest, stay;                                                      // between two visits to the bench nobody asked for; how long one lasts
	float look;                                                            // looking on after something was built
	int pretty;                                                            // decorations it would like for every ten people
	float again;                                                           // how much later it tries once more what did not work
};
static const Kind Kinds[3] = { { "hurries", 7, 7, 2, 4, 900, 100, 2, 1, 200 }, { "builds", 16, 11, 1, 2, 1200, 90, 25, 5, 500 }, { "crafts", 15, 10, 1, 2, 200, 170, 8, 2, 240 } };
static const char* const Families[12] = { "stone", "metal", "clay", "glass", "wood", "fiber", "bone or hide", "leaf or flower", "resin", "water", "salt", "food" };

struct News { double at; char what; std::string name; };                   // b building, t technique, p blueprint: they opened; c compound; v visitor, l letter, h chapter, f festival, u union, s source, k a calling was taught; not counted as new: m first of its blueprint, w wish, M masterpiece
struct Minute { int wishes = 0, riddles = 0, build = 0, make = 0, people = 0; float joy = 0, bond = 0; double bored = 0, day = 0; };
struct Asked { std::string key; double at, wait = -1; };                   // a wish that could not be met when it came; wait: how long, -1: still

struct Human
{
	const Kind& k;
	Town t;
	Bot bot{ t };
	Dice dice;
	double real = 0, bench = -1e9, traded = -1, looked = 0, boredom = 0;
	std::vector<News> news;
	std::vector<Minute> minutes;
	std::vector<Asked> hard;
	std::map<int, size_t> hardest;                                         // wish -> its place in `hard`
	std::map<int, double> since, tried;                                    // wish -> when it could first be granted; what did not work -> when
	std::map<int, double> ordered;                                         // good -> the day it was last seen after
	std::map<int, int> lacking;                                            // good -> how often in a row
	std::set<std::string> read;                                            // letters and wishes known
	std::set<int> unions, made;
	std::vector<uint8_t> b, p, q, c;
	int chapter = 1;
	std::vector<Notice> mail;
	struct Guess { std::vector<Amount> mix; std::vector<Step> steps; int tries = 0; };
	std::map<int, Guess> thoughts;                                         // compound -> how far it has got with that riddle

	Human(const Kind& kind, uint32_t seed) : k(kind), dice(seed * 977 + 13) { t.start(D, C, seed); b = t.openBuildings; p = t.openBlueprints; q = t.openTechniques; c = t.foundCompounds; see(); }
	bool chance(float x) { return dice.unit() < x; }
	void tell(char what, const std::string& name) { news.push_back({ real, what, name }); }

	// ---- time
	void see()
	{
		for (size_t i = 0; i < b.size(); ++i) if (!b[i] && t.openBuildings[i]) b[i] = 1, tell('b', D.buildings[i].name);
		for (size_t i = 0; i < q.size(); ++i) if (!q[i] && t.openTechniques[i]) q[i] = 1, tell('t', C.techniques[i].name);
		for (size_t i = 0; i < p.size(); ++i) if (!p[i] && t.openBlueprints[i]) p[i] = 1, tell('p', C.blueprints[i].name);
		for (size_t i = 0; i < c.size(); ++i) if (!c[i] && t.foundCompounds[i]) c[i] = 1, tell('c', C.compounds[i].name);
		if (t.chapter != chapter) chapter = t.chapter, tell('h', "chapter " + std::to_string(chapter));
		for (const Building& o : t.buildings) if (o.done && o.unity != Union::None && unions.insert(int(o.unity)).second) tell('u', UnionIds[int(o.unity)]);
		for (Notice& n : t.notices)
		{
			const std::string first = n.title + n.text.substr(0, 40);
			if (n.kind == Notice::Letter && n.title.find("Evening letter") == std::string::npos && n.title != D.file("story")["chapters"][size_t(chapter - 1)]["title"].str() && read.insert(first).second) tell('l', n.title);
			if (n.kind == Notice::Visitor && read.insert(first).second) tell('v', n.title);
			if (n.kind == Notice::Festival && read.insert(first).second) tell('f', n.title);
			if (n.kind == Notice::Source) tell('s', n.title);
			if (n.kind == Notice::Called) tell('k', n.title);
			if (n.kind == Notice::WishNew && read.insert("w" + t.wishes.back().key).second) tell('w', n.title);
			if (n.kind == Notice::Letter || n.kind == Notice::WishNew) mail.push_back(std::move(n));
		}
		t.notices.clear();
	}
	/** Real seconds go by. `speed` 0: a page is open that stops the clock. */
	void spend(double s, int speed)
	{
		for (; s > 1e-6; s -= 1)
		{
			const double one = std::min(s, 1.);
			real += one;
			if (speed) t.tick(one * speed / 360);
			see();
			if (minutes.size() * 60 < real) sample();
		}
	}
	void hand(float s) { spend(s * dice.between(.7f, 1.5f), k.go); }
	void page(float s) { spend(s * dice.between(.7f, 1.4f), 0); }
	void sample()
	{
		Minute m;
		m.wishes = int(t.wishes.size()); m.people = int(t.people.size()); m.joy = t.calm(); m.bond = t.bondWith(Folk::Ortak); m.bored = boredom; m.day = t.day; boredom = 0;
		for (size_t i = 0; i < C.compounds.size(); ++i) m.riddles += !t.foundCompounds[i] && C.hinted(int(i), t.bond);
		for (size_t i = 0; i < D.buildings.size(); ++i) m.build += t.openBuildings[i] && !t.builtBefore[i];
		for (size_t i = 0; i < C.blueprints.size(); ++i) m.make += t.openBlueprints[i] && !made.count(int(i));
		minutes.push_back(m);
		for (Asked& x : hard) if (x.wait < 0 && std::none_of(t.wishes.begin(), t.wishes.end(), [&](const Wish& w) { return hardest.count(w.id) && &hard[hardest[w.id]] == &x; })) x.wait = real - x.at;
		// Whether what is asked for can be had at all.
		for (const Wish& w : t.wishes)
		{
			const auto h = hardest.find(w.id);
			if (h == hardest.end() ? !since.emplace(-w.id, real).second : hard[h->second].wait >= 0 || minutes.size() % 3) continue;
			if (const bool can = within(w); h != hardest.end()) { if (can) hard[h->second].wait = real - hard[h->second].at; }
			else if (!can) hardest[w.id] = hard.size(), hard.push_back({ w.key, real });
		}
	}

	// ---- what can be had
	/** Goods that lie in the store, that open workplaces make out of such goods, and finds of which the hands know all the steps. */
	std::vector<uint8_t> had()
	{
		std::vector<uint8_t> has(D.goods.size(), 0);
		for (size_t g = 0; g < has.size(); ++g) has[g] = t.store[g] >= 4;
		const auto can = [&](const std::vector<Amount>& v) { return std::all_of(v.begin(), v.end(), [&](const Amount& a) { return has[size_t(a.good)]; }); };
		for (bool more = true; more;)
		{
			more = false;
			const auto get = [&](int g) { if (!has[size_t(g)]) has[size_t(g)] = 1, more = true; };
			for (size_t i = 0; i < D.buildings.size(); ++i) if (t.openBuildings[i] && can(D.buildings[i].cost)) for (const Recipe& r : D.buildings[i].recipes) if (can(r.in)) for (const Amount& a : r.out) get(a.good);
			for (const Compound& x : C.compounds) if (can(x.sample.mix) && std::all_of(x.sample.steps.begin(), x.sample.steps.end(), [&](const Step& s) { return t.openTechniques[size_t(s.technique)]; })) get(x.good);
		}
		return has;
	}
	bool within(const Wish& w)
	{
		if (storyCan(t, w)) return true;
		const std::vector<uint8_t> has = had();
		for (const Amount& a : w.goods) if (t.store[size_t(a.good)] < a.n && !has[size_t(a.good)]) return false;
		if (w.building >= 0) for (const Amount& a : D.buildings[size_t(w.building)].cost) if (t.store[size_t(a.good)] < a.n && !has[size_t(a.good)]) return false;
		if (w.compound >= 0 && !has[size_t(C.compounds[size_t(w.compound)].good)]) return false;
		if (w.blueprint < 0) return true;
		std::vector<Substance> pool;
		for (size_t g = 0; g < has.size(); ++g)
			if (const Substance s = has[g] ? C.begin(D, { { int(g), 1 } }) : Substance{}; !s.empty())
			{
				pool.push_back(s);
				for (int i = 0; i < int(C.techniques.size()); ++i) for (int hard_ = 1; hard_ <= 3 && t.openTechniques[size_t(i)]; ++hard_) if (Outcome o = C.apply(s, { i, hard_ }); o.possible) pool.push_back(std::move(o.after));
			}
		float quality = 0;
		for (const Slot& s : C.blueprints[size_t(w.blueprint)].slots)
		{
			float top = -1;
			for (const Substance& x : pool) top = std::max(top, C.fits(x, s));
			if (top < 0) return false;
			quality += top / float(C.blueprints[size_t(w.blueprint)].slots.size());
		}
		return quality >= w.quality;
	}

	// ---- the town
	/** What the wishes still need of a good, and the building that is saved for. */
	int goal = -1;                                                         // a building it would like next
	float kept(int g)
	{
		float n = storyAsks(t, g);
		if (goal >= 0) for (const Amount& a : D.buildings[size_t(goal)].cost) if (a.good == g) n = std::max(n, a.n);
		return n;
	}
	bool affords(int d, bool asked)
	{
		for (const Amount& a : D.buildings[size_t(d)].cost) if (t.store[size_t(a.good)] < a.n + (asked ? 0 : kept(a.good) - (d == goal ? a.n : 0))) return false;
		return true;
	}
	bool build(int d, float x = -1, float y = -1)
	{
		const int id = put(t, d, x, y);
		if (id < 0) return false;
		hand(k.hand);
		if (D.buildings[size_t(d)].kind != "sus" && chance(k.look > 20 ? .9f : .4f)) bot.path(id), hand(7);
		spend(k.look, k.go);
		if (d == goal) goal = -1;
		return true;
	}
	/** One thing that brings this good nearer: another recipe, a workplace, or what that one costs. */
	bool supply(int good, int depth = 0)
	{
		if (depth > 5) return false;
		if (const auto o = ordered.find(good); o != ordered.end() && t.day - o->second < .4) return false;
		// Asked for again and again although somebody makes it: it is eaten up elsewhere, so another one is needed.
		int& again = lacking[good];
		again = ordered.count(good) && t.day - ordered[good] < 3 ? again + 1 : 0;
		ordered[good] = t.day;
		const auto recipe = [&](int d) { const auto& r = D.buildings[size_t(d)].recipes; for (size_t i = 0; i < r.size(); ++i) for (const Amount& o : r[i].out) if (o.good == good) return int(i); return -1; };
		Building* other = nullptr;
		int makers = 0, empty = 0;
		for (Building& o : t.buildings)
			if (const int r = recipe(o.def); r >= 0 && t.def(o).jobs)
			{
				++makers, empty += o.done && o.people.empty();
				if (o.recipe != r) { if (const auto& now = t.def(o).recipes; !other && (o.recipe < 0 || o.says.find("Waiting for") == 0 || t.store[size_t(now[size_t(o.recipe)].out[0].good)] >= 10 + kept(now[size_t(o.recipe)].out[0].good))) other = &o; continue; }
				for (const Amount& a : t.def(o).recipes[size_t(r)].in) if (t.store[size_t(a.good)] < a.n && supply(a.good, depth + 1)) return true;
				if (again < 4) return false;                               // somebody is at it
			}
		const bool late = again >= 4;
		if (late) again = 0;
		if (other) { t.setRecipe(other->id, recipe(other->def)); hand(6); return true; }
		for (int d = 0; d < int(D.buildings.size()); ++d)
			if (t.openBuildings[size_t(d)] && D.buildings[size_t(d)].jobs && recipe(d) >= 0)
			{
				if (empty || makers >= (late ? 4 : 2) + int(t.people.size()) / 40) return false;
				if (affords(d, true)) return build(d);
				for (const Amount& a : D.buildings[size_t(d)].cost) if (t.store[size_t(a.good)] < a.n && supply(a.good, depth + 1)) return true;
				return false;
			}
		return false;
	}
	bool pays(int d) { for (const Amount& a : D.buildings[size_t(d)].cost) if (t.store[size_t(a.good)] < a.n + (d == goal ? 0 : kept(a.good) - a.n) && supply(a.good)) return true; return false; }
	/** Where two breaths would meet, if this stood there. */
	bool meet(int d)
	{
		int x = -1, y = -1;
		float near = 1e9f;
		for (int i = 0; i < 900; ++i)
		{
			const int a = 40 + dice.below(55), e = 40 + dice.below(55);
			const float far = std::hypot(a - 64.f, e - 68.f);
			if (far < near && t.guess(d, a, e, 0).unity != Union::None && t.guess(d, a, e, 0).wanted && t.mayPlace(d, a, e, 0).empty()) near = far, x = a, y = e;
		}
		if (x < 0) return false;
		hand(12);
		return build(d, x + 1.5f, y + 1.5f);
	}
	bool homes()
	{
		int free = 0, waiting = 0;
		for (int f = 0; f < 4; ++f) free += t.homesFree(Folk(f));
		for (const Building& o : t.buildings) if (!o.done && t.def(o).kind == "ev") free += t.def(o).homes;
		for (const Person& o : t.people) waiting += o.home < 0;
		if (free - waiting >= 3 || t.people.size() > 140) return false;
		for (int i = 0; i < 4; ++i)
		{
			const int f = bot.turn++ % 4;
			for (const char* size : { "_konak", "_ev2", "_ev1" }) if (const int d = def((std::string(FolkIds[f]) + size).c_str()); t.openBuildings[size_t(d)] && affords(d, true)) return build(d);
		}
		return supply(D.good("odun")) || supply(D.good("tas"));
	}
	/** A kind of building it has not had yet. */
	bool fresh()
	{
		std::vector<int> all;
		for (int d = 0; d < int(D.buildings.size()); ++d)
			if (const BuildingDef& o = D.buildings[size_t(d)]; t.openBuildings[size_t(d)] && !t.builtBefore[size_t(d)] && o.kind != "anit" && o.id != "ambar" && std::none_of(t.buildings.begin(), t.buildings.end(), [&](const Building& x) { return x.def == d; })) all.push_back(d);
		if (all.empty()) return false;
		if (goal < 0 || std::find(all.begin(), all.end(), goal) == all.end()) goal = all[size_t(dice.below(int(all.size())))];
		// Nobody puts up workplaces for which there is no hand.
		int open = 0, hands = 0;
		for (const Building& o : t.buildings) open += t.def(o).jobs - (t.def(o).jobs ? int(o.people.size()) : 0);
		for (const Person& o : t.people) hands += o.look != 2 && o.job < 0;
		for (int d : all) if ((d == goal || chance(.3f)) && (!D.buildings[size_t(d)].jobs || open <= hands || t.people.size() < 9) && affords(d, d == goal && t.wishes.size() < 3)) return D.buildings[size_t(d)].wants != Union::None && chance(.7f) && meet(d) ? true : build(d);
		return pays(goal);
	}
	bool decorate()
	{
		int all = 0;
		for (const Building& o : t.buildings) all += t.def(o).kind == "sus";
		if (all * 10 >= int(t.people.size()) * k.pretty + (k.pretty > 3 ? 30 : 0)) return false;
		std::vector<int> can;
		for (int d = 0; d < int(D.buildings.size()); ++d) if (t.openBuildings[size_t(d)] && D.buildings[size_t(d)].kind == "sus" && affords(d, false)) can.push_back(d);
		if (can.empty()) return false;
		const Building& by = t.buildings[size_t(dice.below(int(t.buildings.size())))];
		return build(can[size_t(dice.below(int(can.size())))], by.x + 2.f, by.y + 4.f);
	}
	bool mend()
	{
		if (real - looked < 60) return false;
		looked = real;
		int napping = 0;
		for (const Building& o : std::vector<Building>(t.buildings))
		{
			if (o.says.find("Waiting for") == 0 && o.recipe >= 0) for (const Amount& a : t.def(o).recipes[size_t(o.recipe)].in) if (t.store[size_t(a.good)] < a.n && supply(a.good)) return true;
			if (o.says.find("The shelves are full") == 0)
			{
				++napping;
				const auto& r = t.def(o).recipes;
				for (size_t i = 0; i < r.size(); ++i) if (int(i) != o.recipe && t.store[size_t(r[i].out[0].good)] < t.room(r[i].out[0].good) * .4f && chance(.6f)) { t.setRecipe(o.id, int(i)); hand(6); return true; }
			}
		}
		return napping > 3 && affords(def("ambar"), false) && build(def("ambar"));
	}
	bool barter()
	{
		if (!t.visitor.here || traded == t.visitor.leaves) return false;
		traded = t.visitor.leaves;
		std::vector<Amount> gives, takes;
		float worth = 0, ours = 0;
		for (const Amount& a : t.visitor.brings) if (t.store[size_t(a.good)] < 12) takes.push_back(a), worth += a.n * D.goods[size_t(a.good)].value;
		const auto lay = [&](int g, float most, float times)
		{
			const float v = D.goods[size_t(g)].value * times, n = std::min(std::floor(std::max(0.f, t.store[size_t(g)] - kept(g)) * most), std::ceil((worth - ours) / v));
			if (n > 0) gives.push_back({ g, n }), ours += n * v;
		};
		for (const Amount& a : t.visitor.wants) if (ours < worth) lay(a.good, .8f, 1.5f);
		for (size_t g = 0; g < t.store.size() && ours < worth; ++g) if (t.store[g] > 20 && std::none_of(gives.begin(), gives.end(), [&](const Amount& a) { return a.good == int(g); })) lay(int(g), .5f, 1);
		while (!takes.empty() && ours < worth) { Amount& a = takes.back(); worth -= D.goods[size_t(a.good)].value; if (--a.n < 1) takes.pop_back(); }
		page(40);
		if (!takes.empty()) t.barter(gives, takes);
		return true;
	}

	// ---- the bench
	double left = 0, idle = 0;                                             // of this visit; since there was something to do
	void work(float s) { s *= dice.between(.7f, 1.5f); left -= s; spend(s, 0); }
	int any(const std::function<bool(int)>& suits)
	{
		std::vector<int> all;
		for (int g = 0; g < int(D.goods.size()); ++g) if (D.goods[size_t(g)].bench && !D.goods[size_t(g)].family.empty() && t.seenGoods[size_t(g)] && suits(g)) all.push_back(g);
		return all.empty() ? -1 : all[size_t(dice.below(int(all.size())))];
	}
	int skill() { std::vector<int> all; for (int i = 0; i < int(C.techniques.size()); ++i) if (t.openTechniques[size_t(i)]) all.push_back(i); return all[size_t(dice.below(int(all.size())))]; }
	/** Reads the riddle again, with this much luck for each of its words. */
	Guess think(int i, float luck)
	{
		const Compound& x = C.compounds[size_t(i)];
		Guess g;
		for (size_t s = 0; s < x.of.size(); ++s)
		{
			const auto fits = [&](int good) { const Compound::Share& w = x.of[s]; return w.goods.empty() ? bool(w.families >> int(std::find(FamilyIds, FamilyIds + 12, D.goods[size_t(good)].family) - FamilyIds) & 1) : std::find(w.goods.begin(), w.goods.end(), good) != w.goods.end(); };
			const int good = chance(luck) ? any(fits) : any([&](int o) { return !fits(o); });
			if (good < 0) continue;
			const float n = float(x.of[s].min >= .5f || x.of.size() == 1 ? 2 + dice.below(2) : 1);
			if (std::none_of(g.mix.begin(), g.mix.end(), [&](const Amount& a) { return a.good == good; })) g.mix.push_back({ good, n });
		}
		for (const Compound::Move& m : x.moves)
		{
			if (chance((1 - luck) / 3)) continue;                          // overlooked
			g.steps.push_back({ chance(luck) ? m.technique : skill(), chance(luck) ? m.lo + dice.below(m.hi - m.lo + 1) : 1 + dice.below(3) });
		}
		return g;
	}
	/** Does what the line under the stone says. False: it says nothing one could do. */
	bool follow(Guess& g, const std::string& s)
	{
		const auto says = [&](const std::string& w) { return !w.empty() && s.find(w) != std::string::npos; };
		for (int i = 0; i < int(C.techniques.size()); ++i)
		{
			const Technique& e = C.techniques[size_t(i)];
			if (says("still needs " + e.miss)) { g.steps.push_back({ i, 2 }); return true; }
			if (says("needed " + e.miss)) { g.steps.insert(g.steps.begin() + dice.below(int(g.steps.size())), { i, 2 }); return true; }
			if (says(e.more) || says(e.less)) { for (Step& o : g.steps) if (o.technique == i) o.strength = std::clamp(o.strength + (says(e.more) ? 1 : -1), 1, 3); return true; }
		}
		for (int f = 0; f < 12; ++f)
		{
			if (!says(Families[f])) continue;
			const auto mine = [&](const Amount& a) { return D.goods[size_t(a.good)].family == FamilyIds[f]; };
			const auto at = std::find_if(g.mix.begin(), g.mix.end(), mine);
			if (says("more ") && at != g.mix.end()) { at->n = std::min(5.f, at->n + 1); return true; }
			if (says("too much") && at != g.mix.end()) { if (at->n > 1) --at->n; else for (Amount& a : g.mix) if (!mine(a)) a.n = std::min(5.f, a.n + 1); return true; }
			const int other = any([&](int o) { return D.goods[size_t(o)].family == FamilyIds[f] && std::none_of(g.mix.begin(), g.mix.end(), [&](const Amount& a) { return a.good == o; }); });
			if (other < 0) return false;
			if (says("another kind") && at != g.mix.end()) at->good = other; else if (g.mix.size() < 4) g.mix.push_back({ other, 1 }); else return false;
			return true;
		}
		if (says("has to crack")) { if (const auto dry = std::find_if(g.steps.begin(), g.steps.end(), [](const Step& o) { return o.technique == C.technique("kurut"); }); dry != g.steps.end()) g.steps.erase(dry); else g.steps.insert(g.steps.begin(), { C.technique("tavla"), 3 }); return true; }
		if (says("has to burn")) { g.steps.insert(g.steps.begin(), { C.technique("firinla"), 3 }); return true; }
		if (says("without a crack")) { g.steps.insert(g.steps.begin() + long(g.steps.size()) - 1, { C.technique("kurut"), 2 }); return true; }
		return false;
	}
	/** Lays it on the stone and works it. A refusal is read, and mostly understood. */
	Substance attempt(Guess& g)
	{
		Substance s = C.begin(D, g.mix);
		work(3 + 2.5f * float(g.mix.size()));
		++g.tries;
		for (size_t i = 0; i < g.steps.size() && g.steps.size() < 9; ++i)
		{
			Outcome o = C.apply(s, g.steps[i]);
			work(5);
			if (!o.possible)
			{
				int help = -1;
				size_t at = std::string::npos;
				std::string why = o.why;
				for (char& ch : why) ch = char(std::tolower(ch));
				for (int e = 0; e < int(C.techniques.size()); ++e) { std::string name = C.techniques[size_t(e)].name; name[0] = char(std::tolower(name[0])); if (const size_t w = why.find(name); w < at && e != g.steps[i].technique && t.openTechniques[size_t(e)]) at = w, help = e; }
				if (why.find("fiercest") != std::string::npos && g.steps[i].strength < 3) { g.steps[i].strength = 3; --i; continue; }
				if (why.find("less of it") != std::string::npos && g.mix.size() > 1) { for (Amount& a : g.mix) if (D.goods[size_t(a.good)].family != "maden") a.n = std::min(5.f, a.n + 1); break; }
				if (help >= 0 && chance(.8f)) g.steps.insert(g.steps.begin() + long(i), { help, 2 + dice.below(2) }); else g.steps.erase(g.steps.begin() + long(i));
				--i;
				if (left < -20) break;
				continue;
			}
			s = std::move(o.after);
			t.study(s);
			learn(s);
		}
		see();
		return s;
	}
	/** Works at a guess until it is something, the visit is over or nothing more comes to mind. True: something with a name nobody had here. */
	bool pursue(Guess& g, int riddle, int most)
	{
		const auto known = std::count(t.foundCompounds.begin(), t.foundCompounds.end(), 1);
		for (int n = 0; n < most && left > 0 && !g.mix.empty(); ++n)
		{
			const Substance s = attempt(g);
			if (std::count(t.foundCompounds.begin(), t.foundCompounds.end(), 1) > known) { work(8); return true; }
			const std::vector<Near> close = C.near(s);
			// The bench shows the nearest one only, and with its name if it is known.
			if (!close.empty() && s.compound < 0 && !t.foundCompounds[size_t(close[0].compound)] && chance(.85f) && follow(g, close[0].advice)) continue;
			if (riddle < 0) return false;
			const int tries = g.tries;
			g = think(riddle, std::min(.95f, .6f + .06f * float(tries)));   // what was wrong once is not done again
			g.tries = tries;
		}
		return false;
	}
	/** Riddles whose goods it has seen, the one it began first. */
	int riddle()
	{
		std::vector<int> all;
		for (int i = 0; i < int(C.compounds.size()); ++i)
		{
			if (t.firstRiddle(i) != i) continue;
			if (thoughts.count(i) && thoughts[i].tries < 9) return i;
			all.push_back(i);
		}
		return all.empty() ? -1 : all[size_t(dice.below(int(all.size())))];
	}
	bool solve(int i)
	{
		if (!thoughts.count(i)) { work(12); thoughts[i] = think(i, .6f); }     // reads the notebook
		if (!pursue(thoughts[i], i, 5)) return false;
		thoughts.erase(i);
		return true;
	}
	bool has(const std::vector<Amount>& all, float times = 1) { return std::all_of(all.begin(), all.end(), [&](const Amount& a) { return t.store[size_t(a.good)] >= a.n * times; }); }
	/** Whether the shelf has something for each part; the bench shows these blueprints first. */
	bool possible(int blueprint)
	{
		for (const Slot& slot : C.blueprints[size_t(blueprint)].slots)
		{
			bool any_ = false;
			for (int g = 0; g < int(D.goods.size()) && !any_; ++g)
				if (const Substance s = t.store[size_t(g)] < 1 || !D.goods[size_t(g)].bench ? Substance{} : C.begin(D, { { g, 1 } }); !s.empty())
				{
					any_ = C.fits(s, slot) >= 0;
					for (int e = 0; e < int(C.techniques.size()) && !any_; ++e) if (t.openTechniques[size_t(e)]) if (Outcome a = C.apply(s, { e, 1 }); a.possible) any_ = C.fits(a.after, slot) >= 0;
				}
			if (!any_) return false;
		}
		return true;
	}
	int unknown = -1;                                                      // a find it needs for a longer chain and cannot make yet
	std::map<int, Substance> own;                                          // how it made each find the first time, if it was from plain goods
	void learn(const Substance& s) { if (s.compound >= 0 && std::all_of(s.mix.begin(), s.mix.end(), [](const Amount& a) { return D.goods[size_t(a.good)].compound < 0; })) own.emplace(s.compound, s); }
	/** The way of the notebook, or its own if the shelf lacks something for that one. */
	const Substance& way(int x) { const auto i = own.find(x); return i == own.end() || has(C.compounds[size_t(x)].sample.mix) ? C.compounds[size_t(x)].sample : i->second; }
	/** Sees to it that so much of it lies in the store: finds are made at the bench, also those a longer chain begins with; the rest is sent for. */
	bool stock(const Amount& a)
	{
		if (t.store[size_t(a.good)] >= a.n) return true;
		const int x = D.goods[size_t(a.good)].compound;
		if (x < 0) short_.insert(a.good);
		if (x >= 0 && !t.foundCompounds[size_t(x)]) unknown = x;
		if (x < 0 || !t.foundCompounds[size_t(x)]) return false;
		const Substance s = way(x);
		while (t.store[size_t(a.good)] < a.n)
		{
			bool all = true;
			for (const Amount& m : s.mix) all = stock(m) && all;
			if (!all || !t.keep(s).empty()) return false;
			work(5 + 4 * float(s.steps.size()));
		}
		return true;
	}
	std::map<int, Substance> best_;                                        // the best it ever saw for a part of a blueprint
	/** Fills the parts of a blueprint with what the shelf and the notebook offer; works on what does not fit yet and remembers how far it came. Answers with the piece, or nothing. */
	int make(int blueprint, float quality, const std::function<bool(const Item&)>& suits, int must = -1)
	{
		const Blueprint& o = C.blueprints[size_t(blueprint)];
		std::vector<Substance> parts;
		work(6);
		for (size_t part = 0; part < o.slots.size(); ++part)
		{
			const Slot& slot = o.slots[part];
			Substance best;
			float most = -1;
			const auto look = [&](const Substance& s, float bonus = 0) { if (s.empty() || !has(s.mix, 1)) return; if (const float f = C.fits(s, slot); f >= 0 && f + bonus > most) most = f + bonus, best = s; };
			// The little pictures under a part: goods of the shelf, as they are or after one step.
			for (int g = 0; g < int(D.goods.size()); ++g)
			{
				if (t.store[size_t(g)] < 1 || !D.goods[size_t(g)].bench) continue;
				const Substance s = C.begin(D, { { g, 1 } });
				look(s, D.goods[size_t(g)].compound == must && must >= 0 ? 60 : dice.between(-4, 4));
				for (int e = 0; e < int(C.techniques.size()); ++e) if (t.openTechniques[size_t(e)]) if (Outcome a = C.apply(s, { e, 1 }); a.possible) look(a.after, dice.between(-9, 0));
			}
			for (size_t i = 0; i < C.compounds.size(); ++i) if (t.foundCompounds[i] && chance(.8f)) look(way(int(i)), int(i) == must ? 60 : dice.between(-4, 4));
			Substance& ever = best_[blueprint * 8 + int(part)];
			look(ever, 4);
			if (best.empty()) return -1;
			work(9 + 4 * float(best.steps.size()));
			// Points at a few techniques and watches the petals, or lays something else beside it. Longer, if it has to be good.
			for (int n = quality >= 88 ? 8 : 2; n > 0 && left > 0 && (must < 0 || best.compound != must); --n)
			{
				Substance better;
				float top = C.fits(best, slot) + 1.5f;
				if (top > 93) break;
				const auto see_ = [&](Substance s) { if (const float f = C.fits(s, slot); f > top) top = f, better = std::move(s); };
				if (chance(.65f)) for (int e = 0; e < 6; ++e) { if (Outcome a = C.apply(best, { skill(), 1 + dice.below(3) }); a.possible) see_(std::move(a.after)); }
				else if (const int g = any([&](int x) { return t.store[size_t(x)] >= 2; }); g >= 0)
				{
					std::vector<Amount> mix = best.mix;
					if (const auto at = std::find_if(mix.begin(), mix.end(), [&](const Amount& a) { return a.good == g; }); at != mix.end()) at->n = std::min(5.f, at->n + 1); else if (mix.size() < 4 && chance(.6f)) mix.push_back({ g, 1 }); else mix[size_t(dice.below(int(mix.size())))].good = g;
					Substance s = C.begin(D, mix);
					for (const Step& x : best.steps) if (Outcome a = C.apply(s, x); a.possible) s = std::move(a.after);
					work(6 + 3 * float(best.steps.size()));
					see_(std::move(s));
				}
				work(7);
				if (better.empty()) continue;
				best = std::move(better); t.study(best);
				learn(best);
			}
			if (ever.empty() || C.fits(best, slot) > C.fits(ever, slot)) ever = best;
			parts.push_back(std::move(best));
		}
		see();
		const Item i = C.assemble(blueprint, parts);
		if (i.quality < quality || !suits(i)) return -1;
		int id = -1;
		if (!t.finish(blueprint, parts, id).empty())
		{
			std::map<int, float> all;                                      // two parts of the same matter
			for (const Substance& s : parts) for (const Amount& a : s.mix) all[a.good] += a.n;
			bool there = true;
			for (const auto& [g, n] : all) there = stock({ g, n }) && there;
			if (!there || !t.finish(blueprint, parts, id).empty()) return -1;
		}
		work(9);                                                           // the small feast, the name
		if (made.insert(blueprint).second) tell('m', t.item(id)->name);
		if (t.item(id)->quality >= 88) tell('M', t.item(id)->name);
		see();
		return id;
	}
	/** The best it could lay into each part now: together, and the part that is furthest behind. Finds of which the shelf lacks something are sent for. */
	std::pair<float, int> come(int blueprint)
	{
		const Blueprint& o = C.blueprints[size_t(blueprint)];
		float all = 0, least = 1e9f;
		int part = 0;
		for (size_t s = 0; s < o.slots.size(); ++s)
		{
			float top = 0;
			const Substance* far = nullptr;
			if (const auto i = best_.find(blueprint * 8 + int(s)); i != best_.end() && !i->second.empty()) top = C.fits(i->second, o.slots[s]), far = &i->second;
			for (size_t i = 0; i < C.compounds.size(); ++i) if (t.foundCompounds[i]) if (const float f = C.fits(way(int(i)), o.slots[s]); f > top) top = f, far = &way(int(i));
			if (far) for (const Amount& a : std::vector<Amount>(far->mix)) stock(a);
			all += top / float(o.slots.size());
			if (top < least) least = top, part = int(s);
		}
		return { all, part };
	}
	/** An evening for a masterpiece: looks in the notebook for something that suits the weakest part, or puts it together. True: that was the evening. */
	bool quest(const Wish& w)
	{
		const auto [good, part] = come(w.blueprint);
		if (good >= w.quality)
		{
			if (make(w.blueprint, w.quality, [&](const Item& i) { return storyFits(t, w, i); }) >= 0) return true;
			int first = unknown < 0 ? -1 : t.firstRiddle(unknown);
			if (first < 0) first = t.riddleFor(C.blueprints[size_t(w.blueprint)].slots[size_t(part)]);   // or another way to it
			if (first >= 0) solve(first);
			unknown = -1;
			return left < 25;
		}
		std::vector<int> all;
		// The bench names a riddle for a part that has nothing good yet.
		if (int i = t.riddleFor(C.blueprints[size_t(w.blueprint)].slots[size_t(part)]); i >= 0 && chance(.8f)) all.push_back(i);
		else for (i = 0; i < int(C.compounds.size()); ++i)
			if (t.firstRiddle(i) == i && C.fits(C.compounds[size_t(i)].sample, C.blueprints[size_t(w.blueprint)].slots[size_t(part)]) >= 0) all.push_back(i);
		if (all.empty()) return false;
		const auto begun = std::find_if(all.begin(), all.end(), [&](int i) { return thoughts.count(i) && thoughts[i].tries < 9; });
		solve(begun != all.end() ? *begun : all[size_t(dice.below(int(all.size())))]);
		return left < 25;
	}
	/** One visit. */
	void visit()
	{
		left = k.stay * dice.between(.6f, 1.3f);
		work(4);
		// The great pieces take many evenings: one of them at a time, the one that has come furthest.
		const Wish* great = nullptr;
		float far = -1;
		for (const Wish& w : t.wishes) if (w.blueprint >= 0 && w.quality >= 88 && !storyCan(t, w)) if (const float o = come(w.blueprint).first; o > far) far = o, great = &w;
		if (great && chance(.7f)) if (const Wish w = *great; quest(w)) return;
		for (const Wish& w : std::vector<Wish>(t.wishes))
		{
			if (left < 0) return;
			if (w.quality >= 88 || storyCan(t, w) || (tried.count(w.id) && real - tried[w.id] < k.again)) continue;
			int find = w.compound;
			for (const Amount& a : w.goods) if (D.goods[size_t(a.good)].compound >= 0 && t.store[size_t(a.good)] < a.n) find = D.goods[size_t(a.good)].compound;
			const bool piece = w.blueprint >= 0 || !w.traits.empty() || w.compound >= 0;
			if (find < 0 && !piece) continue;
			tried[w.id] = real;
			// The riddle speaks of white clay: who has none has some made.
			if (find >= 0) for (const Amount& a : C.compounds[size_t(find)].sample.mix) if (!t.seenGoods[size_t(a.good)]) short_.insert(a.good);
			if (find >= 0 && !t.foundCompounds[size_t(find)] && !(C.hinted(find, t.bond) && solve(find))) continue;
			for (const Amount& a : w.goods) stock(a);
			if (!piece) continue;
			const auto suits = [&](const Item& i) { return storyFits(t, w, i); };
			for (int n = 0; n < 3 && left > 0; ++n)
			{
				int which = w.blueprint;
				if (which < 0)
				{
					// Which shape would show it?
					std::vector<int> all;
					for (int i = 0; i < int(C.blueprints.size()); ++i) if (t.openBlueprints[size_t(i)] && (w.compound < 0 || std::any_of(C.blueprints[size_t(i)].slots.begin(), C.blueprints[size_t(i)].slots.end(), [&](const Slot& s) { return C.fits(C.compounds[size_t(w.compound)].sample, s) >= 0; }))) all.push_back(i);
					if (all.empty()) break;
					which = all[size_t(dice.below(int(all.size())))];
				}
				if (make(which, w.quality, suits, w.compound) >= 0) break;
			}
		}
		// And then whatever one feels like: something never made, a riddle, or just playing.
		for (int n = 0; n < 4 && left > 25; ++n)
		{
			std::vector<int> open;
			for (int i = 0; i < int(C.blueprints.size()); ++i) if (t.openBlueprints[size_t(i)] && !made.count(i) && C.blueprints[size_t(i)].monument.empty() && possible(i)) open.push_back(i);
			const float u = dice.unit();
			if (!open.empty() && (u < .35f || made.empty())) { use(make(open[size_t(dice.below(int(open.size())))], made.empty() ? 0.f : 30.f, [](const Item&) { return true; })); continue; }
			if (const int i = riddle(); i >= 0 && u < .8f) { solve(i); continue; }
			// A better one than ever.
			if (u < .9f && !made.empty()) { use(make(*std::next(made.begin(), dice.below(int(made.size()))), 88, [](const Item&) { return true; })); continue; }
			Guess g;
			for (int i = 1 + dice.below(2); i > 0; --i) if (const int x = any([&](int o) { return t.store[size_t(o)] >= 1; }); x >= 0) g.mix.push_back({ x, float(1 + dice.below(3)) });
			for (int i = 1 + dice.below(2); i > 0; --i) g.steps.push_back({ skill(), 1 + dice.below(3) });
			pursue(g, -1, 4);
		}
	}
	std::set<int> short_;                                                  // what a find was made of and the shelf had none of
	/** A new piece that nobody asked for: on the street, into a workshop, as a pattern, as a gift. */
	void use(int id)
	{
		if (id < 0) return;
		Item* i = t.item(id);
		for (const Wish& w : t.wishes) if (storyFits(t, w, *i)) return;
		const Blueprint& o = C.blueprints[size_t(i->blueprint)];
		for (Building& x : t.buildings)
		{
			const auto in = [&](const std::vector<int>& v) { return std::find(v.begin(), v.end(), x.def) != v.end(); };
			if ((in(o.helps) && x.tool < 0 && t.setTool(x.id, id).empty()) || (in(o.makers) && x.pattern < 0 && i->quality > 60 && chance(.5f) && t.setPattern(x.id, id).empty()) || (t.def(x).kind == "sus" && x.show < 0 && t.showItem(id, x.id).empty())) { hand(8); return; }
		}
		if (t.items.size() > 4 && chance(.3f)) t.give(id, t.people[size_t(dice.below(int(t.people.size())))].id), hand(8);
	}
	bool wanted()
	{
		for (const Wish& w : t.wishes)
			if ((w.blueprint >= 0 || !w.traits.empty() || w.compound >= 0 || std::any_of(w.goods.begin(), w.goods.end(), [&](const Amount& a) { return D.goods[size_t(a.good)].compound >= 0 && t.store[size_t(a.good)] < a.n; })) && !storyCan(t, w) && w.festival.empty() && (!tried.count(w.id) || real - tried[w.id] > k.again)) return true;
		return false;
	}

	// ---- what next
	bool grant()
	{
		for (const Wish& w : std::vector<Wish>(t.wishes))
		{
			if (!storyCan(t, w) || real - since.emplace(w.id, real).first->second < 20) continue;
			int item = -1;
			for (const Item& i : t.items) if (i.building < 0 && i.person < 0 && storyFits(t, w, i)) item = i.id;
			t.fulfil(w.id, item);
			hand(7);
			return true;
		}
		return false;
	}
	bool wishes()
	{
		for (const Wish& w : std::vector<Wish>(t.wishes))
		{
			if (storyCan(t, w)) continue;
			for (const Amount& a : w.goods) if (D.goods[size_t(a.good)].compound < 0 && t.store[size_t(a.good)] < a.n && supply(a.good)) return true;
			const Building* h = t.person(w.person) ? t.building(t.person(w.person)->home) : nullptr;
			const Building* o = w.other >= 0 && t.person(w.other) ? t.building(t.person(w.other)->home) : h;
			if (tried.count(w.id) && real - tried[w.id] < 120) continue;
			if (w.buildings > 0)
			{
				const int d = w.building >= 0 ? w.building : def("kaya_direk");
				if (affords(d, true)) { tried[w.id] = real; if (w.near > 0 ? h && o && build(d, (h->x + o->x) / 2.f + 1, (h->y + o->y) / 2.f + 4) : build(d)) return true; }
				else if (pays(d)) return true;
				else for (const Amount& a : D.buildings[size_t(d)].cost) if (t.store[size_t(a.good)] < a.n && supply(a.good)) return true;
			}
			if (w.path && h) { tried[w.id] = real; bot.path(h->id); hand(8); return true; }
			if (w.unity != Union::None && h)
			{
				// Something that breathes what the house lacks, next door.
				static const int pairs[8][2] = { { 0, 0 }, { 0, 1 }, { 0, 2 }, { 0, 3 }, { 1, 2 }, { 1, 3 }, { 2, 3 }, { 0, 1 } };
				tried[w.id] = real;
				const int* two = pairs[int(w.unity)];
				const int e = h->at[size_t(two[0])] < h->at[size_t(two[1])] ? two[0] : two[1];
				int best = -1;
				for (int d = 0; d < int(D.buildings.size()); ++d) if (t.openBuildings[size_t(d)] && D.buildings[size_t(d)].kind != "anit" && affords(d, false) && D.buildings[size_t(d)].gives[size_t(e)] > (best < 0 ? 0 : D.buildings[size_t(best)].gives[size_t(e)])) best = d;
				if (best >= 0 && build(best, h->x + 1.5f, h->y + 5.f)) return true;
			}
		}
		for (int g : std::vector<int>(short_.begin(), short_.end())) { short_.erase(g); if (supply(g)) return true; }
		return false;
	}
	bool step()
	{
		const Json& all = D.file("story")["steps"];
		const std::string now = storyNow(t);
		std::string key;
		for (const Json& s : all.list) if (s["text"].str() == now) key = s["key"].str();
		if (key.empty() || (tried.count(-int(key[0]) * 256 - int(key[1])) && real - tried[-int(key[0]) * 256 - int(key[1])] < 90)) return false;
		tried[-int(key[0]) * 256 - int(key[1])] = real;
		if (key == "ev") return build(def((std::string(FolkIds[bot.turn++ % 4]) + "_ev1").c_str()));
		if (key == "yol") { for (const Building& o : t.buildings) if (t.def(o).kind == "ev") { bot.path(o.id); hand(10); return true; } }
		if (key == "is") return build(def(chance(.5f) ? "kaya_orman" : "akar_balikci"));
		if (key == "zanaat" || key == "iskele") return build(def(key.c_str()));
		if (key == "birlesim") return affords(def("kor_komur"), true) && meet(def("kor_komur"));
		if (key == "sus") return build(def("kor_direk"));
		if (key == "el" && real - bench > 60) { visit(); bench = real; return true; }
		if (const int i = key == "golge" ? riddle() : -1; i >= 0) { left = k.stay; solve(i); bench = real; return true; }
		if (key == "sokak" && !t.items.empty())
		{
			for (const Building& o : t.buildings) if (t.def(o).kind == "sus") { for (const Item& i : t.items) if (i.person < 0 && t.showItem(i.id, o.id).empty()) { hand(10); return true; } return false; }
			return build(def("kor_direk"));
		}
		return false;
	}
	bool act()
	{
		const bool workshop = std::any_of(t.buildings.begin(), t.buildings.end(), [](const Building& o) { return o.done && D.buildings[size_t(o.def)].id == "zanaat"; });
		if (grant() || barter() || step()) return true;
		if (workshop && real - bench > (wanted() ? k.rest / 3 : k.rest)) { visit(); bench = real; return true; }
		if (!workshop && std::none_of(t.buildings.begin(), t.buildings.end(), [](const Building& o) { return D.buildings[size_t(o.def)].id == "zanaat"; }) && t.buildings.size() > 3 && build(def("zanaat"))) return true;
		if (k.pretty > 3 && chance(.25f) && decorate()) return true;
		return homes() || wishes() || fresh() || mend() || decorate();
	}
	void live(double seconds)
	{
		while (real < seconds)
		{
			while (!mail.empty())
			{
				const Notice n = mail.front();
				mail.erase(mail.begin());
				if (n.kind == Notice::Letter) page(k.read < 10 && n.title.find("Evening") == 0 ? 3 : k.read); else hand(5);
			}
			if (act()) { idle = 0; continue; }
			// Who has nothing left to do in the town goes back to the bench.
			if ((idle += 5) > 40 && real - bench > 60) { idle = 0; visit(); bench = real; continue; }
			// Nothing to do: looks on. The builder likes that.
			const bool rests = k.look > 20 && chance(.4f);
			if (!rests) boredom += 5;
			spend(5, rests ? 1 : k.wait);
		}
	}
	double first(char what, size_t nth = 1) const { for (const News& n : news) if (n.what == what && !--nth) return n.at; return -1; }
	std::vector<double> fresh_() const { std::vector<double> all; for (const News& n : news) if (std::string_view("mwM").find(n.what) == std::string_view::npos) all.push_back(n.at); return all; }
	/** The longest time without anything new that ends or lies between these seconds. */
	double silence(double from, double to) const { double last = from, most = 0; for (double x : fresh_()) if (x > from && x <= to) most = std::max(most, x - last), last = x; return std::max(most, to - last); }
	/** The most that opened within half a minute. */
	int wave(double from, double to) const
	{
		int most = 0;
		for (size_t i = 0; i < news.size(); ++i) if (news[i].at >= from && news[i].at < to) { int n = 0; for (size_t j = i; j < news.size() && news[j].at < news[i].at + 30; ++j) n += std::string_view("btpk").find(news[j].what) != std::string_view::npos; most = std::max(most, n); }
		return most;
	}
};

static double middle(std::vector<double> v) { if (v.empty()) return -1; std::sort(v.begin(), v.end()); return v[v.size() / 2]; }
static void table(const Kind& kind, double hours, uint32_t from, uint32_t to, bool log)
{
	std::vector<Human> all;
	for (uint32_t seed = from; seed <= to; ++seed) { all.emplace_back(kind, seed); }
	for (Human& h : all) h.bot.~Bot(), new (&h.bot) Bot{ h.t }, h.live(hours * 3600);
	const double n = double(all.size());
	if (log) for (const News& x : all[0].news) std::printf("%5.1f  %c  %s\n", x.at / 60, x.what, x.name.c_str());
	if (log) for (const Human& h : all) for (const Wish& w : h.t.wishes) std::printf("still open: %-14s since day %.0f of %.0f: %s\n", w.key.c_str(), w.born, h.t.day, w.need.c_str());
	if (log)
	{
		const Town& t = all[0].t;
		for (const Building& o : t.buildings) if (t.def(o).kind != "sus") std::printf("  stands %-16s recipe %d hands %zu/%d %s %s\n", t.def(o).id.c_str(), o.recipe, o.people.size(), t.def(o).jobs, o.done ? "" : "being built", o.says.c_str());
		for (size_t g = 0; g < t.store.size(); ++g) if (t.store[g] >= 1) std::printf(" %s %.0f", D.goods[g].id.c_str(), t.store[g]);
		std::printf("\n");
	}
	std::printf("\n%s: %.0f valleys, %.0f hours. New things: mean of all; silence and wave: median and worst; the rest: mean of all.\n", kind.name, n, hours);
	std::printf("  until |  bldg tech blue find | visit lettr chap fest unio | silence min | wave  | wishes riddles tobuild tomake | people joy bond | bored%% | day\n");
	for (double a = 0; a < hours * 3600;)
	{
		const double b = a + (a < 7200 ? 900 : 3600);
		std::printf("%3d:%02d   |", int(b / 3600), int(b / 60) % 60);
		for (const char* w = "btpc|vlhfu"; *w; ++w)
		{
			if (*w == '|') { std::printf(" |"); continue; }
			double c = 0;
			for (const Human& h : all) for (const News& x : h.news) c += x.what == *w && x.at >= a && x.at < b;
			std::printf(" %4.1f", c / n);
		}
		std::vector<double> quiet, waves;
		Minute m;
		double wishes = 0, riddles = 0, build = 0, make = 0, people = 0, joy = 0, bond = 0, count = 0;
		for (const Human& h : all)
		{
			quiet.push_back(h.silence(a, b) / 60); waves.push_back(h.wave(a, b));
			for (size_t i = size_t(a / 60); i < h.minutes.size() && i < size_t(b / 60); ++i) { const Minute& x = h.minutes[i]; wishes += x.wishes; riddles += x.riddles; build += x.build; make += x.make; people += x.people; joy += x.joy; bond += x.bond; m.bored += x.bored; m.day = std::max(m.day, x.day); ++count; }
		}
		std::printf(" | %5.1f %5.1f | %2.0f %2.0f | %6.1f %7.1f %7.1f %6.1f | %6.0f %3.0f %4.0f | %5.0f | %4.0f\n", middle(quiet), *std::max_element(quiet.begin(), quiet.end()), middle(waves), *std::max_element(waves.begin(), waves.end()), wishes / count, riddles / count, build / count, make / count, people / count, joy / count, bond / count, m.bored / count / 60 * 100, m.day);
		a = b;
	}
	const auto line = [&](const char* what, char kindOf, size_t nth, double unit) { std::printf("  %-28s", what); for (const Human& h : all) { const double x = h.first(kindOf, nth); if (x < 0) std::printf("     -"); else std::printf(" %5.1f", x / unit); } std::printf("\n"); };
	line("first piece, min", 'm', 1, 60); line("first find, min", 'c', 1, 60); line("tenth find, min", 'c', 10, 60); line("first masterpiece, h", 'M', 1, 3600);
	line("first calling, min", 'k', 1, 60); line("fourth calling, min", 'k', 4, 60); line("eighth calling, h", 'k', 8, 3600); line("last calling, h", 'k', 12, 3600);
	for (size_t i = 1; i < 6; ++i) line(("chapter " + std::to_string(i + 1) + ", h").c_str(), 'h', i, 3600);
	std::printf("  finds, pieces, days         "); for (const Human& h : all) std::printf(" %d/%zu/%.0f", int(std::count(h.c.begin(), h.c.end(), 1)), h.made.size(), h.t.day); std::printf("\n");
	std::map<std::string, std::vector<double>> hard;
	for (const Human& h : all) for (const Asked& x : h.hard) hard[x.key].push_back(x.wait < 0 ? h.real - x.at : x.wait);
	std::printf("  asked before it could be had (times, longest wait in min):");
	for (const auto& [key, v] : hard) std::printf(" %s %zu/%.0f", key.c_str(), v.size(), *std::max_element(v.begin(), v.end()) / 60);
	std::printf("\n");
}
/** How long somebody needs for each riddle of the notebook who has all goods and techniques, and where the hints leave him alone. */
static void riddles()
{
	for (int i = 0; i < int(C.compounds.size()); ++i)
	{
		Human h(Kinds[2], uint32_t(i));
		std::fill(h.t.seenGoods.begin(), h.t.seenGoods.end(), 1); std::fill(h.t.openTechniques.begin(), h.t.openTechniques.end(), 1);
		int solved = 0, tries = 0;
		for (int n = 0; n < 20; ++n)
		{
			std::fill(h.t.foundCompounds.begin(), h.t.foundCompounds.end(), 0);
			h.thoughts.clear(); h.left = 1e9;
			for (int k = 0; k < 6 && !h.t.foundCompounds[size_t(i)]; ++k) h.solve(i), tries += h.thoughts.count(i) ? 0 : 1;
			solved += h.t.foundCompounds[size_t(i)];
		}
		std::printf("%-26s solved %3d%%  %4.1f min\n", C.compounds[size_t(i)].name.c_str(), solved * 5, h.real / 60 / 20);
	}
}
/** What must stay true whatever is changed in the lists: the first evening of all three, in one valley. */
static void goals()
{
	for (const Kind& kind : Kinds)
	{
		Human h(kind, 3);
		h.live(5400);
		const auto says = [&](bool ok, const char* what, double much) { if (!ok) std::printf("%s: %s: %.1f\n", kind.name, what, much), ++Wrong; };
		const double piece = h.first('m', 1) / 60, find = h.first('c', 1) / 60, quiet = h.silence(0, 5400) / 60;
		says(piece >= 0 && piece <= 12, "minutes to the first piece of its own, not more than 12", piece);
		const double call = h.first('k', 1) / 60;
		says(call >= 0 && call <= 30, "minutes to the first calling, not more than 30", call);
		says(find >= 0 && find <= 25, "minutes to the first find, not more than 25", find);
		says(quiet <= 12, "minutes without anything new, not more than 12", quiet);
		says(h.wave(0, 5400) <= 7, "new things at once, not more than 7", h.wave(0, 5400));
		const auto most = std::max_element(h.minutes.begin(), h.minutes.end(), [](const Minute& x, const Minute& y) { return x.wishes < y.wishes; });
		says(most->wishes <= 5, "open wishes, not more than 5", most->wishes);
		auto later = std::count(h.b.begin(), h.b.end(), 0) + std::count(h.p.begin(), h.p.end(), 0) + std::count(h.q.begin(), h.q.end(), 0);
		for (const News& x : h.news) later += x.at > 3600 && std::strchr("btp", x.what);
		says(later >= 20, "things still to open after the first hour, not fewer than 20", double(later));
	}
}
int main(int argc, char** a)
{
	D = readData(a[1]); C.read(D);
	if (argc > 2 && !std::strcmp(a[2], "riddles")) return riddles(), 0;
	if (argc > 5)
	{
		for (const Kind& kind : Kinds) if (!std::strcmp(kind.name, a[2])) table(kind, std::atof(a[3]), uint32_t(std::atoi(a[4])), uint32_t(std::atoi(a[5])), argc > 6);
		return 0;
	}
	goals();
	return Wrong != 0;
}
#endif
