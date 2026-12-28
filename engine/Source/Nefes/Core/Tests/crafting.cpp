#ifdef NEFES_TESTS
#include "Test.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>
#include <set>
using namespace nefes;

static Defs D;
static Craft C;
static std::set<int> Traits;                                 // seen on anything any test made

/** "kil:3,su:1" and "yogur kurut2 firinla3"; prints what was refused. */
static Substance make(const std::string& mix, const std::string& steps)
{
	std::vector<Amount> m;
	std::stringstream a(mix), b(steps);
	for (std::string w; std::getline(a, w, ',');) m.push_back({ D.good(w.substr(0, w.find(':'))), std::stof(w.substr(w.find(':') + 1)) });
	Substance s = C.begin(D, m);
	for (std::string w; b >> w;)
	{
		const bool told = w.back() >= '1' && w.back() <= '3';
		Outcome o = C.apply(s, { C.technique(told ? w.substr(0, w.size() - 1) : w), told ? w.back() - '0' : 2 });
		if (!o.possible) std::printf("%s after %s: %s\n", w.c_str(), s.name.c_str(), o.why.c_str());
		if (o.possible) s = std::move(o.after);
	}
	return s;
}
static bool same(const Substance& a, const Substance& b)
{
	for (size_t p = 0; p < PropCount; ++p) if (std::fabs(a.props[p] - b.props[p]) > 1e-4f) return false;
	return a.name == b.name && a.compound == b.compound && a.marks == b.marks && a.form == b.form && a.traits == b.traits && a.color == b.color && a.touched == b.touched && a.heat == b.heat && a.steps.size() == b.steps.size();
}

/** Every compound comes out of goods that can be had, by itself: nothing that asks for as much holds for the same matter. */
static void compounds()
{
	std::vector<uint8_t> had(D.goods.size(), 0);
	for (size_t g = 0; g < D.goods.size(); ++g) had[g] = D.goods[g].compound < 0;
	size_t made = 0;
	for (bool more = true; more;)
	{
		more = false;
		for (const Compound& c : C.compounds)
		{
			if (had[size_t(c.good)] || !std::all_of(c.sample.mix.begin(), c.sample.mix.end(), [&](const Amount& a) { return had[size_t(a.good)]; })) continue;
			had[size_t(c.good)] = 1; more = true; ++made;
			Substance s = C.begin(D, c.sample.mix);
			for (const Step& k : c.sample.steps) { WANT(C.apply(s, k).possible); s = C.apply(s, k).after; }
			const int me = C.compound(c.id);
			if (s.compound != me) std::printf("%s: its example gives %s\n", c.id.c_str(), s.name.c_str()), ++Wrong;
			for (size_t i = 0; i < C.compounds.size(); ++i)
				if (int(i) != me && C.compounds[i].weight >= c.weight && C.is(int(i), s)) std::printf("%s stands in the light of %s\n", C.compounds[i].id.c_str(), c.id.c_str()), ++Wrong;
			WANT(!c.name.empty() && !c.note.empty() && !c.hint.empty() && c.sample.mix.size() <= 4);   // the bench has four bowls
		}
	}
	for (const Compound& c : C.compounds) if (!had[size_t(c.good)]) std::printf("nobody can make %s\n", c.id.c_str()), ++Wrong;
	WANT(made >= 72);
	int perFolk[4]{}, two = 0;
	for (const Compound& c : C.compounds) { if (c.folk != Folk::Ortak) ++perFolk[int(c.folk)]; two += c.other != Folk::Ortak; }
	for (int n : perFolk) WANT(n >= 14);
	std::printf("  %zu compounds, %d of two folks\n", made, two);
}

