#ifdef NEFES_TESTS
#include "Test.h"
#include "../Cistern.h"
#include "../Because.h"
#include "../Goods.h"
#include "../Story.h"
#include "../Yards.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <map>
#include <set>

/**
 * Four players of the first winter (docs/SURVIVAL.md, "It is done when"). They use only the verbs of Town and only what a player can see: the piles, the Count, the calendar, the weather, what a building says.
 *
 *     winter data                                       a short look at all four: that nothing breaks. Whether the game is fair is for tools/winter.sh
 *     winter data <idle|careless|careful|newcomer> <hardness> <first seed> <last seed> [log]     one line for each year; with log, day by day
 */
using namespace nefes;
static Defs D;
static Craft C;

struct Player
{
	enum Who { Idle, Careless, Careful, Newcomer } who;
	bool log;
	Town t;
	std::map<std::string, int> refused;                                    // what the town said no to
	std::vector<std::string> queue;                                        // still to be built, in this order
	int wood = -1, field = -1, beans = -1;                                 // Yard::id
	std::map<int, bool> here;                                              // Person::id -> still among us
	std::map<std::string, int> troubles;                                   // element -> how many
	int seen = 0, came = 0, gone = 0;
	float food15 = 0, wood15 = 0;
	double mean = 0, worst = 0;

	Player(Who w, uint32_t seed, int hardness, bool says) : who(w), log(says) { t.start(D, C, seed, Folk::Kor, int(seed % 3), hardness); for (const Person& p : t.people) here[p.id] = true; }