/** Every blueprint can become a masterpiece, but not from goods as they come out of the store, and not without a name. */
static void blueprints()
{
	std::vector<Substance> raw, named, plain;
	std::set<int> useful;
	for (size_t g = 0; g < D.goods.size(); ++g)
	{
		const Substance s = C.begin(D, { { int(g), 1 } });
		if (s.empty()) continue;
		(s.compound < 0 ? raw : named).push_back(s);
		for (int t = 0; t < int(C.techniques.size()); ++t) for (int k = 1; k <= 3; ++k)
			if (Outcome o = C.apply(s, { t, k }); o.possible) (o.after.compound < 0 ? plain : named).push_back(std::move(o.after));
	}
	auto best = [](int b, const std::vector<Substance>& from)
	{
		std::vector<Substance> parts;
		for (const Slot& slot : C.blueprints[size_t(b)].slots)
			parts.push_back(*std::max_element(from.begin(), from.end(), [&](const Substance& x, const Substance& y) { return C.fits(x, slot) < C.fits(y, slot); }));
		return C.assemble(b, parts);
	};
	for (int b = 0; b < int(C.blueprints.size()); ++b)
	{
		const Item good = best(b, named), some = best(b, plain), poor = best(b, raw);
		if (good.quality < 88 || some.quality > 75 || poor.quality > 55) std::printf("%s: named %.0f, plain %.0f, raw %.0f\n", C.blueprints[size_t(b)].id.c_str(), good.quality, some.quality, poor.quality), ++Wrong;
		for (const Slot& s : C.blueprints[size_t(b)].slots)
		{
			std::set<int> fitting;                                 // which goods alone would do: the player should have a choice, but not every choice
			for (const Substance& n : named) if (n.steps.empty() && C.fits(n, s) >= 88) fitting.insert(n.compound);
			useful.insert(fitting.begin(), fitting.end());
			if (fitting.size() > C.compounds.size() / 6) std::printf("%s, %s: %zu compounds are perfect\n", C.blueprints[size_t(b)].id.c_str(), s.name.c_str(), fitting.size()), ++Wrong;
		}
		for (const Item* i : { &good, &some, &poor }) Traits.insert(i->traits.begin(), i->traits.end());
		const Item back = C.readItem(C.write(good, D), D);
		WANT(back.name == good.name && std::fabs(back.quality - good.quality) < .01f && back.traits == good.traits && back.unity == good.unity && back.light == good.light);
	}
	for (const Compound& c : C.compounds) for (const Amount& a : c.sample.mix) useful.insert(D.goods[size_t(a.good)].compound);
	for (size_t i = 0; i < C.compounds.size(); ++i) if (!useful.count(int(i))) std::printf("%s is good for nothing\n", C.compounds[i].id.c_str()), ++Wrong;
	for (const char* m : { "kor_yuregi", "gelgit_incisi", "kok_tasi", "yel_dili" }) { const int b = C.blueprint(m); WANT(b >= 0 && !C.blueprints[size_t(b)].monument.empty()); }
}

/** Random work: the same twice, through a save, within bounds, and never without a word. */
static void chance()
{
	Dice dice(11);
	int done = 0, refused = 0, named = 0;
	const auto t0 = std::chrono::steady_clock::now();
	for (int round = 0; round < 2000; ++round)
	{
		std::vector<Amount> mix;
		for (int n = 1 + dice.below(4); n > 0; --n) mix.push_back({ dice.below(int(D.goods.size())), float(1 + dice.below(4)) });
		Substance s = C.begin(D, mix);
		if (s.empty()) continue;
		for (int k = dice.below(20); k >= 0; --k)
		{
			const Step step{ dice.below(int(C.techniques.size())), 1 + dice.below(3), dice.below(4) == 0 };
			const Outcome o = C.apply(s, step), again = C.apply(s, step);
			WANT(o.possible == again.possible && o.why == again.why && same(o.after, again.after));
			if (!o.possible) { WANT(!o.why.empty()); ++refused; continue; }
			WANT(!o.says.empty() && !o.after.name.empty());
			++done;
			s = o.after;
			float family = 0;
			for (float f : s.family) family += f;
			WANT(std::fabs(family - 1) < .01f);
			for (float p : s.props) WANT(p >= 0 && p <= 10);
			for (float b : s.breath) WANT(b >= 0 && b <= 10);
			WANT(s.heat >= 0 && s.heat <= 10 && s.wet >= 0 && s.wet <= 10);
			named += s.compound >= 0;
			Traits.insert(s.traits.begin(), s.traits.end());
			for (const Near& n : C.near(s)) WANT(!n.advice.empty() && n.close > 0 && n.close < 1);
		}
		WANT(same(s, C.readSubstance(C.write(s, D), D)));
	}
	std::printf("  chance: %d steps, %d refused, %d with a name, %.1f us a step with all checks\n", done, refused, named, std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count() / (done + refused));
}

/** How many different matters come out of 1, 2 and 3 steps: different to the player, by name, traits and qualities to the whole number. */
static void depth()
{
	size_t found[3]{}, from = 0;
	for (size_t g = 0; g < D.goods.size(); g += 6)
	{
		const Substance first = C.begin(D, { { int(g), 1 } });
		if (first.empty()) continue;
		++from;
		std::set<std::string> seen;
		std::vector<Substance> now{ first };
		for (int k = 0; k < 3; ++k)
		{
			std::vector<Substance> next;
			for (const Substance& s : now) for (int t = 0; t < int(C.techniques.size()); ++t) for (int hard = 1; hard <= (k == 2 ? 1 : 3); ++hard)
				if (Outcome o = C.apply(s, { t, k == 2 ? 2 : hard }); o.possible)
				{
					std::string key = std::to_string(o.after.compound) + "/" + std::to_string(int(o.after.form)) + "/" + std::to_string(o.after.marks);
					for (float p : o.after.props) key += " " + std::to_string(std::lround(p));
					if (seen.insert(key).second) { ++found[k]; if (k < 2) next.push_back(std::move(o.after)); }
				}
			now = std::move(next);
		}
	}
	std::printf("  depth: one good gives %zu matters in one step, %zu in two, %zu in three\n", found[0] / from, found[1] / from, found[2] / from);
	WANT(found[0] / from >= 25); WANT(found[1] / from >= 400); WANT(found[2] / from >= 3000);
}

/** What the player reads: plain English letters, "a" and "an" where they belong. `most`: letters there is room for. */
static void read(const std::string& s, size_t most = 1000)
{
	bool good = !s.empty() && s.size() <= most && std::all_of(s.begin(), s.end(), [](char c) { return c >= ' ' && c <= '~'; });
	std::stringstream words(s);
	for (std::string w, before; words >> w; before = w)
	{
		for (char& c : w) c = char(std::tolower(c));
		auto starts = [&](std::initializer_list<const char*> all) { return std::any_of(all.begin(), all.end(), [&](const char* x) { return w.starts_with(x); }); };
		const bool vowel = starts({ "hour", "honest" }) || (starts({ "a", "e", "i", "o", "u" }) && !starts({ "one", "uni", "use" }));
		if ((before == "a" && vowel) || (before == "an" && !vowel)) good = false;
	}
	if (!good) std::printf("not well said (%zu letters): %s\n", s.size(), s.c_str()), ++Wrong;
}
static bool twice(std::string name)
{
	std::set<std::string> seen;
	for (char& c : name) c = c == '-' ? ' ' : char(std::tolower(c));
	std::stringstream words(name);
	for (std::string w; words >> w;) if (!seen.insert(w).second) return true;
	return false;
}

static void texts(const std::string& data)
{
	for (const char* f : { "goods", "techniques", "compounds", "traits", "blueprints" })
	{
		std::ifstream in(data + "/" + f + ".json");
		int n = 0;
		for (std::string line; std::getline(in, line);) if (++n; std::any_of(line.begin(), line.end(), [](char c) { return c < 0; })) std::printf("%s.json %d is not English\n", f, n), ++Wrong;
		WANT(n > 0);
	}
	std::set<std::string> names;
	for (const Good& g : D.goods) { read(g.name, 23); read(g.note, 90); WANT(names.insert(g.name).second); }
	for (const Compound& c : C.compounds) read(c.hint);
	for (const Trait& t : C.traits) { read(t.name, 23); read(t.note, 90); WANT(names.insert(t.name).second); }
	for (const Blueprint& b : C.blueprints) { read(b.name, 23); read(b.note, 90); for (const Slot& k : b.slots) read(k.name, 23); }
	for (const Technique& t : C.techniques)
	{
		read(t.name, 23); read(t.note, 90); read(t.no, 80);
		for (const std::string& x : { t.done, t.more, t.less, t.miss }) read(x, 40);
		for (const Rule& r : t.rules) read(r.no.empty() ? r.says : r.no, 80);
	}

	// The old Keeper's jars: one for each calling, each with a riddle that leads to a find.
	std::set<std::string> callings;
	auto taught = [](const std::string& id) { return std::any_of(D.callings.begin(), D.callings.end(), [&](const CallingDef& c) { return c.id == id; }); };
	for (const Json& j : D.file("scrolls").list)
	{
		read(j["where"].str(), 60); read(j["text"].str(), 240);
		WANT(callings.insert(j["calling"].str()).second && taught(j["calling"].str()) && C.compound(j["find"].str()) >= 0);
		if (j.has("teaches")) WANT(taught(j["teaches"].str()));
	}
	WANT(callings.size() == D.callings.size());

	// Pieces of whatever fits, worked at random.
	Dice dice(5);
	names.clear();
	for (int round = 0; round < 4000; ++round)
	{
		const int b = dice.below(int(C.blueprints.size()));
		std::vector<Substance> parts;
		for (const Slot& slot : C.blueprints[size_t(b)].slots)
			for (int tries = 0; tries < 60; ++tries)
			{
				Substance s = C.begin(D, { { dice.below(int(D.goods.size())), 2 }, { dice.below(int(D.goods.size())), float(dice.below(2)) } });
				for (int k = dice.below(4); k > 0; --k) if (Outcome o = C.apply(s, { dice.below(int(C.techniques.size())), 1 + dice.below(3) }); o.possible) s = std::move(o.after); else read(o.why, 80);
				if (C.fits(s, slot) < 0) { read(C.wish(s, slot).empty() ? "nothing" : C.wish(s, slot), 80); continue; }
				if (!s.empty()) { read(s.name); if (twice(s.name) && s.name.find(" and ") == std::string::npos) std::printf("twice: %s\n", s.name.c_str()), ++Wrong; }
				for (const Near& n : C.near(s)) read(n.line);
				parts.push_back(std::move(s)); break;
			}
		if (parts.size() < C.blueprints[size_t(b)].slots.size()) continue;
		const std::string name = C.assemble(b, parts).name;
		read(name, 40);
		if (twice(name) || std::count(name.begin(), name.end(), ' ') > 4) std::printf("not well named: %s\n", name.c_str()), ++Wrong;
		names.insert(name);
	}
	std::printf("  %zu names of pieces\n", names.size());
	WANT(names.size() >= 500);
}