	// ---- hands
	bool ok(const std::string& no) { if (!no.empty()) ++refused[no]; return no.empty(); }
	Spot home() const { return { t.land.hearthX + 2.5f, t.land.hearthY + 2.5f }; }
	/** The nearest place to the hearth where it may stand, with so many free tiles around it. */
	bool build(const std::string& id, int gap)
	{
		const int def = D.building(id);
		if (def < 0) return false;
		const BuildingDef& d = D.buildings[size_t(def)];
		std::string no = "No room.";
		const int mx = t.land.hearthX + 2 - d.w / 2, my = t.land.hearthY + 2 - d.d / 2;
		for (int r = id == "ocak" ? 0 : 3; r < 32; ++r)
			for (int y = my - r; y <= my + r; ++y)
				for (int x = mx - r; x <= mx + r; x += y == my - r || y == my + r ? 1 : 2 * r)
				{
					bool free = true;
					for (int b = y - gap; b < y + d.d + gap && free; ++b) for (int a = x - gap; a < x + d.w + gap && free; ++a) free = Land::inside(a, b) && t.taken[Land::at(a, b)] < 0 && t.yardOf[Land::at(a, b)] < 0;
					if (free) if (no = t.mayPlace(def, x, y, 0); no.empty() && (r > 15 || !isCistern(t, d) || feedOf(t, d, x, y, 0).days(float(d.room)) <= 4)) return ok(t.place(def, x, y, 0));      // the hand says how fast it would fill there
					if (r == 0) break;
				}
		return ok(no);
	}
	/** So many tiles in one piece, near the hearth, the best ones by eye. */
	std::vector<int> patch(size_t n, const std::function<float(size_t)>& good, float far = 34) const
	{
		const Spot h = home();
		auto fits = [&](int x, int y) { const size_t i = Land::at(x, y); return Land::inside(x, y) && t.taken[i] < 0 && t.yardOf[i] < 0 && !t.path[i] && !t.land.wet(x, y) && t.land.steep(x, y) < Land::Climb && good(i) > 0; };
		int bx = -1, by = -1;
		float best = 0;
		for (int y = 4; y < MapSize - 4; ++y) for (int x = 4; x < MapSize - 4; ++x)
		{
			const float away = std::hypot(float(x) - h.x, float(y) - h.y);
			if (away < 6 || away > far || !fits(x, y)) continue;
			float sum = 0;
			for (int b = y - 3; b <= y + 3; ++b) for (int a = x - 3; a <= x + 3; ++a) if (Land::inside(a, b) && fits(a, b)) sum += good(Land::at(a, b));
			if (sum *= 1 - away / (far + 26); sum > best) best = sum, bx = x, by = y;
		}
		std::vector<int> tiles;
		if (bx < 0) return tiles;
		std::set<std::pair<float, int>> edge{ { 0.f, int(Land::at(bx, by)) } };
		std::set<int> known{ int(Land::at(bx, by)) };
		while (!edge.empty() && tiles.size() < n)
		{
			const int i = edge.begin()->second;
			edge.erase(edge.begin()); tiles.push_back(i);
			for (const auto& [a, b] : { std::pair{ 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } })
				if (const int x = i % MapSize + a, y = i / MapSize + b; Land::inside(x, y) && fits(x, y) && known.insert(int(Land::at(x, y))).second) edge.insert({ std::hypot(float(x - bx), float(y - by)), int(Land::at(x, y)) });
		}
		return tiles;
	}
	int yard(YardKind kind, size_t n, const std::function<float(size_t)>& good, int hands, int urgency, float far = 34)
	{
		const std::set<int> before = [&] { std::set<int> s; for (const Yard& y : t.yards) s.insert(y.id); return s; }();
		if (!ok(t.draw(kind, patch(n, good, far)))) return -1;
		for (const Yard& y : t.yards) if (!before.count(y.id)) { ok(t.ask(y.id, hands, urgency)); return y.id; }
		return -1;
	}
	int fieldOf(size_t n, const char* crop, int hands)
	{
		const int y = yard(YardKind::Field, n, [&](size_t at) { return t.fields.depth[at] * t.fields.strength[at] - .1f; }, hands, 2);
		for (size_t i = 0; i < t.crops.size(); ++i) if (y >= 0 && t.crops[i].id == crop) ok(t.setCrop(y, int(i)));
		return y;
	}
	/** Where the line at the cursor counts stone, or clay. */
	std::function<float(size_t)> ground(bool clay) const { return [this, clay](size_t i) { return clay ? t.land.lie.clay[i] - .2f : .3f - t.fields.depth[i]; }; }
	/** By tile: 1 and more where a grown tree stands, a little beside one. */
	std::vector<float> trees() const
	{
		std::vector<float> on(size_t(MapSize) * MapSize, 0);
		static const std::set<std::string> Trees{ "doga_ladin", "doga_ardic", "doga_karacam", "doga_kamelya", "doga_mese", "doga_hus", "doga_hurma", "doga_ginkgo" };
		std::set<int> young;
		for (const Felled& f : t.felled) young.insert(f.plant);
		for (size_t i = 0; i < t.land.plants.size(); ++i) if (const Plant& p = t.land.plants[i]; !p.gone && Trees.count(p.mesh) && !young.count(int(i))) for (int b = -1; b <= 1; ++b) for (int a = -1; a <= 1; ++a) if (Land::inside(int(p.x) + a, int(p.y) + b)) on[Land::at(int(p.x) + a, int(p.y) + b)] += a || b ? .1f : 1;
		return on;
	}
	/** Too far out for the frost, as the line counts it. */
	bool farOut(const std::vector<int>& tiles) const
	{
		float n = 0;
		for (int i : tiles) n += std::hypot(float(i % MapSize - t.land.hearthX), float(i / MapSize - t.land.hearthY));
		return n > 30 * float(tiles.size());
	}
	/** An old wood that has grown again, or a new one: near the hearth, and further out when hardly a tree is left there; in winter only near, or none (-1). */
	int woodOf(size_t n, int hands)
	{
		const bool frost = t.season() == 3;
		const std::vector<float> on = trees();
		for (const Yard& y : t.yards) if (y.kind == YardKind::Wood && nefes::standing(t, y) > 5 && !(frost && farOut(y.tiles))) return y.id;
		const auto good = [&](size_t at) { return on[at]; };
		for (const float far : { 34.f, 60.f })
			if (const std::vector<int> land = patch(n, good, far); std::count_if(land.begin(), land.end(), [&](int i) { return on[size_t(i)] >= 1; }) > 5 && !(frost && farOut(land))) return yard(YardKind::Wood, n, good, hands, 1, far);
		return -1;
	}
	/** Trees that still stand in the wood we cut. */
	int standing() const
	{
		const Yard* y = t.yard(wood);
		if (!y) return 0;
		const std::vector<float> on = trees();
		return int(std::count_if(y->tiles.begin(), y->tiles.end(), [&](int i) { return on[size_t(i)] >= 1; }));
	}
	void hands(int place, int n, int urgency) { if (place >= 0) if (const Yard* y = t.yard(place); y && (y->hands != n || y->urgency != urgency)) ok(t.ask(place, n, urgency)); }

	// ---- eyes
	int unfinished() const { return int(std::count_if(t.buildings.begin(), t.buildings.end(), [](const Building& b) { return !b.done; })); }
	int beds() const { int n = 0; for (const Building& b : t.buildings) if (t.def(b).kind == "ev") n += t.def(b).beds; return n; }
	/** A finished building with a cold hearth: coal is carried there from the Common Hearth. */
	void lightUp()
	{
		const auto from = std::find_if(t.buildings.begin(), t.buildings.end(), [&](const Building& b) { return t.def(b).id == "ocak"; });
		for (size_t i = 0; i < t.buildings.size(); ++i)
			if (const Building& b = t.buildings[i]; b.done && t.def(b).hearth && std::none_of(t.fires.begin(), t.fires.end(), [&](const FireAt& f) { return f.building == b.id && f.state != FireAt::Out; }))
				ok(t.light(b.id, from == t.buildings.end() || from->id == b.id ? -1 : from->id));
	}

	// ---- what each of them does
	void arrive()
	{
		build("ocak", 0);
		build("kor_ev1", who == Careful ? 1 : 0); build("kor_ev1", who == Careful ? 1 : 0);
		field = fieldOf(who == Careful ? 110 : who == Careless ? 70 : 40, "arpa", who == Careful ? 8 : 5);
		wood = woodOf(who == Careful ? 90 : 50, who == Careful ? 3 : 2);
		if (who == Careful && !std::getenv("NOPIT")) yard(YardKind::Dig, 40, ground(false), 2, 1), yard(YardKind::Dig, 30, ground(true), 1, 1);
		if (who == Careful) beans = fieldOf(40, "fasulye", 3), queue = { "kor_ev1", "kor_ev1", "kor_ev1", "kor_firin", "kor_isli", "kor_odunluk", "kor_sarnic",      // a bed for everybody comes first
			 "ambar", "kor_sifa" };
		if (who == Careless) queue = { "kor_ev1", "kor_firin", "kor_ev1", "zanaat", "kor_ev1", "kor_camci", "kor_direk", "kor_direk", "ambar", "kor_demirci" };
	}
	void morning()
	{
		const int day = int(t.day), season = t.season(), people = int(t.people.size());
		if (who == Idle) return;
		if (beds() < people && std::count(queue.begin(), queue.end(), "kor_ev1") == 0) queue.insert(queue.begin(), "kor_ev1");
		while (!queue.empty() && unfinished() < (who == Careful ? (queue.front() == "kor_ev1" ? 3 : 2) : 4)) { build(queue.front(), who == Careful ? 1 : 0); queue.erase(queue.begin()); }
		for (size_t i = 0; i < t.requests.size(); ++i)
		{
			const Request r = t.requests[i];
			ok(t.answer(r.id, r.kind != "boat" || who == Careless || (season == 1 && t.count().foodDays > 12)));
		}
		if (who == Careless) return;

		// The Count, every morning. What is short gets hands; when hands are not enough, one lives with less in time.
		const Reckoning now = t.count();
		const int until = std::max(1, now.until);
		const int grown = int(std::count_if(t.people.begin(), t.people.end(), [](const Person& p) { return p.stage == Stage::Grown || p.stage == Stage::Young; }));
		Customs open = t.customs; open.hearths = open.ration = 0; open.grey = false;
		const bool cold = t.count(open).fuelAll < float(until);
		const int of = day % 20;                                                // sowing and harvest come every year
		const bool corn = std::any_of(t.sown.begin(), t.sown.end(), [](const Sown& s) { return s.crop >= 0; });
		const bool late = cold && of >= 13 && of < 15;                         // the last mild days: what is not felled now is missing in the frost
		const bool busy = of <= 5 || (of >= 10 && of <= 16 && corn);        // sowing and harvest go before everything else
		hands(field, busy ? late ? grown / 4 : grown / 2 : 1, busy ? 2 : 0); hands(beans, busy ? 3 : 1, busy ? 2 : 0);
		for (size_t i = 0; i < t.buildings.size(); ++i) if (const Building b = t.buildings[i]; b.done && b.hands < 3 && t.def(b).id == "kor_isli") ok(t.ask(b.id, 3, 1));      // fish for the winter
		// Felled, or too far out for the frost: on to the next one.
		if (const Yard* y = t.yard(wood); standing() < 4 || (season == 3 && y && farOut(y->tiles))) hands(wood, 0, 0), wood = woodOf(90, 3);
		hands(wood, of < 5 ? 3 : cold ? grown / 2 : 3, cold && (!busy || late) ? 2 : 1);
		if (day >= 11 || now.foodDays < 3 || now.fuelNights < 2)
		{
			// The mildest customs with which it lasts, each for itself: hearths by the wood, bowls by the food. Asked of the town as if nothing had been decided yet, or one would change one's mind every morning.
			Customs best = t.customs;
			best.ration = 0; best.grey = false;
			for (best.hearths = 0; best.hearths < 2 && t.count(best).fuelNights < float(until);) ++best.hearths;
			for (const auto& [ration, grey] : { std::pair{ 0, false }, { 1, false }, { 1, true }, { 2, true } }) if (best.ration = ration, best.grey = grey; t.count(best).foodDays >= float(until)) break;
			best.watch = season == 1 || season == 3 || t.weather().wind > .6f ? 2 : 1;
			if (!(best == (t.decided.empty() ? t.customs : t.decided.back().to))) ok(t.decide(best));
		}
	}
	void hour()
	{
		if (who != Idle || t.day < 1) lightUp();                               // "no order after the first morning"
		if (who != Careful) return;
		size_t worstAt = 0;
		for (size_t i = 1; i < t.fields.blaze.size(); ++i) if (t.fields.blaze[i] > t.fields.blaze[worstAt]) worstAt = i;
		const bool burns = t.fields.blaze[worstAt] > .2f;
		if (burns != (t.ringing.what == Do::Quench)) ok(t.ring(float(int(worstAt) % MapSize) + .5f, float(int(worstAt) / MapSize) + .5f, burns ? Do::Quench : Do::None));
	}