static void words()
{
	auto named = [](const char* blueprint, const char* first)
	{
		const Blueprint& b = C.blueprints[size_t(C.blueprint(blueprint))];
		std::vector<Substance> parts(b.slots.size(), C.begin(D, { { C.compounds[size_t(C.compound(first))].good, 1 } }));
		const std::string name = C.assemble(C.blueprint(blueprint), parts).name;
		std::printf("  %s\n", name.c_str());
		return name;
	};
	auto ends = [](const std::string& s, const std::string& e) { return s.size() >= e.size() && s.compare(s.size() - e.size(), e.size(), e) == 0; };
	WANT(ends(named("cay", "tas_cayi"), " Stone Tea")); WANT(ends(named("ayna", "kara_ayna"), " Lava Mirror")); WANT(ends(named("kaval", "kum_cami"), " Black Sand Glass Flute"));
	WANT(ends(named("kok_tasi", "soyleyen_tas"), " Root Stone") && named("kok_tasi", "soyleyen_tas").find("Humming") == std::string::npos);
	WANT(make("komur:1,tuz:1", "ogut").name == "Ground Charcoal and Sea Salt" && make("kum:3,tuz:1", "ogut").name == "Ground Black Sand Blend");

	auto has = [](const Substance& s, const char* compound, const char* word)
	{
		for (const Near& n : C.near(s)) if (n.compound == C.compound(compound) && n.advice.find(word) != std::string::npos) return true;
		std::printf("%s is not told to be near %s\n", s.name.c_str(), compound);
		return false;
	};
	WANT(has(make("ak_kil:4,tas:1", "yogur kurut firinla2"), "porselen", "hotter"));
	WANT(has(make("celik:1", "tavla3 dov2"), "su_celigi", "a dip in water"));
	WANT(make("ak_kil:4,tas:1", "yogur kurut firinla3").compound == C.compound("porselen"));
	for (const Near& n : C.near(make("demir:1", "firinla"))) WANT(n.compound != C.compound("catlak_comlek"));   // without its main matter nothing is near

	// What the hands know: wet clay cracks in the fire, gold mends it; cold steel takes no water; hot glass in water flies apart into something new.
	const Substance pot = make("kil:3", "yogur firinla");
	WANT(pot.marks & Cracked);
	WANT(C.apply(C.begin(D, { { D.good("celik"), 1 } }), { C.technique("suver"), 2 }).why.find("Heat it first") != std::string::npos);
	WANT(!(make("kil:3", "yogur kurut firinla").marks & Cracked));
	WANT(C.fits(pot, C.blueprints[size_t(C.blueprint("caydanlik"))].slots[0]) < C.fits(make("kil:3", "yogur kurut firinla"), C.blueprints[size_t(C.blueprint("caydanlik"))].slots[0]));
	WANT(!C.apply(Substance{}, { 0, 1 }).possible && !C.apply(pot, { -1, 1 }).possible && !C.apply(pot, { 99, 1 }).possible);
	WANT(C.begin(D, { { -1, 1 }, { 9999, 1 }, { 0, 0 } }).empty());
}