	/** Newcomer: knows nothing, does what the advice line says, as soon as it says something else. */
	void follow()
	{
		for (int again = 0; again < 8; ++again)
		{
			const Advice a = storyAdvice(t);
			if (a.key.empty() || (a.text == heard && t.day - toldAt < 1)) return;
			heard = a.text; toldAt = t.day;
			if (log) std::printf("day %.2f  %s\n", t.day, a.text.c_str());
			if (a.open == "insa:yard=field") yardOf(YardKind::Field, 60, [&](size_t at) { return t.fields.depth[at] * t.fields.strength[at] - .1f; });
			else if (a.open == "insa:yard=wood")
			{
				// Pulls the brush over the trees until it says so many.
				int n = 0;
				for (int k = 0; k < 6 && n < a.n; ++k)
				{
					const std::vector<float> on = trees();
					const size_t was = t.yards.size();
					const auto good = [&](size_t at) { return on[at]; };
					std::vector<int> land = patch(40, good);
					if (std::none_of(land.begin(), land.end(), [&](int i) { return on[size_t(i)] >= 1; })) land = patch(40, good, 60);      // no tree left near the hearth
					ok(t.draw(YardKind::Wood, land));
					if (t.yards.size() == was) break;
					n += nefes::standing(t, t.yards.back());
				}
				if (log) std::printf("          %d trees\n", n);
			}
			else if (a.open == "insa:yard=fish") yardOf(YardKind::Fish, 20, [&](size_t at) { return bank(t, int(at)) ? 1.f : 0.f; });
			else if (a.open == "insa:yard=gather")
			{
				std::set<size_t> green;
				for (const Plant& q : t.land.plants) if (!q.gone && !stone(q)) green.insert(Land::at(int(q.x), int(q.y)));
				yardOf(YardKind::Gather, 60, [&](size_t at) { return green.count(at) ? 1.f : .1f; });
			}
			else if (a.open == "insa:yard=dig") pit(a.key, size_t(a.n));
			else if (const Building* site = t.building(a.place); site && !site->done) ok(t.ask(a.place, 0, 2));      // "before all else"
			else if (a.open == "sayim") heed(a.key);
			else if (a.place >= 0) ok(t.ask(a.place, a.n, a.key == "drought" ? 2 : 1));
			else if (a.open.starts_with("insa:")) build(a.open.substr(a.open.find('=') + 1), 1);
		}
	}
	void pit(const std::string& of, size_t n) { yardOf(YardKind::Dig, n, [&](size_t at) { return of == "clay" ? t.land.lie.clay[at] - .2f : .3f - t.fields.depth[at]; }); }
	void yardOf(YardKind kind, size_t n, const std::function<float(size_t)>& good) { ok(t.draw(kind, patch(n, good))); }
	/** At the Tally: what the line has asked for, and nothing else. */
	void heed(const std::string& key)
	{
		Customs so = t.decided.empty() ? t.customs : t.decided.back().to;
		(key.ends_with("fires") ? so.hearths : so.ration) += key.starts_with("more") ? -1 : 1;
		ok(t.decide(so));
		if (key == "more_fires") more = t.day;
		if (key == "fires") tookBack = tookBack || t.day - more < 10;
	}
	double more = -99; bool tookBack = false;                              // the last time the line asked for more fires; it took that back within ten days
	std::string heard; double toldAt = -9;