static void opening()
{
	auto open = [](float bond) { const std::array<float, 4> b{ bond, bond, bond, bond }; std::pair<int, int> n; for (size_t i = 0; i < C.techniques.size(); ++i) n.first += C.knows(int(i), b); for (size_t i = 0; i < C.compounds.size(); ++i) n.second += C.hinted(int(i), b); return n; };
	WANT(open(0).first == 8 && open(35).first < int(C.techniques.size()) && open(51).first == int(C.techniques.size()) && open(100).second == int(C.compounds.size()));
	WANT(open(0).second >= 4);
	const int damit = C.technique("damit");
	WANT(!C.knows(damit, { 100, 31, 100, 100 }) || !C.knows(damit, { 31, 100, 100, 100 }));

	// Whatever opens can be finished with what the town can have by then, trade not counted; and there is a masterpiece to look for from the first day.
	for (int bond : { 10, 12, 14, 16, 18, 20, 24, 30, 35, 40, 50 })
	{
		const std::array<float, 4> all{ float(bond), float(bond), float(bond), float(bond) };
		std::vector<uint8_t> had(D.goods.size(), 0);
		auto can = [&](const std::vector<Amount>& v) { return std::all_of(v.begin(), v.end(), [&](const Amount& a) { return had[size_t(a.good)]; }); };
		for (bool more = true; more;)
		{
			more = false;
			auto get = [&](int g) { if (!had[size_t(g)]) had[size_t(g)] = 1, more = true; };
			for (const BuildingDef& b : D.buildings) if (b.bond <= bond && can(b.cost)) for (const Recipe& r : b.recipes) if (can(r.in)) for (const Amount& a : r.out) get(a.good);
			for (const Compound& c : C.compounds) if (can(c.sample.mix) && std::all_of(c.sample.steps.begin(), c.sample.steps.end(), [&](const Step& s) { return C.knows(s.technique, all); })) get(c.good);
		}
		std::vector<Substance> pool;
		int named = 0, best = 0, ready = 0;
		for (size_t g = 0; g < D.goods.size(); ++g)
		{
			const Substance s = had[g] ? C.begin(D, { { int(g), 1 } }) : Substance{};
			if (s.empty()) continue;
			named += s.compound >= 0;
			pool.push_back(s);
			for (int t = 0; t < int(C.techniques.size()); ++t) for (int k = 1; k <= 3 && C.knows(t, all); ++k) if (Outcome o = C.apply(s, { t, k }); o.possible) pool.push_back(std::move(o.after));
		}
		for (const Blueprint& b : C.blueprints)
		{
			if (b.bond > bond) continue;
			float quality = 0;
			for (const Slot& slot : b.slots)
			{
				float top = -1;
				for (const Substance& s : pool) top = std::max(top, C.fits(s, slot));
				if (top < 0) std::printf("at bond %d nothing fits %s of %s\n", bond, slot.name.c_str(), b.id.c_str()), ++Wrong;
				quality += top / float(b.slots.size());
			}
			++ready; best += quality >= 88;
		}
		std::printf("  bond %d: %d riddles, %d compounds, masterpieces of %d of %d blueprints\n", bond, open(float(bond)).second, named, best, ready);
		WANT(best >= 1 && named >= 10);
	}
}

int main(int, char** a)
{
	D = readData(a[1]);
	C.read(D);
	for (const std::string& p : D.problems) std::printf("%s\n", p.c_str());
	WANT(D.problems.empty());
	WANT(C.techniques.size() == 22 && C.traits.size() >= 44 && C.blueprints.size() >= 30);
	for (const Good& g : D.goods) WANT(!g.note.empty());
	for (const Trait& t : C.traits) WANT(!t.name.empty() && !t.note.empty());
	compounds(); blueprints(); chance(); depth(); words(); texts(a[1]); opening();
	for (size_t i = 0; i < C.traits.size(); ++i) if (!Traits.count(int(i))) std::printf("nothing is ever \"%s\"\n", C.traits[i].name.c_str()), ++Wrong;
	return Wrong != 0;
}
#endif