	// ---- the year
	void look()
	{
		static const std::map<std::string, std::string> Of = [] { std::map<std::string, std::string> m; for (const Json& j : D.file("causes")["causes"].list) m[j["key"].str()] = j["element"].str(); return m; }();
		for (size_t i = t.causes.size(); i-- > 0 && t.causes[i].id > seen;) if (const auto e = Of.find(t.causes[i].key); e != Of.end()) ++troubles[e->second];
		if (!t.causes.empty()) seen = std::max(seen, t.causes.back().id);
		for (const Person& p : t.people) if (here.emplace(p.id, true).second) ++came;
		for (auto& [id, there] : here)
			if (there && !t.person(id)) { there = false; if (std::none_of(t.graves.begin(), t.graves.end(), [&, who_ = id](const Grave& g) { return g.person == who_; })) ++gone; }
	}
	float loads(const char* id) const { const int g = D.good(id); return g < 0 ? 0 : t.store[size_t(g)]; }
	void diary()
	{
		const Reckoning r = t.count();
		std::printf("day %2d  %2zu people  %zu buildings (%d unfinished)  food %.1f of %d days  fuel %.1f nights  water %.1f  wood %.0f logs %.0f  trust %.0f  cold %.2f wind %.2f  customs %d/%d%s  graves %zu  fires %d of %d\n", int(t.day), t.people.size(), t.buildings.size(), unfinished(), r.foodDays, r.until,
			r.fuelNights, r.waterDays, loads("odun"), loads("tomruk"), t.trust, t.weather().cold, t.weather().wind, t.customs.hearths, t.customs.ration, t.customs.grey ? " grey" : "", t.graves.size(), int(std::count_if(t.fires.begin(), t.fires.end(), [](const FireAt& f) { return f.state != FireAt::Out; })), int(t.fires.size()));
		for (const Yard& y : t.yards) std::printf("          %s: %zu tiles, %d of %d hands%s\n", y.name.c_str(), y.tiles.size(), int(y.people.size()), y.hands, y.kind == YardKind::Wood ? (", " + std::to_string(nefes::standing(t, y)) + " trees").c_str() : "");
	}
	void live(int days)
	{
		using Clock = std::chrono::steady_clock;
		int steps = 0;
		for (int m = 0; m < days * 1440 && !t.people.empty(); ++m)
		{
			if (m % 1440 == 0) { if (log) diary(); }
			if (who != Newcomer) { if (m == 0) arrive(); if (m % 1440 == 375) morning(); if (m % 60 == 30) hour(); }
			else if (m % 60 == 0) follow();
			if (m % 60 == 30) look();
			if (m == 15 * 1440) food15 = t.count().foodDays, wood15 = loads("odun");
			const auto from = Clock::now();
			t.tick(1. / 1440);
			const double ms = std::chrono::duration<double, std::milli>(Clock::now() - from).count();
			mean += ms; worst = std::max(worst, ms); ++steps;
			t.notices.clear();
		}
		mean /= std::max(1, steps);
		look();
	}
	/** One line for tools/winter.sh: key=value. */
	void line(uint32_t seed) const
	{
		std::map<std::string, int> by;
		std::map<std::string, int> untold;                                     // the first cause of a death that does not say enough
		int told = 0;
		for (const Grave& g : t.graves)
		{
			const Cause* c = causeAt(t, g.why);
			++by[c ? c->key : "nobody_knows"];
			// Every death has two causes at least, and one of them was in the player's hands. Old age needs no reason.
			bool ours = c && c->key == "died_old";
			int links = ours ? 2 : 0;
			for (; c; c = causeAt(t, c->because)) ++links, ours = ours || c->ours;
			told += links >= 2 && ours;
			if (!(links >= 2 && ours)) ++untold[causeAt(t, g.why) ? causeAt(t, g.why)->key : "nobody_knows"];
		}
		std::printf("seed=%u alive=%zu dead=%zu left=%d came=%d told=%d food15=%.1f wood15=%.0f food=%.1f wood=%.0f trust=%.0f mean=%.3f worst=%.1f", seed, t.people.size(), t.graves.size(), gone, came, told, food15, wood15, t.count().foodDays, loads("odun"), t.trust, mean, worst);
		for (const char* e : { "fire", "water", "earth", "wind" }) std::printf(" %s=%d", e, troubles.count(e) ? troubles.at(e) : 0);
		for (const auto& [key, n] : by) std::printf(" by:%s=%d", key.c_str(), n);
		for (const auto& [key, n] : untold) std::printf(" un:%s=%d", key.c_str(), n);
		std::printf("\n");
		if (log)
		{
			for (const auto& [no, n] : refused) std::printf("refused %4d times: %s\n", n, no.c_str());
			for (const Grave& g : t.graves) { std::printf("\n%s, day %.1f\n", g.name.c_str(), g.died); for (const Part& p : t.chain(g.why)) std::printf("  %s%s%s\n", p.text.c_str(), p.would.empty() ? "" : "   -> ", p.would.c_str()); }
		}
	}
};

/** What the line says is so, and it does not take it back. */
static void advice()
{
	{
		// A wood of three trees was never a big one: nobody has felled anything there.
		Town t;
		t.start(D, C, 1, Folk::Kor, 1, 1);
		std::vector<int> tiles;
		for (const Plant& q : t.land.plants) if (const int i = int(Land::at(int(q.x), int(q.y))); tiles.size() < 3 && !q.gone && tree(q) && std::find(tiles.begin(), tiles.end(), i) == tiles.end() && std::hypot(q.x - t.land.hearthX, q.y - t.land.hearthY) > 8) tiles.push_back(i);
		t.place(D.building("ocak"), t.land.hearthX, t.land.hearthY, 0);
		for (int i : tiles) t.draw(YardKind::Wood, { i });
		std::string said;
		for (const Json& e : D.file("story")["winter"].list) if (e["key"].str() == "wood") said = e["more"].str().substr(e["more"].str().find(". "));
		for (int h = 0; h < 4 * 24 && storyAdvice(t).key != "wood"; ++h)
		{
			std::vector<int> land;
			if (storyAdvice(t).key == "field") for (int y = 4; y < MapSize - 4 && land.size() < 130; ++y) for (int x = 4; x < MapSize - 4 && land.size() < 130; ++x) if (const int i = int(Land::at(x, y)); t.taken[size_t(i)] < 0 && t.yardOf[size_t(i)] < 0 && !t.land.wet(x, y) && t.land.steep(x, y) < Land::Climb) land.push_back(i);
			if (!land.empty()) t.draw(YardKind::Field, land);
			t.tick(1. / 24);
		}
		const Advice a = storyAdvice(t);
		std::printf("  a small wood: %s\n", a.text.c_str());
		WANT(a.key == "wood" && a.text.find(said) == std::string::npos && a.text.find("has three trees") != std::string::npos);
		t.day = 15.5;
		WANT(storyAdvice(t).key != "wood");                                 // in the frost nobody is sent out to a new one
	}
	// When winter begins the hands come home from a wood far out, and no line sends them there again; those of a near one stay.
	for (const bool far : { false, true })
	{
		Town t;
		t.start(D, C, 1, Folk::Kor, 1, 1);
		t.place(D.building("ocak"), t.land.hearthX, t.land.hearthY, 0);
		std::vector<int> land;
		for (const Plant& q : t.land.plants) if (const float d = std::hypot(q.x - float(t.land.hearthX), q.y - float(t.land.hearthY)); land.size() < 20 && !q.gone && tree(q) && (far ? d > 32 && d < 45 : d > 8 && d < 25)) land.push_back(int(Land::at(int(q.x), int(q.y))));
		std::sort(land.begin(), land.end()); land.erase(std::unique(land.begin(), land.end()), land.end());
		WANT(t.draw(YardKind::Wood, land).empty() && !t.yards.empty());
		const int wood = t.yards.back().id;
		WANT(t.ask(wood, 8, 1).empty());
		t.day = 14.5;
		WANT(storyAdvice(t).key != "hands_home");
		t.day = 15.5;
		const Advice a = storyAdvice(t);
		WANT((a.key == "hands_home") == far);
		if (!far) continue;
		std::printf("  a far wood: %s\n", a.text.c_str());
		WANT(a.place == wood && a.n == 0 && t.ask(a.place, a.n, 1).empty());
		t.tick(1. / 24);
		WANT(storyAdvice(t).place != wood);
	}
	// Houses that wait for stone: draw a pit, then send hands to it, then say which house comes first. Whoever has done that is left in peace.
	{
		Player p(Player::Newcomer, 1, 1, false);
		Town& t = p.t;
		p.follow();
		for (const char* id : { "kor_isli", "kor_sarnic", "kor_ev1" }) p.build(id, 1);
		size_t step = 0;
		int dug = -1;
		for (int h = 0; h < 6 * 24 && step < 3; ++h)
		{
			const Advice a = storyAdvice(t);
			if (a.key != "stone") { p.follow(); t.tick(1. / 24); continue; }
			std::printf("  houses that wait: %s\n", a.text.c_str());
			WANT(a.text.find('{') == std::string::npos);
			if (step == 0) { WANT(a.open == "insa:yard=dig"); WANT(a.n >= 20); p.pit(a.key, size_t(a.n)); dug = t.yards.back().id; WANT(t.yards.back().kind == YardKind::Dig && t.ask(dug, 0, 1).empty()); }
			if (step == 1) { WANT(a.place == dug && a.n > 1); t.ask(dug, a.n, 1); }
			if (step == 2) { const Building* b = t.building(a.place); WANT(b && !b->done && t.ask(a.place, 0, 2).empty() && storyAdvice(t).key != "stone"); }
			++step;
		}
		WANT(step == 3);
		// Dug out, and it takes days until it gives again: another one, but not a third while the second gives.
		for (int i : t.yard(dug)->tiles) t.bare[(int(t.land.plants.size()) + i) * 8 + 7] = 1;
		for (Plant& q : t.land.plants) if (stone(q) && t.yardOf[Land::at(int(q.x), int(q.y))] == dug) q.gone = true;
		t.day = 6.3;
		const Advice a = storyAdvice(t);
		std::printf("  a pit that is dug out: %s\n", a.text.c_str());
		WANT(a.key == "stone" && a.open == "insa:yard=dig" && a.text.find("another pit") != std::string::npos && a.text.find("three days") != std::string::npos);
		p.pit(a.key, size_t(a.n));
		WANT(t.yards.back().id != dug && storyAdvice(t).text.find("another pit") == std::string::npos);
	}
	// Before the harvest nobody is sent to smaller bowls, by the line or by a notice: a town with thin ones goes hungry and has no more in store afterwards.
	float hungry[2] = {}, store[2] = {};
	std::string dear, plain;
	for (int thin = 0; thin < 2; ++thin)
	{
		Player p(Player::Newcomer, 1, 2, false);
		Town& t = p.t;
		for (int m = 0; m < 12 * 1440; ++m)
		{
			// What a house takes of the wood stands with the line that asks for it.
			if (const Advice a = storyAdvice(t); dear.empty() && a.key == "beds") { dear = storyNow(t); WANT(dear.find("twelve loads") != std::string::npos && dear.find('{') == std::string::npos); }
			if (const Advice a = storyAdvice(t); thin && plain.empty() && a.key == "food") { plain = a.text; WANT(plain.find('{') == std::string::npos && plain.find("one days") == std::string::npos); }
			if (m % 60 == 0 && t.day < 10) { p.follow(); WANT(thin || t.decided.empty() || t.decided.back().to.ration == 0); }
			if (thin && m == 1440) { Customs so = t.customs; so.ration = 2; t.decide(so); }
			t.tick(1. / 1440);
			for (const Notice& n : t.notices) if (n.title == "The store" && t.day < 10) WANT(n.text.find("thin") == std::string::npos && n.text.find("lean") == std::string::npos);
			t.notices.clear();
			if (thin && m == 11 * 1440) WANT(std::any_of(t.yards.begin(), t.yards.end(), [](const Yard& y) { return y.kind == YardKind::Fish; }));      // the line has asked for it
			if (m % 60 == 0) for (const Person& q : t.people) hungry[thin] += float(q.body.ill[size_t(Ill::Hunger)] > .1f) / 24;
		}
		for (size_t g = 0; g < t.store.size(); ++g) if (int(g) != D.good("su")) store[thin] += t.store[g] * portions(t, int(g));
	}
	WANT(!dear.empty() && !plain.empty());
	std::printf("  a store that ends too early: %s\n", plain.c_str());
	std::printf("  a house: %s\n", dear.c_str());
	std::printf("  full bowls until the harvest: %.0f hungry days, %.0f portions on day 12; thin ones: %.0f and %.0f\n", hungry[0], store[0], hungry[1], store[1]);
	WANT(hungry[0] < .5f * hungry[1] && store[0] > .8f * store[1]);
	// No rain on the field: the line has it put before all else, says so once, and its hands carry water.
	{
		Player q(Player::Newcomer, 3, 1, false);
		q.live(5);
		const auto field = [&]() -> const Yard& { return *std::find_if(q.t.yards.begin(), q.t.yards.end(), [](const Yard& y) { return y.kind == YardKind::Field; }); };
		std::string said;
		bool carried = false;
		for (int m = 0; m < 2 * 1440 && !carried; ++m)
		{
			if (said.empty()) for (int i : field().tiles) q.t.fields.damp[size_t(i)] = .05f;
			if (const Advice a = storyAdvice(q.t); m % 60 == 0 && a.key == "drought") { said = a.text; WANT(a.place == field().id && a.open == "yard:" + std::to_string(a.place) && a.n == field().hands); }
			if (m % 60 == 0) q.follow();
			q.t.tick(1. / 1440);
			carried = std::any_of(q.t.people.begin(), q.t.people.end(), [&](const Person& p) { return p.task.what == Do::Draw && p.task.place == field().id; });
		}
		std::printf("  a dry field: %s\n", said.c_str());
		WANT(!said.empty() && said.find('{') == std::string::npos && field().urgency == 2 && carried && storyAdvice(q.t).key != "drought");
	}
	Player p(Player::Newcomer, 2, 2, false);
	p.live(20);
	WANT(!p.tookBack);
}

int main(int n, char** a)
{
	D = readData(a[1]);
	C.read(D);
	for (const std::string& p : D.problems) std::printf("data: %s\n", p.c_str()), ++Wrong;
	static const char* const Names[4] = { "idle", "careless", "careful", "newcomer" };
	if (n < 6)
	{
		for (int w = 0; w < 4; ++w)
		{
			Player p(Player::Who(w), uint32_t(w + 2), 1, false);
			p.live(w >= 2 ? 4 : 1);
			if (w == Player::Newcomer) WANT(p.t.yards.size() >= 2 && p.beds() >= 10);                  // the line has led through the first four days
			WANT(!p.t.buildings.empty() && std::isfinite(p.t.trust));
			WANT(p.t.people.size() + p.t.graves.size() + size_t(p.gone) == size_t(24 + p.came));      // nobody gets lost in the books
		}
		advice();
		return Wrong != 0;
	}
	for (int w = 0; w < 4; ++w)
		if (!std::strcmp(a[2], Names[w]))
			for (uint32_t seed = uint32_t(std::atoi(a[4])); seed <= uint32_t(std::atoi(a[5])); ++seed)
			{
				Player p(Player::Who(w), seed, std::atoi(a[3]), n > 6);
				p.live(std::getenv("DAYS") ? std::atoi(std::getenv("DAYS")) : 20);          // 31: until the first barley of the second year
				p.line(seed);
			}
	return Wrong != 0;
}
#endif
